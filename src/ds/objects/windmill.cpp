/* windmill.cpp: the sails of a windmill, which turn a step each frame and can be run into. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

struct Windmill : VisibleObject {
    u8 pad78[0x24];
    u8 material[0xB8];                          /* 9C */
    Mtx43 matrix;                               /* 154 */
    u8 sails[4];                                /* 184: the model with its walls, to the object's end */
};

extern u8 vtWindmill[], vtWindmillPart[];

extern void hitMeshLoad(void *mesh, s32 model);
extern void hitMeshPlace(void *mesh, Vec *scale, Vec *rot, Vec *pos);
extern void hitMeshDestroy(void *mesh);
extern void modelObjectDrawModel(void *self, void *view, void *model, void *material, Mtx43 *matrix, s16 *list);

/* @implements main:0202863C ds windmillStart */
void windmillStart(Windmill *self)
{
    hitMeshLoad(self->sails, 0x3C5);
    self->order = 3;
    self->rot.y = ((s32 *) self->setup)[6];
    solidObjectSetBox(self, &self->pos, 0xA000, 0xA000, 0x5000);
}

/* @implements main:02028678 ds windmillUpdate
   a degree a frame */
void windmillUpdate(Windmill *self)
{
    self->rot.z += 0x1000;
    hitMeshPlace(self->sails, &self->scale, &self->rot, &self->pos);
    placedGetMtx(self, &self->matrix);
}

/* @implements main:020286AC ds windmillDraw */
void windmillDraw(Windmill *self, void *view)
{
    modelObjectDrawModel(self, view, self->sails, self->material, &self->matrix, &self->list);
}

/* @implements main:020286D0 ds windmillDestroy */
Windmill *windmillDestroy(Windmill *self)
{
    *(void **) self = vtWindmill;
    self->vtDrawable = vtWindmillPart;
    hitMeshDestroy(self->sails);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:020286F8 ds windmillDelete */
Windmill *windmillDelete(Windmill *self)
{
    *(void **) self = vtWindmill;
    self->vtDrawable = vtWindmillPart;
    hitMeshDestroy(self->sails);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02028728 ds windmillPartDraw
   the same, called through the drawable part, 0x48 bytes into the object */
asm void windmillPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =windmillDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
