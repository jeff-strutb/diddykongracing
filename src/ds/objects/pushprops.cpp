/* pushprops.cpp: things of the island that give way when a racer runs into them. The hanging ones (kinds 0x4E to 0x50) swing on
   one joint while another comes off and falls; the loose ones (0x4B to 0x4D) are pushed along the ground. After them
   the column of smoke that starts with a burst. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

struct HangingProp : DrawnThing {
    ThingModel model;                           /* 78 */
    ThingAnimator animator;                     /* 9C */
    Mtx43 matrix;                               /* 154 */
    HitBody body;                               /* 184 */
    s32 f1C8;
    Vec speed;                                  /* 1CC: of the part that has come off */
    Vec offset;                                 /* 1D8 */
    Vec spin;                                   /* 1E4 */
    Vec turn;                                   /* 1F0 */
    s32 fallingJoint;                           /* 1FC */
    s32 swingingJoint;                          /* 200 */
    u8 landed;                                  /* 204 */
    u8 settled;                                 /* 205: it no longer swings */
    u16 phase;                                  /* 206 */
    u16 swing;                                  /* 208 */
    u8 falling;                                 /* 20A */
    u8 broken;                                  /* 20B */
};

struct LooseProp : DrawnThing {
    ThingModel model;                           /* 78 */
    ThingAnimator animator;                     /* 9C */
    Mtx43 matrix;                               /* 154 */
    HitBody body;                               /* 184 */
    Vec speed;                                  /* 1C8 */
    Vec ahead;                                  /* 1D4: where the ground is looked at */
    u16 quiet;                                  /* 1E0: frames until it may sound again */
};

#define SMOKE_PUFFS 32
struct SmokeColumn : HubEmitter {
    u16 age[SMOKE_PUFFS];                       /* C8 */
    u16 frames;                                 /* 108 */
    u16 f10A;
    Vec push;                                   /* 10C */
    s32 angle;                                  /* 118 */
};

extern u8 vtLooseProp[], vtLoosePropPart[], vtHangingProp[], vtHangingPropPart[];
extern const ThingState hangingStateStill;
extern const ThingState hangingStateStillAgain;
extern const ThingState hangingStateHit;
extern const ThingState looseStateStill;
extern const ThingState looseStateSlide;

static inline void bodyPlace(HitBody *body, fx32 x, fx32 y, fx32 z)
{
    body->from.x = x;
    body->from.y = y;
    body->from.z = z;
    body->to.x = x;
    body->to.y = y;
    body->to.z = z;
}

