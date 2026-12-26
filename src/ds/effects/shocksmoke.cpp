/* shocksmoke.cpp: the grey smoke round a racer who flew into a shock gate: sixteen clouds in fifty frames, which stay
   with the racer. */
#include "ds.h"
#include "particles.h"

struct ShockSmoke : Particles {
    u16 age[16];                                /* C8: of each cloud */
    u16 frames;                                 /* E8 */
    u8 padEA[2];
    s32 cleared;                                /* EC: set to 0 at the start; nothing here reads it */
    void *racer;                                /* F0: 0 where it stands */
};                                              /* F4 */

extern "C" {

void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void particlesSetOffsetIn(Particles *self, s32 i, fx32 radius);        /* anywhere in a ball */
void particlesSetVelocityIn(Particles *self, s32 i, s16 speed);          /* any way */

static inline void particlesSetSize(Particles *self, u32 i, s16 size) { self->size[i] = size; }

static inline u32 randomBelow(Random *r, s64 most)
{
    r->x = (s64) r->mul * (s64) r->x + r->add;
    return (u32) ((s64) (r->x >> 32) * most >> 32);
}

/* @implements main:0205E28C ds shockSmokeStart */
void shockSmokeStart(ShockSmoke *self)
{
    particlesCreate(self, PARTICLE_OFFSET | PARTICLE_VELOCITY | PARTICLE_SIZE | PARTICLE_COLOUR | PARTICLE_DEAD
                          | PARTICLE_LIFE, 16);
    particlesSetScale(self, 0x1000);
    particlesSetTexture(self, assetGet(0x925));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x3000, 0x2000);
    self->cleared = 0;
    self->frames = 0;
    particlesEmit(self, 6);
    self->drawFlags = 1;
    self->racer = NULL;
}

/* @implements main:0205E2F8 ds shockSmokeUpdate
   one more cloud a frame, for four of every eight */
void shockSmokeUpdate(ShockSmoke *self)
{
    self->stepAll();
    self->frames++;
    if (self->frames < 50) {
        if (self->frames & 4)
            particlesEmit(self, 1);
    } else {
        objectKill(self);
    }
}

/* @implements main:0205E334 ds shockSmokeSpawn
   the first ones are larger */
void shockSmokeSpawn(ShockSmoke *self, s32 i)
{
    s16 size;
    u8 grey;

    if (self->frames == 0)
        size = 0xCCD;
    else
        size = 0x800;
    particlesSetSize(self, i, size);
    particlesSetOffsetIn(self, i, 0x4CD);
    self->age[i] = 500;
    self->life[i] = 31;
    particlesSetVelocityIn(self, i, randomBelow(&gRandom, 0x7B));
    grey = randomBelow(&gRandom, 26) + 4;
    self->colour[i] = grey << 10 | (grey << 5 | grey);
    if (self->racer != NULL) {
        fx32 z, y, x;

        placedGetPos(self->racer, &x, &y, &z);
        placedSetPos(self, x, y, z);
    }
}

/* @implements main:0205E418 ds shockSmokeStep */
void shockSmokeStep(ShockSmoke *self, s32 i)
{
    self->age[i]++;
    particlesFade(self, i);
    if (self->life[i] <= 1)
        particlesKill(self, i);
    particlesAddRise(self, i, 1);
    Vec16 *velocity = &self->velocity[i];
    velocity->x = FX_MulFunc(0xFD7, velocity->x);
    velocity->z = FX_MulFunc(0xFD7, velocity->z);
    particlesMoveOffset(self, i);
}

/* @implements main:0205E484 ds shockSmokeDestroy */
ShockSmoke *shockSmokeDestroy(ShockSmoke *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:0205E490 ds shockSmokeDelete */
ShockSmoke *shockSmokeDelete(ShockSmoke *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
