/* pickup.h: the things that lie on a course and act when a racer touches them: balloons, keys, and what racers drop. */
#ifndef PICKUP_H
#define PICKUP_H
#include "courseobject.h"

/* a racer as such a thing sees him */
typedef struct {
    u8 pad00[0x10];
    s32 id;                                     /* 010 */
    u8 pad14[0xC];
    Vec pos;                                    /* 020 */
    u8 pad2C[0x7D];
    u8 seesNear;                                /* 0A9 */
    u8 padAA[0x17];
    u8 frozen;                                  /* 0C1 */
    u8 padC2[0x1C2];
    u32 hitFlags;                               /* 284: by what he was hit in this frame */
    s32 hitTime;                                /* 288 */
    CourseObject *hitBy;                        /* 28C */
    u8 pad290[0x600];
    u8 hasBalloon;                              /* 890 */
    u8 pad891[0x1B];
    s32 machine;                                /* 8AC: the number of the machine that steers him */
} PickupRacer;

/* the second base of such things: what they look and sound like */
typedef struct {
    const void *vt;
    void *material;                             /* 04: of the shadow */
    Collider collider;                          /* 08 */
    s16 animA, animB;                           /* 4C, 4E: -1 none */
    _Bool wasTaken;                             /* 50: in an earlier race; there is nothing here */
    _Bool hasShadow;                            /* 51 */
    _Bool isThere;                              /* 52 */
    _Bool isRemote;                             /* 53: comes from another machine, which tells who takes it */
} PickupPart;                                   /* 54 */

typedef struct Pickup Pickup;
struct Pickup : CourseObject {
    virtual void draw(Camera *cam);             /* +34 */
    virtual void initCollider(s32 kind, fx32 height, fx32 radius);      /* +38 */
    virtual void take(u16 player);              /* +3C */
    virtual void v40();
    virtual void v44();
    virtual void v48();
    virtual void v4C();
    virtual void v50();
    virtual void v54();
    virtual void v58();
    virtual void vanish();                      /* +5C */
    u8 pad78[8];                                /* 78: the picture */
    void *material;                             /* 80: its own */
    fx32 width, height;                         /* 84, 88 */
    s32 drawFlags;                              /* 8C: how the picture is drawn */
    Vec centre;                                 /* 90 */
    u8 pad9C[8];
    PickupPart part;                            /* A4 */
    fx32 colliderHeight;                        /* F8 */
    CourseObject *owner;                        /* FC: who dropped it */
    _Bool hasLanded;                            /* 100 */
    _Bool floats;                               /* 101: does not fall: a plane dropped it */
    u8 onWater;                                 /* 102: what is below it */
    u8 pad103;
};                                              /* 104 */

extern "C" {

extern PickupRacer *gRacers[8];

void trapsAdd(Pickup *self);
void trapsRemove(Pickup *self);
BOOL racerHasShield(PickupRacer *racer);

void pickupPartInit(PickupPart *self);
void *pickupPartDestroy(PickupPart *self);
void pickupStart(Pickup *self);
void pickupStartAnim(Pickup *self);

}

/* the racer who touched a dropped thing gets its hit, unless something protects him */
static inline void pickupHitRacer(Pickup *self, u32 player, u32 hit) {
    if (!racerHasShield(gRacers[player]) && gRacers[player]->hitTime <= 0 && !gRacers[player]->frozen) {
        gRacers[player]->hitFlags |= hit;
        gRacers[player]->hitBy = self->owner;
    }
}

/* who took a thing, for the other machines */
static inline void pickupSendTaken(s32 id, u32 player) {
    struct { u8 head; u8 player; u8 pad02[2]; s32 id; } m;
    m.head = 0x10;
    m.head |= 0x40;
    m.head |= 0x80;
    bitsWrite(&m.player, 0, player, 3);
    bitsWrite(&m.player, 3, player, 3);
    m.id = id;
    netMessagesPost(gNet, &m, sizeof(m), 0xFFFF);
}

#endif
