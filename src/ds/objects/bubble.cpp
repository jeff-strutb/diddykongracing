/* bubble.cpp: the bubble a racer leaves behind as a trap: it swells, floats where it is, and closes round the racer who
   runs into it; that one is held until the bubble bursts. In a race over the network the machine of the first player
   decides who is caught: the others ask it, and it tells all. */
#include "ds.h"
#include "pickup.h"

extern "C" {

struct Bubble : Pickup {
    s32 victim;                                 /* 104: the racer in it, -1 none */
    u16 time;                                   /* 108: since it closed */
    fx32 grown;                                 /* 10C: 0 to 1 */
    fx32 middle;                                /* 110: how high its middle is to be */
    fx32 size;                                  /* 114 */
    s32 sound;                                  /* 118 */

    void bubbleStepBurst();
    void bubbleStepFloat();
    void bubbleStepGrow();
    void bubbleStepHold();
};

typedef struct { u8 head; u8 player; u8 pad02[2]; s32 id; } CatchMessage;

/* The states it is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Bubble::*BubbleState)();
extern const BubbleState bubbleStartGrow, bubbleHeldBurst, bubbleGrownFloat, bubbleMessageIsFloating, bubbleTakeIsFloating,
    bubbleCatchHold;
const BubbleState bubbleTakeIsFloating = &Bubble::bubbleStepFloat;
const BubbleState bubbleMessageIsFloating = &Bubble::bubbleStepFloat;
const BubbleState bubbleGrownFloat = &Bubble::bubbleStepFloat;
const BubbleState bubbleHeldBurst = &Bubble::bubbleStepBurst;
const BubbleState bubbleStartGrow = &Bubble::bubbleStepGrow;
const BubbleState bubbleCatchHold = &Bubble::bubbleStepHold;

static inline BubbleState bubbleGetStep(Bubble *self) { return (BubbleState) self->step; }

extern void trapFindGround(void *self, fx32 *height);            /* lowers it to the ground's */
extern void pickupUpdate(Pickup *self);
extern BOOL racerHasShield(PickupRacer *racer);                  /* is something round him? */
extern s32 playersGetLocalSlot(void);
extern s32 netSessionGetFirst(void);                                 /* the slot of the machine that decides */

void bubbleVanish(Bubble *self);

static inline fx32 racerBubbleTime(PickupRacer *racer) { return *(s32 *) ((u8 *) racer + 0x840); }

static inline BOOL bubbleMeets(Bubble *self, u16 player)
{
    return !(bubbleTakeIsFloating != bubbleGetStep(self)) && !racerHasShield(gRacers[player]);
}

static inline BOOL bubbleMayCatch(Bubble *self, u16 player)
{
    BOOL may = FALSE;

    if (bubbleMeets(self, player)) {
        PickupRacer *racer = gRacers[player];

        if (racer->hitTime <= 0 && !racer->frozen)
            may = TRUE;
    }
    return may;
}

static inline BOOL bubbleHasCaught(Bubble *self)
{
    return playersGetLocalSlot() == netSessionGetFirst() && bubbleMessageIsFloating != bubbleGetStep(self);
}

static inline void bubbleFillMessage(CatchMessage *m, s32 id, u32 player)
{
    m->head = 0x10;
    m->head |= 0x40;
    bitsWrite(&m->player, 0, player, 3);
    bitsWrite(&m->player, 3, player, 3);
    m->id = id;
}

/* @implements main:02028744 ds bubbleStart */
void bubbleStart(Bubble *self)
{
    self->victim = -1;
    self->time = 0;
    self->grown = 0;
    self->middle = 0;
    self->size = 0x1000;
    self->sound = 0;
    pickupStart(self);
    self->part.isRemote = TRUE;
    placedSetScale(self, 0, 0, 0);
    self->size = FX_MulFunc(self->height, 0x14CD);
    objectSetState(self, (ObjectStep) bubbleStartGrow);
    trapsAdd(self);
    self->sound = soundPlaySimple(0x39, 0x1000, 3, 0);
    soundSetVolume(self->sound, 0);
}

/* @implements main:020287D0 ds bubbleSetHeight
   on the ground, or where it was let go of when that is higher */
void bubbleSetHeight(Bubble *self, BOOL stays)
{
    fx32 half = self->size >> 1;
    fx32 ground = self->pos.y;
    fx32 y, over;

    trapFindGround(self, &ground);
    y = self->pos.y;
    over = y - half - ground;
    if (stays) {
        self->middle = y;
        if (over < 0)
            self->middle = ground + half;
    } else {
        self->middle = ground + half;
    }
}

/* @implements main:02028818 ds bubbleUpdate */
void bubbleUpdate(Bubble *self)
{
    (self->*self->step)();
    if (gRacers[playersGetLocal()]->seesNear && !(self->inView & 3))
        self->vanish();
    pickupUpdate(self);
}

/* @implements main:0202886C ds bubbleCatch */
void bubbleCatch(Bubble *self, u16 player)
{
    if (gRacers[player]->hitTime <= 0 && !gRacers[player]->frozen && !racerHasShield(gRacers[player])) {
        self->part.collider.flags |= COLLIDER_OFF;
        gRacers[player]->hitFlags |= 0x20;
        gRacers[player]->hitBy = self->owner;
        self->victim = player;
        objectSetState(self, (ObjectStep) bubbleCatchHold);
    }
}

/* @implements main:020288D8 ds bubbleTake
   a racer touches it: over the network only the machine that steers him says so */
void bubbleTake(Bubble *self, u16 player)
{
    if (!bubbleMayCatch(self, player))
        return;
    if (playersAreMany()) {
        if (player != playersGetLocal())
            return;
        if (playersGetLocalSlot() == netSessionGetFirst()) {
            CatchMessage m;

            bubbleCatch(self, player);
            bubbleFillMessage(&m, self->id, player);
            netMessagesPost(gNet, &m, sizeof(m), 0xFFFF);
        } else {
            CatchMessage m;

            bubbleFillMessage(&m, self->id, player);
            netMessagesPost(gNet, &m, sizeof(m), (u16) (1 << netSessionGetFirst()));
        }
    } else {
        bubbleCatch(self, player);
    }
}

/* @implements main:02028A10 ds bubbleMessage */
void bubbleMessage(Bubble *self, ObjectMessage *m)
{
    if (MESSAGE_KIND(m) == 0x10) {
        if (!bubbleHasCaught(self)) {
            bubbleCatch(self, bitsRead(&m->player, 0, 3, FALSE));
            if (playersGetLocalSlot() == netSessionGetFirst()) {
                s32 id = self->id;
                CatchMessage told;

                bubbleFillMessage(&told, id, bitsRead(&m->player, 0, 3, FALSE));
                netMessagesPost(gNet, &told, sizeof(told), 0xFFFF);
            }
        }
    } else {
        objectReceive(self, m);
    }
}

/* @implements main:02028AEC ds bubbleStepGrow
   twenty frames, with a sound that grows with it */
void bubbleStepGrow(Bubble *self)
{
    fx32 size;

    self->grown = fxStep(self->grown, 0x1000, 0xCD);
    size = FX_MulFunc(self->grown, 0x14CD);
    placedSetScale(self, FX_MulFunc(self->grown, 0x1CCD), size, size);
    self->pos.y = self->middle - ((self->size >> 1) - FX_MulFunc(self->width, size >> 1));
    soundSetVolume(self->sound, FX_MulFunc(soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener), self->grown));
    if (self->grown == 0x1000) {
        soundStop(self->sound);
        objectSetState(self, (ObjectStep) bubbleGrownFloat);
    }
}

