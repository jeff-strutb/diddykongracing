/* cornerCursor.cpp: four corners that stand round what is chosen and breathe, one dot in every other frame. */
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

extern "C" {
#define SPRITE_FLIP_X 1
#define SPRITE_FLIP_Y 2
#define SPRITE_HIDDEN 0x40

extern s32 gFrame;                          /* the frame counter */
extern void *gSprites;                        /* the sprites */
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 order, s32 priority);
s32 objGetPriority(void);
void cornerCursorInit(CornerCursor *self, s32 screen);

/* @implements ov2:020FE8C8 ds cornerCursorInitTop */
void cornerCursorInitTop(CornerCursor *self) {
    cornerCursorInit(self, 0);
}

/* @implements ov2:020FE8D4 ds cornerCursorInit */
void cornerCursorInit(CornerCursor *self, s32 screen) {
    for (s32 i = 0; i < 4; i++) {
        self->corners[i] = spriteListAddAt(gSprites, 0x129B, 0x1298, 0, 0, screen);
        spriteListSetOrder(gSprites, self->corners[i], 0x50, objGetPriority());
    }
    spriteSetFlags(self->corners[1], SPRITE_FLIP_X);
    spriteSetFlags(self->corners[2], SPRITE_FLIP_Y);
    spriteSetFlags(self->corners[3], SPRITE_FLIP_X | SPRITE_FLIP_Y);
}

/* @implements ov2:020FE938 ds cornerCursorDestroy */
void cornerCursorDestroy(CornerCursor *self) {
    for (s32 i = 0; i < 4; i++) {
        if (self->corners[i]) {
            self->corners[i]->release();
            self->corners[i] = NULL;
        }
    }
}

/* @implements ov2:020FE958 ds cornerCursorHide */
void cornerCursorHide(CornerCursor *self) {
    for (s32 i = 0; i < 4; i++)
        spriteSetFlags(self->corners[i], SPRITE_HIDDEN);
}

/* @implements ov2:020FE974 ds cornerCursorShow */
void cornerCursorShow(CornerCursor *self) {
    for (s32 i = 0; i < 4; i++)
        spriteClearFlags(self->corners[i], SPRITE_HIDDEN);
}

/* @implements ov2:020FE990 ds cornerCursorUpdate */
void cornerCursorUpdate(CornerCursor *self, s32 x, s32 y, s32 width, s32 height) {
    if (gFrame & 1)
        self->frame++;
    if (self->frame == 4)
        self->frame = 0;
    s32 out = self->frame;
    fx32 top = (y - out) << 12;
    fx32 left = (x - out) << 12;
    self->corners[0]->moveTo(left, top);
    fx32 right = (out + (x + width)) << 12;
    self->corners[1]->moveTo(right, top);
    fx32 bottom = (out + (y + height)) << 12;
    self->corners[2]->moveTo(left, bottom);
    self->corners[3]->moveTo(right, bottom);
}
}
