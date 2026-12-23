/* memory.c: the allocator. Each piece of memory has a colour that says who asked for it, and is known by
 * its address, so that a free of something else, or of the same twice, does nothing, as it did on the
 * cartridge. Freed memory can wait a few ticks before it is given back. There are no chosen places and
 * no locks. The game's thread alone calls these.
 *
 * There are two kinds. What memAlloc gives is part of a race's state: it all lies in one stretch, with
 * everything that says what is free in it, so that a network race can copy it and put it back
 * (src/net/racestate.c). What memAllocOutside gives is the host's own, each piece by itself: sound, the
 * display lists, the race's display, the weather.
 */
#include "game.h"
#include "racestate.h"
#include "netrace.h"
#include <stdlib.h>
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#endif

/* ---- the race's own memory ---- */

#define STRETCH ((size_t) 256 << 20)    /* only as much of it is real as was ever used */
#define PIECE_LEAST 64
#define LISTS 28                        /* of what is free, by size: 64 bytes and up, 128 and up... */
#define USED 0x4D454D55u                /* a piece's mark */
#define FREE 0x4D454D46u

/* what lies in front of each piece. Pieces lie one behind the other without gaps */
typedef struct Piece {
    u32 mark;
    u32 colour;                         /* who asked for it */
    size_t room;                        /* bytes from here to the next piece */
    size_t size;                        /* what was asked for */
    struct Piece *before;               /* the piece that lies before it, NULL for the first */
    struct Piece *next;                 /* free: in its list; freed and waiting: in that one */
    struct Piece *prev;                 /* free: in its list */
    s32 ticksLeft;                      /* freed: until it is given back; 0: in use */
} Piece;

#define PIECE_HEAD ((sizeof(Piece) + 15) & ~(size_t) 15)
#define PIECE_DATA(piece) ((u8 *) (piece) + PIECE_HEAD)

OUTSIDE_RACE static u8 *gStretch;       /* where it is; NULL: all memory is the host's own */
static size_t gStretchUsed;             /* bytes from its start to the end of the last piece */
static Piece *gPieceLast;
static Piece *gPiecesFree[LISTS];
static Piece *gPiecesWaiting;           /* freed, and not given back yet */
extern s32 gFreeDelay;                  /* the console's frames freed memory waits; 0 frees at once */

/* A build that looks for reads and writes in the wrong place (-fsanitize=address) is told what of the
 * stretch may be touched: what was asked for and is not given back yet, and no byte beside it. UNWATCHED
 * are the functions here that read what lies in front of the pieces; in every other build all this is nothing.
 * It stands on a line of its own: tools/fork.py --protos leaves out a function whose line begins with it */
#if __has_feature(address_sanitizer)
#define UNWATCHED __attribute__((no_sanitize("address")))

OUTSIDE_RACE static size_t gStretchMost;    /* the most that was ever in use */

static void stretchForbid(const void *from, size_t size) {
    __asan_poison_memory_region(from, size);
}

static void stretchAllow(const void *from, size_t size) {
    __asan_unpoison_memory_region(from, size);
}
#else
#define UNWATCHED
#define stretchForbid(from, size) ((void) 0)
#define stretchAllow(from, size) ((void) 0)
#endif

/* the list a free piece of that many bytes is in */
static s32 pieceList(size_t room) {
    s32 list;

    list = 0;
    while (list < LISTS - 1 && room >= (size_t) PIECE_LEAST * 2 << list) {
        list++;
    }
    return list;
}

UNWATCHED
static Piece *pieceAfter(Piece *piece) {
    return piece == gPieceLast ? NULL : (Piece *) ((u8 *) piece + piece->room);
}

UNWATCHED
static void pieceTake(Piece *piece) {
    if (piece->prev != NULL) {
        piece->prev->next = piece->next;
    } else {
        gPiecesFree[pieceList(piece->room)] = piece->next;
    }
    if (piece->next != NULL) {
        piece->next->prev = piece->prev;
    }
}

