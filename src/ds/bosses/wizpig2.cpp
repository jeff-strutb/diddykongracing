/* wizpig2.cpp: Wizpig on his rocket, the last boss.  He takes off at the start, follows the rail's height, and lands
   after the third lap; the rocket's flame is an object of its own.  At the end of the file is the spark that runs round
   him when a racer has bumped into him. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

/* the flame: BossBreath of bossBreath.cpp */
struct Rocket {
    u8 pad0[0x120];
    fx32 up;                        /* 120: how far over the place the puffs begin */
    u8 pad124[0xC];
    Vec glow;                       /* 130: where the glow stands, in his own directions */
};

struct Wizpig2 : Boss {
    fx32 landWay;                   /* 210: where along the rail the last lap's landing begins */
    void *skeleton;                 /* 214 */
    s32 heightMode;                 /* 218: 0 on the ground, 1 taking off, 2 on the rail, 3 landing */
    fx32 lastHeight;                /* 21C */
    fx32 heightTime;                /* 220: of taking off or landing, up to one */
    fx32 speedShare;                /* 224 */
    s32 keptFrame;                  /* 228: of the animation when he began to sink */
    Vec head;                       /* 22C: one joint of the model */
    Hitbox headBox;                 /* 238 */
    Hitbox box;                     /* 27C */
    u8 pad2C0[0x4];
    fx32 time;                      /* 2C4: of the state, up to one */
    Mtx43 way43;                    /* 2C8: the way the rail goes, without his size */
    Rocket *rocket;                 /* 2F8 */

    void run();
    void wait();
    void wizpig2BeBumped();
    void wizpig2BeHit();
    void wizpig2EndRise();
    void wizpig2Ignite();
    void wizpig2Recover();
    void wizpig2Sink();
    void wizpig2TakeOff();
};

struct Spark {
    virtual void start();
    u8 pad4[0x1C];
    Vec pos;                        /* 20 */
    Vec scale;                      /* 2C */
    Vec rot;                        /* 38 */
    u8 pad44[0x4];
    void *vt2;                      /* 48 */
    u8 pad4C[0x20];
    s16 polygon;                    /* 6C */
    u8 pad6E[0xA];
    Model model;                    /* 78 */
    Mtx43 matrix;                   /* 9C */
    fx32 radiusX;                   /* CC */
    fx32 radiusY;                   /* D0 */
    fx32 radiusZ;                   /* D4 */
    s32 sound;                      /* D8 */
    Wizpig2 *owner;                 /* DC */
};

typedef struct { u8 pad0[0x14]; } DrawState;

extern u8 vtWizpig2[];
extern u8 vtWizpig2Part[];
extern u8 vtSpark[];
extern u8 vtSparkPart[];
/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Wizpig2::*Wizpig2State)();
extern const Wizpig2State wizpig2FinishWait, wizpig2RecoveredRun, wizpig2SpareWait, wizpig2BumpedRun, wizpig2EndedRiseSink,
    wizpig2TookOffRun, wizpig2IgnitedTakeOff, wizpig2RisesRun, wizpig2HitRecover, wizpig2SinksEndRise,
    wizpig2SinksIsRunning, wizpig2IsBumped, wizpig2IsRecovering, wizpig2IsHit, wizpig2GoIgnite, wizpig2RocketBeHit,
    wizpig2RacerBeBumped, wizpig2RacerIsBumped, wizpig2StartWait, wizpig2RisesIsRunning;
