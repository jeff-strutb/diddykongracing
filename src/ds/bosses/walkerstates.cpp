/* walkerstates.cpp: what the first boss, which runs on four feet, does in a race: the states of waiting, running, being
   hit, sliding, getting up and running out, and the boxes at its feet, body and head that go with it.  Its making, model,
   sounds and way over the ground are in walkerboss.c. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct Walker : Boss {
    void *skeleton;                 /* 210 */
    fx32 frame;                     /* 214: of the gallop */
    _Bool stepped;                  /* 218: the first two feet are down */
    u8 pad219[0x3];
    s32 stepSound;                  /* 21C */
    fx32 speedShare;                /* 220 */
    Vec feet[4];                    /* 224 */
    Vec head;                       /* 254 */
    Hitbox legs[2];                 /* 260 */
    Hitbox bodyBox;                 /* 2E8 */
    Hitbox headBox;                 /* 32C */
    Trail *trail;                   /* 370 */
    fx32 time;                      /* 374: of the state, up to one */
    fx32 height;                    /* 378 */

    void run();
    void wait();
    void walkerBeHit();
    void walkerGetUp();
    void walkerRunOut();
    void walkerSlide();
};

/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Walker::*WalkerState)();
extern const WalkerState walkerFinishRunOut, walkerIsRunningOut, walkerIsWaiting, walkerIsHit, walkerRanOutWait,
    walkerGotUpRun, walkerSlidGetUp, walkerHitSlide, walkerIsRunning, walkerHaltWait, walkerRocketBeHit;
const WalkerState walkerHaltWait = &Walker::wait;
const WalkerState walkerIsRunning = &Walker::run;
const WalkerState walkerHitSlide = &Walker::walkerSlide;
const WalkerState walkerSlidGetUp = &Walker::walkerGetUp;
const WalkerState walkerGotUpRun = &Walker::run;
const WalkerState walkerRanOutWait = &Walker::wait;
const WalkerState walkerIsHit = &Walker::walkerBeHit;
const WalkerState walkerIsWaiting = &Walker::wait;
const WalkerState walkerIsRunningOut = &Walker::walkerRunOut;
const WalkerState walkerFinishRunOut = &Walker::walkerRunOut;
const WalkerState walkerRocketBeHit = &Walker::walkerBeHit;

static inline WalkerState walkerGetState(Walker *self) { return (WalkerState) self->state; }

fx32 walkerSlowShare(Walker *self);
void walkerSetLegBoxes(Walker *self, s32 on);
void walkerMoveJoints(Walker *self);
void walkerUpdateTrail(Walker *self, s32 dust, BOOL wide);
void walkerStopSteps(Walker *self);
void walkerRoar(Walker *self);
void walkerStandOnGround(Walker *self);
void walkerCheckFinish(Walker *self);

/* @implements ov3:020E579C ds walkerTakeHit
   a racer under it is knocked flat while the feet come down; a rocket throws it over */
void walkerTakeHit(Walker *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 7:
        if (self->frame > 0x9000) {
            gRacers[playersGetLocal()]->hitFlags |= 0x40;
        }
        break;
    case 0x15:
        objectSetState(self, (Method) walkerRocketBeHit);
        break;
    }
}

/* @implements ov3:020E57E4 ds walkerSetBoxStarts
   where the boxes come from in this frame: between the feet of each pair, the body and the head.  The original raises the
   end of the legs' boxes here, not the start; walkerSetBoxEnds sets that end afterwards */
