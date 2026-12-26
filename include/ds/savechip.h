/* savechip.h: files on the save chip (256 KB of flash). A file has a kind, 1 to 8, and a number; every kind has its own
   stretch of the chip, cut into places of one size. */
#ifndef SAVECHIP_H
#define SAVECHIP_H
#include "ds.h"

#define SAVE_MAGIC 0x464B5244                   /* "DRKF" */
#define SAVE_DELETED (-1)

/* what the last call came to, saveChip.error */
enum {
    SAVE_BUSY = 1, SAVE_OK = 2, SAVE_NO_CHIP = 3, SAVE_FAILED = 4, SAVE_NO_MEMORY = 6, SAVE_BAD_SIZE = 8,
    SAVE_DAMAGED = 0xD
};

/* the start of every file on the chip */
typedef struct {
    s32 what;                                   /* the data's kind, which gives its size */
    u16 id;                                     /* the file's number */
    u8 pad06[2];
    u32 magic;
    s32 serial;                                 /* grows with every file written; -1: deleted */
    s32 extra;                                  /* a word of whoever wrote it: the time of a ghost */
} SaveInfo;

typedef struct {
    u16 sum;                                    /* 00: of the data, all bytes added */
    u16 infoSum;                                /* 02: of the 0x14 bytes behind it */
    SaveInfo info;                              /* 04 */
} SaveHeader;                                   /* 0x18 */

typedef struct {
    u32 address;                                /* 00: on the chip */
    SaveHeader *header;                         /* 04: the copy below */
    SaveHeader copy;                            /* 08 */
} SaveEntry;                                    /* 0x20 */

/* the files of one kind */
typedef struct {
    s32 kind;
    s32 unused;                                 /* 04: set to 0 and not used */
    u32 count;
    SaveEntry *entries;
} SaveDir;                                      /* 0x10 */

typedef struct { u32 to; void *from; s32 size; u8 pad0C[4]; } SaveStep;
enum { SAVE_COPY = 2, SAVE_WRITE = 3, SAVE_STAMP = 4, SAVE_END = 5 };
typedef struct { s32 what; SaveStep step; } SaveCommand;        /* 0x14 */

/* a write under way: a list of commands worked off a little on each frame, through a copy of one page of the chip */
typedef struct {
    SaveCommand *commands;                      /* 00 */
    s32 room;                                   /* 04: how many more fit */
    u32 count;                                  /* 08 */
    SaveCommand *current;                       /* 0C */
    s8 *from;                                   /* 10: the copy under way: from, */
    s32 left;                                   /* 14: bytes left, */
    s32 offset;                                 /* 18: place in the page, */
    s32 page;                                   /* 1C: and the page; -1 after the end */
    s32 done, size;                             /* 20, 24: bytes copied, and all of them */
    s32 loaded;                                 /* 28: the page in the buffer, -1 none */
    BOOL writing;                               /* 2C */
    BOOL copying;                               /* 30 */
    s8 *buffer;                                 /* 34 */
    s32 lock;                                   /* 38: -1 none */
    u8 pad3C[0xC];
    s32 serial;                                 /* 48 */
} SaveJob;                                      /* 0x4C */

typedef struct {
    u32 pageSize;                               /* 00 */
    u32 totalSize;                              /* 04 */
    s32 unused;                                 /* 08: set to 0 and not used */
    s32 error;                                  /* 0C */
    void *spareA; s32 spareACounts[2];          /* 10: two pieces of memory that are given back with the rest of the work: */
    void *spareB; s32 spareBCounts[2];          /* 1C: nothing here ever takes them */
    s32 magic;                                  /* 28: what every file must hold; one more forgets them all */
    s32 badKind, badIndex;                      /* 2C, 30: the damaged file met last */
} SaveChip;                                     /* 0x34 */

#endif
