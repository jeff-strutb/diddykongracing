/* coin.cpp: the coins on a course: the silver ones, those that count for the shop, and the ones that are thrown out,
   fall, lie for ten seconds and blink before they go. */
#include "ds.h"
#include "pickup.h"

/* The kinds of coin: the silver coins of the second time round, those of a battle, and those for the shop. */
#define COIN_SILVER 0x68
#define COIN_RACE 0x92
#define COIN_SHOP 0x10A

extern "C" {

struct Coin : CourseObject {
    virtual void draw(Camera *cam);             /* +34 */
    virtual void initCollider(s32 kind, fx32 height, fx32 radius);      /* +38 */
    virtual void take(u16 player);              /* +3C */
    u8 pad78[0xC];
    fx32 width, height;                         /* 84, 88 */
    s32 drawFlags;                              /* 8C: how the picture is drawn; 4 upright, 10 it stands on its place */
    Vec centre;                                 /* 90 */
    u8 pad9C[8];
    PickupPart part;                            /* A4 */
    fx32 colliderHeight;                        /* F8 */
    u16 wait;                                   /* FC: frames until it is removed */
};

struct ThrownCoin : Coin {
    Vec speed;                                  /* 100 */
    s32 f10C;
    s32 age;                                    /* 110: since it lies */
    s32 life;                                   /* 114 */
    _Bool sparkles;                             /* 118: its light is one of the three there may be */
};

/* lie on the ground, gone, fall, gone, wait */
extern const ObjectStep gCoinSteps[5];
extern s32 gCoinSparkles;                       /* lights of thrown coins now */
extern u8 gameState;                           /* a coin was won */
extern u8 gameProgress[];                         /* what the player has reached */
extern void *gTrack;                        /* the water */

extern void objectSetBody(void *self, Collider *c, s32 kind, fx32 radius);
extern void pickupHit(Pickup *self, ObjectContact *contact);
extern void pickupTake(Pickup *self, u16 player);
extern void pickupStopAnim(Pickup *self);
extern void progressAddCoins(void *progress, s32 count);
extern s32 progressGetCoins(void *progress);
extern void hudSend(s32 part, s32 a, s32 value);
extern fx32 trackDrawGetLowest(void *ground);      /* the lowest place of the course */

#define RACER_COINS(racer) (*(s32 *) ((u8 *) (racer) + 0x234))
#define RACER_SILVER(racer) (*(s32 *) ((u8 *) (racer) + 0x238))

static inline void racerAddCoin(PickupRacer *racer)
{
    s32 next = RACER_COINS(racer) + 1;

    if (next < 0)
        next = 0;
    RACER_COINS(racer) = next;
}

static inline void racerAddSilver(PickupRacer *racer)
{
    s32 next = RACER_SILVER(racer) + 1;

    if (next < 0)
        next = 0;
    RACER_SILVER(racer) = next;
}

static inline void coinCopy(Vec *to, const Vec *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

/* @implements main:0202B3FC ds coinStart */
void coinStart(Coin *self)
{
    s32 file = -1;

    pickupPartInit(&self->part);
    switch (self->kind) {
    case COIN_SILVER:
        self->part.animA = 0x1458;
        self->part.animB = 0x79E;
        file = 0x3B0;
        break;
    case COIN_SHOP:
        self->part.animA = 0x74E;
        self->part.animB = 0x79E;
        file = 0x618;
        break;
    case COIN_RACE:
        self->part.animA = 0x74E;
        self->part.animB = 0x79E;
        file = 0x618;
        break;
    }
    spriteObjectSetAsset(self, file);
    self->drawFlags = 0x14;
    solidObjectSetBox(self, &self->centre, self->width, 0x3000, self->width);
    pickupStartAnim((Pickup *) self);
    self->initCollider(14, 0x4CD, 0x333);
    objectSetState(self, gCoinSteps[4]);
}

/* @implements main:0202B4C0 ds coinUpdate */
void coinUpdate(Coin *self)
{
    (self->*self->step)();
}

/* @implements main:0202B4E0 ds coinDestroy */
void *coinDestroy(Coin *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202B4F4 ds coinDelete */
void *coinDelete(Coin *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202B510 ds coinDestroyBase */
void *coinDestroyBase(Coin *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202B524 ds coinHit */
void coinHit(Coin *self, ObjectContact *contact)
{
    pickupHit((Pickup *) self, contact);
}

/* @implements main:0202B52C ds coinTake
   a silver one only by the player of this machine, and only while the race goes on */
void coinTake(Coin *self, u16 player)
{
    if (self->kind == COIN_SILVER) {
        if (self->kind != COIN_SILVER || player != playersGetLocal() || gRacers[player]->seesNear)
            return;
    }
    pickupTake((Pickup *) self, player);
    objectSetState(self, gCoinSteps[3]);
    if (self->kind == COIN_RACE)
        racerAddCoin(gRacers[player]);
    else if (self->kind == COIN_SILVER)
        racerAddSilver(gRacers[player]);
    else if (self->kind == COIN_SHOP)
        progressAddCoins(gameProgress, 1);
}

/* @implements main:0202B5C0 ds coinStepWait */
void coinStepWait(Coin *self)
{
}

/* @implements main:0202B5C4 ds coinStepGone
   a sound, and eight frames later it is removed */
void coinStepGone(Coin *self)
{
    if (objectIsNewState(self)) {
        soundPlaySimple(0x2D, soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener), 3, 0);
        self->wait = 8;
    }
    if (self->wait == 0)
        objectKill(self);
    else
        self->wait--;
}

/* @implements main:0202B61C ds thrownCoinStart */
void thrownCoinStart(ThrownCoin *self)
{
    coinStart(self);
    self->speed.x = 0;
    self->speed.y = 0;
    self->speed.z = 0;
    self->age = 0;
    self->life = 0;
    objectSetState(self, gCoinSteps[2]);
}

/* @implements main:0202B650 ds thrownCoinDraw
   blinks in its last two seconds */
void thrownCoinDraw(ThrownCoin *self, Camera *cam)
{
    if (self->age < self->life - 120 || (gFrame & 2) == 2 || self->life == 0)
        spriteObjectDraw(self, cam);
}

/* @implements main:0202B680 ds thrownCoinTake */
void thrownCoinTake(ThrownCoin *self, u16 player)
{
    mapRemove(self);
    self->part.collider.flags |= COLLIDER_OFF;
    self->part.isThere = FALSE;
    if ((self->inView & 3) && gCoinSparkles < 3) {
        objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
        self->sparkles = TRUE;
        gCoinSparkles++;
    }
    progressAddCoins(gameProgress, 1);
    gameState = 1;
    hudSend(11, 0, progressGetCoins(gameProgress));
    hudSend(11, 3, 0);
    objectSetState(self, gCoinSteps[1]);
}

/* @implements main:0202B728 ds thrownCoinSetSpeed */
void thrownCoinSetSpeed(ThrownCoin *self, fx32 x, fx32 z)
{
    self->speed.x = x;
    self->speed.z = z;
}

/* @implements main:0202B734 ds thrownCoinStepFall
   until it is on the water's bed or five units below the course: then it is given to the player */
void thrownCoinStepFall(ThrownCoin *self)
{
    Vec hit, next;

    coinCopy(&self->part.collider.from, &self->pos);
    self->speed.y -= 0x19;
    VEC_Add(&self->pos, &self->speed, &next);
    if (areaTreeFindGround(gTrack, &self->pos, &hit, NULL, NULL, NULL)) {
        coinCopy(&self->pos, &next);
        if (hit.y > next.y) {
            self->pos.y = hit.y;
            objectSetState(self, gCoinSteps[0]);
        }
    } else {
        coinCopy(&self->pos, &next);
        if (self->pos.y < trackDrawGetLowest(gGround->ground) - 0x5000)
            self->take(0);
    }
    coinCopy(&self->part.collider.to, &self->pos);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
    self->list = -1;
}

/* @implements main:0202B810 ds thrownCoinStepLie */
void thrownCoinStepLie(ThrownCoin *self)
{
    if (objectIsNewState(self) && self->life == 0)
        self->life = 300;
    self->age++;
    if (self->age > self->life) {
        pickupStopAnim((Pickup *) self);
        objectKill(self);
    }
}

/* @implements main:0202B850 ds thrownCoinDestroy */
void *thrownCoinDestroy(ThrownCoin *self)
{
    if (self->sparkles)
        gCoinSparkles--;
    coinDestroyBase(self);
    return self;
}

/* @implements main:0202B874 ds thrownCoinDelete */
void *thrownCoinDelete(ThrownCoin *self)
{
    if (self->sparkles)
        gCoinSparkles--;
    coinDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0202B8A0 ds coinStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void coinStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =coinStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B8BC ds coinTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void coinTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =coinTake
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B8D8 ds thrownCoinDrawFromDrawable
   the same, called through the drawable part, 0x48 bytes into the object */
asm void thrownCoinDrawFromDrawable(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =thrownCoinDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B8F4 ds coinHitFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void coinHitFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =coinHit
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B910 ds thrownCoinDrawFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void thrownCoinDrawFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =thrownCoinDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B92C ds coinUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void coinUpdateFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =coinUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B948 ds thrownCoinStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void thrownCoinStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =thrownCoinStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202B964 ds thrownCoinTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void thrownCoinTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =thrownCoinTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
