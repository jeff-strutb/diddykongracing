/* iconpainter.cpp: the screen where a player paints his icon or a billboard: colours on the left, tools below, sizes of
   the pen on the right, the canvas in the middle. The picture before the last stroke is kept, so that one step can be
   taken back, and the picture of the beginning, so that "done" counts only when something was changed. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "paintpad.h"

enum { TOOL_FILL, TOOL_PEN, TOOL_ERASER, TOOL_PICK, TOOL_BACK, TOOL_DONE, TOOL_CLEAR, TOOL_SIZES };
enum { PAINT_DRAW, PAINT_ERASE, PAINT_FILL, PAINT_PICK };
#define COLOURS 15
#define SPRITE_HIDDEN 0x40

typedef struct { s32 x, y; } PainterPlace;

struct IconPainter : Actor {                    /* the byte 47 is 1 when it is set up */
    u8 finished;                                /* 48 */
    u8 pad49[3];
    PaintCanvas canvas;                         /* 4C */
    void *before;                               /* 94: the picture before the last stroke, packed */
    void *original;                             /* 98: and as it was at the beginning */
    u16 colour;                                 /* 9C: one less than on the canvas, where 0 is empty */
    u16 penSize;                                /* 9E */
    u16 tool;                                   /* A0 */
    u8 padA2[2];
    s32 work;                                   /* A4: PAINT_ */
    s32 lastWork;                               /* A8 */
    s32 sizeKind;                               /* AC: 0, 1, 2: 64, 32, 16 cells to a side */
    s32 oldBackground;                          /* B0 */
    Sprite *doneButton;                         /* B4 */
    Sprite *clearButton;                        /* B8 */
    Sprite *toolMark;                           /* BC */
    Sprite *colourMark;                         /* C0 */
    Sprite *sizeMark;                           /* C4 */
    u8 inside;                                  /* C8: the pen was on the canvas in the last frame */
    u8 padC9[3];
    s32 sound;                                  /* CC */
};

