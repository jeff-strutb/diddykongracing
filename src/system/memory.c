/* memory.c: the allocator. All memory after the program is one region cut into slots; a region
 * inside it can be made for one user. Freed memory can wait a few frames before it is given back.
 */
#include "game.h"
#include "testprint.h"

#define SLOT_FREE 0
#define SLOT_USED 1
#define SLOT_LOCKED 2
#define SLOT_SAFE 4
#define NO_SLOT -1
#define MAIN_POOL_SLOTS 1600
#define RAM_END 0x80400000
#define COLOURS 64
#define PENDING_FREES 256

typedef struct {
    u8 *data;                   /* 0x00 */
    s32 size;                   /* 0x04 */
    s16 flags;                  /* 0x08 */
    s16 prev;                   /* 0x0A  slots in address order */
    s16 next;                   /* 0x0C */
    s16 index;                  /* 0x0E  from curSlots on: the unused slots */
    u32 colour;                 /* 0x10  who asked for it */
} MemorySlot;

typedef struct {
    s32 maxSlots;               /* 0x00 */
    s32 curSlots;               /* 0x04 */
    MemorySlot *slots;          /* 0x08 */
    s32 size;                   /* 0x0C */
} MemoryPool;

typedef struct {
    void *data;
    u8 framesLeft;
} PendingFree;

extern MemoryPool gMemoryPools[4];
extern s32 gMemoryPoolCount;            /* the last pool's index */
extern PendingFree gPendingFrees[PENDING_FREES];
extern s32 gPendingFreeCount;
extern s32 gFreeDelay;                  /* frames freed memory waits; 0 frees at once */
extern u8 gBssEnd[];                 /* the end of the program's own data */

s32 interruptsOff(void);
void interruptsRestore(s32 mask);
void *crashStackPointer(void);
void crashSaveMemory(s32 address, s32 size, u32 colour);
void printSetBackground(s32 r, s32 g, s32 b, s32 a);
int printText(const char *format, ...);

MemorySlot *memNewPool(MemorySlot *slots, s32 size, s32 count);
void *memAllocSafe(s32 size, u32 colour);
void *memPoolAlloc(s32 pool, s32 size, u32 colour);
void memSetFreeDelay(s32 frames);
void memFreeNow(void *data);
void memFreeLater(void *data);
s32 memPoolOf(u8 *address);
void memReleaseSlot(s32 pool, s32 slot);
s32 memTakeSlot(s32 pool, s32 slot, s32 size, s32 used, s32 rest, u32 colour);

/* @implements 0x80070B30 us memInit
   WHAT IT DOES: makes the main region of all memory after the program
   HOW: from the end of .bss to the end of the 4 MB, with 1600 slots
   WAITS: no
   entry: nothing; exit: the pools, the free delay (2 frames) and the pending frees set */
void memInit(void) {
    MemorySlot *start;

    gMemoryPoolCount = -1;
    start = (MemorySlot *) (s32) gBssEnd;
    memNewPool(start, RAM_END - (s32) start, MAIN_POOL_SLOTS);
    memSetFreeDelay(2);
    gPendingFreeCount = 0;
}

/* @implements 0x80070B78 us memNewSubPool
   WHAT IT DOES: makes a region of its own inside the main one
   HOW: allocates the data size and the slot table together
   WAITS: no
   entry: bytes, slots; exit: the region's slot table */
MemorySlot *memNewSubPool(s32 bytes, s32 slots) {
    s32 size;
    MemorySlot *data;
    s32 unused;
    s32 mask;
    MemorySlot *pool;

    mask = interruptsOff();
    size = bytes + slots * sizeof(MemorySlot);
    data = memAllocSafe(size, 0xFFFFFFFF);
    pool = memNewPool(data, size, slots);
    interruptsRestore(mask);
    return pool;
}

/* @implements 0x80070BE4 us memNewPool
   WHAT IT DOES: sets up a region: its slot table first, then one free slot over all the rest
   HOW: numbers every slot, then rounds the data's start up to 16 bytes
   WAITS: no
   entry: the memory, its size, how many slots; exit: the slot table */
