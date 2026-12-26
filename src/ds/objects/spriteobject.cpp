/* spriteobject.cpp: an object that is one flat picture turned to the camera: balloons far off, smoke, small signs. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

extern u8 vtSpriteObject[], vtSpriteObjectPart[];

extern void drawListBegin(GXDLInfo *info);
extern void drawListEnd(GXDLInfo *info);
extern ModelFile *assetGet(s32 number);
extern void objectFree(void *p);

/* @implements main:0200EBCC ds spriteObjectInit */
SpriteObject *spriteObjectInit(SpriteObject *self) {
    solidObjectInit(self);
    *(void **) self = vtSpriteObject;
    self->part.vt = vtSpriteObjectPart;
    self->sin = 0;
    self->cos = FX_ONE;
    return self;
}

/* @implements main:0200EBFC ds spriteObjectDestroy */
SpriteObject *spriteObjectDestroy(SpriteObject *self) {
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0200EC08 ds spriteObjectDelete */
SpriteObject *spriteObjectDelete(SpriteObject *self) {
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0200EC1C ds spriteObjectDestroy2 */
SpriteObject *spriteObjectDestroy2(SpriteObject *self) {
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0200EC28 ds spriteObjectUpdate */
void spriteObjectUpdate(SpriteObject *self) {
}

/* @implements main:0200EC2C ds spriteObjectDraw
   the picture's size is changed only for the drawing */
void spriteObjectDraw(SpriteObject *self, void *view) {
    GXDLInfo info;
    BOOL scaled = FALSE;
    fx32 width, height;

    drawListBegin(&info);
    if (self->scale.x != FX_ONE || self->scale.y != FX_ONE) {
        width = self->picture.width;
        height = self->picture.height;
        self->picture.width = width * self->scale.x >> 12;
        scaled = TRUE;
        self->picture.height = self->picture.height * self->scale.y >> 12;
    }
    billboardDrawTurnedAt(&self->picture, view, &info, &self->pos, self->sin, self->cos);
    if (scaled) {
        self->picture.width = width;
        self->picture.height = height;
    }
    drawListEnd(&info);
}

/* @implements main:0200ECB0 ds spriteObjectSetAsset
   its place is the lower edge of the picture */
void spriteObjectSetAsset(SpriteObject *self, s32 number) {
    billboardLoad(&self->picture, assetGet(number), 4);
    vecSet(&self->middle, self->pos.x, (self->picture.height >> 1) + self->pos.y, self->pos.z);
    solidObjectSetBox(self, &self->middle, self->picture.width, self->picture.height, self->picture.width);
}

#ifndef DS_NO_ASM

/* @implements main:0200ED04 ds spritePartDraw
   spriteObjectDraw, called with the part */
asm void spritePartDraw(ObjectPart *part, void *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =spriteObjectDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

#else

void spritePartDraw(ObjectPart *part, void *view) {
    spriteObjectDraw((SpriteObject *) ((u8 *) part - 0x48), view);
}

#endif

}
