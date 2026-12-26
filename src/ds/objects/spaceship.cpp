/* spaceship.cpp: the white ship that flies along a path over the course and shoots.
   It waits until it is called, flies its path once, shooting two shots side by side again and again on one stretch of
   it, and waits at the start again. On the tracks 0x84 to 0x89 it aims ahead of the player where it can. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

struct Spaceship : VisibleObject {
    ObjectModel model;                          /* 78 */
    Mtx43 matrix;                               /* 9C */
    ObjectPath path;                            /* CC */
    fx32 distance;                              /* 100 */
    void *light;                                /* 104 */
    s32 frames;                                 /* 108: of the shooting */
    s32 shotEvery;                              /* 10C */
    fx32 shootUntil;                            /* 110 */
    ObjectBody body;                            /* 114 */

    void spaceshipFly();
    void spaceshipShoot();
    void spaceshipWait();
};

struct Racer {
    u8 pad000[0xF4];
    fx32 speed;                                 /* 0F4 */
    u8 pad0F8[0x60];
    Vec velocity;                               /* 158 */
};

extern u8 vtSpaceship[], vtSpaceshipPart[];
/* The states it is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (Spaceship::*SpaceshipState)();
extern const SpaceshipState spaceshipCallFly, spaceshipCallIsWaiting, spaceshipShotFly, spaceshipHomeWait,
    spaceshipFlyShoot, spaceshipStartWait;
const SpaceshipState spaceshipFlyShoot = &Spaceship::spaceshipShoot;
const SpaceshipState spaceshipHomeWait = &Spaceship::spaceshipWait;
const SpaceshipState spaceshipShotFly = &Spaceship::spaceshipFly;
const SpaceshipState spaceshipCallIsWaiting = &Spaceship::spaceshipWait;
const SpaceshipState spaceshipCallFly = &Spaceship::spaceshipFly;
const SpaceshipState spaceshipStartWait = &Spaceship::spaceshipWait;

static inline SpaceshipState spaceshipGetState(Spaceship *self) { return (SpaceshipState) self->state; }

extern void *gSetups;                        /* the paths of the course */
extern s32 gVehicle;                          /* the kind of race */
extern void *gColliders;                        /* the bodies */
extern Racer *gRacers[8];

extern fx32 vecLengthSquared(const Vec *v);        /* times itself */
extern void mtx43GetRow(Mtx43 *m, Vec *rot, s32 order);
extern void cannonballSetVelocity(void *shot, Vec *velocity);
extern BOOL sceneIsBoss(s32 track);
extern s32 remainderS32(s32 a, s32 b);
extern void vecScale(fx32 by, const Vec *v, Vec *out);

void spaceshipSetBox(Spaceship *self);
void spaceshipFindPath(Spaceship *self);
void spaceshipMove(Spaceship *self);

