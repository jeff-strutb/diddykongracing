/* trophystatue.cpp: the statue that is put together from four parts, one for each of four trophies in the saved progress.
   When it is whole for the first time and the player comes near, the game goes to level 0x9C. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define STATUE_NEAR 0x10000                     /* the square of the distance */
#define STATUE_LEVEL 0x9C

struct TrophyStatue : BigThing {
    u8 waiting;                                 /* 30C: whole, and the player has not been told yet */
};

extern "C" {
extern u8 vtTrophyStatue[];
extern u8 vtTrophyStatuePart[];
void gameSave(void);

/* @implements ov1:020EB680 ds trophyStatueInit */
void trophyStatueInit(TrophyStatue *self)
{
    u32 parts = 0;
    s32 asset;

    self->order = 3;
    if (progressWorldIs(gameProgress, 8))
        parts++;
    if (progressWorldIs(gameProgress, 0x800))
        parts++;
    if (progressWorldIs(gameProgress, 0x80))
        parts++;
    if (progressWorldIs(gameProgress, 0x8000))
        parts++;
    switch (parts) {
    case 0:
        asset = 0x717;
        break;
    case 1:
        asset = 0x719;
        break;
    case 2:
        asset = 0x71A;
        break;
    case 3:
        asset = 0x71B;
        break;
    case 4:
        asset = 0x71C;
        break;
    default:
        asset = 0x717;
        break;
    }
    hitMeshLoad(&self->big, asset);
    self->rot.y = self->place->turned.angle;
    Vec middle = self->pos;
    middle.y += 0x1800;
    solidObjectSetBox(self, &middle, 0x4000, 0x3000, 0x4000);
    placedGetMtx(self, &self->matrix);
    if ((s32) parts >= 4 && progressHas(gameProgress, 0x2000) && !progressHas(gameProgress, 0x8000))
        self->waiting = 1;
}

/* @implements ov1:020EB784 ds trophyStatueUpdate */
void trophyStatueUpdate(TrophyStatue *self)
{
    if (self->waiting && gRacers && vecDistanceSquared(&self->pos, &gRacers->pos) < STATUE_NEAR) {
        progressSet(gameProgress, 0x8000);
        gameSave();
        hubLeaveTo(gScene, STATUE_LEVEL, 0);
        self->waiting = 0;
        if (gRacers) {
            DRIVER(gRacers)->stop();
            gRacers->state = 1;
        }
    }
    hitMeshPlace(&self->big, &self->scale, &self->rot, &self->pos);
}

/* @implements ov1:020EB80C ds trophyStatueDraw */
void trophyStatueDraw(TrophyStatue *self, void *view)
{
    self->drawModel(view, &self->big, NULL, &self->matrix, &self->polygon);
}

/* @implements ov1:020EB830 ds trophyStatueDestroy */
TrophyStatue *trophyStatueDestroy(TrophyStatue *self)
{
    *(void **) self = vtTrophyStatue;
    self->vt2 = vtTrophyStatuePart;
    hitMeshDestroy(&self->big);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020EB858 ds trophyStatueDelete */
TrophyStatue *trophyStatueDelete(TrophyStatue *self)
{
    *(void **) self = vtTrophyStatue;
    self->vt2 = vtTrophyStatuePart;
    hitMeshDestroy(&self->big);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EB888 ds trophyStatuePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void trophyStatuePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =trophyStatueDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