UNWATCHED
static void piecePut(Piece *piece) {
    Piece **list;

    list = &gPiecesFree[pieceList(piece->room)];
    piece->mark = FREE;
    piece->prev = NULL;
    piece->next = *list;
    if (*list != NULL) {
        (*list)->prev = piece;
    }
    *list = piece;
}

/* a piece in use: what was asked for may be touched, what lies in front of it and behind it may not */
UNWATCHED
static void pieceFence(Piece *piece) {
    stretchForbid(piece, PIECE_HEAD);
    stretchForbid(PIECE_DATA(piece) + piece->size, piece->room - PIECE_HEAD - piece->size);
}

/* the piece that begins there, NULL when none in use does */
UNWATCHED
static Piece *pieceFind(const u8 *data) {
    Piece *piece;

    if (gStretch == NULL || data < gStretch + PIECE_HEAD || data >= gStretch + gStretchUsed ||
        ((size_t) (data - gStretch) & 15) != 0) {
        return NULL;
    }
    piece = (Piece *) (data - PIECE_HEAD);
    return piece->mark == USED ? piece : NULL;
}

/* room for size bytes, cut from the first free piece that is large enough, or behind the last */
UNWATCHED
static Piece *pieceNew(size_t size) {
    Piece *piece;
    Piece *rest;
    Piece *after;
    size_t room;
    s32 list;

    room = PIECE_HEAD + ((size + 15) & ~(size_t) 15);
    if (room < PIECE_LEAST) {
        room = PIECE_LEAST;
    }
    piece = NULL;
    for (list = pieceList(room); list < LISTS && piece == NULL; list++) {
        for (piece = gPiecesFree[list]; piece != NULL && piece->room < room; piece = piece->next) {}
    }
    if (piece == NULL) {
        if (room > STRETCH - gStretchUsed) {
            return NULL;
        }
        piece = (Piece *) (gStretch + gStretchUsed);
        piece->before = gPieceLast;
        piece->room = room;
        gPieceLast = piece;
        gStretchUsed += room;
#if __has_feature(address_sanitizer)
        if (gStretchUsed > gStretchMost) {
            gStretchMost = gStretchUsed;
        }
#endif
    } else {
        pieceTake(piece);
        if (piece->room >= room + PIECE_HEAD + PIECE_LEAST) {
            after = pieceAfter(piece);
            rest = (Piece *) ((u8 *) piece + room);
            rest->room = piece->room - room;
            rest->before = piece;
            piece->room = room;
            if (after != NULL) {
                after->before = rest;
            } else {
                gPieceLast = rest;
            }
            piecePut(rest);
        }
    }
    stretchAllow(piece, piece->room);
    memset(PIECE_DATA(piece), 0, piece->room - PIECE_HEAD);
    piece->mark = USED;
    piece->next = NULL;
    piece->prev = NULL;
    piece->ticksLeft = 0;
    return piece;
}

/* gives a piece back, as one with what is free beside it; behind the last one there is nothing */
UNWATCHED
static void pieceRelease(Piece *piece) {
    Piece *other;

    soundForget(PIECE_DATA(piece), piece->size);    /* the mixer writes to it no more */
    stretchForbid(piece, piece->room);
    piece->mark = 0;
    other = pieceAfter(piece);
    if (other != NULL && other->mark == FREE) {
        pieceTake(other);
        if (other == gPieceLast) {
            gPieceLast = piece;
        }
        piece->room += other->room;
        other->mark = 0;
        other = pieceAfter(piece);
        if (other != NULL) {
            other->before = piece;
        }
    }
    other = piece->before;
    if (other != NULL && other->mark == FREE) {
        pieceTake(other);
        other->room += piece->room;
        if (piece == gPieceLast) {
            gPieceLast = other;
        }
        piece = other;
        other = pieceAfter(piece);
        if (other != NULL) {
            other->before = piece;
        }
    }
    if (piece == gPieceLast) {
        gStretchUsed = (u8 *) piece - gStretch;
        gPieceLast = piece->before;
        piece->mark = 0;
    } else {
        piecePut(piece);
    }
}

