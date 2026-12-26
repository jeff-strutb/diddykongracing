/* surface.h: the ground and walls of a track as the collision sees them: areas full of triangles, the lines and balls
   that are tried against them, and the list of what they hit. */
#ifndef DS_SURFACE_H
#define DS_SURFACE_H
#include "ds.h"

/* what a group of triangles is good for */
#define SURFACE_DRIVE 0x400                     /* wheels stand on it, shadows fall on it */
#define SURFACE_WATER 0x20000

typedef struct {
    s16 texture;                                /* 00: its number doubled, -1 none; bit 0: corners 0 and 2 change places */
    Vec16 normal;                               /* 02 */
    u32 corners;                                /* 08: three numbers of 10 bits; on top the axis it faces: x, y, z */
    u32 texels;                                 /* 0C */
    u32 colours;                                /* 10 */
} Triangle;                                     /* 14 */

typedef struct {
    u16 first, count;                           /* 00: triangles */
    u32 flags;                                  /* 04 */
    u32 cells;                                  /* 08: which part of the area it lies in, as areaRayCells gives it */
} TriangleGroup;                                /* 0C */

/* one box of the track; a corner is 1/64 of its place, counted from the origin */
typedef struct {
    u32 flags;                                  /* 00 */
    u16 groupCount;                             /* 04 */
    u8 pad06[6];
    s32 triangles;                              /* 0C: from the start of the area, as the two below */
    s32 cells;                                  /* 10: a word for each triangle */
    s32 corners;                                /* 14 */
    u8 pad18[0xC];
    Vec origin;                                 /* 24 */
    Vec drawOrigin;                             /* 30: in 1/64 */
    Vec min, size;                              /* 3C */
    Vec gridMin, gridSize;                      /* 54: the box cut into cells */
    TriangleGroup group[1];                     /* 6C */
} Area;

typedef struct { void *file; } AreaTree;                       /* the file as trackfile.h has it; an Area is its TrackBlock */

typedef struct { Area *area; s32 number; } AreaHit;
typedef struct { s32 max, count; AreaHit hit[1]; } AreaHits;    /* max of them have room */

typedef struct { Vec from, to, way; } Ray;                      /* way: to less from */
typedef struct { Vec from, to, way; fx32 radius; } Ball;        /* a ball that moves along a line */
typedef struct { Vec min, max; } Box;

typedef struct {
    const Triangle *triangle;                   /* 00 */
    Area *area;                                 /* 04 */
    Vec16 normal;                               /* 08 */
    Vec line[2];                                /* 10: from and to of what hit it */
    s64 when;                                   /* 28: the part of the line before the hit, 32 bits behind the point */
    u32 flags;                                  /* 30: of the group */
    u32 cells;                                  /* 34 */
} SurfaceHit;                                   /* 38 */

typedef BOOL (*SurfaceTest)(u32 flags);

/* the hits by order of time; max of them have room */
typedef struct {
    SurfaceTest wanted;                         /* 00 */
    s16 max, count;                             /* 04 */
    s64 nearest;                                /* 08 */
    SurfaceHit hit[1];                          /* 10 */
} SurfaceHits;

#endif
