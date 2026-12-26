/* bubbler.cpp: Bubbler, the boss of the second world, who swims round the track with spray behind him and every hundred
   frames throws something back: what it is goes by the kind of race and by chance. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct Bubbler : Boss {
    void *skeleton;                 /* 210 */
    s32 sound;                      /* 214: of the bubbles */
    fx32 speedShare;                /* 218 */
    Hitbox hurtBox;                 /* 21C */
    Hitbox softBox;                 /* 260: in its place while he is all right */
    Trail *spray;                   /* 2A4 */
    Vec fins[2];                    /* 2A8 */
    _Bool finsTaken;                /* 2C0: the model has been moved in this frame */
    fx32 spin;                      /* 2C4 */
    fx32 time;                      /* 2C8: of the state, up to one */
    s32 throwWait;                  /* 2CC: frames since the last throw */
    fx32 height;                    /* 2D0 */

    void run();
    void wait();
    void bubblerBeHit();
    void bubblerRecover();
    void bubblerThrowBubble();
    void bubblerThrowMine();
    void bubblerThrowSeeker();
    void bubblerThrowSlick();
};

extern u8 vtBubbler[];
extern u8 vtBubblerPart[];
/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Bubbler::*BubblerState)();
extern const BubblerState bubblerIsHit, bubblerBalloonBeHit, bubblerHitRecover, bubblerThrewBubbleRun,
    bubblerThrewSeekerRun, bubblerThrewSlickRun, bubblerThrewMineRun, bubblerRunThrowMine, bubblerRunThrowSeeker,
    bubblerRunThrowSlick, bubblerRunThrowBubble, bubblerFirstRaceThrowSlick, bubblerHaltWait, bubblerRecoveredRun,
    bubblerRocketBeHit, bubblerStartWait, bubblerFinishWait;
extern const s32 bubblerCries[2];
const s32 bubblerCries[2] = { 0x10B, 0x10C };
const BubblerState bubblerStartWait = &Bubbler::wait;
const BubblerState bubblerRocketBeHit = &Bubbler::bubblerBeHit;
const BubblerState bubblerRecoveredRun = &Bubbler::run;
const BubblerState bubblerHaltWait = &Bubbler::wait;
const BubblerState bubblerFirstRaceThrowSlick = &Bubbler::bubblerThrowSlick;
const BubblerState bubblerRunThrowBubble = &Bubbler::bubblerThrowBubble;
const BubblerState bubblerRunThrowSlick = &Bubbler::bubblerThrowSlick;
const BubblerState bubblerRunThrowSeeker = &Bubbler::bubblerThrowSeeker;
const BubblerState bubblerRunThrowMine = &Bubbler::bubblerThrowMine;
const BubblerState bubblerThrewMineRun = &Bubbler::run;
const BubblerState bubblerThrewSlickRun = &Bubbler::run;
const BubblerState bubblerThrewSeekerRun = &Bubbler::run;
const BubblerState bubblerThrewBubbleRun = &Bubbler::run;
const BubblerState bubblerHitRecover = &Bubbler::bubblerRecover;
const BubblerState bubblerBalloonBeHit = &Bubbler::bubblerBeHit;
const BubblerState bubblerIsHit = &Bubbler::bubblerBeHit;
const BubblerState bubblerFinishWait = &Bubbler::wait;

static inline BubblerState bubblerGetState(Bubbler *self) { return (BubblerState) self->state; }
extern s32 bubblerThrowCount;          /* how often he has thrown */

void twinTrailEmit(Trail *self, s32 colour, s32 a, s32 b, s32 c);
void bossMineThrow(void *mine, fx32 speed, fx32 angle);
void bossBubbleThrow(void *shot, fx32 speed, fx32 angle);

void bubblerTakeFin(Bubbler *self, s32 i, Mtx43 *place);
void bubblerStandInWater(Bubbler *self);
void bubblerCheckFinish(Bubbler *self);