/* The stretch, for who copies it (racestate.c): where it is and how much of it is in use */
u8 *memStretch(size_t *used) {
    *used = gStretchUsed;
    return gStretch;
}

/* memStretchWatch
   WHAT IT DOES: lets the stretch be copied as a whole in a build that watches each piece of it
   HOW: a copy that was put back has other pieces, so all are fenced in anew. Nothing in every other build
   entry: FALSE before the copying, TRUE after it; exit: what may be touched */
UNWATCHED
void memStretchWatch(s32 watch) {
#if __has_feature(address_sanitizer)
    Piece *piece;

    if (gStretch == NULL) {
        return;
    }
    if (!watch) {
        stretchAllow(gStretch, gStretchMost);
        return;
    }
    stretchForbid(gStretch + gStretchUsed, gStretchMost - gStretchUsed);
    for (piece = gPieceLast; piece != NULL; piece = piece->before) {
        if (piece->mark == USED) {
            pieceFence(piece);
        } else {
            stretchForbid(piece, piece->room);
        }
    }
#else
    (void) watch;
#endif
}

/* ---- memory outside of it ---- */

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

OUTSIDE_RACE static MemoryBlock *gMemoryTree;
OUTSIDE_RACE static MemoryBlock *gMemoryWaiting;     /* freed, and not given back yet */
OUTSIDE_RACE static u32 gMemoryRank = 1;
OUTSIDE_RACE static void **gShown;       /* what drawing a network race loaded */
OUTSIDE_RACE static s32 gShownCount;
OUTSIDE_RACE static s32 gShownRoom;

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
   HOW: the stretch is the host's, and as long as nothing is written to it takes no memory. A build that
   looks for reads and writes in the wrong place (-fsanitize=address) has it only in a run that is for the
   network game (DKR_NETTEST, DKR_NETPLAY), which cannot go back without it. In all others each piece is
   the host's own there, for the host also notices a use long after the free
   WAITS: no
   entry: nothing; exit: the stretch, the free delay (2 frames) */
