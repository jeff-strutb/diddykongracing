/* wizpig.cpp: Wizpig on foot.  He runs after the course's rail, leaps where a point of it says so, and stamps: each time
   a foot comes down there is a step to hear, and the dust behind him goes by the ground he is on. */
#include "ds.h"
#include "nitro.h"
#include "bossstates.h"

extern "C" {

struct Wizpig : Boss {
    void *skeleton;                 /* 210 */
    fx32 speedShare;                /* 214 */
    Hitbox box;                     /* 218 */
    u32 ground;                     /* 25C: the kind of ground under him, some bits */
    Trail *trail;                   /* 260 */
    Vec feet[2];                    /* 264 */
    _Bool feetTaken;                /* 27C: the model has been moved in this frame */
    _Bool stepped;                  /* 27D: this step has been heard */
    fx32 spin;                      /* 280 */
    fx32 time;                      /* 284: of the state, up to one */
    fx32 height;                    /* 288 */
    fx32 jumpTime;                  /* 28C */
    fx32 jumpStep;                  /* 290 */
    Vec jumpFrom;                   /* 294 */
    Vec jumpTo;                     /* 2A0 */

    void run();
    void wait();
    void wizpigBeHit();
    void wizpigJump();
    void wizpigRecover();
};

extern u8 vtWizpig[];
extern u8 vtWizpigPart[];
/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Wizpig::*WizpigState)();
extern const WizpigState wizpigSpareWait, wizpigIsJumping, wizpigFinishWait, wizpigRecoveredRun, wizpigIsRunning,
    wizpigHitRecover, wizpigStruckBeHit, wizpigStartWait, wizpigLandedRun, wizpigRunJump, wizpigSpareRun;
extern const s32 wizpigCries[2];
extern const s32 wizpigLaughs[3];
const WizpigState wizpigSpareRun = &Wizpig::run;
const WizpigState wizpigRunJump = &Wizpig::wizpigJump;
const s32 wizpigCries[2] = { 0xFB, 0xFC };
const WizpigState wizpigLandedRun = &Wizpig::run;
const WizpigState wizpigStartWait = &Wizpig::wait;
const WizpigState wizpigStruckBeHit = &Wizpig::wizpigBeHit;
const WizpigState wizpigHitRecover = &Wizpig::wizpigRecover;
const WizpigState wizpigIsRunning = &Wizpig::run;
const WizpigState wizpigRecoveredRun = &Wizpig::run;
const WizpigState wizpigFinishWait = &Wizpig::wait;
const WizpigState wizpigIsJumping = &Wizpig::wizpigJump;
const WizpigState wizpigSpareWait = &Wizpig::wait;
const s32 wizpigLaughs[3] = { 0xF7, 0xF8, 0xF9 };

static inline WizpigState wizpigGetState(Wizpig *self) { return (WizpigState) self->state; }
extern _Bool wizpigIsFalling;        /* the jump's second animation runs */
extern GroundHit wizpigGroundHit;    /* the ground found last */

u32 areaTreeTextureFlags(void *ground, GroundHit *hit);
fx32 splineGetLengthTo(Rail *self, s32 point);

void wizpigTakeFoot(Wizpig *self, s32 i, Mtx43 *place);
void wizpigStartJump(Wizpig *self, RailPoint *to, s32 next);
BOOL wizpigFindGround(Wizpig *self, Vec *from, Vec *to, BOOL kind);
BOOL wizpigCheckFinish(Wizpig *self);

/* @implements ov3:020E8830 ds wizpigTakeJoint
   called for each joint of the model as it is moved */
void wizpigTakeJoint(s32 joint, Mtx43 *place, Wizpig *self)
{
    switch (joint) {
    case 0xD:
        wizpigTakeFoot(self, 0, place);
        break;
    case 0x10:
        wizpigTakeFoot(self, 1, place);
        break;
    }
}

/* @implements ov3:020E8858 ds wizpigDestroy */
Wizpig *wizpigDestroy(Wizpig *self)
{
    *(void **) self = vtWizpig;
    self->vt2 = vtWizpigPart;
    colliderListTake(gColliders, &self->box);
    modelDestroy(&self->model);
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    bossDestroyBase(self);
    return self;
}

