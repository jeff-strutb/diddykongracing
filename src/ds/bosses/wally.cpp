/* wally.cpp: Wally, the boss on the ice.  He runs without a throw of his own; against others he laughs and waits a little
   at the start, and once he is told to speak he brakes and turns to the player. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct Wally : Boss {
    void *skeleton;                 /* 210 */
    fx32 speedShare;                /* 214 */
    u32 frames;                     /* 218: since the state's start, for those that count */
    Hitbox box;                     /* 21C */
    Trail *trail;                   /* 260 */
    fx32 spin;                      /* 264 */
    fx32 time;                      /* 268: of the state, up to one */
    fx32 wanted;                    /* 26C: the heading to the player */
    fx32 heading;                   /* 270 */

    void run();
    void wait();
    void wallyBeHit();
    void wallyBrake();
    void wallyLaugh();
    void wallyRecover();
    void wallyRunOut();
    void wallyStand();
    void wallyWaitForGo();
    void wallyWaitToLaugh();
};

extern u8 vtWally[];
extern u8 vtWallyPart[];
/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Wally::*WallyState)();
extern const WallyState wallyFinishRunOut, wallyIsRunningOut, wallyIsStanding, wallyIsHit, wallyRanOutStand,
    wallyBrakedStand, wallyRecoveredRun, wallyHitRecover, wallyWaitedLaugh, wallyWaitedRun, wallyIsWaiting, wallyHaltWait,
    wallyGoWaitForGo, wallyReadyWaitToLaugh, wallyRocketBeHit, wallySayBrake, wallyStartWait;
extern const s32 wallyCries[2];
const WallyState wallyStartWait = &Wally::wait;
const WallyState wallySayBrake = &Wally::wallyBrake;
const WallyState wallyRocketBeHit = &Wally::wallyBeHit;
const WallyState wallyReadyWaitToLaugh = &Wally::wallyWaitToLaugh;
const WallyState wallyGoWaitForGo = &Wally::wallyWaitForGo;
const WallyState wallyHaltWait = &Wally::wait;
const WallyState wallyIsWaiting = &Wally::wait;
const WallyState wallyWaitedRun = &Wally::run;
const WallyState wallyWaitedLaugh = &Wally::wallyLaugh;
const WallyState wallyHitRecover = &Wally::wallyRecover;
const WallyState wallyRecoveredRun = &Wally::run;
const WallyState wallyBrakedStand = &Wally::wallyStand;
const WallyState wallyRanOutStand = &Wally::wallyStand;
const WallyState wallyIsHit = &Wally::wallyBeHit;
const WallyState wallyIsStanding = &Wally::wallyStand;
const WallyState wallyIsRunningOut = &Wally::wallyRunOut;
const WallyState wallyFinishRunOut = &Wally::wallyRunOut;
const s32 wallyCries[2] = { 0x105, 0x106 };

static inline WallyState wallyGetState(Wally *self) { return (WallyState) self->state; }

void rumbleStartLight(s32 a, s32 b);
void splineGetPos(Rail *self, fx32 *way, Vec *pos);
fx32 fxWrap(fx32 v, fx32 low, fx32 high);        /* v brought into the range by whole turns */

void wallyTakeHead(Wally *self, Mtx43 *place);
void wallyStandOnGround(Wally *self);
void wallyCheckFinish(Wally *self);

/* @implements ov3:020E7C5C ds wallyTakeJoint
   called for each joint of the model as it is moved */
void wallyTakeJoint(s32 joint, Mtx43 *place, Wally *self)
{
    if (joint == 9) {
        wallyTakeHead(self, place);
    }
}

/* @implements ov3:020E7C6C ds wallyDestroy */
Wally *wallyDestroy(Wally *self)
{
    *(void **) self = vtWally;
    self->vt2 = vtWallyPart;
    colliderListTake(gColliders, &self->box);
    modelDestroy(&self->model);
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    bossDestroyBase(self);
    return self;
}

