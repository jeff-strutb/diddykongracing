/* walkerboss.c: the first of the bosses, which runs on four feet: its model and boxes, the places of the joints that are
   taken as the model is drawn, the trail behind it, its sounds and its way over the ground. */
#include "ds.h"
#include "nitro.h"
#include "bossrace.h"

extern const BossVt vtWalker;
extern const void *const vtWalkerPart[];
extern const BossMethod walkerStartWait;
extern const s32 walkerRoars[2];                        /* the numbers of two sounds */
extern void *gObjects;                                /* the objects of the track */
extern void *gSetups;
extern CourseBar *gCourseBar;
extern void *gColliders;                                /* the boxes that hit each other */
extern struct { s32 pad0; void *ground; } *gGround;        /* the ground of the track */
extern Random gRandom;

typedef struct { u8 pad0[0x48]; } GroundHit;

BOOL areaTreeFindGround(void *ground, Vec *from, Vec *to, s32 a, s32 b, GroundHit *hit);
void surfaceHitsInit(GroundHit *self, s32 a, s32 b);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(void *self, Mtx43 *matrix);
void vecLerp(Vec *a, Vec *b, Vec *to, fx32 part);
void animPlayerInit(void *anim);
void animPlayerAddAllBones(void *anim);
void *animPlayerGetLast(void *anim);
void animPlayerStartFile(void *anim, s32 file, s32 a, s32 b, s32 how, fx32 speed);
void animTrackSetData(void *skeleton, void *each, void *arg);
void objectSetState(Boss *self, BossMethod next);
void objectKill(void *object);
void objectSetBody(Boss *self, Hitbox *box, s32 kind, fx32 scale);
void solidObjectSetBox(Boss *self, Vec *at, fx32 x, fx32 y, fx32 z);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void modelLoad(BossModel *self, s32 file);
void modelDestroy(BossModel *self);
s32 textureUse(u32 name, s32 a);
void colliderSetKind(Hitbox *self, s32 with);
void colliderListAdd(void *boxes, Hitbox *box);
void colliderListTake(void *boxes, Hitbox *box);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void splineStartAtId(void *self, s32 a, void *b, s32 c);
void objectFree(void *p);
void bossDustSetKind(Trail *self, s32 kind);
void bossDustSetLight(Trail *self, s32 tilt);
void bossDustEmit(Trail *self, s16 a, s32 b);
void mapAdd(Boss *self, s32 a, s32 b, s32 c, s32 d);

Boss *bossDestroyBase(Boss *self);
void bossStart(Boss *self);
void bossSetDifficulty(Boss *self, s32 difficulty);
void bossStopVoice(Boss *self);
s32 bossTiltWithGround(Boss *self, void *hit);

void walkerSetupBoxes(WalkerBoss *self);
void walkerSetLegBoxes(WalkerBoss *self, s32 on);
void walkerTakeFoot(WalkerBoss *self, s32 i, Mtx43 *place);
void walkerTakeHead(WalkerBoss *self, Mtx43 *place);
void walkerStandOnGround(WalkerBoss *self);

/* @implements ov3:020E5054 ds walkerTakeJoint
   called for each joint of the model as it is moved */
void walkerTakeJoint(s32 joint, Mtx43 *place, WalkerBoss *self)
{
    switch (joint) {
    case 0xD:
        walkerTakeFoot(self, 0, place);
        break;
    case 0xF:
        walkerTakeFoot(self, 1, place);
        break;
    case 0x14:
        walkerTakeFoot(self, 2, place);
        break;
    case 0x15:
        walkerTakeFoot(self, 3, place);
        break;
    case 0xC:
        walkerTakeHead(self, place);
        break;
    }
}

/* @implements ov3:020E50B8 ds walkerDestroy */
WalkerBoss *walkerDestroy(WalkerBoss *self)
{
    self->b.vt = &vtWalker;
    self->b.vt2 = vtWalkerPart;
    for (s32 i = 0; i < 2; i++) {
        colliderListTake(gColliders, &self->legs[i]);
    }
    colliderListTake(gColliders, &self->headBox);
    colliderListTake(gColliders, &self->bodyBox);
    modelDestroy(&self->b.model);
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    bossDestroyBase(&self->b);
    return self;
}

/* @implements ov3:020E5130 ds walkerDelete */
WalkerBoss *walkerDelete(WalkerBoss *self)
{
    self->b.vt = &vtWalker;
    self->b.vt2 = vtWalkerPart;
    for (s32 i = 0; i < 2; i++) {
        colliderListTake(gColliders, &self->legs[i]);
    }
    colliderListTake(gColliders, &self->headBox);
    colliderListTake(gColliders, &self->bodyBox);
    modelDestroy(&self->b.model);
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    bossDestroyBase(&self->b);
    objectFree(self);
    return self;
}