extern "C" {

extern u8 vtIconPainter[];
extern const ActorState iconPainterStateControl;
extern PainterPlace iconPainterSizePlaces[3];
extern PainterPlace iconPainterToolPlaces[5];
extern PainterPlace iconPainterColourPlaces[COLOURS];

s32 bytesAreSame(const void *a, u32 sizeA, const void *b, u32 sizeB);  /* the same bytes */
s32 touchIsDown(void);                                /* the pen is down */
void touchGetMove(s32 *x, s32 *y);                     /* how far the pen moved */
void soundSetPitch(s32 sound, fx32 pitch);
void spriteClearFlags(Sprite *sprite, s32 flags);

u32 iconPainterGetSize(IconPainter *self);
void iconPainterKeep(IconPainter *self);
void iconPainterStepBack(IconPainter *self);
void iconPainterUpdateSound(IconPainter *self, s32 quiet);
s32 iconPainterIsChanged(IconPainter *self);

#pragma optimize_for_size on

/* @implements main:0204CDE4 ds iconPainterInit */
IconPainter *iconPainterInit(IconPainter *self)
{
    objectInit(self);
    *(void **) self = vtIconPainter;
    canvasInit(&self->canvas);
    self->isSetUp = FALSE;
    self->finished = FALSE;
    self->work = PAINT_DRAW;
    self->lastWork = self->work;
    self->original = NULL;
    self->before = NULL;
    self->sound = 0;
    self->toolMark = NULL;
    self->colourMark = NULL;
    self->sizeMark = NULL;
    self->colour = 0;
    self->penSize = 0;
    self->tool = TOOL_PEN;
    return self;
}

#define ICON_PAINTER_DESTROY(self)                                                                                     \
    *(void **) self = vtIconPainter;                                                                                     \
    bgSetClear(gMainBack);                                                                                         \
    if (self->oldBackground != 0) {                                                                                    \
        bgSetLoadNumber(gMainBack, self->oldBackground, 1);                                                             \
        bgSetScroll(gMainBack, 0, 0);                                                                               \
        bgSetFlush(gMainBack);                                                                                     \
    }                                                                                                                  \
    if (self->clearButton != NULL) {                                                                                   \
        self->clearButton->destroy();                                                                                  \
    }                                                                                                                  \
    if (self->doneButton != NULL) {                                                                                    \
        self->doneButton->destroy();                                                                                   \
    }                                                                                                                  \
    if (self->toolMark != NULL) {                                                                                      \
        self->toolMark->destroy();                                                                                     \
    }                                                                                                                  \
    if (self->colourMark != NULL) {                                                                                    \
        self->colourMark->destroy();                                                                                   \
    }                                                                                                                  \
    if (self->sizeMark != NULL) {                                                                                      \
        self->sizeMark->destroy();                                                                                     \
    }                                                                                                                  \
    if (self->before != NULL) {                                                                                        \
        heapFree(self->before);                                                                                   \
    }                                                                                                                  \
    if (self->original != NULL) {                                                                                      \
        heapFree(self->original);                                                                                 \
    }                                                                                                                  \
    canvasRelease(&self->canvas);                                                                                      \
    canvasDestroy(&self->canvas);                                                                                      \
    objectDestroy2(self);

/* @implements main:0204CE58 ds iconPainterDestroy */
IconPainter *iconPainterDestroy(IconPainter *self)
{
    ICON_PAINTER_DESTROY(self)
    return self;
}

/* @implements main:0204CF20 ds iconPainterDelete */
IconPainter *iconPainterDelete(IconPainter *self)
{
    ICON_PAINTER_DESTROY(self)
    objectFree(self);
    return self;
}

/* @implements main:0204CFEC ds iconPainterSetUp
   sizeKind: 0 a canvas of 64 by 64 cells, 1 of 32, 2 of 16 */
void iconPainterSetUp(IconPainter *self, s32 sizeKind, s32 palette)
{
    s32 cells;

    self->isSetUp = TRUE;
    self->sizeKind = sizeKind;
    switch (self->sizeKind) {
    case 2:
        cells = 16;
        break;
    case 1:
        cells = 32;
        break;
    case 0:
    default:
        cells = 64;
        break;
    }
    canvasSetSize(&self->canvas, 128, 128, cells, cells);
    canvasShow(&self->canvas, 0x48, 0x30, 1, gSprites, palette);
    self->canvas.brush = 0;
    self->canvas.colour = self->colour + 1;
    canvasClear(&self->canvas, 0);
    self->before = heapAlloc(iconPainterGetSize(self), 0x2E);
    self->original = heapAlloc(iconPainterGetSize(self), 0x2E);
    MI_CpuFill8(self->original, 0, iconPainterGetSize(self));
    self->isSetUp = TRUE;
    self->clearButton = spriteListAddAt(gSprites, 0xFA9, 0xFAC, 0x18, 0xA8, 1);
    self->doneButton = spriteListAddAt(gSprites, 0xFA8, 0xFAB, 0xEC, 0xA8, 1);
    self->toolMark = spriteListAddAt(gSprites, 0x1410, 0x1413, iconPainterToolPlaces[self->tool].x,
                                   iconPainterToolPlaces[self->tool].y, 1);
    self->colourMark = spriteListAddAt(gSprites, 0x140F, 0x1412, iconPainterColourPlaces[self->colour].x,
                                     iconPainterColourPlaces[self->colour].y, 1);
    self->sizeMark = spriteListAddAt(gSprites, 0x1411, 0x1414, iconPainterSizePlaces[self->penSize].x,
                                   iconPainterSizePlaces[self->penSize].y, 1);
}

/* @implements main:0204D180 ds iconPainterStart */
void iconPainterStart(IconPainter *self)
{
    self->oldBackground = gMainBack->screen;
    bgSetClear(gMainBack);
    bgSetLoadNumber(gMainBack, 0x51, 1);
    bgSetScroll(gMainBack, 0, 0);
    bgSetFlush(gMainBack);
    objectSetState(self, iconPainterStateControl);
}

/* @implements main:0204D1CC ds iconPainterUpdate */
void iconPainterUpdate(IconPainter *self)
{
    (self->*self->state)();
    canvasUpdate(&self->canvas);
}

/* @implements main:0204D1F8 ds iconPainterFinish */
void iconPainterFinish(IconPainter *self)
{
    self->finished = TRUE;
}

/* @implements main:0204D200 ds iconPainterUseTool
   a button was touched: TOOL_, from TOOL_SIZES on the three sizes of the pen */
void iconPainterUseTool(IconPainter *self, u32 tool)
{
    switch (tool) {
    case TOOL_FILL:
        self->tool = TOOL_FILL;
        self->lastWork = self->work;
        self->work = PAINT_FILL;
        soundMenuMove();
        spriteClearFlags(self->colourMark, SPRITE_HIDDEN);
        break;
    case TOOL_PEN:
        self->tool = TOOL_PEN;
        self->lastWork = self->work;
        self->work = PAINT_DRAW;
        soundMenuMove();
        spriteClearFlags(self->colourMark, SPRITE_HIDDEN);
        break;
    case TOOL_ERASER:
        self->tool = TOOL_ERASER;
        self->lastWork = self->work;
        self->work = PAINT_ERASE;
        spriteSetFlags(self->colourMark, SPRITE_HIDDEN);
        soundMenuMove();
        break;
    case TOOL_PICK:
        self->tool = TOOL_PICK;
        self->lastWork = self->work;
        self->work = PAINT_PICK;
        spriteClearFlags(self->colourMark, SPRITE_HIDDEN);
        soundMenuMove();
        break;
    case TOOL_BACK:
        iconPainterStepBack(self);
        soundMenuMove();
        break;
    case TOOL_CLEAR:
        iconPainterKeep(self);
        canvasClear(&self->canvas, 0);
        soundMenuMove();
        break;
    case TOOL_DONE:
        if (iconPainterIsChanged(self)) {
            self->finished = TRUE;
            soundMenuChoose();
        } else {
            soundMenuDenied();
        }
        break;
    case TOOL_SIZES:
        self->penSize = 0;
        self->canvas.brush = 0;
        soundMenuMove();
        break;
    case TOOL_SIZES + 1:
        self->penSize = 1;
        self->canvas.brush = 1;
        soundMenuMove();
        break;
    case TOOL_SIZES + 2:
        self->penSize = 2;
        self->canvas.brush = 2;
        soundMenuMove();
        break;
    }
    self->toolMark->moveTo(iconPainterToolPlaces[self->tool].x << 12, iconPainterToolPlaces[self->tool].y << 12);
    self->sizeMark->moveTo(iconPainterSizePlaces[self->penSize].x << 12, iconPainterSizePlaces[self->penSize].y << 12);
}

/* @implements main:0204D398 ds iconPainterControl */
void iconPainterControl(IconPainter *self)
{
    s32 x;
    s32 y;
    u16 colour;
    s32 inside;

    touchGetPlace(&x, &y);
    if (touchIsPressed()) {
        if (x < 0x39) {
            if (isNearMiddle(x, y, 0x18, 0xA8, 13, 13)) {
                iconPainterUseTool(self, TOOL_CLEAR);
            } else {
                for (s32 i = 0; i < COLOURS; i++) {
                    if (isNearMiddle(x, y, iconPainterColourPlaces[i].x, iconPainterColourPlaces[i].y, 8, 8)) {
                        self->colour = i;
                        self->canvas.colour = self->colour + 1;
                        self->colourMark->moveTo(iconPainterColourPlaces[self->colour].x << 12,
                                                 iconPainterColourPlaces[self->colour].y << 12);
                        if (self->work == PAINT_ERASE) {
                            iconPainterUseTool(self, TOOL_PEN);
                        } else {
                            soundMenuMove();
                        }
                        break;
                    }
                }
            }
        } else if (x < 0xD9) {
            for (s32 i = 0; i < 5; i++) {
                if (isNearMiddle(x, y, iconPainterToolPlaces[i].x, iconPainterToolPlaces[i].y, 13, 13)) {
                    iconPainterUseTool(self, i);
                    break;
                }
            }
        } else if (isNearMiddle(x, y, 0xEC, 0xA8, 13, 13)) {
            iconPainterUseTool(self, TOOL_DONE);
        } else {
            for (s32 i = 0; i < 3; i++) {
                if (isNearMiddle(x, y, iconPainterSizePlaces[i].x, iconPainterSizePlaces[i].y, 13, 13)) {
                    iconPainterUseTool(self, i + TOOL_SIZES);
                    break;
                }
            }
        }
    }
    inside = FALSE;
    if (canvasIsInside(&self->canvas, x, y)) {
        inside = TRUE;
    }
    if (inside == TRUE && !self->inside) {
        iconPainterKeep(self);
    }
    switch (self->work) {
    case PAINT_DRAW:
        iconPainterUpdateSound(self, FALSE);
        canvasDraw(&self->canvas, x, y);
        break;
    case PAINT_ERASE:
        iconPainterUpdateSound(self, FALSE);
        canvasErase(&self->canvas, x, y);
        break;
    case PAINT_FILL:
        iconPainterUpdateSound(self, TRUE);
        if (touchIsPressed() && canvasFill(&self->canvas, x, y)) {
            soundPlaySimple(0x32, 0xC00, 3, 0);
        }
        break;
    case PAINT_PICK:
        iconPainterUpdateSound(self, TRUE);
        if (touchIsPressed() && canvasPickColour(&self->canvas, x, y, &colour)) {
            if (colour != 0) {
                self->canvas.colour = colour;
                self->colour = colour - 1;
                self->colourMark->moveTo(iconPainterColourPlaces[self->colour].x << 12,
                                         iconPainterColourPlaces[self->colour].y << 12);
                soundMenuMove();
            } else {
                soundMenuBack();
            }
        }
        break;
    }
    self->inside = inside;
}


/* @implements main:0204D5EC ds iconPainterGetSize
   of the picture, in bytes: two cells to a byte */
u32 iconPainterGetSize(IconPainter *self)
{
    u32 cells = 0;

    switch (self->sizeKind) {
    case 2:
        cells = 16 * 16;
        break;
    case 1:
        cells = 32 * 32;
        break;
    case 0:
        cells = 64 * 64;
        break;
    }
    return cells >> 1;
}

/* @implements main:0204D614 ds iconPainterGetPixels
   gives the size, 0 when there is not room enough */
u32 iconPainterGetPixels(IconPainter *self, void *pixels, u32 room)
{
    u32 size = iconPainterGetSize(self);

    if (room < size) {
        return 0;
    }
    canvasSavePixels(&self->canvas, pixels, room);
    return size;
}

/* @implements main:0204D63C ds iconPainterGetPicture */
u32 iconPainterGetPicture(IconPainter *self, void *packed, u32 room)
{
    u32 size = iconPainterGetSize(self);

    if (room < size) {
        return 0;
    }
    canvasPack(&self->canvas, packed, room);
    return size;
}

/* @implements main:0204D664 ds iconPainterSetPixels
   original: a change is counted from here */
void iconPainterSetPixels(IconPainter *self, const void *pixels, u32 size, s32 original)
{
    u32 full = iconPainterGetSize(self);

    if (size > full) {
        size = full;
    }
    canvasLoadPixels(&self->canvas, pixels, size);
    if (original) {
        canvasPack(&self->canvas, self->original, full);
    }
    iconPainterKeep(self);
}

/* @implements main:0204D6A4 ds iconPainterSetPicture */
void iconPainterSetPicture(IconPainter *self, const void *packed, u32 size, s32 original)
{
    u32 full = iconPainterGetSize(self);

    if (size > full) {
        size = full;
    }
    canvasUnpack(&self->canvas, packed, size);
    if (original) {
        MI_CpuCopy8(packed, self->original, full);
    }
    iconPainterKeep(self);
}

/* @implements main:0204D6E0 ds iconPainterKeep
   the picture as it is now, to go back to */
void iconPainterKeep(IconPainter *self)
{
    if (self->before != NULL) {
        u32 size = iconPainterGetSize(self);

        canvasPack(&self->canvas, self->before, size);
    }
}

/* @implements main:0204D704 ds iconPainterStepBack */
void iconPainterStepBack(IconPainter *self)
{
    if (self->before != NULL) {
        u32 size = iconPainterGetSize(self);

        canvasUnpack(&self->canvas, self->before, size);
    }
}

/* @implements main:0204D728 ds iconPainterUpdateSound
   the pen scratches, louder and higher the faster it moves */
void iconPainterUpdateSound(IconPainter *self, s32 quiet)
{
    if (touchIsDown() && self->inside && !quiet) {
        s32 dy;
        s32 dx;
        s32 speed;

        touchGetMove(&dx, &dy);
        speed = dx * dx + dy * dy;
        if (self->sound == 0 || !soundIsPlaying(self->sound)) {
            self->sound = soundPlaySimple(0x17, FX_ONE, 3, 0);
        }
        soundSetPitch(self->sound, fxClamp(speed * 32 - FX_ONE, -FX_ONE, 0x400));
        soundSetVolume(self->sound, FX_MulFunc(fxClamp((speed * 1024 >> 12) + 10, 10, 100) << 12, 0x20));
    } else if (self->sound != 0 && soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements main:0204D7EC ds iconPainterIsChanged */
s32 iconPainterIsChanged(IconPainter *self)
{
    u32 size = iconPainterGetSize(self);
    void *now = heapAlloc(size, 0x2E);
    s32 same;

    canvasPack(&self->canvas, now, size);
    same = bytesAreSame(self->original, size, now, size);
    heapFree(now);
    if (!same) {
        return TRUE;
    }
    return FALSE;
}

}
