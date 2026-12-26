/* bossmine.cpp: the mine that Bubbler and the third racer in his race throw out: how it is put down, thrown, falls to the
   ground, and blows up when it is touched or its time is over.  The rest of its functions follow in the next source. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct BossMine;
typedef void (BossMine::*BossMineState)();

struct BossMine {
    virtual void start(); virtual void update(); virtual void destroy(); virtual void free();
    virtual void slot10(); virtual void takeHit(Hit *hit); virtual void slot18(); virtual void receive(void *message);
    virtual void getAreas(); virtual void slot24(); virtual void slot28();       /* two words of data */
    virtual void partDraw(); virtual void partDestroy(); virtual void draw(void *view); virtual void initCollider();
    virtual void touch(u16 player);                     /* +3C */
    u8 pad4[0x14];
    BossMineState state;            /* 18 */
    Vec pos;                        /* 20 */
    Vec scale;                      /* 2C */
    u8 pad38[0x4C];
    fx32 radius;                    /* 84 */
    fx32 lift;                      /* 88: from its foot to its middle, twice */
    u8 pad8C[0x18];
    struct { void *vt; void *shadowMaterial; } part;    /* A4: the beginning of PickupPart of pickup.h */
    Hitbox box;                     /* AC */
    u8 padF0[0x6];
    _Bool visible;                  /* F6 */
    u8 padF7[0x5];
    u32 frames;                     /* FC: since it was put down */
    Vec velocity;                   /* 100 */
    GroundHit hit;                  /* 10C */

    void bossMineFly();
    void bossMineRest();
    void bossMineVanish();
};

/* The drawing of one model: the colours are taken from the ground under it. */
typedef struct { u8 pad0[0x14]; u32 colour; u16 alpha; u8 pad1A[0x1CA]; } DrawState;
typedef struct { u8 pad0[0x24]; } LightState;

/* The states it is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
extern const BossMineState bossMineLandedRest, bossMineStartRest, bossMineFloatsRest, bossMineThrownFly, bossMineIsResting,
    bossMineExplodedVanish, bossMineHitIsGone, bossMineOldIsGone;
const BossMineState bossMineHitIsGone = &BossMine::bossMineVanish;
const BossMineState bossMineExplodedVanish = &BossMine::bossMineVanish;
const BossMineState bossMineIsResting = &BossMine::bossMineRest;
const BossMineState bossMineThrownFly = &BossMine::bossMineFly;
const BossMineState bossMineFloatsRest = &BossMine::bossMineRest;
const BossMineState bossMineStartRest = &BossMine::bossMineRest;
const BossMineState bossMineLandedRest = &BossMine::bossMineRest;
const BossMineState bossMineOldIsGone = &BossMine::bossMineVanish;

static inline BossMineState bossMineGetState(BossMine *self) { return self->state; }
static inline void bossMineSetState(BossMine *self, const BossMineState &next) { objectSetState(self, *(const Method *) &next); }
extern Vec bossMineUp;                    /* straight up */

BOOL areaTreeHitLine(void *ground, Vec *from, Vec *to, GroundHit *hit);
void drawListBegin(DrawState *self);
void drawListEnd(DrawState *self);
void shadowDraw(void *ground, u32 *colour, s32 a, Vec *at, fx32 scale, LightState *light, DrawState *state, s32 b, s32 c);
void vecScale(fx32 s, Vec *v, Vec *to);
void spriteObjectDestroy2(BossMine *self);
void spriteObjectDraw(BossMine *self, void *view);
void textureGetState(void *material, LightState *state);
fx32 soundGetVolumeFrom(fx32 volume, Vec *from, void *camera);
void pickupPartDestroy(void *self);
void pickupStart(BossMine *self);
BOOL racerHasShield(RacerView *self);
BOOL surfaceForArenaCoin(void);

void bossMineSetupBox(BossMine *self);
void bossMineExplode(BossMine *self);

/* @implements ov3:020EA2E0 ds bossMineStart */
void bossMineStart(BossMine *self)
{
    self->scale.x = 0x800;
    self->scale.y = 0x800;
    self->scale.z = 0x800;
    pickupStart(self);
    soundPlaySimple(0x34, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->now), 3, 0);
    surfaceHitsInit(&self->hit, 1, (s32) surfaceForArenaCoin);
    bossMineSetupBox(self);
    self->frames = 0;
    bossMineSetState(self, bossMineStartRest);
}

/* @implements ov3:020EA344 ds bossMineSetupBox */
void bossMineSetupBox(BossMine *self)
{
    fx32 x, y, z;

    objectSetBody(self, &self->box, 0xE, 0x666);
    x = self->pos.x;
    y = self->pos.y;
    z = self->pos.z;
    y += 0x4CD;
    vecSet(&self->box.from, x, y, z);
    vecSet(&self->box.to, x, y, z);
    colliderSetKind(&self->box, 4);
    colliderSetKind(&self->box, 7);
    colliderSetKind(&self->box, 0xB);
    self->box.flags &= ~2;
    colliderListAdd(gColliders, &self->box);
}

