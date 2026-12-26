/* hubcannon.cpp: the cannon in the open world, its ball, and the three walls it can shoot down. The pen aims while it is down: to
   the sides it turns the cannon, up and down it sets the power. Lifting the pen fires. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define PAD_B 2
#define BALL_GRAVITY 0x100
#define BALL_LOUD 0x1324000                     /* the square of the distance at which the ball is heard to land */

/* What a search in the ground gives back. */
struct GroundHit {
    void *filter;
    u16 f04, f06;
    s64 when;                                   /* 08: which part of the way */
    u8 pad10[0x38];
};

struct BallTrail {
    s32 f00;
    u8 ribbon[0x1C8];                           /* 04 */
};

struct CannonBall : Modelled {
    Collider collider;                          /* 184 */
    Vec velocity;                               /* 1C8 */
    u8 gone;                                    /* 1D4 */
    BallTrail trail;                            /* 1D8 */
};

struct CannonTarget : BigThing {
    ObjectList things;                          /* 30C */
    Collider collider;                          /* 344 */
};

/* What flies off when a target breaks. */
struct Debris : Drawn {
    u8 pad78[0x9C];
    s32 life;                                   /* 114 */
};

struct Cannon : Talker {
    ObjectList things;                          /* 21C */
    Input input;                                /* 254 */
    s32 f264;
    Collider collider;                          /* 268 */
    s32 f2AC;
    void *oldView;                              /* 2B0 */
    CannonBall *ball;                           /* 2B4 */
    s32 pitch;                                  /* 2B8: of the barrel, also the power */
    u16 phase;                                  /* 2BC: of the swing after a shot */
    s32 swing;                                  /* 2C0 */
    s32 sound;                                  /* 2C4 */
    Sign *back;                                 /* 2C8 */
};