MemorySlot *memNewPool(MemorySlot *slots, s32 size, s32 count) {
    s32 i;
    s32 pool;
    MemorySlot *slot;
    s32 tableSize;

    tableSize = count * sizeof(MemorySlot);
    pool = ++gMemoryPoolCount;
    gMemoryPools[pool].maxSlots = count;
    gMemoryPools[pool].curSlots = 0;
    gMemoryPools[pool].slots = slots;
    gMemoryPools[pool].size = size;
    slot = slots;
    for (i = 0; i < gMemoryPools[pool].maxSlots; i++) {
        slot->index = i;
        slot++;
    }
    slot = gMemoryPools[pool].slots;
    slots = (MemorySlot *) ((u8 *) slots + tableSize);
    if ((s32) slots & 0xF) {
        slot->data = (u8 *) (((s32) slots & ~0xF) + 0x10);
    } else {
        slot->data = (u8 *) slots;
    }
    slot->size = size - tableSize;
    slot->flags = SLOT_FREE;
    slot->prev = NO_SLOT;
    slot->next = NO_SLOT;
    gMemoryPools[pool].curSlots++;
    return gMemoryPools[pool].slots;
}

/* @implements 0x80070C9C us memAllocSafe
   WHAT IT DOES: allocates from the main region; when it cannot, shows the crash screen
   HOW: a size of 0 or no room both go to the crash screen with the running thread's caller
   WAITS: no
   entry: size, colour; exit: the memory */
void *memAllocSafe(s32 size, u32 colour) {
    void *data;

    if (size == 0) {
        crashSaveMemory(((s32 *) crashStackPointer())[5], size, colour);
    }
    data = memPoolAlloc(0, size, colour);
    if (data == NULL) {
        crashSaveMemory(((s32 *) crashStackPointer())[5], size, colour);
    }
    return data;
}

/* @implements 0x80070D10 us memAlloc
   WHAT IT DOES: allocates from the main region
   HOW: region 0
   WAITS: no
   entry: size, colour; exit: the memory or NULL */
void *memAlloc(s32 size, u32 colour) {
    return memPoolAlloc(0, size, colour);
}

/* @implements 0x80070D3C us memPoolAlloc
   WHAT IT DOES: allocates from a region the smallest free slot that is large enough
   HOW: sizes round up to 16; walks the slots in address order with interrupts off
   WAITS: no
   entry: region, size, colour; exit: the memory or NULL */
void *memPoolAlloc(s32 pool, s32 size, u32 colour) {
    s32 best;
    s32 next;
    s32 bestSize;
    MemorySlot *slot;
    MemorySlot *slots;
    s32 mask;

    mask = interruptsOff();
    if (size == 0) {
        testPrint("*** mmAlloc: size = 0 ***\n");
    }
    if (gMemoryPools[pool].curSlots + 1 == gMemoryPools[pool].maxSlots) {
        testPrint("*** mm Error *** ---> No more slots available.\n");
        interruptsRestore(mask);
        return NULL;
    }
    best = NO_SLOT;
    if (size & 0xF) {
        size = (size & ~0xF) + 0x10;
    }
    slots = gMemoryPools[pool].slots;
    bestSize = 0x7FFFFFFF;
    next = 0;
    do {
        slot = &slots[next];
        if (slot->flags == SLOT_FREE) {
            if (slot->size >= size && slot->size < bestSize) {
                bestSize = slot->size;
                best = next;
            }
        }
        next = slot->next;
    } while (next != NO_SLOT);
    if (best != NO_SLOT) {
        memTakeSlot(pool, best, size, SLOT_USED, SLOT_FREE, colour);
        interruptsRestore(mask);
        return (best + slots)->data;
    }
    interruptsRestore(mask);
    testPrint("\n*** mm Error *** ---> No suitble block found for allocation.\n");
    return NULL;
}

