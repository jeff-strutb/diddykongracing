/* si.c: the four controllers (include/machine.h), from the keyboard and the game
 * controllers, or from a script.
 *
 * Who plays what: every game controller is a player, in the order they were connected
 * (host_pad_read's places: one keeps its place until it is pulled). The keyboard is
 * player 1 too, and with its second set of keys player 2 while there is no second game
 * controller. So there are always two players; a third and a fourth come with their
 * game controllers, at any time. On a phone or a tablet the pad on the screen (touch.c) is
 * player 1's as well.
 *
 * A script (--script FILE) takes the place of all of them. A line is
 *
 *     [pN] RETRACE BUTTONS [X Y]
 *
 * from that retrace on (60 a second, from the start of the run) player N, 1 when it is
 * left out, holds these buttons and has the stick there, until his next line. BUTTONS
 * are names joined by +, as in A+START, or - for none: A B Z START L R CU CD CL CR (the
 * C buttons) DU DD DL DR (the cross). OUT pulls his controller until his next line. X
 * and Y are the stick, -80 to 80, right and up positive, 0 when left out. Other lines:
 *
 *     pads N       N controllers are plugged in (else as many as the script speaks of)
 *     frames N     the run ends after N retraces (--frames goes before it)
 *     # ...        a comment, also after a line
 *
 * A scripted run's EEPROM and Controller Paks are empty ones in memory (main.c). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "machine.h"
#include "plat.h"
#include "dkr_keys.h"

s32 gameGetMode(void);              /* src/system/game.c */
#define MODE_RACE 0

#define PADS 4
#define NO_CONTROLLER 8             /* the error the console's library gives for an empty port */

typedef struct State {              /* what a player holds */
    uint16_t buttons;
    int x, y;                       /* the stick, the console's range */
} State;

/* ---- the inputs -------------------------------------------------------------------- */
/* The defaults put what a race needs under the fingers: A drives, B brakes, Z uses the item held, R
 * hops and slides, the C buttons move the camera and change the race display */
#define N -1
const DkrInput dkr_inputs[DKR_INPUTS] = {
    /*                          player 1's keys                      player 2's                        game controller */
    { "A",          0x8000, { { 'X', 0 },                      { 'K', DKR_NUM(0) } },             { DKR_PAD_A, N } },
    { "B",          0x4000, { { 'Z', 0 },                      { 'J', DKR_KEY_NUMPOINT } },       { DKR_PAD_X, DKR_PAD_B } },
    { "Z",          0x2000, { { 'C', DKR_KEY_SHIFT },          { 'L', DKR_KEY_NUMPLUS } },        { DKR_PAD_LT, DKR_PAD_LB } },
    { "START",      0x1000, { { DKR_KEY_RETURN, DKR_KEY_ESCAPE }, { 'P', DKR_KEY_NUMTIMES } },    { DKR_PAD_MENU, N } },
    { "L",          0x0020, { { 'Q', 0 },                      { 'Y', DKR_KEY_NUMSLASH } },       { DKR_PAD_VIEW, N } },
    { "R",          0x0010, { { DKR_KEY_SPACE, 'E' },          { DKR_KEY_SEMICOLON, DKR_KEY_NUMMINUS } }, { DKR_PAD_RT, DKR_PAD_RB } },
    { "CU",         0x0008, { { 'W', 0 },                      { 'I', DKR_NUM(9) } },             { DKR_PAD_Y, N } },
    { "CD",         0x0004, { { 'S', 0 },                      { 'M', DKR_NUM(3) } },             { DKR_PAD_R3, N } },
    { "CL",         0x0002, { { 'A', 0 },                      { 'U', DKR_NUM(7) } },             { N, N } },
    { "CR",         0x0001, { { 'D', 0 },                      { 'O', DKR_NUM(1) } },             { N, N } },
    { "DU",         0x0800, { { 0, 0 },                        { 0, 0 } },                        { DKR_PAD_UP, N } },
    { "DD",         0x0400, { { 0, 0 },                        { 0, 0 } },                        { DKR_PAD_DOWN, N } },
    { "DL",         0x0200, { { 0, 0 },                        { 0, 0 } },                        { DKR_PAD_LEFT, N } },
    { "DR",         0x0100, { { 0, 0 },                        { 0, 0 } },                        { DKR_PAD_RIGHT, N } },
    { "STICKUP",    0,      { { DKR_KEY_UP, 0 },               { 'T', DKR_NUM(8) } },             { N, N } },
    { "STICKDOWN",  0,      { { DKR_KEY_DOWN, 0 },             { 'G', DKR_NUM(5) } },             { N, N } },
    { "STICKLEFT",  0,      { { DKR_KEY_LEFT, 0 },             { 'F', DKR_NUM(4) } },             { N, N } },
    { "STICKRIGHT", 0,      { { DKR_KEY_RIGHT, 0 },            { 'H', DKR_NUM(6) } },             { N, N } },
};
#undef N