/* @implements ov3:020E88A8 ds wizpigDelete */
Wizpig *wizpigDelete(Wizpig *self)
{
    *(void **) self = vtWizpig;
    self->vt2 = vtWizpigPart;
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

/* @implements ov3:020E88FC ds wizpigStart */
void wizpigStart(Wizpig *self)
{
    fx32 scale;

    modelLoad(&self->model, 0x339);
    scale = self->kind->scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->kind->height, 0);
    self->shadowScale = FX_MulFunc(0x2800, scale);
    splineStartAtId(&self->rail, 0, gSetups, 0xA);
    self->way = 0;
    self->radiusX = FX_MulFunc(0x2800, scale);
    self->radiusY = FX_MulFunc(0x2800, scale);
    self->radiusZ = FX_MulFunc(0x2800, scale);
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->light = textureUse(0x3DF99785, 0);
    self->stepped = 0;
    objectSetBody(self, &self->box, 0xD, FX_ONE);
    self->box.flags &= ~2;
    colliderSetKind(&self->box, 7);
    colliderSetKind(&self->box, 0x15);
    colliderSetKind(&self->box, 0xE);
    colliderListAdd(gColliders, &self->box);
    placedGetMtx(self, &self->matrix);
    self->height = 0;
    self->trail = (Trail *) objectListMakeOwn(gObjects, 0x118, 4, self->pos.x, self->pos.y, self->pos.z);
    bossDustSetKind(self->trail, 2);
    self->trail->far = 0x240000;
    placedSetScale(self->trail, 0x4000, 0x4000, 0x4000);
    vecSet(&self->feet[0], self->pos.x, self->pos.y, self->pos.z);
    vecSet(&self->feet[1], self->pos.x, self->pos.y, self->pos.z);
    self->feetTaken = 1;
    mapAdd(self, 0x11BD, 0x11BE, 1, 1);
    objectSetState(self, (Method) wizpigStartWait);
    self->barIcon = gCourseBar->add(0, 0xBA2, 0x11BE);
    bossStart(self);
}

/* @implements ov3:020E8AE4 ds wizpigSetDifficulty */
void wizpigSetDifficulty(Wizpig *self, s32 difficulty)
{
    bossSetDifficulty(self, difficulty);
    self->speed = 0x589;
}

/* @implements ov3:020E8AFC ds wizpigMoveJoints */
void wizpigMoveJoints(Wizpig *self)
{
    self->skeleton = animPlayerGetLast(self->anim);
    animTrackSetData(self->skeleton, (void *) wizpigTakeJoint, self);
    animPlayerAddAllBones(self->anim);
}

/* @implements ov3:020E8B24 ds wizpigTakeFoot */
void wizpigTakeFoot(Wizpig *self, s32 i, Mtx43 *place)
{
    self->feetTaken = 1;
    self->feet[i].x = place->m[3][0];
    self->feet[i].y = place->m[3][1];
    self->feet[i].z = place->m[3][2];
    MTX_MultVec43(&self->feet[i], &self->matrix, &self->feet[i]);
}

/* @implements ov3:020E8B64 ds wizpigUpdateTrail
   dust between the two feet, by the kind of ground */
void wizpigUpdateTrail(Wizpig *self, s32 how)
{
    Vec from;
    Vec to;
    Vec *v;
    s32 width;
    u32 ground;

    VEC_Subtract(&self->feet[0], &self->pos, &from);
    VEC_Subtract(&self->feet[1], &self->pos, &to);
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
    ground = self->ground & 0xF800;
    if (ground & 0x1000) {
        width = 0x800;
        if (self->trail->kind != 1) {
            bossDustSetKind(self->trail, 1);
        }
    } else if (ground & 0x2000) {
        width = 0x1800;
        if (self->trail->kind != 2) {
            bossDustSetKind(self->trail, 2);
        }
    } else {
        width = 0x800;
        if (self->trail->kind != 2) {
            bossDustSetKind(self->trail, 2);
        }
    }
    bossDustEmit(self->trail, width, how);
}

/* @implements ov3:020E8C54 ds wizpigSay
   one of three laughs when he is ahead */
void wizpigSay(Wizpig *self, s32 which)
{
    s16 sound;

    bossStopVoice(self);
    if (which == 0) {
        sound = wizpigLaughs[randomBelow(3)];
    } else {
        sound = 0xFA;
    }
    self->voice = soundPlaySimple(sound, FX_ONE, 3, 0);
}

/* @implements ov3:020E8CB4 ds wizpigCry
   one of two cries */
void wizpigCry(Wizpig *self)
{
    bossStopVoice(self);
    self->voice = soundPlaySimple(wizpigCries[randomBelow(2)], FX_ONE, 3, 0);
}

