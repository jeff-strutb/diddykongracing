/* touch.c: touch, for a phone or a tablet: what the fingers do, as player 1's controller (os/si.c). What
 * is shown of it is drawn over the picture (gfx/touchpad.c), the same on every system.
 *
 * At the wheel. The finger right of the pedals is the driver: it holds the gas as long as it is on the
 * glass, and steers by moving to the sides, a wheel turning under it, which is there only as long. Full lock is LOCK points from the
 * middle; past it the middle comes along, so that the way back is never longer than that. The pedals are
 * at the lower left: brake and slide, and the balloon's item above them. There is none for the gas: the
 * wheel is it. The item's pedal is a balloon like the one that is carried, with what it does on it;
 * without one it is faded. On the island, where there are no balloons, it is the horn. The brake wins over
 * the gas; once the vehicle stands it is the reverse gear, for as long as it is held. In a plane a joystick
 * is under the finger instead, for every direction, and it holds the gas likewise. Two bars at the upper
 * right, under the time, or a tap with two fingers right of the pedals, are START.
 *
 * Before the start there is nothing of all that, and the whole glass is the gas. TOUCH TO GO! stands there
 * instead: faint at first, and bright and beating in the half second in which the game gives the boost for
 * it. A touch before that costs the boost, as A does.
 *
 * In the menus. A tap on a thing chooses it at once (dkr_touch.h), a swipe is a step of the stick, the menu
 * following the finger: to the left for what is at the right. The arrow at the upper left, in each menu
 * that B leads out of and never in a race, is B, and so is a tap with two fingers; from a text that is
 * typed it leads out at once. Where a menu has nothing to choose, a tap anywhere is A.
 *
 * All this goes when a game controller or a keyboard is used and comes back at the next touch, which so
 * does nothing else. Sizes are in points and grow a little with the window.
 *
 * To look at it on any system, DKR_TOUCH=SCALE shows it, SCALE pixels to a point. DKR_TOUCHES=FILE plays
 * fingers from a file, a line for each, X and Y as the menus count (320 by 240, more at the sides):
 *     RETRACE down ID X Y | move ID X Y | up ID X Y
 *     RETRACE tap X Y | tap2 X Y | swipe X0 Y0 X1 Y1 | type TEXT | back
 * DKR_SAFE=LEFT,TOP,RIGHT,BOTTOM takes so many points from the edges, as a phone's camera does.      */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "plat.h"
#include "dkr_keys.h"
#include "dkr_touch.h"
#include "machine.h"
#include "../render/rdr_batch.h"

void videoGetEdges(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom);   /* src/drawing/video.c */

/* sizes in points */
#define MARGIN 16
#define PEDAL_W 96
#define PEDAL_H 96
#define UPPER_W 124                 /* the balloon above the two */
#define UPPER_H 128
#define GAP 10
#define LOCK 90
#define WHEEL 160
#define REACH 56                    /* the joystick's travel to full tilt */
#define RING 144
#define KNOB 64
#define PAUSE_W 56
#define PAUSE_H 44
#define TAP_FAR 12
#define SWIPE_FAR 30
#define SWIPE_NEXT 48               /* and each further step of one swipe */

/* ticks */
#define TAP_LONG 36
#define PAIR_LONG 20
#define PLAY_HOLD 3                 /* a played button or step: down, and up again */
#define PLAY_REST 4
#define PLAY_STEPS 40               /* no cursor is further than this from anything */

#define STICK_STEP 75               /* the stick in the console's units */
#define NEAR 9                      /* so many of the picture's pixels beside a thing still hit it */

/* ---- the fingers (under the input's lock) ----------------------------------------------- */
#define FINGERS 10
enum { DOES_NOTHING, DOES_WHEEL, DOES_PEDAL, DOES_SECOND, DOES_TAP, DOES_SWIPE, DOES_SLIDE };
enum { PEDAL_BRAKE, PEDAL_ITEM, PEDAL_SLIDE, PEDALS };
static const int k_pedal_in[PEDALS] = { DKR_IN_B, DKR_IN_Z, DKR_IN_R };

typedef struct Finger {
    int on, id, does;
    int pedal;
    int pair;                       /* another was down with it, in a menu */
    int moved;                      /* further than a tap may */
    int axis;                       /* a swipe's: 1 to the sides, 2 up and down */
    uint32_t since;
    float x, y;                     /* where it is */
    float lx, ly;                   /* where it landed */
    float ox, oy;                   /* the wheel's or the stick's middle; a swipe's last step */
} Finger;
static Finger s_f[FINGERS];
static unsigned s_tapped;           /* inputs pressed since the last reading: a tap shorter than a tick counts */
static int s_hidden, s_back, s_reverse;
static DkrTouchGame s_g;
static struct { float x, y; } s_tap;
static int s_tap_is;
static struct { signed char x, y; } s_step[8];     /* swipes to be played */
static int s_steps;

/* what is typed */
static char s_key[64];
static int s_keys;
static char s_typed[DKR_SPOT_TEXT];
static int s_type_ticks;            /* ticks the text is still asked for */
static int s_type_shut;             /* the player has put the keyboard away */
static int s_type_up;               /* it was asked of the system */
static int s_leave;                 /* the way back was taken while typing */

/* the window now */
typedef struct Place {
    int w, h, inset[4];
    float k;                        /* pixels to a point of the sizes above */
    float left;                     /* the pedals' part of it */
} Place;

