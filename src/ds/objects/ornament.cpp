/* ornament.cpp: two things that stand in a level: one that turns on the spot, and one with a mark on the map that sounds
   when a racer runs into it. */
#include "actor.h"

#define ORNAMENT_TURNING 0x02
#define ORNAMENT_SOUNDING 0x54

struct Ornament : Solid {
    ActorModel model;                           /* 78 */
    u8 pad9C[0xB8];
    Mtx43 matrix;                               /* 154 */
    HitBody body;                               /* 184 */
    u16 sound;                                  /* 1C8: the one that plays, 0 none */
};

extern u8 vtOrnament[], vtOrnamentPart[];

extern "C" {

void modelObjectDraw(void *self, void *view);

/* @implements main:02023C38 ds ornamentStart */
void ornamentStart(Ornament *self)
{
    s32 file = -1;
    fx32 size;
    fx32 radius = 0;
    fx32 height = 0;

    switch (self->kind) {
    case ORNAMENT_SOUNDING:
        height = 0x99A;
        file = 0x3C8;
        size = 0x5000;
        radius = 0x2666;
        mapAdd(self, 0x1135, 0x14AB, 0, 0);
        break;
    case ORNAMENT_TURNING:
        size = 0xA000;
        file = 0x3B9;
        break;
    }
    modelLoad(&self->model, file);
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, size, size, size);
    self->sound = 0;
    if (radius) {
        Vec at;
        objectSetBody(self, &self->body, 0xB, radius);
        at.x = self->pos.x;
        at.y = self->pos.y;
        at.z = self->pos.z;
        at.y += height;
        colliderPlace(&self->body, &at);
        colliderSetKind(&self->body, 7);
        self->body.flags &= ~2;
        colliderListAdd(gColliders, &self->body);
    }
}

/* @implements main:02023D10 ds ornamentOnHit
   the sound does not begin again while it plays; the first touch after its end only notes that it is over */
void ornamentOnHit(Ornament *self)
{
    if (self->kind == ORNAMENT_SOUNDING) {
        if (self->sound == 0) {
            s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x190000, 10);
            if (volume)
                self->sound = soundPlaySimple(0x47, volume, 2, 0);
        } else if (!soundIsPlaying(self->sound)) {
            self->sound = 0;
        }
    }
}

/* @implements main:02023D74 ds ornamentUpdate */
void ornamentUpdate(Ornament *self)
{
    if (self->kind == ORNAMENT_TURNING) {
        self->rot.y += 0x6000;
        placedGetMtx(self, &self->matrix);
    }
}

/* @implements main:02023D94 ds ornamentDraw */
void ornamentDraw(Ornament *self, void *view)
{
    modelObjectDraw(self, view);
}

/* @implements main:02023D9C ds ornamentDestroy */
Ornament *ornamentDestroy(Ornament *self)
{
    *(void **) self = vtOrnament;
    self->vtDrawn = vtOrnamentPart;
    modelDestroy(&self->model);
    mapRemove(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02023DC8 ds ornamentDelete */
Ornament *ornamentDelete(Ornament *self)
{
    *(void **) self = vtOrnament;
    self->vtDrawn = vtOrnamentPart;
    modelDestroy(&self->model);
    mapRemove(self);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02023DFC ds ornamentDrawFromList
   from the drawn part to the whole */
asm void ornamentDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =ornamentDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
