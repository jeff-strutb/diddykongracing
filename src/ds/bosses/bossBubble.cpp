/* bossBubble.cpp: the bubble a boss blows. It swells, floats on the water, and closes round a racer who runs into it once
   it has its full size; he is held until his time in it is over. The pen can burst it. */
#include "ds.h"
#include "pickup.h"

extern "C" {

struct BossBubble : Pickup {
    s32 victim;                                 /* 104: the racer in it, -1 none */
    u16 time;                                   /* 108: since it closed */
    fx32 grown;                                 /* 10C: 0 to 1 */
    u8 zeroed;                                  /* 110: 0 from the start; nothing here reads it */
    u8 wasTapped;                               /* 111 */
    Vec velocity;                               /* 114 */
    u32 age;                                    /* 120 */
    s16 phase;                                  /* 124: the water is looked at every twelfth frame, each at its own */
    fx32 middle;                                /* 128: how high its middle is to be */

    void bossBubbleStepFloat();
    void bossBubbleStepHold();
    void bossBubbleStepOver();
    void bossBubbleStepStill();
};

typedef struct { u8 pad000[0x840]; s32 bubbleTime; } BubbledRacer;

/* The states it is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (BossBubble::*BossBubbleState)();
extern const BossBubbleState bossBubbleHeldOver, bossBubbleSlowStill, bossBubbleTakeHold, bossBubbleIsOver,
    bossBubbleIsHolding, bossBubbleStartFloat;
const BossBubbleState bossBubbleIsHolding = &BossBubble::bossBubbleStepHold;
const BossBubbleState bossBubbleIsOver = &BossBubble::bossBubbleStepOver;
const BossBubbleState bossBubbleTakeHold = &BossBubble::bossBubbleStepHold;
const BossBubbleState bossBubbleSlowStill = &BossBubble::bossBubbleStepStill;
const BossBubbleState bossBubbleHeldOver = &BossBubble::bossBubbleStepOver;
const BossBubbleState bossBubbleStartFloat = &BossBubble::bossBubbleStepFloat;

static inline BossBubbleState bossBubbleGetStep(BossBubble *self) { return (BossBubbleState) self->step; }

extern void *gTrack;                        /* the water */

extern fx32 trackPartsGetWater(void *water, fx32 x, fx32 z, fx32 none, fx32 top);            /* its height */
extern s32 remainderS32(s32 a, s32 b);
extern void vecZero(Vec *v);              /* zero */
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern void pickupDraw(void);                /* pickupDraw */
extern void pickupHit(void);                /* pickupHit */

void bossBubbleBurst(BossBubble *self);

/* @implements ov3:020EEAC8 ds bossBubbleStart */
void bossBubbleStart(BossBubble *self)
{
    self->victim = -1;
    self->time = 0;
    self->grown = 0;
    self->zeroed = 0;
    self->wasTapped = 0;
    placedSetScale(self, 0, 0, 0);
    pickupStart(self);
    trapsAdd(self);
    vecZero(&self->velocity);
    self->age = 0;
    self->phase = remainderS32(self->id, 12);
    objectSetState(self, (ObjectStep) bossBubbleStartFloat);
}

/* @implements ov3:020EEB30 ds bossBubbleUpdate
   an empty one bursts after 1400 frames */
void bossBubbleUpdate(BossBubble *self)
{
    (self->*self->step)();
    self->phase++;
    if (self->phase >= 12) {
        self->phase -= 12;
        self->middle = FX_MulFunc(FX_MulFunc(self->height, self->scale.y), 0x800)
                     + trackPartsGetWater(gTrack, self->pos.x, self->pos.z, 0, 0x7FFFFFFF);
    }
    self->pos.y = fxStep(self->pos.y, self->middle, 0x21);
    if (bossBubbleIsHolding != bossBubbleGetStep(self) && bossBubbleIsOver != bossBubbleGetStep(self) && self->age > 1400)
        bossBubbleBurst(self);
    self->age++;
}

/* @implements ov3:020EEC44 ds bossBubbleTake
   a racer touches it: while it still swells it only stops meeting others */
void bossBubbleTake(BossBubble *self, u32 player)
{
    mapRemove(self);
    self->part.collider.flags |= COLLIDER_OFF;
    if (self->grown == 0x1000) {
        gRacers[player]->hitFlags |= 0x20;
        gRacers[player]->hitBy = self->owner;
        self->part.collider.flags |= COLLIDER_OFF;
        self->victim = player;
        objectSetState(self, (ObjectStep) bossBubbleTakeHold);
    }
}

/* @implements ov3:020EECB0 ds bossBubbleThrow */
void bossBubbleThrow(BossBubble *self, fx32 speed, fx32 angle)
{
    vecSet(&self->velocity, FX_MulFunc(speed, FX_CosIdx(angle >> 4)), 0, FX_MulFunc(speed, FX_SinIdx(angle >> 4)));
}

/* @implements ov3:020EECF0 ds bossBubbleStepFloat */
void bossBubbleStepFloat(BossBubble *self)
{
    fx32 size;

    vecCopy(&self->part.collider.from, &self->pos);
    if (self->grown < 0x1000)
        self->grown += 0xCD;
    else
        self->grown = 0x1000;
    size = FX_MulFunc(self->grown, 0x14CD);
    placedSetScale(self, FX_MulFunc(self->grown, 0x1CCD), size, size);
    VEC_Add(&self->pos, &self->velocity, &self->pos);
    vecScale(0xE66, &self->velocity, &self->velocity);
    if (vecLengthSquared(&self->velocity) < 0xA4 && self->grown == 0x1000)
        objectSetState(self, (ObjectStep) bossBubbleSlowStill);
    solidObjectSetBox(self, &self->pos, self->width, 0x3000, self->width);
    vecCopy(&self->part.collider.to, &self->pos);
}

/* @implements ov3:020EEDC8 ds bossBubbleStepStill */
void bossBubbleStepStill(BossBubble *self)
{
}

/* @implements ov3:020EEDCC ds bossBubbleStepHold */
void bossBubbleStepHold(BossBubble *self)
{
    PickupRacer *racer;

    self->time++;
    racer = gRacers[self->victim];
    if (((BubbledRacer *) racer)->bubbleTime) {
        const Vec *at = &racer->pos;

        self->pos.x = at->x;
        self->pos.y = at->y;
        self->pos.z = at->z;
    } else if (self->time >= 50) {
        objectSetState(self, (ObjectStep) bossBubbleHeldOver);
    }
}

/* @implements ov3:020EEE14 ds bossBubbleTap */
void bossBubbleTap(BossBubble *self)
{
    self->wasTapped = 1;
    bossBubbleBurst(self);
}

/* @implements ov3:020EEE28 ds bossBubbleStepOver */
void bossBubbleStepOver(BossBubble *self)
{
    s32 volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener);

    if (volume)
        soundPlaySimple(0x35, volume, 3, 0);
    bossBubbleBurst(self);
}

