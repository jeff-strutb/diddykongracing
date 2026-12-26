/* scribblepad.cpp: a small canvas with one pen; what was painted goes away when the pen is lifted. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "paintpad.h"

struct ScribblePad : Actor {
    SpriteGroup sprites;                        /* 48 */
    PaintCanvas canvas;                         /* 54 */
};

extern "C" {

extern u8 vtScribblePad[];

s32 touchIsDown(void);                                /* the pen is down */

void scribblePadClear(ScribblePad *self);

/* @implements main:0204D82C ds scribblePadInit */
ScribblePad *scribblePadInit(ScribblePad *self)
{
    objectInit(self);
    *(void **) self = vtScribblePad;
    spriteListInit(&self->sprites);
    canvasInit(&self->canvas);
    return self;
}

/* @implements main:0204D850 ds scribblePadInit2 */
ScribblePad *scribblePadInit2(ScribblePad *self)
{
    objectInit(self);
    *(void **) self = vtScribblePad;
    spriteListInit(&self->sprites);
    canvasInit(&self->canvas);
    return self;
}

/* @implements main:0204D874 ds scribblePadDestroy */
ScribblePad *scribblePadDestroy(ScribblePad *self)
{
    *(void **) self = vtScribblePad;
    canvasRelease(&self->canvas);
    spriteListRemoveAll(&self->sprites, 1);
    canvasDestroy(&self->canvas);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204D8AC ds scribblePadDelete */
ScribblePad *scribblePadDelete(ScribblePad *self)
{
    *(void **) self = vtScribblePad;
    canvasRelease(&self->canvas);
    spriteListRemoveAll(&self->sprites, 1);
    canvasDestroy(&self->canvas);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204D8EC ds scribblePadDestroy2 */
ScribblePad *scribblePadDestroy2(ScribblePad *self)
{
    *(void **) self = vtScribblePad;
    canvasRelease(&self->canvas);
    spriteListRemoveAll(&self->sprites, 1);
    canvasDestroy(&self->canvas);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204D924 ds scribblePadStart */
void scribblePadStart(ScribblePad *self)
{
    canvasSetSize(&self->canvas, 128, 128, 64, 64);
    canvasShow(&self->canvas, 0x40, 0x20, 0, &self->sprites, 0x61E);
    self->canvas.colour = 1;
    self->canvas.brush = 0;
}

/* @implements main:0204D968 ds scribblePadUpdate */
void scribblePadUpdate(ScribblePad *self)
{
    s32 x;
    s32 y;

    touchGetPlace(&x, &y);
    canvasDraw(&self->canvas, x, y);
    if (!touchIsDown()) {
        scribblePadClear(self);
    }
    canvasUpdate(&self->canvas);
    spriteListDraw(&self->sprites);
}

/* @implements main:0204D9A4 ds scribblePadClear */
void scribblePadClear(ScribblePad *self)
{
    canvasClear(&self->canvas, 0);
}

}