extern const s32 wizpig2Cries[2];
extern const s32 wizpig2Laughs[3];
const Wizpig2State wizpig2RisesIsRunning = &Wizpig2::run;
const Wizpig2State wizpig2StartWait = &Wizpig2::wait;
const Wizpig2State wizpig2RacerIsBumped = &Wizpig2::wizpig2BeBumped;
const Wizpig2State wizpig2RacerBeBumped = &Wizpig2::wizpig2BeBumped;
const Wizpig2State wizpig2RocketBeHit = &Wizpig2::wizpig2BeHit;
const Wizpig2State wizpig2GoIgnite = &Wizpig2::wizpig2Ignite;
const Wizpig2State wizpig2IsHit = &Wizpig2::wizpig2BeHit;
const Wizpig2State wizpig2IsRecovering = &Wizpig2::wizpig2Recover;
const Wizpig2State wizpig2IsBumped = &Wizpig2::wizpig2BeBumped;
const Wizpig2State wizpig2SinksIsRunning = &Wizpig2::run;
const Wizpig2State wizpig2SinksEndRise = &Wizpig2::wizpig2EndRise;
const Wizpig2State wizpig2HitRecover = &Wizpig2::wizpig2Recover;
const Wizpig2State wizpig2RisesRun = &Wizpig2::run;
const Wizpig2State wizpig2IgnitedTakeOff = &Wizpig2::wizpig2TakeOff;
const Wizpig2State wizpig2TookOffRun = &Wizpig2::run;
const Wizpig2State wizpig2EndedRiseSink = &Wizpig2::wizpig2Sink;
const Wizpig2State wizpig2BumpedRun = &Wizpig2::run;
const Wizpig2State wizpig2SpareWait = &Wizpig2::wait;
const Wizpig2State wizpig2RecoveredRun = &Wizpig2::run;
const Wizpig2State wizpig2FinishWait = &Wizpig2::wait;
const s32 wizpig2Cries[2] = { 0xFB, 0xFC };
const s32 wizpig2Laughs[3] = { 0xF7, 0xF8, 0xF9 };

static inline Wizpig2State wizpig2GetState(Wizpig2 *self) { return (Wizpig2State) self->state; }

void drawListBegin(DrawState *self);
void drawListEnd(DrawState *self);
void keptListBegin(s32 size, s16 *polygon, DrawState *state);
void keptListDraw(s32 polygon);
void keptListEnd(s32 polygon, DrawState *state);
void solidObjectDestroy2(void *self);
void modelFinish(Model *self, DrawState *state);
void modelBegin(Model *self, void *camera, Mtx43 *matrix, DrawState *state);
void bossBreathCreate(Rocket *self, s32 a);
void bossBreathPlace(Rocket *self, Mtx43 *way);
void bossBreathBegin(Rocket *self);                   /* burns high */
void bossBreathEnd(Rocket *self, s32 out);          /* burns low */

void wizpig2TakeHead(Wizpig2 *self, Mtx43 *place);
BOOL wizpig2CheckFinish(Wizpig2 *self);

/* @implements ov3:020E943C ds wizpig2TakeJoint
   called for each joint of the model as it is moved */
void wizpig2TakeJoint(s32 joint, Mtx43 *place, Wizpig2 *self)
{
    if (joint == 0x18) {
        wizpig2TakeHead(self, place);
    }
}

/* @implements ov3:020E944C ds wizpig2Destroy */
Wizpig2 *wizpig2Destroy(Wizpig2 *self)
{
    *(void **) self = vtWizpig2;
    self->vt2 = vtWizpig2Part;
    colliderListTake(gColliders, &self->box);
    colliderListTake(gColliders, &self->headBox);
    modelDestroy(&self->model);
    if (self->rocket != NULL) {
        objectKill(self->rocket);
        self->rocket = NULL;
    }
    bossDestroyBase(self);
    return self;
}

