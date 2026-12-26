/* hudparts.cpp: parts of the display over the race: the plate of a racer (face, name, points, the power-up it holds, its
   place), the place with its ending ("1st"), the gauge of eight steps, the clock, and the picture of what is held.
   All are of one kind: a part is told of a value by set(), draws itself when draw() says why, and keeps its sprites. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define SPOT_HIDDEN 1                           /* HudSpot.flags: drawn hidden */
#define PART_REDRAWN_OUTSIDE 2                  /* HudPart.flags */
#define DRAW_MOVED 0x01                         /* the reasons draw() is given */
#define DRAW_FIRST 0x08
#define DRAW_AGAIN 0x10
#define SPRITE_HIDDEN 0x04
#define SPRITE_OFF 0x40

typedef struct SpriteList SpriteList;

struct Sprite {
    virtual void v00();
    virtual void destroy();                     /* +04 */
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void remove();                      /* +10 */
    u8 pad04[0x50];
    s32 width;                                  /* 54: of a line of text */
    u8 pad58[0x44];
    u8 *font;                                   /* 9C: of a line of text: width, height, ..., across, down */
};

/* one place in the layout of a part */
typedef struct {
    s32 key;
    s16 image;
    s16 palette;
    s32 width;
    s32 height;
    s32 x, y;                                   /* 10, 14 */
    s8 flags;                                   /* 18: SPOT_ */
    u8 pad19[3];
} HudSpot;

typedef struct { s32 slot; s32 widgetClass; HudSpot *layout; } HudSetup;

struct HudPart {
    virtual void measure();                     /* +00 */
    virtual void draw(u32 why);                 /* +04 */
    virtual void set(s32 what, s32 value);      /* +08 */
    virtual void clear();                       /* +0C */
    virtual void destroy();                     /* +10 */
    virtual void remove();                      /* +14 */
    virtual void reset();                       /* +18 */
    virtual void update();                      /* +1C */
    virtual void setup(HudSetup *from);         /* +20 */
    virtual void appear(s32 how, s32 a, s32 b, s32 c);  /* +24 */
    u8 pad04[0xC];
    s32 slot;                                   /* 10: the racer it belongs to */
    HudSpot *layout;                            /* 14 */
    u8 pad18[4];
    s32 screen;                                 /* 1C */
    u8 pad20[8];
    s32 x, y;                                   /* 28, 2C */
    u8 pad30[0x24];
    u8 changed;                                 /* 54 */
    u8 faceChanged;                             /* 55 */
    u8 thingsChanged;                           /* 56 */
    u8 shown;                                   /* 57 */
    u8 pad58[4];
    s32 width, height;                          /* 5C, 60 */
    u8 flags;                                   /* 64: PART_ */
    u8 pad65;
    u16 angle;                                  /* 66 */
    u8 pad68[4];
    s32 priority;                               /* 6C */
    u8 pad70[0xC];
    u8 hidden;                                  /* 7C */
    u8 pad7D[3];
};

struct HudRacer : HudPart {
    s32 faceImage, facePalette;                 /* 80, 84 */
    Sprite *face;                               /* 88 */
    u8 faceHidden;                              /* 8C */
    u8 framed;                                  /* 8D: the frame of the racer steered here */
    u8 pad8E[2];
    Sprite *name;                               /* 90 */
    s32 nameText;                               /* 94 */
    s32 place;                                  /* 98: -1 none */
    Sprite *placeSprite;                        /* 9C */
    s32 points;                                 /* A0 */
    s32 newPoints;                              /* A4: these blink */
    s32 itemImage, itemPalette;                 /* A8, AC */
    Sprite *item;                               /* B0 */
    s32 fullWidth;                              /* B4 */
    fx32 stretch;                               /* B8: of the bar behind it */
    s32 slideTo;                                /* BC */
    u8 sliding;                                 /* C0 */
    u8 padC1[3];
    u8 sprites[0xC];                            /* C4 */
};

