/* portal.cpp: the way to the space world: stars that fall into a centre. A player who comes near goes in, and a second later
   the level is left. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define SPACE_WORLD 0x7D

struct Portal : Thing {
    virtual void v20();
    virtual void v24();
    virtual void v28();
    virtual void v2C();
    virtual void v30();
    virtual void newParticle(u16 i);            /* +34 */
    virtual void step(u16 i);                   /* +38 */
    u8 pad48[0x48];
    Vec16 *offset;                              /* 90 */
    Vec16 *velocity;                            /* 94 */
    u8 pad98[0xC];
    s16 *size;                                  /* A4 */
    u8 padA8[0x18];
    u8 endless;                                 /* C0 */
    u8 padC1[7];
    u8 entered;                                 /* C8 */
    s32 timer;                                  /* CC */
};

extern "C" {
extern u8 gameState;                           /* the level is entered from another one */
extern s32 gLastLevel;                          /* that level */
extern s32 gameKind;                          /* the adventure */

void particlesDestroyBase(Portal *self);
void particlesUpdate(Portal *self);
void particlesCreate(Portal *self, u32 has, s32 count);
void particlesSetTexture(Portal *self, void *textures);
void particlesSetScale(Portal *self, s32 size);
void particlesSetVelocityIn(Portal *self, u16 i, s16 speed);
void particlesMoveOffset(Portal *self, u16 i);
void racerSetControl(Player *player, s32 control);
void racerGiveToComputer(Player *player, s32 a);
void progressSeeWorld(void *progress, s32 level);
void progressSetLastWorld(void *progress, s32 adventure, s32 level);
void pauseMenuSetEnabled(Thing *thing, BOOL on);
void levelNameSay(s32 level);              /* says its name */

/* @implements ov1:020ED51C ds portalInit */
void portalInit(Portal *self)
{
    particlesCreate(self, 0x96, 0x64);
    particlesSetScale(self, 0x666);
    particlesSetTexture(self, assetGet(0xFEF));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
    self->endless = 1;
    self->entered = 0;
    self->timer = 0;
}

/* @implements ov1:020ED574 ds portalUpdate */
void portalUpdate(Portal *self)
{
    particlesUpdate(self);
    if (!self->entered) {
        if (!gScene->busy && gRacers && vecDistanceSquared(&self->pos, &gRacers->pos) < 0x170A) {
            DRIVER(gRacers)->stop();
            racerGiveToComputer(gRacers, 0);
            racerSetControl(gRacers, 1);
            sceneItemHide(&gRacers->vt2, TRUE);
            soundPlaySimple(0xD1, FX_ONE, 3, 0);
            pauseMenuSetEnabled(objectListFindKind(&gScene->objects, 0xEC), FALSE);
            self->entered = 1;
        }
    } else {
        self->timer++;
        if (self->timer == 0x1E) {
            levelNameSay(SPACE_WORLD);
            progressSetLastWorld(gameProgress, gameKind, SPACE_WORLD);
            progressSeeWorld(gameProgress, SPACE_WORLD);
            gameState = 1;
            gLastLevel = gLevel;
            hubLeaveTo(gScene, SPACE_WORLD, 0);
        }
    }
}

/* @implements ov1:020ED66C ds portalNewStar
   a second's way out, and slowly back from there */
void portalNewStar(Portal *self, u16 i)
{
    particlesSetVelocityIn(self, i, FX_ONE);
    self->offset[i] = self->velocity[i];
    self->velocity[i].x = FX_MulFunc(-0x29, self->velocity[i].x);
    self->velocity[i].y = FX_MulFunc(-0x29, self->velocity[i].y);
    self->velocity[i].z = FX_MulFunc(-0x29, self->velocity[i].z);
    self->size[i] = 0x1000;
}

/* @implements ov1:020ED700 ds portalMoveStar
   one that is small or has gone through the centre starts again */
void portalMoveStar(Portal *self, u16 i)
{
    Vec16 old = self->offset[i];
    self->velocity[i].x = FX_MulFunc(0x10A4, self->velocity[i].x);
    self->velocity[i].y = FX_MulFunc(0x10A4, self->velocity[i].y);
    self->velocity[i].z = FX_MulFunc(0x10A4, self->velocity[i].z);
    particlesMoveOffset(self, i);
    self->size[i] = FX_MulFunc(0xF33, self->size[i]);
    if (self->size[i] < 0x19A || (self->offset[i].x ^ old.x) < 0 || (self->offset[i].y ^ old.y) < 0
        || (self->offset[i].z ^ old.z) < 0)
        self->newParticle(i);
}

/* @implements ov1:020ED7E4 ds portalDestroy */
Portal *portalDestroy(Portal *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov1:020ED7F0 ds portalDelete */
Portal *portalDelete(Portal *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}
}