/* @implements ov3:020E94A8 ds wizpig2Delete */
Wizpig2 *wizpig2Delete(Wizpig2 *self)
{
    *(void **) self = vtWizpig2;
    self->vt2 = vtWizpig2Part;
    colliderListTake(gColliders, &self->box);
    colliderListTake(gColliders, &self->headBox);
    modelDestroy(&self->model);
    if (self->rocket != NULL) {
        objectKill(self->rocket);
        self->rocket = NULL;
    }
    bossDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E950C ds wizpig2Start */
void wizpig2Start(Wizpig2 *self)
{
    fx32 scale;
    Rocket *rocket;

    modelLoad(&self->model, 0x10C2);
    scale = self->kind->height;
    placedSetScale(self, scale, scale, scale);
    self->shadowScale = FX_MulFunc(0x2800, scale);
    splineStartAtId(&self->rail, 0, gSetups, 0xA);
    self->way = 0;
    self->landWay = FX_MulFunc(self->rail.lengths[self->rail.count - 2], 0xF9A);
    self->heightMode = 0;
    self->heightTime = 0;
    self->moveBody();
    self->radiusX = FX_MulFunc(0x2000, scale);
    self->radiusY = FX_MulFunc(0x2000, scale);
    self->radiusZ = FX_MulFunc(0x2000, scale);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->light = textureUse(0x3DF99785, 0);
    objectSetBody(self, &self->box, 0x1A, 0xB33);
    self->box.flags &= ~2;
    colliderSetKind(&self->box, 0x15);
    colliderSetKind(&self->box, 7);
    colliderListAdd(gColliders, &self->box);
    objectSetBody(self, &self->headBox, 0xB, 0x99A);
    self->headBox.flags &= ~2;
    colliderSetKind(&self->headBox, 0x15);
    colliderListAdd(gColliders, &self->headBox);
    placedGetMtx(self, &self->matrix);
    mapAdd(self, 0x11BD, 0x11BE, 1, 1);
    objectSetState(self, (Method) wizpig2StartWait);
    self->barIcon = gCourseBar->add(0, 0xBA2, 0x11BE);
    self->flags |= 4;
    self->rocket = (Rocket *) objectListMakeOwn(gObjects, 0x15B, 4, self->pos.x, self->pos.y, self->pos.z);
    rocket = self->rocket;
    rocket->glow.x = 0;
    rocket->glow.y = 0x666;
    rocket->glow.z = 0xCCD;
    bossBreathCreate(self->rocket, 8);
    self->rocket->up = 0x666;
    bossStart(self);
}

/* @implements ov3:020E9724 ds wizpig2SetDifficulty */
void wizpig2SetDifficulty(Wizpig2 *self, s32 difficulty)
{
    bossSetDifficulty(self, difficulty);
    self->speed = 0x600;
}

/* @implements ov3:020E9738 ds wizpig2Say
   one of three laughs when he is ahead */
void wizpig2Say(Wizpig2 *self, s32 which)
{
    s16 sound;

    bossStopVoice(self);
    if (which == 0) {
        sound = wizpig2Laughs[randomBelow(3)];
    } else {
        sound = 0xFA;
    }
    self->voice = soundPlaySimple(sound, FX_ONE, 3, 0);
}

/* @implements ov3:020E9798 ds wizpig2Cry
   one of two cries */
void wizpig2Cry(Wizpig2 *self)
{
    bossStopVoice(self);
    self->voice = soundPlaySimple(wizpig2Cries[randomBelow(2)], FX_ONE, 3, 0);
}

/* @implements ov3:020E97E8 ds wizpig2TakeHead */
void wizpig2TakeHead(Wizpig2 *self, Mtx43 *place)
{
    self->head.x = place->m[3][0];
    self->head.y = place->m[3][1];
    self->head.z = place->m[3][2];
    MTX_MultVec43(&self->head, &self->matrix, &self->head);
}

/* @implements ov3:020E9814 ds wizpig2MoveJoints */
void wizpig2MoveJoints(Wizpig2 *self)
{
    self->skeleton = animPlayerGetLast(self->anim);
    animTrackSetData(self->skeleton, (void *) wizpig2TakeJoint, self);
    animPlayerAddAllBones(self->anim);
}

/* @implements ov3:020E983C ds wizpig2MoveRocket */
void wizpig2MoveRocket(Wizpig2 *self)
{
    bossBreathPlace(self->rocket, &self->way43);
    placedSetPos(self->rocket, self->pos.x, self->pos.y, self->pos.z);
}

/* @implements ov3:020E9860 ds wizpig2MoveBody
   near the end of the third lap the landing begins */
void wizpig2MoveBody(Wizpig2 *self)
{
    splineGetMatrix(&self->rail, &self->way, &self->pos, NULL, &self->way43);
    MTX_ScaleApply43(&self->way43, &self->matrix, self->scale.x, self->scale.y, self->scale.z);
    if (self->lap == 3 && self->way >= self->landWay && self->heightMode != 3) {
        self->heightMode = 3;
        animPlayerStartFile(self->anim, 0x13B8, 5, 0, 2, 0xB33);
        wizpig2MoveJoints(self);
    }
}

/* @implements ov3:020E98EC ds wizpig2TakeHit */
void wizpig2TakeHit(Wizpig2 *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 7:
        if (wizpig2RacerIsBumped != wizpig2GetState(self)) {
            objectSetState(self, (Method) wizpig2RacerBeBumped);
        }
        break;
    case 0x15:
        objectSetState(self, (Method) wizpig2RocketBeHit);
        break;
    }
}