/* @implements ov3:020E51AC ds walkerStart */
void walkerStart(WalkerBoss *self)
{
    fx32 scale;

    modelLoad(&self->b.model, 0x335);
    animPlayerInit(&self->b.anim);
    animPlayerStartFile(&self->b.anim, 0x4B9, 0, 0, 3, 0x400);
    scale = self->b.kind->scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->b.kind->height, 0);
    self->b.shadowScale = FX_MulFunc(0x800, scale);
    splineStartAtId(&self->b.body, 0, gSetups, 0xA);
    self->b.bodyAngle = 0;
    self->b.radiusX = FX_MulFunc(0x2000, scale);
    self->b.radiusY = FX_MulFunc(0x2000, scale);
    self->b.radiusZ = FX_MulFunc(0x2000, scale);
    solidObjectSetBox(&self->b, &self->b.pos, self->b.radiusX, self->b.radiusY, self->b.radiusZ);
    self->b.light = textureUse(0x3DF99785, 0);
    self->stepped = 0;
    self->stepSound = 0;
    walkerSetupBoxes(self);
    placedGetMtx(self, &self->b.matrix);
    self->height = 0;
    self->trail = objectListMakeOwn(gObjects, 0x118, 4, self->b.pos.x, self->b.pos.y, self->b.pos.z);
    bossDustSetKind(self->trail, 2);
    self->trail->far = 0x240000;
    placedSetScale(self->trail, 0x2000, 0x2000, 0x2000);
    walkerStandOnGround(self);
    mapAdd(&self->b, 0xD22, 0xD23, 1, 1);
    objectSetState(&self->b, walkerStartWait);
    self->b.barIcon = gCourseBar->vt->add(gCourseBar, 0, 0xBA2, 0xD23);
    for (s32 i = 0; i < 4; i++) {
        self->feet[i].x = self->b.pos.x;
        self->feet[i].y = self->b.pos.y;
        self->feet[i].z = self->b.pos.z;
    }
    self->b.flags |= 4;
    bossStart(&self->b);
}

/* @implements ov3:020E5374 ds walkerSetDifficulty
   how fast it runs in the first race, the second and against others */
void walkerSetDifficulty(WalkerBoss *self, s32 difficulty)
{
    fx32 speed, share, scale;

    bossSetDifficulty(&self->b, difficulty);
    scale = self->b.kind->scale;
    switch (difficulty) {
    case 0:
        speed = 0x252;
        share = 0xCCD;
        break;
    case 1:
        speed = 0x266;
        share = 0xCCD;
        break;
    case 2:
        speed = 0x214;
        share = 0xCCD;
        break;
    }
    self->b.speed = FX_MulFunc(FX_MulFunc(speed, scale), share);
}

/* @implements ov3:020E53C4 ds walkerSlowShare
   the same for every difficulty */
fx32 walkerSlowShare(WalkerBoss *self)
{
    switch (self->b.difficulty) {
    case 0:
        return 0xCCD;
    case 1:
        return 0xCCD;
    case 2:
        return 0xCCD;
    }
    return 0;
}

/* @implements ov3:020E53EC ds walkerSetupBoxes
   two boxes for the legs, one for the head, one for the body */
void walkerSetupBoxes(WalkerBoss *self)
{
    for (s32 i = 0; i < 2; i++) {
        objectSetBody(&self->b, &self->legs[i], 0xB, i == 0 ? 0x99A : 0xCCD);
        self->legs[i].flags &= ~2;
        colliderSetKind(&self->legs[i], 7);
        colliderSetKind(&self->legs[i], 0x15);
        colliderListAdd(gColliders, &self->legs[i]);
    }
    objectSetBody(&self->b, &self->headBox, 0xB, 0x1000);
    self->headBox.flags &= ~2;
    colliderSetKind(&self->headBox, 0x15);
    colliderListAdd(gColliders, &self->headBox);
    objectSetBody(&self->b, &self->bodyBox, 0xB, 0xCCD);
    self->bodyBox.flags &= ~2;
    colliderSetKind(&self->bodyBox, 0x15);
    colliderListAdd(gColliders, &self->bodyBox);
    walkerSetLegBoxes(self, 1);
}

/* @implements ov3:020E54C8 ds walkerSetLegBoxes
   either the legs hit or the head does */
