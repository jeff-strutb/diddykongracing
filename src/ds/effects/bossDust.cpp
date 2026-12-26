/* bossDust.cpp: the dust under the feet or wheels of a boss, in three kinds. It grows with the speed that its owner
   gives, and takes the light of the ground. */
#include "particles.h"

struct BossDust : Particles {
    s32 dustKind;                               /* C8: 1 to 3 */
    Vec left, right;                            /* CC, D8: from the swarm's own place */
    u16 next;                                   /* E4: the particle whose turn it is */
    s16 speed;                                  /* E6 */
    s16 fastSize, slowSize;                     /* E8, EA */
    s16 wantedSize;                             /* EC */
    u8 padEE[2];
    fx32 far;                                   /* F0: none beyond this */
    u8 leftOnly;                                /* F4 */
};

extern "C" {

/* @implements main:02023760 ds bossDustSetMax */
void bossDustSetMax(BossDust *self, u16 max)
{
    particlesCreate(self, PARTICLE_OFFSET | PARTICLE_VELOCITY | PARTICLE_DEAD | PARTICLE_LIFE, max);
}

/* @implements main:02023770 ds bossDustStart */
void bossDustStart(BossDust *self)
{
    particlesCreate(self, PARTICLE_OFFSET | PARTICLE_VELOCITY | PARTICLE_DEAD | PARTICLE_LIFE, 8);
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
    self->left.x = 0;
    self->left.y = 0;
    self->left.z = 0;
    self->right.x = 0;
    self->right.y = 0;
    self->right.z = 0;
    self->far = 0x24000;
    self->unseenToo = 0;
}

/* @implements main:020237D0 ds bossDustSetKind */
void bossDustSetKind(BossDust *self, s32 kind)
{
    s32 file;

    self->dustKind = kind;
    file = -1;
    switch (kind) {
    case 1:
        self->slowSize = 0x3D7;
        file = 0xBD9;
        self->fastSize = 0x51F;
        break;
    case 2:
        self->drawColour = 0x4B9D;
        self->slowSize = 0x333;
        file = 0x9EE;
        self->fastSize = 0x800;
        break;
    case 3:
        self->drawColour = 0x7F9A;
        self->slowSize = 0x266;
        file = 0xC39;
        self->fastSize = 0x400;
        break;
    }
    particlesSetScale(self, self->slowSize);
    self->wantedSize = self->slowSize;
    particlesSetTexture(self, assetGet(file));
}

/* @draft main:02023880 ds bossDustSetLight
   its own colour in this light */
void bossDustSetLight(BossDust *self, fx32 light)
{
    s32 red, green, blue;

    switch (self->dustKind) {
    case 1:
        green = 31;
        red = green;
        blue = red;
        break;
    case 2:
        red = 29;
        green = 28;
        blue = 18;
        break;
    case 3:
        red = 26;
        green = 28;
        blue = 31;
        break;
    default:
        green = 31;
        red = green;
        blue = red;
        break;
    }
    self->drawColour = FX_MulFunc(red, light) | FX_MulFunc(green, light) << 5 | FX_MulFunc(blue, light) << 10;
}

/* @implements main:020238E8 ds bossDustUpdate */
void bossDustUpdate(BossDust *self)
{
    self->stepAll();
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
    if (self->count != 0) {
        if (self->drawScale != self->wantedSize)
            self->drawScale = fxStep(self->drawScale, self->wantedSize, 0x52);
    } else {
        self->wantedSize = self->slowSize;
        particlesSetScale(self, self->slowSize);
    }
}

/* @implements main:02023944 ds bossDustEmit */
void bossDustEmit(BossDust *self, s16 speed, BOOL fast)
{
    self->speed = speed;
    if (fast)
        self->wantedSize = FX_MulFunc(self->fastSize, speed + 0x333);
    else
        self->wantedSize = FX_MulFunc(self->slowSize, speed + 0x333);
    if (actorRand(0x1000) <= drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, self->far)) {
        if (particlesRoom(self) < 2) {
            particlesRenew(self, &self->next);
            particlesRenew(self, &self->next);
        }
        particlesEmit(self, self->leftOnly ? 1 : 2);
    }
}

/* @implements main:02023A48 ds bossDustSpawn
   a little behind the point and to the side, and up */
void bossDustSpawn(BossDust *self, u16 i)
{
    fx32 sine, cosine;
    s16 x, z;
    fx32 vx, vy, vz;

    if (!(i & 1) || self->leftOnly)
        particlesSetOffset(self, i, self->left.x, self->left.y - 0x266, self->left.z);
    else
        particlesSetOffset(self, i, self->right.x, self->right.y - 0x266, self->right.z);
    cosine = fxSinCos(self->rot.y, &sine);
    x = FX_MulFunc(0xCD, sine);
    z = FX_MulFunc(0xCD, cosine);
    self->offset[i].x += (x >> 1) + (actorRand(0x333) - 0x199);
    self->offset[i].z += (z >> 1) + (actorRand(0x333) - 0x199);
    particlesSetSpread(self, i, 0x3D, 0x29, 0x19);
    self->life[i] = 31;
    vx = FX_MulFunc(self->speed, x + self->velocity[i].x);
    vy = FX_MulFunc(self->speed, self->velocity[i].y);
    vz = FX_MulFunc(self->speed, z + self->velocity[i].z);
    particlesSetVelocity(self, i, vx, vy, vz);
}

/* @implements main:02023BF0 ds bossDustStep */
void bossDustStep(BossDust *self, u16 i)
{
    particlesMoveOffset(self, i);
    particlesFade(self, i);
    if (self->life[i] <= 1)
        particlesKill(self, i);
}

/* @implements main:02023C18 ds bossDustDestroy */
BossDust *bossDustDestroy(BossDust *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02023C24 ds bossDustDelete */
BossDust *bossDustDelete(BossDust *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