/* @implements ov1:020F0400 ds hangingPropDestroy */
HangingProp *hangingPropDestroy(HangingProp *self)
{
    *(void **) self = vtHangingProp;
    self->vtDrawn = vtHangingPropPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020F0438 ds hangingPropDelete */
HangingProp *hangingPropDelete(HangingProp *self)
{
    *(void **) self = vtHangingProp;
    self->vtDrawn = vtHangingPropPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020F0478 ds hangingPropStart */
void hangingPropStart(HangingProp *self)
{
    s32 swing = 0;
    switch (self->kind) {
    case 0x4E:
        modelLoad(&self->model, 0x8A7);
        placedSetScale(self, self->record->own.sized.scale, self->record->own.sized.scale, self->record->own.sized.scale);
        placedSetRot(self, 0, self->record->own.sized.yaw, 0);
        swing = 0x919;
        break;
    case 0x4F:
        modelLoad(&self->model, 0x8AA);
        placedSetScale(self, self->record->own.sized.scale, self->record->own.sized.scale, self->record->own.sized.scale);
        placedSetRot(self, 0, self->record->own.sized.yaw, 0);
        swing = 0x91A;
        break;
    case 0x50:
        modelLoad(&self->model, 0x8B2);
        placedSetScale(self, self->record->own.turned.scale, self->record->own.turned.scale, self->record->own.turned.scale);
        placedSetRot(self, 0, self->record->own.turned.yaw, 0);
        swing = 0x91B;
        break;
    }
    animPlayerInit(&self->animator);
    animPlayerStartFile(&self->animator, swing, 0, 0, 2, 0);
    solidObjectSetBox(self, &self->pos, 0x2000, 0x1000, 0x2000);
    placedGetMtx(self, &self->matrix);
    objectSetState(self, hangingStateStill);
    self->broken = 0;
    self->falling = 0;
    objectSetBody(self, &self->body, 0xB, 0x1000);
    fx32 x = self->pos.x;
    fx32 y = self->pos.y;
    fx32 z = self->pos.z;
    y -= 0x4CD;
    bodyPlace(&self->body, x, y, z);
    colliderSetKind(&self->body, 4);
    colliderListAdd(gColliders, &self->body);
}

/* @implements ov1:020F05DC ds hangingPropUpdate */
void hangingPropUpdate(HangingProp *self)
{
    (self->*self->state)();
}

/* @implements ov1:020F05FC ds hangingPropTouch */
void hangingPropTouch(HangingProp *self)
{
    if (self->swing < 0x30) {
        soundPlaySimple(0x27, 0x1000, 3, 0);
        self->settled = 0;
        objectSetState(self, hangingStateHit);
    }
}

/* @implements ov1:020F0634 ds hangingPropStill */
void hangingPropStill(HangingProp *self)
{
}

void hangingPropJoint(s32 joint, Mtx43 *m, void *user);

/* @implements ov1:020F0638 ds hangingPropHit
   swings ever less, and the first time a part comes off with a random speed and spin */
void hangingPropHit(HangingProp *self)
{
    if (objectIsNewState(self)) {
        switch (self->kind) {
        case 0x4E:
            self->fallingJoint = 2;
            self->swingingJoint = 1;
            break;
        case 0x4F:
            self->fallingJoint = 2;
            self->swingingJoint = 1;
            break;
        case 0x50:
            self->fallingJoint = 2;
            self->swingingJoint = 1;
            break;
        }
        if (!self->broken && !self->falling) {
            vecSet(&self->offset, 0, 0, 0);
            vecSet(&self->turn, 0, 0, 0);
            vecSet(&self->speed, randomBelow(0xCD), randomBelow(0x4CD), randomBelow(0xCD));
            vecSet(&self->spin, randomBelow(0xA000), randomBelow(0xA000), randomBelow(0xA000));
            animPlayerSetData(&self->animator, hangingPropJoint, self);
            animPlayerAddAllBones(&self->animator);
            self->landed = 0;
            self->falling = 1;
        }
        self->phase = 0;
        self->swing = 0x380;
    }
    if (!self->broken && self->falling) {
        self->speed.y -= 0x52;
        VEC_Add(&self->offset, &self->speed, &self->offset);
        VEC_Add(&self->turn, &self->spin, &self->turn);
    }
    if (self->swing < 0x30) {
        self->settled = 1;
    } else {
        self->swing -= 0x30;
        self->phase += 0x4000;
    }
    solidObjectSetBox(self, &self->pos, 0x2000, 0x1000, 0x2000);
    animPlayerUpdateSame(&self->animator);
    if ((self->landed || self->broken) && self->settled) {
        self->broken = 1;
        self->falling = 0;
        objectSetState(self, hangingStateStillAgain);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F08E0 ds hangingPropJoint
   called for every joint as the model is posed: moves the part that falls and swings the rest */
void hangingPropJoint(s32 joint, Mtx43 *m, void *user)
{
    HangingProp *self = (HangingProp *) user;
    if (joint == self->fallingJoint) {
        Vec at;
        Mtx43 turn;
        Vec from, ground;
        mtx43FromAngles(&turn, &self->turn, 0);
        vecSet(&at, m->m[3][0], m->m[3][1], m->m[3][2]);
        VEC_Add(&at, &self->offset, &at);
        mtx43MakeAt(m, at.x, at.y, at.z);
        MTX_Concat43(&turn, m, m);
        vecSet(&from, m->m[3][0], m->m[3][1] - 0x19A, m->m[3][2]);
        if (!areaTreeFindGround(gTrack, &from, &ground, 0, 0, NULL))
            self->landed = 1;
    } else if (joint == self->swingingJoint) {
        s32 angle = self->swing * FX_SinIdx(self->phase) >> 8;
        fx32 cosine = fxCos(angle);
        fx32 sine = fxSin(angle);
        Mtx43 roll;
        MTX_RotZ43_(&roll, sine, cosine);
        MTX_Concat43(&roll, m, m);
    }
}

/* @implements ov1:020F09B0 ds loosePropDestroy */
LooseProp *loosePropDestroy(LooseProp *self)
{
    *(void **) self = vtLooseProp;
    self->vtDrawn = vtLoosePropPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020F09E8 ds loosePropDelete */
LooseProp *loosePropDelete(LooseProp *self)
{
    *(void **) self = vtLooseProp;
    self->vtDrawn = vtLoosePropPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

void loosePropStop(LooseProp *self);

/* @implements ov1:020F0A28 ds loosePropStart */
void loosePropStart(LooseProp *self)
{
    switch (self->kind) {
    case 0x4B:
        modelLoad(&self->model, 0x8A6);
        placedSetScale(self, self->record->own.turned.scale, self->record->own.turned.scale, self->record->own.turned.scale);
        placedSetRot(self, 0, self->record->own.turned.yaw, 0);
        break;
    case 0x4D:
        modelLoad(&self->model, 0x8B1);
        placedSetScale(self, self->record->own.sized.scale, self->record->own.sized.scale, self->record->own.sized.scale);
        placedSetRot(self, 0, self->record->own.sized.yaw, 0);
        break;
    case 0x4C:
        modelLoad(&self->model, 0x8B0);
        placedSetScale(self, self->record->own.sized.scale, self->record->own.sized.scale, self->record->own.sized.scale);
        placedSetRot(self, 0, self->record->own.sized.yaw, 0);
        break;
    }
    Vec at;
    vecSet(&at, self->pos.x, self->pos.y + 0x2000, self->pos.z);
    areaTreeFindGround(gTrack, &at, &self->pos, 0, 0, NULL);
    solidObjectSetBox(self, &self->pos, 0x2000, 0x1000, 0x2000);
    placedGetMtx(self, &self->matrix);
    loosePropStop(self);
    self->quiet = 0;
    objectSetBody(self, &self->body, 0xB, 0xCCD);
    at.x = self->pos.x;
    at.y = self->pos.y;
    at.z = self->pos.z;
    at.y += 0x4CD;
    self->body.from.x = at.x;
    self->body.from.y = at.y;
    self->body.from.z = at.z;
    self->body.to.x = at.x;
    self->body.to.y = at.y;
    self->body.to.z = at.z;
    self->body.flags |= 2;
    colliderListAdd(gColliders, &self->body);
}

/* @implements ov1:020F0B8C ds loosePropUpdate */
void loosePropUpdate(LooseProp *self)
{
    (self->*self->state)();
    if (self->quiet)
        self->quiet--;
}

/* @implements ov1:020F0BBC ds loosePropTouch
   slides off the way it was hit; another thing of the island in its way stops it */
void loosePropTouch(LooseProp *self, Hit *hit)
{
    if (self->speed.x == 0 && self->speed.z == 0) {
        if (!self->quiet && hit->body->kind == 4) {
            self->quiet = 45;
            soundPlaySimple(0x26, 0x1000, 3, 0);
        }
        VEC_Subtract(&hit->body->to, &hit->body->from, &self->speed);
        VEC_Normalize(&self->speed, &self->ahead);
        vecScale(0x2000, &self->ahead, &self->ahead);
        objectSetState(self, looseStateSlide);
    } else if (hit->body->kind == 0xB) {
        loosePropStop(self);
    }
}

/* @implements ov1:020F0C4C ds loosePropStop */
void loosePropStop(LooseProp *self)
{
    self->speed.x = 0;
    self->speed.y = 0;
    self->speed.z = 0;
    objectSetState(self, looseStateStill);
}

/* @implements ov1:020F0C6C ds loosePropStill */
void loosePropStill(LooseProp *self)
{
}

/* @implements ov1:020F0C70 ds loosePropSlide
   goes on, ever slower, as long as the ground ahead is level */
void loosePropSlide(LooseProp *self)
{
    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    Vec ground, ahead;
    VEC_Add(&self->pos, &self->ahead, &ahead);
    if (areaTreeFindGround(gTrack, &ahead, &ground, 0, 0, NULL) && distanceOf(ground.y - self->pos.y) == 0) {
        VEC_Add(&self->pos, &self->speed, &self->pos);
        vecScale(0xE66, &self->speed, &self->speed);
        if (vecLengthSquared(&self->speed) < 0x29)
            loosePropStop(self);
    } else {
        loosePropStop(self);
    }
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
    solidObjectSetBox(self, &self->pos, 0x2000, 0x1000, 0x2000);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F0D38 ds smokeColumnStart */
void smokeColumnStart(SmokeColumn *self)
{
    particlesCreate(self, 0x1B6, SMOKE_PUFFS);
    particlesSetScale(self, 0x1000);
    particlesSetTexture(self, assetGet(0x925));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x3000, 0x2000);
    self->angle = 0;
    self->frames = 0;
    self->push.x = 0;
    self->push.y = 0;
    self->push.z = 0;
    particlesEmit(self, 6);
    self->stays = 1;
}

/* @implements ov1:020F0DAC ds smokeColumnUpdate */
void smokeColumnUpdate(SmokeColumn *self)
{
    self->moveAll();
    self->frames++;
    if (self->frames < 160) {
        if (self->frames < 10 && (self->frames & 4))
            particlesEmit(self, 1);
        else if (self->frames >= 10 && (self->frames & 2))
            particlesEmit(self, 1);
    } else {
        objectKill(self);
    }
}

/* @implements ov1:020F0DF8 ds smokeColumnNewOne
   in the first ten frames a puff of the burst, later one that rises in a spiral */
void smokeColumnNewOne(SmokeColumn *self, u16 i)
{
    if (self->frames < 10) {
        particlesSetOffsetIn(self, i, 0x4CD);
        self->age[i] = 1000;
        self->alpha[i] = 31;
        self->size[i] = 0x4CD;
        particlesSetVelocityIn(self, i, randomBelow(0x7B));
        Vec16 *speed = &self->speed[i];
        speed->x += FX_MulFunc(0x333, self->push.x);
        speed->y += FX_MulFunc(0x333, self->push.y);
        speed->z += FX_MulFunc(0x333, self->push.z);
        u8 grey = randomBelow(26) + 4;
        self->colour[i] = GX_RGB(grey, grey, grey);
    } else {
        particlesSetOffset(self, i, 0, 0, 0);
        self->age[i] = 0;
        s32 alpha = 20 - FX_MulFunc(self->frames, 0x333);
        if (alpha <= 0) {
            particlesKill(self, i);
            alpha = 1;
        }
        self->alpha[i] = alpha;
        self->size[i] = 0x2E1;
        self->angle += 0x8000;
        Vec16 *speed = &self->speed[i];
        speed->y = 0x29;
        speed->x = FX_MulFunc(0x29, fxSin(self->angle));
        speed->z = FX_MulFunc(0x29, fxCos(self->angle));
        u8 grey = randomBelow(6) + 26;
        self->colour[i] = GX_RGB(grey, grey, grey);
    }
}

/* @implements ov1:020F0FCC ds smokeColumnMoveOne */
void smokeColumnMoveOne(SmokeColumn *self, u16 i)
{
    self->age[i]++;
    if (self->age[i] >= 1000) {
        particlesFade(self, i);
        if (self->alpha[i] <= 1)
            particlesKill(self, i);
        particlesAddRise(self, i, 1);
        Vec16 *speed = &self->speed[i];
        speed->x = FX_MulFunc(0xFD7, speed->x);
        speed->z = FX_MulFunc(0xFD7, speed->z);
        particlesMoveOffset(self, i);
    } else {
        particlesAddRise(self, i, 2);
        Vec16 *offset = &self->offset[i];
        offset->x = FX_MulFunc(offset->x, 0xF33);
        offset->z = FX_MulFunc(offset->z, 0xF33);
        particlesMoveOffset(self, i);
        if (offset->y > 0x1000) {
            particlesFade(self, i);
            if (self->alpha[i] <= 1)
                particlesKill(self, i);
        }
        if (offset->y > 0x4000)
            particlesKill(self, i);
        particlesGrow(self, i, 0xFC7);
    }
}

/* @implements ov1:020F10C8 ds smokeColumnDestroy */
SmokeColumn *smokeColumnDestroy(SmokeColumn *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov1:020F10D4 ds smokeColumnDelete */
SmokeColumn *smokeColumnDelete(SmokeColumn *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}
}
