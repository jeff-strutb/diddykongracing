/* sprite.h: a sprite: a picture put together from hardware objects, on either screen, and a list of them. */
#ifndef DS_SPRITE_H
#define DS_SPRITE_H
#include "ds.h"

/* A sprite file. Offsets in an animation are from its own start, those of the animations from the start of the file. */
typedef struct SpriteFile {
    u16 palette;                    /* 0: a file */
    u8 animations;                  /* 2 */
    u8 bigPalette;                  /* 3: 256 colours */
    u16 tiles;                      /* 4: of the biggest frame */
    u16 pad6;
    s32 animationAt[1];             /* 8: as many as there are */
} SpriteFile;
typedef struct SpriteFrame {
    u16 imageAt, objsAt;            /* 0, 2 */
    u16 objs;                       /* 4 */
    u16 bytes;                      /* 6: of the picture */
} SpriteFrame;
typedef struct SpriteAnimation {
    u8 frames;                      /* 0 */
    u8 unread;                      /* 1 */
    u16 tiles;                      /* 2 */
    SpriteFrame frame[1];           /* 4 */
} SpriteAnimation;
typedef struct SpriteObj {
    s16 x, y;                       /* 0, 2: from the object before it */
    u8 tiles;                       /* 4: of 32 bytes */
    u8 shape;                       /* 5: 0 to 11; bits 0 and 1 the size, 2 and 3 square, wide or tall */
    u16 unread;                     /* 6 */
} SpriteObj;

enum {
    SPRITE_FLIP_X = 1, SPRITE_FLIP_Y = 2,
    SPRITE_BLEND = 0x4, SPRITE_WINDOW = 0x8, SPRITE_MOSAIC = 0x10, SPRITE_BIG_PALETTE = 0x20,   /* bits 8 to 13 of the object */
    SPRITE_HIDDEN = 0x40,
    SPRITE_PACKED = 0x1000,         /* the pictures of its file are compressed */
    SPRITE_REMOVED = 0x2000,        /* its list deletes it */
    SPRITE_CHANGED = 0x4000,        /* its objects have to be made anew */
    SPRITE_NEW_IMAGE = 0x8000,      /* and its picture sent */
    SPRITE_ONCE = 0x10000,          /* drawn one time, then deleted */
    SPRITE_SCALED = 0x40000, SPRITE_TURNED = 0x80000,
    SPRITE_NEVER_OUTSIDE = 0x100000,
    SPRITE_BLINKED_OFF = 0x200000,
    SPRITE_OWNS_FILE = 0x400000
};

struct Sprite {
    virtual void destroy();
    virtual void del();
    virtual void measure(s32 *x, s32 *y, s32 *width, s32 *height);
    virtual void moveTo(fx32 x, fx32 y);
    virtual void remove();
    Sprite *prev, *next;            /* 4, 8 */
    s16 wantedPalette;              /* C: a file it changes to before the next drawing; -1 none */
    u16 angle;                      /* E */
    s32 tiles;                      /* 10: its place in video memory; -1 none */
    s16 scaleX, scaleY;             /* 14, 16 */
    SpriteFile *file;               /* 18 */
    s8 palette;                     /* 1C: one of 16; -1 none */
    u8 animation;                   /* 1D */
    s8 unread;                      /* 1E: put to -1 */
    u8 order;                       /* 1F: in its list */
    u8 priority;                    /* 20 */
    u8 ended;                       /* 21: the animation came to its end */
    u8 objCount;                    /* 22 */
    u32 *objs;                      /* 24: where its objects lie in the memory of the screen's objects; 0 nowhere */
    s32 screen;                     /* 28: 0 main, 1 sub */
    s16 fileNo;                     /* 2C */
    u16 blink;                      /* 2E */
    fx32 x, y;                      /* 30, 34 */
    s16 lastX, lastY;               /* 38, 3A */
    u32 flags;                      /* 3C */
    fx32 frame;                     /* 40 */
};                                  /* 0x44 */

typedef struct SpriteList {
    Sprite *first, *last;
    s16 count;
} SpriteList;

extern "C" {
Sprite *spriteInit(Sprite *self);
Sprite *spriteInit2(Sprite *self);
Sprite *spriteDestroy2(Sprite *self);
void spriteSetFile(Sprite *self, s32 file);
void spriteUseFile(Sprite *self, SpriteFile *file);
void spriteGetPlace(Sprite *self, s32 *x, s32 *y);
void spriteSetFlags(Sprite *self, u32 flags);
void spriteClearFlags(Sprite *self, u32 flags);
void spriteSetScreen(Sprite *self, s32 screen);
void spriteSetPriority(Sprite *self, s32 priority);
void spriteSetSize(Sprite *self, s32 x, s32 y, u16 angle);
void spriteSetFrame(Sprite *self, s32 frame);
void spriteSetPaletteSlot(Sprite *self, s32 slot);
s32 spriteTileBytes(Sprite *self);
void spriteMoveTo(Sprite *self, fx32 x, fx32 y);
void spriteDraw(Sprite *self);
Sprite *spriteListAdd(SpriteList *self, s32 file, s32 palette, s32 screen);
void spriteListPush(SpriteList *self, Sprite *sprite);
void spriteListPutBefore(SpriteList *self, Sprite *sprite, Sprite *at);
void spriteListPutAfter(SpriteList *self, Sprite *sprite, Sprite *at);
void spriteListTake(SpriteList *self, Sprite *sprite);
void spriteListEmpty(SpriteList *self);
void spriteListAppend(SpriteList *self, Sprite *sprite);

s32 objShapeWidth(s32 shape);
s32 objShapeHeight(s32 shape);
SpriteFile *spriteFileMake(s32 width, s32 height, BOOL bigPalette, void **pixels);
SpriteFile *spriteFileGet(s32 file);
s32 objShapeOf(s32 width, s32 height);
void spriteObjSet(SpriteObj *self, s32 x, s32 y, s32 width, s32 height);
SpriteObj *spriteFrameObjs(SpriteAnimation *animation, SpriteFrame *frame);
SpriteAnimation *spriteFileAnimation(SpriteFile *self, s32 index);
SpriteFrame *spriteAnimationFrame(SpriteAnimation *self, s32 index);
}
#endif
