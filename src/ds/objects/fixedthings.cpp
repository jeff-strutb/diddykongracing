/* fixedthings.cpp: two objects of the open world that only stand there: one with a plain model (kind 0x36) and one with a
   model that can bend (kind 0x85). */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

extern "C" {
extern u8 vtFixedThing[];
extern u8 vtFixedThingPart[];
extern u8 vtBigThing[];
extern u8 vtBigThingPart[];

/* @implements ov1:020E9F64 ds fixedThingDestroy */
Modelled *fixedThingDestroy(Modelled *self)
{
    *(void **) self = vtFixedThing;
    self->vt2 = vtFixedThingPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E9F8C ds fixedThingDelete */
Modelled *fixedThingDelete(Modelled *self)
{
    *(void **) self = vtFixedThing;
    self->vt2 = vtFixedThingPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E9FB8 ds fixedThingInit */
void fixedThingInit(Modelled *self)
{
    modelLoad(&self->model, 0x8A4);
    fx32 scale = self->place->turned.scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->place->turned.angle, 0);
    solidObjectSetBox(self, &self->pos, 0x6000, 0x5000, 0x6000);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EA00C ds fixedThingUpdate */
void fixedThingUpdate(Modelled *self)
{
}

/* @implements ov1:020EA02C ds modelledPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void modelledPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =modelObjectDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020EB944 ds bigThingInit */
void bigThingInit(BigThing *self)
{
    self->order = 3;
    hitMeshLoad(&self->big, 0x6AA);
    self->rot.y = self->place->turned.angle;
    Vec middle = self->pos;
    middle.y += 0x7800;
    solidObjectSetBox(self, &middle, 0x5000, 0xF000, 0x5000);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EB9A0 ds bigThingUpdate */
void bigThingUpdate(BigThing *self)
{
    hitMeshPlace(&self->big, &self->scale, &self->rot, &self->pos);
}

/* @implements ov1:020EB9BC ds bigThingDraw */
void bigThingDraw(BigThing *self, void *view)
{
    self->drawModel(view, &self->big, NULL, &self->matrix, &self->polygon);
}

/* @implements ov1:020EB9E0 ds bigThingDestroy */
BigThing *bigThingDestroy(BigThing *self)
{
    *(void **) self = vtBigThing;
    self->vt2 = vtBigThingPart;
    hitMeshDestroy(&self->big);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020EBA08 ds bigThingDelete */
BigThing *bigThingDelete(BigThing *self)
{
    *(void **) self = vtBigThing;
    self->vt2 = vtBigThingPart;
    hitMeshDestroy(&self->big);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EBA38 ds bigThingPartDraw */
asm void bigThingPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bigThingDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
