/* smokey.cpp: Smokey, the boss who flies.  At the start he runs, spreads his wings and takes off; from then on his height
   follows the rail, he flaps while it rises and glides while it falls, and after the last lap he comes down again.  In the
   second race and against others he fires at the player every 65 frames. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct Smokey : Boss {
    Mtx43 way43;                    /* 210: the way the rail goes, without his size */
    fx32 landWay;                   /* 240: where along the rail the last lap's landing begins */
    u8 pad244[0x4];
    s32 heightMode;                 /* 248: 0 on the ground, 1 taking off, 2 on the rail, 3 landing */
    fx32 lastHeight;                /* 24C */
    fx32 heightTime;                /* 250: of taking off or landing, up to one */
    fx32 speedShare;                /* 254 */
    s32 keptFrame;                  /* 258: of the animation when the glide began */
    Hitbox box;                     /* 25C */
    u8 pad2A0[0x4];
    fx32 time;                      /* 2A4: of the state, up to one */
    s32 fireWait;                   /* 2A8: frames since the last shot */
    _Bool fire;                     /* 2AC */

    void run();
    void wait();
    void smokeyBeHit();
    void smokeyEndFlap();
    void smokeyGlide();
    void smokeyRecover();
    void smokeyRunUp();
    void smokeySpreadWings();
    void smokeyTakeOff();
};

extern u8 vtSmokey[];
extern u8 vtSmokeyPart[];
/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Smokey::*SmokeyState)();
extern const SmokeyState smokeyFinishWait, smokeyRecoveredRun, smokeyHitRecover, smokeyEndedFlapGlide, smokeyTookOffRun,
    smokeySpreadTakeOff, smokeyRanUpSpreadWings, smokeyRisesRun, smokeyRisesIsRunning, smokeySinksEndFlap,
    smokeySinksIsRunning, smokeyIsRecovering, smokeyIsHit, smokeyGoRunUp, smokeyRocketBeHit, smokeyStartWait;
extern const s32 smokeyCries[2];
const SmokeyState smokeyStartWait = &Smokey::wait;
const SmokeyState smokeyRocketBeHit = &Smokey::smokeyBeHit;
const SmokeyState smokeyGoRunUp = &Smokey::smokeyRunUp;
const SmokeyState smokeyIsHit = &Smokey::smokeyBeHit;
const SmokeyState smokeyIsRecovering = &Smokey::smokeyRecover;
const SmokeyState smokeySinksIsRunning = &Smokey::run;
const SmokeyState smokeySinksEndFlap = &Smokey::smokeyEndFlap;
const SmokeyState smokeyRisesIsRunning = &Smokey::run;
const SmokeyState smokeyRisesRun = &Smokey::run;
const SmokeyState smokeyRanUpSpreadWings = &Smokey::smokeySpreadWings;
const SmokeyState smokeySpreadTakeOff = &Smokey::smokeyTakeOff;
const SmokeyState smokeyTookOffRun = &Smokey::run;
const SmokeyState smokeyEndedFlapGlide = &Smokey::smokeyGlide;
const SmokeyState smokeyHitRecover = &Smokey::smokeyRecover;
const SmokeyState smokeyRecoveredRun = &Smokey::run;
const SmokeyState smokeyFinishWait = &Smokey::wait;
const s32 smokeyCries[2] = { 0x108, 0x109 };

static inline SmokeyState smokeyGetState(Smokey *self) { return (SmokeyState) self->state; }

fx32 fxSinCos(fx32 angle, fx32 *cos);
void vecTurnY(Vec *v, Vec *to, fx32 cos, fx32 sin);
void bossFireThrow(void *shot, Vec *way);

fx32 smokeyGetFlapSpeed(Smokey *self);
fx32 smokeyGetFireAngle(Smokey *self);
BOOL smokeyCheckFinish(Smokey *self);

/* @implements ov3:020E7088 ds smokeyDestroy */
Smokey *smokeyDestroy(Smokey *self)
{
    *(void **) self = vtSmokey;
    self->vt2 = vtSmokeyPart;
    colliderListTake(gColliders, &self->box);
    modelDestroy(&self->model);
    bossDestroyBase(self);
    return self;
}

