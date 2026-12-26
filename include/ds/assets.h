/* assets.h: packs of data files, and the lists of files that need not be in them. */
#ifndef DS_ASSETS_H
#define DS_ASSETS_H
#include "ds.h"

enum { ASSETS_ONE, ASSETS_TWO };

/* Files that a level's list names but that this race has no use for: gather() puts them in, twice, first only counting.
   Two lists side by side; the second is not of the packs. */
typedef struct AssetList {
    virtual void gather();                      /* +00 */
    s32 *one, *two;                             /* 04, 08: sorted by number */
    u32 oneCount, twoCount;                     /* 0C, 10 */
    s32 oneCut, twoCut;                         /* 14, 18: how many were taken out again */
} AssetList;                                    /* 1C bytes */

/* The files of one .lev list, unpacked behind each other. The data begins with the numbers of the files (u16), then
   where each lies, then its size. */
typedef struct {
    u16 count;                                  /* 00: in the list */
    u16 loaded;                                 /* 02: of them taken */
    u8 *data;                                   /* 04 */
    void *vram;                                 /* 08: where a file is held while it is unpacked */
    u32 vramSize;                               /* 0C */
    AssetList *skip;                            /* 10 */
    u32 size;                                   /* 14 */
    u32 unpackedSize;                           /* 18 */
    u32 packedSize;                             /* 1C */
    fx32 progress;                              /* 20: 0 to 1 */
    s16 *list;                                  /* 24: the .lev file: a count and so many numbers */
    void *fileTable;                            /* 28 */
    u8 own : 1;                                 /* 2C: the memory is its own */
    u8 isLoaded : 1;
    u8 ready : 1;
} AssetPack;                                    /* 30 bytes */

#endif
