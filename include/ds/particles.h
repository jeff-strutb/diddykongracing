/* particles.h: the swarm of particles, one object that owns many small pictures. */
#ifndef DS_PARTICLES_H
#define DS_PARTICLES_H
#include "actor.h"

/* which lists a swarm keeps */
#define PARTICLE_POS 0x001                      /* a place in the world */
#define PARTICLE_OFFSET 0x002                   /* a place seen from the swarm's own */
#define PARTICLE_VELOCITY 0x004
#define PARTICLE_ANGLE 0x008
#define PARTICLE_SIZE 0x010
#define PARTICLE_COLOUR 0x020
#define PARTICLE_AGE 0x040
#define PARTICLE_DEAD 0x080
#define PARTICLE_LIFE 0x100

struct Particles : Solid {
    virtual void spawn(u16 i);                  /* +34 */
    virtual void step(u16 i);                   /* +38 */
    virtual void stepAll();                     /* +3C */
    virtual void copy(u16 to, u16 from);        /* +40 */
    virtual void draw(void *view);              /* +44 */
    void *textureFile;                          /* 78 */
    s32 textureWord;                            /* 7C: goes with the texture; only wheelTrail copies it */
    s32 texture;                                /* 80 */
    u8 *memory;                                 /* 84: holds all the lists */
    u32 parts;                                  /* 88 */
    Vec *at;                                    /* 8C */
    Vec16 *offset;                              /* 90 */
    Vec16 *velocity;                            /* 94 */
    u16 *angle;                                 /* 98: 65536 to a turn */
    s16 *cosine;                                /* 9C */
    s16 *sine;                                  /* A0 */
    s16 *size;                                  /* A4 */
    u16 *colour;                                /* A8 */
    u16 *age;                                   /* AC */
    u8 *dead;                                   /* B0 */
    u8 *life;                                   /* B4: also how opaque, 31 is full */
    u16 max;                                    /* B8 */
    u16 count;                                  /* BA */
    s16 drawScale;                              /* BC */
    u16 drawColour;                             /* BE */
    u8 plain;                                   /* C0: drawn without turning */
    u8 opaque;                                  /* C1: the life is not used for drawing */
    u8 unseenToo;                               /* C2: new ones come even while nobody sees it */
    u8 padC3;
    u32 drawFlags;                              /* C4: 4 the places are in the world */
};

extern "C" {

void particlesCreate(Particles *self, u32 parts, s32 max);
Particles *particlesDestroyBase(Particles *self);
void particlesSetTexture(Particles *self, void *file);
void particlesEmit(Particles *self, u16 n);
void particlesKill(Particles *self, s32 i);
void particlesSetScale(Particles *self, s16 scale);
void particlesSetColour(Particles *self, u16 colour);
void particlesSetOffset(Particles *self, s32 i, s16 x, s16 y, s16 z);
void particlesSetPos(Particles *self, s32 i, fx32 x, fx32 y, fx32 z);
void particlesSetVelocity(Particles *self, s32 i, s16 x, s16 y, s16 z);
void particlesSetSpread(Particles *self, s32 i, s16 up, s16 wide, s16 loose);
void particlesSetAnyAngle(Particles *self, s32 i);
void particlesSetAngle(Particles *self, s32 i, fx32 angle);
void particlesAddRise(Particles *self, s32 i, s32 add);
void particlesMoveOffset(Particles *self, s32 i);
void particlesMove(Particles *self, s32 i);
void particlesGrow(Particles *self, s32 i, fx32 by);
void particlesFade(Particles *self, s32 i);
void particlesDraw(Particles *self, u8 *view);
void billboardsDrawEach(void *eye, GXDLInfo *list, Vec *centre, s16 scale, u16 colour, void *places, s16 *size, s16 *sine,
                   s16 *cosine, u8 *life, u16 *colours, u16 count, u32 flags, Texture *texture);
void billboardsDraw(void *eye, GXDLInfo *list, Vec *centre, s16 scale, u16 colour, Vec16 *places, s16 *size, u16 count,
                   u32 flags, Texture *texture);

}

/* TRUE in one case of n */
static inline bool particlesOneIn(u32 n)
{
    return actorRand(n) == 0;
}

/* the swarms that never have too many: when it is full, the particle whose turn it is begins anew */
static inline void particlesRenew(Particles *self, u16 *next)
{
    if (*next < self->count)
        self->spawn(*next);
    *next = fxWrap(*next + 1, 0, self->count - 1);
}

static inline s32 particlesRoom(Particles *self)
{
    s32 count = self->count;
    return self->max - count;
}

/* ... and after the end of one the next is the one behind it */
static inline void particlesTurnAfter(Particles *self, u16 *next, u16 i)
{
    if (self->count)
        *next = fxWrap(i + 1, 0, self->count - 1);
    else
        *next = 0;
}

/* the speed along the ground gets less */
static inline void particlesSlow(Particles *self, u16 i, fx32 by)
{
    Vec16 *list = self->velocity;
    Vec16 *v = &list[i];
    list[i].x = FX_MulFunc(list[i].x, by);
    v->z = FX_MulFunc(v->z, by);
}

#endif