static const struct { const char *name; uint8_t vk; } k_keys[] = {
    { "BACKSPACE", DKR_KEY_BACKSPACE }, { "TAB", DKR_KEY_TAB }, { "RETURN", DKR_KEY_RETURN }, { "SHIFT", DKR_KEY_SHIFT },
    { "CTRL", DKR_KEY_CTRL }, { "ALT", DKR_KEY_ALT }, { "ESCAPE", DKR_KEY_ESCAPE }, { "SPACE", DKR_KEY_SPACE },
    { "PAGEUP", DKR_KEY_PAGEUP }, { "PAGEDOWN", DKR_KEY_PAGEDOWN }, { "END", DKR_KEY_END }, { "HOME", DKR_KEY_HOME },
    { "LEFT", DKR_KEY_LEFT }, { "UP", DKR_KEY_UP }, { "RIGHT", DKR_KEY_RIGHT }, { "DOWN", DKR_KEY_DOWN },
    { "INSERT", DKR_KEY_INSERT }, { "DELETE", DKR_KEY_DELETE }, { "NUM*", DKR_KEY_NUMTIMES }, { "NUM+", DKR_KEY_NUMPLUS },
    { "NUM-", DKR_KEY_NUMMINUS }, { "NUM.", DKR_KEY_NUMPOINT }, { "NUM/", DKR_KEY_NUMSLASH }, { ";", DKR_KEY_SEMICOLON },
    { "=", DKR_KEY_EQUALS }, { ",", DKR_KEY_COMMA }, { "-", DKR_KEY_MINUS }, { ".", DKR_KEY_POINT }, { "/", DKR_KEY_SLASH },
    { "`", DKR_KEY_GRAVE }, { "[", DKR_KEY_LBRACKET }, { "\\", DKR_KEY_BACKSLASH }, { "]", DKR_KEY_RBRACKET },
    { "'", DKR_KEY_QUOTE },
};
static const char *const k_pads[DKR_PAD_BUTTONS] = {
    "A", "B", "X", "Y", "LB", "RB", "VIEW", "MENU", "L3", "R3", "LT", "RT", "UP", "RIGHT", "DOWN", "LEFT",
};

static int s_key[2][DKR_INPUTS][2], s_button[DKR_INPUTS][2];   /* as keys.cfg has them */
static uint8_t s_vk[256];           /* the keys held */
static char s_keys_path[1100];      /* keys.cfg, empty: they are not kept */

/* Keys and Pad waits for a key or button (the input's lock guards these) */
static int s_wait_in = -1, s_wait_set;
static int s_wait_over;             /* 0; 1: from its start until all is let go behind its end */
static unsigned s_wait_buttons;     /* the buttons that were held already when it began */
static unsigned s_buttons_now;      /* of all game controllers, at the last read */

/* ---- keys.cfg ---------------------------------------------------------------------- */
static void key_name(int vk, char *out, size_t n)
{
    size_t i;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
        snprintf(out, n, "%c", vk);
        return;
    }
    if (vk >= DKR_KEY_NUM0 && vk < DKR_KEY_NUM0 + 10) {
        snprintf(out, n, "NUM%d", vk - DKR_KEY_NUM0);
        return;
    }
    if (vk >= DKR_KEY_F1 && vk < DKR_KEY_F1 + 12) {
        snprintf(out, n, "F%d", vk - DKR_KEY_F1 + 1);
        return;
    }
    for (i = 0; i < sizeof k_keys / sizeof k_keys[0]; i++)
        if (k_keys[i].vk == vk) {
            snprintf(out, n, "%s", k_keys[i].name);
            return;
        }
    snprintf(out, n, "NONE");
}