/* @implements main:02028BA0 ds bubbleStepFloat */
void bubbleStepFloat(Bubble *self)
{
}

/* @implements main:02028BA4 ds bubbleStepHold
   it stays round the racer while he is held, and at least a hundred frames in all */
void bubbleStepHold(Bubble *self)
{
    PickupRacer *racer;

    self->time++;
    racer = gRacers[self->victim];
    if (racerBubbleTime(racer)) {
        const Vec *at = &racer->pos;
        fx32 size;

        self->pos.x = at->x;
        self->pos.y = at->y;
        self->pos.z = at->z;
        self->pos.y += 0x333;
        size = self->size;
        solidObjectSetBox(self, &self->pos, size, size, size);
    } else if (self->time >= 100) {
        objectSetState(self, (ObjectStep) bubbleHeldBurst);
    }
}

/* @implements main:02028C10 ds bubbleStepBurst */
void bubbleStepBurst(Bubble *self)
{
    bubbleVanish(self);
}

/* @implements main:02028C18 ds bubbleVanish
   with a bang and a spray */
void bubbleVanish(Bubble *self)
{
    s32 volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener);

    if (volume)
        soundPlaySimple(0x35, volume, 3, 0);
    objectListMakeOwn(gObjects, 0x11C, 4, self->pos.x, self->pos.y, self->pos.z);
    objectKill(self);
    mapRemove(self);
    trapsRemove(self);
    soundStop(self->sound);
}

/* @implements main:02028DA8 ds bubbleDestroy */
void *bubbleDestroy(Bubble *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:02028DBC ds bubbleDelete */
void *bubbleDelete(Bubble *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02028DF8 ds bubbleUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void bubbleUpdateFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bubbleUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02028E14 ds bubbleStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void bubbleStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bubbleStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02028E30 ds bubbleTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void bubbleTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bubbleTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