/* DKR_TOUCH's scale, 0 without it */
static float asked(void)
{
    static float k = -1;
    if (k < 0) {
        const char *e = getenv("DKR_TOUCH");
        k = e ? (float)atof(e) : 0;
        if (!(k > 0 && k < 100))
            k = 0;
    }
    return k;
}

int dkr_touch_there(void)
{
    float k;
    int inset[4];
    return asked() > 0 || host_touch(&k, inset);
}

/* host_touch, or DKR_SAFE's edges */
static int edges(float *k, int inset[4])
{
    static int safe[4], is = -1;
    int i;
    if (is < 0) {
        const char *e = getenv("DKR_SAFE");
        is = e && sscanf(e, "%d,%d,%d,%d", &safe[0], &safe[1], &safe[2], &safe[3]) == 4;
    }
    if (is && asked() > 0) {
        for (i = 0; i < 4; i++)
            inset[i] = (int)((float)safe[i] * asked());
        *k = asked();
        return 1;
    }
    return host_touch(k, inset);
}

static int place(Place *p)
{
    float k, fit;
    int w, h;
    if (!edges(&k, p->inset))
        memset(p->inset, 0, sizeof p->inset);
    else if (!(asked() > 0))
        goto known;
    if (!((k = asked()) > 0))
        return 0;
known:
    host_window_pixels(&w, &h);
    if (dkr_config.headless)
        rdr_target_size(w, h, &w, &h);  /* (the picture's, without a window) */
    if (w <= 0 || h <= 0 || !(k > 0))
        return 0;
    p->w = w;
    p->h = h;
    fit = fminf((float)w / k / 380, (float)h / k / 375);
    p->k = k * (fit < 0.4f ? 0.4f : fit > 1.3f ? 1.3f : fit);
    p->left = fmaxf((float)w * 0.3f, (float)p->inset[0] + (MARGIN + 2 * PEDAL_W + GAP + 8) * p->k);
    return 1;
}

void MachineSafe(MachineEdges *safe)
{
    float k, wide, tall;
    int w, h, inset[4];
    memset(safe, 0, sizeof *safe);
    if (!edges(&k, inset))
        return;
    host_window_pixels(&w, &h);
    if (dkr_config.headless)
        rdr_target_size(w, h, &w, &h);
    if (w <= 0 || h <= 0)
        return;
    MachineView(&wide, &tall);
    k = 320 * wide / (float)w;          /* the game's pixels to one of the window's */
    safe->left = (float)inset[0] * k;
    safe->right = (float)inset[2] * k;
    k = 240 * tall / (float)h;
    safe->top = (float)inset[1] * k;
    safe->bottom = (float)inset[3] * k;
}

/* a pedal's box: x, y its upper left corner */
static void pedal_box(const Place *p, int i, float b[4])
{
    int upper = i == PEDAL_ITEM, right = i == PEDAL_SLIDE;
    b[2] = (upper ? UPPER_W : PEDAL_W) * p->k;
    b[3] = (upper ? UPPER_H : PEDAL_H) * p->k;
    b[0] = (float)p->inset[0] + (MARGIN + (upper ? PEDAL_W + GAP * .5f - UPPER_W * .5f : right ? PEDAL_W + GAP : 0)) * p->k;
    b[1] = (float)(p->h - p->inset[3]) - MARGIN * p->k - b[3] - (upper ? (PEDAL_H + GAP) * p->k : 0);
}

/* the pedal a finger in their part of the window is on: the nearest, wherever it is; -1 in the upper part */
static int pedal_under(const Place *p, float x, float y)
{
    int i, best = -1;
    float least = 1e9f, b[4];
    if (x >= p->left)
        return -1;
    for (i = 0; i < PEDALS; i++) {
        float dx, dy;
        pedal_box(p, i, b);
        dx = fmaxf(fmaxf(b[0] - x, x - b[0] - b[2]), 0);
        dy = fmaxf(fmaxf(b[1] - y, y - b[1] - b[3]), 0);
        if (dy < 40 * p->k && hypotf(dx, dy) < least) {
            least = hypotf(dx, dy);
            best = i;
        }
    }
    return best;
}

static void pause_box(const Place *p, float b[4])
{
    b[2] = PAUSE_W * p->k;
    b[3] = PAUSE_H * p->k;
    b[0] = (float)(p->w - p->inset[2]) - MARGIN * p->k - b[2];  /* under the race's time, */
    b[1] = fmaxf((float)p->h * .24f, (float)p->inset[1] + 8 * p->k);    /* which goes with the height */
}
static void back_box(const Place *p, float b[4])
{
    b[2] = b[3] = PAUSE_H * p->k;
    b[0] = (float)p->inset[0] + MARGIN * p->k;
    b[1] = (float)p->inset[1] + 12 * p->k;
}
static int in_box(const float b[4], float x, float y, float near)
{
    return x >= b[0] - near && x < b[0] + b[2] + near && y >= b[1] - near && y < b[1] + b[3] + near;
}

static Finger *finger(int id)
{
    int i;
    for (i = 0; i < FINGERS; i++)
        if (s_f[i].on && s_f[i].id == id)
            return &s_f[i];
    return NULL;
}
static Finger *doing(int does)
{
    int i;
    for (i = 0; i < FINGERS; i++)
        if (s_f[i].on && s_f[i].does == does)
            return &s_f[i];
    return NULL;
}