/* @implements ov3:020E9950 ds wizpig2FindGround
   the height of the ground, looked for from one and a half units above; his own where there is none */
fx32 wizpig2FindGround(Wizpig2 *self, GroundHit *hit)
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

/* @implements ov3:020E9994 ds wizpig2StepHeight
   goes over from the last height to the present one */
fx32 wizpig2StepHeight(Wizpig2 *self, fx32 step)
{
    fx32 height = fxLerp(self->lastHeight, self->pos.y, self->heightTime);

    self->heightTime += step;
    return height;
}

/* @implements ov3:020E99B8 ds wizpig2Go */
void wizpig2Go(Wizpig2 *self)
{
    objectSetState(self, (Method) wizpig2GoIgnite);
}

/* @implements ov3:020E99C8 ds wizpig2Update */
void wizpig2Update(Wizpig2 *self)
{
    GroundHit hit;
    fx32 before;

    bossUpdate(self);
    before = self->pos.y;
    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    self->box.from.y += FX_ONE;
    self->headBox.from.x = self->head.x;
    self->headBox.from.y = self->head.y;
    self->headBox.from.z = self->head.z;
    (self->*self->state)();
    self->moveBody();
    bossFaceWay(self);
    surfaceHitsInit(&hit, 1, 0);
    switch (self->heightMode) {
    case 0:
        self->matrix.m[3][1] = self->pos.y = wizpig2FindGround(self, &hit);
        self->way43.m[3][1] = self->pos.y;
        self->lastHeight = self->pos.y;
        break;
    case 1:
        self->matrix.m[3][1] = self->pos.y = wizpig2StepHeight(self, 0xCD);
        self->way43.m[3][1] = self->pos.y;
        if (self->heightTime >= FX_ONE) {
            self->heightTime = 0;
            self->heightMode = 2;
        }
        break;
    case 2:
        if (!(wizpig2IsHit == wizpig2GetState(self)
            || wizpig2IsRecovering == wizpig2GetState(self)
            || wizpig2IsBumped == wizpig2GetState(self))) {
            if (before > self->pos.y
                && wizpig2SinksIsRunning == wizpig2GetState(self)) {
                objectSetState(self, (Method) wizpig2SinksEndRise);
            } else if (before < self->pos.y && wizpig2RisesIsRunning != wizpig2GetState(self)) {
                objectSetState(self, (Method) wizpig2RisesRun);
            }
            self->lastHeight = self->pos.y;
        }
        break;
    case 3:
        self->pos.y = wizpig2FindGround(self, &hit);
        self->matrix.m[3][1] = self->pos.y = wizpig2StepHeight(self, 0x66);
        self->way43.m[3][1] = self->pos.y;
        if (self->heightTime >= FX_ONE) {
            self->heightTime = FX_ONE;
        }
        break;
    }
    self->tilt = bossTiltWithGround(self, &hit);
    animPlayerUpdateSame(self->anim);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    wizpig2MoveRocket(self);
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
    self->box.to.y += FX_ONE;
    self->headBox.to.x = self->head.x;
    self->headBox.to.y = self->head.y;
    self->headBox.to.z = self->head.z;
}