/* @implements 0x80070E90 us memSubPoolAlloc
   WHAT IT DOES: allocates from the region a slot table belongs to
   HOW: looks the table up among the regions, last first
   WAITS: no
   entry: the slot table memNewSubPool gave, size; exit: the memory or NULL */
void *memSubPoolAlloc(MemorySlot *slots, s32 size) {
    s32 i;

    for (i = gMemoryPoolCount; i != 0; i--) {
        if (slots == gMemoryPools[i].slots) {
            return memPoolAlloc(i, size, 0);
        }
    }
    return NULL;
}

/* @implements 0x80070EF8 us memAllocAt
   WHAT IT DOES: allocates a given place in the main region
   HOW: finds the free slot that covers it and splits off what lies before
   WAITS: no
   entry: size, address, colour; exit: the memory or NULL */
void *memAllocAt(s32 size, u8 *address, u32 colour) {
    s32 i;
    MemorySlot *slot;
    MemorySlot *slots;
    s32 mask;

    mask = interruptsOff();
    if (size == 0) {
        testPrint("*** mmAllocAtAddr: size = 0 ***\n");
    }
    if (gMemoryPools[0].curSlots + 1 == gMemoryPools[0].maxSlots) {
        testPrint("\n*** mm Error *** ---> No more slots available.\n");
        interruptsRestore(mask);
        return NULL;
    }
    if (size & 0xF) {
        size = (size & ~0xF) + 0x10;
    }
    slots = gMemoryPools[0].slots;
    i = 0;
    do {
        slot = &slots[i];
        if (slot->flags == SLOT_FREE) {
            if ((u32) address >= (u32) slot->data && (u32) address + size <= (u32) slot->data + slot->size) {
                if (address == slot->data) {
                    memTakeSlot(0, i, size, SLOT_USED, SLOT_FREE, colour);
                    interruptsRestore(mask);
                    return slot->data;
                } else {
                    i = memTakeSlot(0, i, (u32) address - (u32) slot->data, SLOT_FREE, SLOT_USED, colour);
                    memTakeSlot(0, i, size, SLOT_USED, SLOT_FREE, colour);
                    interruptsRestore(mask);
                    return (i + slots)->data;
                }
            }
        }
        i = slot->next;
    } while (i != NO_SLOT);
    interruptsRestore(mask);
    testPrint("\n*** mm Error *** ---> Can't allocate memory at desired address.\n");
    return NULL;
}

/* @implements 0x800710B0 us memSetFreeDelay
   WHAT IT DOES: says how many frames freed memory waits; with 0 everything waiting is freed now
   HOW: the RSP may still read what was freed this frame, so frees usually wait
   WAITS: no
   entry: frames; exit: gFreeDelay */
void memSetFreeDelay(s32 frames) {
    s32 mask;

    mask = interruptsOff();
    gFreeDelay = frames;
    if (frames == 0) {
        while (gPendingFreeCount > 0) {
            memFreeNow(gPendingFrees[--gPendingFreeCount].data);
        }
    }
    interruptsRestore(mask);
}

/* @implements 0x80071140 us memFree
   WHAT IT DOES: frees memory, at once or after the free delay
   HOW: by gFreeDelay
   WAITS: no
   entry: the memory; exit: nothing */
void memFree(void *data) {
    s32 mask;

    mask = interruptsOff();
    if (gFreeDelay == 0) {
        memFreeNow(data);
    } else {
        memFreeLater(data);
    }
    interruptsRestore(mask);
}

/* @implements 0x80071198 us memTickFrees
   WHAT IT DOES: once a frame, frees what has waited long enough
   HOW: counts each entry down; an entry that ends is replaced by the last one
   WAITS: no
   entry: gPendingFrees; exit: the same, counted down */
