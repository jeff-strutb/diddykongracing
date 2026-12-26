/* cannon.cpp: a cannon of the level and its balls. When it is triggered it fires nine balls straight on, about two in a
   second; a ball flies on until it meets the ground or a racer, or five seconds are over. */
#include "actor.h"

struct Cannonball : Solid {
    ActorModel model;                           /* 78 */
    Mtx43 matrix;                               /* 9C */
    Billboard glow;                             /* CC */
    Vec velocity;                               /* E4 */
    u16 age;                                    /* F0 */
    HitBody body;                               /* F4 */
};

struct Cannon : Actor {
    s32 timer;                                  /* 48: -1 while it rests */
    Vec velocity;                               /* 4C: of its balls */
};

extern u8 vtCannonballPart[], vtCannonballPart2[];
extern u8 vtShot[], vtCannonball[], vtShotPart[];  /* the body's: three classes, one built on the other */
/* the states: fly; explode when it is too old, when it hits a racer, when it hits the ground */
extern const ActorState cannonballStateFly, cannonballStateOld, cannonballStateHit, cannonballStateLanded;

extern "C" {

void mtx43LookAlong(Mtx43 *m, const Vec *way);
BOOL surfaceForPushProp(u32 flags);
void surfaceHitsInit(GroundHits *hits, s16 max, void *filter);
BOOL areaTreeHitBallLine(void *ground, const Vec *from, const Vec *to, fx32 radius, GroundHits *hits);

void cannonballSetMatrix(Cannonball *self, Vec *way);
void cannonballSetBox(Cannonball *self);
void cannonballInitBody(Cannonball *self);
void cannonballCheckGround(Cannonball *self);
void cannonballRemoveBody(Cannonball *self);

/* @implements main:02023E18 ds cannonballInit */
Cannonball *cannonballInit(Cannonball *self)
{
    solidObjectInit(self);
    *(void **) self = vtCannonballPart;
    self->vtDrawn = vtCannonballPart2;
    colliderInit(&self->body);
    self->body.vt = vtShot;
    self->body.one = 1;
    self->body.vt = vtCannonball;
    self->body.vt = vtShotPart;
    self->age = 0;
    return self;
}

/* @implements main:02023E70 ds cannonballDestroy */
Cannonball *cannonballDestroy(Cannonball *self)
{
    *(void **) self = vtCannonballPart;
    self->vtDrawn = vtCannonballPart2;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02023E98 ds cannonballDelete */
Cannonball *cannonballDelete(Cannonball *self)
{
    *(void **) self = vtCannonballPart;
    self->vtDrawn = vtCannonballPart2;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02023EC4 ds cannonballStart */
void cannonballStart(Cannonball *self)
{
    modelLoad(&self->model, 0x991);
    billboardLoad(&self->glow, assetGet(0x8D5), 4);
    self->glow.width = 0x2000;
    self->glow.height = 0x2000;
    cannonballInitBody(self);
    objectSetState(self, cannonballStateFly);
}

/* @implements main:02023F10 ds cannonballUpdate */
void cannonballUpdate(Cannonball *self)
{
    (self->*self->state)();
}

/* @implements main:02023F30 ds cannonballSetVelocity */
void cannonballSetVelocity(Cannonball *self, Vec *velocity)
{
    self->velocity.x = velocity->x;
    self->velocity.y = velocity->y;
    self->velocity.z = velocity->z;
}

/* @implements main:02023F48 ds cannonballFly
   state */
void cannonballFly(Cannonball *self)
{
    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    VEC_Add(&self->velocity, &self->pos, &self->pos);
    cannonballSetMatrix(self, &self->velocity);
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
    cannonballSetBox(self);
    cannonballCheckGround(self);
    if (self->age++ > 300)
        objectSetState(self, cannonballStateOld);
}

/* @implements main:02023FC4 ds cannonballExplode
   state */
void cannonballExplode(Cannonball *self)
{
    objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
    cannonballRemoveBody(self);
    objectKill(self);
}

/* @implements main:02023FF4 ds cannonballSetMatrix
   looks along its way, scaled along each of its own axes */
void cannonballSetMatrix(Cannonball *self, Vec *way)
{
    fx32 scale;

    mtx43LookAlong(&self->matrix, way);
    scale = self->scale.x;
    if (scale != FX_ONE) {
        self->matrix.m[0][0] = FX_MulFunc(self->matrix.m[0][0], scale);
        self->matrix.m[0][1] = FX_MulFunc(self->matrix.m[0][1], scale);
        self->matrix.m[0][2] = FX_MulFunc(self->matrix.m[0][2], scale);
    }
    scale = self->scale.y;
    if (scale != FX_ONE) {
        self->matrix.m[1][0] = FX_MulFunc(self->matrix.m[1][0], scale);
        self->matrix.m[1][1] = FX_MulFunc(self->matrix.m[1][1], scale);
        self->matrix.m[1][2] = FX_MulFunc(self->matrix.m[1][2], scale);
    }
    scale = self->scale.z;
    if (scale != FX_ONE) {
        self->matrix.m[2][0] = FX_MulFunc(self->matrix.m[2][0], scale);
        self->matrix.m[2][1] = FX_MulFunc(self->matrix.m[2][1], scale);
        self->matrix.m[2][2] = FX_MulFunc(self->matrix.m[2][2], scale);
    }
    self->matrix.m[3][0] = self->pos.x;
    self->matrix.m[3][1] = self->pos.y;
    self->matrix.m[3][2] = self->pos.z;
}

/* @implements main:020240D8 ds cannonballDraw */
void cannonballDraw(Cannonball *self, u8 *view)
{
    GXDLInfo list;

    drawListBegin(&list);
    billboardDrawAt(&self->glow, view, &list, &self->pos);
    modelBegin(&self->model, view + 0xC, &self->matrix, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listSize, &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements main:02024148 ds cannonballSetBox */
void cannonballSetBox(Cannonball *self)
{
    solidObjectSetBox(self, &self->pos, FX_ONE, FX_ONE, FX_ONE);
}

/* @implements main:0202415C ds cannonballInitBody
   on a battle level it is another kind of hit */
void cannonballInitBody(Cannonball *self)
{
    if (sceneIsBoss(gLevel))
        objectSetBody(self, &self->body, 0x1A, 0x99A);
    else
        objectSetBody(self, &self->body, 0x1B, 0x99A);
    colliderSetKind(&self->body, 4);
    colliderSetKind(&self->body, 6);
    colliderSetKind(&self->body, 5);
    self->body.flags |= 2;
    colliderListAdd(gColliders, &self->body);
}

/* @implements main:020241CC ds cannonballCheckGround */
void cannonballCheckGround(Cannonball *self)
{
    GroundHits hits;

    surfaceHitsInit(&hits, 1, (void *) surfaceForPushProp);
    if (areaTreeHitBallLine(gGround->ground, &self->body.from, &self->body.to, 0x800, &hits))
        objectSetState(self, cannonballStateLanded);
}

/* @implements main:02024218 ds cannonballRemoveBody */
void cannonballRemoveBody(Cannonball *self)
{
    colliderListTake(gColliders, &self->body);
}

/* @implements main:0202422C ds cannonballOnHit
   an explosion here and one more from the state in the next frame */
void cannonballOnHit(Cannonball *self)
{
    objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
    soundPlayAt(0x1F, 0x1000, 3, &self->pos, 0);
    objectSetState(self, cannonballStateHit);
}

/* @implements main:02024274 ds hitBodyOnHit
   a body tells its object */
void hitBodyOnHit(HitBody *self, void *contact)
{
    self->owner->onHit(contact);
}

/* @implements main:02024280 ds hitBodyOnMeet */
void hitBodyOnMeet(HitBody *self, void *other)
{
    self->owner->onMeet(self, other);
}

/* @implements main:02024294 ds cannonballDrawFromList
   from the drawn part to the whole */
asm void cannonballDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =cannonballDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:020242B0 ds cannonStart */
void cannonStart(Cannon *self)
{
    self->rot.y = self->setup[5];
    self->timer = -1;
    self->velocity.x = FX_MulFunc(0x1000, fxSin(self->rot.y));
    self->velocity.z = FX_MulFunc(0x1000, fxCos(self->rot.y));
    self->velocity.y = 0;
}

/* @implements main:020242EC ds cannonUpdate
   fires in every 32nd frame, for five seconds */
void cannonUpdate(Cannon *self)
{
    if (self->timer >= 0) {
        self->timer++;
        if (!(self->timer & 31)) {
            Cannonball *ball = (Cannonball *) objectListMakeOwn(gObjects, 0x44, 4, self->pos.x, self->pos.y, self->pos.z);
            s32 volume;
            cannonballSetVelocity(ball, &self->velocity);
            volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x9C4000, 2);
            if (volume > 0)
                soundPlaySimple(0x30, volume, 3, 0);
        }
        if (self->timer > 300)
            self->timer = -1;
    }
}

/* @implements main:02024368 ds cannonTrigger
   if it fires already it goes on for nearly another five seconds */
void cannonTrigger(Cannon *self)
{
    if (self->timer == -1)
        self->timer = 0;
    else
        self->timer = remainderS32(self->timer, 30);
}

/* @implements main:02024388 ds cannonDestroy */
Cannon *cannonDestroy(Cannon *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements main:02024394 ds cannonDelete */
Cannon *cannonDelete(Cannon *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}

}