/* @implements ov3:020E5FE0 ds bubblerTakeJoint
   called for each joint of the model as it is moved */
void bubblerTakeJoint(s32 joint, Mtx43 *place, Bubbler *self)
{
    switch (joint) {
    case 0xE:
        bubblerTakeFin(self, 0, place);
        break;
    case 0xF:
        bubblerTakeFin(self, 1, place);
        break;
    }
}

/* @implements ov3:020E6008 ds bubblerDestroy */
Bubbler *bubblerDestroy(Bubbler *self)
{
    *(void **) self = vtBubbler;
    self->vt2 = vtBubblerPart;
    colliderListTake(gColliders, &self->hurtBox);
    colliderListTake(gColliders, &self->softBox);
    modelDestroy(&self->model);
    if (self->spray != NULL) {
        objectKill(self->spray);
        self->spray = NULL;
    }
    bossDestroyBase(self);
    return self;
}

/* @implements ov3:020E6064 ds bubblerDelete */
Bubbler *bubblerDelete(Bubbler *self)
{
    *(void **) self = vtBubbler;
    self->vt2 = vtBubblerPart;
    colliderListTake(gColliders, &self->hurtBox);
    colliderListTake(gColliders, &self->softBox);
    modelDestroy(&self->model);
    if (self->spray != NULL) {
        objectKill(self->spray);
        self->spray = NULL;
    }
    bossDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E60C8 ds bubblerStart */
void bubblerStart(Bubbler *self)
{
    fx32 scale;

    modelLoad(&self->model, 0x337);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0xF1D, 0, 0, 3, 0x400);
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
    self->sound = 0;
    objectSetBody(self, &self->hurtBox, 0xB, 0x1666);
    self->hurtBox.flags &= ~2;
    colliderSetKind(&self->hurtBox, 0x15);
    colliderSetKind(&self->hurtBox, 0xE);
    colliderListAdd(gColliders, &self->hurtBox);
    objectSetBody(self, &self->softBox, 0xD, 0x1666);
    self->softBox.flags &= ~2;
    colliderListAdd(gColliders, &self->softBox);
    self->softBox.flags |= 1;
    placedGetMtx(self, &self->matrix);
    self->height = 0;
    self->throwWait = 0;
    bubblerStandInWater(self);
    self->spray = (Trail *) objectListMakeOwn(gObjects, 0x114, 4, self->pos.x, self->pos.y, self->pos.z);
    vecSet(&self->fins[0], self->pos.x, self->pos.y, self->pos.z);
    vecSet(&self->fins[1], self->pos.x, self->pos.y, self->pos.z);
    self->finsTaken = 1;
    mapAdd(self, 0xE98, 0xE9A, 1, 1);
    objectSetState(self, (Method) bubblerStartWait);
    self->barIcon = gCourseBar->add(0, 0xBA2, 0xE9A);
    bossStart(self);
}

/* @implements ov3:020E62E0 ds bubblerSetDifficulty */
void bubblerSetDifficulty(Bubbler *self, s32 difficulty)
{
    bossSetDifficulty(self, difficulty);
    if (difficulty == 0) {
        self->speed = 0x571;
    } else if (difficulty == 1) {
        self->speed = 0x59A;
    } else if (difficulty == 2) {
        self->speed = 0x548;
    }
}

/* @implements ov3:020E6320 ds bubblerMoveJoints */
void bubblerMoveJoints(Bubbler *self)
{
    self->skeleton = animPlayerGetLast(self->anim);
    animTrackSetData(self->skeleton, (void *) bubblerTakeJoint, self);
    animPlayerAddAllBones(self->anim);
}

/* @implements ov3:020E6348 ds bubblerTakeFin */
void bubblerTakeFin(Bubbler *self, s32 i, Mtx43 *place)
{
    self->finsTaken = 1;
    self->fins[i].x = place->m[3][0];
    self->fins[i].y = place->m[3][1];
    self->fins[i].z = place->m[3][2];
    MTX_MultVec43(&self->fins[i], &self->matrix, &self->fins[i]);
}