struct HudPlace : HudPart {
    Sprite *ending;                             /* 80 */
    Sprite *digit;                              /* 84 */
    s32 place;                                  /* 88 */
    fx32 labelScale;                            /* 8C */
    s32 labelPart, numberPart;                  /* 90, 94: -1 none */
    u8 hasMin, hasMax;                          /* 98, 99 */
    u8 pad9A[2];
    s32 max, min;                               /* 9C, A0 */
    s32 image, palette;                         /* A4, A8 */
};

struct HudGauge : HudPart {
    Sprite *back;                               /* 80 */
    Sprite *top;                                /* 84 */
    Sprite *steps[7];                           /* 88 */
    u8 level;                                   /* A4 */
};

struct HudClock : HudPart {
    Sprite *line;                               /* 80 */
    char text[0x14];                            /* 84 */
    s32 letterWidth, letterHeight;              /* 98, 9C */
    s32 spot;                                   /* A0 */
};

struct HudItem : HudPart {
    Sprite *sprite;                             /* 80 */
    s32 image, palette;                         /* 84, 88: as drawn */
    s32 newImage, newPalette;                   /* 8C, 90 */
};

typedef struct { s32 image, palette; } HudPicture;

/* what all the plates share */
typedef struct {
    Sprite *barEnd;                             /* 00 */
    s32 framed;                                 /* 04 */
    s32 count;                                  /* 08 */
    Sprite *frame;                              /* 0C */
    Sprite *bar;                                /* 10 */
    Sprite *point;                              /* 14 */
} HudRacerShared;

typedef struct { s32 step, palette, image; } HudPointLook;

extern HudRacerShared hudRacerShared;
extern HudPointLook hudPointLook;
extern HudPicture hudPlacePictures[];
extern s32 hudPlaceShifts[];                        /* how far each digit stands to the side */
extern struct { u16 image, palette; } hudItemPictures[];
extern u8 clockDigitWidths[];                         /* the widths of the clock's digits */
extern SpriteList *gSprites;
extern u32 gFrame;                          /* counts the frames */
extern u8 vtHudGauge[], vtHudClock[], vtHudItem[];

void spriteSetFlags(Sprite *self, u32 flags);
void spriteClearFlags(Sprite *self, u32 flags);
void spriteSetPriority(Sprite *self, s32 priority);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, u16 angle);
void spriteDrawAt(Sprite *self, s32 x, s32 y, u32 flags);
void spriteDrawSizedAt(Sprite *self, s32 x, s32 y, fx32 scaleX, fx32 scaleY, u16 angle, u32 flags);
void spriteListSetOrder(SpriteList *list, Sprite *sprite, s32 layer, s32 priority);
Sprite *spriteListAdd(SpriteList *list, s32 image, s32 palette, s32 screen);
Sprite *spriteListAddAt(SpriteList *list, s32 image, s32 palette, s32 x, s32 y, s32 screen);
Sprite *spriteListAddNumberAt(SpriteList *list, s32 number, s32 font, s32 x, s32 y, s32 screen);
u8 *fontGet(s32 font);
void timeToAscii(s32 frames, char *text);
void objectFree(void *p);
void hudWidgetDestroyBase(HudPart *self);
void hudWidgetSetKind(HudPart *self, HudSetup *from);
void hudWidgetSetSlide(HudPart *self, s32 how, s32 a, s32 b, s32 c);
void hudWidgetLeave(HudPart *self);
s32 hudFindPart(s32 from, s32 key, HudSpot *layout);
HudRacer *hudFind(s32 slot, s32 kind);
void hudDrawDigit(s32 digit, s32 x, s32 y, u8 hidden);
void hudNumberDestroyBase(HudPlace *self);
void hudNumberReset(HudPlace *self);
void hudNumberHide(HudPlace *self);

void hudRacerMeasure(HudRacer *self);
void hudRacerSetHidden(HudRacer *self, BOOL hidden);
void hudRacerSetPlace(HudRacer *self, s32 place);
void hudRacerSetItem(HudRacer *self, s32 image, s32 palette);
void hudRacerMakePoint(HudRacer *self);
void hudRacerSwap(HudRacer *a, HudRacer *b);
void hudGaugeSetLevel(HudGauge *self, s32 level);
void hudClockSetTime(HudClock *self, s32 frames);