/* the key or button of that name; none is 0 for a key and -1 for a button; -2 for a name
 * that is not one */
static int name_key(const char *s)
{
    char name[16];
    int vk;
    if (!strcmp(s, "NONE"))
        return 0;
    for (vk = 1; vk < 256; vk++) {
        key_name(vk, name, sizeof name);
        if (strcmp(name, "NONE") && !strcmp(name, s))
            return vk;
    }
    return -2;
}

static int name_button(const char *s)
{
    int i;
    if (!strcmp(s, "NONE"))
        return -1;
    for (i = 0; i < DKR_PAD_BUTTONS; i++)
        if (!strcmp(k_pads[i], s))
            return i;
    return -2;
}

static void upper(char *s)
{
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = (char)(*s - 'a' + 'A');
}

/* (under another name until the file is whole) */
static void keys_write(void)
{
    FILE *f;
    char a[16], b[16], tmp[1110];
    int set, in, ok;
    snprintf(tmp, sizeof tmp, "%s.tmp", s_keys_path);
    if (!s_keys_path[0] || !(f = fopen(tmp, "w")))
        return;
    fprintf(f, "# Diddy Kong Racing: the keys and the game controllers' buttons that are the N64 pad's.\n"
               "# KEYS1 is player 1's keys, KEYS2 player 2's while there is no second game controller,\n"
               "# PAD the buttons of every game controller. Each line names an input and one or two keys\n"
               "# or buttons for it. A game controller's left stick is always the stick and its right\n"
               "# stick the C buttons. Delete this file to have the defaults again.\n"
               "# Keys: letters, digits, NUM0 to NUM9, F1 to F12, NONE");
    for (in = 0; in < (int)(sizeof k_keys / sizeof k_keys[0]); in++)
        fprintf(f, "%s%s", in % 12 ? " " : "\n#   ", k_keys[in].name);
    fprintf(f, "\n# Buttons:");
    for (in = 0; in < DKR_PAD_BUTTONS; in++)
        fprintf(f, " %s", k_pads[in]);
    fprintf(f, "\n");
    for (set = 0; set < 2; set++) {
        fprintf(f, "\n");
        for (in = 0; in < DKR_INPUTS; in++) {
            key_name(s_key[set][in][0], a, sizeof a);
            key_name(s_key[set][in][1], b, sizeof b);
            fprintf(f, "KEYS%d %-10s %s%s%s\n", set + 1, dkr_inputs[in].name, a, s_key[set][in][1] ? " " : "",
                    s_key[set][in][1] ? b : "");
        }
    }
    fprintf(f, "\n");
    for (in = 0; in < DKR_INPUTS; in++)
        fprintf(f, "PAD   %-10s %s%s%s\n", dkr_inputs[in].name, s_button[in][0] < 0 ? "NONE" : k_pads[s_button[in][0]],
                s_button[in][1] < 0 ? "" : " ", s_button[in][1] < 0 ? "" : k_pads[s_button[in][1]]);
    ok = !ferror(f);
    if (fclose(f) != 0 || !ok || !host_rename(tmp, s_keys_path)) {
        remove(tmp);
        fprintf(stderr, "dkr: %s cannot be written: the keys are not kept\n", s_keys_path);
    }
}

static void keys_default(void)
{
    int in, n;
    for (in = 0; in < DKR_INPUTS; in++)
        for (n = 0; n < 2; n++) {
            s_key[0][in][n] = dkr_inputs[in].key[0][n];
            s_key[1][in][n] = dkr_inputs[in].key[1][n];
            s_button[in][n] = dkr_inputs[in].pad[n];
        }
}

/* The menus are worked with A or START: a file that leaves a set without both gets A's default back */
static void keys_repair(void)
{
    int set, n;
    for (set = 0; set < 2; set++)
        if (!s_key[set][DKR_IN_A][0] && !s_key[set][DKR_IN_A][1] && !s_key[set][DKR_IN_START][0]
            && !s_key[set][DKR_IN_START][1]) {
            for (n = 0; n < 2; n++)
                s_key[set][DKR_IN_A][n] = dkr_inputs[DKR_IN_A].key[set][n];
            fprintf(stderr, "dkr: %s: KEYS%d has neither A nor START: A has its default\n", s_keys_path, set + 1);
        }
    if (s_button[DKR_IN_A][0] < 0 && s_button[DKR_IN_A][1] < 0 && s_button[DKR_IN_START][0] < 0
        && s_button[DKR_IN_START][1] < 0) {
        for (n = 0; n < 2; n++)
            s_button[DKR_IN_A][n] = dkr_inputs[DKR_IN_A].pad[n];
        fprintf(stderr, "dkr: %s: PAD has neither A nor START: A has its default\n", s_keys_path);
    }
}

