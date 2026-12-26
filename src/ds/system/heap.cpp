/* heap.cpp: the game's memory.
   Main memory is one heap. A heap begins with the address of its end and a list of zones, each for blocks of up to a
   certain size; a zone is a chain of blocks, each with a head of 12 bytes. New memory comes from the block that fits
   best. Heaps lie one inside the other: a new one is cut from the end of the last free block of another and becomes part
   of it again when it is closed. The number a heap is known by may have its top four bits set.
   Beside it stands a small stack for memory that is given back at once in the opposite order. */
#include "ds.h"
#include "nitro.h"

#define BLOCK_USED 1
#define BLOCK_KEEP 2                            /* stays when its heap is emptied */
#define BLOCK_IS_HEAP 4                         /* a heap of its own, which is emptied before it is freed */

#define TAG_FREE 2                              /* what a free block and the last one are for */
#define TAG_END 3

typedef struct {
    s32 prev;                                   /* 00: from the block before to this one, 0 the first */
    s32 size;                                   /* 04: from this one to the next, 0 the last */
    u16 tag;                                    /* 08: what it is for */
    u16 flags;                                  /* 0A */
} Block;

typedef struct Zone {
    Block *first;
    struct Zone *next;
    u32 max;                                    /* the largest block that is taken here */
} Zone;

typedef struct Heap {
    u8 *end;                                    /* where the next heap begins */
    Zone zones[1];
} Heap;

typedef struct { u32 max; s32 size; } ZoneSize;

typedef struct StackBlock { u32 size; struct StackBlock *below; } StackBlock;

typedef struct {
    Heap *main;                                 /* 00 */
    u8 pad04[4];
    Heap *second;                               /* 08: tried when the wanted one is full */
    Heap *current;                              /* 0C */
    u8 *end, *start;                            /* 10, 14: of all memory */
} HeapState;

extern HeapState heapState;
extern OSMutex heapMutex;
extern Heap *heapList[10];                    /* the open heaps */
extern s32 heapNextTag;                          /* what the next new object is for */
extern u8 stackInHeap;                           /* the stack lies in a block of the heap */
extern u32 stackSize;                          /* its size */
extern StackBlock *stackBottom;                  /* its bottom */
extern StackBlock *stackTop;                  /* its top */

#define HEAP_ADDRESS(h) ((Heap *) ((u32) (h) & 0x0FFFFFFF))
#define BLOCK_AT(b, n) ((Block *) ((u8 *) (b) + (n)))
#define BLOCK_BEFORE(b, n) ((Block *) ((u8 *) (b) - (n)))