/* @implements ov3:020E7CBC ds wallyDelete */
Wally *wallyDelete(Wally *self)
{
    *(void **) self = vtWally;
    self->vt2 = vtWallyPart;
    colliderListTake(gColliders, &self->box);
    modelDestroy(&self->model);
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    bossDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E7D10 ds wallyStart */
void wallyStart(Wally *self)
{
    fx32 scale;

    modelLoad(&self->model, 0x338);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0x106D, 0, 0, 3, 0x800);
    scale = self->kind->scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->kind->height, 0);
    self->shadowScale = FX_MulFunc(0x800, scale);
    splineStartAtId(&self->rail, 0, gSetups, 0xA);
    self->way = 0;
    self->radiusX = FX_MulFunc(0x2000, scale);
    self->radiusY = FX_MulFunc(0x2000, scale);
    self->radiusZ = FX_MulFunc(0x2000, scale);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->light = textureUse(0x3DF99785, 0);
    objectSetBody(self, &self->box, 0xB, 0xCCD);
    self->box.flags &= ~2;
    colliderSetKind(&self->box, 0x15);
    colliderListAdd(gColliders, &self->box);
    placedGetMtx(self, &self->matrix);
    self->frames = 0;
    wallyStandOnGround(self);
    self->trail = (Trail *) objectListMakeOwn(gObjects, 0x118, 4, self->pos.x, self->pos.y, self->pos.z);
    bossDustSetKind(self->trail, 3);
    placedSetScale(self->trail, 0x2000, 0x2000, 0x2000);
    mapAdd(self, 0x1066, 0x1068, 1, 1);
    objectSetState(self, (Method) wallyStartWait);
    self->barIcon = gCourseBar->add(0, 0xBA2, 0x1068);
    bossStart(self);
}

/* @implements ov3:020E7EC4 ds wallySetDifficulty */
void wallySetDifficulty(Wally *self, s32 difficulty)
{
    fx32 speed, share, scale;

    bossSetDifficulty(self, difficulty);
    scale = self->kind->scale;
    switch (difficulty) {
    case 0:
        speed = 0x585;
        share = 0x800;
        break;
    case 1:
        speed = 0x5C3;
        share = 0x800;
        break;
    case 2:
        speed = 0x51F;
        share = 0x800;
        break;
    }
    self->speed = FX_MulFunc(FX_MulFunc(speed, scale), share);
}

/* @implements ov3:020E7F18 ds wallyGetStride
   the same for every difficulty */
fx32 wallyGetStride(Wally *self)
{
    switch (self->difficulty) {
    case 0:
        return 0x800;
    case 1:
        return 0x800;
    case 2:
        return 0x800;
    }
    return 0;
}

/* @implements ov3:020E7F44 ds wallyUpdateTrail */
void wallyUpdateTrail(Wally *self, s32 on)
{
    Vec from = { 0, 0, 0 };
    Vec to = { 0, 0, 0 };
    Vec *v;

    v = &self->trail->from;
    v->x = from.x;
    v->y = from.y;
    v->z = from.z;
    v = &self->trail->to;
    v->x = to.x;
    v->y = to.y;
    v->z = to.z;
    placedSetPos(self->trail, self->pos.x, self->pos.y, self->pos.z);
    self->trail->angle = self->rot.y;
    bossDustSetLight(self->trail, self->tilt);
    bossDustEmit(self->trail, 0x2000, on);
}

/* @implements ov3:020E7FC0 ds wallySay
   against others he brakes as well */
void wallySay(Wally *self, s32 which)
{
    s16 sound;

    if (self->difficulty == 2) {
        soundPlaySimple(0x120, FX_ONE, 3, 0);
        objectSetState(self, (Method) wallySayBrake);
        return;
    }
    bossStopVoice(self);
    if (which == 0) {
        sound = 0x120;
    } else {
        sound = 0x104;
    }
    self->voice = soundPlaySimple(sound, FX_ONE, 3, 0);
}

/* @implements ov3:020E8018 ds wallyCry
   one of two cries */
void wallyCry(Wally *self)
{
    bossStopVoice(self);
    self->voice = soundPlaySimple(wallyCries[randomBelow(2)], FX_ONE, 3, 0);
}

/* @implements ov3:020E8068 ds wallyMoveJoints */
void wallyMoveJoints(Wally *self)
{
    self->skeleton = animPlayerGetLast(self->anim);
    animTrackSetData(self->skeleton, (void *) wallyTakeJoint, self);
    animPlayerAddAllBones(self->anim);
}

