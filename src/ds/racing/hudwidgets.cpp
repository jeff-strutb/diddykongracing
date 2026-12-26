/* hudwidgets.cpp: the kinds of widgets of the display over a race: the items the player holds, numbers with and without a
   total, signs, pairs of signs that come from both sides, texts, and the first half of the plate of a racer. */
#include "ds.h"
#include "nitro.h"
#include "hudwidget.h"

/* A box for an item, and the item in it. */
typedef struct {
    Sprite *icon;                               /* 00 */
    Sprite *box;                                /* 04 */
    s32 shown;                                  /* 08: the cell that is drawn */
    s32 wanted;                                 /* 0C: the cell to draw, -1 nothing */
    s32 palette;                                /* 10 */
    u8 isSmall;                                 /* 14 */
    u8 pad15[3];
    s32 priority;                               /* 18 */
    s32 screen;                                 /* 1C */
} HudSlot;

/* The item the player holds, and beside it a second one at the highest level. */
struct HudHeld : HudWidget {
    HudSlot first, second;                      /* 80, A0 */
    s32 level;                                  /* C0: 0 nothing, 1 to 4 */
};

/* A number within limits, with a sign before it. */
struct HudNumber : HudWidget {
    virtual void setRange(s32 min, s32 max);    /* +28 */
    Sprite *label;                              /* 80 */
    Sprite *number;                             /* 84 */
    s32 value;                                  /* 88 */
    fx32 labelScale;                            /* 8C */
    s32 labelPart, numberPart;                  /* 90 */
    u8 hasMin, hasMax;                          /* 98 */
    u8 pad9A[2];
    s32 max, min;                               /* 9C */
    s32 cell, palette;                          /* A4: of the sign */
};

/* A number, a stroke, and the most it can be. */
struct HudFraction : HudNumber {
    Sprite *stroke;                             /* AC */
    Sprite *total;                              /* B0 */
    s32 numberWidth, strokeWidth;               /* B4 */
};

/* Two signs; one comes in from the side it is told, the other from the opposite one. */
struct HudPair : HudWidget {
    Sprite *left, *right;                       /* 80 */
    s32 leftPart, rightPart;                    /* 88 */
};
typedef struct { s32 x, y; } HudPoint;

struct HudIcon : HudWidget {
    Sprite *icon;                               /* 80 */
    s32 part;                                   /* 84 */
    s32 cell, palette;                          /* 88 */
};

struct HudText : HudWidget {
    Sprite *line;                               /* 80 */
    s32 part;                                   /* 84 */
    const u16 *text;                            /* 88 */
};

/* The plate of a racer. Its parts are 0 the face, 1 the name, 2 the place, 3 the item, 5 the bar, 6 the end of the bar. */
struct HudRacer : HudWidget {
    s32 faceCell, facePalette;                  /* 80 */
    Sprite *face;                               /* 88 */
    u8 isFaceHidden;                            /* 8C */
    u8 isFramed;                                /* 8D: a racer steered here */
    u8 pad8E[2];
    Sprite *name;                               /* 90 */
    const u16 *nameText;                        /* 94 */
    s32 place;                                  /* 98: -1 none */
    Sprite *placeSprite;                        /* 9C */
    s32 points, newPoints;                      /* A0 */
    s32 itemCell, itemPalette;                  /* A8 */
    Sprite *item;                               /* B0 */
    s32 fullWidth;                              /* B4 */
    fx32 stretch;                               /* B8: of the bar */
    s32 slideTo;                                /* BC: the row it changes to */
    u8 isSliding;                               /* C0 */
    u8 padC1[3];
    SpriteGroup sprites;                        /* C4 */
};

/* what all the plates share */
typedef struct {
    Sprite *barEnd;                             /* 00 */
    s32 framed;                                 /* 04: plates with a frame */
    s32 count;                                  /* 08: plates */
    Sprite *frame;                              /* 0C */
    Sprite *bar;                                /* 10 */
    Sprite *point;                              /* 14 */
} HudRacerShared;
typedef struct { s32 step, palette, image; } HudPointLook;

/* the cells of an item at its four levels, and the palette */
typedef struct { u16 cell[4]; u16 palette; } HudItemLook;

#define CELL_ITEM_BOX 0x10CD
#define PALETTE_ITEM_BOX 0x10C7
#define CELL_FACE_FRAME 0x119A
#define PALETTE_FACE_FRAME 0x1283
#define FLIP_ACROSS 4

extern "C" {
extern u8 vtHudHeld[], vtHudNumber[], vtHudFraction[], vtHudPair[], vtHudIcon[], vtHudText[], vtHudRacer[],
    vtHudMakePlace[], vtHudGauge[], vtHudClock[], vtHudItem[];
extern const HudItemLook characterFiles[];
extern const u16 hudStrokeText[2];              /* "/" */
extern HudRacerShared hudRacerShared;
extern HudPointLook hudPointLook;
extern u8 *gRacers[];                        /* the racers of the players of this console */
s32 playersGetLocal(void);

void hudRacerMakeThings(HudRacer *self);
void hudRacerMeasure(HudRacer *self);
void hudRacerDrawBar(HudRacer *self);
void hudRacerDrawFrame(HudRacer *self);
void hudRacerDrawPoints(HudRacer *self);

HudFraction *hudFractionInit(HudFraction *self);
void hudSlotMove(HudSlot *self, s32 x, s32 y);
void hudNumberSetSign(HudNumber *self, s32 cell, s32 palette);
void hudNumberSet(HudNumber *self, s32 value);
void hudPairFindPlaces(HudPair *self, HudPoint *left, HudPoint *right);
void hudIconSetCell(HudIcon *self, s32 cell, s32 palette);
void hudTextMeasure(HudText *self);
void hudRacerMakeFace(HudRacer *self);

/* The makers, one for each class. */

/* @implements main:02055FD8 ds hudMakeHeld */
HudWidget *hudMakeHeld(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudHeld));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudHeld;
    }
    return widget;
}