void memTickFrees(void) {
    s32 i;
    s32 mask;

    mask = interruptsOff();
    for (i = 0; i < gPendingFreeCount;) {
        gPendingFrees[i].framesLeft--;
        if (gPendingFrees[i].framesLeft == 0) {
            memFreeNow(gPendingFrees[i].data);
            gPendingFrees[i].data = gPendingFrees[gPendingFreeCount - 1].data;
            gPendingFrees[i].framesLeft = gPendingFrees[gPendingFreeCount - 1].framesLeft;
            gPendingFreeCount--;
        } else {
            i++;
        }
    }
    interruptsRestore(mask);
}

/* @implements 0x80071278 us memFreeNow
   WHAT IT DOES: gives memory back to its region
   HOW: finds the slot that starts there; a locked slot stays
   WAITS: no
   entry: the memory; exit: nothing */
void memFreeNow(void *data) {
    s32 next;
    s32 pool;
    MemorySlot *slots;

    pool = memPoolOf(data);
    slots = gMemoryPools[pool].slots;
    next = 0;
    do {
        if (data == (next + slots)->data) {
            if ((next + slots)->flags == SLOT_USED || (next + slots)->flags == SLOT_SAFE) {
                memReleaseSlot(pool, next);
            } else {
                testPrint("\n*** mm Error *** ---> Can't free ram at this location: %x\n", data);
            }
            return;
        }
        next = (next + slots)->next;
    } while (next != NO_SLOT);
    testPrint("\n*** mm Error *** ---> No match found for mmFree.\n");
}

/* @implements 0x80071314 us memFreeAll
   WHAT IT DOES: frees every slot of every region
   HOW: last region first; stops at a slot marked safe unless it is its region's last
   WAITS: no
   entry: the pools; exit: the pools (unreached) */
void memFreeAll(void) {
    s32 unused[3];
    s32 mask;
    s32 i;
    s32 next;
    MemorySlot *slots;

    mask = interruptsOff();
    for (i = gMemoryPoolCount; i != -1; i--) {
        slots = gMemoryPools[i].slots;
        next = 0;
        do {
            if ((next + slots)->flags == SLOT_USED) {
                memReleaseSlot(i, next);
            }
            if ((next + slots)->flags == SLOT_SAFE) {
                if (gMemoryPools[i].curSlots == 1) {
                    memReleaseSlot(i, next);
                } else {
                    testPrint("*** Slots still in use in region ***\n");
                    interruptsRestore(mask);
                    return;
                }
            }
            next = (next + slots)->next;
        } while (next != NO_SLOT);
    }
    interruptsRestore(mask);
}

/* @implements 0x80071440 us memFreeLater
   WHAT IT DOES: puts memory on the list of frees that wait
   HOW: with the current delay
   WAITS: no
   entry: the memory; exit: gPendingFrees */
void memFreeLater(void *data) {
    gPendingFrees[gPendingFreeCount].data = data;
    gPendingFrees[gPendingFreeCount].framesLeft = gFreeDelay;
    gPendingFreeCount++;
    if (gPendingFreeCount >= PENDING_FREES) {
        testPrint("\n*** mm Error *** ---> stbf stack too deep!\n");
    }
}

/* @implements 0x80071478 us memLock
   WHAT IT DOES: marks a used slot so that it cannot be freed
   HOW: sets the locked bit on the slot that starts there
   WAITS: no
   entry: the memory; exit: 1 when found, else 0 */
s32 memLock(void *data) {
    s32 next;
    s32 pool;
    MemorySlot *slots;
    s32 mask;

    mask = interruptsOff();
    pool = memPoolOf(data);
    slots = gMemoryPools[pool].slots;
    next = 0;
    do {
        if (data == (next + slots)->data) {
            if ((next + slots)->flags == SLOT_USED || (next + slots)->flags == SLOT_SAFE) {
                (next + slots)->flags |= SLOT_LOCKED;
                interruptsRestore(mask);
                return TRUE;
            }
        }
        next = (next + slots)->next;
    } while (next != NO_SLOT);
    interruptsRestore(mask);
    testPrint("\n*** mm Error *** ---> Can't fix the specified block.\n");
    return FALSE;
}

