/* explosion.cpp: an explosion: one picture that is shown in 14 frames, with its sound, and is gone. */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define EXPLOSION_FRAMES 14
#define EXPLOSION_HEARD 0x4C9000                    /* how far it is heard */

typedef struct { u8 pad00[0x10]; Vec pos; } Camera;
typedef struct { Camera *camera; } Cameras;
typedef struct { u8 pad00[0xC]; Vec eye; } ExplosionView;
typedef struct { u8 bytes[0xC]; } ExplosionSprite;
typedef struct { u8 bytes[0x24]; } ExplosionPicture;

typedef struct {
    const void *vt;                             /* 00 */
    u8 pad04[0x1C];
    Vec pos;                                    /* 20 */
    u8 pad2C[0x1C];
    const void *vtDrawable;                     /* 48 */
    u8 pad4C[0x2C];
    u8 picture[0xC];                            /* 78 */
    fx32 width, height;                         /* 84 */
    u32 drawFlags;                              /* 8C: how billboardDraw draws it */
    ExplosionSprite sprite;                         /* 90 */
    s16 frame;                                  /* 9C: -1 over */
} Explosion;

extern const u8 vtExplosion[], vtExplosionPart[];
extern Cameras *gCameras;

void drawListBegin(GXDLInfo *list);
void drawListEnd(GXDLInfo *list);
void billboardDraw(Vec *eye, GXDLInfo *list, Vec *pos, fx32 width, fx32 height, u32 flags, ExplosionPicture *picture);
s32 assetGet(s32 file);
void objectKill(void *self);
void solidObjectDestroy2(void *self);
void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
void billboardLoad(void *picture, s32 file, s32 a);
void texFlipInit(ExplosionSprite *sprite, s32 file, BOOL inVram);
void texFlipSetFrame(ExplosionSprite *sprite, ExplosionPicture *out, s32 frame);
void texFlipDestroy(ExplosionSprite *sprite);
s32 soundPlaySimple(s16 sound, s32 volume, u8 priority, s32 x);
s32 soundGetVolumeAt(s32 volume, Vec *pos, Vec *ear, fx32 range, s32 x);
void objectFree(void *self);

/* @implements main:02042EE0 ds explosionStart */
void explosionStart(Explosion *self) {
    Vec middle;
    s32 volume;

    billboardLoad(self->picture, assetGet(0x870), 4);
    texFlipInit(&self->sprite, assetGet(0x997), FALSE);
    self->frame = 0;
    self->width = FX_MulFunc(self->width, 0x2000);
    self->height = FX_MulFunc(self->height, 0x2000);
    self->drawFlags = 0x18;
    middle.x = self->pos.x;
    middle.y = self->pos.y;
    middle.z = self->pos.z;
    middle.y += self->height >> 1;
    solidObjectSetBox(self, &middle, self->width, self->height, self->width);
    volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, EXPLOSION_HEARD, 3);
    if (volume > 0)
        soundPlaySimple(0x45, volume, 3, 0);
}

/* @implements main:02042FAC ds explosionUpdate */
void explosionUpdate(Explosion *self) {
    self->frame++;
    if (self->frame >= EXPLOSION_FRAMES) {
        self->frame = -1;
        objectKill(self);
    }
}

/* @implements main:02042FD0 ds explosionDestroy */
Explosion *explosionDestroy(Explosion *self) {
    self->vt = vtExplosion;
    self->vtDrawable = vtExplosionPart;
    texFlipDestroy(&self->sprite);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02042FF8 ds explosionDelete */
Explosion *explosionDelete(Explosion *self) {
    self->vt = vtExplosion;
    self->vtDrawable = vtExplosionPart;
    texFlipDestroy(&self->sprite);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02043024 ds explosionDraw */
void explosionDraw(Explosion *self, ExplosionView *view) {
    GXDLInfo list;
    ExplosionPicture picture;

    if (self->frame != -1) {
        drawListBegin(&list);
        texFlipSetFrame(&self->sprite, &picture, self->frame);
        billboardDraw(&view->eye, &list, &self->pos, self->width, self->height, self->drawFlags, &picture);
        drawListEnd(&list);
    }
}

/* @implements main:0204307C ds explosionPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void explosionPartDraw(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =explosionDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
