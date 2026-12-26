/* treefall.cpp: what falls out of a tree when somebody runs into it: nuts that bounce, leaves that sway, or snow.
   Three emitters of one kind; a fourth of them is empty. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

struct TreeFall : Emitter {
    fx32 height;                                /* C8: they begin so high */
    s16 gravity;                                /* CC */
    u16 every;                                  /* CE: frames from one to the next */
    u16 wait;                                   /* D0 */
    u16 life;                                   /* D2: frames until all is over */
};

struct TreeLeaves : TreeFall {
    u16 phase[8];                               /* D4 */
    fx32 sway[8];                               /* E4 */
    s16 middle[8];                              /* 104 */
};

s32 treeFallSetCount(TreeFall *self, s32 count);
void treeFallEmit(TreeFall *self);

/* @implements main:02027F1C ds treeFallSetUp */
void treeFallSetUp(TreeFall *self)
{
    particlesAlloc(self, EMIT_OFFSET | EMIT_SPEED | EMIT_DEAD);
    self->wait = 0;
    self->life = 200;
    self->plain = 0;
    solidObjectSetBox(self, &self->pos, 0x3000, 0x5000, 0x3000);
}

/* @implements main:02027F58 ds treeFallSetCount
   fewer when far; none at all and it is removed */
s32 treeFallSetCount(TreeFall *self, s32 count)
{
    s32 allowed = FX_MulFunc(count, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF));
    if (allowed == 0)
        objectKill(self);
    particlesSetMax(self, allowed);
    return allowed;
}

/* @implements main:02027F98 ds treeFallUpdate */
void treeFallUpdate(TreeFall *self)
{
    self->moveAll();
    treeFallEmit(self);
    if (self->life == 0) {
        objectKill(self);
        return;
    }
    self->life--;
}

/* @implements main:02027FC8 ds treeFallEmit */
void treeFallEmit(TreeFall *self)
{
    if (self->wait == 0) {
        particlesEmit(self, 1);
        self->wait = self->every;
    } else {
        self->wait--;
    }
}

/* @implements main:02027FF4 ds treeFallSpawn */
void treeFallSpawn(TreeFall *self, u16 i)
{
    u32 x = objectRandom(0x1000);
    u32 z = objectRandom(0x1000);

    particlesSetOffset(self, i, x - 0x800, self->height, z - 0x800);
    particlesSetVelocity(self, i, 0, 0, 0);
}

/* @implements main:02028074 ds treeNutsStart */
void treeNutsStart(TreeFall *self)
{
    if (treeFallSetCount(self, 3)) {
        particlesSetScale(self, 0x666);
        particlesSetTexture(self, assetGet(0x8DB));
        treeFallSetUp(self);
        self->height = 0x3000;
        self->gravity = -0x29;
        self->every = 4;
    }
}

/* @implements main:020280C4 ds treeNutsMove
   a nut bounces up again with half its speed until it is slow */
void treeNutsMove(TreeFall *self, u16 i)
{
    particlesAddRise(self, i, self->gravity);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < 0x266) {
        self->offset[i].y = 0x266;
        if (self->speed[i].y > -0x19A) {
            self->offset[i].y = 0x266;
            self->speed[i].y = 0;
        } else {
            self->speed[i].y = -(self->speed[i].y >> 1);
        }
    }
}

/* @implements main:02028128 ds treeLeavesStart
   the game sets up seven of the eight */
void treeLeavesStart(TreeLeaves *self)
{
    s32 i;

    if (treeFallSetCount(self, 8)) {
        particlesSetScale(self, 0x800);
        particlesSetTexture(self, assetGet(0x8DC));
        for (i = 0; i < 7; i++) {
            self->sway[i] = objectRandom(0x19A);
            self->phase[i] = objectRandom(0xFFFF);
        }
        treeFallSetUp(self);
        self->height = 0x2800;
        self->gravity = -4;
        self->every = 4;
    }
}

/* @implements main:020281FC ds treeLeavesSpawn */
void treeLeavesSpawn(TreeLeaves *self, u16 i)
{
    u32 x = objectRandom(0x2000);
    u32 z = objectRandom(0x2000);

    particlesSetOffset(self, i, x - 0x1000, self->height, z - 0x1000);
    self->middle[i] = self->offset[i].x;
    particlesSetVelocity(self, i, 0, 0, 0);
}

/* @implements main:02028294 ds treeLeavesMove
   to and fro about its middle, and at rest on the ground */
void treeLeavesMove(TreeLeaves *self, u16 i)
{
    self->phase[i] += objectRandom(0x800);
    self->offset[i].x = self->middle[i] + (FX_SinIdx(self->phase[i]) * self->sway[i] >> 12);
    particlesAddRise(self, i, self->gravity);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < 0) {
        self->offset[i].y = 0;
        self->speed[i].x = 0;
        self->speed[i].y = 0;
        self->speed[i].z = 0;
    }
}

/* @implements main:02028344 ds treeSnowStart */
void treeSnowStart(TreeFall *self)
{
    if (treeFallSetCount(self, 7)) {
        particlesSetScale(self, 0x800);
        particlesSetTexture(self, assetGet(0x8DD));
        treeFallSetUp(self);
        self->height = 0x2800;
        self->gravity = -0x14;
        self->every = 3;
    }
}

/* @implements main:02028390 ds treeSnowSpawn */
void treeSnowSpawn(TreeFall *self, u16 i)
{
    u32 x = objectRandom(0x1000);
    u32 z = objectRandom(0x1000);
    s32 speedX, speedZ;

    particlesSetOffset(self, i, x - 0x800, self->height, z - 0x800);
    speedX = objectRandom(0xF6);
    speedZ = objectRandom(0xF6);
    particlesSetVelocity(self, i, speedX - 0x7B, 0, speedZ - 0x7B);
}

/* @implements main:0202846C ds treeSnowMove */
void treeSnowMove(TreeFall *self, u16 i)
{
    particlesAddRise(self, i, self->gravity);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < 0) {
        self->offset[i].y = 0;
        self->speed[i].x = 0;
        self->speed[i].y = 0;
        self->speed[i].z = 0;
    }
}

/* @implements main:020284B8 ds treeNothingStart */
void treeNothingStart(TreeFall *self)
{
}

/* @implements main:020284BC ds treeNothingMove */
void treeNothingMove(TreeFall *self, u16 i)
{
}

/* @implements main:020284C0 ds treeFallDestroy */
TreeFall *treeFallDestroy(TreeFall *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:020284CC ds treeFallDelete */
TreeFall *treeFallDelete(TreeFall *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020284E0 ds treeNutsDestroy */
TreeFall *treeNutsDestroy(TreeFall *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:020284EC ds treeNutsDelete */
TreeFall *treeNutsDelete(TreeFall *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02028500 ds treeLeavesDestroy */
TreeLeaves *treeLeavesDestroy(TreeLeaves *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:0202850C ds treeLeavesDelete */
TreeLeaves *treeLeavesDelete(TreeLeaves *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02028520 ds treeSnowDestroy */
TreeFall *treeSnowDestroy(TreeFall *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:0202852C ds treeSnowDelete */
TreeFall *treeSnowDelete(TreeFall *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02028540 ds treeNothingDestroy */
TreeFall *treeNothingDestroy(TreeFall *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:0202854C ds treeNothingDelete */
TreeFall *treeNothingDelete(TreeFall *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