/* @implements main:02055FF4 ds hudMakeGauge */
HudWidget *hudMakeGauge(void)
{
    HudWidget *widget = (HudWidget *) objectNew(0xA8);
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudGauge;
    }
    return widget;
}

/* @implements main:02056010 ds hudMakeRacer */
HudWidget *hudMakeRacer(void)
{
    HudRacer *widget = (HudRacer *) objectNew(sizeof(HudRacer));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudRacer;
        spriteListInit(&widget->sprites);
    }
    return widget;
}

/* @implements main:02056034 ds hudMakeItem */
HudWidget *hudMakeItem(void)
{
    HudWidget *widget = (HudWidget *) objectNew(0x94);
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudItem;
    }
    return widget;
}

/* @implements main:02056050 ds hudMakePlace */
HudWidget *hudMakePlace(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudNumber));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudMakePlace;
    }
    return widget;
}

/* @implements main:0205606C ds hudMakeIcon */
HudWidget *hudMakeIcon(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudIcon));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudIcon;
    }
    return widget;
}

/* @implements main:02056088 ds hudMakeFraction */
HudWidget *hudMakeFraction(void)
{
    HudFraction *widget = (HudFraction *) objectNew(sizeof(HudFraction));
    if (widget != NULL)
        widget = hudFractionInit(widget);
    return widget;
}

/* @implements main:0205609C ds hudMakePair */
HudWidget *hudMakePair(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudPair));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudPair;
    }
    return widget;
}

/* @implements main:020560B8 ds hudMakeText */
HudWidget *hudMakeText(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudText));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudText;
    }
    return widget;
}

/* @implements main:020560D4 ds hudMakeClock */
HudWidget *hudMakeClock(void)
{
    HudWidget *widget = (HudWidget *) objectNew(0xA4);
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudClock;
    }
    return widget;
}

/* @implements main:020560F0 ds hudMakeNumber */
HudWidget *hudMakeNumber(void)
{
    HudWidget *widget = (HudWidget *) objectNew(sizeof(HudNumber));
    if (widget != NULL) {
        hudWidgetInit(widget);
        *(void **) widget = vtHudNumber;
    }
    return widget;
}

/* The held items. */

/* @implements main:0205610C ds hudSlotReset */
void hudSlotReset(HudSlot *self, s32 priority, s32 screen, u8 isSmall)
{
    self->icon = NULL;
    self->box = NULL;
    self->shown = -1;
    self->wanted = -1;
    self->priority = priority;
    self->screen = screen;
    self->isSmall = isSmall;
}

/* @implements main:02056124 ds hudSlotDropIcon */
void hudSlotDropIcon(HudSlot *self)
{
    SPRITE_DROP(self->icon);
    self->shown = -1;
}

/* @implements main:02056140 ds hudSlotDropBox */
void hudSlotDropBox(HudSlot *self)
{
    SPRITE_DROP(self->box);
}

/* @implements main:02056158 ds hudSlotDraw */
void hudSlotDraw(HudSlot *self, s32 x, s32 y, u8 flip)
{
    if (self->shown != self->wanted) {
        if (self->box == NULL) {
            self->box = spriteListAddAt(gSprites, CELL_ITEM_BOX, PALETTE_ITEM_BOX, x, y, self->screen);
            spriteSetPriority(self->box, self->priority);
            if (flip)
                spriteSetFlags(self->box, FLIP_ACROSS);
        }
        SPRITE_DROP(self->icon);
        self->shown = self->wanted;
        if (self->wanted > 0) {
            self->icon = spriteListAddAt(gSprites, self->wanted, self->palette, x, y, self->screen);
            spriteSetPriority(self->icon, self->priority);
            spritePlay(self->icon, FX_ONE);
            if (self->isSmall)
                spriteSetFlags(self->icon, 1);
            if (flip)
                spriteSetFlags(self->icon, FLIP_ACROSS);
        }
    } else {
        hudSlotMove(self, x, y);
    }
}

/* @implements main:02056208 ds hudSlotMove */
void hudSlotMove(HudSlot *self, s32 x, s32 y)
{
    if (self->icon != NULL) {
        spritePlay(self->icon, FX_ONE / 2);
        spritePlace(self->icon, x, y);
        spritePlace(self->box, x, y);
    }
}

/* @implements main:0205623C ds hudSlotSet */
void hudSlotSet(HudSlot *self, s32 cell, s32 palette)
{
    self->wanted = cell;
    self->palette = palette;
}

/* @implements main:02056244 ds hudSlotClear */
void hudSlotClear(HudSlot *self)
{
    self->wanted = -1;
}

