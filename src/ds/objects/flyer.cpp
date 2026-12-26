/* flyer.cpp: the great bird that flies round on its path: it beats its wings while it climbs and glides while it sinks. A racer
   can run into it. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

struct Flyer : Thing {
    u8 pad70[8];
    ArenaPath path;                     /* 078 */
    fx32 distance;                      /* 0AC: on its path */
    u8 padB0[0x30];
    Model model;                        /* 0E0 */
    AnimPlayer anim;                    /* 104 */
    Mtx43 matrix;                       /* 1BC */
    s32 light;                          /* 1EC */
    fx32 ground;                        /* 1F0: height of the ground under it */
    s32 loops;                          /* 1F4: beats of its wings when it began to sink */
    Hitbox box;                         /* 1F8 */
};

extern const MethodBlock flyerGlide0Block;
extern const Method flyerGlide0, flyerFlap1, flyerFlapOut2, flyerFlap3, flyerFlap4;
extern u8 vtFlyer[];
extern u8 vtFlyerPart[];

void flyerSetBounds(Flyer *self);
void flyerFindPath(Flyer *self);
void flyerMove(Flyer *self);

/* @implements ov0:020EB290 ds flyerInit */
void flyerInit(Flyer *self)
{
    fx32 scale;

    modelLoad(&self->model, 0x35A);
    animPlayerInit(&self->anim);
    animPlayerStartFile(&self->anim, 0x8E8, 0, 0, ANIM_LOOP, 0x4CD);
    scale = self->setup->size;
    placedSetScale(self, scale, scale, scale);
    flyerFindPath(self);
    flyerSetBounds(self);
    self->light = (s32) textureUse(0x3DF99785);
    mapAdd(self, 0x9B5, 0x9B6, 0, 1);
    objectSetState(self, flyerFlap4);
    self->loops = 0;
    objectSetBody(self, &self->box, 0xB, 0x666);
    colliderSetKind(&self->box, 7);
    colliderListAdd(gColliders, &self->box);
}

/* @implements ov0:020EB358 ds flyerSetBounds
   from the ground to a little above it, for its shadow is drawn too */
void flyerSetBounds(Flyer *self)
{
    Vec centre;

    self->ground = 0;
    centre.x = self->pos.x;
    centre.y = FX_MulFunc(self->ground + self->pos.y, 0x800);
    centre.z = self->pos.z;
    solidObjectSetBox(self, &centre, 0x2800, self->pos.y - self->ground + 0x2000, 0x2800);
}

/* @implements ov0:020EB3A0 ds flyerUpdate */
void flyerUpdate(Flyer *self)
{
    fx32 y;
    BOOL turnsUp;

    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
    y = self->pos.y;
    flyerMove(self);
    animPlayerUpdateSame(&self->anim);
    flyerSetBounds(self);
    turnsUp = FALSE;
    if (y > self->pos.y && STATE_IS(self, flyerGlide0Block, 3, flyerFlap3)) {
        turnsUp = TRUE;
    }
    if (turnsUp) {
        objectSetState(self, flyerFlapOut2);
    } else if (y < self->pos.y) {
        objectSetState(self, flyerFlap1);
    }
    (self->*self->state)();
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
}

/* @implements ov0:020EB478 ds flyerGlide
   state: the wings stay spread */
void flyerGlide(Flyer *self)
{
    AnimTrack *track = animPlayerGetLast(&self->anim);

    if (objectIsNewState(self)) {
        animStateSetSpeed(&track->state, 0);
    }
    animStateSetPos(&track->state, 0);
}

/* @implements ov0:020EB4A4 ds flyerFlap
   state */
void flyerFlap(Flyer *self)
{
    AnimTrack *track = animPlayerGetLast(&self->anim);

    if (objectIsNewState(self)) {
        animStateSetSpeed(&track->state, 0x4CD);
    }
}

/* @implements ov0:020EB4CC ds flyerFlapOut
   state: ends this beat of the wings, then glides */
void flyerFlapOut(Flyer *self)
{
    AnimTrack *track = animPlayerGetLast(&self->anim);

    if (objectIsNewState(self)) {
        self->loops = track->state.loops;
    }
    if (track->state.loops > self->loops) {
        objectSetState(self, flyerGlide0);
    }
}

/* @implements ov0:020EB50C ds flyerDestroy */
Flyer *flyerDestroy(Flyer *self)
{
    *(void **) self = vtFlyer;
    self->vtDrawable = vtFlyerPart;
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020EB53C ds flyerDelete */
Flyer *flyerDelete(Flyer *self)
{
    *(void **) self = vtFlyer;
    self->vtDrawable = vtFlyerPart;
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020EB570 ds flyerFindPath */
void flyerFindPath(Flyer *self)
{
    splineStartAtId(&self->path, self->setup->path, gSetups, 10);
}

/* @implements ov0:020EB58C ds flyerMove */
void flyerMove(Flyer *self)
{
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
    self->heading = FX_Atan2Idx(self->matrix.m[2][0], self->matrix.m[2][2]) << 4;
    self->distance += 0x266;
}

/* @implements ov0:020EB5D8 ds flyerDraw
   the shadow, then the model; its display list is kept from the first time on */
void flyerDraw(Flyer *self, ArenaEye *view)
{
    ArenaShadow shadow;
    GXDLInfo list;
    ArenaLight light;

    drawListBegin(&list);
    textureGetState((Texture *) self->light, (TextureState *) &light);
    shadow.polygon = 8;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x199A, &light, &list, 0, 0);
    self->ground = self->pos.y + FX_Mul32x64c(-0xA000, shadow.depth);
    modelPose(&self->model, &self->anim, &view->eye, &self->matrix, &list, 0);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listBytes + shadowListSize(8), &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements ov0:020EB6A4 ds flyerPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void flyerPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =flyerDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