/* @implements ov3:020E9CB4 ds wizpig2Wait
   a state, on the ground */
void wizpig2Wait(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x13BA, 5, 0, 3, 0x400);
        wizpig2MoveJoints(self);
        self->heightMode = 0;
        bossBreathEnd(self->rocket, 0);
    }
}

/* the step along the rail while he gathers speed */
static inline fx32 wizpig2GatherSpeed(Wizpig2 *self)
{
    fx32 step = self->speed;

    if (self->speedShare < FX_ONE) {
        self->speedShare = self->speedShare > FX_ONE ? FX_ONE : self->speedShare + 0xCD;
        step = FX_MulFunc(self->speed, self->speedShare);
    }
    return step;
}

/* @implements ov3:020E9CF8 ds wizpig2Ignite
   a state: the first of the start */
void wizpig2Ignite(Wizpig2 *self)
{
    fx32 step;

    if (objectIsNewState(self)) {
        self->speedShare = FX_ONE;
        animPlayerStartFile(self->anim, 0x13BB, 5, 0, 2, FX_ONE);
        wizpig2MoveJoints(self);
        bossBreathBegin(self->rocket);
    }
    if (self->speedShare < FX_ONE) {
        self->speedShare = self->speedShare > FX_ONE ? FX_ONE : self->speedShare + 0xCD;
        step = FX_MulFunc(self->speed, self->speedShare);
    } else {
        step = self->speed;
    }
    self->way += step;
    if (animPlayerGetLoops(self->anim) == 1) {
        objectSetState(self, (Method) wizpig2IgnitedTakeOff);
    }
}

/* @implements ov3:020E9D90 ds wizpig2TakeOff
   a state */
void wizpig2TakeOff(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x1198, 5, 0, 2, 0xB33);
        wizpig2MoveJoints(self);
        self->heightMode = 1;
        bossBreathEnd(self->rocket, 1);
    }
    self->way += wizpig2GatherSpeed(self);
    if (animPlayerGetLoops(self->anim) == 1) {
        objectSetState(self, (Method) wizpig2TookOffRun);
    }
}

/* @implements ov3:020E9E28 ds wizpig2Run
   a state */
void wizpig2Run(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x13B9, 5, 0, 3, 0xB33);
        wizpig2MoveJoints(self);
        bossBreathBegin(self->rocket);
    }
    if (!wizpig2CheckFinish(self)) {
        self->way += self->speed;
    }
}

/* @implements ov3:020E9E84 ds wizpig2EndRise
   a state: the movement in hand is finished before he sinks */
void wizpig2EndRise(Wizpig2 *self)
{
    u16 *skeleton = (u16 *) animPlayerGetLast(self->anim);

    if (objectIsNewState(self)) {
        self->keptFrame = skeleton[2];
    }
    if (!wizpig2CheckFinish(self)) {
        self->way += self->speed;
        if (skeleton[2] > self->keptFrame) {
            objectSetState(self, (Method) wizpig2EndedRiseSink);
        }
    }
}

/* @implements ov3:020E9EDC ds wizpig2Sink
   a state */
void wizpig2Sink(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x1198, 5, 0, 2, 0xB33);
        wizpig2MoveJoints(self);
        bossBreathEnd(self->rocket, 0);
    }
    if (!wizpig2CheckFinish(self)) {
        self->way += self->speed;
    }
}

/* @implements ov3:020E9F3C ds wizpig2BeBumped
   a state: a racer has run into him; he puts sparks round himself and loses his speed */
