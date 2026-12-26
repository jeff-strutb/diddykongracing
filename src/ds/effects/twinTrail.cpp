/* twinTrail.cpp: the trail that two points of a racer or a boss leave behind them, by turns. Their owner sets the points
   and the speed, and asks for new particles. */
#include "particles.h"

struct TwinTrail : Particles {
    s32 fC8;
    Vec left, right;                            /* CC, D8 */
    Vec velocity0;                              /* E4: the owner's */
    u16 next;                                   /* F0: the particle whose turn it is */
    u16 newColour;                              /* F2 */
    s16 maxSize, newSize;                       /* F4, F6 */
    u8 leftOnly;                                /* F8 */
    u8 fast;                                    /* F9: fades twice as fast */
    u8 newLife;                                 /* FA */
};

extern "C" {

/* @implements main:0202226C ds twinTrailStart */
void twinTrailStart(TwinTrail *self)
{
    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_ANGLE | PARTICLE_SIZE | PARTICLE_COLOUR
                    | PARTICLE_DEAD | PARTICLE_LIFE, 12);
    particlesSetScale(self, FX_ONE);
    particlesSetTexture(self, assetGet(0x9EE));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
    self->leftOnly = 0;
    self->newLife = 31;
    self->fast = 0;
    self->newColour = 0x7FFF;
    self->left.x = 0;
    self->left.y = 0;
    self->left.z = 0;
    self->right.x = 0;
    self->right.y = 0;
    self->right.z = 0;
    self->maxSize = 0x1666;
    self->newSize = 0x19A;
    self->unseenToo = 0;
}

/* @implements main:02022314 ds twinTrailUpdate */
void twinTrailUpdate(TwinTrail *self)
{
    self->stepAll();
    solidObjectSetBox(self, &self->left, 0x3000, 0x2000, 0x3000);
}

/* @implements main:02022338 ds twinTrailEmit
   one particle for each point, less often from far away. The new places are for the next ones too. */
void twinTrailEmit(TwinTrail *self, u16 colour, s16 size, s16 maxSize, u8 life)
{
    if (actorRand(0x800) <= drawBudgetPayObject(&gCameras->detail, &self->left, self->id, 0x7FFFFFFF)) {
        self->newColour = colour;
        self->maxSize = maxSize;
        self->newSize = size;
        self->newLife = life;
        if (particlesRoom(self) < 2) {
            particlesRenew(self, &self->next);
            particlesRenew(self, &self->next);
        }
        if (self->leftOnly)
            particlesEmit(self, 1);
        else
            particlesEmit(self, 2);
    }
}

/* @implements main:0202243C ds twinTrailSpawn */
void twinTrailSpawn(TwinTrail *self, u16 i)
{
    fx32 sine, cosine, x, z;

    if (!(i & 1) || self->leftOnly)
        particlesSetPos(self, i, self->left.x, self->left.y - 0x19A, self->left.z);
    else
        particlesSetPos(self, i, self->right.x, self->right.y - 0x19A, self->right.z);
    cosine = fxSinCos(self->rot.y, &sine);
    x = FX_MulFunc(0x29, sine);
    z = FX_MulFunc(0x29, cosine);
    particlesSetVelocity(self, i, self->velocity0.x + x, self->velocity0.y, self->velocity0.z + z);
    self->life[i] = self->newLife;
    particlesSetAnyAngle(self, i);
    self->size[i] = self->newSize;
    self->colour[i] = self->newColour;
}

/* @implements main:02022514 ds twinTrailStep
   each turns with a speed of its own */
void twinTrailStep(TwinTrail *self, u16 i)
{
    particlesMove(self, i);
    particlesSetAngle(self, i, (i << 11) + 0x800 + (self->angle[i] << 4));
    particlesGrow(self, i, 0x14CD);
    if (self->size[i] > self->maxSize)
        self->size[i] = self->maxSize;
    particlesSlow(self, i, 0xF85);
    particlesFade(self, i);
    if (self->fast)
        particlesFade(self, i);
    if (self->life[i] == 1) {
        particlesKill(self, i);
        particlesTurnAfter(self, &self->next, i);
    }
}

/* @implements main:020225D8 ds twinTrailDestroy */
TwinTrail *twinTrailDestroy(TwinTrail *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:020225E4 ds twinTrailDelete */
TwinTrail *twinTrailDelete(TwinTrail *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