/* @implements ov3:020E8090 ds wallyTakeHead
   he looks where this joint lies */
void wallyTakeHead(Wally *self, Mtx43 *place)
{
    self->rot.y = 0xD0885 - fxAtan2(place->m[3][2], place->m[3][0]);
}

/* @implements ov3:020E80A8 ds wallyStandOnGround
   looks for the ground from one and a half units higher */
void wallyStandOnGround(Wally *self)
{
    GroundHit hit;

    self->pos.y += 0x1800;
    surfaceHitsInit(&hit, 1, 0);
    if (!areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, &hit)) {
        self->pos.y -= 0x1800;
    }
    self->matrix.m[3][1] = self->pos.y;
    self->tilt = bossTiltWithGround(self, &hit);
}

/* @implements ov3:020E8108 ds wallyTakeHit */
void wallyTakeHit(Wally *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 4:
        break;
    case 7:
        break;
    case 0x15:
        objectSetState(self, (Method) wallyRocketBeHit);
        break;
    }
}

/* @implements ov3:020E8128 ds wallyReady */
void wallyReady(Wally *self)
{
    if (self->difficulty == 2) {
        objectSetState(self, (Method) wallyReadyWaitToLaugh);
    }
}

/* @implements ov3:020E8144 ds wallyGo */
void wallyGo(Wally *self)
{
    objectSetState(self, (Method) wallyGoWaitForGo);
    rumbleStartLight(0x19A, 1);
}

/* @implements ov3:020E8160 ds wallyHalt */
void wallyHalt(Wally *self)
{
    if (!self->finished) {
        objectSetState(self, (Method) wallyHaltWait);
    }
}

/* @implements ov3:020E817C ds wallyUpdate */
void wallyUpdate(Wally *self)
{
    self->frames++;
    bossUpdate(self);
    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    self->box.from.y += 0x4CD;
    (self->*self->state)();
    if (wallyIsWaiting != wallyGetState(self)) {
        wallyStandOnGround(self);
    }
    animPlayerUpdateSame(self->anim);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
    self->box.to.y += 0x4CD;
    if (self->difficulty != 2) {
        wallyCheckFinish(self);
    }
}

/* @implements ov3:020E8260 ds wallyWait
   a state */
void wallyWait(Wally *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x106A, 3, 0, 3, 0x800);
        wallyMoveJoints(self);
    }
}

/* @implements ov3:020E8294 ds wallyWaitForGo
   a state: he lets the player start first */
void wallyWaitForGo(Wally *self)
{
    if (objectIsNewState(self)) {
        self->frames = 0;
    }
    if (self->frames > 50) {
        objectSetState(self, (Method) wallyWaitedRun);
    }
}

/* @implements ov3:020E82C4 ds wallyWaitToLaugh
   a state */
void wallyWaitToLaugh(Wally *self)
{
    if (objectIsNewState(self)) {
        self->frames = 0;
    }
    if (self->frames > 45) {
        objectSetState(self, (Method) wallyWaitedLaugh);
    }
}

/* @implements ov3:020E82F4 ds wallyLaugh
   a state */
void wallyLaugh(Wally *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x1495, 2, 0, 2, 0xF33);
        wallyMoveJoints(self);
        soundPlaySimple(0x120, FX_ONE, 3, 0);
    }
}

/* @implements ov3:020E8338 ds wallyRun
   a state */
void wallyRun(Wally *self)
{
    fx32 step;

    if (objectIsNewState(self)) {
        fx32 stride = wallyGetStride(self);

        self->speedShare = FX_ONE;
        animPlayerStartFile(self->anim, 0x106E, 3, 0, 3, stride);
    }
    self->moveBody();
    step = self->speed;
    if (self->speedShare < FX_ONE) {
        self->speedShare += 0xCD;
        if (self->speedShare > FX_ONE) {
            self->speedShare = FX_ONE;
        }
        step = FX_MulFunc(self->speed, self->speedShare);
    }
    self->way += step;
    bossFaceWay(self);
}

/* @implements ov3:020E83C8 ds wallyBeHit
   a state: he turns round and round and loses all his speed */
