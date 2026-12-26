/* shotinit.cpp: how a shot is made and taken away again, and the sound of its flight. The rest is in shot.cpp. */
#include "ds.h"
#include "courseobject.h"

extern "C" {

struct ShotBody : CourseObject {
    CourseObject *shooter;                      /* 078 */
    Collider collider;                          /* 07C */
    void *smoke;                                /* 0C0 */
    void *material;                             /* 0C4 */
    Model model;                                /* 0C8 */
    Mtx43 mtx;                                  /* 0EC */
    s32 owner;                                  /* 11C */
    Vec way;                                    /* 120 */
    fx32 speed;                                 /* 12C */
    u16 age;                                    /* 130 */
    u32 life;                                   /* 134: frames */
    _Bool followsGround;                        /* 138 */
    _Bool hitsWalls;                            /* 139 */
    _Bool hitsOwner;                            /* 13A */
    _Bool isOurs;                               /* 13B */
    u32 hitFlags;                               /* 13C */
    s32 sound;                                  /* 140 */
};

extern u8 vtShot[], vtShotPart[], vtShotPart2[], vtShotPart3[];

extern void *solidObjectInit(void *self);
extern void racerRefClear(CourseObject **owner);                /* nobody */
extern void colliderInit(Collider *self);
extern s32 soundPlayAt(s16 sound, s32 volume, s32 a, const Vec *pos, s32 loop);

void shotStopSound(ShotBody *self);

/* @implements main:0202E818 ds shotInit
   lives for 300 frames and makes the racer it hits roll over */
ShotBody *shotInit(ShotBody *self)
{
    solidObjectInit(self);
    racerRefClear(&self->shooter);
    *(void **) self = vtShotPart2;
    self->vtDrawable = vtShotPart3;
    colliderInit(&self->collider);
    *(void **) &self->collider = vtShot;
    self->collider.one = 1;
    *(void **) &self->collider = vtShotPart;
    self->age = 0;
    self->speed = 0;
    self->smoke = NULL;
    self->followsGround = TRUE;
    self->owner = 0;
    self->life = 300;
    self->hitsWalls = TRUE;
    self->sound = 0;
    self->hitsOwner = FALSE;
    self->hitFlags = 4;
    self->way.x = 0;
    self->way.y = 0;
    self->way.z = 0;
    return self;
}

/* @implements main:0202E8AC ds shotDestroy */
ShotBody *shotDestroy(ShotBody *self)
{
    *(void **) self = vtShotPart2;
    self->vtDrawable = vtShotPart3;
    modelDestroy(&self->model);
    shotStopSound(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202E8D8 ds shotDelete */
ShotBody *shotDelete(ShotBody *self)
{
    *(void **) self = vtShotPart2;
    self->vtDrawable = vtShotPart3;
    modelDestroy(&self->model);
    shotStopSound(self);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202E90C ds shotDestroyBase */
ShotBody *shotDestroyBase(ShotBody *self)
{
    *(void **) self = vtShotPart2;
    self->vtDrawable = vtShotPart3;
    modelDestroy(&self->model);
    shotStopSound(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202E938 ds shotStartSound */
void shotStartSound(ShotBody *self)
{
    if (!self->sound)
        self->sound = soundPlayAt(0x18, 0xC00, 2, &self->pos, 10);
}

/* @implements main:0202E964 ds shotStopSound */
void shotStopSound(ShotBody *self)
{
    soundStop(self->sound);
    self->sound = 0;
}

}