/* @implements ov3:020E6388 ds bubblerUpdateSpray
   the spray flies from one point between the fins to another */
void bubblerUpdateSpray(Bubbler *self)
{
    Vec at;
    Vec *v;

    vecLerp(&self->fins[0], &self->fins[1], &at, randomBelow(0x1000));
    v = &self->spray->from;
    v->x = at.x;
    v->y = at.y;
    v->z = at.z;
    vecLerp(&self->fins[0], &self->fins[1], &at, randomBelow(0x1000));
    v = &self->spray->to;
    v->x = at.x;
    v->y = at.y;
    v->z = at.z;
    self->spray->angle = self->rot.y;
    {
        Trail *spray = self->spray;

        spray->speed.x = 0;
        spray->speed.y = 0;
        spray->speed.z = 0;
    }
    twinTrailEmit(self->spray, 0x7FFF, 0x400, 0xE66, 0x1A);
}

/* @implements ov3:020E645C ds bubblerStopSound */
void bubblerStopSound(Bubbler *self)
{
    if (self->sound != 0 && soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements ov3:020E6488 ds bubblerSay */
void bubblerSay(Bubbler *self, s32 which)
{
    s16 sound;

    bossStopVoice(self);
    if (which == 0) {
        sound = 0x121;
    } else {
        sound = 0x10A;
    }
    self->voice = soundPlaySimple(sound, FX_ONE, 3, 0);
}

/* @implements ov3:020E64B8 ds bubblerCry
   one of two cries */
void bubblerCry(Bubbler *self)
{
    bossStopVoice(self);
    self->voice = soundPlaySimple(bubblerCries[randomBelow(2)], FX_ONE, 3, 0);
}

/* @implements ov3:020E6508 ds bubblerStandInWater
   looks for the ground from two units higher, and lies a little lower than it */
void bubblerStandInWater(Bubbler *self)
{
    GroundHit hit;

    self->pos.y += 0x2000;
    surfaceHitsInit(&hit, 1, 0);
    if (!areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, &hit)) {
        self->pos.y -= 0x2000;
    }
    self->pos.y = self->pos.y + self->height - 0xCCD;
    self->matrix.m[3][1] = self->pos.y;
    self->tilt = bossTiltWithGround(self, &hit);
}

/* @implements ov3:020E6578 ds bubblerGetThrowSpeed
   between two speeds where the rail's point allows a long throw, otherwise the lower one */
fx32 bubblerGetThrowSpeed(Bubbler *self, s32 kind)
{
    RailPoint *point;
    fx32 low, high;

    splineGetBetween(&self->rail, self->way, &point, 0, 0, 0, 0);
    if (point->kind == 0xBE && point->what == 1) {
        switch (kind) {
        case 0x156:
            low = 0x9C4;
            high = 0x9C4;
            break;
        case 0x157:
            low = 0x9C4;
            high = 0x1900;
            break;
        case 0x15A:
            low = 0x384;
            high = 0xE10;
            break;
        }
        return randomBetween(&gRandom, low, high);
    }
    switch (kind) {
    case 0x156:
        return 0x9C4;
    case 0x157:
        return 0x9C4;
    case 0x15A:
        return 0x384;
    }
    return 0;
}

/* @implements ov3:020E6614 ds bubblerThrow
   puts an object into the race, so far ahead of him and so much higher */
void *bubblerThrow(Bubbler *self, s32 kind, fx32 up, fx32 ahead)
{
    Vec at;
    Mtx43 turn;
    fx32 cos;
    Vec way;

    placedGetPos(self, &at.x, &at.y, &at.z);
    if (ahead != 0) {
        mtx43FromAngles(&turn, &self->rot, 3);
        way.x = -turn.m[2][0];
        way.y = -turn.m[2][1];
        way.z = -turn.m[2][2];
        VEC_MultAdd(ahead, &way, &at, &at);
    }
    at.y += up;
    return objectListMakeOwn(gObjects, kind, 4, at.x, at.y, at.z);
}

/* @implements ov3:020E667C ds bubblerTakeHit */
void bubblerTakeHit(Bubbler *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 7:
        break;
    case 0x15:
        objectSetState(self, (Method) bubblerRocketBeHit);
        break;
    case 0xE:
        if (self->difficulty == 2) {
            objectSetState(self, (Method) bubblerBalloonBeHit);
        }
        break;
    }
}

