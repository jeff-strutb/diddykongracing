/* textsprite.cpp: a sprite that shows a text. The letters are drawn into a picture in memory laid out as the objects of the
   smallest paper it fits on. Behind it: sizes of objects and the sprite files, one of which can be made in memory. */
#include "ds.h"
#include "nitro.h"
#include "objlists.h"
#include "sprite.h"
#include "text.h"
#include "textsprite.h"

extern "C" {

typedef struct { s32 file, width, down, palette; } Symbol;

extern u8 vtTextSprite[], vtTextSpritePart[];
extern const Symbol textSymbols[10];
extern const TextPaper textPapers[38];
extern const s8 objShapeWidths[12], objShapeHeights[12];                 /* the widths and heights of an object */

void *assetGet(s32 file);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void objectFree(void *p);

static inline BOOL onSub(Sprite *self) { return self->screen == 1; }

/* @implements main:02014EFC ds textSpriteInit */
TextSprite *textSpriteInit(TextSprite *self)
{
    spriteInit(self);
    textFlowInit(&self->flow);
    *(void **) self = vtTextSprite;
    *(void **) &self->flow = vtTextSpritePart;
    self->pixels = NULL;
    self->symbol.sprite = NULL;
    self->symbol.file = 0;
    return self;
}

/* @implements main:02014F34 ds textSpriteDestroy */
TextSprite *textSpriteDestroy(TextSprite *self)
{
    *(void **) self = vtTextSprite;
    *(void **) &self->flow = vtTextSpritePart;
    if (self->symbol.sprite != NULL) {
        self->symbol.sprite->remove();
        self->symbol.sprite = NULL;
    }
    heapFree(self->pixels);
    textFlowDestroy(&self->flow);
    spriteDestroy2(self);
    return self;
}

/* @implements main:02014F7C ds textSpriteDelete */
TextSprite *textSpriteDelete(TextSprite *self)
{
    *(void **) self = vtTextSprite;
    *(void **) &self->flow = vtTextSpritePart;
    if (self->symbol.sprite != NULL) {
        self->symbol.sprite->remove();
        self->symbol.sprite = NULL;
    }
    heapFree(self->pixels);
    textFlowDestroy(&self->flow);
    spriteDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02014FCC ds textSpriteSetSymbol */
void textSpriteSetSymbol(TextSprite *self, s32 index, s32 x, s32 y)
{
    const Symbol *kind = &textSymbols[index];
    TextSymbol *symbol = &self->symbol;

    symbol->sprite = NULL;
    symbol->file = kind->file;
    symbol->x = x;
    symbol->y = y;
    symbol->palette = kind->palette;
    symbol->symbol = index;
}

/* @implements main:02014FF8 ds textSpriteMoveTo
   the symbol goes with it */
void textSpriteMoveTo(TextSprite *self, fx32 x, fx32 y)
{
    Sprite *symbol = self->symbol.sprite;

    spriteMoveTo(self, x, y);
    if (symbol != NULL)
        symbol->moveTo((self->symbol.x + (self->x >> 12)) << 12, (self->symbol.y + (self->y >> 12)) << 12);
}

/* @implements main:02015030 ds textSpriteSetText
   on the smallest paper; a text too big for all of them is replaced by its number */
void textSpriteSetText(TextSprite *self, const u16 *text, u32 style)
{
    TextPaper none;
    u16 digits[10];
    const TextPaper *best, *paper;

    for (;;) {
        none.bytes = 0x7FFF;
        textFlowSetText(&self->flow, text, style);
        best = &none;
        paper = textPapers;
        for (s32 i = 0; i < sizeof(textPapers) / sizeof(textPapers[0]); i++, paper++) {
            if (paper->usableWidth >= self->flow.paperWidth && paper->usableHeight >= self->flow.height &&
                paper->bytes < best->bytes)
                best = paper;
        }
        if (best != &none)
            break;
        objectFree(self->flow.text);
        self->flow.text = NULL;
        textFromNumber(textLastNumber, digits);
        text = digits;
    }
    spriteSetFile(self, best->file);
    self->paper = best;
}

void textSpritePutCell(TextSprite *self, const u32 *cell, s16 x, s16 y, s16 rows, const TextPaper *paper);

/* @implements main:020150B8 ds textSpriteDrawLetter */
void textSpriteDrawLetter(TextSprite *self, const u16 *letter, Font *font)
{
    Glyph *glyph = fontGlyph(font, *letter);
    s32 image;
    u32 *cell;

    if (*letter == ' ') {
        self->flow.x += glyph->width;
        return;
    }
    image = glyph->image;
    cell = (u32 *) assetGet(self->flow.font->imageFile) + image * (font->cells * 8);
    for (u16 y = 0; y < font->height; y += 8) {
        for (u16 x = 0; x < font->width; x += 8) {
            textSpritePutCell(self, cell, self->flow.x + x, self->flow.y + y, 8, self->paper);
            cell += 8;
        }
    }
    self->flow.x += glyph->width;
}

/* @implements main:0201517C ds textSpritePutCell
   lays rows of eight points over the picture at any place: first to the object they begin in, then row by row, and on to the
   object below where one ends. Each point has four bits */
void textSpritePutCell(TextSprite *self, const u32 *cell, s16 x, s16 y, s16 rows, const TextPaper *paper)
{
    u16 width = paper->width;
    u16 height = paper->height;
    s32 objWords = width * height >> 3;
    s32 rowWords = objWords * paper->columns;
    s32 lastCell = width - 8;
    BOOL last = x >= paper->usableWidth - 8;
    u32 *to = self->pixels;

    while ((!last && x > lastCell) || (last && x > width)) {
        to += objWords;
        x -= lastCell;
    }
    to += x & ~7;
    x = (x & 7) << 2;                                   /* from here on how far to shift */
    while (y >= height) {
        y -= height;
        to += rowWords;
    }
    to += (y >> 3) * width;
    to += y & 7;
    rows += y;
    s32 back = 32 - x;
    do {
        y++;
        to[0] |= *cell << x;
        to[8] |= *cell >> back;
        if (!(y & 7)) {
            if (y >= height) {
                to = to + rowWords - objWords + lastCell;
                y -= height;
                rows -= height;
            } else {
                to += lastCell;
            }
        }
        to++;
        cell++;
    } while (rows > y);
    DC_StoreRange(self->pixels, (u32) to - (u32) self->pixels);
}

/* @implements main:02015294 ds textSpriteDrawSymbol */
void textSpriteDrawSymbol(TextSprite *self, s32 index)
{
    const Symbol *symbol = &textSymbols[index];

    textSpriteSetSymbol(self, index, self->flow.x, self->flow.y + symbol->down);
    self->flow.x += symbol->width;
}

/* @implements main:020152C8 ds textSpriteMeasure */
void textSpriteMeasure(TextSprite *self, s32 *x, s32 *y, s32 *width, s32 *height)
{
    *x = 0;
    *y = 0;
    *width = self->flow.width;
    *height = self->flow.height;
}

/* @implements main:020152E0 ds textSpriteDrawAll */
void textSpriteDrawAll(TextSprite *self)
{
    textFlowDrawAll(&self->flow);
    if (onSub(self))
        objSendImageSub(self->pixels, self->tiles, self->paper->bytes, FALSE);
    else
        objSendImage(self->pixels, self->tiles, self->paper->bytes, FALSE);
}

/* @implements main:0201532C ds textSpriteDrawNext */
BOOL textSpriteDrawNext(TextSprite *self)
{
    BOOL done = textFlowDrawNext(&self->flow);

    if (onSub(self))
        objSendImageSub(self->pixels, self->tiles, self->paper->bytes, FALSE);
    else
        objSendImage(self->pixels, self->tiles, self->paper->bytes, FALSE);
    return done;
}

/* @implements main:0201537C ds textSpriteCentreAt */
void textSpriteCentreAt(TextSprite *self, s32 x, s32 y)
{
    self->moveTo((x - (self->flow.width >> 1)) << 12, (y - (self->flow.height >> 1)) << 12);
}

/* @implements main:02015398 ds textSpriteWidth */
s32 textSpriteWidth(TextSprite *self)
{
    return FX_MulFunc(self->flow.width << 12, self->scaleX) >> 12;
}

/* @implements main:020153AC ds textSpriteHeight */
s32 textSpriteHeight(TextSprite *self)
{
    return FX_MulFunc(self->flow.height << 12, self->scaleY) >> 12;
}

/* @implements main:020153C0 ds symbolWidth */
s32 symbolWidth(s32 letter)
{
    return textSymbols[letter - LETTER_SYMBOL].width;
}

/* @implements main:020153D4 ds textSymbolRemove */
void textSymbolRemove(TextSymbol *self)
{
    if (self->sprite != NULL) {
        self->sprite->remove();
        self->sprite = NULL;
    }
}

/* The flow is the second base of a text sprite: its table leads to these, which go back to the sprite. */

/* @implements main:020153EC ds textSpriteFlowDrawNext */
asm void textSpriteFlowDrawNext(void)
{
    push {r2}
    ldr r2, =0xFFFFFFBC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =textSpriteDrawNext
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02015408 ds textSpriteFlowDrawAll */
asm void textSpriteFlowDrawAll(void)
{
    push {r2}
    ldr r2, =0xFFFFFFBC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =textSpriteDrawAll
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02015424 ds textSpriteFlowDrawSymbol */
asm void textSpriteFlowDrawSymbol(void)
{
    push {r2}
    ldr r2, =0xFFFFFFBC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =textSpriteDrawSymbol
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02015440 ds textSpriteFlowDrawLetter */
asm void textSpriteFlowDrawLetter(void)
{
    push {r2}
    ldr r2, =0xFFFFFFBC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =textSpriteDrawLetter
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0201545C ds objShapeWidth */
s32 objShapeWidth(s32 shape)
{
    return objShapeWidths[shape];
}

/* @implements main:02015468 ds objShapeHeight */
s32 objShapeHeight(s32 shape)
{
    return objShapeHeights[shape];
}

/* @implements main:02015474 ds spriteFileMake
   a sprite file with one frame of one object, its middle at the sprite's place; the picture is left to the caller */
SpriteFile *spriteFileMake(s32 width, s32 height, BOOL bigPalette, void **pixels)
{
    SpriteFile *file;
    SpriteAnimation *animation;
    SpriteObj *obj;
    u8 *at;
    u32 bytes = width * height;
    u16 tiles = bytes >> 6;

    if (!bigPalette)
        bytes >>= 1;
    file = (SpriteFile *) heapAlloc(bytes + sizeof(SpriteFile) + sizeof(SpriteAnimation) + sizeof(SpriteObj), 13);
    animation = (SpriteAnimation *) (file + 1);
    at = (u8 *) animation;
    at += sizeof(SpriteAnimation);
    obj = (SpriteObj *) at;
    *pixels = obj + 1;
    file->animations = 1;
    file->tiles = tiles;
    file->bigPalette = 0;
    file->palette = 0;
    file->animationAt[0] = 0xC;
    animation->frames = 1;
    animation->tiles = tiles;
    animation->unread = 0;
    animation->frame[0].objs = 1;
    animation->frame[0].bytes = bytes;
    animation->frame[0].objsAt = 0xC;
    animation->frame[0].imageAt = 0x14;
    spriteObjSet(obj, -(width >> 1), -(height >> 1), width, height);
    obj->unread = 0;
    return file;
}

/* @implements main:020154F0 ds spriteFileGet */
SpriteFile *spriteFileGet(s32 file)
{
    if (file == -1)
        return NULL;
    return (SpriteFile *) assetGet(file);
}

/* @implements main:02015504 ds objShapeOf
   -1 when there is no object of that size */
s32 objShapeOf(s32 width, s32 height)
{
    for (s32 i = 0; i < 12; i++) {
        if (width == objShapeWidths[i] && height == objShapeHeights[i])
            return i;
    }
    return -1;
}

/* @implements main:0201553C ds spriteObjSet */
void spriteObjSet(SpriteObj *self, s32 x, s32 y, s32 width, s32 height)
{
    self->x = x;
    self->y = y;
    self->shape = objShapeOf(width, height);
    self->tiles = width * height >> 6;
}

/* @implements main:0201555C ds spriteFrameObjs */
SpriteObj *spriteFrameObjs(SpriteAnimation *animation, SpriteFrame *frame)
{
    return (SpriteObj *) ((u8 *) animation + frame->objsAt);
}

/* @implements main:02015564 ds spriteFileAnimation */
SpriteAnimation *spriteFileAnimation(SpriteFile *self, s32 index)
{
    return (SpriteAnimation *) ((u8 *) self + self->animationAt[index]);
}

/* @implements main:02015570 ds spriteAnimationFrame */
SpriteFrame *spriteAnimationFrame(SpriteAnimation *self, s32 index)
{
    return &self->frame[index];
}

}