/* the defaults, and over them keys.cfg in the folder dir (NULL: the defaults alone) */
void dkr_keys_load(const char *dir)
{
    char line[256], kind[16], name[16], a[16], b[16];
    FILE *f;
    int in, n, set, v[2];
    memset(s_vk, 0, sizeof s_vk);
    keys_default();
    s_keys_path[0] = 0;
    if (!dir)
        return;
    snprintf(s_keys_path, sizeof s_keys_path, "%s/keys.cfg", dir);
    if (!(f = fopen(s_keys_path, "r"))) {
        keys_write();
        return;
    }
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#')
            continue;
        upper(line);
        strcpy(b, "NONE");
        n = sscanf(line, "%15s %15s %15s %15s", kind, name, a, b);
        if (n < 3)
            continue;
        for (in = 0; in < DKR_INPUTS && strcmp(name, dkr_inputs[in].name); in++)
            ;
        if (!strcmp(kind, "KEYS1") || !strcmp(kind, "KEYS2")) {
            set = kind[4] - '1';
            v[0] = name_key(a);
            v[1] = name_key(b);
        } else if (!strcmp(kind, "PAD")) {
            set = 2;
            v[0] = name_button(a);
            v[1] = name_button(b);
        } else {
            set = -1;
            v[0] = v[1] = -2;
        }
        if (in == DKR_INPUTS || set < 0 || v[0] == -2 || v[1] == -2) {
            line[strcspn(line, "\r\n")] = 0;
            fprintf(stderr, "dkr: %s: not understood: %s\n", s_keys_path, line);
            continue;
        }
        if (v[1] == v[0])                       /* (the same one twice is one) */
            v[1] = set == 2 ? -1 : 0;
        for (n = 0; n < 2; n++)
            if (set == 2)
                s_button[in][n] = v[n];
            else
                s_key[set][in][n] = v[n];
    }
    fclose(f);
    keys_repair();
}

/* ---- Keys and Pad (src/menus/keysandpad.c) ------------------------------------------ */
/* The input's only key or button from now on (a: every input's two, none: what stands for none).
 * An input that would be left without any takes this one's old one in exchange, so that none that
 * had one is ever without: the screen can always be worked and left */
static void bind(int a[DKR_INPUTS][2], int in, int value, int none)
{
    int i, was[DKR_INPUTS][2], old = a[in][0] != none ? a[in][0] : a[in][1];
    memcpy(was, a, sizeof was);
    for (i = 0; i < DKR_INPUTS; i++) {
        int had = a[i][0] == value || a[i][1] == value;
        if (i == in || !had)
            continue;
        if (a[i][0] == value)
            a[i][0] = a[i][1];
        a[i][1] = none;
        if (a[i][0] == none) {
            if (old == none) {
                memcpy(a, was, sizeof was); /* nothing to give for it: all stays as it was */
                return;
            }
            a[i][0] = old;
            old = none;
        }
    }
    a[in][0] = value;
    a[in][1] = none;
    keys_write();
}

static void bind_key(int set, int in, int vk)   { bind(s_key[set], in, vk, 0); }
static void bind_button(int in, int button)     { bind(s_button, in, button, -1); }

void dkr_keys_labels(int set, int in, char *keys, int nkeys, char *pad, int npad)
{
    char name[2][16];
    int n, key[2], button[2];
    dkr_os_lock();
    for (n = 0; n < 2; n++) {
        key[n] = s_key[set][in][n];
        button[n] = s_button[in][n];
    }
    dkr_os_unlock();
    for (n = 0; n < 2; n++)
        key_name(key[n], name[n], sizeof name[n]);
    if (key[0] && key[1])
        snprintf(keys, (size_t)nkeys, "%s, %s", name[0], name[1]);
    else
        snprintf(keys, (size_t)nkeys, "%s", key[0] ? name[0] : name[1]);
    if (button[0] >= 0 && button[1] >= 0)
        snprintf(pad, (size_t)npad, "%s, %s", k_pads[button[0]], k_pads[button[1]]);
    else
        snprintf(pad, (size_t)npad, "%s", button[0] >= 0 ? k_pads[button[0]] : button[1] >= 0 ? k_pads[button[1]] : "NONE");
}