static inline void spriteMoveTo(Sprite *self, s32 x, s32 y) { self->moveTo(x << 12, y << 12); }

/* @implements main:02057B30 ds hudRacerMakeThings
   makes the pictures of the place and of the power-up anew */
void hudRacerMakeThings(HudRacer *self)
{
    if (self->placeSprite != NULL) {
        self->placeSprite->remove();
        self->placeSprite = NULL;
    }
    if (self->place != -1) {
        self->placeSprite = spriteListAddNumberAt((SpriteList *) self->sprites, self->place, self->layout[2].image,
                                          self->x + self->layout[2].x, self->y + self->layout[2].y, self->screen);
        spriteSetPriority(self->placeSprite, self->priority);
    }
    if (self->item != NULL) {
        self->item->remove();
        self->item = NULL;
    }
    if (self->itemImage > 0) {
        self->item = spriteListAddAt((SpriteList *) self->sprites, self->itemImage, self->itemPalette,
                                   self->x + self->layout[3].x, self->y + self->layout[3].y, self->screen);
        spriteSetSize(self->item, 0x99A, 0x99A, 0);
        spriteSetPriority(self->item, self->priority);
    }
    hudRacerMeasure(self);
}

/* @implements main:02057C00 ds hudRacerSet
   5 points, 6 points just won, 7 the power-up, 8 the place, 9 hides the face, 10 changes rows with another racer, 11 is
   there at once */
void hudRacerSet(HudRacer *self, s32 what, s32 value)
{
    switch (what) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
        break;
    case 5:
        self->points = value;
        hudRacerMeasure(self);
        break;
    case 6:
        self->newPoints = value;
        hudRacerMeasure(self);
        break;
    case 7:
        hudRacerSetItem(self, hudPlacePictures[value].image, hudPlacePictures[value].palette);
        break;
    case 8:
        hudRacerSetPlace(self, value);
        break;
    case 9:
        hudRacerSetHidden(self, value ? TRUE : FALSE);
        break;
    case 10:
        hudRacerSwap(self, hudFind(self->slot, value));
        break;
    case 11:
        if (self->sliding) {
            self->y = self->slideTo;
            self->sliding = FALSE;
        }
        break;
    }
}

/* @implements main:02057C9C ds hudRacerMeasure
   the width of the plate by the longest thing on it, 96 at most for the bar */
void hudRacerMeasure(HudRacer *self)
{
    s32 width = 0;
    s32 full;

    if (self->name != NULL)
        width = self->name->width;
    if (self->points > 0 || self->newPoints > 0) {
        s32 row = hudPointLook.step * (self->points + self->newPoints) + 5;
        if (row > width)
            width = row;
    }
    if (self->item != NULL && self->layout[3].width > width)
        width = self->layout[3].width;
    if (self->placeSprite != NULL)
        width += 13;
    full = self->layout[5].width;
    self->fullWidth = width;
    if (width > 0x60)
        width = 0x60;
    self->stretch = FX_Div(width << 12, full << 12);
}

/* @implements main:02057D1C ds hudRacerSetFace
   with the frame round it for the racer steered here */
void hudRacerSetFace(HudRacer *self, s32 image, s32 palette, BOOL framed)
{
    self->faceImage = image;
    self->facePalette = palette;
    if (!self->framed && framed) {
        self->framed = TRUE;
        hudRacerShared.framed++;
    }
    self->faceChanged = TRUE;
}

/* @implements main:02057D58 ds hudRacerSetHidden */
void hudRacerSetHidden(HudRacer *self, BOOL hidden)
{
    self->faceHidden = hidden;
    if (self->face != NULL) {
        if (self->faceHidden)
            spriteSetFlags(self->face, SPRITE_HIDDEN);
        else
            spriteClearFlags(self->face, SPRITE_HIDDEN);
    }
}

