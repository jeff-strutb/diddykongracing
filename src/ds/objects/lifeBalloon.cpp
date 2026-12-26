/* lifeBalloon.cpp: the balloons that a racer has as its lives. They hang behind it in a row; one that is lost flies up and
   away. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

extern const Method lifeBalloonStates[2];
#define lifeBalloonFlyAway0 lifeBalloonStates[0]
#define lifeBalloonHang1 lifeBalloonStates[1]

void surfaceForLifeBalloon(void);
void billboardSetAlpha(s32 pictures);
void lifeBalloonPlace(LifeBalloon *self);

/* @implements ov0:020E9AE0 ds lifeBalloonInit */
void lifeBalloonInit(LifeBalloon *self)
{
    spriteObjectSetAsset(self, 0xDF0);
    self->frame = 0x54;
    self->player = -1;
    lifeBalloonPlace(self);
    surfaceHitsInit(&self->hit, 1, (void *) surfaceForLifeBalloon);
    billboardSetAlpha(0x16);
    objectSetState(self, lifeBalloonHang1);
}

/* @implements ov0:020E9B28 ds lifeBalloonUpdate */
void lifeBalloonUpdate(LifeBalloon *self)
{
    lifeBalloonPlace(self);
    (self->*self->state)();
}

/* @implements ov0:020E9B50 ds lifeBalloonDestroy */
LifeBalloon *lifeBalloonDestroy(LifeBalloon *self)
{
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E9B5C ds lifeBalloonDelete */
LifeBalloon *lifeBalloonDelete(LifeBalloon *self)
{
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E9B70 ds lifeBalloonPlace
   its box: it stands on its point, half its height above it */
void lifeBalloonPlace(LifeBalloon *self)
{
    fx32 z = self->pos.z;
    fx32 y = (self->height >> 1) + self->pos.y;

    self->centre.x = self->pos.x;
    self->centre.y = y;
    self->centre.z = z;
    solidObjectSetBox(self, &self->centre, self->width, self->height, self->width);
}

/* @implements ov0:020E9BB0 ds lifeBalloonRelease */
void lifeBalloonRelease(LifeBalloon *self)
{
    objectSetState(self, lifeBalloonFlyAway0);
}

/* @implements ov0:020E9BC0 ds lifeBalloonHang
   state: behind its racer, the next in the row a little higher */
void lifeBalloonHang(LifeBalloon *self)
{
    if (!gRacers[self->player]->inGame) {
        self->release();
        return;
    }
    followerGetPos((Follower *) &self->vt, &self->pos);
    self->pos.y += self->place * 0xCD;
}

/* @implements ov0:020E9C04 ds lifeBalloonFlyAway
   state: up, faster and faster, until it meets something or six seconds are over */
void lifeBalloonFlyAway(LifeBalloon *self)
{
    Vec next;
    BOOL hit;

    if (objectIsNewState(self)) {
        self->ticks = 0;
    }
    self->ticks++;
    self->velocity.y++;
    self->pos.y += self->velocity.y;
    self->velocity.x = FX_MulFunc(self->velocity.x, 0xF5C);
    self->velocity.z = FX_MulFunc(self->velocity.z, 0xF5C);
    VEC_Add(&self->velocity, &self->pos, &next);
    hit = areaTreeHitLine(gGround->ground, &self->pos, &next, &self->hit);
    if (self->ticks > 180 || hit) {
        objectKill(self);
    }
}

/* @implements ov0:020E9CA8 ds lifeBalloonPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void lifeBalloonPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =spriteObjectDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E9CC4 ds lifeBalloonFollowerRelease
   the same from the part at 0xA4 */
asm void lifeBalloonFollowerRelease(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =lifeBalloonRelease
    push {r2}
    mov r2, r12
    pop {pc}
}

}