/* what a finger that is down does at the wheel */
static void take(Finger *f, const Place *p)
{
    Finger *wheel = doing(DOES_WHEEL);
    float b[4];
    pause_box(p, b);
    f->does = DOES_NOTHING;
    if (s_g.start) {                    /* anywhere: it is at the wheel when the race begins */
        if (!wheel)
            f->does = DOES_WHEEL;
        s_tapped |= 1u << DKR_IN_A;
        return;
    }
    if (in_box(b, f->x, f->y, 6 * p->k)) {
        s_tapped |= 1u << DKR_IN_START;
    } else if (f->x < p->left) {
        if ((f->pedal = pedal_under(p, f->x, f->y)) >= 0) {
            f->does = DOES_PEDAL;
            s_tapped |= 1u << k_pedal_in[f->pedal];
        }
    } else if (!wheel) {
        f->does = DOES_WHEEL;
        f->lx = f->ox = f->x;
        f->ly = f->oy = f->y;
    } else if (dkr_frame() - wheel->since < PAIR_LONG) {
        f->does = DOES_SECOND;
    }
}

static void menu_step(int x, int y)
{
    if (s_steps < (int)(sizeof s_step / sizeof s_step[0])) {
        s_step[s_steps].x = (signed char)x;
        s_step[s_steps++].y = (signed char)y;
    }
}

static void finger_up(Finger *f, const Place *p)
{
    uint32_t age = dkr_frame() - f->since;
    float b[4];
    int i;
    f->on = 0;
    if (f->does == DOES_SECOND && !f->moved && age < PAIR_LONG)
        s_tapped |= 1u << DKR_IN_START;
    if (f->does != DOES_TAP || f->moved)
        return;
    if (f->pair) {
        for (i = 0; i < FINGERS && !(s_f[i].on && s_f[i].pair); i++)
            ;
        if (i == FINGERS && age < PAIR_LONG)
            s_tapped |= 1u << DKR_IN_B;
        return;
    }
    if (age >= TAP_LONG)
        return;
    back_box(p, b);
    if (s_g.back && in_box(b, f->x, f->y, 8 * p->k)) {
        if (s_type_ticks > 0)
            s_leave = 1;
        else
            s_tapped |= 1u << DKR_IN_B;
        return;
    }
    s_tap.x = f->x;
    s_tap.y = f->y;
    s_tap_is = 1;
}

static void finger_move(Finger *f, const Place *p, float x, float y)
{
    float far, dx, dy;
    f->x = x;
    f->y = y;
    if (hypotf(x - f->lx, y - f->ly) > TAP_FAR * p->k)
        f->moved = 1;
    dx = x - f->ox;
    dy = y - f->oy;
    switch (f->does) {
    case DOES_WHEEL:
        far = (s_g.plane ? REACH : LOCK) * p->k;
        if (s_g.plane) {
            float d = hypotf(dx, dy);
            if (d > far) {
                f->ox = x - dx * far / d;
                f->oy = y - dy * far / d;
            }
        } else if (fabsf(dx) > far) {
            f->ox = x - copysignf(far, dx);
        }
        break;
    case DOES_PEDAL: {                  /* it may slide from one to another */
        int now = pedal_under(p, x, y);
        if (now >= 0 && now != f->pedal) {
            f->pedal = now;
            s_tapped |= 1u << k_pedal_in[now];
        }
        break;
    }
    case DOES_TAP:
    case DOES_SWIPE:
        far = (f->does == DOES_TAP ? SWIPE_FAR : SWIPE_NEXT) * p->k;
        if (f->pair || (fabsf(dx) < far && fabsf(dy) < far))
            break;
        if (f->does == DOES_TAP) {
            f->does = DOES_SWIPE;
            f->axis = fabsf(dx) > fabsf(dy) ? 1 : 2;
        }
        if (f->axis == 1 && fabsf(dx) >= far)
            menu_step(dx < 0 ? 1 : -1, 0);
        else if (f->axis == 2 && fabsf(dy) >= far)
            menu_step(0, dy < 0 ? -1 : 1);
        else
            break;
        f->ox = x;
        f->oy = y;
        break;
    }
}

void dkr_touch_event(int id, int phase, float x, float y)
{
    Finger *f = finger(id);
    Place p;
    int i;
    if (!place(&p)) {
        if (f && phase == HOST_TOUCH_UP)
            f->on = 0;
        return;
    }
    if (phase == HOST_TOUCH_UP) {
        if (f)
            finger_up(f, &p);
        return;
    }
    if (phase == HOST_TOUCH_MOVE) {
        if (f)
            finger_move(f, &p, x, y);
        return;
    }
    for (i = 0; i < FINGERS && !f; i++)
        if (!s_f[i].on)
            f = &s_f[i];
    if (!f)
        return;
    memset(f, 0, sizeof *f);
    f->on = 1;
    f->id = id;
    f->since = dkr_frame();
    f->x = f->lx = f->ox = x;
    f->y = f->ly = f->oy = y;
    if (s_hidden) {
        s_hidden = 0;
        return;
    }
    if (s_g.drive) {
        take(f, &p);
        return;
    }
    f->does = DOES_TAP;
    for (i = 0; i < FINGERS; i++)
        if (s_f[i].on && &s_f[i] != f && (s_f[i].does == DOES_TAP || s_f[i].does == DOES_NOTHING))
            f->pair = s_f[i].pair = 1;
}

void dkr_touch_back(int down)
{
    int in = s_g.drive ? DKR_IN_START : DKR_IN_B;
    if (s_g.back && s_type_ticks > 0) {
        s_leave |= down;
        down = 0;
    }
    if (down)
        s_tapped |= 1u << in;
    s_back = down ? in + 1 : 0;
}

