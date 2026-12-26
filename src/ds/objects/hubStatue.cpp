/* hubStatue.cpp: the thing on the island that is built up part by part: it has one of five models, by how many of four
   things the player has won. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

struct HubStatue : HubObject {
    u8 pad78[0xDC];
    Mtx43 mtx;                          /* 154 */
    u8 model[0x24];                     /* 184 */
};

extern "C" {

extern u8 vtHubStatue[];
extern u8 vtHubStatuePart[];

void hubStatueDraw(HubStatue *self, HubCamera *view);

/* @implements ov1:020E3A9C ds hubStatueStart */
void hubStatueStart(HubStatue *self)
{
    s32 file;
    u32 count;
    fx32 size;

    self->order = 3;
    count = 0;
    if (progressHas(PROGRESS, 0x40)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x400)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x1000)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x100)) {
        count++;
    }
    switch (count) {
    case 0:
        file = 0x71F;
        break;
    case 1:
        file = 0x1031;
        break;
    case 2:
        file = 0x1032;
        break;
    case 3:
        file = 0x1033;
        break;
    case 4:
        file = 0x1034;
        break;
    default:
        file = 0x1034;
        break;
    }
    if (progressHas(PROGRESS, 0x10000)) {
        file = 0x1034;
    }
    hitMeshLoad(self->model, file);
    solidObjectSetBox(self, &self->pos, 0x1A000, 0x14000, 0x14000);
    self->rot.y = self->place->heading;
    size = self->place->statueSize;
    placedSetScale(self, size, size, size);
    placedGetMtx(self, &self->mtx);
}

/* @implements ov1:020E3B80 ds hubStatueUpdate */
void hubStatueUpdate(HubStatue *self)
{
    hitMeshPlace(self->model, &self->scale, &self->rot, &self->pos);
}

/* @implements ov1:020E3B9C ds hubStatueDraw */
void hubStatueDraw(HubStatue *self, HubCamera *view)
{
    self->drawModel(view, self->model, NULL, &self->mtx, &self->list);
}

/* @implements ov1:020E3BC0 ds hubStatueDestroy */
HubStatue *hubStatueDestroy(HubStatue *self)
{
    *(void **) self = vtHubStatue;
    self->vt2 = vtHubStatuePart;
    hitMeshDestroy(self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E3BE8 ds hubStatueDelete */
HubStatue *hubStatueDelete(HubStatue *self)
{
    *(void **) self = vtHubStatue;
    self->vt2 = vtHubStatuePart;
    hitMeshDestroy(self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E3C18 ds hubStatueDrawThunk */
asm void hubStatueDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =hubStatueDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
