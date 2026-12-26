/* baseSign.cpp: the sign over a base or nest that shows the face of the racer it belongs to. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

struct BaseSign : Thing {
    u8 pad70[0xE4];
    Mtx43 matrix;                       /* 154 */
    u8 shown;                           /* 184: it has a face */
    u8 pad185[3];
    u8 model[1];                        /* 188 */
};

extern u8 vtBaseSign[];
extern u8 vtBaseSignPart[];

void modelObjectDrawModel(Thing *self, void *view, void *model, void *bones, Mtx43 *matrix, void *a);
void hitMeshLoad(void *model, s32 file);
void hitMeshDestroy(void *model);
void hitMeshPlace(void *model, const Vec *scale, const Vec *turn, const Vec *pos);

/* @implements ov0:020E98BC ds baseSignInit
   the base gives the number of the place, the place its racer, the racer the face; without one the sign goes away */
void baseSignInit(BaseSign *self)
{
    s32 model, slot;
    ThingSetup *setup;
    ThingSetup *base;

    self->order = 3;
    model = -1;
    setup = self->setup;
    base = pathNodeGetPrev(setup, 0, spawnerGetFirst(gSetups));
    if (base == NULL) {
        slot = 0;
    } else {
        slot = base->value;
    }
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if ((playersAreMany() && netSessionIsConnected(i) && slot == gameChoices[i].slot) || (!playersAreMany() && slot < 4)) {
            switch (gameChoices[i].character) {
            case 1:
                model = 0xC34;
                break;
            case 2:
                model = 0xC31;
                break;
            case 3:
                model = 0xC2D;
                break;
            case 4:
                model = 0xC33;
                break;
            case 5:
                model = 0xC2C;
                break;
            case 6:
                model = 0xC32;
                break;
            case 7:
                model = 0xC2E;
                break;
            case 8:
                model = 0xC30;
                break;
            case 9:
                model = 0xC2F;
                break;
            case 10:
                model = 0xC35;
                break;
            case 11:
                model = 0x129F;
                break;
            case 12:
                model = 0x12A0;
                break;
            default:
                model = -1;
                break;
            }
        }
    }
    if (model == -1) {
        self->shown = 0;
        objectKill(self);
        return;
    }
    self->shown = 1;
    hitMeshLoad(self->model, model);
    self->heading = self->setup->value;
    placedSetScale(self, self->setup->size, self->setup->size, self->setup->size);
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0xA000, 0xA000, 0xA000);
}

/* @implements ov0:020E9A1C ds baseSignUpdate */
void baseSignUpdate(BaseSign *self)
{
    hitMeshPlace(self->model, &self->scale, (Vec *) &self->pitch, &self->pos);
}

/* @implements ov0:020E9A38 ds baseSignDraw */
void baseSignDraw(BaseSign *self, void *view)
{
    modelObjectDrawModel(self, view, self->model, (u8 *) self + 0x9C, &self->matrix, &self->list);
}

/* @implements ov0:020E9A5C ds baseSignDestroy */
BaseSign *baseSignDestroy(BaseSign *self)
{
    *(void **) self = vtBaseSign;
    self->vtDrawable = vtBaseSignPart;
    if (self->shown) {
        hitMeshDestroy(self->model);
    }
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E9A8C ds baseSignDelete */
BaseSign *baseSignDelete(BaseSign *self)
{
    *(void **) self = vtBaseSign;
    self->vtDrawable = vtBaseSignPart;
    if (self->shown) {
        hitMeshDestroy(self->model);
    }
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E9AC4 ds baseSignPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void baseSignPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =baseSignDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