/* @implements ov3:020EA3CC ds bossMineUpdate */
void bossMineUpdate(BossMine *self)
{
    (self->*self->state)();
    if (bossMineOldIsGone != bossMineGetState(self) && self->frames > 1400) {
        bossMineExplode(self);
    }
    self->frames++;
}

/* @implements ov3:020EA44C ds bossMineTakeHit
   a racer's box carries the racer's number; only the console's own player is hurt here */
void bossMineTakeHit(BossMine *self, Hit *hit)
{
    s32 who = hit->box->id;

    if (who == playersGetLocal()) {
        self->touch(playersGetLocal());
    }
    if (bossMineHitIsGone != bossMineGetState(self)) {
        bossMineExplode(self);
    }
}

/* @implements ov3:020EA4AC ds bossMineTouch */
void bossMineTouch(BossMine *self, s32 player)
{
    if (!racerHasShield(gRacers[player])) {
        RacerView *racer = gRacers[player];

        if (racer->hitTime <= 0 && !racer->frozen) {
            racer->hitFlags |= 2;
        }
    }
    bossMineExplode(self);
}

/* @implements ov3:020EA4EC ds bossMineExplode */
void bossMineExplode(BossMine *self)
{
    objectListMakeOwn(gObjects, 0x11A, 4, self->pos.x, self->pos.y, self->pos.z);
    self->box.flags |= 1;
    mapRemove(self);
    bossMineSetState(self, bossMineExplodedVanish);
}

/* @implements ov3:020EA538 ds bossMineBurst
   the same with a bang */
void bossMineBurst(BossMine *self)
{
    soundPlaySimple(0x19, FX_ONE, 3, 0);
    bossMineExplode(self);
}

/* @implements ov3:020EA554 ds bossMineThrow
   the angle is 0x100000 to a turn; one that is already on its way is left alone */
void bossMineThrow(BossMine *self, fx32 speed, fx32 angle)
{
    if (bossMineIsResting == bossMineGetState(self)) {
        fx32 z = FX_MulFunc(speed, FX_SinIdx(angle >> 4));
        fx32 x = FX_MulFunc(speed, FX_CosIdx(angle >> 4));

        vecSet(&self->velocity, x, 0x333, z);
        bossMineSetState(self, bossMineThrownFly);
    }
}

/* @implements ov3:020EA5DC ds bossMineRest
   a state */
void bossMineRest(BossMine *self)
{
}

/* @implements ov3:020EA5E0 ds bossMineFly
   a state: falls until it comes to the ground or to a slope that is nearly level, and is thrown back from a wall */
void bossMineFly(BossMine *self)
{
    Vec next;
    fx32 floor;

    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    VEC_Add(&self->pos, &self->velocity, &next);
    self->velocity.y -= 0x66;
    floor = trackPartsGetWater(gTrack, self->pos.x, self->pos.z, 0x90000000, 0x7FFFFFFF);
    if (floor != 0x90000000 && next.y < floor) {
        fx32 lift = FX_MulFunc(FX_MulFunc(self->lift, self->scale.y), 0x400);

        self->pos.x = next.x;
        self->pos.y = next.y;
        self->pos.z = next.z;
        self->pos.y = floor + lift;
        bossMineSetState(self, bossMineFloatsRest);
    } else if (areaTreeHitLine(gGround->ground, &self->pos, &next, &self->hit)) {
        Vec normal;

        normal.x = self->hit.normal[0];
        normal.y = self->hit.normal[1];
        normal.z = self->hit.normal[2];

        Vec up = bossMineUp;

        if (VEC_DotProduct(&normal, &up) > 0x800) {
            bossMineSetState(self, bossMineLandedRest);
        } else {
            Vec push;

            vecScale(-VEC_DotProduct(&self->velocity, &normal), &normal, &push);
            VEC_MultAdd(0x1333, &push, &self->velocity, &self->velocity);
        }
    } else {
        self->pos.x = next.x;
        self->pos.y = next.y;
        self->pos.z = next.z;
    }
    solidObjectSetBox(self, &self->pos, self->radius, 0x3000, self->radius);
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
}

/* @implements ov3:020EA740 ds bossMineVanish
   a state */
void bossMineVanish(BossMine *self)
{
    objectKill(self);
}

/* @implements ov3:020EA748 ds bossMineDraw */
void bossMineDraw(BossMine *self, void *view)
{
    DrawState state;
    LightState light;

    drawListBegin(&state);
    textureGetState(self->part.shadowMaterial, &light);
    state.alpha = 8;
    shadowDraw(gGround->ground, &state.colour, 0, &self->pos, 0x99A, &light, &state, 0, 0);
    drawListEnd(&state);
    if (self->visible) {
        spriteObjectDraw(self, view);
    }
}

/* @implements ov3:020EA7B4 ds bossMineDestroy */
BossMine *bossMineDestroy(BossMine *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov3:020EA7C8 ds bossMineDelete */
BossMine *bossMineDelete(BossMine *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EA7E4 ds bossMinePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void bossMinePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