/* @implements main:0205624C ds hudHeldDestroy */
HudHeld *hudHeldDestroy(HudHeld *self)
{
    *(void **) self = vtHudHeld;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:02056268 ds hudHeldDelete */
HudHeld *hudHeldDelete(HudHeld *self)
{
    *(void **) self = vtHudHeld;
    self->hide();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0205628C ds hudHeldHide */
void hudHeldHide(HudHeld *self)
{
    hudSlotDropIcon(&self->first);
    hudSlotDropBox(&self->first);
    hudSlotDropIcon(&self->second);
    hudSlotDropBox(&self->second);
    self->level = 0;
    self->isShown = 0;
}

/* @implements main:020562BC ds hudHeldReset */
void hudHeldReset(HudHeld *self)
{
    hudSlotReset(&self->first, self->priority, self->screen, 0);
    hudSlotReset(&self->second, self->priority, self->screen, 1);
    self->level = 0;
    self->flags = WIDGET_REDRAWN_OUTSIDE;
}

/* @implements main:020562EC ds hudHeldDraw */
void hudHeldDraw(HudHeld *self, u16 how)
{
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        hudSlotDraw(&self->first, self->nowX, self->nowY, self->isFlipped);
        hudSlotDraw(&self->second, self->nowX - 48, self->nowY, self->isFlipped);
        self->isShown = 1;
    } else {
        hudSlotMove(&self->first, self->nowX, self->nowY);
        hudSlotMove(&self->second, self->nowX - 48, self->nowY);
    }
}

/* @implements main:02056348 ds hudHeldTell
   the value has the item in bits 0 to 3, its level in bits 4 to 7 and the second item in bits 8 to 11 */
void hudHeldTell(HudHeld *self, s32 what, s32 value)
{
    switch (what) {
    case TELL_VALUE: {
        s32 level, item;
        long held = value;                      /* long: a copy of its own */
        u8 *racer = gRacers[playersGetLocal()];
        if (racer != NULL && racer[0xA9])
            return;
        level = (held >> 4) & 0xF;
        item = held & 0xF;
        if (self->level == 4 && level != 4)
            return;
        switch (level) {
        case 1:
            hudSlotSet(&self->first, characterFiles[item].cell[0], characterFiles[item].palette);
            hudSlotClear(&self->second);
            break;
        case 2:
            hudSlotSet(&self->first, characterFiles[item].cell[1], characterFiles[item].palette);
            hudSlotClear(&self->second);
            break;
        case 3:
            hudSlotSet(&self->first, characterFiles[item].cell[2], characterFiles[item].palette);
            hudSlotClear(&self->second);
            break;
        case 4:
            held = (held >> 8) & 0xF;
            hudSlotSet(&self->first, characterFiles[item].cell[3], characterFiles[item].palette);
            hudSlotSet(&self->second, characterFiles[held].cell[3], characterFiles[held].palette);
            break;
        case 0:
        default:
            hudSlotClear(&self->first);
            hudSlotClear(&self->second);
            break;
        }
        if (self->first.wanted != self->first.shown) {
            hudWidgetLeave(self);
            self->comesAgain = 1;
        } else {
            hudWidgetShow(self);
        }
        self->level = level;
        break;
    }
    }
}

/* @implements main:02056488 ds hudHeldMeasure */
void hudHeldMeasure(HudHeld *self)
{
    self->width = self->second.wanted > 0 ? 80 : 32;
    self->height = 32;
}

/* Numbers. */

/* @implements main:020564A0 ds hudNumberDestroy */
HudNumber *hudNumberDestroy(HudNumber *self)
{
    *(void **) self = vtHudNumber;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020564BC ds hudNumberDelete */
HudNumber *hudNumberDelete(HudNumber *self)
{
    *(void **) self = vtHudNumber;
    self->hide();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020564E0 ds hudNumberDestroyBase */
HudNumber *hudNumberDestroyBase(HudNumber *self)
{
    *(void **) self = vtHudNumber;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020564FC ds hudNumberReset */
void hudNumberReset(HudNumber *self)
{
    self->number = NULL;
    self->label = NULL;
    self->numberPart = -1;
    self->labelPart = -1;
    self->value = 0;
    self->hasMin = 1;
    self->hasMax = 0;
    self->min = 0;
    self->max = 1;
    self->cell = -1;
    self->palette = -1;
    self->labelScale = FX_ONE;
}

/* @implements main:02056550 ds hudNumberHide */
void hudNumberHide(HudNumber *self)
{
    if (self->number != NULL)
        self->number->destroy();
    if (self->label != NULL)
        self->label->destroy();
    self->number = NULL;
    self->label = NULL;
    self->isShown = 0;
}

/* @implements main:02056588 ds hudNumberSetKind */
void hudNumberSetKind(HudNumber *self, const HudKind *kind)
{
    hudWidgetSetKind(self, kind);
    self->numberPart = hudFindPart(0, 1, self->parts);
    self->labelPart = hudFindPart(0, 2, self->parts);
    hudNumberSetSign(self, self->cell, self->palette);
}

/* @implements main:020565C4 ds hudNumberSetSign
   -1 for the usual one */
void hudNumberSetSign(HudNumber *self, s32 cell, s32 palette)
{
    if (cell == -1 || palette == -1) {
        if (self->labelPart > 0) {
            self->cell = self->parts[self->labelPart].cell;
            self->palette = self->parts[self->labelPart].palette;
        } else {
            self->cell = cell;
            self->palette = palette;
        }
    } else {
        self->cell = cell;
        self->palette = palette;
    }
}

/* @implements main:02056624 ds hudNumberSetRange */
void hudNumberSetRange(HudNumber *self, s32 min, s32 max)
{
    self->max = max;
    self->min = min;
    self->hasMax = 1;
    self->hasMin = 1;
    hudNumberSet(self, self->value);
}

/* @implements main:0205664C ds hudNumberMeasure
   three digits, and the sign */
void hudNumberMeasure(HudNumber *self)
{
    s32 low, high, from, to;
    Font *font = fontGet(self->parts[self->numberPart].cell);
    low = self->parts[self->numberPart].x;
    high = low + font->width * 3;
    if (self->labelPart != -1) {
        from = self->parts[self->labelPart].x;
        to = from + self->parts[self->labelPart].width;
        from = from < low ? from : low;
        to = to > high ? to : high;
    } else {
        from = low;
        to = high;
    }
    self->width = to - from;
    low = self->parts[self->numberPart].y;
    high = low + font->height;
    if (self->labelPart != -1) {
        from = self->parts[self->labelPart].y;
        to = from + self->parts[self->labelPart].height;
        from = from < low ? from : low;
        to = to > high ? to : high;
    } else {
        from = low;
        to = high;
    }
    self->height = to - from;
}

/* @implements main:020566F4 ds hudNumberDraw */
void hudNumberDraw(HudNumber *self, u16 how)
{
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        SPRITE_DROP(self->label);
        if (self->cell != -1 && self->palette != -1) {
            self->label = spriteListAddAt(gSprites, self->cell, self->palette,
                                        self->nowX + self->parts[self->labelPart].x,
                                        self->nowY + self->parts[self->labelPart].y, self->screen);
            spriteSetSize(self->label, self->labelScale, self->labelScale, 0);
            if (self->isFlipped || self->parts[self->labelPart].flags & PART_FLIP)
                spriteSetFlags(self->label, FLIP_ACROSS);
            spriteSetPriority(self->label, self->priority);
        }
        SPRITE_DROP(self->number);
        self->number = spriteListAddNumberAt(gSprites, self->value, self->parts[self->numberPart].cell,
                                     self->nowX + self->parts[self->numberPart].x,
                                     self->nowY + self->parts[self->numberPart].y, self->screen);
        if (self->isFlipped || self->parts[self->numberPart].flags & PART_FLIP)
            spriteSetFlags(self->number, FLIP_ACROSS);
        spriteSetPriority(self->number, self->priority);
        return;
    }
    if (how & DRAW_MOVED) {
        if (self->label != NULL) {
            spritePlace(self->label, self->nowX + self->parts[self->labelPart].x,
                        self->nowY + self->parts[self->labelPart].y);
            if (self->parts[self->labelPart].flags & PART_SCALED)
                spritePlay(self->label, FX_ONE);
        }
        spritePlace(self->number, self->nowX + self->parts[self->numberPart].x,
                    self->nowY + self->parts[self->numberPart].y);
    }
    if ((how & 4 || how & DRAW_TURNED) && self->label != NULL)
        spriteSetSize(self->label, self->labelScale, self->labelScale, self->angle);
}

/* @implements main:02056904 ds hudNumberAdd */
void hudNumberAdd(HudNumber *self, s32 n)
{
    if (n != 0) {
        if (self->hasMax) {
            if (self->value + n > self->max)
                self->value = self->max;
        } else {
            self->value += n;
        }
        if (self->isShown)
            self->isChanged = 1;
    }
}

/* @implements main:0205694C ds hudNumberSubtract */
void hudNumberSubtract(HudNumber *self, s32 n)
{
    if (n != 0) {
        if (self->hasMin) {
            if (self->value - n < self->min)
                self->value = self->min;
        } else {
            self->value -= n;
        }
        if (self->isShown)
            self->isChanged = 1;
    }
}

/* @implements main:02056994 ds hudNumberSet */
void hudNumberSet(HudNumber *self, s32 value)
{
    if (self->value != value) {
        self->value = value;
        if (self->hasMin && self->value < self->min)
            self->value = self->min;
        if (self->hasMax && self->value > self->max)
            self->value = self->max;
        if (self->isShown)
            self->isChanged = 1;
    }
}

/* @implements main:020569F8 ds hudNumberGet */
s32 hudNumberGet(HudNumber *self)
{
    return self->value;
}

/* @implements main:02056A00 ds hudNumberTell
   0 what it is, 1 how much more, 2 how much less */
void hudNumberTell(HudNumber *self, s32 what, s32 value)
{
    switch (what) {
    case 0:
        hudNumberSet(self, value);
        break;
    case 1:
        hudNumberAdd(self, value);
        break;
    case 2:
        hudNumberSubtract(self, value);
        break;
    }
}

/* Numbers with their total. */

/* @implements main:02056A28 ds hudFractionInit */
HudFraction *hudFractionInit(HudFraction *self)
{
    hudWidgetInit(self);
    *(void **) self = vtHudFraction;
    self->stroke = NULL;
    self->total = NULL;
    self->label = NULL;
    return self;
}

/* @implements main:02056A50 ds hudFractionDestroy */
HudFraction *hudFractionDestroy(HudFraction *self)
{
    *(void **) self = vtHudFraction;
    self->hide();
    hudNumberDestroyBase(self);
    return self;
}

/* @implements main:02056A6C ds hudFractionDelete */
HudFraction *hudFractionDelete(HudFraction *self)
{
    *(void **) self = vtHudFraction;
    self->hide();
    hudNumberDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02056A90 ds hudFractionHide
   leaves the number itself on the screen */
void hudFractionHide(HudFraction *self)
{
    if (self->stroke != NULL)
        self->stroke->destroy();
    if (self->total != NULL)
        self->total->destroy();
    if (self->label != NULL)
        self->label->destroy();
    self->stroke = NULL;
    self->total = NULL;
    self->label = NULL;
    self->isShown = 0;
}

/* @implements main:02056ADC ds hudFractionReset */
void hudFractionReset(HudFraction *self)
{
    hudNumberReset(self);
    self->hasMin = 1;
    self->hasMax = 1;
}

/* @implements main:02056AF4 ds hudFractionMeasure */
void hudFractionMeasure(HudFraction *self)
{
    s32 low, high, from, to;
    Font *font = fontGet(self->parts[self->numberPart].cell);
    low = self->parts[self->numberPart].x;
    high = low + font->width * 3 - 12;
    if (self->labelPart != -1) {
        from = self->parts[self->labelPart].x;
        to = from + self->parts[self->labelPart].width;
        from = from < low ? from : low;
        to = to > high ? to : high;
    } else {
        from = low;
        to = high;
    }
    self->width = to - from;
    low = self->parts[self->numberPart].y;
    high = low + font->height;
    if (self->labelPart != -1) {
        from = self->parts[self->labelPart].y;
        to = from + self->parts[self->labelPart].height;
        from = from < low ? from : low;
        to = to > high ? to : high;
    } else {
        from = low;
        to = high;
    }
    self->height = to - from;
}

/* @implements main:02056BA0 ds hudFractionDraw */
void hudFractionDraw(HudFraction *self, u16 how)
{
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        if (self->labelPart != -1 && self->label == NULL) {
            self->label = spriteListAddAt(gSprites, self->parts[self->labelPart].cell,
                                        self->parts[self->labelPart].palette,
                                        self->nowX + self->parts[self->labelPart].x,
                                        self->nowY + self->parts[self->labelPart].y, self->screen);
            if (self->parts[self->labelPart].flags & PART_FLIP)
                spriteSetFlags(self->label, FLIP_ACROSS);
            spriteSetPriority(self->label, self->priority);
        }
        if (self->number != NULL)
            self->number->destroy();
        if (self->stroke != NULL)
            self->stroke->destroy();
        if (self->total != NULL)
            self->total->destroy();
        Font *font = fontGet(self->parts[self->numberPart].cell);
        self->number = spriteListAddNumberAt(gSprites, self->value, self->parts[self->numberPart].cell,
                                     self->nowX + self->parts[self->numberPart].x,
                                     self->nowY + self->parts[self->numberPart].y, self->screen);
        self->numberWidth = font->width - 6;
        self->stroke = spriteListAddAsciiAt(gSprites, hudStrokeText, self->parts[self->numberPart].cell,
                                     self->numberWidth + (self->nowX + self->parts[self->numberPart].x),
                                     self->nowY + self->parts[self->numberPart].y, self->screen);
        self->strokeWidth = font->width - 6;
        self->total = spriteListAddNumberAt(gSprites, self->max, self->parts[self->numberPart].cell,
                                    self->strokeWidth
                                        + (self->numberWidth + (self->nowX + self->parts[self->numberPart].x)),
                                    self->nowY + self->parts[self->numberPart].y, self->screen);
        if (self->isFlipped || self->parts[self->numberPart].flags & PART_FLIP) {
            spriteSetFlags(self->number, FLIP_ACROSS);
            spriteSetFlags(self->stroke, FLIP_ACROSS);
            spriteSetFlags(self->total, FLIP_ACROSS);
        }
        spriteSetPriority(self->number, self->priority);
        spriteSetPriority(self->stroke, self->priority);
        spriteSetPriority(self->total, self->priority);
    } else if (how & DRAW_MOVED) {
        if (self->label != NULL)
            spritePlace(self->label, self->nowX + self->parts[self->labelPart].x,
                        self->nowY + self->parts[self->labelPart].y);
        s32 x = self->nowX + self->parts[self->numberPart].x;
        fx32 y = (self->nowY + self->parts[self->numberPart].y) << 12;
        self->number->moveTo(x << 12, y);
        self->stroke->moveTo((x + self->numberWidth) << 12, y);
        self->total->moveTo((self->strokeWidth + (x + self->numberWidth)) << 12, y);
    }
}

/* Pairs of signs. */

/* @implements main:02056E68 ds hudPairDestroy */
HudPair *hudPairDestroy(HudPair *self)
{
    *(void **) self = vtHudPair;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:02056E84 ds hudPairDelete */
HudPair *hudPairDelete(HudPair *self)
{
    *(void **) self = vtHudPair;
    self->hide();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02056EA8 ds hudPairHide */
void hudPairHide(HudPair *self)
{
    if (self->left != NULL)
        self->left->destroy();
    if (self->right != NULL)
        self->right->destroy();
    self->left = NULL;
    self->right = NULL;
    self->isShown = 0;
}

/* @implements main:02056EE0 ds hudPairReset */
void hudPairReset(HudPair *self)
{
    self->left = NULL;
    self->leftPart = -1;
    self->right = NULL;
    self->rightPart = -1;
}

/* @implements main:02056EFC ds hudPairSetKind */
void hudPairSetKind(HudPair *self, const HudKind *kind)
{
    hudWidgetSetKind(self, kind);
    self->leftPart = hudFindPart(0, 2, self->parts);
    self->rightPart = hudFindPart(self->leftPart + 1, 2, self->parts);
}

/* @implements main:02056F2C ds hudPairDraw */
void hudPairDraw(HudPair *self, u16 how)
{
    HudPoint left, right;
    hudPairFindPlaces(self, &left, &right);
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        if (self->left == NULL) {
            self->left = spriteListAddAt(gSprites, self->parts[self->leftPart].cell,
                                       self->parts[self->leftPart].palette, left.x, left.y, self->screen);
            if (self->isFlipped || self->parts[self->leftPart].flags & PART_FLIP)
                spriteSetFlags(self->left, FLIP_ACROSS);
            spriteSetPriority(self->left, self->priority);
        }
        if (self->right == NULL) {
            self->right = spriteListAddAt(gSprites, self->parts[self->rightPart].cell,
                                        self->parts[self->rightPart].palette, right.x, right.y, self->screen);
            if (self->isFlipped || self->parts[self->rightPart].flags & PART_FLIP)
                spriteSetFlags(self->right, FLIP_ACROSS);
            spriteSetPriority(self->right, self->priority);
        }
    } else if (how & DRAW_MOVED) {
        spritePlace(self->left, left.x, left.y);
        spritePlace(self->right, right.x, right.y);
    }
}

/* @implements main:02057070 ds hudPairMeasure */
void hudPairMeasure(HudPair *self)
{
    {
        s32 low = self->parts[self->leftPart].x;
        s32 high = low + self->parts[self->leftPart].width;
        s32 low2 = self->parts[self->rightPart].x;
        s32 high2 = low2 + self->parts[self->rightPart].width;
        low = low < low2 ? low : low2;
        high = high > high2 ? high : high2;
        self->width = high - low;
    }
    {
        s32 low = self->parts[self->leftPart].y;
        s32 high = low + self->parts[self->leftPart].height;
        s32 low2 = self->parts[self->rightPart].y;
        s32 high2 = low2 + self->parts[self->rightPart].height;
        low = low < low2 ? low : low2;
        high = high > high2 ? high : high2;
        self->height = high - low;
    }
}

/* @implements main:020570E4 ds hudPairFindPlaces
   the second is where the first would be seen in a mirror in the middle of the screen */
void hudPairFindPlaces(HudPair *self, HudPoint *left, HudPoint *right)
{
    switch (self->side) {
    case SIDE_RIGHT:
    case SIDE_LEFT:
        left->x = self->nowX + self->parts[self->leftPart].x;
        left->y = self->nowY + self->parts[self->leftPart].y;
        right->x = 256 - self->nowX + self->parts[self->rightPart].x;
        right->y = self->nowY + self->parts[self->rightPart].y;
        break;
    case SIDE_BELOW:
    case SIDE_ABOVE:
        left->x = self->nowX + self->parts[self->leftPart].x;
        left->y = self->nowY + self->parts[self->leftPart].y;
        right->x = self->nowX + self->parts[self->rightPart].x;
        right->y = 192 - self->nowY + self->parts[self->rightPart].y;
        break;
    default:
        left->x = self->nowX;
        left->y = self->nowY;
        right->x = self->nowX;
        right->y = self->nowY;
        break;
    }
}

/* Signs. */

/* @implements main:020571D8 ds hudIconDestroy */
HudIcon *hudIconDestroy(HudIcon *self)
{
    *(void **) self = vtHudIcon;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020571F4 ds hudIconDelete */
HudIcon *hudIconDelete(HudIcon *self)
{
    *(void **) self = vtHudIcon;
    self->hide();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02057218 ds hudIconHide */
void hudIconHide(HudIcon *self)
{
    if (self->icon != NULL)
        self->icon->destroy();
    self->icon = NULL;
    self->isShown = 0;
}

/* @implements main:02057238 ds hudIconReset */
void hudIconReset(HudIcon *self)
{
    self->icon = NULL;
    self->part = -1;
    self->cell = -1;
    self->palette = -1;
}

/* @implements main:02057254 ds hudIconSetKind */
void hudIconSetKind(HudIcon *self, const HudKind *kind)
{
    hudWidgetSetKind(self, kind);
    self->part = hudFindPart(0, 2, self->parts);
    hudIconSetCell(self, self->cell, self->palette);
}

/* @implements main:02057280 ds hudIconSetCell
   -1 for the usual one */
void hudIconSetCell(HudIcon *self, s32 cell, s32 palette)
{
    if (cell == -1 || palette == -1) {
        self->cell = self->parts[self->part].cell;
        self->palette = self->parts[self->part].palette;
    } else {
        self->cell = cell;
        self->palette = palette;
    }
}

/* @implements main:020572D0 ds hudIconDraw */
void hudIconDraw(HudIcon *self, u16 how)
{
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        SPRITE_DROP(self->icon);
        if (self->cell != -1 && self->palette != -1)
            self->icon = spriteListAddAt(gSprites, self->cell, self->palette, self->nowX + self->parts[self->part].x,
                                       self->nowY + self->parts[self->part].y, self->screen);
        if (self->isFlipped || self->parts[self->part].flags & PART_FLIP)
            spriteSetFlags(self->icon, FLIP_ACROSS);
        spriteSetPriority(self->icon, self->priority);
        spriteSetSize(self->icon, self->scale, self->scale, self->angle);
        return;
    }
    if (self->parts[self->part].flags & PART_SCALED)
        spritePlay(self->icon, self->playSpeed);
    if (how & DRAW_MOVED)
        spritePlace(self->icon, self->nowX + self->parts[self->part].x, self->nowY + self->parts[self->part].y);
    if (how & 4 || how & DRAW_TURNED)
        spriteSetSize(self->icon, self->scale, self->scale, self->angle);
}

/* the bytes before a part. Of an enum type, as only that keeps the product until the parts are read, like the ROM */
typedef enum { PART_BYTES = sizeof(HudPart) } PartOffset;
static inline const HudPart *hudPartAt(PartOffset before, const HudPart *parts)
{
    return (const HudPart *) ((const u8 *) parts + before);
}

/* @implements main:02057418 ds hudIconMeasure */
void hudIconMeasure(HudIcon *self)
{
    self->width = hudPartAt((PartOffset) (self->part * PART_BYTES), self->parts)->width;
    self->height = self->parts[self->part].height;
}

/* Texts. */

/* @implements main:02057440 ds hudTextDestroy */
HudText *hudTextDestroy(HudText *self)
{
    *(void **) self = vtHudText;
    self->hide();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:0205745C ds hudTextDelete */
HudText *hudTextDelete(HudText *self)
{
    *(void **) self = vtHudText;
    self->hide();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02057480 ds hudTextHide */
void hudTextHide(HudText *self)
{
    if (self->line != NULL)
        self->line->destroy();
    self->line = NULL;
    self->isShown = 0;
}

/* @implements main:020574A0 ds hudTextReset */
void hudTextReset(HudText *self)
{
    self->line = NULL;
    self->part = -1;
    self->text = NULL;
}

/* @implements main:020574B8 ds hudTextSetKind */
void hudTextSetKind(HudText *self, const HudKind *kind)
{
    hudWidgetSetKind(self, kind);
    self->part = hudFindPart(0, 1, self->parts);
}

/* @implements main:020574D0 ds hudTextSet */
void hudTextSet(HudText *self, const u16 *text)
{
    self->text = text;
    if (self->isShown)
        self->isChanged = 1;
}

/* @implements main:020574E8 ds hudTextDraw */
void hudTextDraw(HudText *self, u16 how)
{
    if (how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        if (self->line != NULL)
            self->line->destroy();
        if (self->text != NULL) {
            self->line = spriteListAddTextAt(gSprites, self->text, self->parts[self->part].cell,
                                       self->nowX + self->parts[self->part].x, self->nowY + self->parts[self->part].y,
                                       self->screen);
            if (self->isFlipped || self->parts[self->part].flags & PART_FLIP)
                spriteSetFlags(self->line, FLIP_ACROSS);
            spriteSetPriority(self->line, self->priority);
            hudTextMeasure(self);
            hudWidgetFindAway(self);
        }
    } else if (how & DRAW_MOVED) {
        if (self->line != NULL)
            spritePlace(self->line, self->nowX + self->parts[self->part].x, self->nowY + self->parts[self->part].y);
    }
}

/* @implements main:020575D8 ds hudTextMeasure */
void hudTextMeasure(HudText *self)
{
    self->width = 0;
    self->height = 0;
    if (self->text != NULL) {
        Font *font = fontGet(self->parts[self->part].cell);
        self->width = textWidth(self->text, (u16) self->parts[self->part].cell);
        self->height = font->height;
    }
}

/* The plate of a racer. */

/* @implements main:02057628 ds hudRacerDestroy */
HudRacer *hudRacerDestroy(HudRacer *self)
{
    *(void **) self = vtHudRacer;
    hudRacerShared.count--;
    if (self->isFramed) {
        hudRacerShared.framed--;
        if (hudRacerShared.framed == 0)
            SPRITE_DROP(hudRacerShared.frame);
    }
    self->hide();
    if (hudRacerShared.count == 0) {
        SPRITE_DROP(hudRacerShared.bar);
        SPRITE_DROP(hudRacerShared.barEnd);
        SPRITE_DROP(hudRacerShared.point);
        hudPointLook.image = -1;
    }
    spriteListDestroy(&self->sprites);
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020576CC ds hudRacerDelete */
HudRacer *hudRacerDelete(HudRacer *self)
{
    *(void **) self = vtHudRacer;
    hudRacerShared.count--;
    if (self->isFramed) {
        hudRacerShared.framed--;
        if (hudRacerShared.framed == 0)
            SPRITE_DROP(hudRacerShared.frame);
    }
    self->hide();
    if (hudRacerShared.count == 0) {
        SPRITE_DROP(hudRacerShared.bar);
        SPRITE_DROP(hudRacerShared.barEnd);
        SPRITE_DROP(hudRacerShared.point);
        hudPointLook.image = -1;
    }
    spriteListDestroy(&self->sprites);
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02057778 ds hudRacerHide */
void hudRacerHide(HudRacer *self)
{
    spriteListRemoveAll(&self->sprites, 1);
    self->face = NULL;
    self->name = NULL;
    self->placeSprite = NULL;
    self->item = NULL;
    self->isShown = 0;
}

/* @implements main:020577A4 ds hudRacerReset */
void hudRacerReset(HudRacer *self)
{
    self->parts = NULL;
    self->faceCell = -1;
    self->facePalette = -1;
    self->face = NULL;
    self->isFaceHidden = 0;
    self->isFramed = 0;
    self->name = NULL;
    self->nameText = NULL;
    self->place = -1;
    self->placeSprite = NULL;
    self->points = 0;
    self->newPoints = 0;
    self->itemCell = -1;
    self->itemPalette = -1;
    self->item = NULL;
    self->fullWidth = 24;
    self->stretch = FX_ONE;
    hudRacerShared.count++;
}

/* @implements main:0205781C ds hudRacerUpdate */
void hudRacerUpdate(HudRacer *self)
{
    hudWidgetUpdate(self);
    if (self->isSliding) {
        s32 step = 5;
        if (self->slideTo < self->nowY)
            step = -5;
        self->nowY += step;
        if ((self->nowY >= self->slideTo && step > 0) || (self->nowY <= self->slideTo && step < 0)) {
            self->nowY = self->slideTo;
            self->isSliding = 0;
        }
        if (self->isShown)
            self->draw(DRAW_MOVED);
    }
    if (self->isShown) {
        spriteListDraw(&self->sprites);
        hudRacerDrawPoints(self);
        hudRacerDrawBar(self);
        if (self->isFramed)
            hudRacerDrawFrame(self);
    }
}

/* @implements main:020578A8 ds hudRacerFindSize */
void hudRacerFindSize(HudRacer *self)
{
    self->width = self->fullWidth + 40;
    self->height = 24;
}

/* @implements main:020578B8 ds hudRacerSetKind */
void hudRacerSetKind(HudRacer *self, const HudKind *kind)
{
    hudWidgetSetKind(self, kind);
}

/* @implements main:020578C0 ds hudRacerDraw
   the place moves the name and the item to the right */
void hudRacerDraw(HudRacer *self, u16 how)
{
    if (how & DRAW_FACE || how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        hudRacerMakeFace(self);
    }
    if (how & DRAW_THINGS || how & DRAW_FIRST || how & DRAW_AGAIN) {
        self->isShown = 1;
        hudRacerMakeThings(self);
        how |= DRAW_MOVED;
    }
    if (how & DRAW_MOVED) {
        spritePlace(self->face, self->nowX + self->parts[0].x, self->nowY + self->parts[0].y);
        s32 shift = 0;
        if (self->placeSprite != NULL) {
            spritePlace(self->placeSprite, self->nowX + self->parts[2].x, self->nowY + self->parts[2].y);
            shift += 13;
        }
        if (self->name != NULL)
            spritePlace(self->name, shift + (self->nowX + self->parts[1].x), self->nowY + self->parts[1].y);
        if (self->item != NULL)
            spritePlace(self->item, shift + (self->nowX + self->parts[3].x), self->nowY + self->parts[3].y);
    }
}

/* @implements main:020579A4 ds hudRacerMakeFace
   makes the face and the name anew, and what the plates share when it is not there yet */
void hudRacerMakeFace(HudRacer *self)
{
    SPRITE_DROP(self->face);
    if (self->faceCell > 0) {
        self->face = spriteListAddAt(&self->sprites, self->faceCell, self->facePalette, self->nowX + self->parts[0].x,
                                   self->nowY + self->parts[0].y, self->screen);
        if (self->isFramed) {
            spriteSetSize(self->face, 0x980, 0x980, 0);
            if (hudRacerShared.frame == NULL)
                hudRacerShared.frame = spriteListAddAt(gSprites, CELL_FACE_FRAME, PALETTE_FACE_FRAME, -24, -24, self->screen);
        }
        spriteSetPriority(self->face, self->priority);
    }
    SPRITE_DROP(self->name);
    if (self->nameText != NULL) {
        self->name = spriteListAddTextAt(&self->sprites, self->nameText, self->parts[1].cell, self->nowX + self->parts[1].x,
                                   self->nowY + self->parts[1].y, self->screen);
        spriteSetPriority(self->name, self->priority);
    }
    if (hudRacerShared.bar == NULL) {
        hudRacerShared.bar = spriteListAddAt(gSprites, self->parts[5].cell, self->parts[5].palette, -48, -48, self->screen);
        spriteSetPriority(hudRacerShared.bar, 2);
        if (self->parts[5].flags & PART_FLIP)
            spriteSetFlags(hudRacerShared.bar, FLIP_ACROSS);
    }
    if (hudRacerShared.barEnd == NULL) {
        hudRacerShared.barEnd = spriteListAddAt(gSprites, self->parts[6].cell, self->parts[6].palette, -48, -48,
                                          self->screen);
        spriteSetPriority(hudRacerShared.barEnd, 2);
        if (self->parts[6].flags & PART_FLIP)
            spriteSetFlags(hudRacerShared.barEnd, FLIP_ACROSS);
    }
    hudRacerMeasure(self);
}
}