static inline void spaceshipVec(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:02026560 ds spaceshipStart */
void spaceshipStart(Spaceship *self)
{
    modelLoad(&self->model, 0x3BD);
    spaceshipFindPath(self);
    self->light = textureUse(0x3DF99785, 0);
    spaceshipSetBox(self);
    self->distance = 0;
    spaceshipMove(self);
    self->frames = 0;
    mapAdd(self, 0x11A4, 0x11A3, 1, 1);
    objectSetState(self, (ObjectState) spaceshipStartWait);
    objectSetBody(self, &self->body, 0xB, 0x2000);
    if (gVehicle == 2)
        colliderSetKind(&self->body, 7);
    if (sceneIsBoss(gLevel)) {
        self->shootUntil = 0x28000;
        self->shotEvery = 24;
    } else {
        self->shootUntil = 0x28000;
        self->shotEvery = 12;
    }
    colliderListAdd(gColliders, &self->body);
}

/* @implements main:02026638 ds spaceshipSetBox */
void spaceshipSetBox(Spaceship *self)
{
    solidObjectSetBox(self, &self->pos, 0x3000, 0xA000, 0x3000);
}

/* @implements main:02026650 ds spaceshipWait
   the state before it is called */
void spaceshipWait(Spaceship *self)
{
}

/* @implements main:02026654 ds spaceshipFly
   the state on the way to the shooting and after it */
void spaceshipFly(Spaceship *self)
{
    spaceshipMove(self);
    self->distance += 0x400;
    if (self->distance > 0x5000) {
        if (self->distance < self->shootUntil) {
            objectSetState(self, (ObjectState) spaceshipFlyShoot);
        } else if (self->distance > self->path.lengths[self->path.count - 2]) {
            self->distance = 0;
            spaceshipMove(self);
            objectCopyVec(&self->body.from, &self->pos);
            objectSetState(self, (ObjectState) spaceshipHomeWait);
        }
    }
}

/* @implements main:020266D0 ds spaceshipShoot
   the state that shoots: ahead of the player by the time a shot is on its way (0x26), or straight down and aside */
void spaceshipShoot(Spaceship *self)
{
    Vec shot;
    s32 volume;

    if (objectIsNewState(self))
        self->frames = 0;
    spaceshipMove(self);
    self->distance += 0x400;
    if (self->distance > self->shootUntil)
        objectSetState(self, (ObjectState) spaceshipShotFly);
    self->frames++;
    if (remainderS32(self->frames, self->shotEvery) == 0) {
        s32 aimed = 0;

        if (sceneIsBoss(gLevel)) {
            Racer *racer = gRacers[playersGetLocal()];

            if (racer->speed > 0x52) {
                Vec at, velocity, ahead, way;
                fx32 length;

                placedGetPos(racer, &at.x, &at.y, &at.z);
                spaceshipVec(&velocity, racer->velocity.x >> 4, racer->velocity.y >> 4, racer->velocity.z >> 4);
                VEC_MultAdd(0x26000, &velocity, &at, &ahead);
                VEC_Subtract(&ahead, &self->pos, &way);
                length = FX_Sqrt(vecLengthSquared(&way));
                VEC_Normalize(&way, &way);
                vecScale(FX_Div(length, 0x26000), &way, &shot);
                aimed = 1;
            }
        }
        if (!aimed) {
            shot.x = -0xB33;
            shot.y = -0xB33;
            shot.z = 0;
        }
        cannonballSetVelocity(objectListMakeOwn(gObjects, 0x44, 4, self->pos.x, self->pos.y, self->pos.z + 0x1800), &shot);
        cannonballSetVelocity(objectListMakeOwn(gObjects, 0x44, 4, self->pos.x, self->pos.y, self->pos.z - 0x1800), &shot);
        volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x1324000, 1);
        if (volume > 0)
            soundPlaySimple(0x30, volume, 3, 0);
    }
}

/* @implements main:0202684C ds spaceshipUpdate */
void spaceshipUpdate(Spaceship *self)
{
    objectCopyVec(&self->body.from, &self->pos);
    (self->*self->state)();
    spaceshipSetBox(self);
    objectCopyVec(&self->body.to, &self->pos);
}

/* @implements main:0202689C ds spaceshipCall
   away with it, if it waits */
void spaceshipCall(Spaceship *self)
{
    if (!(spaceshipGetState(self) != spaceshipCallIsWaiting))
        objectSetState(self, (ObjectState) spaceshipCallFly);
}

/* @implements main:020268F0 ds spaceshipFindPath */
void spaceshipFindPath(Spaceship *self)
{
    splineStartAtId(&self->path, ((s32 *) self->setup)[5], gSetups, 5);
}

/* @implements main:0202690C ds spaceshipMove */
void spaceshipMove(Spaceship *self)
{
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
    mtx43GetRow(&self->matrix, &self->rot, 2);
}

/* @implements main:02026940 ds spaceshipDestroy */
Spaceship *spaceshipDestroy(Spaceship *self)
{
    *(void **) self = vtSpaceship;
    self->vtDrawable = vtSpaceshipPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02026974 ds spaceshipDelete */
Spaceship *spaceshipDelete(Spaceship *self)
{
    *(void **) self = vtSpaceship;
    self->vtDrawable = vtSpaceshipPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020269B0 ds spaceshipDraw */
void spaceshipDraw(Spaceship *self, u8 *view)
{
    SHADOW_LIST(20) shadow;
    GXDLInfo info;
    ObjectLight light;

    drawListBegin(&info);
    textureGetState(self->light, &light);
    shadow.max = 20;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x8000, &light, &info, 0, 0);
    modelBegin(&self->model, view + 0xC, &self->matrix, &info);
    drawListEnd(&info);
    if (self->list == -1) {
        s32 room = shadowListSize(20);

        keptListBegin(self->model.listSize + room, &self->list, &info);
        modelFinish(&self->model, &info);
        keptListEnd(self->list, &info);
    }
    keptListDraw(self->list);
}

/* @implements main:02026A5C ds spaceshipPartDraw
   from the drawable part at 0x48 to the whole: the compiler's step */
asm void spaceshipPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =spaceshipDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