void dkr_keys_reset(void)
{
    dkr_os_lock();
    keys_default();
    keys_write();
    dkr_os_unlock();
}

void dkr_keys_capture(int set, int in)
{
    dkr_os_lock();
    s_wait_set = set;
    s_wait_in = in;
    s_wait_over = 1;
    s_wait_buttons = s_buttons_now;
    dkr_os_unlock();
}

int dkr_keys_capturing(void)
{
    int in;
    dkr_os_lock();
    in = s_wait_in;
    dkr_os_unlock();
    return in;
}

/* the game controllers' buttons as they are now: one that was pressed anew is what is waited for.
 * 1 while the game is to see nothing pressed */
static int waiting(unsigned buttons)
{
    int i, held;
    dkr_os_lock();
    s_buttons_now = buttons;
    if (s_wait_in >= 0) {
        for (i = 0; i < DKR_PAD_BUTTONS; i++)
            if ((buttons & ~s_wait_buttons) >> i & 1) {
                bind_button(s_wait_in, i);
                s_wait_in = -1;
                break;
            }
        s_wait_buttons &= buttons;              /* (one that was let go may be pressed again) */
    }
    if (s_wait_over && s_wait_in < 0) {
        for (i = 0, held = buttons != 0 || dkr_touch_held(); i < 256 && !held; i++)
            held = s_vk[i];
        s_wait_over = held;
    }
    held = s_wait_over;
    dkr_os_unlock();
    return held;
}

/* ---- the keyboard ------------------------------------------------------------------ */
void dkr_input_key(int vk, int down)
{
    if (vk <= 0 || vk > 255)
        return;
    if (down && !s_vk[vk] && s_wait_in >= 0) {
        if (vk != DKR_KEY_ESCAPE)
            bind_key(s_wait_set, s_wait_in, vk);
        s_wait_in = -1;
    }
    s_vk[vk] = (uint8_t)(down != 0);
    if (down)
        dkr_touch_hide();
}

/* a finger went down while Keys and Pad waits: all stays as it was */
void dkr_keys_leave(void) { s_wait_in = -1; }

/* the stick from four ways: full tilt, at the corners of the console stick's gate */
static void stick_from_ways(State *s, int up, int down, int left, int right)
{
    int x = right - left, y = up - down, far = x && y ? 70 : 80;
    if (x || y) {
        s->x = x * far;
        s->y = y * far;
    }
}

static State keyboard(int set)
{
    State s = { 0, 0, 0 };
    int in, held[DKR_INPUTS];
    for (in = 0; in < DKR_INPUTS; in++) {
        held[in] = (s_key[set][in][0] && s_vk[s_key[set][in][0]]) || (s_key[set][in][1] && s_vk[s_key[set][in][1]]);
        if (held[in])
            s.buttons |= dkr_inputs[in].button;
    }
    stick_from_ways(&s, held[DKR_IN_STICK_UP], held[DKR_IN_STICK_DOWN], held[DKR_IN_STICK_LEFT], held[DKR_IN_STICK_RIGHT]);
    return s;
}

/* ---- the game controllers ---------------------------------------------------------- */
/* a round stick (-1 to 1) as the console's: past a small dead zone, the travel stretched
 * to the whole range and to its gate, an octagon that lies 80 out at the four ways and at
 * 70, 70 between them (a round stick's corners would else only reach 57) */
static void console_stick(float fx, float fy, State *s)
{
    const float dead = 0.12f;
    float r = sqrtf(fx * fx + fy * fy), ax = fabsf(fx), ay = fabsf(fy), t, gate, k;
    if (r <= dead)
        return;
    /* the gate's edge in this eighth runs from (80, 0) to (70, 70), x = 80 - y / 7 (or
       mirrored); the stick's direction y = t x meets it 80 / (1 + t / 7) along x */
    t = ax >= ay ? ay / ax : ax / ay;
    gate = 80.0f / (1.0f + t / 7.0f) * sqrtf(1.0f + t * t);
    k = (r > 1 ? 1 : (r - dead) / (1 - dead)) * gate / r;
    s->x = (int)lroundf(fx * k);
    s->y = (int)lroundf(fy * k);
}