void dkr_touch_release(void)
{
    memset(s_f, 0, sizeof s_f);
    s_tapped = 0;
    s_back = 0;
    s_tap_is = 0;
    s_steps = 0;
}

int dkr_touch_held(void)
{
    int i, n = s_back != 0;
    for (i = 0; i < FINGERS; i++)
        n += s_f[i].on;
    return n;
}

void dkr_touch_hide(void)
{
    if (!dkr_touch_held())
        s_hidden = 1;
}

void dkr_touch_char(int c)
{
    if (c == 0) {
        s_type_shut = 1;
        s_type_up = 0;
    } else if (s_keys < (int)sizeof s_key) {
        s_key[s_keys++] = (char)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
    }
}

/* ---- what the menus say (the game's thread alone) ------------------------------------------ */
typedef struct Thing {
    int x0, y0, x1, y1;
    int id, right, down, then;
    int pick;                       /* the menu puts its cursor there itself (dkr_touch_picked) */
} Thing;
#define THINGS 96
static Thing s_said[THINGS], s_thing[THINGS];   /* in this tick; in the last whole one */
static int s_said_n, s_things;
static int s_ask, s_asked;                      /* likewise: the game waits for a button */
static struct { int on, id, then; } s_next;
static int s_picked = -1;                       /* what a tap chose, in the tick it is played in */

void dkr_touch_box(int x0, int y0, int x1, int y1, int id, int right, int down, int then)
{
    Thing *t;
    if (s_said_n == THINGS || !dkr_touch_there())
        return;
    t = &s_said[s_said_n++];
    t->x0 = x0;
    t->y0 = y0;
    t->x1 = x1;
    t->y1 = y1;
    t->id = id;
    t->right = right;
    t->down = down;
    t->then = then;
    t->pick = 0;
}

void dkr_touch_pick_box(int x0, int y0, int x1, int y1, int id, int then)
{
    int n = s_said_n;
    dkr_touch_box(x0, y0, x1, y1, id, 0, 0, then);
    if (s_said_n != n)
        s_said[n].pick = 1;
}

void dkr_touch_pick(int id, int then)
{
    s_next.on = 1;
    s_next.id = id;
    s_next.then = then;
}

int dkr_touch_picked(void) { return s_picked; }

int dkr_touch_named(void) { return s_next.on; }

void dkr_touch_text(int x0, int y0, int x1, int y1)
{
    if (s_next.on)
        dkr_touch_pick_box(x0, y0, x1, y1, s_next.id, s_next.then);
    s_next.on = 0;
}

void dkr_touch_clear(void) { s_said_n = 0; }
void dkr_touch_ask(void) { s_ask = 1; }

int dkr_touch_shown(void)
{
    return !s_hidden && dkr_touch_there() && (!dkr_scripted() || asked() > 0);
}

const char *dkr_touch_words(const char *line)
{
    static const char *const says[][2] = {
        { "PRESS A", "TAP TO CONTINUE" },
        { "Press A", "Tap to continue" },
        { "PRESS A TO END", "TAP TO END" },
        { "Press A To Continue", "Tap To Continue" },
        { "APPUYEZ SUR A POUR CONTINUER.", "TOUCHEZ POUR CONTINUER." },
        { "APPUYANT SUR Z.", "KLAXONNANT." },
        { "PORTRAIT OU APPUYEZ SUR Z", "PORTRAIT OU KLAXONNEZ" },
    };
    size_t i, n = strlen(line);
    if (!dkr_touch_shown())
        return line;
    while (n && line[n - 1] == ' ')
        n--;
    for (i = 0; i < sizeof says / sizeof says[0]; i++)
        if (strlen(says[i][0]) == n && !strncmp(says[i][0], line, n))
            return says[i][1];
    return line;
}

/* a point of the window as the menus count */
static void to_menu(const Place *p, float x, float y, float *mx, float *my)
{
    int32_t l, t, r, b;
    videoGetEdges(&l, &t, &r, &b);
    *mx = (float)l + x / (float)p->w * (float)(r - l);
    *my = (float)t + y / (float)p->h * (float)(b - t);
}
static void from_menu(const Place *p, float mx, float my, float *x, float *y)
{
    int32_t l, t, r, b;
    videoGetEdges(&l, &t, &r, &b);
    *x = (mx - (float)l) * (float)p->w / (float)(r - l);
    *y = (my - (float)t) * (float)p->h / (float)(b - t);
}

float dkr_touch_slide(int x0, int y0, int x1, int y1)
{
    Place p;
    float at = -1, x, y;
    int i;
    if (!dkr_touch_there() || !place(&p))
        return -1;
    dkr_os_lock();
    for (i = 0; i < FINGERS; i++) {
        Finger *f = &s_f[i];
        if (!f->on || (f->does != DOES_TAP && f->does != DOES_SWIPE && f->does != DOES_SLIDE))
            continue;
        to_menu(&p, f->lx, f->ly, &x, &y);
        if (x < (float)x0 - NEAR || x > (float)x1 + NEAR || y < (float)y0 - NEAR || y > (float)y1 + NEAR)
            continue;
        f->does = DOES_SLIDE;
        to_menu(&p, f->x, f->y, &x, &y);
        at = (x - (float)x0) / (float)(x1 - x0);
        at = at < 0 ? 0 : at > 1 ? 1 : at;
    }
    dkr_os_unlock();
    return at;
}