/* @implements ov3:020E8D04 ds wizpigTryJump
   true where the rail's point begins a jump, which is then got ready */
BOOL wizpigTryJump(Wizpig *self)
{
    RailPoint *from;
    RailPoint *to;
    s32 next;
    fx32 part;

    splineGetBetween(&self->rail, self->way, &from, &to, 0, &next, &part);
    if (from->kind == 0xBE && from->what == 1) {
        wizpigStartJump(self, to, next);
        return 1;
    }
    return 0;
}

/* @implements ov3:020E8D50 ds wizpigStartJump
   from where he stands to the next point, both put on the ground; it takes twice as long as running would */
void wizpigStartJump(Wizpig *self, RailPoint *to, s32 next)
{
    fx32 end = splineGetLengthTo(&self->rail, next);

    self->jumpStep = FX_Div(FX_ONE, end - self->way);
    self->jumpStep >>= 1;
    self->jumpFrom.x = self->pos.x;
    self->jumpFrom.y = self->pos.y;
    self->jumpFrom.z = self->pos.z;
    if (wizpigFindGround(self, &self->jumpFrom, &self->jumpFrom, 0)) {
        self->pos.x = self->jumpFrom.x;
        self->pos.y = self->jumpFrom.y;
        self->pos.z = self->jumpFrom.z;
    } else {
        self->jumpFrom.y = self->pos.y;
    }
    vecSet(&self->jumpTo, to->pos.x, to->pos.y, to->pos.z);
    if (!wizpigFindGround(self, &self->jumpTo, &self->jumpTo, 0)) {
        self->jumpTo.y = to->pos.y;
    }
    self->way = end + 0x29;
    placedGetMtx(self, &self->matrix);
}

/* @implements ov3:020E8E08 ds wizpigTakeHit */
void wizpigTakeHit(Wizpig *self, Hit *hit)
{
    switch (hit->box->kind) {
    case 7:
        break;
    case 0xE:
    case 0x15:
        objectSetState(self, (Method) wizpigStruckBeHit);
        break;
    }
}

/* @implements ov3:020E8E28 ds wizpigFindGround
   looks for the ground from two units above a place and, if wanted, notes its kind */
BOOL wizpigFindGround(Wizpig *self, Vec *from, Vec *to, BOOL kind)
{
    Vec at;
    BOOL found;

    at.x = from->x;
    at.y = from->y;
    at.z = from->z;
    at.y += 0x2000;
    surfaceHitsInit(&wizpigGroundHit, 1, 0);
    found = areaTreeFindGround(gGround->ground, &at, to, 0, 0, &wizpigGroundHit);
    if (kind) {
        self->ground = areaTreeTextureFlags(gGround->ground, &wizpigGroundHit);
    }
    return found;
}

/* @implements ov3:020E8E8C ds wizpigUpdate */
void wizpigUpdate(Wizpig *self)
{
    bossUpdate(self);
    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    self->box.from.y += FX_ONE;
    (self->*self->state)();
    if (wizpigIsJumping == wizpigGetState(self)) {
        wizpigFindGround(self, &self->pos, NULL, 0);
    } else {
        Vec at;

        if (wizpigFindGround(self, &self->pos, &at, 1)) {
            self->pos.x = at.x;
            self->pos.y = at.y;
            self->pos.z = at.z;
        }
        self->pos.y += self->height;
        self->matrix.m[3][1] = self->pos.y;
    }
    self->tilt = bossTiltWithGround(self, &wizpigGroundHit);
    if (wizpigIsRunning != wizpigGetState(self)) {
        animPlayerUpdateSame(self->anim);
    }
    solidObjectSetBox(self, &self->pos, self->radiusX, self->radiusY, self->radiusZ);
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
    self->box.to.y += FX_ONE;
    self->feetTaken = 0;
}

/* @implements ov3:020E8FD4 ds wizpigWait
   a state */
void wizpigWait(Wizpig *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x11BC, 0, 0, 3, 0x800);
    }
}

/* @implements ov3:020E9004 ds wizpigRun
   a state */