static State controller(const host_pad *p)
{
    State s = { 0, 0, 0 };
    int in, k, held[DKR_INPUTS];
    console_stick(p->x, -p->y, &s);
    if (p->ry < -0.5f) s.buttons |= dkr_inputs[DKR_IN_C_UP].button;
    if (p->ry > 0.5f)  s.buttons |= dkr_inputs[DKR_IN_C_DOWN].button;
    if (p->rx < -0.5f) s.buttons |= dkr_inputs[DKR_IN_C_LEFT].button;
    if (p->rx > 0.5f)  s.buttons |= dkr_inputs[DKR_IN_C_RIGHT].button;
    for (in = 0; in < DKR_INPUTS; in++) {
        held[in] = 0;
        for (k = 0; k < 2; k++)
            if (s_button[in][k] >= 0 && p->buttons >> s_button[in][k] & 1)
                held[in] = 1;
        if (held[in])
            s.buttons |= dkr_inputs[in].button;
    }
    stick_from_ways(&s, held[DKR_IN_STICK_UP], held[DKR_IN_STICK_DOWN], held[DKR_IN_STICK_LEFT], held[DKR_IN_STICK_RIGHT]);
    return s;
}

/* ---- touch: player 1's --------------------------------------------------------------- */
static State touch(void)
{
    State s = { 0, 0, 0 };
    DkrTouch t;
    int in;
    dkr_os_lock();
    dkr_touch_read(&t);
    dkr_os_unlock();
    for (in = 0; in < DKR_INPUTS; in++)
        if (t.held >> in & 1)
            s.buttons |= dkr_inputs[in].button;
    if (t.round) {
        console_stick(t.x, -t.y, &s);
    } else {
        s.x = (int)lroundf(t.x);
        s.y = (int)lroundf(t.y);
    }
    return s;
}

/* a controller that is in use: its buttons, or a stick out of its middle */
static int in_use(const host_pad *p)
{
    return p->buttons || fabsf(p->x) > 0.4f || fabsf(p->y) > 0.4f || fabsf(p->rx) > 0.4f || fabsf(p->ry) > 0.4f;
}

/* ---- the script -------------------------------------------------------------------- */
typedef struct Event {
    uint32_t retrace;
    uint16_t buttons;
    int8_t x, y;
    uint8_t out;                    /* the controller is pulled */
} Event;
static Event *s_event[PADS];
static int s_events[PADS];
static int s_script_on, s_script_pads;

int dkr_scripted(void) { return s_script_on; }

static void script_wrong(const char *path, int line, const char *what)
{
    fprintf(stderr, "dkr: %s, line %d: %s\n", path, line, what);
    exit(1);
}

static int stick_number(const char *s)
{
    int v = atoi(s);
    return v < -80 ? -80 : v > 80 ? 80 : v;
}

