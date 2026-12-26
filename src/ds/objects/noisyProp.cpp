/* noisyProp.cpp: three kinds of things that stand in a level and make a sound: 88 a picture laid
   over the ground, 89 and 8A models with parts that turn without end. */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define PROP_PICTURE 0x88
#define PROP_TURNING 0x89
#define PROP_TURNING2 0x8A

typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } PropModel;             /* 24 */
typedef struct { u8 f00[0x24]; } PropLight;
typedef struct { u8 pad00[0xC]; Vec eye; } PropView;
typedef struct { s32 f00; void *ground; } PropCourse;
typedef struct { u8 pad00[8]; Vec pos; s32 angle; } PropSetup;

/* the triangles of the ground around it */
typedef struct {
    void *filter;                               /* 00 */
    u16 max, count;                             /* 04 */
    u32 f08, f0C;
    u8 triangles[10][0x38];                     /* 10 */
} PropGround;

typedef struct {
    const void *vt;                             /* 000 */
    s32 f04, f08;
    s32 kind;                                   /* 00C */
    s32 id;                                     /* 010 */
    PropSetup *setup;                           /* 014 */
    u8 pad018[8];
    Vec pos, scale, rot;                        /* 020 */
    u8 pad044[4];
    const void *vtDrawable;                     /* 048 */
    u8 pad04C[0x20];
    s16 list;                                   /* 06C: the display list, -1 none yet */
    u8 pad06E[0xA];
    u8 picture[8];                              /* 078 */
    void *light;                                /* 080 */
    void *colour;                               /* 084 */
    u8 pad088[8];
    PropModel model;                            /* 090 */
    Mtx43 matrix;                               /* 0B4 */
    u8 body[0x28];                              /* 0E4 */
    u32 bodyFlags;                              /* 10C */
    u8 pad110[0x18];
    fx32 time;                                  /* 128: of the turning, 32 frames */
    PropGround ground;                          /* 12C */
} NoisyProp;

extern const u8 vtNoisyProp[], vtNoisyPropPart[];
extern void *gColliders;
extern PropCourse *gGround;

BOOL areaTreeFindGround(void *ground, Vec *from, Vec *to, s32 a, s32 b, void *hit);
void areaTreeCollectNear(void *ground, Vec *at, fx32 radius, PropGround *triangles, s32 a);
void surfaceHitsInit(PropGround *triangles, s32 max, void (*filter)(void));
void drawListBegin(GXDLInfo *list);
void drawListEnd(GXDLInfo *list);
void keptListBegin(s32 size, s16 *id, GXDLInfo *list);
void keptListDraw(s32 id);
void keptListEnd(s32 id, GXDLInfo *list);
void shadowDrawOn(void *ground, void *triangles, s32 count, void *colour, Vec *at, Vec *turn, PropLight *light, GXDLInfo *list);
s32 shadowListSize(s32 triangles);
s32 assetGet(s32 file);
void objectSetBody(void *self, void *body, s32 kind, fx32 radius);
void solidObjectDestroy2(void *self);
void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
void billboardLoad(void *model, s32 file, s32 a);
void modelLoad(PropModel *model, s32 file);
void modelDestroy(PropModel *model);
void modelFinish(PropModel *model, GXDLInfo *list);
void modelBegin(PropModel *model, Vec *eye, Mtx43 *matrix, GXDLInfo *list);
void modelSlideTexture(PropModel *model, GXDLInfo *list, s32 a, fx32 time);
void textureGetState(void *light, PropLight *out);
void colliderListAdd(void *bodies, void *body);
void heapInit(s32 a, s32 b);
void objectFree(void *self);
BOOL freezeIsOn(void);
void mapAdd(void *self, s32 sound, s32 a, s32 b, s32 c);
void surfaceForProp(void);
void mtxScaledZ(fx32 s, const Mtx43 *m, Vec *out);
void placedGetMtx(void *self, Mtx43 *m);