/* @implements ov3:020E70C0 ds smokeyDelete */
Smokey *smokeyDelete(Smokey *self)
{
    *(void **) self = vtSmokey;
    self->vt2 = vtSmokeyPart;
    colliderListTake(gColliders, &self->box);
    modelDestroy(&self->model);
    bossDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E7100 ds smokeyStart */
void smokeyStart(Smokey *self)
{
    fx32 scale;

    modelLoad(&self->model, 0x336);
    scale = self->kind->scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->kind->height, 0);
    self->shadowScale = FX_MulFunc(0x800, scale);
    splineStartAtId(&self->rail, 0, gSetups, 0xA);
    self->way = 0;
    self->landWay = FX_MulFunc(self->rail.lengths[self->rail.count - 2], 0xFAE);
    self->heightMode = 0;
    self->heightTime = 0;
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
    self->fireWait = 0;
    self->fire = 0;
    mapAdd(self, 0xF18, 0xF1A, 1, 1);
    objectSetState(self, (Method) smokeyStartWait);
    self->barIcon = gCourseBar->add(0, 0xBA2, 0xF1A);
    bossStart(self);
}

/* @implements ov3:020E7280 ds smokeySetDifficulty */
void smokeySetDifficulty(Smokey *self, s32 difficulty)
{
    bossSetDifficulty(self, difficulty);
    if (difficulty == 0) {
        self->speed = 0x5C3;
    } else if (difficulty == 1) {
        self->speed = 0x63D;
    } else if (difficulty == 2) {
        self->speed = 0x571;
    }
}

/* @implements ov3:020E72C0 ds smokeyGetFlapSpeed
   the same for every difficulty */
fx32 smokeyGetFlapSpeed(Smokey *self)
{
    switch (self->difficulty) {
    case 0:
        return 0xB33;
    case 1:
        return 0xB33;
    case 2:
        return 0xB33;
    }
    return 0;
}

/* @implements ov3:020E72E8 ds smokeySay */
void smokeySay(Smokey *self, s32 which)
{
    s16 sound;

    bossStopVoice(self);
    if (which == 0) {
        sound = 0x122;
    } else {
        sound = 0x107;
    }
    self->voice = soundPlaySimple(sound, FX_ONE, 3, 0);
}

/* @implements ov3:020E7318 ds smokeyCry
   one of two cries */
void smokeyCry(Smokey *self)
{
    bossStopVoice(self);
    self->voice = soundPlaySimple(smokeyCries[randomBelow(2)], FX_ONE, 3, 0);
}

/* @implements ov3:020E7368 ds smokeyMoveBody
   near the end of the third lap the landing begins */
void smokeyMoveBody(Smokey *self)
{
    splineGetMatrix(&self->rail, &self->way, &self->pos, NULL, &self->way43);
    MTX_ScaleApply43(&self->way43, &self->matrix, self->scale.x, self->scale.y, self->scale.z);
    if (self->lap == 3 && self->way >= self->landWay) {
        self->heightMode = 3;
    }
}

/* @implements ov3:020E73C4 ds smokeyTakeHit */
void smokeyTakeHit(Smokey *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 7:
        break;
    case 0x15:
        objectSetState(self, (Method) smokeyRocketBeHit);
        break;
    }
}

/* @implements ov3:020E73E0 ds smokeyFindGround
   the height of the ground, looked for from one and a half units above; his own where there is none */
fx32 smokeyFindGround(Smokey *self, GroundHit *hit)
{
    Vec at;

    at.x = self->pos.x;
    at.y = self->pos.y;
    at.z = self->pos.z;
    at.y += 0x1800;
    if (!areaTreeFindGround(gGround->ground, &at, &at, 0, 0, hit)) {
        at.y -= 0x1800;
    }
    return at.y;
}

/* @implements ov3:020E7424 ds smokeyStepHeight
   goes over from the last height to the present one */
fx32 smokeyStepHeight(Smokey *self, fx32 step)
{
    fx32 height = fxLerp(self->lastHeight, self->pos.y, self->heightTime);

    self->heightTime += step;
    return height;
}

/* @implements ov3:020E7448 ds smokeyFire
   lets the shot he has ready go, turned to the side the player is on, by chance when he is farther than 20 units away */
