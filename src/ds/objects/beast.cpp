/* beast.cpp: the great animal of a level that walks along its path through the race. Its feet and, for planes, its body and
   head are balls that a racer runs into; they are taken from the bones as the model is posed. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define BEAST_FEET 4

struct Beast : Thing {
    u8 pad70[8];
    u8 walking;                         /* 078 */
    u8 pad79[3];
    ArenaPath path;                     /* 07C */
    fx32 distance;                      /* 0B0: on its path */
    u8 padB4[0x30];
    Model model;                        /* 0E4 */
    AnimPlayer anim;                    /* 108 */
    Mtx43 matrix;                       /* 1C0 */
    AnimTrack *track;                   /* 1F0 */
    u8 stepped;                         /* 1F4: the first step of the round has been heard */
    u8 pad1F5[3];
    s32 light;                          /* 1F8 */
    fx32 shadowSize;                    /* 1FC */
    fx32 speed;                         /* 200 */
    Vec size;                           /* 204 */
    Vec feet[BEAST_FEET];               /* 210 */
    Vec head;                           /* 240 */
    Hitbox footBoxes[BEAST_FEET];       /* 24C */
    Hitbox bodyBox;                     /* 35C */
    Hitbox headBox;                     /* 3A0 */
    fx32 swayStep, sway;                /* 3E4 */
    GroundHit hit;                      /* 3EC */
};

typedef struct {
    u8 pad00[0x128];
    struct { fx32 angle; u8 pad04[0x14]; } fit[2];
    s32 which;                          /* 158: the map shown */
} BeastMap;

extern u8 vtBeast[];
extern u8 vtBeastPart[];

void surfaceForBeast(void);
BeastMap *mapGet(void);
void *stackAlloc(u32 size);
void stackFree(void *block);

void beastFindPath(Beast *self);
void beastWalk(Beast *self);
void beastBoxesFrom(Beast *self);
void beastBoxesTo(Beast *self);
void beastSetFoot(Beast *self, s32 foot, const Mtx43 *bone);
void beastSetHead(Beast *self, const Mtx43 *bone);

/* @implements ov0:020E9CE0 ds beastBone
   called with each bone while the model is posed */
void beastBone(u32 bone, const Mtx43 *matrix, Beast *self)
{
    switch (bone) {
    case 5:
        beastSetFoot(self, 0, matrix);
        break;
    case 8:
        beastSetFoot(self, 1, matrix);
        break;
    case 11:
        beastSetFoot(self, 2, matrix);
        break;
    case 13:
        beastSetFoot(self, 3, matrix);
        break;
    case 18:
        beastSetHead(self, matrix);
        break;
    }
}

/* @implements ov0:020E9D50 ds beastInit */
void beastInit(Beast *self)
{
    fx32 scale;
    BOOL plane;

    modelLoad(&self->model, 0x33A);
    animPlayerInit(&self->anim);
    animPlayerStartFile(&self->anim, 0x8ED, 0, 0, ANIM_LOOP, 0x800);
    scale = self->setup->size;
    placedSetScale(self, scale, scale, scale);
    self->speed = FX_MulFunc(FX_MulFunc(0x9C, scale), 0x800);
    self->shadowSize = FX_MulFunc(0x2800, scale);
    beastFindPath(self);
    self->walking = 0;
    self->size.x = FX_MulFunc(0x4000, scale);
    self->size.y = FX_MulFunc(0x4000, scale);
    self->size.z = FX_MulFunc(0x4000, scale);
    solidObjectSetBox(self, &self->pos, self->size.x, self->size.y, self->size.z);
    self->light = (s32) textureUse(0x3DF99785);
    mapAdd(self, 0x9B7, 0x9B8, 1, 1);
    self->swayStep = 0x1000;
    self->heading = 0;
    self->sway = 0x1000;
    self->track = animPlayerGetLast(&self->anim);
    animTrackSetData(self->track, (void *) beastBone, self);
    animPlayerAddAllBones(&self->anim);
    animStateGetFrames(&self->track->state);
    self->stepped = 0;
    plane = FALSE;
    if (gVehicle == 2) {
        plane = TRUE;
    }
    for (s32 i = 0; i < BEAST_FEET; i++) {
        objectSetBody(self, &self->footBoxes[i], plane ? 0xB : 0xD, 0xE66);
        colliderListAdd(gColliders, &self->footBoxes[i]);
        if (!plane) {
            self->footBoxes[i].flags |= 2;
        }
    }
    if (gVehicle == 2) {
        objectSetBody(self, &self->bodyBox, 0xB, 0x1B33);
        colliderListAdd(gColliders, &self->bodyBox);
        objectSetBody(self, &self->headBox, 0xB, 0x1CCD);
        colliderListAdd(gColliders, &self->headBox);
    }
    surfaceHitsInit(&self->hit, 1, (void *) surfaceForBeast);
    self->flags6E |= 4;
}

/* @implements ov0:020E9F54 ds beastTouch */
void beastTouch(Beast *self, Hit *hit)
{
}

/* @implements ov0:020E9F58 ds beastUpdate
   walks, is heard at each step, stands on the ground and turns its head to and fro */