/* @implements ov3:020E66B4 ds bubblerHalt */
void bubblerHalt(Bubbler *self)
{
    if (!self->finished) {
        objectSetState(self, (Method) bubblerHaltWait);
    }
}

/* @implements ov3:020E66D0 ds bubblerUpdate */
void bubblerUpdate(Bubbler *self)
{
    bossUpdate(self);
    self->hurtBox.from.x = self->pos.x;
    self->hurtBox.from.y = self->pos.y;
    self->hurtBox.from.z = self->pos.z;
    self->hurtBox.from.y += 0xB33;
    self->softBox.from.x = self->pos.x;
    self->softBox.from.y = self->pos.y;
    self->softBox.from.z = self->pos.z;
    self->softBox.from.y += 0xB33;
    (self->*self->state)();
    animPlayerUpdateSame(self->anim);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->hurtBox.to.x = self->pos.x;
    self->hurtBox.to.y = self->pos.y;
    self->hurtBox.to.z = self->pos.z;
    self->hurtBox.to.y += 0xB33;
    self->softBox.to.x = self->pos.x;
    self->softBox.to.y = self->pos.y;
    self->softBox.to.z = self->pos.z;
    self->softBox.to.y += 0xB33;
    self->finsTaken = 0;
    bubblerCheckFinish(self);
}

/* @implements ov3:020E67BC ds bubblerWait
   a state */
void bubblerWait(Bubbler *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xF1D, 3, 0, 3, 0x400);
        bubblerMoveJoints(self);
    }
}

/* @implements ov3:020E67F0 ds bubblerRun
   a state: he swims on, and every hundred frames goes over to a throw */
