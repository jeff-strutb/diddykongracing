/* modelobject.cpp: an object that is drawn as a model, and one whose model stands on the screen itself, as the figures of
   the menus do: its position counts dots, and the view is moved so that it is seen there from the front. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

extern u8 modelObjectPartTable[], vtTouchObject[];          /* a model object */
extern u8 vtScreenModelObject[], vtScreenModel[];          /* a model on the screen */

extern void drawListBegin(GXDLInfo *list);      /* begins a list of its own, */
extern void drawListEnd(GXDLInfo *list);      /* sends it */
extern void keptListBegin(s32 size, s16 *id, GXDLInfo *list);           /* the same for one that is kept */
extern void keptListEnd(s32 id, GXDLInfo *list);
extern void keptListDraw(s32 id);
extern void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order);
extern void mtx44MoveMiddle(const Mtx44 *projection, Mtx44 *out, s32 x, s32 y);
extern BOOL modelHasJoints(Model *model);
extern void modelFinish(Model *model, GXDLInfo *list);
extern void modelBegin(Model *model, Mtx43 *view, Mtx43 *place, GXDLInfo *list);
extern void modelPose(Model *model, void *anim, Mtx43 *view, Mtx43 *place, GXDLInfo *list, s32 a);
extern void objectFree(void *p);

#define MODE_PROJECTION 0
#define MODE_VIEW 2

/* @implements main:0200F2C4 ds screenModelInit */
ScreenModel *screenModelInit(ScreenModel *self) {
    solidObjectInit(self);
    *(void **) self = modelObjectPartTable;
    self->part.vt = vtTouchObject;
    *(void **) self = vtScreenModelObject;
    self->part.vt = vtScreenModel;
    self->turnOrder = 3;
    return self;
}

/* @implements main:0200F2F8 ds screenModelDraw
   the view and the object's own place are changed only for the drawing */
void screenModelDraw(ScreenModel *self, ObjectView *view) {
    GXDLInfo list;
    Mtx43 look;
    Mtx43 viewMatrix;
    Mtx44 projection;
    Vec eye = {0, 0, FX_ONE};
    Vec up = {0, FX_ONE, 0};
    Vec target = {0, 0, 0};

    viewMatrix = view->matrix;
    fx32 eyeX = view->eye.x;
    fx32 eyeY = view->eye.y;
    fx32 eyeZ = view->eye.z;
    fx32 x = self->pos.x;
    fx32 y = self->pos.y;
    fx32 z = self->pos.z;
    self->pos.x = 0;
    self->pos.y = 0;
    mtx43FromParts(&self->matrix, &self->scale, &self->rot, &self->pos, self->turnOrder);
    mtx44MoveMiddle(view->projection, &projection, x >> 12, y >> 12);
    G3i_LookAt_(&eye, &up, &target, FALSE, &look);
    view->matrix = look;
    view->eye.x = eye.x;
    view->eye.y = eye.y;
    view->eye.z = eye.z;
    drawListBegin(&list);
    G3B_MtxMode(&list, MODE_VIEW);
    G3B_PushMtx(&list);
    G3B_LoadMtx43(&list, &look);
    G3B_MtxMode(&list, MODE_PROJECTION);
    G3B_PushMtx(&list);
    G3B_LoadMtx44(&list, &projection);
    drawListEnd(&list);
    self->drawPlaced(view);
    drawListBegin(&list);
    G3B_MtxMode(&list, MODE_PROJECTION);
    G3B_PopMtx(&list, 1);
    G3B_MtxMode(&list, MODE_VIEW);
    G3B_PopMtx(&list, 1);
    drawListEnd(&list);
    view->matrix = viewMatrix;
    view->eye.x = eyeX;
    view->eye.y = eyeY;
    view->eye.z = eyeZ;
    self->pos.x = x;
    self->pos.y = y;
    self->pos.z = z;
}

/* @implements main:0200F444 ds screenModelDrawPlaced */
void screenModelDrawPlaced(ScreenModel *self, ObjectView *view) {
    modelObjectDrawModel(self, view, &self->model, self->anim, &self->matrix, &self->part.list);
}

/* @implements main:0200F468 ds screenModelDestroy */
ScreenModel *screenModelDestroy(ScreenModel *self) {
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0200F474 ds screenModelDelete */
ScreenModel *screenModelDelete(ScreenModel *self) {
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

#ifndef DS_NO_ASM

/* @implements main:0200F488 ds screenModelPartDraw
   screenModelDraw, called with the part */
asm void screenModelPartDraw(ObjectPart *part, ObjectView *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =screenModelDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

#else

void screenModelPartDraw(ObjectPart *part, ObjectView *view) {
    screenModelDraw((ScreenModel *) ((u8 *) part - 0x48), view);
}

#endif

/* @implements main:0200F4A4 ds modelObjectDraw */
void modelObjectDraw(ModelObject *self, ObjectView *view) {
    self->drawModel(view, &self->model, self->anim, &self->matrix, &self->part.list);
}

/* @implements main:0200F4C8 ds modelObjectDrawModel
   the matrices each time; the triangles once, in a list that is kept */
void modelObjectDrawModel(ModelObject *self, ObjectView *view, Model *model, void *anim, Mtx43 *matrix, s16 *kept) {
    GXDLInfo list;

    drawListBegin(&list);
    if (modelHasJoints(model))
        modelPose(model, anim, &view->matrix, matrix, &list, 0);
    else
        modelBegin(model, &view->matrix, matrix, &list);
    drawListEnd(&list);
    if (*kept == -1) {
        keptListBegin(model->listBytes, kept, &list);
        modelFinish(model, &list);
        keptListEnd(*kept, &list);
    }
    keptListDraw(*kept);
}

/* @implements main:0200F544 ds modelObjectDestroy */
ModelObject *modelObjectDestroy(ModelObject *self) {
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0200F550 ds modelObjectDelete */
ModelObject *modelObjectDelete(ModelObject *self) {
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

#ifndef DS_NO_ASM

/* @implements main:0200F564 ds modelObjectPartDraw
   modelObjectDraw, called with the part */
asm void modelObjectPartDraw(ObjectPart *part, ObjectView *view) {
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

#else

void modelObjectPartDraw(ObjectPart *part, ObjectView *view) {
    modelObjectDraw((ModelObject *) ((u8 *) part - 0x48), view);
}

#endif

}
