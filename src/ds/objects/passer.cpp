/* passer.cpp: a thing that rushes past once each time it is triggered: from its own place to another of the level, with a
   sound that comes from one side, falls in pitch and goes off to the other. */
#include "actor.h"

#define SPOT_PASSER_END 0x0C                    /* the kind of the record that holds the other place */
#define PASSER_SPEED 0x29
#define PASSER_RESTS 0x8000                     /* the time until it can be triggered again */

typedef struct { u8 pad00[8]; Vec pos; s32 id; } LevelSpot;

struct Passer : Solid {
    ActorModel model;                           /* 78 */
    u8 pad9C[0xB8];
    Mtx43 matrix;                               /* 154 */
    u8 runs;                                    /* 184 */
    fx32 time;                                  /* 188: one for the whole way */
    Vec to, from;                               /* 18C, 198 */
    s32 sound;                                  /* 1A4 */
};

extern "C" {

extern u8 vtPasser[], vtPasserPart[];

LevelSpot *spawnerFindFirst(void *spots, s32 kind);        /* the first of that kind, the next one */
LevelSpot *spawnerFindNext(void *spots);
void soundSetPan(s32 sound, u16 pan);
void soundSetPitch(s32 sound, s32 pitch);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
void modelObjectDraw(void);

/* @implements ov0:020E81E0 ds passerStart
   the record: 18 its heading, 1C the number of the other place */
void passerStart(Passer *self)
{
    modelLoad(&self->model, 0x3B8);
    solidObjectSetBox(self, &self->pos, 0xA000, 0x4000, 0xA000);
    s32 id = self->setup[7];
    LevelSpot *spot;
    for (spot = spawnerFindFirst(gSetups, SPOT_PASSER_END); spot; spot = spawnerFindNext(gSetups))
        if (spot->id == id)
            break;
    self->to.x = spot->pos.x;
    self->to.y = spot->pos.y;
    self->to.z = spot->pos.z;
    self->from.x = self->pos.x;
    self->from.y = self->pos.y;
    self->from.z = self->pos.z;
    self->rot.y = self->setup[6];
    self->runs = 0;
    self->sound = 0;
}

/* @implements ov0:020E8270 ds passerUpdate */
void passerUpdate(Passer *self)
{
    if (self->runs) {
        self->time += PASSER_SPEED;
        fx32 t = self->time > 0x1000 ? 0x1000 : self->time;
        if (self->time > PASSER_RESTS) {
            self->time = 0;
            self->runs = 0;
        } else if (self->time > 0x1000) {
            soundStop(self->sound);
            self->sound = 0;
        } else {
            s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 2500 << 12, 2);
            if (self->time < 0x333)
                volume = FX_MulFunc(FX_MulFunc(self->time, 0x5000), volume);
            else if (self->time > 0xCCD)
                volume = FX_MulFunc(FX_MulFunc(0x1000 - self->time, 0x5000), volume);
            fx32 pan = FX_MulFunc(self->time, 120 << 12);
            s32 pitch = FX_MulFunc((0x800 - self->time) * 2, 0x500);
            soundSetPan(self->sound, 124 - (u16) (pan >> 12));
            soundSetPitch(self->sound, pitch);
            soundSetVolume(self->sound, volume);
        }
        vecLerp(&self->from, &self->to, &self->pos, t);
    }
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0xA000, 0x4000, 0xA000);
}

/* @implements ov0:020E83B8 ds passerTrigger */
void passerTrigger(Passer *self)
{
    if (!self->runs) {
        self->runs = 1;
        s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 2500 << 12, 2);
        if (!self->sound)
            self->sound = soundPlay(0x41, volume, 2, 0x500, 60, 0x1000, 0, 0);
    }
}

/* @implements ov0:020E8420 ds passerDestroy */
Passer *passerDestroy(Passer *self)
{
    *(void **) self = vtPasser;
    self->vtDrawn = vtPasserPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E8448 ds passerDelete */
Passer *passerDelete(Passer *self)
{
    *(void **) self = vtPasser;
    self->vtDrawn = vtPasserPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E8474 ds modelledPartDrawOn
   from the part at 0x48 to the whole: the compiler's step, for this one and the whales */
asm void modelledPartDrawOn(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =modelObjectDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
