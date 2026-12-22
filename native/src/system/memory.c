/* memory.c: the allocator. Each piece of memory is one of the host's, with a colour that says who asked
 * for it; all are known by their address, so that a free of something else, or of the same twice, does
 * nothing, as it did on the cartridge. Freed memory can wait a few ticks before it is given back. There
 * are no regions inside the memory, no chosen places and no locks: nothing runs out of room here.
 * The game's thread alone calls these.
 */
#include "game.h"
#include <stdlib.h>

/* what lies in front of each piece: a multiple of 16 bytes, for the piece begins on one. All pieces
 * hang in one tree, ordered by their addresses and kept level by the ranks, which are by chance */
typedef struct MemoryBlock {
    struct MemoryBlock *before;         /* those at lower addresses */
    struct MemoryBlock *after;
    struct MemoryBlock *nextWaiting;
    size_t size;
    u32 rank;                           /* never above that of the block it hangs from */
    u32 colour;                         /* who asked for it */
    s32 ticksLeft;                      /* freed: until it is given back; 0: in use */
} MemoryBlock;

#define HEAD_SIZE ((sizeof(MemoryBlock) + 15) & ~(size_t) 15)
#define DATA_OF(block) ((u8 *) (block) + HEAD_SIZE)

static MemoryBlock *gMemoryTree;
static MemoryBlock *gMemoryWaiting;     /* freed, and not given back yet */
static u32 gMemoryRank = 1;
extern s32 gFreeDelay;                  /* the console's frames freed memory waits; 0 frees at once */

/* the piece that begins there, NULL when none does */
static MemoryBlock *memFind(const u8 *data) {
    MemoryBlock *block;

    block = gMemoryTree;
    while (block != NULL && DATA_OF(block) != data) {
        block = data < DATA_OF(block) ? block->before : block->after;
    }
    return block;
}

/* hangs a new piece into the tree: above the first on its way down with a lower rank, whose own tree is
   parted into what lies before the new one and what lies after it */
static void memAdd(MemoryBlock *block) {
    MemoryBlock **link;
    MemoryBlock **before;
    MemoryBlock **after;
    MemoryBlock *other;

    gMemoryRank ^= gMemoryRank << 13;
    gMemoryRank ^= gMemoryRank >> 17;
    gMemoryRank ^= gMemoryRank << 5;
    block->rank = gMemoryRank;
    link = &gMemoryTree;
    while (*link != NULL && (*link)->rank >= block->rank) {
        link = block < *link ? &(*link)->before : &(*link)->after;
    }
    other = *link;
    *link = block;
    before = &block->before;
    after = &block->after;
    while (other != NULL) {
        if (other < block) {
            *before = other;
            before = &other->after;
            other = other->after;
        } else {
            *after = other;
            after = &other->before;
            other = other->before;
        }
    }
    *before = NULL;
    *after = NULL;
}

/* takes a piece out of the tree, what hung from it joined in its place, and gives it to the host */
static void memRelease(MemoryBlock *block) {
    MemoryBlock **link;
    MemoryBlock *before;
    MemoryBlock *after;

    link = &gMemoryTree;
    while (*link != block) {
        link = block < *link ? &(*link)->before : &(*link)->after;
    }
    before = block->before;
    after = block->after;
    while (before != NULL && after != NULL) {
        if (before->rank >= after->rank) {
            *link = before;
            link = &before->after;
            before = before->after;
        } else {
            *link = after;
            link = &after->before;
            after = after->before;
        }
    }
    *link = before != NULL ? before : after;
    soundForget(DATA_OF(block), block->size);   /* the mixer writes to it no more */
    free(block);
}

/* @implements 0x80070B30 us memInit
   WHAT IT DOES: sets the allocator up
   HOW: only the free delay; the memory is the host's
   WAITS: no
   entry: nothing; exit: the free delay (2 frames) */
void memInit(void) {
    memSetFreeDelay(2);
}

/* @implements 0x80070C9C us memAllocSafe
   WHAT IT DOES: allocates memory
   HOW: the same as memAlloc, which never fails either
   WAITS: no
   entry: size, colour; exit: the memory, zero, on a multiple of 16 */
void *memAllocSafe(size_t size, u32 colour) {
    return memAlloc(size, colour);
}

/* @implements 0x80070D10 us memAlloc
   WHAT IT DOES: allocates memory
   HOW: from the host. When the host has none the run stops here with a message: a size gone wrong is
   the likely reason, and nothing would work after it
   WAITS: no
   entry: size, colour; exit: the memory, zero, on a multiple of 16 */
void *memAlloc(size_t size, u32 colour) {
    MemoryBlock *block;

    block = size < (size_t) 1 << 32 ? calloc(1, HEAD_SIZE + size) : NULL;
    if (block == NULL) {
        fprintf(stderr, "dkr: no memory for %zu bytes (colour %08X)\n", size, colour);
        abort();
    }
    block->size = size;
    block->colour = colour;
    memAdd(block);
    return DATA_OF(block);
}

/* @implements 0x800710B0 us memSetFreeDelay
   WHAT IT DOES: says how long freed memory waits; with 0 everything waiting is given back now
   HOW: code may look at an object it freed until the frame is over, so frees usually wait
   WAITS: no
   entry: the console's frames; exit: gFreeDelay */
void memSetFreeDelay(s32 frames) {
    MemoryBlock *block;

    gFreeDelay = frames;
    if (frames == 0) {
        while (gMemoryWaiting != NULL) {
            block = gMemoryWaiting;
            gMemoryWaiting = block->nextWaiting;
            memRelease(block);
        }
    }
}

/* @implements 0x80071140 us memFree
   WHAT IT DOES: frees memory, at once or after the free delay
   HOW: by gFreeDelay. What memAlloc did not give, what waits already and NULL are left alone
   WAITS: no
   entry: the memory; exit: nothing */
void memFree(void *data) {
    MemoryBlock *block;

    block = memFind(data);
    if (block == NULL || block->ticksLeft != 0) {
        return;
    }
    if (gFreeDelay == 0) {
        memRelease(block);
    } else {
        block->ticksLeft = tickCount(gFreeDelay);
        block->nextWaiting = gMemoryWaiting;
        gMemoryWaiting = block;
    }
}

/* @implements 0x80071198 us memTickFrees
   WHAT IT DOES: once a tick, gives back what has waited long enough
   HOW: counts each one down
   WAITS: no
   entry: the list of what waits; exit: the same, counted down */
void memTickFrees(void) {
    MemoryBlock **link;
    MemoryBlock *block;

    link = &gMemoryWaiting;
    while (*link != NULL) {
        block = *link;
        block->ticksLeft--;
        if (block->ticksLeft == 0) {
            *link = block->nextWaiting;
            memRelease(block);
        } else {
            link = &block->nextWaiting;
        }
    }
}