void dkr_script_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    int at = 0;
    if (!f) {
        fprintf(stderr, "dkr: no script %s\n", path);
        exit(1);
    }
    s_script_on = 1;
    while (fgets(line, sizeof line, f)) {
        char *w[6], *c, *next;
        int n = 0, first = 0, player = 0, in;
        Event e;
        at++;
        line[strcspn(line, "#\r\n")] = 0;
        for (c = strtok(line, " \t"); c && n < 6; c = strtok(NULL, " \t"))
            w[n++] = c;
        if (n == 0)
            continue;
        if (!strcmp(w[0], "frames") && n == 2) {
            if (!dkr_config.frames)
                dkr_config.frames = atoi(w[1]);
            continue;
        }
        if (!strcmp(w[0], "pads") && n == 2) {
            s_script_pads = atoi(w[1]);
            if (s_script_pads < 0 || s_script_pads > PADS)
                script_wrong(path, at, "there are 0 to 4 pads");
            continue;
        }
        if ((w[0][0] == 'p' || w[0][0] == 'P') && w[0][1] >= '1' && w[0][1] < '1' + PADS && !w[0][2]) {
            player = w[0][1] - '1';
            first = 1;
        }
        if (n - first != 2 && n - first != 4)
            script_wrong(path, at, "a line is [pN] RETRACE BUTTONS [X Y]");
        memset(&e, 0, sizeof e);
        e.retrace = (uint32_t)strtoul(w[first], &c, 10);
        if (*c)
            script_wrong(path, at, "the retrace is not a number");
        upper(w[first + 1]);
        for (c = w[first + 1]; c && strcmp(c, "-"); c = next) {
            if ((next = strchr(c, '+')) != NULL)
                *next++ = 0;
            if (!strcmp(c, "OUT")) {
                e.out = 1;
                continue;
            }
            for (in = 0; in < DKR_INPUTS && (!dkr_inputs[in].button || strcmp(c, dkr_inputs[in].name)); in++)
                ;
            if (in == DKR_INPUTS)
                script_wrong(path, at, "there is no such button");
            e.buttons |= dkr_inputs[in].button;
        }
        if (n - first == 4) {
            e.x = (int8_t)stick_number(w[first + 2]);
            e.y = (int8_t)stick_number(w[first + 3]);
        }
        if (s_events[player] && s_event[player][s_events[player] - 1].retrace > e.retrace)
            script_wrong(path, at, "a player's lines go from one retrace to a later one");
        s_event[player] = (Event *)realloc(s_event[player], (size_t)(s_events[player] + 1) * sizeof(Event));
        if (!s_event[player])
            script_wrong(path, at, "no memory");
        s_event[player][s_events[player]++] = e;
    }
    fclose(f);
    if (s_script_pads == 0)
        for (at = 0; at < PADS; at++)
            if (s_events[at])
                s_script_pads = at + 1;
}

/* a player's line at this retrace, NULL before his first */
static const Event *script_now(int player)
{
    static int at[PADS];            /* the line he was at when he was last asked for */
    uint32_t now = dkr_frame();
    if (!s_events[player] || s_event[player][0].retrace > now)
        return NULL;
    while (at[player] + 1 < s_events[player] && s_event[player][at[player] + 1].retrace <= now)
        at[player]++;
    return &s_event[player][at[player]];
}

/* ---- what the game asks ------------------------------------------------------------ */
u8 MachinePadsPresent(void)
{
    u8 there = 0;
    int i;
    if (s_script_on) {
        for (i = 0; i < s_script_pads; i++) {
            const Event *e = script_now(i);
            if (!e || !e->out)
                there |= (u8)(1 << i);
        }
        return there;
    }
    for (i = 0; i < PADS; i++)
        if (i < 2 || host_pad_there(i))
            there |= (u8)(1 << i);
    return there;
}

void MachinePadsRead(OSContPad pads[4])
{
    u8 there = MachinePadsPresent();
    host_pad hp[PADS];
    int i, got[PADS], nothing = 0, used = 0, finger = 0;
    unsigned buttons = 0;
    State t = { 0, 0, 0 };
    memset(pads, 0, PADS * sizeof pads[0]);
    if (!s_script_on) {
        for (i = 0; i < PADS; i++) {
            got[i] = host_pad_read(i, &hp[i]);
            if (got[i])
                buttons |= hp[i].buttons & ((1u << DKR_PAD_BUTTONS) - 1);
            used |= got[i] && in_use(&hp[i]);
        }
        if (used) {
            dkr_os_lock();
            dkr_touch_hide();
            dkr_os_unlock();
        }
        if (dkr_touch_there()) {        /* (in every tick: what a menu says holds for one) */
            finger = 1;
            t = touch();
        }
        nothing = waiting(buttons);
    }
    for (i = 0; i < PADS; i++) {
        State s = { 0, 0, 0 };
        if (!(there >> i & 1)) {
            pads[i].errno_ = NO_CONTROLLER;
            continue;
        }
        if (s_script_on) {
            const Event *e = script_now(i);
            if (e) {
                s.buttons = e->buttons;
                s.x = e->x;
                s.y = e->y;
            }
        } else if (!nothing) {
            if (got[i])
                s = controller(&hp[i]);
            if (i == 0 || (i == 1 && !got[i])) {
                State k;
                dkr_os_lock();
                k = keyboard(i);
                dkr_os_unlock();
                s.buttons |= k.buttons;
                if (k.x || k.y) {
                    s.x = k.x;
                    s.y = k.y;
                }
            }
            if (i == 0 && finger) {
                s.buttons |= t.buttons;
                if (t.x || t.y) {
                    s.x = t.x;
                    s.y = t.y;
                }
            }
        }
        pads[i].button = s.buttons;
        pads[i].stick_x = (s8)s.x;
        pads[i].stick_y = (s8)s.y;
    }
}