void bubblerRun(Bubbler *self)
{
    fx32 step;

    if (objectIsNewState(self)) {
        fx32 speed = 0;

        self->speedShare = FX_ONE;
        switch (self->difficulty) {
        case 0:
            speed = 0xCCD;
            break;
        case 1:
            speed = FX_ONE;
            break;
        case 2:
            speed = FX_ONE;
            break;
        }
        animPlayerStartFile(self->anim, 0xF69, 3, 0, 3, speed);
        bubblerMoveJoints(self);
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
    if (self->sound == 0) {
        fx32 volume = soundGetVolumeAt(FX_ONE, &self->pos, &gCameras->now->pos, 0x640000, 3) >> 1;

        if (volume > 0) {
            self->sound = soundPlaySimple(0x39, volume, 2, 0);
            soundSetPitch(self->sound, -0x800);
        }
    }
    bubblerStandInWater(self);
    bossFaceWay(self);
    if (self->finsTaken) {
        bubblerUpdateSpray(self);
    }
    self->throwWait++;
    if (self->throwWait == 100) {
        self->throwWait = 0;
        switch (self->difficulty) {
        case 0:
            objectSetState(self, (Method) bubblerFirstRaceThrowSlick);
            break;
        case 1:
            if (randomBelow(2)) {
                objectSetState(self, (Method) bubblerRunThrowBubble);
            } else {
                objectSetState(self, (Method) bubblerRunThrowSlick);
            }
            break;
        case 2:
            if (randomBelow(2)) {
                objectSetState(self, (Method) bubblerRunThrowSeeker);
            } else {
                objectSetState(self, (Method) bubblerRunThrowMine);
            }
            break;
        }
    }
}

/* @implements ov3:020E69D0 ds bubblerChooseSide
   which side to throw to: the one the player is on, by chance when he is farther than 20 units away */
BOOL bubblerChooseSide(Bubbler *self)
{
    Vec to;
    Vec way;
    BOOL before;

    placedGetPos(gRacers[playersGetLocal()], &to.x, &to.y, &to.z);
    VEC_Subtract(&to, &self->pos, &to);
    if (FX_MUL(to.x, to.x) + FX_MUL(to.z, to.z) > 0x190000) {
        if (randomBelow(2)) {
            return 1;
        }
        return 0;
    }
    mtx43GetRow(&self->matrix, &way, 0);
    before = VEC_DotProduct(&to, &way) < 0 ? 1 : 0;
    if (before) {
        return 1;
    }
    return 0;
}

/* @implements ov3:020E6AA0 ds bubblerThrowMine
   a state: a mine, of one of two kinds in turn */
void bubblerThrowMine(Bubbler *self)
{
    s32 last;
    s32 frame;

    if (objectIsNewState(self)) {
        s32 kind;
        void *mine;
        fx32 angle, speed;

        bubblerStopSound(self);
        animPlayerStartFile(self->anim, 0xF67, 5, 0, 3, 0x800);
        self->skeleton = animPlayerGetLast(self->anim);
        bubblerMoveJoints(self);
        bubblerThrowCount++;
        if (bubblerThrowCount & 1) {
            kind = 0x156;
        } else {
            kind = 0x157;
        }
        mine = bubblerThrow(self, kind,
            trackPartsGetWater(gTrack, self->pos.x, self->pos.z, self->pos.y, 0x7FFFFFFF) - self->pos.y, -0x1000);
        if (!bubblerChooseSide(self)) {
            angle = 0x10000;
            speed = bubblerGetThrowSpeed(self, kind);
        } else {
            angle = 0x66000;
            speed = 0x9C4;
        }
        angle += randomBelow(10);
        bossMineThrow(mine, speed, angle - self->rot.y);
    }
    self->moveBody();
    self->way += self->speed;
    bubblerStandInWater(self);
    bossFaceWay(self);
    last = animStateGetFrames(self->skeleton);
    frame = animStateGetPos(self->skeleton) >> 12;
    if (frame == last - 1) {
        objectSetState(self, (Method) bubblerThrewMineRun);
    }
}

/* @implements ov3:020E6BEC ds bubblerThrowSlick
   a state: the object of kind 0x147, which stays where it falls */
void bubblerThrowSlick(Bubbler *self)
{
    s32 last;
    s32 frame;

    if (objectIsNewState(self)) {
        bubblerStopSound(self);
        animPlayerStartFile(self->anim, 0xF67, 5, 0, 3, 0x800);
        self->skeleton = animPlayerGetLast(self->anim);
        bubblerMoveJoints(self);
        bubblerThrow(self, 0x147,
            trackPartsGetWater(gTrack, self->pos.x, self->pos.z, self->pos.y, 0x7FFFFFFF) - self->pos.y, -0x1000);
    }
    self->moveBody();
    self->way += self->speed;
    bubblerStandInWater(self);
    bossFaceWay(self);
    last = animStateGetFrames(self->skeleton);
    frame = animStateGetPos(self->skeleton) >> 12;
    if (frame == last - 1) {
        objectSetState(self, (Method) bubblerThrewSlickRun);
    }
}

/* @implements ov3:020E6CBC ds bubblerThrowSeeker
   a state: the object of kind 0x15A, forward or back */
void bubblerThrowSeeker(Bubbler *self)
{
    s32 last;
    s32 frame;

    if (objectIsNewState(self)) {
        void *shot;
        fx32 angle, speed;

        bubblerStopSound(self);
        animPlayerStartFile(self->anim, 0xF67, 5, 0, 3, 0x800);
        self->skeleton = animPlayerGetLast(self->anim);
        bubblerMoveJoints(self);
        bubblerThrowCount++;
        shot = bubblerThrow(self, 0x15A, 0xCCD, -0x1000);
        if (!bubblerChooseSide(self)) {
            angle = 0;
            speed = bubblerGetThrowSpeed(self, 0x15A);
        } else {
            angle = 0x80000;
            speed = 0x384;
        }
        bossBubbleThrow(shot, speed, angle - self->rot.y);
    }
    self->moveBody();
    self->way += self->speed;
    bubblerStandInWater(self);
    bossFaceWay(self);
    last = animStateGetFrames(self->skeleton);
    frame = animStateGetPos(self->skeleton) >> 12;
    if (frame == last - 1) {
        objectSetState(self, (Method) bubblerThrewSeekerRun);
    }
}

/* @implements ov3:020E6DA8 ds bubblerThrowBubble
   a state: the object of kind 0x148 */
void bubblerThrowBubble(Bubbler *self)
{
    s32 last;
    s32 frame;

    if (objectIsNewState(self)) {
        bubblerStopSound(self);
        animPlayerStartFile(self->anim, 0xF67, 5, 0, 3, 0x800);
        self->skeleton = animPlayerGetLast(self->anim);
        bubblerMoveJoints(self);
        bubblerThrowCount++;
        bubblerThrow(self, 0x148, 0xCCD, -0x1000);
    }
    self->moveBody();
    self->way += self->speed;
    bubblerStandInWater(self);
    bossFaceWay(self);
    last = animStateGetFrames(self->skeleton);
    frame = animStateGetPos(self->skeleton) >> 12;
    if (frame == last - 1) {
        objectSetState(self, (Method) bubblerThrewBubbleRun);
    }
}

/* @implements ov3:020E6E68 ds bubblerBeHit
   a state: he is thrown up, turning round and round, and loses all his speed */
void bubblerBeHit(Bubbler *self)
{
    Mtx43 turn;
    fx32 cos;

    if (objectIsNewState(self)) {
        self->time = 0;
        self->spin = 0;
        animPlayerStartFile(self->anim, 0xF1C, 3, 0, 2, 0x400);
        bubblerMoveJoints(self);
        self->hurtBox.flags |= 1;
        self->softBox.flags &= ~1;
        mapRemove(self);
        mapAdd(self, 0xE99, 0xE9B, 1, 1);
        bubblerStopSound(self);
        bubblerCry(self);
    }
    self->moveBody();
    self->way += fxLerp(self->speed, 0, self->time);
    self->height = fxBump(0, FX_ONE, self->time);
    cos = fxCos(-self->spin);
    MTX_RotY43_(&turn, fxSin(-self->spin), cos);
    MTX_Concat43(&turn, &self->matrix, &self->matrix);
    bubblerStandInWater(self);
    bossFaceWay(self);
    self->spin += 0x1A99A;
    self->time += 0xCD;
    if (self->time > FX_ONE) {
        self->height = 0;
        objectSetState(self, (Method) bubblerHitRecover);
    }
}

/* @implements ov3:020E6F90 ds bubblerRecover
   a state */
void bubblerRecover(Bubbler *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xF68, 3, 0, 2, 0x400);
        bubblerMoveJoints(self);
        self->time = 0;
        self->hurtBox.flags &= ~1;
        self->softBox.flags |= 1;
        mapRemove(self);
        mapAdd(self, 0xE98, 0xE9A, 1, 1);
    }
    self->time += 0xA4;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) bubblerRecoveredRun);
    }
}

/* @implements ov3:020E7024 ds bubblerCheckFinish */
void bubblerCheckFinish(Bubbler *self)
{
    if (self->lap == self->laps + 1) {
        bubblerStopSound(self);
        self->finished = 1;
        if (bubblerIsHit != bubblerGetState(self)) {
            objectSetState(self, (Method) bubblerFinishWait);
        }
    }
}

}