void smokeyFire(Smokey *self)
{
    if (self->fire) {
        Vec to;
        Vec from;
        Vec way;
        Vec row;
        fx32 cos, sin, angle;
        void *shot;
        BOOL side;

        self->fire = 0;
        placedGetPos(self, &from.x, &from.y, &from.z);
        vecSet(&way, -self->way43.m[2][0], -self->way43.m[2][1], -self->way43.m[2][2]);
        VEC_MultAdd(0x1CCD, &way, &from, &from);
        from.y += 0x119A;
        shot = objectListMakeOwn(gObjects, 0x158, 4, from.x, from.y, from.z);
        placedGetPos(gRacers[playersGetLocal()], &to.x, &to.y, &to.z);
        VEC_Subtract(&to, &self->pos, &to);
        if (FX_MUL(to.x, to.x) + FX_MUL(to.z, to.z) > 0x190000) {
            side = randomBelow(2) == 1 ? 1 : 0;
        } else {
            mtx43GetRow(&self->matrix, &row, 0);
            side = VEC_DotProduct(&to, &row) < 0 ? 1 : 0;
        }
        angle = smokeyGetFireAngle(self);
        if (!side) {
            angle = -angle;
        }
        sin = fxSinCos(angle, &cos);
        vecSet(&way, self->way43.m[2][0], self->way43.m[2][1], self->way43.m[2][2]);
        vecTurnY(&way, &way, cos, sin);
        bossFireThrow(shot, &way);
    }
}

/* @implements ov3:020E75B0 ds smokeyGetFireAngle
   narrower where the rail's point says so */
fx32 smokeyGetFireAngle(Smokey *self)
{
    RailPoint *point;

    splineGetBetween(&self->rail, self->way, &point, NULL, 0, NULL, NULL);
    if (point->kind == 0xBE && point->what == 1) {
        return 0xC000;
    }
    return 0x10000;
}

/* @implements ov3:020E75EC ds smokeyGo */
void smokeyGo(Smokey *self)
{
    objectSetState(self, (Method) smokeyGoRunUp);
}

/* @implements ov3:020E75FC ds smokeyUpdate */
void smokeyUpdate(Smokey *self)
{
    GroundHit hit;
    fx32 before;

    bossUpdate(self);
    before = self->pos.y;
    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    self->box.from.y += 0x800;
    (self->*self->state)();
    self->moveBody();
    bossFaceWay(self);
    surfaceHitsInit(&hit, 1, 0);
    switch (self->heightMode) {
    case 0:
        self->matrix.m[3][1] = self->pos.y = smokeyFindGround(self, &hit);
        self->lastHeight = self->pos.y;
        break;
    case 1:
        self->matrix.m[3][1] = self->pos.y = smokeyStepHeight(self, 0xCD);
        if (self->heightTime >= FX_ONE) {
            self->heightTime = 0;
            self->heightMode = 2;
        }
        break;
    case 2:
        if (!(smokeyIsHit == smokeyGetState(self)
            || smokeyIsRecovering == smokeyGetState(self))) {
            if (before > self->pos.y && smokeySinksIsRunning == smokeyGetState(self)) {
                objectSetState(self, (Method) smokeySinksEndFlap);
            } else if (before < self->pos.y && smokeyRisesIsRunning != smokeyGetState(self)) {
                objectSetState(self, (Method) smokeyRisesRun);
            }
            self->lastHeight = self->pos.y;
        }
        break;
    case 3:
        self->pos.y = smokeyFindGround(self, &hit);
        self->matrix.m[3][1] = self->pos.y = smokeyStepHeight(self, 0x66);
        if (self->heightTime >= FX_ONE) {
            self->heightTime = FX_ONE;
        }
        break;
    }
    self->tilt = bossTiltWithGround(self, &hit);
    animPlayerUpdateSame(self->anim);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    smokeyFire(self);
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
    self->box.to.y += 0x800;
}

/* @implements ov3:020E7854 ds smokeyWait
   a state, on the ground */
void smokeyWait(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xFA4, 5, 0, 3, 0x400);
        self->heightMode = 0;
    }
}