/* @implements main:02057D88 ds hudRacerSetName */
void hudRacerSetName(HudRacer *self, s32 text)
{
    self->nameText = text;
    self->faceChanged = TRUE;
}

/* @implements main:02057D98 ds hudRacerSetPlace */
void hudRacerSetPlace(HudRacer *self, s32 place)
{
    self->place = place;
    self->thingsChanged = TRUE;
}

/* @implements main:02057DA8 ds hudRacerSetItem */
void hudRacerSetItem(HudRacer *self, s32 image, s32 palette)
{
    self->itemImage = image;
    self->itemPalette = palette;
    self->thingsChanged = TRUE;
}

/* @implements main:02057DBC ds hudRacerSetPointPicture
   what one point looks like, on all plates */
void hudRacerSetPointPicture(s32 image, s32 palette)
{
    hudPointLook.image = image;
    hudPointLook.palette = palette;
}

/* @implements main:02057DC8 ds hudRacerSetPointStep
   how far the points stand apart; -1 for the usual 12 */
void hudRacerSetPointStep(s32 step)
{
    if (step != -1)
        hudPointLook.step = step;
    else
        hudPointLook.step = 12;
}

/* @implements main:02057DE4 ds hudRacerMakePoint
   the one sprite with which all points are drawn */
void hudRacerMakePoint(HudRacer *self)
{
    if (hudRacerShared.point != NULL) {
        hudRacerShared.point->remove();
        hudRacerShared.point = NULL;
    }
    if (hudPointLook.image > 0) {
        hudRacerShared.point = spriteListAddAt(gSprites, hudPointLook.image, hudPointLook.palette, -48, -48, self->screen);
        spriteSetPriority(hudRacerShared.point, self->priority);
        if (hudPointLook.step == -1)
            hudPointLook.step = 12;
    }
}

/* @implements main:02057E44 ds hudRacerSwap
   each plate slides to where the other stands or is going */
void hudRacerSwap(HudRacer *a, HudRacer *b)
{
    s32 toB = b->sliding ? b->slideTo : b->y;
    s32 toA = a->sliding ? a->slideTo : a->y;

    a->sliding = TRUE;
    b->sliding = TRUE;
    a->slideTo = toB;
    b->slideTo = toA;
}

/* @implements main:02057E88 ds hudRacerDrawBar
   the bar behind the plate, stretched, and its end */
void hudRacerDrawBar(HudRacer *self)
{
    if (hudRacerShared.bar != NULL && hudRacerShared.barEnd != NULL) {
        spriteDrawSizedAt(hudRacerShared.bar, self->x + self->layout[5].x, self->y + self->layout[5].y, self->stretch, FX_ONE, 0, 4);
        spriteDrawSizedAt(hudRacerShared.barEnd, self->layout[6].x + (self->x + self->fullWidth), self->y + self->layout[6].y,
                      FX_ONE, FX_ONE, 0, 4);
    }
}

/* @implements main:02057F04 ds hudRacerDrawFrame */
void hudRacerDrawFrame(HudRacer *self)
{
    if (hudRacerShared.frame != NULL)
        spriteDrawAt(hudRacerShared.frame, self->x + self->layout[0].x, self->y + self->layout[0].y, 0);
}

/* @implements main:02057F2C ds hudRacerDrawPoints
   from the last to the first; those just won are left out every other eight frames */
void hudRacerDrawPoints(HudRacer *self)
{
    if (self->points > 0 || self->newPoints > 0) {
        s32 count, x, down, y;

        if (hudRacerShared.point == NULL)
            hudRacerMakePoint(self);
        count = self->points;
        if (!(gFrame & 8))
            count += self->newPoints;
        x = self->x + self->layout[4].x + hudPointLook.step * (count - 1);
        y = self->y;
        down = self->layout[4].y;
        if (self->place != -1)
            x += 13;
        for (s32 i = 0; i < count; i++) {
            spriteDrawAt(hudRacerShared.point, x, y + down, 0);
            x -= hudPointLook.step;
        }
    }
}