void walkerSetBoxStarts(Walker *self)
{
    Vec middle;

    VEC_Subtract(&self->feet[1], &self->feet[0], &middle);
    VEC_MultAdd(0x800, &middle, &self->feet[0], &middle);
    self->legs[0].from.x = middle.x;
    self->legs[0].from.y = middle.y;
    self->legs[0].from.z = middle.z;
    self->legs[0].to.y += 0x4CD;
    VEC_Subtract(&self->feet[3], &self->feet[2], &middle);
    VEC_MultAdd(0x800, &middle, &self->feet[2], &middle);
    self->legs[1].from.x = middle.x;
    self->legs[1].from.y = middle.y;
    self->legs[1].from.z = middle.z;
    self->legs[1].to.y += 0x4CD;
    self->bodyBox.from.x = self->pos.x;
    self->bodyBox.from.y = self->pos.y;
    self->bodyBox.from.z = self->pos.z;
    self->bodyBox.from.y += 0x4CD;
    self->headBox.from.x = self->head.x;
    self->headBox.from.y = self->head.y;
    self->headBox.from.z = self->head.z;
}

/* @implements ov3:020E58CC ds walkerSetBoxEnds */
void walkerSetBoxEnds(Walker *self)
{
    Vec middle;

    VEC_Subtract(&self->feet[1], &self->feet[0], &middle);
    VEC_MultAdd(0x800, &middle, &self->feet[0], &middle);
    self->legs[0].to.x = middle.x;
    self->legs[0].to.y = middle.y;
    self->legs[0].to.z = middle.z;
    self->legs[0].to.y += 0x4CD;
    VEC_Subtract(&self->feet[3], &self->feet[2], &middle);
    VEC_MultAdd(0x800, &middle, &self->feet[2], &middle);
    self->legs[1].to.x = middle.x;
    self->legs[1].to.y = middle.y;
    self->legs[1].to.z = middle.z;
    self->legs[1].to.y += 0x4CD;
    self->bodyBox.to.x = self->pos.x;
    self->bodyBox.to.y = self->pos.y;
    self->bodyBox.to.z = self->pos.z;
    self->bodyBox.to.y += 0x4CD;
    self->headBox.to.x = self->head.x;
    self->headBox.to.y = self->head.y;
    self->headBox.to.z = self->head.z;
}

/* @implements ov3:020E59AC ds walkerHalt */
void walkerHalt(Walker *self)
{
    if (!self->finished) {
        objectSetState(self, (Method) walkerHaltWait);
    }
}

/* @implements ov3:020E59C8 ds walkerUpdate */
void walkerUpdate(Walker *self)
{
    bossUpdate(self);
    walkerSetBoxStarts(self);
    (self->*self->state)();
    if (walkerIsRunning != walkerGetState(self)) {
        animPlayerUpdateSame(self->anim);
    }
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    walkerSetBoxEnds(self);
    walkerCheckFinish(self);
}

/* @implements ov3:020E5A58 ds walkerWait
   a state */
void walkerWait(Walker *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x4B9, 3, 0, 3, 0x400);
    }
}

/* @implements ov3:020E5A80 ds walkerRun
   a state: gathers speed, and each time a pair of feet comes down there is a step to hear */
