/* spline.h: following a smooth path through the nodes of a level. */
#ifndef DS_SPLINE_H
#define DS_SPLINE_H
#include "ds.h"

/* A node as it lies in the level's file. */
typedef struct {
    s16 kind;                       /* 00 */
    s16 links;                      /* 02: its PathLinks, from the start of the nodes; 0 none */
    u8 f04[4];
    Vec pos;                        /* 08 */
    s32 id;                         /* 14 */
} PathNode;

typedef struct {
    s16 prevCount;                  /* 0 */
    s16 nextCount;                  /* 2 */
    s32 nodes[1];                   /* 4: first those before, then those after */
} PathLinks;

typedef struct {
    Vec pos;                        /* 00 */
    Vec back;                       /* 0C: against the way */
    Vec up;                         /* 18 */
    Vec side;                       /* 24 */
    fx32 length;                    /* 30: from the start of the path */
} SplineSample;

typedef struct {
    u8 closed;                      /* 00 */
    const u8 *base;                 /* 04: what the links count from */
    const PathNode *first;          /* 08: this and its links, */
    const PathNode **nodes;         /* 0C: or a list */
    fx32 *lengths;                  /* 10: the path up to each node */
    s32 count;                      /* 14: nodes, three more when it is closed */
    s32 segment;                    /* 18 */
    const PathNode *around[4];      /* 1C: the segment goes from the second to the third */
    s32 steps;                      /* 2C: samples in a segment */
    SplineSample *samples;          /* 30: of this segment */
} Spline;

extern "C" {
const PathNode *pathNodeGetPrev(const PathNode *self, s32 index, const u8 *base);
const PathNode *pathNodeGetNext(const PathNode *self, s32 index, const u8 *base);
s32 pathNodeCountPrev(const PathNode *self, const u8 *base);
s32 pathNodeCountNext(const PathNode *self, const u8 *base);
}

#endif
