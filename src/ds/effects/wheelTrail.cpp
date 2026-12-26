/* wheelTrail.cpp: what the two rear wheels of a car throw up: dark smoke in short bursts, or flames when it is hot. The
   car sets the places of the wheels and its speed. */
#include "particles.h"

struct WheelTrail : Particles {
    u16 ticks;                                  /* C8: of the burst */
    _Bool on;                                   /* CA: the car moves */
    u8 padCB;
    Vec left, right;                            /* CC, D8 */
    Vec velocity0;                              /* E4: the car's */
    s32 hotWord, hotTexture;                     /* F0 */
    s32 smokeWord, smokeTexture;                 /* F8 */
    _Bool hot;                                  /* 100 */

    void wheelTrailWait();
    void wheelTrailBurst();
};

/* The states it is put into or compared with, one constant for each place that names one. */
typedef void (WheelTrail::*WheelTrailState)();
static inline WheelTrailState wheelTrailGetState(WheelTrail *self) { return (WheelTrailState) self->state; }
extern const WheelTrailState wheelTrailBurntWait, wheelTrailChanceBurst, wheelTrailIsBursting, wheelTrailStartWait;
const WheelTrailState wheelTrailIsBursting = &WheelTrail::wheelTrailBurst;
const WheelTrailState wheelTrailChanceBurst = &WheelTrail::wheelTrailBurst;
const WheelTrailState wheelTrailBurntWait = &WheelTrail::wheelTrailWait;
const WheelTrailState wheelTrailStartWait = &WheelTrail::wheelTrailWait;

extern "C" {

/* @implements main:020225F8 ds wheelTrailStart */
void wheelTrailStart(WheelTrail *self)
{
    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_ANGLE | PARTICLE_SIZE | PARTICLE_DEAD
                    | PARTICLE_LIFE, 12);
    particlesSetScale(self, 0x266);
    self->hot = 0;
    particlesSetTexture(self, assetGet(0xFEB));
    self->hotWord = self->textureWord;
    self->hotTexture = self->texture;
    particlesSetTexture(self, assetGet(0x9EE));
    self->smokeWord = self->textureWord;
    self->smokeTexture = self->texture;
    solidObjectSetBox(self, &self->pos, FX_ONE, FX_ONE, FX_ONE);
    self->left.x = 0;
    self->left.y = 0;
    self->left.z = 0;
    self->right.x = 0;
    self->right.y = 0;
    self->right.z = 0;
    particlesSetColour(self, 0x2108);
    self->on = 1;
    self->unseenToo = 0;
    objectSetState(self, (ActorState) wheelTrailStartWait);
}

/* @implements main:020226D0 ds wheelTrailUpdate
   a burst begins by chance, in one frame of fifteen; a hot one is not begun again while it lasts */
void wheelTrailUpdate(WheelTrail *self)
{
    (self->*self->state)();
    if ((self->on && particlesOneIn(15))
        || (self->hot && particlesOneIn(15) && wheelTrailGetState(self) != wheelTrailIsBursting))
        objectSetState(self, (ActorState) wheelTrailChanceBurst);
    solidObjectSetBox(self, &self->left, 0x3000, 0x3000, 0x3000);
}

/* @implements main:020227E4 ds wheelTrailSetHot
   from smoke to flames, or back; then what is in the air is taken away */
void wheelTrailSetHot(WheelTrail *self, bool hot)
{
    if (self->hot != hot) {
        self->hot = hot;
        if (self->hot) {
            self->textureWord = self->hotWord;
            self->texture = self->hotTexture;
            particlesSetColour(self, 0x7FFF);
            self->opaque = 1;
        } else {
            s32 i;
            for (i = 0; i < self->count; i++)
                particlesKill(self, (u16) i);
            self->textureWord = self->smokeWord;
            self->texture = self->smokeTexture;
            particlesSetColour(self, 0x2108);
            self->opaque = 0;
        }
    }
}

/* @implements main:02022868 ds wheelTrailWait
   state */
void wheelTrailWait(WheelTrail *self)
{
    self->stepAll();
}

/* @implements main:02022874 ds wheelTrailBurst
   state: smoke for five frames, flames for fifteen, though those only begin with one pair */
void wheelTrailBurst(WheelTrail *self)
{
    BOOL emit = FALSE;

    if (objectIsNewState(self)) {
        self->ticks = 0;
        if (self->hot)
            emit = TRUE;
    }
    self->stepAll();
    self->ticks++;
    if (!self->hot && (self->ticks & 1))
        emit = TRUE;
    if (self->max - self->count > 0 && emit) {
        if (actorRand(0x1000) <= drawBudgetPayObject(&gCameras->detail, &self->left, self->id, 0x7FFFFFFF))
            particlesEmit(self, 2);
    }
    if ((!self->hot && self->ticks > 5) || (self->hot && self->ticks > 15))
        objectSetState(self, (ActorState) wheelTrailBurntWait);
}

/* @implements main:02022958 ds wheelTrailSpawn */
void wheelTrailSpawn(WheelTrail *self, u16 i)
{
    fx32 x, z;

    if (!(i & 1))
        particlesSetPos(self, i, self->left.x, self->left.y, self->left.z);
    else
        particlesSetPos(self, i, self->right.x, self->right.y, self->right.z);
    x = FX_MulFunc(0x3D, fxSin(self->rot.y));
    z = FX_MulFunc(0x3D, fxCos(self->rot.y));
    particlesSetVelocity(self, i, self->velocity0.x + x, self->velocity0.y, self->velocity0.z + z);
    self->life[i] = 31;
    particlesSetAnyAngle(self, i);
    self->size[i] = 0x800;
}

/* @implements main:02022A04 ds wheelTrailStep */
void wheelTrailStep(WheelTrail *self, u16 i)
{
    s32 max;

    particlesAddRise(self, i, 0);
    particlesMove(self, i);
    if (!self->hot)
        particlesSetAngle(self, i, (i << 11) + 0x1000 + (self->angle[i] << 4));
    max = 0x199A;
    if (self->hot)
        max = 0x1333;
    particlesGrow(self, i, 0x10CD);
    if (self->size[i] > max)
        self->size[i] = max;
    particlesSlow(self, i, 0xF5C);
    particlesFade(self, i);
    if (self->life[i] == 1)
        particlesKill(self, i);
}

/* @implements main:02022ABC ds wheelTrailDestroy */
WheelTrail *wheelTrailDestroy(WheelTrail *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02022AC8 ds wheelTrailDelete */
WheelTrail *wheelTrailDelete(WheelTrail *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