void dkr_text_ask(const char *typed)
{
    dkr_os_lock();
    if (s_type_ticks == 0) {            /* it begins: nothing typed before counts */
        s_type_shut = 0;
        s_keys = 0;
    }
    s_type_ticks = 3;
    snprintf(s_typed, sizeof s_typed, "%s", typed);
    dkr_os_unlock();
}

int dkr_text_key(void)
{
    int c = 0;
    dkr_os_lock();
    if (s_keys) {
        c = s_key[0];
        memmove(s_key, s_key + 1, (size_t)--s_keys);
    }
    dkr_os_unlock();
    return c;
}

/* ---- playing a tap or a swipe as the controller would ----------------------------------------- */
static struct {
    int at;                         /* ticks into what is played now, 0: nothing is */
    int x, y;                       /* the stick */
    unsigned held;
    int going;                      /* to a thing: */
    int id, left, side;             /* which, the steps left, the way for DKR_THEN_SIDE */
    int right, down, back;          /* what was still to go at the last step: it has to change */
} s_play;

static void play_one(int x, int y, unsigned held)
{
    s_play.at = 1;
    s_play.x = x * STICK_STEP;
    s_play.y = y * STICK_STEP;
    s_play.held = held;
}

/* the thing a tap hits: the nearest, the last drawn of those as near */
static const Thing *thing_at(float x, float y)
{
    const Thing *best = NULL;
    float least = NEAR + 0.01f;
    int i;
    for (i = 0; i < s_things; i++) {
        const Thing *t = &s_thing[i];
        float dx = fmaxf(fmaxf((float)t->x0 - x, x - (float)t->x1), 0), dy = fmaxf(fmaxf((float)t->y0 - y, y - (float)t->y1), 0);
        float d = fmaxf(dx * .5f, dy);
        if (d <= least) {
            least = d;
            best = t;
        }
    }
    return best;
}

/* the next step to the thing that was tapped, or what is done there */
static void play_on(void)
{
    const Thing *t = NULL;
    int i;
    for (i = 0; i < s_things && !t; i++)
        if (s_thing[i].id == s_play.id)
            t = &s_thing[i];
    if (!t || s_play.left-- <= 0 || (t->right == s_play.right && t->down == s_play.down && (t->then == DKR_THEN_BACK) == s_play.back)) {
        s_play.going = 0;               /* it has gone, or the cursor cannot get there */
        return;
    }
    s_play.right = t->right;
    s_play.down = t->down;
    s_play.back = t->then == DKR_THEN_BACK;
    if (s_play.back) {
        play_one(0, 0, 1u << DKR_IN_B);
        return;
    }
    if (t->down) {
        play_one(0, t->down > 0 ? -1 : 1, 0);
        return;
    }
    if (t->right) {
        play_one(t->right > 0 ? 1 : -1, 0, 0);
        return;
    }
    s_play.going = 0;
    s_picked = t->pick ? t->id : -1;
    switch (t->then) {
    case DKR_THEN_A: play_one(0, 0, 1u << DKR_IN_A); break;
    case DKR_THEN_B: play_one(0, 0, 1u << DKR_IN_B); break;
    case DKR_THEN_SIDE: play_one(s_play.side, 0, 0); break;
    case DKR_THEN_RIGHT: play_one(1, 0, 0); break;
    case DKR_THEN_LEFT: play_one(-1, 0, 0); break;
    case DKR_THEN_UP: play_one(0, 1, 0); break;
    case DKR_THEN_DOWN: play_one(0, -1, 0); break;
    case DKR_THEN_TYPE:
        s_type_shut = 0;
        s_type_up = 0;
        break;
    }
}

/* (DKR_LOG) what a tap hit, of what there was */
static void tap_log(const Thing *t, float x, float y)
{
    int i;
    dkr_log("touch: %u: tap at %.0f, %.0f: %s %d%s\n", (unsigned)dkr_frame(), x, y, t ? "thing" : "none", t ? t->id : 0,
            s_asked ? " (asked)" : "");
    for (i = 0; i < s_things; i++)
        dkr_log("touch:   %d: %d, %d .. %d, %d; right %d, down %d, then %d\n", s_thing[i].id, s_thing[i].x0, s_thing[i].y0,
                s_thing[i].x1, s_thing[i].y1, s_thing[i].right, s_thing[i].down, s_thing[i].then);
}

static void play(DkrTouch *out, const Place *p)
{
    if (s_leave && s_type_ticks == 0) {
        s_leave = 0;
    } else if (s_leave && s_typed[0]) {     /* B takes a letter back until there is none, and then leaves */
        if (s_keys == 0)
            s_key[s_keys++] = '\b';
    } else if (s_leave) {
        s_leave = 0;
        s_play.going = 0;
        play_one(0, 0, 1u << DKR_IN_B);
    }
    if (s_play.at == 0) {
        if (s_tap_is) {
            float x, y;
            const Thing *t;
            to_menu(p, s_tap.x, s_tap.y, &x, &y);
            t = thing_at(x, y);
            tap_log(t, x, y);
            s_play.going = 0;
            if (t) {
                s_play.going = 1;
                s_play.id = t->id;
                s_play.left = PLAY_STEPS;
                s_play.right = s_play.down = s_play.back = -1;
                s_play.side = x < (float)t->x0 + (float)(t->x1 - t->x0) / 3 ? -1 : 1;
            } else if (s_things == 0 || s_asked) {
                play_one(0, 0, 1u << DKR_IN_A);
            }
            s_steps = 0;
        } else if (s_steps) {
            s_play.going = 0;
            play_one(s_step[0].x, s_step[0].y, 0);
            memmove(s_step, s_step + 1, (size_t)--s_steps * sizeof s_step[0]);
        }
        s_tap_is = 0;
        if (s_play.at == 0 && s_play.going)
            play_on();
    }
    if (s_play.at == 0)
        return;
    if (s_play.at <= PLAY_HOLD) {
        out->held |= s_play.held;
        out->x = (float)s_play.x;
        out->y = (float)s_play.y;
    }
    if (++s_play.at > PLAY_HOLD + PLAY_REST)
        s_play.at = 0;
}