/* @implements 0x80071538 us memUnlock
   WHAT IT DOES: takes a slot's lock off
   HOW: clears the locked bit
   WAITS: no
   entry: the memory; exit: 1 when it was locked, else 0 */
s32 memUnlock(void *data) {
    s32 next;
    s32 pool;
    MemorySlot *slots;
    s32 mask;

    mask = interruptsOff();
    pool = memPoolOf(data);
    slots = gMemoryPools[pool].slots;
    next = 0;
    do {
        if (data == (next + slots)->data) {
            if ((next + slots)->flags & SLOT_LOCKED) {
                (next + slots)->flags ^= SLOT_LOCKED;
                interruptsRestore(mask);
                return TRUE;
            }
        }
        next = (next + slots)->next;
    } while (next != NO_SLOT);
    interruptsRestore(mask);
    testPrint("\n*** mm Error *** ---> Can't unfix the specified block.\n");
    return FALSE;
}

/* @implements 0x800715EC us memPoolOf
   WHAT IT DOES: which region an address is in
   HOW: tries the inner regions first; the main one holds the rest
   WAITS: no
   entry: address; exit: the region's index */
s32 memPoolOf(u8 *address) {
    s32 i;

    for (i = gMemoryPoolCount; i > 0; i--) {
        if ((u8 *) gMemoryPools[i].slots < address) {
            if (address < (u8 *) gMemoryPools[i].slots + gMemoryPools[i].size) {
                break;
            }
        }
    }
    return i;
}

/* @implements 0x8007164C us memReleaseSlot
   WHAT IT DOES: makes a slot free and joins it with free neighbours
   HOW: a slot joined into another goes back to the unused ones past curSlots
   WAITS: no
   entry: region, slot; exit: the region's slots */
void memReleaseSlot(s32 poolIndex, s32 slotIndex) {
    MemorySlot *slots;
    s32 next;
    MemorySlot *other;
    s32 prev;
    s32 after;

    slots = gMemoryPools[poolIndex].slots;
    next = (slotIndex + slots)->next;
    prev = (slotIndex + slots)->prev;
    (slotIndex + slots)->flags = SLOT_FREE;
    if (next != NO_SLOT) {
        other = &slots[next];
        if (other->flags == SLOT_FREE) {
            (slotIndex + slots)->size += other->size;
            after = other->next;
            (slotIndex + slots)->next = after;
            if (after != NO_SLOT) {
                slots[after].prev = slotIndex;
            }
            gMemoryPools[poolIndex].curSlots--;
            slots[gMemoryPools[poolIndex].curSlots].index = next;
        }
    }
    if (prev != NO_SLOT) {
        other = &slots[prev];
        if (other->flags == SLOT_FREE) {
            other->size += (slotIndex + slots)->size;
            after = (slotIndex + slots)->next;
            other->next = after;
            if (after != NO_SLOT) {
                slots[after].prev = prev;
            }
            gMemoryPools[poolIndex].curSlots--;
            slots[gMemoryPools[poolIndex].curSlots].index = slotIndex;
        }
    }
}

/* @implements 0x80071774 us memPoolSlots
   WHAT IT DOES: a region's slot table
   HOW: from its entry
   WAITS: no
   entry: region; exit: the table (unreached) */
MemorySlot *memPoolSlots(s32 pool) {
    return gMemoryPools[pool].slots;
}

/* @implements 0x8007178C us memTakeSlot
   WHAT IT DOES: marks a slot and cuts off what is larger than asked
   HOW: the rest becomes a slot of its own after it, from the unused ones
   WAITS: no
   entry: region, slot, size, the slot's new flags, the rest's flags, colour; exit: the rest's
   slot, or the slot itself when nothing was left over */