void wizpig2BeBumped(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        self->time = 0;
        animPlayerStartFile(self->anim, 0x13BB, 5, 0, 2, FX_ONE);
        wizpig2MoveJoints(self);
        bossBreathEnd(self->rocket, 0);
        self->box.kind = 0xB;
        ((Spark *) objectListMakeOwn(gObjects, 0x15C, 4, self->pos.x, self->pos.y, self->pos.z))->owner = self;
    }
    if (!wizpig2CheckFinish(self)) {
        self->way += fxLerp(self->speed, 0, self->time);
        self->time += 0xCD;
        if (self->time > FX_ONE) {
            self->box.kind = 0x1A;
            if (self->heightMode == 0) {
                self->heightMode = 1;
            }
            objectSetState(self, (Method) wizpig2BumpedRun);
        }
    }
}

/* @implements ov3:020EA00C ds wizpig2BeHit
   a state */
void wizpig2BeHit(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        self->time = 0;
        animPlayerStartFile(self->anim, 0x13BC, 5, 0, 2, FX_ONE);
        wizpig2MoveJoints(self);
        bossBreathEnd(self->rocket, 1);
        wizpig2Cry(self);
        self->box.kind = 0xB;
    }
    if (!wizpig2CheckFinish(self)) {
        self->way += fxLerp(self->speed, 0, self->time);
        self->time += 0xCD;
        if (self->time > FX_ONE) {
            objectSetState(self, (Method) wizpig2HitRecover);
        }
    }
}

/* @implements ov3:020EA0A8 ds wizpig2Recover
   a state */
void wizpig2Recover(Wizpig2 *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x12D8, 5, 0, 2, 0x400);
        wizpig2MoveJoints(self);
        self->time = 0;
        self->box.kind = 0x1A;
    }
    self->time += 0xA4;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) wizpig2RecoveredRun);
    }
}

/* @implements ov3:020EA10C ds wizpig2CheckFinish */
BOOL wizpig2CheckFinish(Wizpig2 *self)
{
    if (self->lap == self->laps + 1) {
        bossBreathEnd(self->rocket, 0);
        objectSetState(self, (Method) wizpig2FinishWait);
        self->finished = 1;
        return 1;
    }
    return 0;
}

/* @implements ov3:020EA148 ds sparkStart
   lies flat round its owner, high and narrow at first */
void sparkStart(Spark *self)
{
    self->rot.x = 0x40000;
    self->rot.y = 0;
    self->rot.z = 0;
    self->scale.x = 0x2800;
    self->scale.y = 0x2800;
    self->scale.z = 0xA000;
    placedGetMtx(self, &self->matrix);
    modelLoad(&self->model, 0xBB5);
    self->sound = soundPlaySimple(0x46, FX_ONE, 2, 0);
}

/* @implements ov3:020EA190 ds sparkTakeHit */
void sparkTakeHit(Spark *self)
{
}

/* @implements ov3:020EA194 ds sparkUpdate
   grows wider and lower until it is gone */
void sparkUpdate(Spark *self)
{
    self->scale.x += 0xC00;
    self->scale.y += 0xC00;
    self->scale.z -= 0x800;
    if (self->scale.z <= 0x333) {
        soundStop(self->sound);
        objectKill(self);
    }
    vecSet(&self->pos, self->owner->pos.x, self->pos.y + 0x333, self->owner->pos.z);
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
}

/* @implements ov3:020EA210 ds sparkDestroy */
Spark *sparkDestroy(Spark *self)
{
    *(void **) self = vtSpark;
    self->vt2 = vtSparkPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov3:020EA238 ds sparkDelete */
Spark *sparkDelete(Spark *self)
{
    *(void **) self = vtSpark;
    self->vt2 = vtSparkPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EA264 ds sparkDraw */
void sparkDraw(Spark *self, u8 *view)
{
    DrawState state;

    drawListBegin(&state);
    modelBegin(&self->model, view + 0xC, &self->matrix, &state);
    drawListEnd(&state);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &state);
        modelFinish(&self->model, &state);
        keptListEnd(self->polygon, &state);
    }
    keptListDraw(self->polygon);
}

/* @implements ov3:020EA2C4 ds sparkPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void sparkPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =sparkDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
