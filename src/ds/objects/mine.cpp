/* mine.cpp: the mine a racer drops: it sinks to the ground or floats on water, and blows up under who touches it. */
#include "ds.h"
#include "pickup.h"

extern "C" {

extern void trapFall(Pickup *self);
extern BOOL trapIsLost(Pickup *self);

void mineVanish(Pickup *self);

static inline void mineCopy(Vec *to, const Vec *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

/* @implements main:0202E61C ds mineStart */
void mineStart(Pickup *self)
{
    s32 volume;

    self->scale.x = 0x800;
    self->scale.y = 0x800;
    self->scale.z = 0x800;
    pickupStart(self);
    volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->listener);
    if (volume)
        soundPlaySimple(0x34, volume, 3, 0);
    trapsAdd(self);
}

/* @implements main:0202E65C ds mineUpdate */
void mineUpdate(Pickup *self)
{
    mineCopy(&self->part.collider.from, &self->pos);
    trapFall(self);
    self->part.hasShadow = !self->onWater;
    solidObjectSetBox(self, &self->pos, self->width, 0x3000, self->width);
    mineCopy(&self->part.collider.to, &self->pos);
    if (trapIsLost(self) || (gRacers[playersGetLocal()]->seesNear && !(self->inView & 3)))
        self->vanish();
}

/* @implements main:0202E6FC ds mineTake */
void mineTake(Pickup *self, u16 player)
{
    pickupHitRacer(self, player, 2);
    mineVanish(self);
}

/* @implements main:0202E748 ds mineVanish
   with an explosion */
void mineVanish(Pickup *self)
{
    objectListMakeOwn(gObjects, 0x11A, 4, self->pos.x, self->pos.y, self->pos.z);
    self->part.collider.flags |= COLLIDER_OFF;
    mapRemove(self);
    objectKill(self);
    trapsRemove(self);
}

/* @implements main:0202E794 ds mineDestroy */
void *mineDestroy(Pickup *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202E7A8 ds mineDelete */
void *mineDelete(Pickup *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202E7C4 ds mineUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void mineUpdateFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =mineUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202E7E0 ds mineStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void mineStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =mineStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202E7FC ds mineTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void mineTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =mineTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
