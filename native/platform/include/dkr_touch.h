/* dkr_touch.h: touch, as the game's own files see it (os/touch.c).
 *
 * In a race there are a wheel and pedals over the picture, or a joystick for the plane. A menu has none
 * of that: it is swiped through, and what it shows is tapped. For that a menu says, as it draws, where
 * the things are that can be chosen (dkr_touch_pick). A tap on one is played as A, at once, and in that
 * tick dkr_touch_picked gives its id: the menu puts its cursor there before it looks at the buttons, so
 * that A is for the thing that was tapped, however far away the cursor was.
 *
 * Where a menu cannot do that it says how far its cursor is from each thing (dkr_touch_box). Then a tap is
 * played as the controller would do it: the stick moved a step at a time, the cursor looked at after each,
 * until it is there, and then A. Where there is no touch, all of it does nothing.
 *
 * What a menu says holds for the tick it says it in. All of it is called by the game's thread. */
#ifndef DKR_TOUCH_H
#define DKR_TOUCH_H
#include <stdint.h>

/* what is done once the cursor is there */
enum {
    DKR_THEN_A,
    DKR_THEN_NOTHING,
    DKR_THEN_SIDE,              /* the stick to the right; from the thing's left third to the left */
    DKR_THEN_RIGHT,
    DKR_THEN_LEFT,
    DKR_THEN_UP,
    DKR_THEN_DOWN,
    DKR_THEN_B,
    DKR_THEN_BACK,              /* B first, before any step, and then on to it: a step of the menu taken back */
    DKR_THEN_TYPE               /* the keyboard is shown again */
};

/* a thing at x0, y0 .. x1, y1 of the menus' picture (320 by 240, more at the sides of a wide window).
 * id: its own in this menu; right and down: the steps the stick has still to take to it, 0 and 0 when
 * the cursor is on it */
void dkr_touch_box(int x0, int y0, int x1, int y1, int id, int right, int down, int then);
/* a thing the menu goes to at once: it asks dkr_touch_picked where it reads its buttons */
void dkr_touch_pick_box(int x0, int y0, int x1, int y1, int id, int then);
int  dkr_touch_picked(void);                        /* the id of the one a tap is played for in this tick, -1 none */
/* the same for the next text that is drawn or put into a window */
void dkr_touch_pick(int id, int then);
int  dkr_touch_named(void);                         /* (font.c: the next text is a thing) */
void dkr_touch_text(int x0, int y0, int x1, int y1);/* (font.c: where a text is) */
void dkr_touch_clear(void);     /* a question is drawn over it all: what was said in this tick is forgotten */
int  dkr_touch_shown(void);     /* the player has touch, and no controller in use instead */
void dkr_touch_ask(void);       /* the game waits for a button, in a race too: a tap anywhere is A */
/* a line of a message as it is shown: "press A" is "tap" to who has no A */
const char *dkr_touch_words(const char *line);
/* a bar: how far along it the finger is that went down on it, 0..1; -1: there is none */
float dkr_touch_slide(int x0, int y0, int x1, int y1);

/* A text is being typed: said in every tick it can be, with what there is of it. The system's keyboard is
 * up meanwhile (where there is touch), and dkr_text_key gives what came from it, a character at a time:
 * a capital letter, a digit or a sign, '\b' the last one back, '\r' done, 0 nothing */
void dkr_text_ask(const char *typed);
int  dkr_text_key(void);

/* What the game does now, asked for before each reading of the controllers (src/system/touchgame.c) */
typedef struct DkrTouchGame {
    int race;                   /* a level runs, no menu */
    int drive;                  /* player 1 is at the wheel */
    int plane;                  /* of a plane */
    int slow;                   /* and stands, almost, or goes backwards: the brake is the reverse gear */
    int item;                   /* the balloon's item he holds: its kind, -1 none */
    int colour;                 /* and the balloon's colour: blue, red, green, yellow, rainbow; 5 an egg; -1 none */
    int picture;                /* the item's picture, for touchPicture; -1 none */
    int uses;                   /* how often he can use it */
    int horn;                   /* there are no balloons here: that button is the horn */
    int start;                  /* the race has not begun: 1 get ready, 2 now is the moment for the boost, 3 touched
                                 * already, or nothing to say yet */
    int ready;                  /* the game's data is there: the functions below may be asked */
    int language;               /* 0 English, 1 German, 2 French */
    int back;                   /* a menu that B leads out of: it has the arrow. Never in a race */
} DkrTouchGame;
void touchGame(DkrTouchGame *g);
int touchDrives(void);              /* whether anybody is at the wheel */

/* The game's own large letters and wood, for what is drawn over it. Any thread; they stay where they are */
struct DkrImage;
typedef struct DkrTouchGlyph {
    const struct DkrImage *image;   /* NULL: a space, or it has none such */
    int u, v, w, h;                 /* its part of the image */
    int x, y;                       /* where that is drawn from the letter's place */
    int advance;                    /* to the next one's */
} DkrTouchGlyph;
void touchGlyph(int c, DkrTouchGlyph *g);
const struct DkrImage *touchWood(void);
/* What the race display shows of the item, into rgba, TOUCH_PICTURE by TOUCH_PICTURE colours, row after row
 * without a gap: its size, and 0 when there is none */
#define TOUCH_PICTURE 64
enum { TOUCH_ITEM, TOUCH_USES };
#define TOUCH_ITEMS 15                      /* DkrTouchGame.picture, below this; and the egg */
#define TOUCH_EGG TOUCH_ITEMS
int touchPicture(int what, int n, uint32_t *rgba, int *w, int *h);
#endif