void wallyBeHit(Wally *self)
{
    Mtx43 turn;
    fx32 cos;

    if (objectIsNewState(self)) {
        self->time = 0;
        self->spin = 0;
        animPlayerStartFile(self->anim, 0x106C, 3, 0, 2, 0x400);
        mapRemove(self);
        mapAdd(self, 0x1067, 0x1069, 1, 1);
        wallyCry(self);
    }
    self->moveBody();
    self->way += fxLerp(self->speed, 0, self->time);
    cos = fxCos(-self->spin);
    MTX_RotY43_(&turn, fxSin(-self->spin), cos);
    MTX_Concat43(&turn, &self->matrix, &self->matrix);
    bossFaceWay(self);
    self->spin += 0xD4CD;
    self->time += 0xCD;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) wallyHitRecover);
    }
}

/* @implements ov3:020E84AC ds wallyRecover
   a state */
void wallyRecover(Wally *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x106F, 3, 0, 2, 0x400);
        self->time = 0;
        mapRemove(self);
        mapAdd(self, 0x1066, 0x1068, 1, 1);
    }
    self->time += 0xA4;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) wallyRecoveredRun);
    }
}

/* @implements ov3:020E851C ds wallyBrake
   a state: the race is over for him; he slides on and turns to the first player */
void wallyBrake(Wally *self)
{
    s32 turn;

    if (objectIsNewState(self)) {
        Vec at;

        animPlayerStartFile(self->anim, 0x1070, 3, 0, 2, 0x400);
        self->finished = 1;
        self->speedShare = FX_ONE;
        placedGetPos(gRacers[0], &at.x, &at.y, &at.z);
        self->wanted = placedGetDistance(self, &at);
        self->heading = self->rot.y;
    }
    turn = 0;
    splineGetPos(&self->rail, &self->way, &self->pos);
    self->speedShare -= 0x29;
    if (self->speedShare < 0) {
        self->speedShare = 0;
    }
    self->way += FX_MulFunc(self->speed, self->speedShare);
    self->wanted = fxWrap(self->wanted, self->heading - 0x80000, self->heading + 0x7FFFF);
    if (self->wanted > self->heading + 0x3000 && self->wanted <= self->heading + 0x80000) {
        turn = 2;
    } else if (self->wanted < self->heading - 0x3000 && self->wanted >= self->heading - 0x80000) {
        turn = 1;
    } else {
        objectSetState(self, (Method) wallyBrakedStand);
    }
    if (turn == 1) {
        self->heading -= 0x5000;
    } else if (turn == 2) {
        self->heading += 0x5000;
    }
    placedSetRot(self, 0, self->heading, 0);
    placedGetMtx(self, &self->matrix);
    bossFaceWay(self);
    wallyUpdateTrail(self, 1);
}

/* @implements ov3:020E8670 ds wallyRunOut
   a state: after the last lap he slows down and stops, at the latest before the end of the rail */
void wallyRunOut(Wally *self)
{
    fx32 stride = wallyGetStride(self);
    fx32 step;

    if (objectIsNewState(self)) {
        self->speedShare = FX_ONE;
    }
    self->moveBody();
    step = self->speed;
    if (self->speedShare > 0) {
        self->speedShare -= 0xCD;
        if (self->speedShare < 0) {
            self->speedShare = 0;
        }
        step = FX_MulFunc(self->speed, self->speedShare);
    }
    animPlayerUpdate(self->anim, 3, FX_MulFunc(stride, self->speedShare));
    self->way += step;
    wallyStandOnGround(self);
    bossFaceWay(self);
    if (self->speedShare <= 0 || self->way >= self->rail.lengths[self->rail.count - 2]) {
        objectSetState(self, (Method) wallyRanOutStand);
    }
}

/* @implements ov3:020E873C ds wallyStand
   a state: the last one */
void wallyStand(Wally *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x106B, 3, 0, 3, 0x800);
    }
}

/* @implements ov3:020E8768 ds wallyCheckFinish */
void wallyCheckFinish(Wally *self)
{
    if (self->lap == self->laps + 1) {
        self->finished = 1;
        if (wallyIsHit != wallyGetState(self)
            && wallyIsStanding != wallyGetState(self)
            && wallyIsRunningOut != wallyGetState(self)) {
            objectSetState(self, (Method) wallyFinishRunOut);
        }
    }
}

}