void beastUpdate(Beast *self)
{
    BOOL step;
    fx32 at;
    BeastMap *map;

    beastBoxesFrom(self);
    if (self->walking) {
        beastWalk(self);
    }
    step = FALSE;
    at = animStateGetPos(&self->track->state);
    if (!self->stepped && at > 0 && at < 0x10000) {
        step = TRUE;
        self->stepped = step;
    } else if (self->stepped && at > 0x10000) {
        self->stepped = 0;
        step = TRUE;
    }
    if (step) {
        fx32 volume = soundGetVolumeAt(0x1000, &self->pos, &((ArenaCamera *) gCameras->current)->pos, 0x640000, 3);

        if (volume > 0) {
            soundPlaySimple(0x3D, volume, 2, 0);
        }
    }
    {
        Vec from = self->pos;
        Vec to = self->pos;

        from.y += 0x3000;
        to.y -= 0x6000;
        if (groundHit(&from, &to, &self->hit)) {
            Vec way;

            VEC_Subtract(&to, &from, &way);
            vecMultAdd64(self->hit.part, &way, &from, &self->pos);
        }
    }
    self->pos.y += FX_MulFunc(self->scale.x, 0x147B);
    self->matrix.m[3][1] = self->pos.y;
    self->sway += self->swayStep;
    if (self->sway > 0xF000) {
        self->sway = 0xF000;
        self->swayStep = -self->swayStep;
    } else if (self->sway < 0x1000) {
        self->sway = 0x1000;
        self->swayStep = -self->swayStep;
    }
    map = mapGet();
    if (map != NULL) {
        self->heading = fxWrap(self->sway + FX_MulFunc(map->fit[map->which].angle, 0x28BE6), 0, 0x100000);
    }
    animPlayerUpdateSame(&self->anim);
    solidObjectSetBox(self, &self->pos, self->size.x, self->size.y, self->size.z);
    beastBoxesTo(self);
}

/* @implements ov0:020EA114 ds beastDestroy */
Beast *beastDestroy(Beast *self)
{
    *(void **) self = vtBeast;
    self->vtDrawable = vtBeastPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020EA148 ds beastDelete */
Beast *beastDelete(Beast *self)
{
    *(void **) self = vtBeast;
    self->vtDrawable = vtBeastPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020EA184 ds beastActivate */
void beastActivate(Beast *self)
{
    self->walking = 1;
}

/* @implements ov0:020EA18C ds beastFindPath */
void beastFindPath(Beast *self)
{
    splineStartAtId(&self->path, self->setup->path, gSetups, 10);
}

/* @implements ov0:020EA1A8 ds beastWalk */
void beastWalk(Beast *self)
{
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
    self->distance += self->speed;
}

/* @implements ov0:020EA1E0 ds beastBoxesFrom
   the balls' way in this frame begins where they stood */
void beastBoxesFrom(Beast *self)
{
    for (s32 i = 0; i < BEAST_FEET; i++) {
        self->footBoxes[i].from.x = self->feet[i].x;
        self->footBoxes[i].from.y = self->feet[i].y;
        self->footBoxes[i].from.z = self->feet[i].z;
    }
    if (gVehicle == 2) {
        self->bodyBox.from.x = self->pos.x;
        self->bodyBox.from.y = self->pos.y;
        self->bodyBox.from.z = self->pos.z;
        self->bodyBox.from.y += 0x1333;
        self->headBox.from.x = self->head.x;
        self->headBox.from.y = self->head.y;
        self->headBox.from.z = self->head.z;
    }
}

/* @implements ov0:020EA268 ds beastBoxesTo
   and ends where they stand now */
void beastBoxesTo(Beast *self)
{
    for (s32 i = 0; i < BEAST_FEET; i++) {
        self->footBoxes[i].to.x = self->feet[i].x;
        self->footBoxes[i].to.y = self->feet[i].y;
        self->footBoxes[i].to.z = self->feet[i].z;
    }
    if (gVehicle == 2) {
        self->bodyBox.to.x = self->pos.x;
        self->bodyBox.to.y = self->pos.y;
        self->bodyBox.to.z = self->pos.z;
        self->bodyBox.to.y += 0x1333;
        self->headBox.to.x = self->head.x;
        self->headBox.to.y = self->head.y;
        self->headBox.to.z = self->head.z;
    }
}

/* @implements ov0:020EA2F0 ds beastSetFoot */
void beastSetFoot(Beast *self, s32 foot, const Mtx43 *bone)
{
    self->feet[foot].x = bone->m[3][0];
    self->feet[foot].y = bone->m[3][1];
    self->feet[foot].z = bone->m[3][2];
    MTX_MultVec43(&self->feet[foot], &self->matrix, &self->feet[foot]);
    self->feet[foot].y -= 0x800;
}

/* @implements ov0:020EA330 ds beastSetHead */
void beastSetHead(Beast *self, const Mtx43 *bone)
{
    self->head.x = bone->m[3][0];
    self->head.y = bone->m[3][1];
    self->head.z = bone->m[3][2];
    MTX_MultVec43(&self->head, &self->matrix, &self->head);
}

/* @implements ov0:020EA35C ds beastDraw
   the shadow, then the model; its display list is kept from the first time on */
void beastDraw(Beast *self, ArenaEye *view)
{
    GXDLInfo list;
    ArenaLight light;
    ArenaShadow *shadow;

    drawListBegin(&list);
    textureGetState((Texture *) self->light, (TextureState *) &light);
    shadow = (ArenaShadow *) stackAlloc(0xD30);
    shadow->polygon = 0x3C;
    shadowDraw(gGround->ground, shadow, 0, &self->pos, self->shadowSize, &light, &list, 0, 0);
    stackFree(shadow);
    modelPose(&self->model, &self->anim, &view->eye, &self->matrix, &list, 0);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listBytes, &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements ov0:020EA414 ds beastPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void beastPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =beastDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
