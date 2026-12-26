/* wishpaint.cpp: the mode of the wish shop where a vehicle is painted: three sliders for red, green and blue, a button
   that puts them back to the middle and one that ends it. The colour changes on the vehicle at once. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

/* The steps of the mode. */
#define PAINT_COMES 1
#define PAINT_RUNS 2
#define PAINT_GOES 3

#define DOWN 0x90                               /* the panel starts and ends this far below its place */
#define OK_X 0xBB
#define RESET_X 0x45
#define BUTTON_Y 0xAA
#define PANEL_FRAME 0xB3D
#define SLIDER_FRAME 0xB40
#define PAINT_PALETTE 0xB3C                     /* of the sliders and buttons; the bars have the three before it */
#define BAR_HALF 0x4C                           /* from the middle of a bar to its left end */
#define NOBODY -1

extern "C" {
fx32 fxClamp(fx32 v, fx32 low, fx32 high);        /* held between */
s32 wishPaintValue(WishShop *self, s32 colour, s32 x);
s32 wishPaintSliderX(WishShop *self, s32 colour, s32 value);
void wishPaintReset(WishShop *self, s32 middle);

/* Moves a sprite up or down by whole dots. */
static inline void shiftSprite(Sprite *sprite, s32 down)
{
    sprite->moveTo((sprite->x >> 12) << 12, ((sprite->y >> 12) + down) << 12);
}

/* Moves a sprite sideways only. */
static inline void placeSpriteX(Sprite *sprite, s32 x)
{
    sprite->moveTo(x << 12, (sprite->y >> 12) << 12);
}

/* @implements ov7:02107948 ds wishPaintStart
   Makes the three bars, a slider on each where the colour of the vehicle is, and the two buttons, below the screen. */
void wishPaintStart(WishShop *self)
{
    menuPageAddBack(self, 1);
    self->bars[0] = spriteListAddAt(gSprites, PANEL_FRAME, PANEL_FRAME - 4, 0x6C, 0x4C + DOWN, 1);
    self->bars[1] = spriteListAddAt(gSprites, PANEL_FRAME, PANEL_FRAME - 3, 0x80, 0x7A + DOWN, 1);
    self->bars[2] = spriteListAddAt(gSprites, PANEL_FRAME, PANEL_FRAME - 2, 0x94, 0xA8 + DOWN, 1);
    switch (self->shown) {
    case SHOW_CAR:
        self->colour = gameOptions.vehicles[0].colour;
        break;
    case SHOW_HOVERCRAFT:
        self->colour = gameOptions.vehicles[1].colour;
        break;
    case SHOW_PLANE:
        self->colour = gameOptions.vehicles[2].colour;
        break;
    }
    self->sliders[0] = spriteListAddAt(gSprites, SLIDER_FRAME, PAINT_PALETTE, wishPaintSliderX(self, 0, self->colour[0]),
        0x4C + DOWN, 1);
    self->sliders[1] = spriteListAddAt(gSprites, SLIDER_FRAME, PAINT_PALETTE, wishPaintSliderX(self, 1, self->colour[1]),
        0x7A + DOWN, 1);
    self->sliders[2] = spriteListAddAt(gSprites, SLIDER_FRAME, PAINT_PALETTE, wishPaintSliderX(self, 2, self->colour[2]),
        0xA8 + DOWN, 1);
    s32 blue = self->sliders[2]->x >> 12;
    s32 green = self->sliders[1]->x >> 12;
    self->startX[0] = self->sliders[0]->x >> 12;
    self->startX[1] = green;
    self->startX[2] = blue;
    self->okButton = spriteListAddAt(gSprites, 0xB3F, PAINT_PALETTE, OK_X, 0xD8 + DOWN, 1);
    self->resetButton = spriteListAddAt(gSprites, 0xB3E, PAINT_PALETTE, RESET_X, 0xD8 + DOWN, 1);
    self->dragged = NOBODY;
    self->step = PAINT_COMES;
}

/* @implements ov7:02107B08 ds wishPaintUpdate
   A frame of the mode: the panel comes up, the pen drags the sliders, the panel goes down and the page of the vehicle
   follows. The button back undoes the painting; the other one puts the sliders in the middle. */
void wishPaintUpdate(WishShop *self)
{
    s32 x, y;
    wishShopUpdateModels(self);
    hudUpdate();
    switch (self->step) {
    case PAINT_COMES:
        for (s32 i = 0; i < 3; i++) {
            shiftSprite(self->bars[i], -8);
            shiftSprite(self->sliders[i], -8);
        }
        shiftSprite(self->okButton, -8);
        shiftSprite(self->resetButton, -8);
        if (self->okButton->y >> 12 <= BUTTON_Y)
            self->step = PAINT_RUNS;
        break;
    case PAINT_RUNS: {
        BOOL done = FALSE;
        if (menuPageGetTouch(self, &x, &y)) {
            if (menuPageIsBack(self, x, y)) {
                wishPaintReset(self, FALSE);
                done = TRUE;
                soundMenuBack();
            }
            if (touchIsPressed()) {
                if (isNearMiddle(x, y, OK_X, BUTTON_Y, 0x20, 0x20)) {
                    done = TRUE;
                    soundMenuOpen();
                }
                if (isNearMiddle(x, y, RESET_X, BUTTON_Y, 0x20, 0x20)) {
                    wishPaintReset(self, TRUE);
                    soundMenuMove();
                }
                for (s32 i = 0; i < 3; i++) {
                    if (isNearMiddle(x, y, self->bars[i]->x >> 12, self->bars[i]->y >> 12, 0x56, 0x10))
                        self->dragged = i;
                }
            } else if (touchIsDown() && self->dragged != NOBODY) {
                Sprite *bar = self->bars[self->dragged];
                s32 place = wishPaintSliderX(self, self->dragged, wishPaintValue(self, self->dragged, x));
                self->sliders[self->dragged]->moveTo(place << 12, (bar->y >> 12) << 12);
                if (isNearMiddle(x, y, bar->x >> 12, bar->y >> 12, 0x56, 0xC0)) {
                    s32 moved = self->lastX[self->dragged] - x;
                    s32 sign = moved >> 31;
                    if ((moved ^ sign) - sign >= 6) {
                        soundMenuMove();
                        self->lastX[self->dragged] = x;
                    }
                }
            }
        } else {
            self->dragged = NOBODY;
        }
        self->colour[0] = wishPaintValue(self, 0, self->sliders[0]->x >> 12);
        self->colour[1] = wishPaintValue(self, 1, self->sliders[1]->x >> 12);
        self->colour[2] = wishPaintValue(self, 2, self->sliders[2]->x >> 12);
        if (done)
            self->step = PAINT_GOES;
        break;
    }
    case PAINT_GOES:
        for (s32 i = 0; i < 3; i++) {
            shiftSprite(self->bars[i], 8);
            shiftSprite(self->sliders[i], 8);
        }
        shiftSprite(self->okButton, 8);
        shiftSprite(self->resetButton, 8);
        if (self->okButton->y >> 12 > 0xD8 + DOWN) {
            self->nextMode = MODE_PAGES;
            menuPagesTurn(self);
            switch (self->shown) {
            case SHOW_CAR:
                self->page = PAGE_CAR;
                break;
            case SHOW_HOVERCRAFT:
                self->page = PAGE_HOVERCRAFT;
                break;
            case SHOW_PLANE:
                self->page = PAGE_PLANE;
                break;
            }
            self->nextPage = self->page;
        }
        break;
    }
}

/* @implements ov7:02107E40 ds wishPaintEnd
   Takes the panel away. */
void wishPaintEnd(WishShop *self)
{
    spriteRemoveIn(&self->resetButton);
    spriteRemoveIn(&self->okButton);
    for (s32 i = 0; i < 3; i++) {
        spriteRemoveIn(&self->sliders[i]);
        spriteRemoveIn(&self->bars[i]);
    }
}

/* @implements ov7:02107E80 ds wishPaintValue
   The value of a colour, 0 to 1, for a place of its slider. */
s32 wishPaintValue(WishShop *self, s32 colour, s32 x)
{
    return fxClamp(FX_MulFunc((x - ((self->bars[colour]->x >> 12) - BAR_HALF)) << 12, 0x1A), 0, FX_ONE);
}

/* @implements ov7:02107EAC ds wishPaintSliderX
   The place of the slider for a value of its colour. */
s32 wishPaintSliderX(WishShop *self, s32 colour, s32 value)
{
    s32 x = FX_MulFunc(value, 0x9C000) >> 12;
    x += (self->bars[colour]->x >> 12) - BAR_HALF;
    return x;
}

/* @implements ov7:02107ED4 ds wishPaintReset
   Puts the sliders in the middle, or back where they were at the start. */
void wishPaintReset(WishShop *self, s32 middle)
{
    if (middle) {
        placeSpriteX(self->sliders[0], (self->bars[0]->x >> 12) + 0x50);
        placeSpriteX(self->sliders[1], (self->bars[1]->x >> 12) + 0x50);
        placeSpriteX(self->sliders[2], (self->bars[2]->x >> 12) + 0x50);
    } else {
        placeSpriteX(self->sliders[0], self->startX[0]);
        placeSpriteX(self->sliders[1], self->startX[1]);
        placeSpriteX(self->sliders[2], self->startX[2]);
    }
}
}