/* @implements main:02057FC4 ds hudPlaceDestroy */
HudPlace *hudPlaceDestroy(HudPlace *self)
{
    hudNumberDestroyBase(self);
    return self;
}

/* @implements main:02057FD0 ds hudPlaceDelete */
HudPlace *hudPlaceDelete(HudPlace *self)
{
    hudNumberDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02057FE4 ds hudPlaceClear */
void hudPlaceClear(HudPlace *self)
{
    hudNumberHide(self);
}

/* @implements main:02057FEC ds hudPlaceReset */
void hudPlaceReset(HudPlace *self)
{
    hudNumberReset(self);
    self->max = 9;
    self->min = 1;
    self->hasMax = 1;
    self->hasMin = 1;
    self->place = 1;
    self->layout = NULL;
    self->numberPart = -1;
    self->labelPart = -1;
}

/* @implements main:02058028 ds hudPlaceMeasure */
void hudPlaceMeasure(HudPlace *self)
{
    self->width = 32;
    self->height = 32;
}

/* @implements main:02058030 ds hudPlaceSetup */
void hudPlaceSetup(HudPlace *self, HudSetup *from)
{
    self->slot = from->slot;
}

/* @implements main:02058038 ds hudPlaceDraw
   the digit and its ending: "st", "nd", "rd", "th" */
void hudPlaceDraw(HudPlace *self, u32 why)
{
    if ((why & DRAW_FIRST) || (why & DRAW_AGAIN)) {
        s32 image, palette;

        self->shown = TRUE;
        if (self->digit != NULL)
            self->digit->remove();
        self->digit = spriteListAddNumberAt(gSprites, self->place, 4, self->x + hudPlaceShifts[self->place - 1], self->y, self->screen);
        spriteSetPriority(self->digit, self->priority);
        switch (self->place) {
        case 1:
            image = 0x8F8;
            palette = 0x903;
            break;
        case 2:
            image = 0x8F9;
            palette = 0x904;
            break;
        case 3:
            image = 0x8FA;
            palette = 0x905;
            break;
        default:
            image = 0x8FB;
            palette = 0x906;
            break;
        }
        if (self->ending != NULL)
            self->ending->remove();
        self->ending = spriteListAddAt(gSprites, image, palette, self->x + 32, self->y + 8, self->screen);
        spriteSetPriority(self->ending, self->priority);
        if (self->hidden) {
            spriteSetFlags(self->digit, SPRITE_HIDDEN);
            spriteSetFlags(self->ending, SPRITE_HIDDEN);
        }
    } else if (why & DRAW_MOVED) {
        spriteMoveTo(self->digit, self->x + hudPlaceShifts[self->place - 1], self->y);
        spriteMoveTo(self->ending, self->x + 32, self->y + 8);
    }
}

/* @implements main:02058188 ds hudGaugeDestroy */
HudGauge *hudGaugeDestroy(HudGauge *self)
{
    *(void **) self = vtHudGauge;
    self->clear();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020581A4 ds hudGaugeDelete */
HudGauge *hudGaugeDelete(HudGauge *self)
{
    *(void **) self = vtHudGauge;
    self->clear();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020581C8 ds hudGaugeReset */
void hudGaugeReset(HudGauge *self)
{
}

/* @implements main:020581CC ds hudGaugeClear */
void hudGaugeClear(HudGauge *self)
{
    if (self->back != NULL) {
        self->back->remove();
        self->back = NULL;
    }
    if (self->top != NULL) {
        self->top->remove();
        self->top = NULL;
    }
    for (s32 i = 0; i < 7; i++) {
        if (self->steps[i] != NULL) {
            self->steps[i]->remove();
            self->steps[i] = NULL;
        }
    }
}

/* @implements main:02058224 ds hudGaugeMeasure */
void hudGaugeMeasure(HudGauge *self)
{
    self->width = 32;
    self->height = 32;
}

/* @implements main:0205822C ds hudGaugeSet */
void hudGaugeSet(HudGauge *self, s32 what, s32 value)
{
    if (what == 0)
        hudGaugeSetLevel(self, value);
}

/* @implements main:0205823C ds hudGaugeSetLevel */
void hudGaugeSetLevel(HudGauge *self, s32 level)
{
    self->level = level;
}

/* @implements main:02058244 ds hudGaugeDraw
   a step for each level, 7 points high, and the top above the last */
void hudGaugeDraw(HudGauge *self, u32 why)
{
    if ((why & DRAW_FIRST) || (why & DRAW_AGAIN)) {
        self->clear();
        self->shown = TRUE;
        self->back = spriteListAdd(gSprites, 0x1416, 0x1417, self->screen);
        spriteListSetOrder(gSprites, self->back, 0x96, self->priority);
        spriteMoveTo(self->back, self->x, self->y);
        self->top = spriteListAdd(gSprites, 0x1415, 0x1417, self->screen);
        spriteListSetOrder(gSprites, self->top, 0x94, self->priority);
        spriteMoveTo(self->top, -64, 0);
        spriteSetFlags(self->top, SPRITE_OFF);
        for (s32 i = 0; i < 7; i++) {
            self->steps[i] = spriteListAdd(gSprites, 0x1433, 0x1417, self->screen);
            spriteListSetOrder(gSprites, self->steps[i], 0x95, self->priority);
            spriteMoveTo(self->steps[i], -64, 0);
            spriteSetFlags(self->steps[i], SPRITE_OFF);
        }
    } else if (why & DRAW_MOVED) {
        spriteMoveTo(self->back, self->x, self->y);
        if (self->level != 0) {
            spriteMoveTo(self->top, self->x, self->y - (self->level - 1) * 7);
            spriteClearFlags(self->top, SPRITE_OFF);
            for (s32 i = 2; i <= self->level; i++) {
                spriteMoveTo(self->steps[i - 2], self->x, self->y - (i - 2) * 7);
                spriteClearFlags(self->steps[i - 2], SPRITE_OFF);
            }
        }
    }
}

/* @implements main:020583DC ds hudClockDestroy */
HudClock *hudClockDestroy(HudClock *self)
{
    *(void **) self = vtHudClock;
    self->clear();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020583F8 ds hudClockDelete */
HudClock *hudClockDelete(HudClock *self)
{
    *(void **) self = vtHudClock;
    self->clear();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0205841C ds hudClockClear */
void hudClockClear(HudClock *self)
{
    if (self->line != NULL)
        self->line->remove();
    self->line = NULL;
    self->shown = FALSE;
}

/* @implements main:0205843C ds hudClockReset */
void hudClockReset(HudClock *self)
{
    self->line = NULL;
    self->spot = -1;
    MI_CpuFill8(self->text, 0, sizeof(self->text));
    hudClockSetTime(self, 0);
}

/* @implements main:02058464 ds hudClockSetup */
void hudClockSetup(HudClock *self, HudSetup *from)
{
    u8 *font;

    hudWidgetSetKind(self, from);
    self->spot = hudFindPart(0, 1, self->layout);
    font = fontGet(self->layout[self->spot].image);
    self->letterWidth = font[0x10];
    self->letterHeight = font[0x11];
}

/* @implements main:020584A4 ds hudClockDraw
   each figure by itself, since they are not of one width */
void hudClockDraw(HudClock *self, u32 why)
{
    if ((why & DRAW_FIRST) || (why & DRAW_AGAIN) || (why & DRAW_MOVED)) {
        s32 down, y;
        bool hidden;
        s32 x, i;

        self->shown = TRUE;
        i = 0;
        x = self->x + self->layout[self->spot].x;
        y = self->y;
        down = self->layout[self->spot].y;
        hidden = false;
        if (self->hidden || (self->layout[self->spot].flags & SPOT_HIDDEN))
            hidden = true;
        while (self->text[i] != 0) {
            s8 digit = self->text[i] - '0';
            hudDrawDigit(digit, x, y + down, hidden);
            x += clockDigitWidths[digit];
            i++;
        }
    }
}

/* @implements main:0205853C ds hudClockSet */
void hudClockSet(HudClock *self, s32 what, s32 value)
{
    if (what == 0) {
        hudClockSetTime(self, value);
        self->changed = TRUE;
    }
}

/* @implements main:02058554 ds hudClockSetTime */
void hudClockSetTime(HudClock *self, s32 frames)
{
    timeToAscii(frames, self->text);
}

/* @implements main:02058564 ds hudClockMeasure
   from its left side to its right one */
void hudClockMeasure(HudClock *self)
{
    if (self->line != NULL) {
        u32 left = self->layout[self->spot].x;
        s32 right = left + self->line->font[0] * self->line->font[0xA];
        self->width = right - (s32) left;
        self->height = self->line->font[1] * self->line->font[0xB];
    } else {
        u32 left = self->layout[self->spot].x;
        s32 right = left + self->letterWidth * 8;
        self->width = right - (s32) left;
        self->height = self->letterHeight;
    }
}

/* @implements main:020585D0 ds hudItemDestroy */
HudItem *hudItemDestroy(HudItem *self)
{
    *(void **) self = vtHudItem;
    self->clear();
    hudWidgetDestroyBase(self);
    return self;
}

/* @implements main:020585EC ds hudItemDelete */
HudItem *hudItemDelete(HudItem *self)
{
    *(void **) self = vtHudItem;
    self->clear();
    hudWidgetDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02058610 ds hudItemClear */
void hudItemClear(HudItem *self)
{
    if (self->sprite != NULL)
        self->sprite->remove();
    self->sprite = NULL;
    self->shown = FALSE;
}

/* @implements main:02058630 ds hudItemReset */
void hudItemReset(HudItem *self)
{
    self->sprite = NULL;
    self->image = -1;
    self->palette = -1;
    self->newImage = -1;
    self->newPalette = -1;
    self->flags = PART_REDRAWN_OUTSIDE;
}

/* @implements main:0205865C ds hudItemSetup */
void hudItemSetup(HudItem *self, HudSetup *from)
{
    hudWidgetSetKind(self, from);
    self->image = -1;
    self->palette = -1;
}

/* @implements main:02058674 ds hudItemAppear
   always comes in the second way */
void hudItemAppear(HudItem *self, s32 how, s32 a, s32 b, s32 c)
{
    hudWidgetSetSlide(self, 2, a, b, 1);
}

/* @implements main:02058684 ds hudItemDraw */
void hudItemDraw(HudItem *self, u32 why)
{
    if ((why & DRAW_FIRST) || (why & DRAW_AGAIN)) {
        self->shown = TRUE;
        if (self->image != self->newImage || self->palette != self->newPalette) {
            if (self->sprite != NULL) {
                self->sprite->remove();
                self->sprite = NULL;
            }
            self->image = self->newImage;
            self->palette = self->newPalette;
            if (self->image != 0 && self->palette != 0) {
                self->sprite = spriteListAddAt(gSprites, self->image, self->palette, self->x, self->y, self->screen);
                spriteSetPriority(self->sprite, self->priority);
                if (self->hidden)
                    spriteSetFlags(self->sprite, SPRITE_HIDDEN);
            }
        }
    } else if (self->sprite != NULL) {
        if (why & DRAW_MOVED)
            spriteMoveTo(self->sprite, self->x, self->y);
        if ((why & 4) || (why & 2))
            spriteSetSize(self->sprite, FX_ONE, FX_ONE, self->angle);
    }
}

/* @implements main:02058788 ds hudItemSet */
void hudItemSet(HudItem *self, s32 what, s32 value)
{
    if (what == 0) {
        self->newImage = hudItemPictures[value].image;
        self->newPalette = hudItemPictures[value].palette;
        hudWidgetLeave(self);
    }
}

/* @implements main:020587B4 ds hudItemMeasure */
void hudItemMeasure(HudItem *self)
{
    self->width = 32;
    self->height = 32;
}

}