void memInit(void) {
#if __has_feature(address_sanitizer)
    if (getenv("DKR_NETTEST") != NULL || getenv("DKR_NETPLAY") != NULL) {
        gStretch = calloc(1, STRETCH);
        stretchForbid(gStretch, STRETCH);
    }
#else
    gStretch = calloc(1, STRETCH);
#endif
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

/* memWhose
   WHAT IT DOES: which piece of the race's memory a byte lies in, for finding faults
   entry: how far the byte is into the stretch; exit: how far it is into the piece, and who asked for that */
UNWATCHED
size_t memWhose(size_t at, u32 *colour, size_t *size) {
    Piece *piece;

    for (piece = gPieceLast; piece != NULL && (u8 *) piece > gStretch + at; piece = piece->before) {}
    if (piece == NULL) {
        return 0;
    }
    *colour = piece->colour;
    *size = piece->size;
    return gStretch + at - PIECE_DATA(piece);
}

/* the run stops here with a message: a size gone wrong is the likely reason, and nothing would work
   after it */
static void memNone(size_t size, u32 colour) {
    fprintf(stderr, "dkr: no memory for %zu bytes (colour %08X)\n", size, colour);
    abort();
}

/* What drawing a network race loads, such as a picture that is shown for the first time, is not in the
   race's state, and nobody is left who knows it when the race has gone on. It stays until the race ends
   entry: size, colour; exit: the memory */
static void *memAllocShown(size_t size, u32 colour) {
    void *data;
    s32 room;

    data = memAllocOutside(size, colour);
    if (gShownCount == gShownRoom) {
        room = gShownRoom * 2 + 64;
        gShown = realloc(gShown, room * sizeof(*gShown));
        if (gShown == NULL) {
            memNone(room * sizeof(*gShown), colour);
        }
        gShownRoom = room;
    }
    gShown[gShownCount++] = data;
    return data;
}

/* memFreeShown
   WHAT IT DOES: frees what drawing a network race loaded: the race is over
   entry: the list; exit: empty */
void memFreeShown(void) {
    while (gShownCount > 0) {
        memFree(gShown[--gShownCount]);
    }
}

/* @implements 0x80070D10 us memAlloc
   WHAT IT DOES: allocates memory that is part of a race's state
   HOW: from the stretch. What is asked for while a network race is only being drawn is not of its state
   WAITS: no
   entry: size, colour; exit: the memory, zero, on a multiple of 16 */
UNWATCHED
void *memAlloc(size_t size, u32 colour) {
    Piece *piece;

    if (gStretch == NULL) {
        return memAllocOutside(size, colour);
    }
    if (netRaceIsShowing()) {
        return memAllocShown(size, colour);
    }
    piece = size < STRETCH ? pieceNew(size) : NULL;
    if (piece == NULL) {
        memNone(size, colour);
    }
    piece->size = size;
    piece->colour = colour;
    pieceFence(piece);
    return PIECE_DATA(piece);
}

/* memAllocOutside
   WHAT IT DOES: allocates memory that is no part of a race's state: a network race that goes back some
   ticks leaves it as it is
   HOW: from the host
   entry: size, colour; exit: the memory, zero, on a multiple of 16 */
void *memAllocOutside(size_t size, u32 colour) {
    MemoryBlock *block;

    block = size < (size_t) 1 << 32 ? calloc(1, HEAD_SIZE + size) : NULL;
    if (block == NULL) {
        memNone(size, colour);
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
UNWATCHED
void memSetFreeDelay(s32 frames) {
    MemoryBlock *block;
    Piece *piece;

    gFreeDelay = frames;
    if (frames == 0) {
        while (gPiecesWaiting != NULL) {
            piece = gPiecesWaiting;
            gPiecesWaiting = piece->next;
            pieceRelease(piece);
        }
        while (gMemoryWaiting != NULL) {
            block = gMemoryWaiting;
            gMemoryWaiting = block->nextWaiting;
            memRelease(block);
        }
    }
}

/* @implements 0x80071140 us memFree
   WHAT IT DOES: frees memory, at once or after the free delay
   HOW: by gFreeDelay. What was never given, what waits already and NULL are left alone
   WAITS: no
   entry: the memory; exit: nothing */
UNWATCHED
void memFree(void *data) {
    MemoryBlock *block;
    Piece *piece;

    piece = pieceFind(data);
    if (piece != NULL) {
        if (piece->ticksLeft != 0) {
            return;
        }
        if (gFreeDelay == 0) {
            pieceRelease(piece);
        } else {
            piece->ticksLeft = tickCount(gFreeDelay);
            piece->next = gPiecesWaiting;
            gPiecesWaiting = piece;
        }
        return;
    }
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

/* gives back what of the race's memory has waited long enough */
UNWATCHED
static void piecesTickFrees(void) {
    Piece **link;
    Piece *piece;

    link = &gPiecesWaiting;
    while (*link != NULL) {
        piece = *link;
        piece->ticksLeft--;
        if (piece->ticksLeft == 0) {
            *link = piece->next;
            pieceRelease(piece);
        } else {
            link = &piece->next;
        }
    }
}

/* memTickFreesRace
   WHAT IT DOES: as memTickFrees, for the race's own memory alone: part of each tick of a network race
   entry: the list of what waits; exit: the same, counted down */
void memTickFreesRace(void) {
    piecesTickFrees();
}

/* @implements 0x80071198 us memTickFrees
   WHAT IT DOES: once a tick, gives back what has waited long enough
   HOW: counts each one down; in a network race the race's own memory has had its turn
   WAITS: no
   entry: the lists of what waits; exit: the same, counted down */
void memTickFrees(void) {
    MemoryBlock **link;
    MemoryBlock *block;

    if (!netRaceIsOn()) {
        piecesTickFrees();
    }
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
