/* collider.h: the shapes objects run into each other with, and the list of all of them. */
#ifndef DS_COLLIDER_H
#define DS_COLLIDER_H
#include "ds.h"

/* A time within a frame, 32 bits behind the point. */
typedef s64 HitTime;
#define HIT_NEVER (-0x100000000LL)                      /* -1 */

struct Collider {
    virtual void getSize(Vec16 *size);          /* +00: half the size of its box */
    virtual HitTime hit(Collider *other);       /* +04: when it runs into the other */
    virtual HitTime hitByBall(Collider *ball);  /* +08 */
    Collider *prev;                 /* 04 */
    Collider *next;                 /* 08 */
    Vec from;                       /* 0C: the way of this frame */
    Vec to;                         /* 18 */
    fx32 mass;                      /* 24: one at first */
    u32 flags;                      /* 28: 1 off, 2 is told but stops nobody */
    u32 owner;                      /* 2C: the number of its object */
    s32 kind;                       /* 30 */
    u8 pad34[4];
    u32 mask[1];                    /* 38: the kinds it runs into, a bit for each, from 1 up */
    fx32 radius;                    /* 3C */
    fx32 height;                    /* 40: of a cylinder */
};

typedef struct {
    Collider *head;                 /* 00 */
    Collider *tail;                 /* 04 */
    s16 length;                     /* 08 */
    u8 pad0A[2];
    s16 count;                      /* 0C */
    s16 axes[2];                    /* 0E: the two the search goes along: 0 x, 1 y, 2 z */
    s16 left[3];                    /* 12: how many each axis leaves with a neighbour */
} ColliderList;

#endif
