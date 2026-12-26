/* trackfile.h: the file of a course's ground, cut into blocks, and what is made of it in memory. */
#ifndef TRACKFILE_H
#define TRACKFILE_H
#include "ds.h"

/* all offsets in it count from its own start */
typedef struct {
    u32 count;                                  /* 00: blocks */
    s32 blocks;                                 /* 04: offsets of the blocks */
    s32 textureFlags;                           /* 08: a u16 for every texture: the kind of ground it is */
    s32 f0C;
    s32 seen;                                   /* 10: for every block a row of bits, which blocks are seen from it */
    s32 seenSize;                               /* 14: words in a row */
    u32 textures;                               /* 18 */
    s32 texturePack;                            /* 1C */
    s32 tree;                                   /* 20: the blocks by place, see areaTree.cpp */
    s32 f24;
    s32 points;                                 /* 28: loose points, 12 bytes each; see WishWay in wishtrack.cpp */
    fx32 lowest;                                /* 2C: the lowest place of the course */
} TrackFile;

/* a triangle: three 10-bit numbers each for the corners, the texture places and the colours */
typedef struct {
    s16 texture;                                /* 00: bit 0: turned round; the rest: number of the texture */
    s16 normal[3];                              /* 02 */
    u32 corners;                                /* 08: bits 30-31: the axis along which the normal is longest */
    u32 uvs;                                    /* 0C */
    u32 colours;                                /* 10 */
} TrackTriangle;                                /* 0x14 */

typedef struct { u16 first, count; u32 flags; u32 cells; } TrackBatch;    /* triangles of one kind */

typedef struct {
    u32 flags;                                  /* 00: 80: there is water in it */
    u16 batches;                                /* 04 */
    u16 positionCount;                          /* 06 */
    u16 uvCount, colourCount;                   /* 08 */
    s32 triangles;                              /* 0C: offsets in the block */
    s32 cells;                                  /* 10: for each triangle the cells of the block it touches */
    s32 positions;                              /* 14: s16 x, y, z, 64 to a unit */
    s32 uvs;                                    /* 18: s16 s, t, 4096 to the whole texture */
    s32 colours;                                /* 1C: u16 */
    s32 list;                                   /* 20: the size of its display list; -1 not measured yet */
    Vec origin;                                 /* 24 */
    Vec move;                                   /* 30 */
    Vec min, size;                              /* 3C, 48: the box round it in the course */
    Vec boxMin, boxSize;                        /* 54, 60: the same from its origin */
    TrackBatch batch[1];                        /* 6C */
} TrackBlock;

/* the pictures of a course; the first stands for none */
typedef struct { void *texture; void *picture; } TrackPicture;
typedef struct { TrackFile *file; TrackPicture *pictures; } TrackDraw;

typedef struct { Vec min, size; } TrackBox;

#endif