void walkerSetLegBoxes(WalkerBoss *self, s32 on)
{
    if (!on) {
        for (s32 i = 0; i < 2; i++) {
            self->legs[i].flags &= ~1;
        }
        self->headBox.flags |= 1;
    } else {
        for (s32 i = 0; i < 2; i++) {
            self->legs[i].flags |= 1;
        }
        self->headBox.flags &= ~1;
    }
}

/* @implements ov3:020E5524 ds walkerTakeFoot */
void walkerTakeFoot(WalkerBoss *self, s32 i, Mtx43 *place)
{
    self->feet[i].x = place->m[3][0];
    self->feet[i].y = place->m[3][1];
    self->feet[i].z = place->m[3][2];
    MTX_MultVec43(&self->feet[i], &self->b.matrix, &self->feet[i]);
    self->feet[i].y -= 0x4CD;
}

/* @implements ov3:020E5564 ds walkerTakeHead */
void walkerTakeHead(WalkerBoss *self, Mtx43 *place)
{
    self->head.x = place->m[3][0];
    self->head.y = place->m[3][1];
    self->head.z = place->m[3][2];
    MTX_MultVec43(&self->head, &self->b.matrix, &self->head);
    self->head.y += 0x800;
}

/* @implements ov3:020E559C ds walkerMoveJoints */
void walkerMoveJoints(WalkerBoss *self)
{
    self->skeleton = animPlayerGetLast(&self->b.anim);
    animTrackSetData(self->skeleton, walkerTakeJoint, self);
    animPlayerAddAllBones(&self->b.anim);
}

/* @implements ov3:020E55C4 ds walkerUpdateTrail
   the trail goes between two feet, or between the quarter and the three quarters of the way from one to the other */
void walkerUpdateTrail(WalkerBoss *self, s32 dust, BOOL wide)
{
    Vec from, to, a, b;

    VEC_Subtract(&self->feet[0], &self->b.pos, &from);
    VEC_Subtract(&self->feet[1], &self->b.pos, &to);
    if (!wide) {
        vecLerp(&from, &to, &a, 0x400);
        vecLerp(&from, &to, &b, 0xC00);
        from.x = a.x;
        from.y = a.y;
        from.z = a.z;
        to.x = b.x;
        to.y = b.y;
        to.z = b.z;
    }
    {
        Vec *v = &self->trail->from;

        v->x = from.x;
        v->y = from.y;
        v->z = from.z;
        v = &self->trail->to;
        v->x = to.x;
        v->y = to.y;
        v->z = to.z;
    }
    placedSetPos(self->trail, self->b.pos.x, self->b.pos.y, self->b.pos.z);
    self->trail->angle = self->b.angle;
    bossDustSetLight(self->trail, self->b.tilt);
    bossDustEmit(self->trail, dust, 1);
}

/* @implements ov3:020E5688 ds walkerStopSteps */
void walkerStopSteps(WalkerBoss *self)
{
    if (self->stepSound != 0 && soundIsPlaying(self->stepSound)) {
        soundStop(self->stepSound);
        self->stepSound = 0;
    }
}

/* @implements ov3:020E56B4 ds walkerSay */
void walkerSay(WalkerBoss *self, s32 which)
{
    s16 sound;

    bossStopVoice(&self->b);
    if (which == 0) {
        sound = 0x11F;
    } else {
        sound = 0x101;
    }
    self->b.voice = soundPlaySimple(sound, 0x1000, 3, 0);
}

/* @implements ov3:020E56E4 ds walkerRoar
   one of two roars */
void walkerRoar(WalkerBoss *self)
{
    bossStopVoice(&self->b);
    gRandom.x = (s64) gRandom.mul * (s64) gRandom.x + gRandom.add;
    self->b.voice = soundPlaySimple(walkerRoars[(u32) (((gRandom.x >> 32) * 2) >> 32)], 0x1000, 3, 0);
}

/* @implements ov3:020E5734 ds walkerStandOnGround
   looks for the ground from three units higher */
void walkerStandOnGround(WalkerBoss *self)
{
    GroundHit hit;

    self->b.pos.y += 0x3000;
    surfaceHitsInit(&hit, 1, 0);
    if (!areaTreeFindGround(gGround->ground, &self->b.pos, &self->b.pos, 0, 0, &hit)) {
        self->b.pos.y -= 0x3000;
    }
    self->b.pos.y += self->height;
    self->b.matrix.m[3][1] = self->b.pos.y;
    self->b.tilt = bossTiltWithGround(&self->b, &hit);
}