/* ---- fingers from a file -------------------------------------------------------------------------- */
static void played_finger(int id, int phase, float mx, float my)
{
    Place p;
    float x, y;
    if (!place(&p))
        return;
    from_menu(&p, mx, my, &x, &y);
    dkr_touch_event(id, phase, x, y);
}

static void play_file(void)
{
    enum { TAP_TICKS = 4, SWIPE_TICKS = 8 };
    static FILE *f;
    static int open, have, busy;        /* busy: ticks a tap or a swipe has still to go */
    static char line[256], what[16];
    static unsigned long at;
    static float v[4];
    int n, id = 0;
    if (!open) {
        const char *e = getenv("DKR_TOUCHES");
        open = 1;
        if (e && !(f = fopen(e, "r"))) {
            fprintf(stderr, "dkr: no file %s\n", e);
            exit(1);
        }
    }
    if (busy) {
        busy--;
        if (!strcmp(what, "swipe")) {
            float t = (float)(SWIPE_TICKS - busy) / SWIPE_TICKS;
            played_finger(9, busy ? HOST_TOUCH_MOVE : HOST_TOUCH_UP, v[0] + (v[2] - v[0]) * t, v[1] + (v[3] - v[1]) * t);
        } else if (!busy) {
            played_finger(9, HOST_TOUCH_UP, v[0], v[1]);
            if (!strcmp(what, "tap2"))
                played_finger(8, HOST_TOUCH_UP, v[0] + 20, v[1]);
        }
        return;
    }
    for (; f; have = 0) {
        char *rest;
        if (!have) {
            if (!fgets(line, sizeof line, f)) {
                fclose(f);
                f = NULL;
                return;
            }
            line[strcspn(line, "#\r\n")] = 0;
            if (sscanf(line, "%lu %15s%n", &at, what, &n) != 2)
                continue;
            memmove(line, line + n, strlen(line + n) + 1);
            have = 1;
        }
        if (dkr_frame() < at)
            return;
        rest = line + strspn(line, " \t");
        memset(v, 0, sizeof v);
        if (!strcmp(what, "type")) {
            for (; *rest; rest++)
                dkr_touch_char(*rest == '<' ? '\b' : *rest == '$' ? '\r' : *rest);
        } else if (!strcmp(what, "back")) {
            dkr_touch_back(1);
            dkr_touch_back(0);
        } else if (!strcmp(what, "tap") || !strcmp(what, "tap2") || !strcmp(what, "swipe")) {
            sscanf(rest, "%f %f %f %f", &v[0], &v[1], &v[2], &v[3]);
            played_finger(9, HOST_TOUCH_DOWN, v[0], v[1]);
            if (!strcmp(what, "tap2"))
                played_finger(8, HOST_TOUCH_DOWN, v[0] + 20, v[1]);
            busy = !strcmp(what, "swipe") ? SWIPE_TICKS : TAP_TICKS;
            have = 0;
            return;
        } else {
            sscanf(rest, "%d %f %f", &id, &v[0], &v[1]);
            played_finger(id, !strcmp(what, "down") ? HOST_TOUCH_DOWN : !strcmp(what, "up") ? HOST_TOUCH_UP : HOST_TOUCH_MOVE,
                          v[0], v[1]);
        }
    }
}

/* ---- once a tick ----------------------------------------------------------------------------------- */
/* the system's keyboard, up while a text is typed by touch */
static void keyboard(void)
{
    int want;
    if (s_type_ticks > 0)
        s_type_ticks--;
    want = s_type_ticks > 0 && !s_hidden && !s_type_shut;
    if (want != s_type_up)
        host_text(want);
    s_type_up = want;
}