s32 memTakeSlot(s32 poolIndex, s32 slotIndex, s32 size, s32 used, s32 rest, u32 colour) {
    MemorySlot *slots;
    s32 index;
    s32 old;                            /* the size before, then the slot that came after */

    slots = gMemoryPools[poolIndex].slots;
    slots[slotIndex].flags = used;
    old = slots[slotIndex].size;
    slots[slotIndex].size = size;
    slots[slotIndex].colour = colour;
    if (size < old) {
        index = (gMemoryPools[poolIndex].curSlots + slots)->index;
        gMemoryPools[poolIndex].curSlots++;
        slots[index].data = slots[slotIndex].data + size;
        slots[index].size = old - size;
        slots[index].flags = rest;
        old = slots[slotIndex].next;
        slots[index].prev = slotIndex;
        slots[index].next = old;
        slots[slotIndex].next = index;
        if (old != NO_SLOT) {
            slots[old].prev = index;
        }
        return index;
    }
    return slotIndex;
}

/* @implements 0x80071850 us align16
   WHAT IT DOES: rounds an address up to 16 bytes
   HOW: by its remainder
   WAITS: no
   entry: address; exit: the rounded address */
u8 *align16(u8 *address) {
    s32 rest = (s32) address & 0xF;

    if (rest > 0) {
        address = address - rest + 16;
    }
    return address;
}

/* @implements 0x8007186C us align8
   WHAT IT DOES: rounds an address up to 8 bytes
   HOW: by its remainder
   WAITS: no
   entry: address; exit: the rounded address (unreached) */
u8 *align8(u8 *address) {
    s32 rest = (s32) address & 7;

    if (rest > 0) {
        address = address - rest + 8;
    }
    return address;
}

/* @implements 0x80071888 us align4
   WHAT IT DOES: rounds an address up to 4 bytes
   HOW: by its remainder
   WAITS: no
   entry: address; exit: the rounded address (unreached) */
u8 *align4(u8 *address) {
    s32 rest = (s32) address & 3;

    if (rest > 0) {
        address = address - rest + 4;
    }
    return address;
}

/* @implements 0x800718A4 us memCountColours
   WHAT IT DOES: counts the used slots of each colour, for a debug print that is compiled out
   HOW: up to 64 colours in the order met
   WAITS: no
   entry: the pools; exit: 0 (unreached) */
s32 memCountColours(void) {
    u32 colours[COLOURS];
    s32 counts[COLOURS];
    s32 i;
    s32 j;
    s32 n;
    s32 lost;                           /* slots that found no room */
    s32 next;
    u32 colour;
    MemorySlot *slot;

    lost = 0;
    for (n = 0; n < COLOURS; n++) {
        colours[n] = 0;
        counts[n] = 0;
    }
    for (i = 0; i < gMemoryPoolCount; i++) {
        slot = gMemoryPools[i].slots;
        do {
            if (slot->flags != SLOT_FREE && slot->colour != 0) {
                colour = slot->colour;
                for (j = 0; j < COLOURS && colour != colours[j] && colours[j] != 0; j++) {}
                if (j < COLOURS) {
                    colours[j] = colour;
                    counts[j]++;
                } else {
                    lost++;
                }
            }
            next = slot->next;
            if (next != NO_SLOT) {
                slot = &gMemoryPools[i].slots[slot->next];
            }
        } while (next != NO_SLOT);
    }
    for (n = 0; colours[n] != 0 && n < COLOURS; n++) {
        testPrint("Colour %x >> %d\n", colours[n], counts[n]);
    }
    if (lost != 0) {
        testPrint("Unable to record %d slots, colours overflowed table.\n", lost);
    }
    return 0;
}

/* @implements 0x80071A24 us memCountColour
   WHAT IT DOES: how many of the main region's slots have a colour
   HOW: all 1600 slots, used ones only
   WAITS: no
   entry: colour; exit: the count */
s32 memCountColour(u32 colour) {
    s32 i;
    s32 count;
    MemorySlot *slot;

    slot = gMemoryPools[0].slots;
    count = 0;
    for (i = 0; i < MAIN_POOL_SLOTS; i++) {
        if (slot->flags != SLOT_FREE && colour == slot->colour) {
            count++;
        }
        slot++;
    }
    return count;
}

