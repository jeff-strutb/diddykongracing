/* lever.cpp: a lever at the right edge of the lower screen: the pen pulls its knob up or down, and it springs back to
   the middle when it is let go. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"

#define LEVER_REACH 50

struct Lever : Actor {
    SpriteGroup sprites;                        /* 48 */
    Sprite *base;                               /* 54 */
    Sprite *knob;                               /* 58 */
    s32 offset;                                 /* 5C: of the knob from the middle, in dots */
    u8 disabled;                                /* 60 */
    u8 kind;                                    /* 61: which of two looks */
    u8 held;                                    /* 62 */
    u8 pad63;
};

extern "C" {

extern u8 vtLever[];

s32 objGetPriority(void);
s32 touchIsDown(void);                        /* the pen is down */

typedef s32 (*PenGetPlace)(s32 *x, s32 *y);     /* true while there is a place */

/* @implements main:02050628 ds leverInit */
Lever *leverInit(Lever *self, u8 kind)
{
    objectInit(self);
    *(void **) self = vtLever;
    spriteListInit(&self->sprites);
    self->kind = kind;
    return self;
}

/* @implements main:0205064C ds leverDestroy */
Lever *leverDestroy(Lever *self)
{
    *(void **) self = vtLever;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:02050674 ds leverDelete */
Lever *leverDelete(Lever *self)
{
    *(void **) self = vtLever;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020506A4 ds leverStart */
void leverStart(Lever *self)
{
    s32 baseCell;
    s32 palette;
    s32 knobCell;

    self->pos.x = 0xF0;
    self->pos.y = 0x66;
    baseCell = 0x76B;
    palette = 0x728;
    knobCell = 0x76C;
    if (self->kind) {
        baseCell = 0x10BF;
        palette = 0x10C1;
        knobCell = 0x10C0;
    }
    self->base = spriteListAddAt(&self->sprites, baseCell, palette, self->pos.x, self->pos.y, 1);
    spriteListSetOrder(&self->sprites, self->base, 0x96, objGetPriority());
    self->knob = spriteListAddAt(&self->sprites, knobCell, palette, self->pos.x, self->pos.y, 1);
    self->offset = 0;
    self->disabled = FALSE;
}

/* @implements main:02050720 ds leverUpdate */
void leverUpdate(Lever *self)
{
    s32 x;
    s32 y;
    fx32 pull = 0;

    if (!self->disabled) {
        if (((PenGetPlace) touchGetPlace)(&x, &y)) {
            if ((touchIsDown() && self->held)
                || isNearMiddle(x, y, self->pos.x, self->pos.y, 16, LEVER_REACH)) {
                y = fxClamp(y, self->pos.y - LEVER_REACH, self->pos.y + LEVER_REACH);
                pull = FX_MulFunc((y - self->pos.y) << 12, 0x52);
                self->held = TRUE;
            }
        } else {
            self->held = FALSE;
        }
    }
    if (pull == 0) {
        spritePlace(self->knob, self->pos.x, fxStep(self->knob->y >> 12, self->pos.y, 8));
    } else {
        pull = FX_MulFunc(pull, LEVER_REACH << 12) >> 12;
        spritePlace(self->knob, self->pos.x, self->pos.y + pull);
    }
    self->offset = (self->knob->y >> 12) - self->pos.y;
    spriteListDraw(&self->sprites);
}

}