void dkr_touch_read(DkrTouch *out)
{
    DkrTouchGame g;
    Place p;
    int i, brake = 0;
    memset(out, 0, sizeof *out);
    memcpy(s_thing, s_said, (size_t)s_said_n * sizeof s_said[0]);
    s_things = s_said_n;
    s_asked = s_ask;
    s_said_n = s_ask = s_next.on = 0;
    s_picked = -1;
    if (!place(&p))
        return;
    memset(&g, 0, sizeof g);
    touchGame(&g);
    if (s_asked || (g.race && s_things))
        g.drive = 0;
    if (g.drive != s_g.drive || g.plane != s_g.plane) {     /* who is down does what there is to do now */
        int was = s_g.drive;
        s_g = g;
        for (i = 0; i < FINGERS; i++) {
            if (s_f[i].on && g.drive && (was ? s_f[i].does == DOES_WHEEL : s_f[i].does == DOES_TAP && !s_f[i].pair)) {
                s_f[i].does = DOES_NOTHING;
                take(&s_f[i], &p);
            } else if (s_f[i].on && was != g.drive) {
                s_f[i].does = DOES_NOTHING;
            }
        }
        memset(&s_play, 0, sizeof s_play);
        s_steps = s_tap_is = 0;
    }
    s_g = g;
    play_file();
    keyboard();
    out->held = s_tapped | (s_back ? 1u << (s_back - 1) : 0);
    s_tapped = 0;
    if (!g.drive) {
        s_reverse = 0;
        play(out, &p);
        return;
    }
    for (i = 0; i < FINGERS; i++) {
        const Finger *f = &s_f[i];
        if (!f->on)
            continue;
        if (f->does == DOES_PEDAL) {
            out->held |= 1u << k_pedal_in[f->pedal];
        } else if (f->does == DOES_WHEEL) {
            float far = (g.plane ? REACH : LOCK) * p.k;
            out->held |= 1u << DKR_IN_A;
            out->x = (f->x - f->ox) / far;
            out->y = (f->y - f->oy) / far;
            out->round = g.plane;
            if (!g.plane) {
                out->x = fabsf(out->x) < 0.03f ? 0 : out->x * 80;
                out->y = 0;
            }
        }
    }
    brake = out->held >> DKR_IN_B & 1;
    s_reverse = brake && (s_reverse || g.slow);
    if (brake)
        out->held &= ~(1u << DKR_IN_A);
    if (s_reverse) {                    /* the game wants the stick pulled back for it */
        if (out->round)
            out->x *= 80;
        out->round = 0;
        out->y = -70;
    }
}

/* ---- what is shown (the display's thread) --------------------------------------------------------- */
static DkrSpot *spot_of(DkrSpot *s, int what, const float b[4], int on)
{
    memset(s, 0, sizeof *s);
    s->what = what;
    s->x = b[0] + b[2] * .5f;
    s->y = b[1] + b[3] * .5f;
    s->w = b[2];
    s->h = b[3];
    s->on = on;
    s->alpha = on ? 1 : .88f;
    s->grow = 1;
    return s;
}

/* the balloon, and what is on it: the item's picture, and at its lower right how many there are */
static DkrSpot *balloon(DkrSpot *s, const Place *p, int colour, int horn)
{
    float b[4];
    pedal_box(p, PEDAL_ITEM, b);
    spot_of(s, DKR_SPOT_ITEM, b, 0)->item = colour;
    snprintf(s->text, sizeof s->text, "%s", horn ? "HORN" : "");
    s->k = p->k;
    return s;
}
static DkrSpot *on_balloon(DkrSpot *s, const Place *p, int what, int n)
{
    float b[4], x, y, size = what == DKR_SPOT_ICON ? 76 : 38;
    pedal_box(p, PEDAL_ITEM, b);
    x = b[0] + b[2] * .5f + (what == DKR_SPOT_ICON ? 0 : 38) * p->k;
    y = b[1] + b[3] * .5f + (what == DKR_SPOT_ICON ? -6 : 26) * p->k;
    b[2] = b[3] = size * p->k;
    b[0] = x - b[2] * .5f;
    b[1] = y - b[3] * .5f;
    spot_of(s, what, b, 0)->item = n;
    s->alpha = 1;
    s->k = p->k;
    return s;
}
static DkrSpot *go_spot(DkrSpot *s, const Place *p, int language)
{
    static const char *const go[] = { "TOUCH TO GO!", "TIPP ZUM START!", "TOUCHEZ!", "TOUCH TO GO!" };
    float unit = fminf((float)p->w / 320, (float)p->h / 240), b[4];     /* the game's picture, at the foot of it */
    b[2] = 300 * unit;
    b[3] = 32 * unit;
    b[0] = (float)p->w * .5f - b[2] * .5f;
    b[1] = (float)p->h * .5f + 84 * unit;
    spot_of(s, DKR_SPOT_GO, b, 0)->k = unit;
    snprintf(s->text, sizeof s->text, "%s", go[language & 3]);
    return s;
}

int dkr_touch_soon(DkrSpot spot[DKR_SPOTS_SOON])
{
    static const struct { signed char what, pedal; const char *text; } pedal[] = {
        { DKR_SPOT_BRAKE, PEDAL_BRAKE, "BRAKE" }, { DKR_SPOT_SLIDE, PEDAL_SLIDE, "SLIDE" },
        { DKR_SPOT_BRAKE, PEDAL_BRAKE, "REVERSE" }, { DKR_SPOT_SLIDE, PEDAL_SLIDE, "ROLL" }
    };
    static const struct { signed char what; float size; } round[] = {
        { DKR_SPOT_WHEEL, WHEEL }, { DKR_SPOT_RING, RING }, { DKR_SPOT_KNOB, KNOB }
    };
    float b[4];
    Place p;
    int i, n = 0;
    if ((dkr_scripted() && !(asked() > 0)) || !place(&p))
        return 0;
    dkr_os_lock();
    if (!s_g.ready) {
        dkr_os_unlock();
        return 0;
    }
    back_box(&p, b);
    spot_of(&spot[n++], DKR_SPOT_BACK, b, 0)->k = p.k;
    go_spot(&spot[n++], &p, s_g.language);
    pause_box(&p, b);
    spot_of(&spot[n++], DKR_SPOT_PAUSE, b, 0)->k = p.k;
    for (i = 0; i < 3; i++) {
        b[2] = b[3] = round[i].size * p.k;
        spot_of(&spot[n++], round[i].what, b, 0)->k = p.k;
    }
    for (i = 0; i < 4; i++) {
        pedal_box(&p, pedal[i].pedal, b);
        spot_of(&spot[n], pedal[i].what, b, 0)->k = p.k;
        snprintf(spot[n++].text, DKR_SPOT_TEXT, "%s", pedal[i].text);
    }
    for (i = -1; i < 6; i++)
        balloon(&spot[n++], &p, i, 0);
    balloon(&spot[n++], &p, 0, 1);
    for (i = 0; i <= TOUCH_EGG; i++)
        on_balloon(&spot[n++], &p, DKR_SPOT_ICON, i);
    for (i = 2; i <= 10; i++)
        on_balloon(&spot[n++], &p, DKR_SPOT_USES, i);
    dkr_os_unlock();
    return n;
}

