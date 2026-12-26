/* guideArrow.cpp: the arrow at the top of the screen that points to where the player is to go. When it is no longer needed
   it shrinks away within 15 frames. */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define ARROW_SIZE 0x4CD
#define ARROW_FRAMES 15

typedef struct { u8 pad00[0x20]; Vec pos; } Placed;
typedef struct { u8 pad00[0x28]; Vec pos; u8 pad34[4]; fx32 angle; } Cameras;

typedef struct {
    const void *vt;                             /* 000 */
    u8 pad004[0x1C];
    Vec pos, scale, rot;                        /* 020 */
    u8 pad044[4];
    const void *vtDrawable;                     /* 048 */
    u8 pad04C[0x22];
    u8 seen;                                    /* 06E */
    u8 pad06F[9];
    u8 model[0x10C];                            /* 078 */
    s32 turnOrder;                               /* 184 */
    Vec target;                                 /* 188 */
    s32 left;                                   /* 194: frames until it is gone, 0 it stays */
} GuideArrow;

extern const u8 vtGuideArrow[], vtGuideArrowPart[];
extern Cameras *gCameras;

void objectKill(void *self);
void solidObjectDestroy2(void *self);
void modelLoad(void *model, s32 file);
void modelDestroy(void *model);
void objectFree(void *self);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);

/* @implements main:02042AD4 ds guideArrowStart */
void guideArrowStart(GuideArrow *self) {
    self->seen |= 8;
    modelLoad(self->model, 0x14D6);
    placedSetScale(self, ARROW_SIZE, ARROW_SIZE, ARROW_SIZE);
    placedSetPos(self, 0x80000, 0xAA000, 0);
    self->turnOrder = 1;
    placedSetRot(self, 0x14000, 0, 0);
}

/* @implements main:02042B2C ds guideArrowUpdate */
void guideArrowUpdate(GuideArrow *self) {
    const Vec *eye = &gCameras->pos;
    fx32 angle = -(FX_Atan2Idx(self->target.z - eye->z, self->target.x - eye->x) << 4) - 0x40000 - gCameras->angle;

    self->rot.y = angleLerp(self->rot.y, angle, 0x19A);
    if (self->left) {
        fx32 size = FX_MulFunc(ARROW_SIZE, FX_Div(self->left, ARROW_FRAMES));
        placedSetScale(self, size, size, size);
        self->left--;
        if (self->left == 0)
            objectKill(self);
    }
}

/* @implements main:02042BB4 ds guideArrowPointAt */
void guideArrowPointAt(GuideArrow *self, Placed *object) {
    const Vec *pos = &object->pos;

    self->target.x = pos->x;
    self->target.y = pos->y;
    self->target.z = pos->z;
}

/* @implements main:02042BD4 ds guideArrowEnd */
void guideArrowEnd(GuideArrow *self) {
    self->left = ARROW_FRAMES;
}

/* @implements main:02042BE0 ds guideArrowDestroy */
GuideArrow *guideArrowDestroy(GuideArrow *self) {
    self->vt = vtGuideArrow;
    self->vtDrawable = vtGuideArrowPart;
    modelDestroy(self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02042C08 ds guideArrowDelete */
GuideArrow *guideArrowDelete(GuideArrow *self) {
    self->vt = vtGuideArrow;
    self->vtDrawable = vtGuideArrowPart;
    modelDestroy(self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

}
