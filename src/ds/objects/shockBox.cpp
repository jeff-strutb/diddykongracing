/* shockBox.cpp: a zone of the course that is not seen but heard: an airplane that comes into it is hurt, the picture
   shakes and the screen fades in again. */
#include "ds.h"
#include "racecontrol.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "tapobject.h"

struct ShockBox : VisibleObject {
    u8 pad078[0x10C];
    ObjectBody body;                            /* 184 */
    u8 pad1C8[4];
    s32 sound;                                  /* 1CC */
    s32 time;                                   /* 1D0: since the last shock; it is louder for 15 frames */
};

typedef struct { u8 pad00[0x14]; fx32 height, radius; } ShockSetup;
typedef struct { u8 pad00[0x20]; ObjectBody *other; } ShockContact;
typedef struct { u8 pad00[0x1E]; u16 fade; } ShockScene;                                /* its speed */

extern Racer *gRacers[8];
extern s32 gVehicle;                          /* the vehicle: 0 car, 1 hovercraft, 2 plane */
extern ShockScene *gScene;

extern void objectSetBody2(void *self, ObjectBody *body, s32 kind, fx32 radius, fx32 height);
extern void colliderPlace(ObjectBody *body, const Vec *pos);
extern void rumbleStartHard(fx32 strength, s32 a);                /* the picture shakes */
extern void hoverTurnAround(Racer *racer);
extern void gameSceneFadeInMain(ShockScene *scene, s32 white);

static inline void shockSceneFlash(ShockScene *scene)
{
    scene->fade = 0x10E;
    gameSceneFadeInMain(scene, 1);
}

/* @implements ov3:020EEFA0 ds shockBoxStart */
void shockBoxStart(ShockBox *self)
{
    self->sound = 0;
    self->time = 15;
    objectSetBody2(self, &self->body, 0xB, ((ShockSetup *) self->setup)->radius, ((ShockSetup *) self->setup)->height);
    colliderSetKind(&self->body, 7);
    BODY_FLAGS(&self->body) &= ~2;
    colliderPlace(&self->body, &self->pos);
    colliderListAdd(gColliders, &self->body);
}

/* @implements ov3:020EF000 ds shockBoxUpdateSound */
void shockBoxUpdateSound(ShockBox *self)
{
    s32 volume;

    self->time++;
    volume = soundGetVolumeAt(self->time < 15 ? 0x1000 : 0x666, &self->pos, &gCameras->camera->pos, 0xE1000, 0x12);
    if (volume > 0x143) {
        if (!self->sound)
            self->sound = soundPlaySimple(0x46, volume, 2, 0);
        else
            soundSetVolume(self->sound, volume);
    } else if (soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements ov3:020EF090 ds shockBoxHit */
void shockBoxHit(ShockBox *self, ShockContact *contact)
{
    if (contact->other->kind == 7 && gVehicle == 2) {
        Racer *racer = gRacers[playersGetLocal()];

        if (racer->hurtWait <= 0 && !racer->inChute) {
            racer->hits |= 0x40;
            hoverTurnAround(racer);
            rumbleStartHard(0x19A, 1);
            shockSceneFlash(gScene);
            if (self->sound)
                self->time = 0;
        }
    }
}

/* @implements ov3:020EF110 ds shockBoxUpdate */
void shockBoxUpdate(ShockBox *self)
{
    shockBoxUpdateSound(self);
}

/* @implements ov3:020EF118 ds shockBoxDraw */
void shockBoxDraw(ShockBox *self, void *view)
{
}

/* @implements ov3:020EF11C ds shockBoxDestroy */
ShockBox *shockBoxDestroy(ShockBox *self)
{
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov3:020EF128 ds shockBoxDelete */
ShockBox *shockBoxDelete(ShockBox *self)
{
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EF13C ds shockBoxDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void shockBoxDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =shockBoxDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
