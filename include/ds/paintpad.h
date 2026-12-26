/* paintpad.h: what the screens with a picture to paint share: the canvas of paintcanvas.cpp as its users see it. */
#ifndef DS_PAINTPAD_H
#define DS_PAINTPAD_H
#include "ds.h"
#include "menuparts.h"

typedef struct {
    u8 pad00[0x38];
    u16 colour;                                 /* 38 */
    u16 kept;                                   /* 3A */
    s32 brush;                                  /* 3C: 0 one cell, 1 two by two, 2 three by three */
    s16 palette;                                /* 40 */
    u8 keep;                                    /* 42 */
    u8 pad43[5];
} PaintCanvas;                                  /* 48 */

extern "C" {
PaintCanvas *canvasInit(PaintCanvas *self);
void canvasDestroy(PaintCanvas *self);
void canvasSetSize(PaintCanvas *self, s32 width, s32 height, s32 columns, s32 rows);
void canvasShow(PaintCanvas *self, s32 x, s32 y, s32 screen, SpriteGroup *sprites, s32 palette);
void canvasUpdate(PaintCanvas *self);                          /* draw */
void canvasRelease(PaintCanvas *self);                          /* release */
void canvasClear(PaintCanvas *self, s32 colour);              /* clear */
s32 canvasIsInside(PaintCanvas *self, s32 x, s32 y);             /* inside */
void canvasDraw(PaintCanvas *self, s32 x, s32 y);            /* paint */
void canvasErase(PaintCanvas *self, s32 x, s32 y);            /* erase */
s32 canvasFill(PaintCanvas *self, s32 x, s32 y);             /* fill */
s32 canvasPickColour(PaintCanvas *self, s32 x, s32 y, u16 *colour); /* take a colour */
void canvasLoadPixels(PaintCanvas *self, const void *pixels, u32 size);
void canvasUnpack(PaintCanvas *self, const void *packed, u32 size);
s32 canvasPack(PaintCanvas *self, void *packed, u32 room);
s32 canvasSavePixels(PaintCanvas *self, void *pixels, u32 room);
}

#endif
