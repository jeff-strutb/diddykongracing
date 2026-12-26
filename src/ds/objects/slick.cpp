/* slick.cpp: the two slippery things that racers drop. The first is a stain that is laid over the triangles of the
   ground, the second has a model of its own. Both make the racer who touches them spin, and vanish with that. */
#include "ds.h"
#include "pickup.h"

typedef struct Slick Slick;
struct Slick : Pickup {
    GroundHits10 ground;                        /* 104: the triangles it lies on */
};

/* 0 the stain lies, 1 the model vanishes, 2 the model lies, 3 the stain vanishes */
extern "C" {

extern const ObjectStep gSlickSteps[4];
extern u8 surfaceForSlick[];

void slickFindGround(Slick *self);
void slickVanish(Slick *self);
void slickSolidVanish(Pickup *self);

/* @implements main:0202F354 ds slickStart */
void slickStart(Slick *self) {
    objectSetState(self, gSlickSteps[0]);
    pickupStart(self);
    self->pos.y += FX_ONE;
    areaTreeFindGround(gGround->ground, &self->pos, &self->pos, NULL, NULL, NULL);
    self->ground.max = 10;
    slickFindGround(self);
    soundPlaySimple(0x32, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener), 3, 0);
    objectSetBody(self, &self->part.collider, 0x17, 0x99A);
    colliderSetKind(&self->part.collider, 4);
    colliderSetKind(&self->part.collider, 6);
    self->part.collider.flags |= COLLIDER_ON;
    colliderListAdd(gColliders, &self->part.collider);
    trapsAdd(self);
}

/* @implements main:0202F410 ds slickDraw */
void slickDraw(Slick *self) {
    GXDLInfo l;
    MaterialState state;
    drawListBegin(&l);
    textureGetState(self->material, &state);
    shadowDrawOn(gGround->ground, self->ground.hit, self->ground.count, 0x2800, &self->pos, 0, &state, &l);
    drawListEnd(&l);
}

/* @implements main:0202F460 ds slickUpdate
   it is gone when the racer of this machine sees only what is near and the slick is out of view */
void slickUpdate(Slick *self) {
    (self->*self->step)();
    solidObjectSetBox(self, &self->pos, self->width, 0x3000, self->width);
    if (gRacers[playersGetLocal()]->seesNear && !(self->inView & 3))
        self->vanish();
}

/* @implements main:0202F4C8 ds slickTake */
void slickTake(Slick *self, u16 player) {
    self->part.collider.flags |= COLLIDER_OFF;
    mapRemove(self);
    pickupHitRacer(self, player, 0x10);
    objectSetState(self, gSlickSteps[3]);
}

/* @implements main:0202F534 ds slickFindGround */
void slickFindGround(Slick *self) {
    surfaceHitsInit(&self->ground, 10, surfaceForSlick);
    areaTreeCollectNear(gGround->ground, &self->pos, 0x300, &self->ground, TRUE);
}

/* @implements main:0202F570 ds slickStepLie */
void slickStepLie(Slick *self) {
}

/* @implements main:0202F574 ds slickStepVanish */
void slickStepVanish(Slick *self) {
    slickVanish(self);
}

/* @implements main:0202F57C ds slickVanish */
void slickVanish(Slick *self) {
    objectKill(self);
    trapsRemove(self);
}

/* @implements main:0202F58C ds slickSolidStart */
void slickSolidStart(Pickup *self) {
    objectSetState(self, gSlickSteps[2]);
    pickupStart(self);
    soundPlaySimple(0x33, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener), 3, 0);
    objectSetBody(self, &self->part.collider, 0x17, 0x99A);
    colliderSetKind(&self->part.collider, 4);
    colliderSetKind(&self->part.collider, 6);
    self->part.collider.flags |= COLLIDER_ON;
    colliderListAdd(gColliders, &self->part.collider);
    trapsAdd(self);
}

/* @implements main:0202F614 ds slickSolidUpdate */
void slickSolidUpdate(Pickup *self) {
    (self->*self->step)();
    solidObjectSetBox(self, &self->pos, self->width, 0x3000, self->width);
    if (gRacers[playersGetLocal()]->seesNear && !(self->inView & 3))
        self->vanish();
}

/* @implements main:0202F67C ds slickSolidTake */
void slickSolidTake(Pickup *self, u16 player) {
    self->part.collider.flags |= COLLIDER_OFF;
    mapRemove(self);
    pickupHitRacer(self, player, 0x10);
    objectSetState(self, gSlickSteps[1]);
}

/* @implements main:0202F6E8 ds slickSolidStepLie */
void slickSolidStepLie(Pickup *self) {
}

/* @implements main:0202F6EC ds slickSolidStepVanish */
void slickSolidStepVanish(Pickup *self) {
    slickSolidVanish(self);
}

/* @implements main:0202F6F4 ds slickSolidVanish */
void slickSolidVanish(Pickup *self) {
    objectKill(self);
    trapsRemove(self);
}

/* @implements main:0202F704 ds slickDestroy */
void *slickDestroy(Slick *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202F718 ds slickDelete */
void *slickDelete(Slick *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202F734 ds slickSolidDestroy */
void *slickSolidDestroy(Pickup *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202F748 ds slickSolidDelete */
void *slickSolidDelete(Pickup *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202F764 ds slickDrawFromDrawable
   the same, called through the part that is drawn, 0x48 bytes into the object */
asm void slickDrawFromDrawable(void *drawable, Camera *cam) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F780 ds slickDrawFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickDrawFromPart(PickupPart *part, Camera *cam) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F79C ds slickUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickUpdateFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F7B8 ds slickStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickStartFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F7D4 ds slickTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickTakeFromPart(PickupPart *part, u16 player) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickTake
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F7F0 ds slickSolidUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickSolidUpdateFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickSolidUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F80C ds slickSolidStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickSolidStartFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickSolidStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202F828 ds slickSolidTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void slickSolidTakeFromPart(PickupPart *part, u16 player) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slickSolidTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
