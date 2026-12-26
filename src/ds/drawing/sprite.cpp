/* sprite.cpp: a sprite. As long as nothing about it changes but its place, its objects of the frame before are copied and moved;
   otherwise they are made from the frame of its animation, plain, made smaller, or turned. A list draws all its sprites and
   deletes those that were removed. */
#include "ds.h"
#include "nitro.h"
#include "vram.h"
#include "objlists.h"
#include "sprite.h"
#include "text.h"
#include "textsprite.h"

extern "C" {

extern u8 vtSprite[];
extern u8 objTileShiftMain, objTileShiftSub;                 /* how many bytes a step of a picture's number is: 1 << 5 to 1 << 8 */

s32 fxWrap(s32 n, s32 low, s32 high);                    /* wraps */
s32 roundUpTo(s32 n, s32 unit);                             /* rounds up */
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void *objectNew(u32 size);
void *objectNewTagged(u32 size, s32 tag);
void objectFree(void *p);

#define NOWHERE ((fx32) 0xBDE31000)

static inline BOOL onMain(Sprite *self) { return self->screen == 0; }
static inline BOOL onSub(Sprite *self) { return self->screen == 1; }
static inline s32 tileStep(Sprite *self)
{
    return onSub(self) ? 1 << objTileShiftSub : 1 << objTileShiftMain;
}

static inline void moveToPixel(Sprite *self, s32 x, s32 y) { self->moveTo(x << 12, y << 12); }

/* @implements main:02012C2C ds spriteInit */
Sprite *spriteInit(Sprite *self)
{
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtSprite;
    spriteSetFile(self, -1);
    self->flags = SPRITE_CHANGED | SPRITE_NEW_IMAGE;
    self->tiles = -1;
    self->file = NULL;
    self->x = NOWHERE;
    self->y = NOWHERE;
    self->lastX = -1;
    self->lastY = -1;
    self->wantedPalette = -1;
    self->palette = -1;
    self->animation = 0;
    self->frame = 0;
    self->blink = 0;
    spriteSetSize(self, FX_ONE, FX_ONE, 0);
    self->order = 0x80;
    self->priority = objGetPriority();
    self->unread = -1;
    self->objs = NULL;
    self->ended = 0;
    return self;
}

/* @implements main:02012C9C ds spriteInit2 */
Sprite *spriteInit2(Sprite *self)
{
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtSprite;
    spriteSetFile(self, -1);
    self->flags = SPRITE_CHANGED | SPRITE_NEW_IMAGE;
    self->tiles = -1;
    self->file = NULL;
    self->x = NOWHERE;
    self->y = NOWHERE;
    self->lastX = -1;
    self->lastY = -1;
    self->wantedPalette = -1;
    self->palette = -1;
    self->animation = 0;
    self->frame = 0;
    self->blink = 0;
    spriteSetSize(self, FX_ONE, FX_ONE, 0);
    self->order = 0x80;
    self->priority = objGetPriority();
    self->unread = -1;
    self->objs = NULL;
    self->ended = 0;
    return self;
}

/* gives back its palette, its place in video memory, and its file if that is its own */
static inline void spriteRelease(Sprite *self)
{
    if (onMain(self) || objSharedScreens())
        objPaletteFree(self->palette);
    else
        objPaletteFreeSub(self->palette);
    if (self->tiles != -1) {
        s32 place;

        if (onMain(self) || objSharedScreens()) {
            place = self->tiles;
            vramFree(VRAM_MAIN_OBJ, place, spriteTileBytes(self));
        } else {
            place = self->tiles;
            vramFree(VRAM_SUB_OBJ, place, spriteTileBytes(self));
        }
        self->tiles = -1;
    }
    if (self->flags & SPRITE_OWNS_FILE) {
        heapFree(self->file);
        self->file = NULL;
    }
}

/* @implements main:02012D0C ds spriteDestroy */
Sprite *spriteDestroy(Sprite *self)
{
    *(void **) self = vtSprite;
    spriteRelease(self);
    return self;
}

/* @implements main:02012DA8 ds spriteDelete */
Sprite *spriteDelete(Sprite *self)
{
    *(void **) self = vtSprite;
    spriteRelease(self);
    objectFree(self);
    return self;
}

/* @implements main:02012E4C ds spriteDestroy2 */
Sprite *spriteDestroy2(Sprite *self)
{
    *(void **) self = vtSprite;
    spriteRelease(self);
    return self;
}

/* @implements main:02012EE8 ds spriteSetFile */
void spriteSetFile(Sprite *self, s32 file)
{
    self->fileNo = file;
    self->file = spriteFileGet(file);
    if (file == -1)
        return;
    if (self->file->bigPalette)
        spriteSetFlags(self, SPRITE_BIG_PALETTE);
    else
        spriteClearFlags(self, SPRITE_BIG_PALETTE);
}

/* @implements main:02012F1C ds spriteUseFile
   a sprite file in memory */
void spriteUseFile(Sprite *self, SpriteFile *file)
{
    self->file = file;
    self->fileNo = 0;
}

/* @implements main:02012F24 ds spriteGetPlace */
void spriteGetPlace(Sprite *self, s32 *x, s32 *y)
{
    *x = self->x >> 12;
    *y = self->y >> 12;
}

/* @implements main:02012F34 ds spriteSetFlags
   the first eight change its objects */
void spriteSetFlags(Sprite *self, u32 flags)
{
    u32 old = self->flags;

    self->flags |= flags;
    if ((u8) (self->flags ^ old))
        self->flags |= SPRITE_CHANGED;
}

/* @implements main:02012F54 ds spriteSetScreen */
void spriteSetScreen(Sprite *self, s32 screen)
{
    if (self->screen != screen) {
        self->screen = screen;
        spriteSetFlags(self, SPRITE_CHANGED);
    }
}

/* @implements main:02012F68 ds spriteClearFlags */
void spriteClearFlags(Sprite *self, u32 flags)
{
    u32 old = self->flags;

    self->flags &= ~flags;
    if ((u8) (self->flags ^ old))
        spriteSetFlags(self, SPRITE_CHANGED);
}

/* @implements main:02012F84 ds spriteSetPriority */
void spriteSetPriority(Sprite *self, s32 priority)
{
    if (priority != self->priority) {
        spriteSetFlags(self, SPRITE_CHANGED);
        self->priority = priority;
    }
}

/* @implements main:02012FA4 ds spriteFrameCount
   of the animation it plays */
s32 spriteFrameCount(Sprite *self)
{
    return spriteFileAnimation(self->file, self->animation)->frames;
}

/* @implements main:02012FB4 ds spriteSetSize */
void spriteSetSize(Sprite *self, s32 x, s32 y, u16 angle)
{
    if (self->scaleX != x || self->scaleY != y || self->angle != angle) {
        spriteSetFlags(self, SPRITE_CHANGED);
        self->scaleX = x;
        self->scaleY = y;
        self->angle = angle;
    }
}

/* @implements main:02012FE8 ds spriteSetAnimation
   the frame is taken for whole frames although it has a fraction already: the game's mistake */
void spriteSetAnimation(Sprite *self, s32 animation, fx32 frame)
{
    if (frame >> 12 != self->frame >> 12 || animation != self->animation) {
        spriteSetFlags(self, SPRITE_CHANGED | SPRITE_NEW_IMAGE);
        self->animation = animation;
        spriteSetFrame(self, frame);
    }
}

/* @implements main:02013018 ds spriteSetTime */
void spriteSetTime(Sprite *self, fx32 frame)
{
    if (frame >> 12 != self->frame >> 12) {
        spriteSetFlags(self, SPRITE_CHANGED | SPRITE_NEW_IMAGE);
        self->frame = frame;
    }
}

/* @implements main:02013034 ds spriteSetFrame */
void spriteSetFrame(Sprite *self, s32 frame)
{
    spriteSetTime(self, frame << 12);
}

/* @implements main:02013040 ds spriteSetPaletteSlot
   the slot is compared with files, the game's mistake: it costs no more than a drawing */
void spriteSetPaletteSlot(Sprite *self, s32 slot)
{
    if (slot == -1)
        return;
    if (self->palette == -1 || (onSub(self) && slot != objPaletteFileSub(self->palette)) ||
        ((onMain(self) || objSharedScreens()) && slot != objPaletteFile(self->palette))) {
        spriteSetFlags(self, SPRITE_CHANGED);
        self->palette = slot;
    }
}

/* @implements main:020130A0 ds spriteIsRemoved */
u32 spriteIsRemoved(Sprite *self)
{
    return self->flags & SPRITE_REMOVED;
}

/* @implements main:020130AC ds spriteIsOnce */
u32 spriteIsOnce(Sprite *self)
{
    return self->flags & SPRITE_ONCE;
}

/* @implements main:020130B8 ds spriteTileBytes
   the video memory its biggest frame needs. It counts the frames of every animation by those of the one it plays: the game's
   mistake */
s32 spriteTileBytes(Sprite *self)
{
    s32 unit = tileStep(self);
    s32 i, j;
    SpriteFrame *frame;
    s32 most;
    SpriteAnimation *animation;

    if (unit == 32)
        return self->file->tiles << 5;
    most = 0;
    for (i = 0; i < self->file->animations; i++) {
        animation = spriteFileAnimation(self->file, i);
        for (j = 0; j < spriteFileAnimation(self->file, self->animation)->frames; j++) {
            s32 size = 0;
            SpriteObj *obj;

            frame = spriteAnimationFrame(animation, j);
            obj = spriteFrameObjs(animation, frame);
            for (s32 k = 0; k < frame->objs; k++) {
                s32 bytes = obj->tiles << 5;

                if (bytes <= unit)
                    size += unit;
                else
                    size = roundUpTo(size + bytes, unit);
                obj++;
            }
            if (size > most)
                most = size;
        }
    }
    return most;
}

/* @implements main:020131A0 ds spritePlayOnce
   the animation goes on by so many frames and stays at its end */
void spritePlayOnce(Sprite *self, fx32 step)
{
    s32 old = self->frame >> 12;
    s32 frames = spriteFileAnimation(self->file, self->animation)->frames;

    if (frames > 1) {
        self->frame += step;
        if (step >= 0) {
            if (self->frame >= frames << 12) {
                spriteSetFrame(self, frames - 1);
                self->ended = 1;
            }
        } else if (self->frame < 0) {
            spriteSetFrame(self, 0);
            self->ended = 1;
        }
    }
    if (old != self->frame >> 12)
        spriteSetFlags(self, SPRITE_CHANGED | SPRITE_NEW_IMAGE);
}

/* @implements main:02013208 ds spriteBlink */
void spriteBlink(Sprite *self, s32 on, s32 off)
{
    self->blink++;
    self->blink = fxWrap(self->blink, 0, off + on - 1);
    if (self->blink < on)
        spriteClearFlags(self, SPRITE_BLINKED_OFF);
    else
        spriteSetFlags(self, SPRITE_BLINKED_OFF);
}

/* @implements main:02013240 ds spritePlay
   the same, over and over */
void spritePlay(Sprite *self, fx32 step)
{
    s32 old = self->frame >> 12;
    s32 frames = spriteFileAnimation(self->file, self->animation)->frames;

    if (frames > 1) {
        self->frame += step;
        if (step >= 0) {
            while (self->frame >= frames << 12)
                self->frame -= frames << 12;
        } else {
            while (self->frame < 0)
                self->frame += frames << 12;
        }
    }
    if (old != self->frame >> 12)
        spriteSetFlags(self, SPRITE_CHANGED | SPRITE_NEW_IMAGE);
}

/* @implements main:020132A4 ds spriteMoveTo */
void spriteMoveTo(Sprite *self, fx32 x, fx32 y)
{
    self->x = x;
    self->y = y;
}

void spritePutPlain(Sprite *self, s32 *x, s32 *y, SpriteObj *obj);
void spritePutSmall(Sprite *self, s32 *x, s32 *y, SpriteObj *obj);
void spritePutTurned(Sprite *self, s32 *x, s32 *y, SpriteObj *obj);
void spriteChangePalette(Sprite *self);
void spriteSendImage(Sprite *self, void *image, s32 size);

/* @implements main:020132AC ds spriteDraw */
void spriteDraw(Sprite *self)
{
    s32 x, y;
    s32 dx, dy;
    s32 count;
    BOOL outside;

    if (!spritesAllFresh && self->objs != NULL && self->scaleX == FX_ONE && self->scaleY == FX_ONE && self->angle == 0) {
        /* its objects of the frame before will do, unless something else changed */
    } else {
        spriteSetFlags(self, SPRITE_CHANGED);
    }
    if (!(self->flags & (SPRITE_HIDDEN | SPRITE_BLINKED_OFF))) {
        spriteGetPlace(self, &x, &y);
        dx = x - self->lastX;
        dy = y - self->lastY;
        self->lastX = x;
        self->lastY = y;
        outside = FALSE;
        if (!(self->flags & SPRITE_NEVER_OUTSIDE)) {
            outside = x < -128 || x > 384 || y < -32 || y > 224;
        }
    }
    if (self->flags & SPRITE_CHANGED) {
        s32 unit;
        SpriteAnimation *animation;
        SpriteObj *part;
        SpriteFrame *frame;
        s32 objs;

        if ((self->flags & (SPRITE_HIDDEN | SPRITE_BLINKED_OFF)) || outside)
            return;
        if (self->wantedPalette != -1)
            spriteChangePalette(self);
        frame = spriteAnimationFrame(animation = spriteFileAnimation(self->file, self->animation), self->frame >> 12);
        part = spriteFrameObjs(animation, frame);
        objs = frame->objs;
        self->objs = NULL;
        self->objCount = objs;
        if (self->angle == 0 && self->scaleX == FX_ONE && self->scaleY == FX_ONE) {
            spriteClearFlags(self, SPRITE_SCALED | SPRITE_TURNED);
            spritePutPlain(self, &x, &y, part);
        } else if (self->angle == 0 && self->scaleX <= FX_ONE && self->scaleY <= FX_ONE) {
            spriteClearFlags(self, SPRITE_TURNED);
            spriteSetFlags(self, SPRITE_SCALED);
            spritePutSmall(self, &x, &y, part);
        } else {
            spriteSetFlags(self, SPRITE_SCALED | SPRITE_TURNED);
            spritePutTurned(self, &x, &y, part);
        }
        if (self->flags & SPRITE_NEW_IMAGE) {
            s32 place;
            u8 *image;

            count = self->objCount;
            place = self->tiles;
            image = (u8 *) animation + frame->imageAt;
            part = spriteFrameObjs(animation, frame);
            unit = tileStep(self);
            if (unit == 32) {
                spriteSendImage(self, (u8 *) animation + frame->imageAt, frame->bytes);
            } else {
                do {
                    s32 bytes = part->tiles << 5;
                    BOOL packed = self->flags & SPRITE_PACKED ? TRUE : FALSE;

                    if (onMain(self))
                        objSendImage(image, place, bytes, packed);
                    else
                        objSendImageSub(image, place, bytes, packed);
                    image += bytes;
                    if (bytes <= unit)
                        place += unit;
                    else
                        place = roundUpTo(place + bytes, unit);
                    part++;
                } while (--count);
            }
        }
        spriteClearFlags(self, SPRITE_CHANGED | SPRITE_NEW_IMAGE | 0x20000);
    } else if (!(self->flags & (SPRITE_HIDDEN | SPRITE_BLINKED_OFF)) && !outside) {
        if (onMain(self))
            objRepeat(&self->objs, self->objCount, dx, dy);
        else
            objRepeatSub(&self->objs, self->objCount, dx, dy);
    } else {
        self->objs = NULL;
    }
}

/* @implements main:0201354C ds spriteDrawAt
   draws it once at another place and leaves it as it was */
void spriteDrawAt(Sprite *self, s32 x, s32 y, u32 flags)
{
    s32 oldX, oldY;
    s32 lastX, lastY;
    u32 *objs;
    u32 oldFlags;

    spriteGetPlace(self, &oldX, &oldY);
    lastX = self->lastX;
    lastY = self->lastY;
    oldFlags = self->flags;
    objs = self->objs;
    moveToPixel(self, x, y);
    spriteSetFlags(self, flags);
    spriteDraw(self);
    moveToPixel(self, oldX, oldY);
    self->flags = oldFlags;
    self->objs = objs;
    self->lastX = lastX;
    self->lastY = lastY;
}

/* @implements main:020135AC ds spriteDrawSizedAt
   the same with another size and angle */
void spriteDrawSizedAt(Sprite *self, s32 x, s32 y, s32 scaleX, s32 scaleY, u16 angle, u32 flags)
{
    s32 oldX, oldY;
    s32 lastX, lastY, oldScaleX, oldScaleY;
    s32 oldAngle;
    u32 *objs;
    u32 oldFlags;

    spriteGetPlace(self, &oldX, &oldY);
    lastX = self->lastX;
    lastY = self->lastY;
    oldFlags = self->flags;
    objs = self->objs;
    oldScaleX = self->scaleX;
    oldScaleY = self->scaleY;
    oldAngle = self->angle;
    moveToPixel(self, x, y);
    spriteSetSize(self, scaleX, scaleY, angle);
    spriteSetFlags(self, flags);
    spriteDraw(self);
    moveToPixel(self, oldX, oldY);
    self->flags = oldFlags;
    self->objs = objs;
    self->lastX = lastX;
    self->lastY = lastY;
    self->scaleX = oldScaleX;
    self->scaleY = oldScaleY;
    self->angle = oldAngle;
}

/* The three words of an object. */
#define OBJ_MODE(self) (((self)->flags & 0x3C) << 8)
#define OBJ_PICTURE(self) ((u16) ((self)->priority << 10 | (self)->palette << 12))
#define OBJ_SHAPE(shape) (((shape) & 0xC) << 12)
#define OBJ_SIZE(shape) ((u16) ((shape) << 14))
#define OBJ_SCALED 0x100
#define OBJ_DOUBLE 0x200
#define OBJ_FLIP_X 0x10000000
#define OBJ_FLIP_Y 0x20000000

static inline s32 tileShift(Sprite *self)
{
    if (onSub(self))
        return objTileShiftSub;
    return objTileShiftMain;
}

/* the same for a count of tiles in place of bytes */
static inline s32 tileCountShift(Sprite *self)
{
    if (onSub(self))
        return objTileShiftSub - 5;
    return objTileShiftMain - 5;
}

/* where the next object of its screen will lie once the list has been sent */
static inline void objsBegin(Sprite *self)
{
    if (onMain(self))
        self->objs = (u32 *) ((u32) objListMainAt - (u32) objListMain + 0x07000000);
    else
        self->objs = (u32 *) ((u32) objListSubAt - (u32) objListSub + 0x07000400);
}

/* the picture of the next object, behind one of so many tiles */
static inline u16 pictureAfter(Sprite *self, u16 picture, s32 tiles, s32 unit, s32 unitTiles)
{
    s32 shift;

    if (unit == 32)
        return picture + tiles;
    shift = tileCountShift(self);
    if (tiles << 5 < unit)
        return picture + (unitTiles >> shift);
    return picture + (tiles >> shift);
}

static inline s32 fxTimes(s32 a, s32 b) { return a * b >> 12; }

/* one through what FX_InvAsync was given, as the matrix of an object takes it */
static inline s16 inverseRead(void) { return FX_GetDivResult() >> 4; }

/* @implements main:02013634 ds spritePutPlain */
void spritePutPlain(Sprite *self, s32 *x, s32 *y, SpriteObj *obj)
{
    s32 count = self->objCount;
    s32 unit = tileStep(self);
    s32 mode = OBJ_MODE(self);
    u16 picture = OBJ_PICTURE(self);
    u32 flip;
    s32 left;

    picture += self->tiles >> tileShift(self);
    flip = 0;
    if (self->flags & SPRITE_FLIP_X)
        flip |= OBJ_FLIP_X;
    if (self->flags & SPRITE_FLIP_Y)
        flip |= OBJ_FLIP_Y;
    objsBegin(self);
    do {
        s32 top;
        u16 first, second;

        if (flip & OBJ_FLIP_X) {
            *x -= obj->x;
            left = *x - objShapeWidth(obj->shape);
        } else {
            left = *x += obj->x;
        }
        if (flip & OBJ_FLIP_Y) {
            *y -= obj->y;
            top = *y - objShapeHeight(obj->shape);
        } else {
            top = *y += obj->y;
        }
        first = mode | OBJ_SHAPE(obj->shape) | (u8) top;
        second = OBJ_SIZE(obj->shape) | (left & 0x1FF);
        if (onMain(self))
            objPut(first | flip | second << 16, picture);
        else
            objPutSub(first | flip | second << 16, picture);
        picture = pictureAfter(self, picture, obj->tiles, unit, unit >> 5);
        obj++;
    } while (--count);
}

/* @implements main:02013838 ds spritePutSmall
   made smaller, the picture fits into the same objects: these move together */
void spritePutSmall(Sprite *self, s32 *x, s32 *y, SpriteObj *obj)
{
    s32 count = self->objCount;
    u16 picture;
    s32 mode, matrix;
    s32 scaleX = self->scaleX;
    s32 scaleY = self->scaleY;
    s16 a, d;
    fx32 atX, atY;
    s32 unit;

    atX = *x << 12;
    atY = *y << 12;
    FX_InvAsync(scaleX + 0x90);
    unit = tileStep(self);
    mode = OBJ_MODE(self) | OBJ_SCALED;
    a = FX_GetDivResult() >> 4;
    FX_InvAsync(scaleY + 0x90);
    picture = OBJ_PICTURE(self);
    picture += self->tiles >> tileShift(self);
    if (scaleX == scaleY)
        d = a;
    else
        d = inverseRead();
    if (self->flags & SPRITE_FLIP_X)
        a = -a;
    if (self->flags & SPRITE_FLIP_Y)
        d = -d;
    if (onMain(self) || objSharedScreens())
        matrix = objPutMatrix(a, 0, 0, d) << 9;
    else
        matrix = objPutMatrixSub(a, 0, 0, d) << 9;
    objsBegin(self);
    do {
        fx32 left;
        u8 top;
        u16 first, second;

        atX += obj->x * scaleX;
        atY += obj->y * scaleY;
        left = atX - (objShapeWidth(obj->shape) >> 1) * (FX_ONE - self->scaleX);
        top = (atY - (objShapeHeight(obj->shape) >> 1) * (FX_ONE - self->scaleY)) >> 12;
        first = mode | OBJ_SHAPE(obj->shape) | top;
        second = ((left >> 12) & 0x1FF) | (matrix | OBJ_SIZE(obj->shape));
        if (onMain(self))
            objPut(second << 16 | first, picture);
        else
            objPutSub(second << 16 | first, picture);
        picture = pictureAfter(self, picture, obj->tiles, unit, unit >> 5);
        obj++;
    } while (--count);
}

/* @implements main:02013AA4 ds spritePutTurned
   turned or made bigger, each object gets twice its room and is placed by its middle */
void spritePutTurned(Sprite *self, s32 *x, s32 *y, SpriteObj *obj)
{
    s32 bits;
    s32 count = self->objCount;
    u16 picture;
    s16 a, d;
    s32 mode, matrix;
    s32 atX, atY;
    s32 left, middleY, middleX;
    s32 cosX, cosY, sinX, sinY;
    s32 unitTiles;
    s32 cosine, sine;
    s32 unit;

    FX_InvAsync(self->scaleX + 0x90);
    unit = tileStep(self);
    mode = OBJ_MODE(self);
    a = FX_GetDivResult() >> 4;
    FX_InvAsync(self->scaleY + 0x90);
    picture = OBJ_PICTURE(self);
    picture += self->tiles >> tileShift(self);
    if (self->scaleX == self->scaleY)
        d = a;
    else
        d = inverseRead();
    if (self->flags & SPRITE_FLIP_X)
        a = -a;
    if (self->flags & SPRITE_FLIP_Y)
        d = -d;
    sine = FX_SinIdx(self->angle);
    cosine = FX_CosIdx(self->angle);
    if (onMain(self))
        matrix = objPutMatrix(fxTimes(cosine, a), fxTimes(sine, a), fxTimes(-sine, d), fxTimes(cosine, d)) << 9;
    else
        matrix = objPutMatrixSub(fxTimes(cosine, a), fxTimes(sine, a), fxTimes(-sine, d), fxTimes(cosine, d)) << 9;
    objsBegin(self);
    atX = 0;
    atY = 0;
    cosX = cosine * self->scaleX >> 12;
    cosY = cosine * self->scaleY >> 12;
    sinX = sine * self->scaleX >> 12;
    sinY = sine * self->scaleY >> 12;
    unitTiles = unit >> 5;
    bits = mode | OBJ_SCALED | OBJ_DOUBLE;
    do {
        s32 shape = obj->shape;
        u8 top;
        u16 first, second;

        atX += obj->x;
        atY += obj->y;
        middleX = atX + (objShapeWidth(shape) >> 1);
        middleY = atY + (objShapeHeight(shape) >> 1);
        left = *x + ((middleX * cosX - middleY * sinY) >> 12) - objShapeWidth(shape);
        top = *y + ((middleY * cosY + middleX * sinX) >> 12) - objShapeHeight(shape);
        first = bits | OBJ_SHAPE(obj->shape) | top;
        second = (left & 0x1FF) | (matrix | OBJ_SIZE(obj->shape));
        if (onMain(self))
            objPut(second << 16 | first, picture);
        else
            objPutSub(second << 16 | first, picture);
        picture = pictureAfter(self, picture, obj->tiles, unit, unitTiles);
        obj++;
    } while (--count);
}

/* @implements main:02013DC4 ds spriteChangePalette
   to the file wanted, unless there is no room for it: then it goes on trying */
void spriteChangePalette(Sprite *self)
{
    s32 old, slot;

    if (onMain(self) || objSharedScreens()) {
        if (self->wantedPalette != objPaletteFile(self->palette)) {
            old = objPaletteFile(self->palette);
            objPaletteFree(self->palette);
            slot = objPaletteTake(self->wantedPalette, self->file->bigPalette);
            if (slot == -1) {
                objPaletteTake(old, self->file->bigPalette);
            } else {
                self->palette = slot;
                self->wantedPalette = -1;
            }
        } else {
            self->wantedPalette = -1;
        }
    } else {
        if (self->wantedPalette != objPaletteFileSub(self->palette)) {
            old = objPaletteFileSub(self->palette);
            objPaletteFreeSub(self->palette);
            slot = objPaletteTakeSub(self->wantedPalette, self->file->bigPalette);
            if (slot == -1) {
                objPaletteTakeSub(old, self->file->bigPalette);
            } else {
                self->palette = slot;
                self->wantedPalette = -1;
            }
        } else {
            self->wantedPalette = -1;
        }
    }
}

/* @implements main:02013E7C ds spriteSendImage */
void spriteSendImage(Sprite *self, void *image, s32 size)
{
    s32 place = self->tiles;
    BOOL packed;

    if (self->flags & SPRITE_PACKED) {
        size = *(s32 *) image >> 8;
        packed = TRUE;
    } else {
        packed = FALSE;
    }
    if (onMain(self))
        objSendImage(image, place, size, packed);
    else
        objSendImageSub(image, place, size, packed);
}

/* @implements main:02013EB8 ds spriteRemove */
void spriteRemove(Sprite *self)
{
    spriteSetFlags(self, SPRITE_REMOVED);
}

/* @implements main:02013EC4 ds spriteMeasure
   only a sprite with text can tell */
void spriteMeasure(Sprite *self, s32 *x, s32 *y, s32 *width, s32 *height)
{
}

/* @implements main:02013EC8 ds spriteRemoveIn */
void spriteRemoveIn(Sprite **sprite)
{
    if (*sprite != NULL) {
        (*sprite)->remove();
        *sprite = NULL;
    }
}

/* @implements main:02013EE0 ds spriteListInit */
void spriteListInit(SpriteList *self)
{
    self->first = NULL;
    self->last = NULL;
    self->count = 0;
}

/* @implements main:02013EEC ds spriteListDestroy */
SpriteList *spriteListDestroy(SpriteList *self)
{
    spriteListEmpty(self);
    return self;
}

/* @implements main:02013EF8 ds spriteListUpdate */
void spriteListUpdate(SpriteList *self)
{
}

/* @implements main:02013EFC ds spriteListDraw */
void spriteListDraw(SpriteList *self)
{
    Sprite *sprite = self->first;

    while (sprite != NULL) {
        if (!spriteIsRemoved(sprite))
            spriteDraw(sprite);
        if (spriteIsRemoved(sprite) || spriteIsOnce(sprite)) {
            Sprite *next = sprite->next;

            spriteListTake(self, sprite);
            if (sprite != NULL)
                sprite->del();
            sprite = next;
        } else {
            sprite = sprite->next;
        }
    }
}

/* @implements main:02013F4C ds spriteListClean
   deletes the removed ones without drawing the others */
void spriteListClean(SpriteList *self)
{
    Sprite *sprite = self->first;

    while (sprite != NULL) {
        if (spriteIsRemoved(sprite) || spriteIsOnce(sprite)) {
            Sprite *next = sprite->next;

            spriteListTake(self, sprite);
            if (sprite != NULL)
                sprite->del();
            sprite = next;
        } else {
            sprite = sprite->next;
        }
    }
}

/* @implements main:02013F8C ds spriteListRemoveAll */
void spriteListRemoveAll(SpriteList *self, BOOL now)
{
    for (Sprite *sprite = self->first; sprite != NULL; sprite = sprite->next)
        sprite->remove();
    if (now)
        spriteListDraw(self);
}

/* @implements main:02013FB4 ds spriteListRedraw */
void spriteListRedraw(SpriteList *self)
{
    for (Sprite *sprite = self->first; sprite != NULL; sprite = sprite->next)
        spriteSetFlags(sprite, SPRITE_CHANGED);
}

/* one place forward or back; FALSE when it stands right */
static inline BOOL sortStep(SpriteList *self, Sprite *sprite)
{
    Sprite *prev = sprite->prev;
    Sprite *next = sprite->next;

    if (prev != NULL && (s32) sprite->order < (s32) prev->order) {
        spriteListTake(self, sprite);
        spriteListPutBefore(self, sprite, prev);
        return TRUE;
    }
    if (next != NULL && (s32) sprite->order > (s32) next->order) {
        spriteListTake(self, sprite);
        spriteListPutAfter(self, sprite, next);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02013FD0 ds spriteListSetOrder
   the order in the list, low ones first, and the priority against the backgrounds */
void spriteListSetOrder(SpriteList *self, Sprite *sprite, s32 order, s32 priority)
{
    if (priority != sprite->priority) {
        spriteSetFlags(sprite, SPRITE_CHANGED);
        sprite->priority = priority;
    }
    if (order != sprite->order) {
        Sprite *at;

        sprite->order = order;
        at = self->first;
        if (at != NULL) {
            while (at != sprite && at != NULL)
                at = at->next;
            while (sortStep(self, at))
                ;
        }
    }
}

/* @implements main:02014060 ds spriteListHideScreen */
void spriteListHideScreen(SpriteList *self, s32 screen)
{
    for (Sprite *sprite = self->first; sprite != NULL; sprite = sprite->next) {
        if (onMain(sprite)) {
            if (screen == 0)
                spriteSetFlags(sprite, SPRITE_HIDDEN);
        } else {
            if (screen == 1)
                spriteSetFlags(sprite, SPRITE_HIDDEN);
        }
    }
}

/* @implements main:020140A0 ds spriteListShowScreen */
void spriteListShowScreen(SpriteList *self, s32 screen)
{
    for (Sprite *sprite = self->first; sprite != NULL; sprite = sprite->next) {
        if (onMain(sprite)) {
            if (screen == 0)
                spriteClearFlags(sprite, SPRITE_HIDDEN);
        } else {
            if (screen == 1)
                spriteClearFlags(sprite, SPRITE_HIDDEN);
        }
    }
}

static inline s32 spriteTakeTiles(Sprite *self, s32 screen)
{
    s32 place;

    if (screen == 0 || objSharedScreens())
        place = vramAlloc(VRAM_MAIN_OBJ, spriteTileBytes(self));
    else
        place = vramAlloc(VRAM_SUB_OBJ, spriteTileBytes(self));
    return place;
}

/* @implements main:020140E0 ds spriteListAdd
   makes a sprite; palette -1 is that of its file */
Sprite *spriteListAdd(SpriteList *self, s32 file, s32 palette, s32 screen)
{
    Sprite *sprite = (Sprite *) objectNewTagged(sizeof(Sprite), 11);

    if (sprite != NULL)
        sprite = spriteInit2(sprite);
    spriteListPush(self, sprite);
    spriteSetFile(sprite, file);
    spriteSetScreen(sprite, screen);
    sprite->tiles = spriteTakeTiles(sprite, screen);
    if (palette == -1)
        palette = sprite->file->palette;
    if (screen == 0 || objSharedScreens())
        spriteSetPaletteSlot(sprite, objPaletteTake(palette, sprite->file->bigPalette));
    else
        spriteSetPaletteSlot(sprite, objPaletteTakeSub(palette, sprite->file->bigPalette));
    return sprite;
}

/* @implements main:02014184 ds spriteListAddFile
   the same with a sprite file in memory, at a place */
Sprite *spriteListAddFile(SpriteList *self, SpriteFile *file, s32 palette, s32 x, s32 y, s32 screen)
{
    Sprite *sprite = (Sprite *) objectNewTagged(sizeof(Sprite), 11);

    if (sprite != NULL)
        sprite = spriteInit2(sprite);
    spriteListPush(self, sprite);
    spriteUseFile(sprite, file);
    spriteSetScreen(sprite, screen);
    moveToPixel(sprite, x, y);
    sprite->tiles = spriteTakeTiles(sprite, screen);
    if (palette == -1)
        palette = sprite->file->palette;
    if (screen == 0 || objSharedScreens())
        spriteSetPaletteSlot(sprite, objPaletteTake(palette, sprite->file->bigPalette));
    else
        spriteSetPaletteSlot(sprite, objPaletteTakeSub(palette, sprite->file->bigPalette));
    return sprite;
}

/* @implements main:02014238 ds spriteListAddAt */
Sprite *spriteListAddAt(SpriteList *self, s32 file, s32 palette, s32 x, s32 y, s32 screen)
{
    Sprite *sprite = spriteListAdd(self, file, palette, screen);

    moveToPixel(sprite, x, y);
    return sprite;
}

/* @implements main:02014254 ds spriteListAddSymbol
   the picture that stands in a text, a button for one, as a sprite of its own */
void spriteListAddSymbol(SpriteList *self, TextSprite *text)
{
    TextSymbol *symbol = &text->symbol;

    if (symbol->file != 0 && symbol->sprite == NULL)
        symbol->sprite = spriteListAdd(self, symbol->file, symbol->palette, text->screen);
}

TextSprite *spriteListAddText(SpriteList *self, const u16 *text, u32 style, s32 screen);
TextSprite *spriteListAddNumber(SpriteList *self, s32 number, u32 style, s32 screen);
TextSprite *spriteListAddTextAt(SpriteList *self, const u16 *text, u32 style, s32 x, s32 y, s32 screen);

/* @implements main:02014274 ds spriteListAddText */
TextSprite *spriteListAddText(SpriteList *self, const u16 *text, u32 style, s32 screen)
{
    TextSprite *sprite = (TextSprite *) objectNew(sizeof(TextSprite));

    if (sprite != NULL)
        sprite = textSpriteInit(sprite);
    textSpriteSetText(sprite, text, style);
    spriteListPush(self, sprite);
    spriteSetScreen(sprite, screen);
    sprite->tiles = spriteTakeTiles(sprite, screen);
    sprite->pixels = (u32 *) heapAlloc(spriteTileBytes(sprite), 11);
    MI_CpuClear32(sprite->pixels, spriteTileBytes(sprite));
    DC_StoreRange(sprite->pixels, spriteTileBytes(sprite));
    if (screen == 0 || objSharedScreens())
        spriteSetPaletteSlot(sprite, objPaletteTake(fontGet(style)->palette, sprite->file->bigPalette));
    else
        spriteSetPaletteSlot(sprite, objPaletteTakeSub(fontGet(style)->palette, sprite->file->bigPalette));
    spriteClearFlags(sprite, SPRITE_NEW_IMAGE);
    if (!(style & TEXT_LETTER_BY_LETTER))
        sprite->drawAll();
    return sprite;
}

/* @implements main:02014368 ds spriteListAddAscii */
TextSprite *spriteListAddAscii(SpriteList *self, const char *text, u32 style, s32 screen)
{
    u16 letters[0x200];

    textFromAscii(text, letters);
    return spriteListAddText(self, letters, style, screen);
}

/* @implements main:02014394 ds spriteListAddNumber */
TextSprite *spriteListAddNumber(SpriteList *self, s32 number, u32 style, s32 screen)
{
    u16 letters[10];

    textFromNumber(number, letters);
    return spriteListAddText(self, letters, style, screen);
}

/* @implements main:020143B8 ds spriteListAddTextAt */
TextSprite *spriteListAddTextAt(SpriteList *self, const u16 *text, u32 style, s32 x, s32 y, s32 screen)
{
    TextSprite *sprite = spriteListAddText(self, text, style, screen);

    moveToPixel(sprite, x, y);
    return sprite;
}

/* @implements main:020143D4 ds spriteListAddAsciiAt */
TextSprite *spriteListAddAsciiAt(SpriteList *self, const char *text, u32 style, s32 x, s32 y, s32 screen)
{
    u16 letters[0x200];

    textFromAscii(text, letters);
    return spriteListAddTextAt(self, letters, style, x, y, screen);
}

/* @implements main:02014410 ds spriteListAddNumberAt */
TextSprite *spriteListAddNumberAt(SpriteList *self, s32 number, u32 style, s32 x, s32 y, s32 screen)
{
    TextSprite *sprite = spriteListAddNumber(self, number, style, screen);

    moveToPixel(sprite, x, y);
    return sprite;
}

/* @implements main:0201442C ds spriteListPush */
void spriteListPush(SpriteList *self, Sprite *sprite)
{
    if (self->first != NULL) {
        sprite->next = self->first;
        self->first->prev = sprite;
    } else {
        self->last = sprite;
    }
    self->first = sprite;
    self->count++;
}

/* @implements main:02014448 ds spriteListPutBefore */
void spriteListPutBefore(SpriteList *self, Sprite *sprite, Sprite *at)
{
    Sprite *prev;

    if (at == NULL) {
        spriteListPush(self, sprite);
        return;
    }
    prev = at->prev;
    if (prev == NULL) {
        spriteListPush(self, sprite);
        return;
    }
    prev->next = sprite;
    at->prev = sprite;
    sprite->prev = prev;
    sprite->next = at;
    self->count++;
}

/* @implements main:02014474 ds spriteListPutAfter */
void spriteListPutAfter(SpriteList *self, Sprite *sprite, Sprite *at)
{
    Sprite *next;

    if (at == NULL) {
        spriteListPush(self, sprite);
        return;
    }
    next = at->next;
    if (next == NULL) {
        spriteListAppend(self, sprite);
        return;
    }
    next->prev = sprite;
    at->next = sprite;
    sprite->prev = at;
    sprite->next = next;
    self->count++;
}

/* @implements main:020144A0 ds spriteListTake */
void spriteListTake(SpriteList *self, Sprite *sprite)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == sprite) {
        Sprite *next = sprite->next;

        self->first = next;
        next->prev = NULL;
    } else if (self->last == sprite) {
        Sprite *prev = sprite->prev;

        self->last = prev;
        prev->next = NULL;
    } else {
        Sprite *prev = sprite->prev;
        Sprite *next = sprite->next;

        prev->next = next;
        next->prev = prev;
    }
    sprite->next = NULL;
    sprite->prev = NULL;
    self->count--;
}

/* @implements main:020144E4 ds spriteListEmpty */
void spriteListEmpty(SpriteList *self)
{
    while (self->first != NULL)
        spriteListTake(self, self->first);
}

/* @implements main:020144FC ds spriteListAppend */
void spriteListAppend(SpriteList *self, Sprite *sprite)
{
    if (self->last != NULL) {
        sprite->prev = self->last;
        self->last->next = sprite;
    } else {
        self->first = sprite;
    }
    self->last = sprite;
    self->count++;
}

}