extern "C" {

BOOL isPowerOfTwo(u32 x);
s32 remainderS32(s32 a, s32 b);
void errorPrint(const char *text, s32 x, s32 y, s32 colour);
void errorClear(s32 colour);
void errorOpenScreen(void);

void *heapAlloc(s32 size, s32 tag);
void *heapAllocFull(s32 size, s32 align, s32 tag, Heap *heap);
void heapFree(void *p);
Heap *heapMake(u8 *start, u8 *end, s32 zones, ZoneSize *sizes);
void *zoneAlloc(Heap *heap, Zone *zone, s32 size, s32 align, s32 tag);
void blockFree(Block *b);
void blockShrink(void *p, s32 size);
BOOL heapForBlocks(Heap *heap, void (*visit)(Block *, void *), void *arg);
void blockFindLargest(Block *b, void *largest);
void *heapFind(Heap *heap, u32 size, s32 align, s32 tag);
void heapFreeUnlocked(void *p);
void heapPurgeUnlocked(Heap *heap);
void heapListClear(void);
void heapListAdd(Heap *heap);
void heapListRemove(Heap *heap);

/* @implements main:0201F818 ds stackInit */
void stackInit(u32 size, u8 inHeap)
{
    stackInHeap = inHeap;
    if (inHeap)
        stackBottom = (StackBlock *) heapAlloc(size, 0);
    else
        stackBottom = (StackBlock *) OS_GetArenaLo(4);
    stackSize = size;
    stackTop = stackBottom;
    stackTop->size = 0;
    stackTop->below = stackTop;
}

/* @implements main:0201F860 ds stackEnd */
void stackEnd(void)
{
    if (stackInHeap && stackBottom)
        heapFree(stackBottom);
    stackBottom = NULL;
}

/* @implements main:0201F888 ds stackAlloc */
void *stackAlloc(u32 size)
{
    StackBlock *top = stackTop;
    u32 used = top->size;
    u8 *data = (u8 *) (top + 1);
    StackBlock *b = (StackBlock *) (data + used);

    b->size = (size + 3) & ~3;
    b->below = stackTop;
    stackTop = b;
    return b + 1;
}

/* @implements main:0201F8B0 ds stackFree */
void stackFree(void *p)
{
    stackTop = ((StackBlock *) p)[-1].below;
}

/* @implements main:0201F8C0 ds heapInit
   takes all that the program leaves of main memory */
void heapInit(s32 zones, ZoneSize *sizes)
{
    void *hi;
    u8 *lo;
    s32 size;
    Heap *heap;

    OS_Init();
    hi = OS_GetArenaHi(0);
    heapState.start = (u8 *) OS_InitAlloc(0, OS_GetArenaLo(0), hi, 1);
    OS_SetArenaLo(0, heapState.start);
    lo = (u8 *) OS_GetArenaLo(0);
    size = (u8 *) OS_GetArenaHi(0) - lo;
    heapState.start = (u8 *) OS_AllocFromArenaLo(0, size, 32);
    heapState.end = heapState.start + size;
    heap = heapMake(heapState.start, heapState.end, zones, sizes);
    heapState.main = heap;
    heapState.current = heap;
    heapState.second = heap;
    OS_InitMutex(&heapMutex);
    heapListClear();
    heapListAdd(heapState.main);
}

/* @implements main:0201F940 ds heapPurge */
void heapPurge(Heap *heap)
{
    OS_LockMutex(&heapMutex);
    heapPurgeUnlocked(heap);
    OS_UnlockMutex(&heapMutex);
}

/* @implements main:0201F95C ds heapAlloc */
void *heapAlloc(s32 size, s32 tag)
{
    return heapAllocFull(size, 4, tag, NULL);
}

/* @implements main:0201F96C ds heapAllocAligned */
void *heapAllocAligned(s32 size, s32 align, s32 tag)
{
    return heapAllocFull(size, align, tag, NULL);
}

/* @implements main:0201F978 ds heapAllocOrStop
   when there is no memory it writes the reason on the screen and stays there */
void *heapAllocOrStop(s32 size, s32 align, s32 tag, Heap *heap)
{
    char text[100];
    u32 largest;
    void *p;

    p = heapFind(heap, size, align, tag);
    if (p == NULL)
        p = heapFind(heapState.second, size, align, tag);
    if (p == NULL) {
        errorOpenScreen();
        errorClear(0x7C00);
        snprintf(text, 100, "Alloc Failed (ID %d)\n", tag);
        errorPrint(text, 20, 62, 0x7FFF);
        largest = 0;
        if (!heapForBlocks(heap, blockFindLargest, &largest)) {
            errorPrint("Why: Heap Corruption!", 20, 82, 0x7FFF);
        } else if (size > largest) {
            errorPrint("Why: Ran out of memory!", 20, 82, 0x7FFF);
            snprintf(text, 100, "Req: %db [%dkb]\n", size, size >> 10);
            errorPrint(text, 20, 92, 0x7FFF);
            snprintf(text, 100, "Avail: %db [%dkb]\n", largest, largest >> 10);
            errorPrint(text, 20, 102, 0x7FFF);
        } else {
            errorPrint("Why: Unknown!", 20, 82, 0x7FFF);
        }
        for (;;)
            ;
    }
    return p;
}

/* @implements main:0201FA68 ds heapAllocFull */
void *heapAllocFull(s32 size, s32 align, s32 tag, Heap *heap)
{
    void *p;

    OS_LockMutex(&heapMutex);
    p = heapAllocOrStop(size, align, tag, heap);
    OS_UnlockMutex(&heapMutex);
    return p;
}

/* @implements main:0201FA94 ds heapAllocFromAny
   the first of several heaps that has room; without a heap in the list the result is not set */
void *heapAllocFromAny(s32 size, s32 align, s32 tag, Heap **heaps, u32 count)
{
    void *p;
    u32 i;

    OS_LockMutex(&heapMutex);
    for (i = 0; i < count; i++) {
        p = heapFind(*heaps, size, align, tag);
        if (p)
            break;
        heaps++;
    }
    OS_UnlockMutex(&heapMutex);
    return p;
}

/* @implements main:0201FAD8 ds heapFree */
void heapFree(void *p)
{
    OS_LockMutex(&heapMutex);
    heapFreeUnlocked(p);
    OS_UnlockMutex(&heapMutex);
}

/* @implements main:0201FAF4 ds heapResize */
void *heapResize(void *p, u32 size, Heap *heap)
{
    void *out;
    u32 old;

    OS_LockMutex(&heapMutex);
    old = ((Block *) p)[-1].size - sizeof(Block);
    if (size == old) {
        out = p;
    } else if (size < old) {
        blockShrink(p, size);
        out = p;
    } else {
        out = heapFind(heap, size, 4, ((Block *) p)[-1].tag);
        MI_CpuCopy8(p, out, size);
        if (((Block *) p)[-1].flags & BLOCK_KEEP) {
            ((Block *) p)[-1].flags |= BLOCK_KEEP;
            ((Block *) p)[-1].flags &= ~BLOCK_KEEP;
        }
        heapFreeUnlocked(p);
    }
    OS_UnlockMutex(&heapMutex);
    return out;
}

/* @implements main:0201FC20 ds heapClose
   gives a heap back to the one before it; FALSE if there is none. It is looked for from the present one on. */
BOOL heapClose(Heap *heap)
{
    u8 *stop;
    Heap *last, *parent, *closing, *h;
    Block *end, *b, *before, *next;

    OS_LockMutex(&heapMutex);
    parent = NULL;
    h = heapState.current;
    closing = h;
    if (heap)
        closing = heap;
    last = NULL;
    stop = heapState.end;
    while ((u8 *) h != stop) {
        if (h == closing) {
            parent = last;
            break;
        }
        last = h;
        h = (Heap *) h->end;
    }
    if (parent == NULL) {
        OS_UnlockMutex(&heapMutex);
        return FALSE;
    }

    b = (Block *) parent->end;
    b--;
    next = (Block *) closing->end;
    before = BLOCK_BEFORE(b, b->prev);
    parent->end = (u8 *) next;
    if (!(before->flags & BLOCK_USED))
        b = before;
    b->size = (u8 *) (next - 1) - (u8 *) b;
    b->tag = 0;
    b->flags = 0;
    end = next - 1;
    end->prev = b->size;
    heapListRemove(heap);
    OS_UnlockMutex(&heapMutex);
    return TRUE;
}

/* @implements main:0201FCA4 ds heapSetCurrent
   NULL is the main heap; returns the one before */
Heap *heapSetCurrent(Heap *heap)
{
    HeapState *state = &heapState;
    Heap *old = state->current;
    if (heap == NULL)
        heap = state->main;
    else
        heap = HEAP_ADDRESS(heap);
    state->current = heap;
    return old;
}

/* @implements main:0201FCC4 ds heapSetSecond
   returns the present heap, not the second one before */
Heap *heapSetSecond(Heap *heap)
{
    HeapState *state = &heapState;
    Heap *old = state->current;
    if (heap == NULL)
        heap = state->main;
    else
        heap = HEAP_ADDRESS(heap);
    state->second = heap;
    return old;
}

/* @implements main:0201FCE4 ds heapMakeIn
   a heap in memory of the caller's; -1 without memory */
u32 heapMakeIn(u8 *start, s32 size, s32 zones, ZoneSize *sizes)
{
    u32 heap = ~0;
    if (start)
        heap = (u32) heapMake(start, start + size, zones, sizes) | 0xF0000000;
    return heap;
}

/* @implements main:0201FD00 ds heapMakeInPlain */
u32 heapMakeInPlain(u8 *start, s32 size)
{
    return heapMakeIn(start, size, 0, NULL);
}

/* @implements main:0201FD0C ds heapGetLargest */
u32 heapGetLargest(Heap *heap)
{
    u32 largest = 0;
    OS_LockMutex(&heapMutex);
    heapForBlocks(heap, blockFindLargest, &largest);
    OS_UnlockMutex(&heapMutex);
    return largest;
}

/* @implements main:0201FD3C ds heapAllocLargest
   the largest free block but for some bytes that are left; NULL if it is smaller than those */
void *heapAllocLargest(u32 *sizeOut, s32 align, s32 leave, s32 tag, Heap *heap)
{
    u32 largest = 0;
    void *p;

    OS_LockMutex(&heapMutex);
    heapForBlocks(heap, blockFindLargest, &largest);
    p = NULL;
    if (largest > align + leave)
        p = heapAllocOrStop(largest - (align + leave), align, tag, heap);
    OS_UnlockMutex(&heapMutex);
    if (sizeOut)
        *sizeOut = largest;
    return p;
}

/* @implements main:0201FD90 ds heapNameNext
   told before some allocations what they are for; does nothing here */
void heapNameNext(s32 tag)
{
}

/* @implements main:0201FD94 ds heapKeep
   from now on the memory stays when its heap is emptied */
void heapKeep(void *p)
{
    OS_LockMutex(&heapMutex);
    ((Block *) p)[-1].flags |= BLOCK_KEEP;
    OS_UnlockMutex(&heapMutex);
}

/* @implements main:0201FDB4 ds heapLetGo */
void heapLetGo(void *p)
{
    OS_LockMutex(&heapMutex);
    ((Block *) p)[-1].flags &= ~BLOCK_KEEP;
    OS_UnlockMutex(&heapMutex);
}

/* @implements main:0201FDD4 ds objectNew
   operator new */
void *objectNew(u32 size)
{
    s32 tag = heapNextTag;
    heapNextTag = 1;
    return heapAllocFull(size, 4, tag, NULL);
}

/* @implements main:0201FDEC ds objectNewTagged */
void *objectNewTagged(u32 size, s32 tag)
{
    return heapAllocFull(size, 4, tag, NULL);
}

/* @implements main:0201FDFC ds arrayNew */
void *arrayNew(u32 size)
{
    s32 tag = heapNextTag;
    heapNextTag = 1;
    return heapAllocFull(size, 4, tag, NULL);
}

/* @implements main:0201FE14 ds arrayNewTagged */
void *arrayNewTagged(u32 size, s32 tag)
{
    return heapAllocFull(size, 4, tag, NULL);
}

/* @implements main:0201FE24 ds objectFree
   operator delete */
void objectFree(void *p)
{
    heapFree(p);
}

/* @implements main:0201FE2C ds arrayFree */
void arrayFree(void *p)
{
    heapFree(p);
}

/* the way from here to where a block's data lie on 32 bytes */
static inline s32 zonePad(u8 *at)
{
    return 32 - ((at + sizeof(Block) - heapState.start) & 31);
}

/* @implements main:0201FE34 ds zoneMake
   one free block and the end; returns the bytes it takes */
s32 zoneMake(Heap *heap, Zone *zone, u8 *at, ZoneSize *want)
{
    s32 pad = zonePad(at);
    s32 size, total;
    Block *b, *end;

    zone->first = (Block *) (at + pad);
    zone->max = want->max;
    size = want->size + 2 * sizeof(Block);
    total = size + pad;
    if (at + total > heap->end) {
        size -= (at + total) - heap->end;
        total = size + pad;
    }
    b = zone->first;
    b->prev = 0;
    b->size = size - sizeof(Block);
    b->flags = 0;
    b->tag = TAG_FREE;
    end = BLOCK_AT(b, b->size);
    end->prev = b->size;
    end->size = 0;
    end->flags = BLOCK_USED | BLOCK_KEEP;
    end->tag = TAG_END;
    return total;
}

/* @implements main:0201FE8C ds zoneMakeLast
   the zone for everything else, up to the end of the heap */
s32 zoneMakeLast(Heap *heap, Zone *zone, u8 *at, u8 *stop)
{
    s32 pad = zonePad(at);
    s32 size;
    Block *b, *end;

    zone->first = (Block *) (at + pad);
    zone->max = heapState.end - heapState.start;
    b = zone->first;
    size = stop - (u8 *) b;
    b->prev = 0;
    b->size = size - sizeof(Block);
    b->flags = 0;
    b->tag = TAG_FREE;
    end = BLOCK_AT(b, b->size);
    end->prev = b->size;
    end->size = 0;
    end->flags = BLOCK_USED | BLOCK_KEEP;
    end->tag = TAG_FREE;
    return pad + size;
}

/* @implements main:0201FED8 ds heapMake */
Heap *heapMake(u8 *start, u8 *end, s32 zones, ZoneSize *sizes)
{
    Heap *heap = (Heap *) start;
    Zone *zone;
    u8 *at;
    s32 i;

    MI_CpuFill8(start, 0, end - start);
    zone = heap->zones;
    heap->end = end;
    if (zones == 0) {
        at = (u8 *) (zone + 1);
    } else {
        at = (u8 *) (zone + (zones + 1));
        for (i = 0; i < zones; i++) {
            at += zoneMake(heap, zone, at, sizes);
            zone->next = zone + 1;
            zone++;
            sizes++;
        }
    }
    zoneMakeLast(heap, zone, at, end);
    zone->next = NULL;
    return heap;
}

/* @implements main:0201FF4C ds zoneAlloc
   the smallest block that is large enough. What aligning leaves in front goes to the block before, what is left behind
   becomes a block of its own if it has more than 256 bytes. */
void *zoneAlloc(Heap *heap, Zone *zone, s32 size, s32 align, s32 tag)
{
    Block *best = NULL;
    Block *b;
    s32 bestSize, skip, mask, need, bsize;

    size = (size + 3) & ~3;
    b = zone->first;
    bestSize = heapState.end - heapState.start + 1;
    bsize = b->size;
    need = size + sizeof(Block);
    mask = 0;
    if (isPowerOfTwo(align))
        mask = align - 1;
    while (bsize != 0) {
        if (!(b->flags & BLOCK_USED)) {
            s32 off = (u8 *) (b + 1) - heapState.start;
            s32 rest;
            if (mask)
                rest = off & mask;
            else
                rest = remainderS32(off, align);
            if (rest)
                rest = align - rest;
            if (need <= bsize - rest && bsize < bestSize) {
                bestSize = bsize;
                best = b;
                skip = rest;
            }
        }
        b = BLOCK_AT(b, b->size);
        bsize = b->size;
    }
    if (best) {
        if (skip) {
            Block *before = BLOCK_BEFORE(best, best->prev);
            Block *next;
            before->size += skip;
            next = BLOCK_AT(best, best->size);
            next->prev -= skip;
            best = BLOCK_AT(best, skip);
            best->prev = before->size;
            best->size = next->prev;
        }
        bsize = best->size;
        if (bsize > size + 0x100) {
            Block *rest;
            best->size = need;
            rest = BLOCK_AT(best, need);
            rest->prev = need;
            rest->size = bsize - rest->prev;
            rest->flags = 0;
            rest->tag = TAG_FREE;
            BLOCK_AT(best, bsize)->prev = rest->size;
        }
        best->flags = BLOCK_USED;
        best->tag = tag;
        MIi_CpuClear32(0, best + 1, size);
        return best + 1;
    }
    return NULL;
}

/* @implements main:02020054 ds blockFree
   joins it with its free neighbours */
void blockFree(Block *b)
{
    Block *before, *next;
    s32 size;

    b->tag = 0;
    before = BLOCK_BEFORE(b, b->prev);
    size = b->size;
    next = BLOCK_AT(b, size);
    if (before != b && !(before->flags & BLOCK_USED)) {
        if (!(next->flags & BLOCK_USED))
            size = next->size + (before->size + size);
        else {
            s32 all = before->size;
            all += size;
            size = all;
        }
        b = before;
    } else if (!(next->flags & BLOCK_USED)) {
        size += next->size;
    }
    b->flags = 0;
    b->size = size;
    b->tag = TAG_FREE;
    BLOCK_AT(b, b->size)->prev = size;
}

/* @implements main:020200A4 ds blockShrink
   the bytes behind go to the next block if it is free, or make one if they are more than 256 */
void blockShrink(void *p, s32 size)
{
    Block *data = (Block *) p;
    Block *next;
    s32 rest;
    Block *b, *made;
    s32 need, old;

    need = ((size + 3) & ~3) + sizeof(Block);
    old = data[-1].size;
    rest = old - need;

    if (rest == 0)
        return;
    b = data - 1;
    next = BLOCK_AT(b, old);
    if (next != b && !(next->flags & BLOCK_USED)) {
        Block *after = BLOCK_AT(next, next->size);
        if (after != next)
            after->prev += rest;
        data[-1].size -= rest;
        made = BLOCK_AT(b, data[-1].size);
        made->prev = need;
        made->size = next->size + rest;
        made->flags = 0;
        made->tag = TAG_FREE;
        return;
    }
    if (rest > 0x100) {
        made = BLOCK_AT(b, need);
        made->flags = data[-1].flags & ~BLOCK_USED;
        made->size = rest;
        made->prev = need;
        if (next != data - 1)
            next->prev = rest;
        data[-1].size = need;
    }
}

/* @implements main:0202012C ds heapForBlocks
   calls a function for every block; always TRUE */
BOOL heapForBlocks(Heap *heap, void (*visit)(Block *, void *), void *arg)
{
    Heap *h = heapState.current;
    Zone *zone;
    if (heap)
        h = HEAP_ADDRESS(heap);
    for (zone = h->zones; zone; zone = zone->next) {
        Block *b = zone->first;
        do {
            visit(b, arg);
            b = BLOCK_AT(b, b->size);
        } while (b->size != 0);
    }
    return TRUE;
}

/* @implements main:02020168 ds blockFindLargest */
void blockFindLargest(Block *b, void *largest)
{
    if (!(b->flags & BLOCK_USED)) {
        u32 size = b->size;
        if (size > *(u32 *) largest)
            *(u32 *) largest = size - sizeof(Block);
    }
}

/* @implements main:02020180 ds heapFind
   memory from the first zone that takes this size and has room, NULL if none has */
void *heapFind(Heap *heap, u32 size, s32 align, s32 tag)
{
    void *p;
    Heap *h = heapState.current;
    Zone *zone;
    if (heap)
        h = HEAP_ADDRESS(heap);
    for (zone = h->zones; zone; zone = zone->next) {
        if (size <= zone->max) {
            p = zoneAlloc(heap, zone, size, align, tag);
            if (p)
                break;
        }
    }
    return p;
}

/* @implements main:020201C8 ds heapFreeUnlocked */
void heapFreeUnlocked(void *p)
{
    if (p) {
        if (((Block *) p)[-1].flags & BLOCK_IS_HEAP) {
            heapPurgeUnlocked((Heap *) p);
            ((Block *) p)[-1].flags = 0;
        }
        blockFree((Block *) p - 1);
    }
}

#define BLOCK_CAN_GO(flags) (!((flags) & BLOCK_USED) || (((flags) & BLOCK_USED) && !((flags) & BLOCK_KEEP)))

/* @implements main:020201EC ds heapPurgeUnlocked
   frees every block but those that are to be kept, and joins what is free */
void heapPurgeUnlocked(Heap *heap)
{
    Heap *h = heapState.current;
    Zone *zone;
    if (heap)
        h = HEAP_ADDRESS(heap);
    for (zone = h->zones; zone; zone = zone->next) {
        Block *next, *b;
        b = zone->first;
        do {
            u16 flags = b->flags;
            next = BLOCK_AT(b, b->size);
            if (BLOCK_CAN_GO(flags)) {
                b->tag = TAG_FREE;
                b->flags = 0;
                flags = next->flags;
                if (BLOCK_CAN_GO(flags)) {
                    b->size += next->size;
                    BLOCK_AT(b, b->size)->prev = b->size;
                } else {
                    b = next;
                }
            } else {
                b = next;
            }
        } while (b->size != 0);
    }
}

/* @implements main:02020268 ds heapListClear */
void heapListClear(void)
{
    MI_CpuFill8(heapList, 0, sizeof(heapList));
}

/* @implements main:0202027C ds heapListAdd */
void heapListAdd(Heap *heap)
{
    s32 i;
    for (i = 0; i < 10; i++) {
        if (heapList[i] == NULL) {
            heapList[i] = heap;
            break;
        }
    }
}

/* @implements main:0202029C ds heapListRemove */
void heapListRemove(Heap *heap)
{
    s32 i;
    for (i = 0; i < 10; i++) {
        if (heap == heapList[i]) {
            heapList[i] = NULL;
            break;
        }
    }
}

/* Last in the file: the compiler does not take this setting back once it is given. */
#pragma opt_propagation off
/* @implements main:0201FB68 ds heapOpen
   cuts a heap of this size from the end of another. If there is no room it returns with the lock still held; and
   what is left of the first block goes to a free block before it at the wrong address (there never is one, since free
   neighbours are joined). */
Heap *heapOpen(Heap *from, u32 size)
{
    Heap *parent;
    Heap *heap;
    s32 prev;
    u32 total;
    BOOL found;
    u32 rest;
    Block *b, *before;
    u8 *data;

    OS_LockMutex(&heapMutex);
    parent = heapState.current;
    size += 0x28;
    if (from)
        parent = HEAP_ADDRESS(from);
    b = (Block *) parent->end;
    b--;
    prev = b->prev;
    total = 0;
    found = FALSE;
    while (prev != 0) {
        b = BLOCK_BEFORE(b, prev);
        if (b->flags & BLOCK_USED)
            break;
        total += b->size + sizeof(Block);
        if (total > size) {
            found = TRUE;
            break;
        }
        prev = b->prev;
    }
    if (!found)
        return NULL;

    size = b->size - size;                      /* what is over */
    rest = size;
    if (rest > 0x100) {
        before = BLOCK_BEFORE(b, b->prev);
        if (before == b || (before->flags & BLOCK_USED)) {
            s32 left = rest - sizeof(Block);
            b->size = left;
            b = BLOCK_AT(b, left);
            b->prev = left;
        } else {
            s32 left = before->size + rest;
            b = BLOCK_BEFORE(b, rest);
            before->size = left;
            b->prev = left;
        }
    }
    b->flags = BLOCK_USED | BLOCK_KEEP;
    b->size = 0;
    b->tag = TAG_END;
    b++;
    parent->end = (u8 *) b;
    heap = heapMake((u8 *) b, (u8 *) b + (total - rest), 0, NULL);
    heapListAdd(heap);
    OS_UnlockMutex(&heapMutex);
    return heap;
}

#undef rest

}