/* @implements 0x80071AD8 us memCountNamedColours
   WHAT IT DOES: counts each of the named colours, for a debug print that is compiled out
   HOW: one count a colour
   WAITS: no
   entry: nothing; exit: nothing (unreached) */
void memCountNamedColours(void) {
    testPrint("RED %d\n", memCountColour(0xFF0000FF));
    testPrint("GREEN %d\n", memCountColour(0x00FF00FF));
    testPrint("BLUE %d\n", memCountColour(0x0000FFFF));
    testPrint("YELLOW %d\n", memCountColour(0xFFFF00FF));
    testPrint("MAGENTA %d\n", memCountColour(0xFF00FFFF));
    testPrint("CYAN %d\n", memCountColour(0x00FFFFFF));
    testPrint("WHITE %d\n", memCountColour(0xFFFFFFFF));
    testPrint("GREY %d\n", memCountColour(0x7F7F7FFF));
    testPrint("ORANGE %d\n\n", memCountColour(0xFF7F7FFF));
}

/* @implements 0x80071B54 us memPrintColours
   WHAT IT DOES: prints how many slots each named colour has
   HOW: on the debug print, over a half clear background
   WAITS: no
   entry: nothing; exit: nothing (unreached) */
void memPrintColours(void) {
    printSetBackground(0, 0, 0, 128);
    printText("RED %d\n", memCountColour(0xFF0000FF));
    printText("GREEN %d\n", memCountColour(0x00FF00FF));
    printText("BLUE %d\n", memCountColour(0x0000FFFF));
    printText("YELLOW %d\n", memCountColour(0xFFFF00FF));
    printText("MAGENTA %d\n", memCountColour(0xFF00FFFF));
    printText("CYAN %d\n", memCountColour(0x00FFFFFF));
    printText("WHITE %d\n", memCountColour(0xFFFFFFFF));
    printText("GREY %d\n", memCountColour(0x7F7F7FFF));
    printText("ORANGE %d\n\n", memCountColour(0xFF7F7FFF));
}

/* @implements 0x80071C74 us memWalkSlots
   WHAT IT DOES: walks every slot of every region, for a debug print that is compiled out
   HOW: in address order
   WAITS: no
   entry: the pools; exit: nothing (unreached) */
void memWalkSlots(void) {
    s32 i;
    s32 next;
    MemorySlot *slot;

    for (i = 0; i <= gMemoryPoolCount; i++) {
        slot = gMemoryPools[i].slots;
        do {
            testPrint("Region = %d\t loc = %x\t size = %x\t", i, slot->data, slot->size);
            switch (slot->flags) {
                case SLOT_FREE:
                    testPrint("FREE");
                    break;
                case SLOT_USED:
                    testPrint("ALLOCATED");
                    break;
                case SLOT_USED | SLOT_LOCKED:
                    testPrint("ALLOCATED,FIXED");
                    break;
            }
            testPrint("\n");
            next = slot->next;
            if (next != NO_SLOT) {
                slot = &gMemoryPools[i].slots[slot->next];
            }
        } while (next != NO_SLOT);
        testPrint("\n");
    }
}

/* @implements 0x80071CE8 us memWalkPools
   WHAT IT DOES: walks the regions, for a debug print that is compiled out
   HOW: last first
   WAITS: no
   entry: gMemoryPoolCount; exit: nothing (unreached) */
void memWalkPools(void) {
    s32 i;

    for (i = gMemoryPoolCount; i != -1; i--) {
        testPrint("Region number = %d\t", i);
        testPrint("maxSlots = %d\t", gMemoryPools[i].maxSlots);
        testPrint("slotsUsed = %d\t", gMemoryPools[i].curSlots);
        testPrint("loc = %x\t", gMemoryPools[i].slots);
        testPrint("size = %x\n", gMemoryPools[i].size);
    }
    testPrint("\n");
}