/* the step along the rail while he gathers speed */
static inline fx32 smokeyGatherSpeed(Smokey *self)
{
    fx32 step = self->speed;

    if (self->speedShare < FX_ONE) {
        self->speedShare = self->speedShare > FX_ONE ? FX_ONE : self->speedShare + 0xCD;
        step = FX_MulFunc(self->speed, self->speedShare);
    }
    return step;
}

/* @implements ov3:020E788C ds smokeyRunUp
   a state: the first of the start */
void smokeyRunUp(Smokey *self)
{
    if (objectIsNewState(self)) {
        self->speedShare = FX_ONE;
        animPlayerStartFile(self->anim, 0xF66, 5, 0, 3, FX_ONE);
    }
    self->way += smokeyGatherSpeed(self);
    if (animPlayerGetLoops(self->anim) == 1) {
        objectSetState(self, (Method) smokeyRanUpSpreadWings);
    }
}

/* @implements ov3:020E7910 ds smokeySpreadWings
   a state */
void smokeySpreadWings(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xFA5, 5, 0, 2, 0x333);
    }
    self->way += smokeyGatherSpeed(self);
    if (animPlayerGetLoops(self->anim) == 1) {
        objectSetState(self, (Method) smokeySpreadTakeOff);
    }
}

/* @implements ov3:020E7994 ds smokeyTakeOff
   a state */
void smokeyTakeOff(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xFA3, 5, 0, 2, smokeyGetFlapSpeed(self));
        self->heightMode = 1;
    }
    self->way += smokeyGatherSpeed(self);
    if (animPlayerGetLoops(self->anim) == 1) {
        objectSetState(self, (Method) smokeyTookOffRun);
    }
}

/* @implements ov3:020E7A20 ds smokeyRun
   a state: he flaps, and but for the first race makes a shot ready every 65 frames */
void smokeyRun(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xFA2, 5, 0, 3, smokeyGetFlapSpeed(self));
    }
    if (!smokeyCheckFinish(self)) {
        self->way += self->speed;
        if (self->difficulty != 0) {
            self->fireWait++;
            if (self->fireWait == 65) {
                self->fireWait = 0;
                if (!self->fire) {
                    self->fire = 1;
                }
            }
        }
    }
}

/* @implements ov3:020E7AA8 ds smokeyEndFlap
   a state: the flap in hand is finished before he glides */
void smokeyEndFlap(Smokey *self)
{
    u16 *skeleton = (u16 *) animPlayerGetLast(self->anim);

    if (objectIsNewState(self)) {
        self->keptFrame = skeleton[2];
    }
    if (!smokeyCheckFinish(self)) {
        self->way += self->speed;
        if (skeleton[2] > self->keptFrame) {
            objectSetState(self, (Method) smokeyEndedFlapGlide);
        }
    }
}

/* @implements ov3:020E7B00 ds smokeyGlide
   a state */
void smokeyGlide(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xF64, 5, 0, 2, smokeyGetFlapSpeed(self));
    }
    if (!smokeyCheckFinish(self)) {
        self->way += self->speed;
    }
}

/* @implements ov3:020E7B4C ds smokeyBeHit
   a state: he loses all his speed */
void smokeyBeHit(Smokey *self)
{
    if (objectIsNewState(self)) {
        self->time = 0;
        animPlayerStartFile(self->anim, 0xF65, 0, 0, 2, 0x400);
        smokeyCry(self);
    }
    if (!smokeyCheckFinish(self)) {
        self->way += fxLerp(self->speed, 0, self->time);
        self->time += 0xCD;
        if (self->time > FX_ONE) {
            objectSetState(self, (Method) smokeyHitRecover);
        }
    }
}

/* @implements ov3:020E7BD0 ds smokeyRecover
   a state: he flaps on the spot */
void smokeyRecover(Smokey *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0xFA2, 0, 0, 3, 0x1D9A);
        self->time = 0;
    }
    self->time += 0x7B;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) smokeyRecoveredRun);
    }
}

/* @implements ov3:020E7C2C ds smokeyCheckFinish */
BOOL smokeyCheckFinish(Smokey *self)
{
    if (self->lap == self->laps + 1) {
        objectSetState(self, (Method) smokeyFinishWait);
        self->finished = 1;
        return 1;
    }
    return 0;
}

}
