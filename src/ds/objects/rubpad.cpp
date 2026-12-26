/* rubpad.cpp: the field on the lower screen that is rubbed with the pen at the object of kind 0x5F. The brush grows and
   shrinks by itself while the pen is down, and is wider outside of the field. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

struct RubPad : Thing {
    Sprites sprites;                            /* 48 */
    Surface surface;                            /* 54 */
};

/* The brush: its size goes up to 5 and down to 1. */
struct RubBrush {
    u8 growing;
    u16 size;                                   /* 02 */
    u16 colour;                                 /* 04: the size, 5 more for each zone further out */
};

extern "C" {
extern RubBrush drawPuzzleBrush;

void scribblePadDestroy2(RubPad *self);
void drawPuzzleDraw(Drawn *self, void *view);
void brushPulse(void);                   /* the next size of the brush */

/* @implements ov1:020E8D9C ds rubPadZone
   0 inside the field, 1 on its edge, 2 outside */
s32 rubPadZone(s32 x, s32 y)
{
    if (x < 0x4A || x > 0xB6 || y < 0x2A || y > 0x96)
        return 2;
    if (x < 0x54 || x > 0xAC || y < 0x34 || y > 0x8C)
        return 1;
    return 0;
}

/* @implements ov1:020E8DC8 ds rubPadMark
   draws one point; outside of the field a third of the points take colour away */
void rubPadMark(s32 x, s32 y, Surface *surface)
{
    s32 zone = rubPadZone(x + 0x40, y + 0x20);
    if (zone == 2) {
        drawPuzzleBrush.colour = randomBelow(&gRandom, 3) == 1 ? 0 : drawPuzzleBrush.size + zone * 5;
    } else {
        drawPuzzleBrush.colour = drawPuzzleBrush.size + zone * 5;
    }
    surface->colour = drawPuzzleBrush.colour;
    surface->colour2 = drawPuzzleBrush.colour;
    canvasPaint(surface, x, y);
}

/* @implements ov1:020E8E50 ds rubPadInit */
void rubPadInit(RubPad *self)
{
    canvasSetSize(&self->surface, 0x80, 0x80, 0x40, 0x40);
    canvasShow(&self->surface, 0x40, 0x20, 0, &self->sprites, 0xBD5);
    canvasClear(&self->surface, 0);
    self->surface.mark = rubPadMark;
    drawPuzzleBrush.size = 1;
    drawPuzzleBrush.growing = 1;
}

/* @implements ov1:020E8EA4 ds rubPadUpdate */
void rubPadUpdate(RubPad *self)
{
    s32 x, y;

    touchGetPlace(&x, &y);
    drawPuzzleBrush.colour = drawPuzzleBrush.size + rubPadZone(x, y) * 5;
    self->surface.colour = drawPuzzleBrush.colour;
    self->surface.colour2 = drawPuzzleBrush.colour;
    canvasDrawTwice(&self->surface, x, y, 2);
    if (touchIsDown())
        brushPulse();
    canvasUpdate(&self->surface);
    spriteListDraw(&self->sprites);
}

/* @implements ov1:020E8F08 ds rubPadDestroy */
RubPad *rubPadDestroy(RubPad *self)
{
    scribblePadDestroy2(self);
    return self;
}

/* @implements ov1:020E8F14 ds rubPadDelete */
RubPad *rubPadDelete(RubPad *self)
{
    scribblePadDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E8F28 ds rubObjectPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void rubObjectPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =drawPuzzleDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