extern "C" {
extern u8 vtCannonBall[];
extern u8 vtCannonBallPart[];
extern u8 vtCannonTarget[];
extern u8 vtCannonTargetPart[];
extern u8 vtHubCannon[];
extern u8 vtHubCannonPart[];
extern const struct { fx32 speedUp, height; } cannonShot;
extern const Vec cannonBallAxis;
extern const Vec cannonBallDust;
extern const Vec cannonTargetDust;
extern const Think cannonBallThinkFly;
extern const Think cannonBallThinkGone;
extern const Think cannonBallThinkGone2;
extern const Think cannonTargetThinkIdle;
extern const Think cannonTargetThinkBreak;
extern const Think cannonThinkWait;
extern const Think cannonThinkWait2;
extern const Think cannonThinkEnter;
extern const Think cannonThinkAim;
extern const Think cannonThinkRest;
extern const Think cannonThinkRest2;
extern const Think cannonThinkLeave;
extern const Think cannonThinkLeave2;
extern const Think backThinkLeave3;

void cameraGetPlaces(void *view, Vec *to, Vec *from);
void particlesSetScale(Thing *emitter, fx32 size);
void markTrailCut(void *ribbon);
void markTrailDraw(void *ribbon, DrawState *state);
void thrownCoinSetSpeed(Thing *debris, fx32 up, fx32 side);
void ribbonAdd(BallTrail *trail, Vec *pos, const Vec *axis, BOOL on);
void saveGameLater(void);                       /* the progress is to be saved */
void greyPuffBegin(Thing *emitter, const Vec *push);
BOOL areaTreeHitBallLine(void *mesh, Vec *from, Vec *to, fx32 radius, GroundHit *hit);
void surfaceHitsInit(GroundHit *hit, s32 count, void *filter);
void vecGetAngles(Vec *way, s32 *yaw, s32 *pitch, s32 *roll);
void surfaceTestGround(void);

/* @implements ov1:020EBA54 ds cannonBallDestroy */
CannonBall *cannonBallDestroy(CannonBall *self)
{
    *(void **) self = vtCannonBall;
    self->vt2 = vtCannonBallPart;
    colliderListTake(gColliders, &self->collider);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020EBA8C ds cannonBallDelete */
CannonBall *cannonBallDelete(CannonBall *self)
{
    *(void **) self = vtCannonBall;
    self->vt2 = vtCannonBallPart;
    colliderListTake(gColliders, &self->collider);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EBACC ds cannonBallInit */
void cannonBallInit(CannonBall *self)
{
    modelLoad(&self->model, 0x88F);
    objectSetBody(self, &self->collider, 1, 0x1800);
    colliderSetKind(&self->collider, 2);
    colliderPlace(&self->collider, &self->pos);
    colliderListAdd(gColliders, &self->collider);
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
    objectSetState(self, cannonBallThinkFly);
    self->gone = 0;
    markTrailCut(self->trail.ribbon);
}

/* @implements ov1:020EBB5C ds cannonBallUpdate */
void cannonBallUpdate(CannonBall *self)
{
    (self->*self->think)();
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
}

/* @implements ov1:020EBBA0 ds cannonBallHit */
void cannonBallHit(CannonBall *self)
{
    objectSetState(self, cannonBallThinkGone);
}

/* @implements ov1:020EBBB0 ds cannonBallFly
   until it meets the ground, where it leaves a cloud of dust */
void cannonBallFly(CannonBall *self)
{
    GroundHit hit;
    Vec way, at;

    self->collider.oldPos.x = self->pos.x;
    self->collider.oldPos.y = self->pos.y;
    self->collider.oldPos.z = self->pos.z;
    self->velocity.y -= BALL_GRAVITY;
    VEC_Add(&self->pos, &self->velocity, &self->pos);
    ribbonAdd(&self->trail, &self->pos, &cannonBallAxis, TRUE);
    surfaceHitsInit(&hit, 1, surfaceTestGround);
    if (areaTreeHitBallLine(gGround->mesh, &self->collider.pos, &self->collider.oldPos, 0x1800, &hit)) {
        if (vecDistanceSquaredFlat(&self->pos, &gCameras->pos) < BALL_LOUD)
            soundPlaySimple(0x1E, FX_ONE, 3, 0);
        VEC_Subtract(&self->collider.oldPos, &self->collider.pos, &way);
        vecMultAdd64(hit.when, &way, &self->collider.pos, &at);
        Thing *dust = objectListMakeOwn(gObjects, 0x11D, 4, at.x, at.y, at.z);
        particlesSetScale(dust, FX_ONE);
        Vec push = cannonBallDust;
        greyPuffBegin(dust, &push);
        objectSetState(self, cannonBallThinkGone2);
    }
    self->collider.pos.x = self->pos.x;
    self->collider.pos.y = self->pos.y;
    self->collider.pos.z = self->pos.z;
}

/* @implements ov1:020EBCEC ds cannonBallGone
   the cannon takes it away */
void cannonBallGone(CannonBall *self)
{
    self->gone = 1;
}

/* @implements ov1:020EBCF8 ds cannonBallDraw */
void cannonBallDraw(CannonBall *self, void *view)
{
    DrawState state;

    modelObjectDraw(self, view);
    drawListBegin(&state);
    markTrailDraw(self->trail.ribbon, &state);
    drawListEnd(&state);
}

/* @implements ov1:020EBD20 ds cannonTargetDestroy */
CannonTarget *cannonTargetDestroy(CannonTarget *self)
{
    *(void **) self = vtCannonTarget;
    self->vt2 = vtCannonTargetPart;
    colliderListTake(gColliders, &self->collider);
    hitMeshDestroy(&self->big);
    objectListDestroy(&self->things);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020EBD64 ds cannonTargetDelete */
CannonTarget *cannonTargetDelete(CannonTarget *self)
{
    *(void **) self = vtCannonTarget;
    self->vt2 = vtCannonTargetPart;
    colliderListTake(gColliders, &self->collider);
    hitMeshDestroy(&self->big);
    objectListDestroy(&self->things);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EBDB0 ds cannonTargetInit
   one that was shot down before goes at once */
void cannonTargetInit(CannonTarget *self)
{
    BOOL broken;
    fx32 scale;
    s32 asset;

    self->order = 3;
    switch (self->kind) {
    case 0x48:
        broken = progressHasInAdventure(gameProgress, 1);
        scale = self->place->turned.scale;
        asset = 0x85E;
        break;
    case 0x49:
        broken = progressHasInAdventure(gameProgress, 2);
        scale = self->place->sized.scale;
        asset = 0x85F;
        break;
    case 0x4A:
        broken = progressHasInAdventure(gameProgress, 4);
        scale = self->place->turned.scale;
        asset = 0x860;
        break;
    default:                                    /* broken is not set, as in the original */
        scale = 0;
        asset = -1;
        break;
    }
    if (broken)
        objectKill(self);
    hitMeshLoad(&self->big, asset);
    placedSetScale(self, scale, scale, scale);
    solidObjectSetBox(self, &self->pos, 0xA000, 0xA000, 0xA000);
    placedGetMtx(self, &self->matrix);
    objectSetBody(self, &self->collider, 2, 0x3333);
    colliderSetKind(&self->collider, 1);
    colliderPlace(&self->collider, &self->pos);
    colliderListAdd(gColliders, &self->collider);
    objectSetState(self, cannonTargetThinkIdle);
}

/* @implements ov1:020EBEA4 ds cannonTargetDraw */
void cannonTargetDraw(CannonTarget *self, void *view)
{
    self->drawModel(view, &self->big, NULL, &self->matrix, &self->polygon);
}

/* @implements ov1:020EBEC8 ds cannonTargetUpdate */
void cannonTargetUpdate(CannonTarget *self)
{
    (self->*self->think)();
    hitMeshPlace(&self->big, &self->scale, &self->rot, &self->pos);
}

/* @implements ov1:020EBF00 ds cannonTargetHit */
void cannonTargetHit(CannonTarget *self)
{
    objectSetState(self, cannonTargetThinkBreak);
}

/* @implements ov1:020EBF10 ds cannonTargetIdle */
void cannonTargetIdle(CannonTarget *self)
{
}

/* @implements ov1:020EBF14 ds cannonTargetBreak
   dust, two to four pieces, and the progress remembers it */
void cannonTargetBreak(CannonTarget *self)
{
    if (objectIsNewState(self)) {
        soundPlaySimple(0x1F, FX_ONE, 3, 0);
        Thing *dust = objectListMakeOwn(gObjects, 0x11D, 4, self->pos.x, self->pos.y, self->pos.z);
        Vec push = cannonTargetDust;
        greyPuffBegin(dust, &push);
        s32 pieces = randomBelow(&gRandom, 3) + 2;
        for (s32 i = 0; i < pieces; i++) {
            fx32 y = randomBelow(&gRandom, 0x1000);
            fx32 z = randomBelow(&gRandom, 0x1000);
            Debris *piece = (Debris *) objectListMakeOwn(gObjects, 0x10A, 4, self->pos.x + 0x1000,
                                                     self->pos.y + (y - 0x800), self->pos.z + (z - 0x800));
            fx32 up = randomBelow(&gRandom, 0x19A);
            fx32 side = randomBelow(&gRandom, 0x334);
            thrownCoinSetSpeed(piece, up + 0xCD, side - 0x19A);
            piece->life = 0x258;
        }
        switch (self->kind) {
        case 0x48:
            progressSetInAdventure(gameProgress, 1);
            break;
        case 0x49:
            progressSetInAdventure(gameProgress, 2);
            break;
        case 0x4A:
            progressSetInAdventure(gameProgress, 4);
            break;
        }
        saveGameLater();
    }
    objectKill(self);
}

/* @implements ov1:020EC0D8 ds hubCannonDestroy */
Cannon *hubCannonDestroy(Cannon *self)
{
    *(void **) self = vtHubCannon;
    self->vt2 = vtHubCannonPart;
    padRemoveUser(gPad, &self->input);
    modelDestroy(&self->model);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020EC118 ds hubCannonDelete */
Cannon *hubCannonDelete(Cannon *self)
{
    *(void **) self = vtHubCannon;
    self->vt2 = vtHubCannonPart;
    padRemoveUser(gPad, &self->input);
    modelDestroy(&self->model);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EC160 ds hubCannonInit */
void hubCannonInit(Cannon *self)
{
    self->talkBox.x = 0x5000;
    self->talkBox.y = 0xE000;
    self->talkBox.z = 0x5000;
    touchModelStart(self);
    self->bubbleRadius = 0x2000;
    objectSetBody2(self, &self->collider, 0xB, 0x333, 0x3000);
    colliderListAdd(gColliders, &self->collider);
    modelLoad(&self->model, 0x868);
    animPlayerInit(&self->anim);
    animPlayerStartFile(&self->anim, 0x885, 0, 0, 2, 0);
    animStateSetPos(animPlayerGetLast(&self->anim), 0x9000);
    fx32 scale = self->place->turned.scale;
    placedSetScale(self, scale, scale, scale);
    mapAdd(self, 0x7BF, 0xB9D, 0, 0);
    objectSetState(self, cannonThinkWait);
    padAddUser(gPad, &self->input, 9);
    self->input.mask = 0;
    touchObjectMakeMarker(self);
    self->ball = NULL;
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EC260 ds hubCannonChosen */
void hubCannonChosen(Cannon *self)
{
    if (!freezeIsOn() && touchIsPressed() && !gScene->busy) {
        self->input.mask = 0x2FFF;
        DRIVER(gRacers)->stop();
        gRacers->state = 1;
        self->showBubble(FALSE);
        objectSetState(self, cannonThinkEnter);
        gScene->busy = 1;
    }
}

/* @implements ov1:020EC2D4 ds hubCannonUpdate
   a plane has to stand on the ground */
void hubCannonUpdate(Cannon *self)
{
    padReadUser(gPad, &self->input);
    touchModelUpdate(self);
    Player *player = gRacers;
    if ((player && gVehicle == 2 && player->wheelsOnGround == 0) || gScene->busy) {
        self->showBubble(FALSE);
    } else {
        self->showBubble(TRUE);
        touchObjectCheck(self, FALSE);
    }
    animPlayerUpdateSame(&self->anim);
    objectListUpdate(&self->things, 0);
}

/* @implements ov1:020EC358 ds hubCannonTiltBarrel */
void hubCannonTiltBarrel(Cannon *self)
{
    animStateSetPos(animPlayerGetLast(&self->anim), self->pitch + 0x9000);
}

/* @implements ov1:020EC374 ds hubCannonWait */
void hubCannonWait(Cannon *self)
{
    objectIsNewState(self);
    touchObjectCheck(self, FALSE);
}

/* @implements ov1:020EC388 ds hubCannonEnter
   the camera goes to the place that belongs to the cannon */
void hubCannonEnter(Cannon *self)
{
    if (objectIsNewState(self)) {
        s32 id = self->place->turned.camera;
        self->oldView = gCameras->view;
        void *view = objectNew(0x90);
        if (view)
            view = pointCameraInit(view, id, gSetups);
        cameraControlChange(gCameras, view, 2, 0x100, 8);
    }
    if (!cameraIsMoving(gCameras))
        objectSetState(self, cannonThinkRest);
}

static inline void cannonBallShoot(CannonBall *ball, fx32 x, fx32 y, fx32 z)
{
    ball->velocity.x = x;
    ball->velocity.y = y;
    ball->velocity.z = z;
}

/* @implements ov1:020EC3F8 ds hubCannonAim */
void hubCannonAim(Cannon *self)
{
    Vec to, from, way, dir;
    Mtx43 m;
    s32 y, x;
    s32 yaw;

    if (objectIsNewState(self))
        self->sound = 0;
    if ((self->input.pressed & PAD_B) || (self->back && self->back->pressed)) {
        objectSetState(self, cannonThinkLeave2);
        return;
    }
    touchGetPlace(&x, &y);
    if (touchIsDown()) {
        s32 oldYaw;
        s32 oldPitch = self->pitch;
        oldYaw = self->rot.y;
        cameraGetPlaces(gCameras->view, &to, &from);
        VEC_Subtract(&to, &from, &way);
        vecGetAngles(&way, &yaw, NULL, NULL);
        yaw += (x - 0x80) * 0x500;
        placedSetRot(self, 0, yaw, 0);
        self->pitch = -(y * 0xC0);
        hubCannonTiltBarrel(self);
        if (absS32(self->pitch - oldPitch) > 0x800 || absS32(yaw - oldYaw) > 0xA00) {
            if (self->sound == 0 || !soundIsPlaying(self->sound))
                self->sound = soundPlaySimple(0x1C, FX_ONE, 3, 0);
        }
    } else {
        if (self->sound && soundIsPlaying(self->sound))
            soundStop(self->sound);
        self->sound = soundPlaySimple(0x1D, FX_ONE, 3, 0);
        mtx43FromAngles(&m, &self->rot, 3);
        mtx43GetRow(&m, &dir, 2);
        vecScale(self->pitch * 0x500 >> 12, &dir, &dir);
        self->ball = (CannonBall *) objectListMakeOwn(&self->things, 0x107, 4, self->pos.x, self->pos.y + cannonShot.height,
                                                  self->pos.z);
        cannonBallShoot(self->ball, dir.x, cannonShot.speedUp, dir.z);
        objectSetState(self, cannonThinkRest2);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EC5BC ds hubCannonRest
   the barrel swings until it is still; the pen can take it again once the ball is gone */
void hubCannonRest(Cannon *self)
{
    if (objectIsNewState(self)) {
        self->swing = self->pitch;
        self->phase = 0x4000;
        if (self->back == NULL)
            self->back = (Sign *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
    }
    if ((self->input.pressed & PAD_B) || (self->back && self->back->pressed)) {
        objectSetState(self, cannonThinkLeave);
        return;
    }
    self->pitch = FX_SinIdx(self->phase) * self->swing >> 12;
    self->phase += 0xE66;
    self->swing = self->swing * 0xF60 >> 12;
    if (self->ball == NULL) {
        if (touchIsPressed())
            objectSetState(self, cannonThinkAim);
    } else if (self->ball->gone) {
        objectKill(self->ball);
        self->ball = NULL;
    }
    hubCannonTiltBarrel(self);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EC6B4 ds hubCannonLeave
   gives the camera back; the barrel sinks */
void hubCannonLeave(Cannon *self)
{
    if (objectIsNewState(self)) {
        gScene->busy = 0;
        gRacers->state = 0;
        cameraControlChange(gCameras, self->oldView, 1, 0x100, 0);
        if (self->back)
            objectSetState(self->back, backThinkLeave3);
    }
    if (self->pitch) {
        self->pitch = FX_MulFunc(self->pitch, 0xD9A);
        hubCannonTiltBarrel(self);
        placedGetMtx(self, &self->matrix);
    }
    if (!cameraIsMoving(gCameras) && (self->back == NULL || self->back->gone)) {
        self->input.mask = 0;
        if (self->back) {
            objectKill(self->back);
            self->back = NULL;
        }
        objectSetState(self, cannonThinkWait2);
    }
}

/* @implements ov1:020EC794 ds cannonBallPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void cannonBallPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =cannonBallDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020EC7B0 ds cannonTargetPartDraw */
asm void cannonTargetPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =cannonTargetDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020EC7CC ds talkerPartDraw */
asm void talkerPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =touchModelDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
