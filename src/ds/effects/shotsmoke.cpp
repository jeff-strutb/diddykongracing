/* shotsmoke.cpp: the smoke a missile draws behind it. It hangs on the missile, puts out up to fifteen clouds, one or
   one in two frames by the distance, and goes when the missile is gone and the last cloud with it. */
#include "ds.h"
#include "courseobject.h"

typedef struct ShotSmoke ShotSmoke;
struct ShotSmoke : CourseObject {
    virtual void spawn(s32 i);                  /* +34 */
    virtual void updateCloud(s32 i);            /* +38 */
    virtual void updateClouds();                /* +3C */
    u8 pad078[0x1C];
    Vec16 *velocity;                            /* 94: of each cloud */
    u8 pad98[0xC];
    s16 *size;                                  /* A4 */
    s16 *growth;                                /* A8 */
    u8 padAC[8];
    u8 *life;                                   /* B4: frames left */
    u16 max;                                    /* B8 */
    u16 count;                                  /* BA */
    u8 padBC[6];
    u8 unseenToo;                               /* C2: new clouds come even while nobody sees it */
    u8 padC3[5];
    Vec baseVelocity;                           /* C8 */
    u16 next;                                   /* D4: the oldest cloud, the one to use again */
    _Bool isOn;                                 /* D6 */
    fx32 scale;                                 /* D8: the size a cloud grows to */
};

extern "C" {

s32 drawBudgetPayObject(void *cameras, const Vec *pos, s32 id, s32 limit);
void *particlesDestroyBase(ShotSmoke *self);
void particlesCreate(ShotSmoke *self, s32 file, s32 count);
void particlesSetTexture(ShotSmoke *self, s32 file);
void particlesEmit(ShotSmoke *self, s32 count);
void particlesKill(ShotSmoke *self, s32 i);
void particlesSetScale(ShotSmoke *self, fx32 size);
void particlesSetPos(ShotSmoke *self, s32 i, fx32 x, fx32 y, fx32 z);
void particlesSetVelocity(ShotSmoke *self, s32 i, fx16 x, fx16 y, fx16 z);
void particlesSetAnyAngle(ShotSmoke *self, s32 i);
void particlesMove(ShotSmoke *self, s32 i);
void particlesGrow(ShotSmoke *self, s32 i, s32 x);
void particlesFade(ShotSmoke *self, s32 i);

/* @implements main:0202F0D4 ds shotSmokeStart */
void shotSmokeStart(ShotSmoke *self) {
    particlesCreate(self, 0x1BD, 15);
    particlesSetScale(self, 0x99A);
    particlesSetTexture(self, assetGet(0x9EE));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0xA000);
    self->unseenToo = 0;
}

/* @implements main:0202F128 ds shotSmokeUpdate
   when all clouds are used the oldest begins again at the missile */
void shotSmokeUpdate(ShotSmoke *self) {
    self->updateClouds();
    if (self->isOn && (drawBudgetPayObject(&gCameras->player, &self->pos, self->id, 0x7FFFFFFF) > 0x333
                       || !(gFrame & 1))) {
        if (self->max - self->count < 1) {
            if (self->next < self->count)
                self->spawn(self->next);
            self->next = fxWrap(self->next + 1, 0, self->count - 1);
        } else
            particlesEmit(self, 1);
    }
    if (self->count)
        solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0xA000);
    if (!self->isOn && !self->count)
        objectKill(self);
}

/* @implements main:0202F1FC ds shotSmokeOn */
void shotSmokeOn(ShotSmoke *self, fx32 scale) {
    self->scale = scale;
    self->isOn = TRUE;
}

/* @implements main:0202F20C ds shotSmokeOff */
void shotSmokeOff(ShotSmoke *self) {
    self->isOn = FALSE;
}

/* @implements main:0202F214 ds shotSmokeSpawn
   a new cloud at the missile, small and drifting along its heading */
void shotSmokeSpawn(ShotSmoke *self, s32 i) {
    fx32 x, z;
    particlesSetPos(self, i, self->pos.x, self->pos.y, self->pos.z);
    x = FX_MulFunc(0x29, fxSin(self->rot.y));
    z = FX_MulFunc(0x29, fxCos(self->rot.y));
    particlesSetVelocity(self, i, self->baseVelocity.x + x, self->baseVelocity.y, self->baseVelocity.z + z);
    particlesSetAnyAngle(self, i);
    self->size[i] = 0x19A;
    self->life[i] = 15;
    self->growth[i] = 0;
}

/* @implements main:0202F2A0 ds shotSmokeUpdateCloud
   it grows and slows down */
void shotSmokeUpdateCloud(ShotSmoke *self, s32 i) {
    Vec16 *velocity, *cloud;
    particlesMove(self, i);
    particlesGrow(self, i, 0x1400);
    if (self->size[i] > self->scale)
        self->size[i] = self->scale;
    velocity = self->velocity;
    cloud = &velocity[i];
    velocity[i].x = FX_MulFunc(velocity[i].x, 0xF85);
    cloud->z = FX_MulFunc(cloud->z, 0xF85);
    particlesFade(self, i);
    if (self->life[i] == 1) {
        particlesKill(self, i);
        if (self->count)
            self->next = fxWrap(i + 1, 0, self->count - 1);
        else
            self->next = 0;
    }
}

/* @implements main:0202F334 ds shotSmokeDestroy */
void *shotSmokeDestroy(ShotSmoke *self) {
    particlesDestroyBase(self);
    return self;
}

/* @implements main:0202F340 ds shotSmokeDelete */
void *shotSmokeDelete(ShotSmoke *self) {
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
