/* flatprop.cpp: things of a course that are a flat picture turned to the view: plants, the flame of a torch, and a jet
   of water that shoots up now and then with a sound. Which one it is, its kind tells. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

enum { FLAT_FIRST = 0x2F, FLAT_JET = 0x53, FLAT_TORCH = 0x5B };

typedef struct { u8 pad00[0x24]; } FlatTexture;
typedef struct { u8 pad00[0xC]; Vec pos; } FlatView;

struct FlatProp : VisibleObject {
    u8 picture[0xC];                            /* 78 */
    fx32 width, height;                         /* 84, 88 */
    u32 drawFlags;                              /* 8C: how billboardDraw draws it */
    _Bool hasFrames;                             /* 90: it is drawn from frames, not from the picture */
    u8 pad91[3];
    u8 frames[0xC];                             /* 94 */
    s16 frame;                                  /* A0: -1 while the jet rests */
};

extern u8 vtFlatProp[], vtFlatPropPart[];

extern void billboardSetColour(u16 colour);
extern void billboardDraw(Vec *eye, GXDLInfo *info, Vec *pos, fx32 width, fx32 height, s32 a, FlatTexture *texture);
extern void billboardLoad(void *picture, s32 file, s32 a);
extern void billboardDrawAt(void *picture, void *view, GXDLInfo *info, Vec *pos);
extern void texFlipInit(void *frames, s32 file, BOOL inVram);
extern void texFlipSetFrame(void *frames, FlatTexture *out, s32 frame);
extern void texFlipDestroy(void *frames);

/* @implements main:0202E274 ds flatPropStart */
void flatPropStart(FlatProp *self)
{
    s32 file;
    s32 animA = -1, animB = -1;
    fx32 size;
    Vec middle;

    self->hasFrames = 0;
    size = 0x1000;
    file = -1;
    switch (self->kind) {
    case 0x5B:
        file = 0x475;
        texFlipInit(self->frames, assetGet(0xB38), FALSE);
        self->hasFrames = 1;
        self->frame = 0;
        break;
    case 0x8E:
        file = 0x387;
        animA = 0x858;
        animB = 0xB9D;
        break;
    case 0x8B:
        animA = 0x807;
        file = 0x47A;
        animB = 0x80E;
        break;
    case 0xBA:
        file = 0x44D;
        break;
    case 0x53:
        file = 0x870;
        texFlipInit(self->frames, assetGet(0x997), FALSE);
        self->hasFrames = 1;
        self->frame = -1;
        size = ((s32 *) self->setup)[5];
        break;
    case 0x2F:
        file = 0x895;
        break;
    case 0x30:
        file = 0x897;
        break;
    case 0x31:
        file = 0x896;
        break;
    case 0x32:
        file = 0x898;
        break;
    case 0x33:
        file = 0x89F;
        break;
    case 0x34:
        file = 0x8A0;
        break;
    }
    billboardLoad(self->picture, assetGet(file), 4);
    self->width = FX_MulFunc(self->width, size);
    self->height = FX_MulFunc(self->height, size);
    self->drawFlags = 24;
    objectCopyVec(&middle, &self->pos);
    middle.y += self->height / 2;
    solidObjectSetBox(self, &middle, self->width, self->height, self->width);
    if (animA != -1 && animB != -1)
        mapAdd(self, animA, animB, 0, 0);
}

/* @implements main:0202E418 ds flatPropUpdate
   the jet: one in forty frames it begins, fourteen pictures at half speed. The torch: sixteen without end */
void flatPropUpdate(FlatProp *self)
{
    if (self->kind == FLAT_JET) {
        if (self->frame >= 0 || objectRandom(40) == 0) {
            if (gFrame & 1) {
                if (self->frame == -1) {
                    s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x4C9000, 3);

                    if (volume > 0)
                        soundPlaySimple(0x45, volume, 2, 0);
                }
                self->frame++;
            }
            if (self->frame >= 14)
                self->frame = -1;
        }
    } else if (self->kind == FLAT_TORCH) {
        self->frame++;
        if (self->frame == 16)
            self->frame = 0;
    }
}

/* @implements main:0202E4DC ds flatPropDestroy */
FlatProp *flatPropDestroy(FlatProp *self)
{
    *(void **) self = vtFlatProp;
    self->vtDrawable = vtFlatPropPart;
    if (self->hasFrames)
        texFlipDestroy(self->frames);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202E50C ds flatPropDelete */
FlatProp *flatPropDelete(FlatProp *self)
{
    *(void **) self = vtFlatProp;
    self->vtDrawable = vtFlatPropPart;
    if (self->hasFrames)
        texFlipDestroy(self->frames);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202E544 ds flatPropDestroyBase */
FlatProp *flatPropDestroyBase(FlatProp *self)
{
    *(void **) self = vtFlatProp;
    self->vtDrawable = vtFlatPropPart;
    if (self->hasFrames)
        texFlipDestroy(self->frames);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202E574 ds flatPropDraw */
void flatPropDraw(FlatProp *self, FlatView *view)
{
    GXDLInfo info;

    if (self->kind == FLAT_JET && self->frame == -1)
        return;
    drawListBegin(&info);
    if (self->hasFrames) {
        FlatTexture texture;

        texFlipSetFrame(self->frames, &texture, self->frame);
        billboardSetColour(0x2BFF);
        billboardDraw(&view->pos, &info, &self->pos, self->width, self->height, self->drawFlags, &texture);
    } else {
        billboardDrawAt(self->picture, view, &info, &self->pos);
    }
    billboardSetColour(0x7FFF);
    drawListEnd(&info);
}

/* @implements main:0202E600 ds flatPropDrawFromDrawable
   the same, called through the drawable part, 0x48 bytes into the object */
asm void flatPropDrawFromDrawable(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =flatPropDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