void walkerRun(Walker *self)
{
    fx32 step;
    fx32 frame;
    BOOL down;

    if (objectIsNewState(self)) {
        fx32 share = walkerSlowShare(self);

        self->speedShare = FX_ONE;
        animPlayerStartFile(self->anim, 0x4B8, 5, 0, 3, share);
        walkerMoveJoints(self);
        walkerSetLegBoxes(self, 0);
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
    animPlayerUpdate(self->anim, 3, FX_MulFunc(walkerSlowShare(self), self->speedShare));
    self->way += step;
    walkerStandOnGround(self);
    bossFaceWay(self);

    frame = animStateGetPos(self->skeleton);
    self->frame = frame;
    if (frame < 0x8800) {
        self->legs[0].kind = 0xD;
        self->legs[1].kind = 0xD;
    } else if (frame >= 0x8800 && frame <= 0xA000) {
        self->legs[0].kind = 0xB;
        self->legs[1].kind = 0xB;
    }
    walkerUpdateTrail(self, 0x1800, 1);

    down = 0;
    if (!self->stepped && frame >= 0 && frame <= 0x3000) {
        down = 1;
        self->stepped = 1;
    } else if (self->stepped && frame >= 0x7000 && frame <= 0x9000) {
        self->stepped = 0;
        down = 1;
    }
    if (down) {
        fx32 volume = soundGetVolumeAt(FX_ONE, &self->pos, &gCameras->now->pos, 0x640000, 3) >> 1;

        if (volume > 0) {
            soundPlaySimple(0x3D, volume, 2, 0);
        }
    }
}

/* @implements ov3:020E5C00 ds walkerBeHit
   a state: it is thrown up and comes down again, at half its speed in the end */
void walkerBeHit(Walker *self)
{
    if (objectIsNewState(self)) {
        self->time = 0;
        animPlayerStartFile(self->anim, 0x4B7, 5, 0, 2, 0x400);
        walkerMoveJoints(self);
        walkerSetLegBoxes(self, 1);
        self->bodyBox.kind = 0xD;
        mapRemove(self);
        mapAdd(self, 0xD24, 0xD25, 1, 1);
        walkerStopSteps(self);
        walkerRoar(self);
    }
    self->moveBody();
    self->way += fxLerp(self->speed, self->speed >> 1, self->time);
    self->height = fxBump(0, FX_ONE, self->time);
    walkerStandOnGround(self);
    bossFaceWay(self);
    self->time += 0xCD;
    if (self->time > FX_ONE) {
        self->height = 0;
        objectSetState(self, (Method) walkerHitSlide);
    }
}

/* @implements ov3:020E5CE0 ds walkerSlide
   a state: slides on until it stands */
void walkerSlide(Walker *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xF1F, 5, 0, 2, 0x400);
        walkerMoveJoints(self);
        self->speedShare = 0x800;
        self->bodyBox.kind = 0xB;
        if (self->stepSound == 0 || !soundIsPlaying(self->stepSound)) {
            self->stepSound = soundPlaySimple(0x17, FX_ONE, 3, 0);
        }
        soundSetPitch(self->stepSound, -0x2500);
    }
    self->moveBody();
    self->speedShare -= 0x29;
    if (self->speedShare < 0) {
        self->speedShare = 0;
    }
    self->way += FX_MulFunc(self->speed, self->speedShare);
    walkerStandOnGround(self);
    bossFaceWay(self);
    if (self->speedShare == 0) {
        walkerStopSteps(self);
        objectSetState(self, (Method) walkerSlidGetUp);
    }
    walkerUpdateTrail(self, 0x3000, 0);
}

/* @implements ov3:020E5DC8 ds walkerGetUp
   a state */
void walkerGetUp(Walker *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x4BA, 5, 0, 2, 0x400);
        walkerMoveJoints(self);
        self->time = 0;
        mapRemove(self);
        mapAdd(self, 0xD22, 0xD23, 1, 1);
    }
    self->time += 0xA4;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) walkerGotUpRun);
    }
}

/* @implements ov3:020E5E3C ds walkerRunOut
   a state: after the last lap it slows down and stops, at the latest before the end of the rail */
void walkerRunOut(Walker *self)
{
    fx32 share = walkerSlowShare(self);
    fx32 step;

    if (objectIsNewState(self)) {
        self->speedShare = FX_ONE;
        walkerSetLegBoxes(self, 1);
        self->bodyBox.kind = 0xB;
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
    animPlayerUpdate(self->anim, 3, FX_MulFunc(share, self->speedShare));
    self->way += step;
    walkerStandOnGround(self);
    bossFaceWay(self);
    if (self->speedShare <= 0 || self->way >= self->rail.lengths[self->rail.count - 2]) {
        objectSetState(self, (Method) walkerRanOutWait);
    }
}

/* @implements ov3:020E5F18 ds walkerCheckFinish */
void walkerCheckFinish(Walker *self)
{
    if (self->lap == self->laps + 1) {
        self->finished = 1;
        if (walkerIsHit != walkerGetState(self)
            && walkerIsWaiting != walkerGetState(self)
            && walkerIsRunningOut != walkerGetState(self)) {
            objectSetState(self, (Method) walkerFinishRunOut);
        }
    }
}

}