static int sized(DkrSpot *spot, int n, float k)
{
    int i;
    for (i = 0; i < n; i++)
        if (!(spot[i].k > 0))
            spot[i].k = k;
    return n;
}

int dkr_touch_look(DkrSpot spot[DKR_SPOTS])
{
    int i, n = 0, down[PEDALS] = { 0 };
    const Finger *wheel;
    float b[4], x = 0, y = 0;
    Place p;
    if ((dkr_scripted() && !(asked() > 0)) || !place(&p))
        return 0;
    dkr_os_lock();
    if (s_hidden || dkr_menu_is_open()) {       /* (the menu has the whole picture) */
        dkr_os_unlock();
        return 0;
    }
    if (s_type_up) {
        b[2] = fminf((float)(p.w - p.inset[0] - p.inset[2]) - 130 * p.k, 460 * p.k);
        b[3] = 44 * p.k;
        b[0] = (float)(p.inset[0] + p.w - p.inset[2]) * .5f - b[2] * .5f;
        b[1] = (float)p.inset[1] + 12 * p.k;
        snprintf(spot_of(&spot[n++], DKR_SPOT_TYPED, b, 1)->text, DKR_SPOT_TEXT, "%s_", s_typed);
    }
    if (!s_g.drive) {
        if (s_g.back) {
            back_box(&p, b);
            spot_of(&spot[n++], DKR_SPOT_BACK, b, 0)->alpha = .9f;
        }
        dkr_os_unlock();
        return sized(spot, n, p.k);
    }
    wheel = doing(DOES_WHEEL);
    if (s_g.start) {
        if (s_g.start < 3 && !wheel) {
            DkrSpot *s = go_spot(&spot[n++], &p, s_g.language);
            s->on = s_g.start == 2;
            s->alpha = 1;
            if (s->on)
                s->grow = 1.12f + .08f * sinf((float)dkr_frame() * .8f);
            else
                s->alpha = .45f;
        }
        dkr_os_unlock();
        return sized(spot, n, p.k);
    }
    for (i = 0; i < FINGERS; i++)
        if (s_f[i].on && s_f[i].does == DOES_PEDAL)
            down[s_f[i].pedal] = 1;
    for (i = 0; i < PEDALS; i++) {
        DkrSpot *s;
        pedal_box(&p, i, b);
        s = spot_of(&spot[n++], DKR_SPOT_BRAKE + i, b, down[i]);
        if (i == PEDAL_ITEM) {
            int has = s_g.item >= 0, on = s->on;
            balloon(s, &p, has ? s_g.colour : s_g.horn ? 0 : -1, !has && s_g.horn)->on = on;
            s->alpha = has ? .95f : on ? .45f : s_g.horn ? .75f : .3f;
            if (has && s_g.picture >= 0)
                on_balloon(&spot[n++], &p, DKR_SPOT_ICON, s_g.picture)->on = on;
            if (has && s_g.uses > 1)
                on_balloon(&spot[n++], &p, DKR_SPOT_USES, s_g.uses)->on = on;
        } else {
            snprintf(s->text, sizeof s->text, "%s", i == PEDAL_BRAKE ? (s_reverse ? "REVERSE" : "BRAKE")
                                                    : s_g.plane ? "ROLL" : "SLIDE");
        }
    }
    pause_box(&p, b);
    spot_of(&spot[n++], DKR_SPOT_PAUSE, b, 0);
    if (!wheel) {                       /* the wheel is there under a finger, and no longer */
        dkr_os_unlock();
        return sized(spot, n, p.k);
    }
    x = (wheel->x - wheel->ox) / ((s_g.plane ? REACH : LOCK) * p.k);
    y = (wheel->y - wheel->oy) / (REACH * p.k);
    b[2] = b[3] = (s_g.plane ? RING : WHEEL) * p.k;
    b[0] = (s_g.plane ? wheel->ox : wheel->lx) - b[2] * .5f;
    b[1] = (s_g.plane ? wheel->oy : wheel->ly) - b[3] * .5f;
    if (s_g.plane) {
        spot_of(&spot[n++], DKR_SPOT_RING, b, 1)->alpha = .85f;
        b[0] += b[2] * .5f + x * REACH * p.k - KNOB * p.k * .5f;
        b[1] += b[3] * .5f + y * REACH * p.k - KNOB * p.k * .5f;
        b[2] = b[3] = KNOB * p.k;
        spot_of(&spot[n++], DKR_SPOT_KNOB, b, 1);
    } else {
        DkrSpot *s = spot_of(&spot[n++], DKR_SPOT_WHEEL, b, 1);
        s->alpha = .9f;
        s->turn = x * 2.0944f;          /* 120 degrees at full lock */
    }
    dkr_os_unlock();
    return sized(spot, n, p.k);
}
