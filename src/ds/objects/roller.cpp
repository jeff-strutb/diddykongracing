/* roller.cpp: a round thing that rolls along a path of the level for ever and hits what is in its way. */
#include "actor.h"

struct Roller : Solid {
    ActorModel model;                           /* 78 */
    Mtx43 matrix;                               /* 9C */
    PathMover path;                             /* CC */
    fx32 distance;                              /* 100: along the path */
    s32 shadowTexture;                          /* 104 */
    HitBody body;                               /* 108 */
};

extern u8 vtRoller[], vtRollerPart[];

extern "C" {

void rollerSetBox(Roller *self);
void rollerInitPath(Roller *self);
void rollerFollowPath(Roller *self);

/* @implements main:02021640 ds rollerStart */
void rollerStart(Roller *self)
{
    modelLoad(&self->model, 0x3BF);
    rollerInitPath(self);
    self->shadowTexture = textureUse(0x3DF99785, 0);
    rollerSetBox(self);
    mapAdd(self, 0x74C, 0x79D, 1, 1);
    objectSetBody(self, &self->body, 0xB, 0x159A);
    colliderSetKind(&self->body, 7);
    colliderListAdd(gColliders, &self->body);
}

/* @implements main:020216BC ds rollerOnHit */
void rollerOnHit(Roller *self)
{
}

/* @implements main:020216C0 ds rollerSetBox */
void rollerSetBox(Roller *self)
{
    solidObjectSetBox(self, &self->pos, 0x3000, 0x7000, 0x3000);
}

/* @implements main:020216D8 ds rollerUpdate
   it is drawn without its heading, which goes on all the same */
void rollerUpdate(Roller *self)
{
    fx32 heading;

    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    rollerFollowPath(self);
    self->rot.z += 0x2000;
    self->rot.y += 0x2000;
    heading = self->rot.y + 0x2000;
    self->rot.y = 0;
    placedGetMtx(self, &self->matrix);
    self->rot.y = heading;
    rollerSetBox(self);
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
}

/* @implements main:02021730 ds rollerInitPath */
void rollerInitPath(Roller *self)
{
    splineStartAtId(&self->path, self->setup[5], gSetups, 5);
}

/* @implements main:0202174C ds rollerFollowPath */
void rollerFollowPath(Roller *self)
{
    splineGetPos(&self->path, &self->distance, &self->pos);
    self->distance += 0x214;
}

/* @implements main:02021770 ds rollerDestroy */
Roller *rollerDestroy(Roller *self)
{
    *(void **) self = vtRoller;
    self->vtDrawn = vtRollerPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:020217A4 ds rollerDelete */
Roller *rollerDelete(Roller *self)
{
    *(void **) self = vtRoller;
    self->vtDrawn = vtRollerPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020217E0 ds rollerDraw
   the shadow is worked out in every frame, also when the list with it is kept */
void rollerDraw(Roller *self, u8 *view)
{
    Shadow shadow;
    GXDLInfo list;
    Texture texture;

    drawListBegin(&list);
    textureGetState(self->shadowTexture, &texture);
    shadow.max = 20;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x3000, &texture, &list, 0, 0);
    modelBegin(&self->model, view + 0xC, &self->matrix, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listSize + shadowListSize(20), &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements main:0202188C ds rollerDrawFromList
   from the drawn part to the whole */
asm void rollerDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =rollerDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