/* @implements main:0203DE5C ds noisyPropStart */
void noisyPropStart(NoisyProp *self) {
    s32 file = -1;
    s32 sound = -1;
    s32 range = -1;
    s32 shape;
    fx32 radius;

    switch (self->kind) {
    case PROP_PICTURE:
        self->rot.y = self->setup->angle;
        file = 0x41B;
        sound = 0x758;
        range = 0x1283;
        break;
    case PROP_TURNING2:
        self->rot.y = self->setup->angle;
        file = 0x375;
        sound = 0x759;
        range = 0x1283;
        break;
    case PROP_TURNING:
        self->rot.y = self->setup->angle;
        file = 0x3FD;
        sound = 0x759;
        range = 0x1283;
        break;
    }
    switch (self->kind) {
    case PROP_PICTURE:
        billboardLoad(self->picture, assetGet(file), 4);
        self->pos.y += 0x4CD;
        areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, NULL);
        surfaceHitsInit(&self->ground, 10, surfaceForProp);
        areaTreeCollectNear(gGround->ground, &self->pos, 0x400, &self->ground, 1);
        break;
    case PROP_TURNING:
    case PROP_TURNING2:
        modelLoad(&self->model, file);
        break;
    }
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0x199A, 0x199A, 0x199A);
    if (sound != -1 && range != -1)
        mapAdd(self, sound, range, 1, 0);
    shape = 0;
    radius = 0;
    switch (self->kind) {
    case PROP_PICTURE:
        shape = 8;
        radius = 0x800;
        break;
    case PROP_TURNING:
        shape = 10;
        radius = 0xB33;
        break;
    case PROP_TURNING2:
        shape = 9;
        radius = 0x99A;
        break;
    }
    objectSetBody(self, self->body, shape, radius);
    self->bodyFlags |= 2;
    colliderListAdd(gColliders, self->body);
}

/* @implements main:0203DFC8 ds noisyPropUpdate */
void noisyPropUpdate(NoisyProp *self) {
}

/* @implements main:0203DFCC ds noisyPropDestroy */
NoisyProp *noisyPropDestroy(NoisyProp *self) {
    self->vt = vtNoisyProp;
    self->vtDrawable = vtNoisyPropPart;
    if (self->kind == PROP_TURNING || self->kind == PROP_TURNING2)
        modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0203DFFC ds noisyPropDelete */
NoisyProp *noisyPropDelete(NoisyProp *self) {
    self->vt = vtNoisyProp;
    self->vtDrawable = vtNoisyPropPart;
    if (self->kind == PROP_TURNING || self->kind == PROP_TURNING2)
        modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0203E030 ds noisyPropDraw
   the first time the display list is made and kept; the parts that turn are drawn anew each frame */
void noisyPropDraw(NoisyProp *self, PropView *view) {
    GXDLInfo list;
    PropLight light;

    if (self->kind != PROP_PICTURE) {
        drawListBegin(&list);
        placedGetMtx(self, &self->matrix);
        modelSlideTexture(&self->model, &list, 0, self->time);
        modelBegin(&self->model, &view->eye, &self->matrix, &list);
        if (!freezeIsOn())
            self->time = (self->time + 0x2000) & 0x1FFFF;
        drawListEnd(&list);
    }
    if (self->list == -1) {
        if (self->kind == PROP_PICTURE) {
            keptListBegin(shadowListSize(10), &self->list, &list);
            textureGetState(self->light, &light);
            shadowDrawOn(gGround->ground, self->ground.triangles, (s16) self->ground.count, self->colour, &self->pos, &self->rot, &light, &list);
            keptListEnd(self->list, &list);
        } else {
            keptListBegin(self->model.listSize, &self->list, &list);
            modelFinish(&self->model, &list);
            keptListEnd(self->list, &list);
        }
    }
    keptListDraw(self->list);
}

/* @implements main:0203E130 ds noisyPropGetAhead */
void noisyPropGetAhead(NoisyProp *self, Vec *out) {
    mtxScaledZ(-0x1000, &self->matrix, out);
}

/* @implements main:0203E148 ds noisyPropPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void noisyPropPartDraw(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =noisyPropDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0203E164 ds heapsStart */
void heapsStart(void) {
    heapInit(0, 0);
}

}
