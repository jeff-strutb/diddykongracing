/* hudwidget.h: the display over a race: a list of widgets (numbers, signs, a row for each player) that slide in and
   out at the edges of the screens and are told what to show by kind and owner. */
#ifndef DS_HUDWIDGET_H
#define DS_HUDWIDGET_H
#include "menuparts.h"

/* One piece of a widget. A widget of a kind has up to 8 of them, told apart by their role. */
typedef struct {
    s32 role;                                   /* 00 */
    s16 cell;                                   /* 04: a font where the piece is a number or a text */
    s16 palette;                                /* 06 */
    s32 width, height;                          /* 08 */
    s32 x, y;                                   /* 10: from the place of the widget */
    s8 flags;                                   /* 18 */
    u8 pad19[3];
} HudPart;
enum { PART_FLIP = 1, PART_SCALED = 2 };

/* A kind of widget: what is made for it and of which parts. */
typedef struct { s32 kind; s32 widgetClass; const HudPart *parts; } HudKind;

/* how a widget comes and goes */
enum {
    SLIDE_NONE,
    SLIDE_IN_AND_OUT,                           /* in when it is told something, out again after some frames */
    SLIDE_IN_TURNS,                             /* out and in again */
    SLIDE_TO,                                   /* in or out, and stays */
    SLIDE_AT_ONCE
};
enum { SIDE_BELOW, SIDE_ABOVE, SIDE_RIGHT, SIDE_LEFT };
enum { WIDGET_SPINS = 1, WIDGET_REDRAWN_OUTSIDE = 2, WIDGET_STOPPED = 4, WIDGET_NO_REDRAW = 8 };
/* what draw() is told */
enum {
    DRAW_MOVED = 1, DRAW_TURNED = 2, DRAW_FIRST = 8, DRAW_AGAIN = 0x10, DRAW_OUT = 0x20, DRAW_MEASURE = 0x40,
    DRAW_FACE = 0x80, DRAW_THINGS = 0x100
};
/* what a widget can be told; the rest is up to its class */
enum { TELL_VALUE, TELL_TOTAL = 1, TELL_SHOW = 3, TELL_HIDE = 4 };
#define ANY_OWNER -1

struct HudWidget {
    virtual void measure();                     /* +00: width and height */
    virtual void draw(u16 how);                 /* +04 */
    virtual void tell(s32 what, s32 value);     /* +08 */
    virtual void hide();                        /* +0C: removes its sprites */
    virtual void destroy();                     /* +10 */
    virtual void free();                        /* +14 */
    virtual void reset();                       /* +18 */
    virtual void update();                      /* +1C */
    virtual void setKind(const HudKind *kind);  /* +20 */
    virtual void setSlide(s32 slide, s32 side, fx32 step, s32 frames); /* +24 */
    HudWidget *prev;                            /* 04 */
    HudWidget *next;                            /* 08 */
    u8 isDead;                                  /* 0C: removed after this frame */
    u8 pad0D[3];
    s32 kind;                                   /* 10 */
    const HudPart *parts;                       /* 14 */
    u8 pad18[4];
    s32 screen;                                 /* 1C */
    s32 x, y;                                   /* 20: its place when it is in */
    s32 nowX, nowY;                             /* 28 */
    fx32 awayX, awayY;                          /* 30: from there to its place outside */
    fx32 away;                                  /* 38: 0 in, 1 outside */
    fx32 step;                                  /* 3C */
    u8 comesIn;                                 /* 40 */
    u8 pad41[3];
    s32 slide;                                  /* 44 */
    s32 side;                                   /* 48 */
    s32 frames;                                 /* 4C: that it stays in */
    s32 framesLeft;                             /* 50 */
    u8 isChanged;                               /* 54 */
    u8 isFaceChanged;                           /* 55: of the row for a player */
    u8 areThingsChanged;                        /* 56: his place and his item */
    u8 isShown;                                 /* 57 */
    u8 comesAgain;                              /* 58 */
    u8 pad59[3];
    s32 width, height;                          /* 5C */
    u8 flags;                                   /* 64 */
    u8 pad65;
    u16 angle;                                  /* 66 */
    s32 spin;                                   /* 68: turned by so much on the way */
    s32 priority;                               /* 6C */
    fx32 playSpeed;                             /* 70: of the animation of an icon */
    fx32 scale;                                 /* 74 */
    s32 owner;                                  /* 78: the player it is about */
    u8 isFlipped;                               /* 7C */
    u8 pad7D[3];
};
typedef struct { HudWidget *head, *tail; s16 count; } HudWidgetList;

typedef struct HudMapLink { struct HudMapLink *next; s32 keyLow, keyHigh; } HudMapLink;
/* What makes the widgets of one class. Its table has the one function make(); the constructors only give the ROM's
   code when the table is an ordinary field, so the call goes through HudMakerCalls. */
typedef struct { const void *vt; HudMapLink link; } HudMaker;
struct HudMakerCalls { virtual HudWidget *make(); };
typedef struct { u8 pad00[0x214]; } HudMap;

typedef struct Hud {
    HudMaker maker0;                            /* 00: for the widget classes, by their numbers */
    HudMaker maker2;                            /* 10 */
    HudMaker maker3;                            /* 20 */
    HudMaker maker4;                            /* 30 */
    HudMaker maker1;                            /* 40 */
    HudMaker maker5;                            /* 50 */
    HudMaker maker6;                            /* 60 */
    HudMaker maker7;                            /* 70 */
    HudMaker maker10;                           /* 80 */
    HudMaker maker8;                            /* 90 */
    HudMaker maker9;                            /* A0 */
    HudMap makers;                              /* B0 */
    HudWidgetList widgets;                      /* 2C4 */
    s32 slide, frames;                          /* 2D0: for hudAddUsual */
    fx32 step;                                  /* 2D8 */
    Sprite *digits[11];                         /* 2DC: 0 to 9 and a sign, each drawn as often as needed */
} Hud;

extern "C" {
extern Hud *gHud;                               /* the display, there is one at most */

HudWidget *hudWidgetInit(HudWidget *self);
HudWidget *hudWidgetDestroyBase(HudWidget *self);
void hudWidgetUpdate(HudWidget *self);
void hudWidgetSetKind(HudWidget *self, const HudKind *kind);
void hudWidgetSetSlide(HudWidget *self, s32 slide, s32 side, fx32 step, s32 frames);
void hudWidgetFindAway(HudWidget *self);
void hudWidgetShow(HudWidget *self);
void hudWidgetLeave(HudWidget *self);
s32 hudFindPart(s32 from, s32 role, const HudPart *parts);
void hudDrawDigit(s32 digit, s32 x, s32 y, u8 flip);
}
#endif