void wizpigRun(Wizpig *self)
{
    fx32 step;
    fx32 frame;
    BOOL jumps;

    if (objectIsNewState(self)) {
        self->speedShare = FX_ONE;
        animPlayerStartFile(self->anim, 0x3D9, 0, 0, 3, 0xCCD);
        self->box.kind = 0xD;
        wizpigMoveJoints(self);
    }
    if (wizpigCheckFinish(self)) {
        return;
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
    animPlayerUpdate(self->anim, 3, FX_MulFunc(0xCCD, self->speedShare));
    jumps = wizpigTryJump(self);
    if (!jumps) {
        self->way += step;
    } else if (jumps == 1) {
        objectSetState(self, (Method) wizpigRunJump);
    }
    bossFaceWay(self);
    if (self->feetTaken) {
        wizpigUpdateTrail(self, 0);
    }
    frame = animStateGetPos(self->skeleton);
    if ((frame >= 0 && frame <= 0x1000) || (frame >= 0x6000 && frame <= 0x7000)) {
        if (!self->stepped) {
            fx32 volume;

            self->stepped = 1;
            volume = soundGetVolumeAt(FX_ONE, &self->pos, &gCameras->now->pos, 0x640000, 3) >> 1;
            if (volume > 0) {
                soundPlaySimple(0x3D, volume, 2, 0);
            }
        }
    } else {
        self->stepped = 0;
    }
}

/* @implements ov3:020E916C ds wizpigJump
   a state: he comes down on whoever is there in the last sixth of it */
void wizpigJump(Wizpig *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x11C0, 3, 0, 2, 0x800);
        self->jumpTime = 0;
        wizpigIsFalling = 0;
        wizpigMoveJoints(self);
        if (self->feetTaken) {
            wizpigUpdateTrail(self, 1);
        }
        self->box.kind = 0xB;
    }
    if (!wizpigIsFalling && animPlayerGetLoops(self->anim) == 1) {
        wizpigIsFalling = 1;
        animPlayerStartFile(self->anim, 0x11C1, 0, 0, 2, FX_ONE);
    }
    vecLerp(&self->jumpFrom, &self->jumpTo, &self->pos, self->jumpTime);
    self->pos.y += fxBump(0, 0x1800, self->jumpTime);
    if (self->box.kind != 0xD && self->jumpTime > 0xD9A) {
        self->box.kind = 0xD;
    }
    self->jumpTime += self->jumpStep;
    if (self->jumpTime >= FX_ONE) {
        objectSetState(self, (Method) wizpigLandedRun);
    }
    placedGetMtx(self, &self->matrix);
    bossFaceWay(self);
}

/* @implements ov3:020E9280 ds wizpigBeHit
   a state: he is thrown up, turning round and round, and loses all his speed */
void wizpigBeHit(Wizpig *self)
{
    Mtx43 turn;
    fx32 cos;

    if (objectIsNewState(self)) {
        self->time = 0;
        self->spin = 0;
        animPlayerStartFile(self->anim, 0x3DB, 0, 0, 2, 0x400);
        self->box.kind = 0xD;
        wizpigMoveJoints(self);
        wizpigCry(self);
    }
    if (!wizpigCheckFinish(self)) {
        self->moveBody();
        self->way += fxLerp(self->speed, 0, self->time);
        self->height = fxBump(0, FX_ONE, self->time);
        cos = fxCos(-self->spin);
    MTX_RotY43_(&turn, fxSin(-self->spin), cos);
        MTX_Concat43(&turn, &self->matrix, &self->matrix);
        bossFaceWay(self);
        self->spin += 0x1A99A;
        self->time += 0xCD;
        if (self->time > FX_ONE) {
            self->height = 0;
            objectSetState(self, (Method) wizpigHitRecover);
        }
    }
}

/* @implements ov3:020E937C ds wizpigRecover
   a state */
void wizpigRecover(Wizpig *self)
{
    if (objectIsNewState(self)) {
        animPlayerStartFile(self->anim, 0x3DC, 0, 0, 2, 0x800);
        self->time = 0;
        self->box.kind = 0xB;
        wizpigMoveJoints(self);
        mapRemove(self);
        mapAdd(self, 0x11BD, 0x11BE, 1, 1);
    }
    self->time += 0xA4;
    if (self->time > FX_ONE) {
        objectSetState(self, (Method) wizpigRecoveredRun);
    }
}

/* @implements ov3:020E93F4 ds wizpigCheckFinish */
BOOL wizpigCheckFinish(Wizpig *self)
{
    if (self->lap == self->laps + 1) {
        if (self->trail != NULL) {
            objectKill(self->trail);
            self->trail = NULL;
        }
        objectSetState(self, (Method) wizpigFinishWait);
        self->finished = 1;
        return 1;
    }
    return 0;
}

}