/* @implements ov3:020EEE58 ds bossBubbleBurst */
void bossBubbleBurst(BossBubble *self)
{
    s32 volume;

    if (self->wasTapped)
        volume = 0x1000;
    else
        volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener);
    if (volume)
        soundPlaySimple(0x35, volume, 3, 0);
    objectListMakeOwn(gObjects, 0x11C, 4, self->pos.x, self->pos.y, self->pos.z);
    trapsRemove(self);
    mapRemove(self);
    objectKill(self);
}

/* @implements ov3:020EEEC8 ds bossBubbleDestroy */
BossBubble *bossBubbleDestroy(BossBubble *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov3:020EEEDC ds bossBubbleDelete */
BossBubble *bossBubbleDelete(BossBubble *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EEEF8 ds bossBubbleDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void bossBubbleDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EEF14 ds bossBubblePartHit
   from here on through its third table, that of the things a racer can take: 0xA4 further */
asm void bossBubblePartHit(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupHit
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EEF30 ds bossBubblePartDraw */
asm void bossBubblePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EEF4C ds bossBubblePartUpdate */
asm void bossBubblePartUpdate(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossBubbleUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EEF68 ds bossBubblePartStart */
asm void bossBubblePartStart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossBubbleStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EEF84 ds bossBubblePartTake */
asm void bossBubblePartTake(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossBubbleTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