/* the name of player i's game controller; 0 when he has none. DKR_PADNAMES="S:NAME[,NAME...]" is a
 * check of what the screen says: from S seconds on these are there, an empty NAME a free place */
static int pad_name(int i, uint64_t ms, char *name, int n)
{
    const char *e = getenv("DKR_PADNAMES");
    if (!e)
        return host_pad_name(i, name, n);
    if ((double)ms < atof(e) * 1000 || !(e = strchr(e, ':')))
        return 0;
    for (e++; i > 0; i--, e++)
        if (!(e = strchr(e, ',')))
            return 0;
    snprintf(name, (size_t)n, "%.*s", (int)strcspn(e, ","), e);
    return name[0] != 0;
}

/* player i's line; 0 when there is nothing to say of him */
static int pad_line(int i, uint64_t ms, char *out, size_t n)
{
    char name[64];
    size_t k;
    int there = pad_name(i, ms, name, sizeof name);
    if (!there && i > 0)
        return 0;
    snprintf(out, n, "PLAYER %d: %s", i + 1, there ? name : dkr_touch_there() ? "TOUCH" : "KEYBOARD");
    for (k = 0; out[k]; k++)            /* the game's letters: capitals, and no others than these */
        out[k] = out[k] >= 'a' && out[k] <= 'z' ? (char)(out[k] - 32) : out[k] < ' ' || out[k] > '~' ? ' ' : out[k];
    return 1;
}

int dkr_pads_news(char lines[DKR_PADS][DKR_PAD_LINE])
{
    enum { LOOK_MS = 250, SETTLE_MS = 2000, SHOW_MS = 3000 };
    static char shown[DKR_PADS][DKR_PAD_LINE];
    static uint64_t first, looked, until;
    static int count = -1;              /* -1: not looked yet */
    uint64_t now;
    int i, n = 0;
    if (s_script_on)
        return 0;
    now = host_ticks_ns() / 1000000u;
    if (count < 0 || now - looked >= LOOK_MS) {
        char l[DKR_PADS][DKR_PAD_LINE];
        memset(l, 0, sizeof l);
        if (count < 0)
            first = now;
        looked = now;
        for (i = 0; i < DKR_PADS; i++)
            n += pad_line(i, now - first, l[n], sizeof l[n]);
        if (count < 0 || memcmp(l, shown, sizeof shown)) {
            memcpy(shown, l, sizeof shown);
            count = n;
            if (now - first >= SETTLE_MS)
                until = now + SHOW_MS;
        }
    }
    if (now >= until)
        return 0;
    memcpy(lines, shown, sizeof shown);
    return count;
}

/* ---- the motors --------------------------------------------------------------------- */
static uint8_t s_motor[PADS];       /* it runs, as far as was asked */

s32 MachineRumblePresent(s32 pad) { return pad >= 0 && pad < PADS && (MachinePadsPresent() >> pad & 1); }

void MachineRumbleSet(s32 pad, s32 on)
{
    if (pad < 0 || pad >= PADS || s_script_on)
        return;
    dkr_os_lock();
    on = on != 0 && !dkr_os_paused();   /* (the game may still finish a frame then) */
    if (s_motor[pad] != on) {
        s_motor[pad] = (uint8_t)on;
        /* (player 1 without a controller holds the phone itself) */
        if (!host_pad_rumble(pad, on) && pad == 0)
            host_rumble(on);
    }
    dkr_os_unlock();
}

/* the window is not in front any more: its key-ups go elsewhere, and the game that would
 * stop the motors stands still */
void dkr_input_release(void)
{
    int i;
    dkr_os_lock();
    memset(s_vk, 0, sizeof s_vk);
    dkr_touch_release();
    dkr_os_unlock();
    for (i = 0; i < PADS; i++)
        MachineRumbleSet(i, 0);
}
