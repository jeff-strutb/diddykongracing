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
#include "dkr_touch.h"
#include "../render/rdr_batch.h"

s32 gameGetMode(void);              /* src/system/game.c */
#define MODE_RACE 0

#define PADS 4
#define NO_CONTROLLER 8             /* the error the console's library gives for an empty port */

typedef struct State {              /* what a player holds */
    uint16_t buttons;
    int x, y;                       /* the stick, the console's range */
} State;

/* ---- the inputs -------------------------------------------------------------------- */
/* By what they do in a race. L, the C button to the left and the cross do nothing in this game, so they
 * have no key and no line in the menu; a controller's cross steers. In the menus A chooses, B goes back */
#define N -1
const DkrInput dkr_inputs[DKR_INPUTS] = {
    /*                                 player 1's keys                   player 2's                        game controller */
    { "A",          "ACCELERATE",    0x8000, { { 'X', 0 },             { 'K', DKR_NUM(0) } },             { DKR_PAD_A, N } },
    { "B",          "BRAKE",         0x4000, { { 'Z', 0 },             { 'J', DKR_KEY_NUMPOINT } },       { DKR_PAD_X, DKR_PAD_B } },
    { "Z",          "USE_ITEM",      0x2000, { { 'C', DKR_KEY_SHIFT }, { 'L', DKR_KEY_NUMPLUS } },        { DKR_PAD_LT, DKR_PAD_LB } },
    { "START",      "PAUSE",         0x1000, { { DKR_KEY_RETURN, 0 },  { 'P', DKR_KEY_NUMTIMES } },       { DKR_PAD_MENU, N } },
    { "L",          NULL,            0x0020, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "R",          "SLIDE",         0x0010, { { DKR_KEY_SPACE, 'E' }, { DKR_KEY_SEMICOLON, DKR_KEY_NUMMINUS } }, { DKR_PAD_RT, DKR_PAD_RB } },
    { "CU",         "CAMERA",        0x0008, { { 'W', 0 },             { 'I', DKR_NUM(9) } },             { DKR_PAD_Y, N } },
    { "CD",         "RACE_DISPLAY",  0x0004, { { 'S', 0 },             { 'M', DKR_NUM(3) } },             { DKR_PAD_R3, N } },
    { "CL",         NULL,            0x0002, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "CR",         "MAP",           0x0001, { { 'D', 0 },             { 'O', DKR_NUM(1) } },             { DKR_PAD_L3, N } },
    { "DU",         NULL,            0x0800, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "DD",         NULL,            0x0400, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "DL",         NULL,            0x0200, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "DR",         NULL,            0x0100, { { 0, 0 },               { 0, 0 } },                        { N, N } },
    { "STICKUP",    "DIVE",          0,      { { DKR_KEY_UP, 0 },      { 'T', DKR_NUM(8) } },             { DKR_PAD_UP, N } },
    { "STICKDOWN",  "CLIMB",         0,      { { DKR_KEY_DOWN, 0 },    { 'G', DKR_NUM(5) } },             { DKR_PAD_DOWN, N } },
    { "STICKLEFT",  "STEER_LEFT",    0,      { { DKR_KEY_LEFT, 0 },    { 'F', DKR_NUM(4) } },             { DKR_PAD_LEFT, N } },
    { "STICKRIGHT", "STEER_RIGHT",   0,      { { DKR_KEY_RIGHT, 0 },   { 'H', DKR_NUM(6) } },             { DKR_PAD_RIGHT, N } },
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

static int s_key[DKR_KEY_SETS][DKR_INPUTS][2], s_button[PADS][DKR_INPUTS][2];    /* as keys.cfg has them */
static uint8_t s_vk[256];           /* the keys held */
static char s_keys_path[1100];      /* keys.cfg, empty: they are not kept */

/* The menu, and its wait for a key or button (the input's lock guards these) */
static int s_wait_in = -1, s_wait_player;
static unsigned s_wait_buttons;     /* his buttons that were held already when it began */
static unsigned s_buttons_now[PADS];/* at the last read */
static int s_menu_open, s_menu_asked;
static int s_menu_over;             /* it was closed, and not all is let go yet */
static uint8_t s_menu_key[256];     /* pressed since the menu last read */
static int s_menu_moved, s_menu_click;
static float s_menu_x, s_menu_y;    /* where the pointer is, the window's pixels */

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

static int is_ours(int vk) { return vk == DKR_KEY_ESCAPE || vk == DKR_KEY_F1 + 10 || vk == DKR_KEY_F1 + 11; }

/* (under another name until the file is whole) */
static void keys_write(void)
{
    FILE *f;
    char a[16], b[16], tmp[1110];
    int set, in, ok;
    snprintf(tmp, sizeof tmp, "%s.tmp", s_keys_path);
    if (!s_keys_path[0] || !(f = fopen(tmp, "w")))
        return;
    fprintf(f, "# Diddy Kong Racing: the keys and the game controllers' buttons, by what they do.\n"
               "# KEYS1 is player 1's keys, KEYS2 player 2's while there is no second game controller,\n"
               "# PAD1 to PAD4 the buttons of each player's own game controller. Each line names what is\n"
               "# done and one or two keys or buttons for it. A game controller's left stick always steers\n"
               "# too, and its right stick is always the camera (up), the race display (down) and the map\n"
               "# (right). CLIMB with BRAKE held is the reverse gear. In the menus ACCELERATE chooses\n"
               "# and BRAKE goes back. The pause menu changes all this as well. Delete this file to have\n"
               "# the defaults again.\n"
               "# Keys: letters, digits, NUM0 to NUM9, F1 to F10, NONE");
    for (in = 0, set = 0; in < (int)(sizeof k_keys / sizeof k_keys[0]); in++)
        if (!is_ours(k_keys[in].vk))
            fprintf(f, "%s%s", set++ % 12 ? " " : "\n#   ", k_keys[in].name);
    fprintf(f, "\n# Buttons:");
    for (in = 0; in < DKR_PAD_BUTTONS; in++)
        if (in != DKR_PAD_VIEW)
            fprintf(f, " %s", k_pads[in]);
    fprintf(f, "\n");
    for (set = 0; set < DKR_KEY_SETS; set++) {
        fprintf(f, "\n");
        for (in = 0; in < DKR_INPUTS; in++) {
            if (!dkr_inputs[in].does)
                continue;
            key_name(s_key[set][in][0], a, sizeof a);
            key_name(s_key[set][in][1], b, sizeof b);
            fprintf(f, "KEYS%d %-12s %s%s%s\n", set + 1, dkr_inputs[in].does, a, s_key[set][in][1] ? " " : "",
                    s_key[set][in][1] ? b : "");
        }
    }
    for (set = 0; set < PADS; set++) {
        fprintf(f, "\n");
        for (in = 0; in < DKR_INPUTS; in++) {
            const int *v = s_button[set][in];
            if (dkr_inputs[in].does)
                fprintf(f, "PAD%d  %-12s %s%s%s\n", set + 1, dkr_inputs[in].does, v[0] < 0 ? "NONE" : k_pads[v[0]],
                        v[1] < 0 ? "" : " ", v[1] < 0 ? "" : k_pads[v[1]]);
        }
    }
    ok = !ferror(f);
    if (fclose(f) != 0 || !ok || !host_rename(tmp, s_keys_path)) {
        remove(tmp);
        fprintf(stderr, "dkr: %s cannot be written: the keys are not kept\n", s_keys_path);
    }
}

static void player_default(int player)
{
    int in, n;
    for (in = 0; in < DKR_INPUTS; in++)
        for (n = 0; n < 2; n++) {
            if (player < DKR_KEY_SETS)
                s_key[player][in][n] = dkr_inputs[in].key[player][n];
            s_button[player][in][n] = dkr_inputs[in].pad[n];
        }
}

static int has(const int v[2], int none) { return v[0] != none || v[1] != none; }

/* The game's menus are worked with A or START: a file that leaves a set without both gets A's default back */
static void keys_repair(void)
{
    int set, n;
    for (set = 0; set < DKR_KEY_SETS; set++)
        if (!has(s_key[set][DKR_IN_A], 0) && !has(s_key[set][DKR_IN_START], 0)) {
            for (n = 0; n < 2; n++)
                s_key[set][DKR_IN_A][n] = dkr_inputs[DKR_IN_A].key[set][n];
            fprintf(stderr, "dkr: %s: KEYS%d has neither ACCELERATE nor PAUSE: ACCELERATE has its default\n", s_keys_path, set + 1);
        }
    for (set = 0; set < PADS; set++)
        if (!has(s_button[set][DKR_IN_A], -1) && !has(s_button[set][DKR_IN_START], -1)) {
            for (n = 0; n < 2; n++)
                s_button[set][DKR_IN_A][n] = dkr_inputs[DKR_IN_A].pad[n];
            fprintf(stderr, "dkr: %s: PAD%d has neither ACCELERATE nor PAUSE: ACCELERATE has its default\n", s_keys_path, set + 1);
        }
}

/* the defaults, and over them keys.cfg in the folder dir (NULL: the defaults alone). A file from before
 * the menu there is now names the console pad's buttons, and has one PAD for all controllers */
void dkr_keys_load(const char *dir)
{
    char line[256], kind[16], name[16], a[16], b[16];
    FILE *f;
    int in, n, set, pad, old = 0, v[2];
    memset(s_vk, 0, sizeof s_vk);
    for (n = 0; n < PADS; n++)
        player_default(n);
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
        pad = !strncmp(kind, "PAD", 3);
        set = -1;
        if (!strcmp(kind, "KEYS1") || !strcmp(kind, "KEYS2"))
            set = kind[4] - '1';
        else if (pad && kind[3] >= '1' && kind[3] < '1' + PADS && !kind[4])
            set = kind[3] - '1';
        else if (pad && !kind[3])
            set = PADS;                         /* all of them */
        v[0] = pad ? name_button(a) : name_key(a);
        v[1] = pad ? name_button(b) : name_key(b);
        for (in = 0; in < DKR_INPUTS && (!dkr_inputs[in].does || strcmp(name, dkr_inputs[in].does)); in++)
            ;
        if (in == DKR_INPUTS) {
            for (in = 0; in < DKR_INPUTS && strcmp(name, dkr_inputs[in].name); in++)
                ;
            old |= in < DKR_INPUTS;
            /* (that file had the controllers' cross for the console pad's, which does nothing) */
            if (in < DKR_INPUTS && (!dkr_inputs[in].does || (pad && in >= DKR_IN_STICK_UP && v[0] == -1 && v[1] == -1)))
                continue;
        }
        if (in == DKR_INPUTS || set < 0 || v[0] == -2 || v[1] == -2) {
            line[strcspn(line, "\r\n")] = 0;
            fprintf(stderr, "dkr: %s: not understood: %s\n", s_keys_path, line);
            continue;
        }
        for (n = 0; n < 2; n++)                 /* (the menu's own are not the game's) */
            if (pad ? v[n] == DKR_PAD_VIEW : is_ours(v[n]))
                v[n] = pad ? -1 : 0;
        if (v[1] == v[0])                       /* (the same one twice is one) */
            v[1] = pad ? -1 : 0;
        for (n = 0; n < 2; n++) {
            int i;
            if (!pad)
                s_key[set][in][n] = v[n];
            for (i = 0; pad && i < PADS; i++)
                if (set == i || set == PADS)
                    s_button[i][in][n] = v[n];
        }
    }
    fclose(f);
    keys_repair();
    if (old) {
        for (n = 0; n < PADS; n++) {            /* (it had no button for the map: a free one is) */
            v[0] = dkr_inputs[DKR_IN_C_RIGHT].pad[0];
            for (in = 0; in < DKR_INPUTS && s_button[n][in][0] != v[0] && s_button[n][in][1] != v[0]; in++)
                ;
            if (in == DKR_INPUTS && !has(s_button[n][DKR_IN_C_RIGHT], -1))
                s_button[n][DKR_IN_C_RIGHT][0] = v[0];
        }
        keys_write();
    }
}

/* ---- the menu (src/menus/pausescreen.c) ----------------------------------------------- */
/* The input's only key or button from now on (a: every input's two, none: what stands for none).
 * An input that would be left without any takes this one's old one in exchange, so that none that
 * had one is ever without */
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

void dkr_keys_labels(int player, int in, char *keys, int nkeys, char *pad, int npad)
{
    char name[2][16];
    int n, key[2] = { 0, 0 }, button[2];
    dkr_os_lock();
    for (n = 0; n < 2; n++) {
        if (player < DKR_KEY_SETS)
            key[n] = s_key[player][in][n];
        button[n] = s_button[player][in][n];
    }
    dkr_os_unlock();
    for (n = 0; n < 2; n++) {
        name[n][0] = 0;
        if (key[n])
            key_name(key[n], name[n], sizeof name[n]);
    }
    snprintf(keys, (size_t)nkeys, "%s%s%s", name[0], key[0] && key[1] ? ", " : "", name[1]);
    snprintf(pad, (size_t)npad, "%s%s%s", button[0] < 0 ? "" : k_pads[button[0]],
             button[0] >= 0 && button[1] >= 0 ? ", " : "", button[1] < 0 ? "" : k_pads[button[1]]);
}

void dkr_keys_reset(int player)
{
    dkr_os_lock();
    player_default(player);
    keys_write();
    dkr_os_unlock();
}

void dkr_keys_capture(int player, int in)
{
    dkr_os_lock();
    s_wait_player = player;
    s_wait_in = in;
    s_wait_buttons = s_buttons_now[player];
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

void dkr_keys_leave(void) { s_wait_in = -1; }

/* ---- the keyboard and the pointer ----------------------------------------------------- */
void dkr_input_key(int vk, int down)
{
    if (vk <= 0 || vk > 255)
        return;
    if (down && !s_vk[vk]) {
        if (s_wait_in >= 0) {
            if (vk == DKR_KEY_ESCAPE) {
                s_wait_in = -1;
            } else if (s_wait_player < DKR_KEY_SETS && !is_ours(vk)) {
                bind(s_key[s_wait_player], s_wait_in, vk, 0);
                s_wait_in = -1;
            }
        } else if (s_menu_open) {
            s_menu_key[vk] = 1;
        } else if (vk == DKR_KEY_ESCAPE) {
            s_menu_asked = 1;
        }
    }
    s_vk[vk] = (uint8_t)(down != 0);
    if (down && !s_menu_open)
        dkr_touch_hide();
}

int dkr_input_point(float x, float y, int pressed)
{
    if (!s_menu_open)
        return 0;
    s_menu_x = x;
    s_menu_y = y;
    s_menu_moved = 1;
    s_menu_click |= pressed;
    return 1;
}

int dkr_input_back(int down)
{
    if (!s_menu_open)
        return 0;
    if (down && s_wait_in >= 0)
        s_wait_in = -1;
    else if (down)
        s_menu_key[DKR_KEY_ESCAPE] = 1;
    return 1;
}

/* The stick from four ways, full tilt at the corners of the console stick's gate. The console has no other steering
 * than the stick, and a thumb takes it through all that lies between: so at the wheel a way that is held moves it
 * out in WAY_OUT ticks, and let go or turned round it is back in the middle in WAY_BACK. A short press steers a
 * little, a long one all the way. In a menu it is there at once.
 * The two numbers are measured, not the console's: of those tried, the races driven with keys are the quickest and
 * the steering the evenest with them. */
#define WAY_OUT 16
#define WAY_BACK 4
#define WAY_DEAD 8                  /* the game takes no notice of less (joypadDeadZone) */
typedef struct Ways { float x, y; } Ways;
static Ways s_key_ways[DKR_KEY_SETS], s_pad_ways[PADS];
static int s_wheel;                 /* somebody is at the wheel, in this tick */

static float way_moved(float at, float to)
{
    const float whole = 80 - WAY_DEAD;
    float step;
    if (!s_wheel)
        return to;
    if (to == 0 || at * to < 0) {
        step = whole / WAY_BACK;
        if (fabsf(at) > WAY_DEAD + step)
            return at > 0 ? at - step : at + step;
        at = 0;                     /* (and on to the other side in the same tick) */
    }
    if (to == 0)
        return 0;
    step = whole / WAY_OUT;
    if (fabsf(at) < WAY_DEAD)
        at = to > 0 ? WAY_DEAD : -WAY_DEAD;
    if (fabsf(to - at) <= step)
        return to;
    return at < to ? at + step : at - step;
}

static void stick_from_ways(State *s, Ways *w, int up, int down, int left, int right)
{
    int x = right - left, y = up - down, far = x && y ? 70 : 80;
    w->x = way_moved(w->x, (float)(x * far));
    w->y = way_moved(w->y, (float)(y * far));
    if (w->x != 0 || w->y != 0) {
        s->x = (int)lroundf(w->x);
        s->y = (int)lroundf(w->y);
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
    stick_from_ways(&s, &s_key_ways[set], held[DKR_IN_STICK_UP], held[DKR_IN_STICK_DOWN], held[DKR_IN_STICK_LEFT],
                    held[DKR_IN_STICK_RIGHT]);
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

static State controller(int player, const host_pad *p)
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
            if (s_button[player][in][k] >= 0 && p->buttons >> s_button[player][in][k] & 1)
                held[in] = 1;
        if (held[in])
            s.buttons |= dkr_inputs[in].button;
    }
    stick_from_ways(&s, &s_pad_ways[player], held[DKR_IN_STICK_UP], held[DKR_IN_STICK_DOWN], held[DKR_IN_STICK_LEFT],
                    held[DKR_IN_STICK_RIGHT]);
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

/* ---- the game controllers there are, and those that are only said to be ---------------- */
/* DKR_KEYS="RETRACE:WHAT[:LENGTH],..." is a check of what is done with keys, in a run without a script:
 * at that retrace, for so many (4 when left out), a key of keys.cfg's names is held, or P2.LT, a button
 * of player 2's game controller, who then has one; or AT/X/Y puts the pointer there and CLICK/X/Y presses
 * it, as the menus count */
void videoGetEdges(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom);  /* src/drawing/video.c */

static void window_size(int *w, int *h)
{
    host_window_pixels(w, h);
    if (dkr_config.headless)
        rdr_target_size(*w, *h, w, h);      /* (the picture's, without a window) */
}

typedef struct Said {
    uint32_t from, until;
    int player, code;               /* player -1: a key; -2: the pointer, code 1 when it is pressed */
    int x, y;
    int down;
} Said;
static Said s_said[256];
static int s_saids = -1;
static unsigned s_said_pads, s_said_buttons[PADS];

static void said_read(void)
{
    const char *e = getenv("DKR_KEYS");
    s_saids = 0;
    while (e && !s_script_on && *e && s_saids < (int)(sizeof s_said / sizeof s_said[0])) {
        Said *d = &s_said[s_saids];
        char what[32];
        unsigned from, len = 4;
        int n = (int)strcspn(e, ",");
        if (sscanf(e, "%u:%31[^:,]:%u", &from, what, &len) >= 2) {
            upper(what);
            d->from = from;
            d->until = from + len;
            d->player = -1;
            if (sscanf(what, "AT/%d/%d", &d->x, &d->y) == 2) {
                d->player = -2;
            } else if (sscanf(what, "CLICK/%d/%d", &d->x, &d->y) == 2) {
                d->player = -2;
                d->code = 1;
            } else if (what[0] == 'P' && what[1] >= '1' && what[1] < '1' + PADS && what[2] == '.') {
                d->player = what[1] - '1';
                d->code = name_button(what + 3);
                s_said_pads |= 1u << d->player;
            } else {
                d->code = name_key(what);
            }
            if (d->code >= 0)
                s_saids++;
            else
                fprintf(stderr, "dkr: DKR_KEYS: there is no %s\n", what);
        }
        e += n + (e[n] == ',');
    }
}

static void said_now(void)
{
    uint32_t now = dkr_frame();
    int i;
    if (s_saids < 0)
        said_read();
    for (i = 0; i < s_saids; i++) {
        Said *d = &s_said[i];
        int down = now >= d->from && now < d->until;
        if (down == d->down)
            continue;
        d->down = down;
        if (d->player >= 0) {
            s_said_buttons[d->player] = (s_said_buttons[d->player] & ~(1u << d->code)) | (unsigned)down << d->code;
        } else if (d->player == -1) {
            dkr_input_key(d->code, down);
        } else if (down) {
            int32_t l, t, r, b;
            int w, h;
            videoGetEdges(&l, &t, &r, &b);
            window_size(&w, &h);
            dkr_input_point((float)(d->x - l) * (float)w / (float)(r - l), (float)(d->y - t) * (float)h / (float)(b - t), d->code);
        }
    }
}

static int pad_there(int i) { return (s_said_pads >> i & 1) || host_pad_there(i); }

static int pad_read(int i, host_pad *p)
{
    int got = host_pad_read(i, p);
    p->buttons |= s_said_buttons[i];
    return got || (s_said_pads >> i & 1);
}

/* ---- what the menu asks --------------------------------------------------------------- */
int dkr_menu_asked(void)
{
    int who;
    dkr_os_lock();
    who = s_menu_asked;
    s_menu_asked = 0;
    dkr_os_unlock();
    return s_script_on ? 0 : who;
}

void dkr_menu_open(int on)
{
    dkr_os_lock();
    s_menu_open = on;
    s_menu_over = !on;
    s_menu_asked = 0;
    s_menu_moved = s_menu_click = 0;
    s_wait_in = -1;
    memset(s_menu_key, 0, sizeof s_menu_key);
    dkr_touch_release();
    dkr_os_unlock();
    host_cursor(on);
}

int dkr_menu_is_open(void) { return s_menu_open; }

/* all the controllers' states, under the lock: VIEW asks for the menu, and the wait for a button is
 * over with one that was pressed anew. What is pressed anew goes into fresh */
static void pads_look(host_pad hp[PADS], int got[PADS], unsigned fresh[PADS])
{
    int i, b;
    for (i = 0; i < PADS; i++) {
        unsigned now;
        got[i] = pad_read(i, &hp[i]);
        now = got[i] ? hp[i].buttons & ((1u << DKR_PAD_BUTTONS) - 1) : 0;
        fresh[i] = now & ~s_buttons_now[i];
        s_buttons_now[i] = now;
        if (s_wait_in >= 0) {
            if (fresh[i] >> DKR_PAD_VIEW & 1) {
                s_wait_in = -1;
            } else if (i == s_wait_player) {
                for (b = 0; b < DKR_PAD_BUTTONS && s_wait_in >= 0; b++)
                    if ((now & ~s_wait_buttons) >> b & 1) {
                        bind(s_button[i], s_wait_in, b, -1);
                        s_wait_in = -1;
                    }
                s_wait_buttons &= now;          /* (one that was let go may be pressed again) */
            }
            fresh[i] = 0;
        } else if (!s_menu_open && !s_menu_over && fresh[i] >> DKR_PAD_VIEW & 1) {
            s_menu_asked = i + 1;
        }
    }
}

/* the steps of a way that is held: the first at once, the next after a while, then one after the other */
static int steps(int way, int *held, int *ticks)
{
    enum { FIRST = 18, NEXT = 5 };
    if (way != *held) {
        *held = way;
        *ticks = 0;
        return way;
    }
    if (way && ++*ticks >= FIRST) {
        *ticks = FIRST - NEXT;
        return way;
    }
    return 0;
}

void dkr_menu_read(DkrMenuInput *in)
{
    static int held_x, held_y, ticks_x, ticks_y;
    host_pad hp[PADS];
    int got[PADS], i, x, y, waits;
    int32_t l, t, r, b;
    int w, h;
    unsigned fresh[PADS], all = 0;
    memset(in, 0, sizeof *in);
    dkr_os_lock();
    said_now();
    waits = s_wait_in >= 0;
    pads_look(hp, got, fresh);
    x = s_vk[DKR_KEY_RIGHT] - s_vk[DKR_KEY_LEFT];
    y = s_vk[DKR_KEY_DOWN] - s_vk[DKR_KEY_UP];
    x += !s_vk[DKR_KEY_RIGHT] && s_menu_key[DKR_KEY_RIGHT];     /* (down and up again within the tick) */
    x -= !s_vk[DKR_KEY_LEFT] && s_menu_key[DKR_KEY_LEFT];
    y += !s_vk[DKR_KEY_DOWN] && s_menu_key[DKR_KEY_DOWN];
    y -= !s_vk[DKR_KEY_UP] && s_menu_key[DKR_KEY_UP];
    for (i = 0; i < PADS; i++) {
        if (!got[i])
            continue;
        all |= fresh[i];
        x += (hp[i].x > 0.5f || hp[i].buttons >> DKR_PAD_RIGHT & 1) - (hp[i].x < -0.5f || hp[i].buttons >> DKR_PAD_LEFT & 1);
        y += (hp[i].y > 0.5f || hp[i].buttons >> DKR_PAD_DOWN & 1) - (hp[i].y < -0.5f || hp[i].buttons >> DKR_PAD_UP & 1);
    }
    x = x > 0 ? 1 : x < 0 ? -1 : 0;
    y = y > 0 ? 1 : y < 0 ? -1 : 0;
    in->y = steps(y, &held_y, &ticks_y);
    in->x = steps(x, &held_x, &ticks_x);
    in->choose = s_menu_key[DKR_KEY_RETURN] || s_menu_key[DKR_KEY_SPACE] || (all >> DKR_PAD_A & 1);
    in->back = s_menu_key[DKR_KEY_ESCAPE] || (all & (1u << DKR_PAD_B | 1u << DKR_PAD_MENU | 1u << DKR_PAD_VIEW));
    in->side = ((all >> DKR_PAD_RB & 1) || s_menu_key[DKR_KEY_TAB]) - (int)(all >> DKR_PAD_LB & 1);
    in->pointed = s_menu_moved;
    in->clicked = s_menu_click;
    memset(s_menu_key, 0, sizeof s_menu_key);
    s_menu_moved = s_menu_click = 0;
    window_size(&w, &h);
    videoGetEdges(&l, &t, &r, &b);
    if (w > 0 && h > 0) {
        in->px = (float)l + s_menu_x / (float)w * (float)(r - l);
        in->py = (float)t + s_menu_y / (float)h * (float)(b - t);
    }
    if (waits) {                    /* (what ends the wait does nothing else; a press of the pointer leaves it) */
        if (in->clicked)
            s_wait_in = -1;
        memset(in, 0, sizeof *in);
    }
    dkr_os_unlock();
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
        if (i < 2 || pad_there(i))
            there |= (u8)(1 << i);
    return there;
}

void MachinePadsRead(OSContPad pads[4])
{
    u8 there = MachinePadsPresent();
    host_pad hp[PADS];
    int i, got[PADS], nothing = 0, used = 0, finger = 0;
    unsigned fresh[PADS], held = 0;
    State t = { 0, 0, 0 };
    memset(pads, 0, PADS * sizeof pads[0]);
    if (!s_script_on) {
        dkr_os_lock();
        said_now();
        if (!s_menu_open)               /* (its own reading has what is pressed) */
            pads_look(hp, got, fresh);
        else
            for (i = 0; i < PADS; i++)
                got[i] = pad_read(i, &hp[i]);
        dkr_os_unlock();
        for (i = 0; i < PADS; i++) {
            held |= s_buttons_now[i];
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
        dkr_os_lock();
        if (s_menu_over) {              /* until all that worked the menu is let go */
            for (i = 0, held |= (unsigned)dkr_touch_held(); i < 256 && !held; i++)
                held = s_vk[i];
            s_menu_over = held != 0;
        }
        nothing = s_menu_open || s_menu_over;
        dkr_os_unlock();
        s_wheel = touchDrives();
        if (nothing) {
            memset(s_key_ways, 0, sizeof s_key_ways);
            memset(s_pad_ways, 0, sizeof s_pad_ways);
        }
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
                s = controller(i, &hp[i]);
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

/* the game's letters: capitals, and no others than these */
static void letters(char *s)
{
    for (; *s; s++)
        *s = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s < ' ' || *s > '~' ? ' ' : *s;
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

int dkr_pad_name(int player, char *name, int n)
{
    if (!pad_name(player, host_ticks_ns() / 1000000u, name, n)) {
        if (!(s_said_pads >> player & 1))
            return 0;
        snprintf(name, (size_t)n, "GAME CONTROLLER");
    }
    letters(name);
    return 1;
}

/* player i's line; 0 when there is nothing to say of him */
static int pad_line(int i, uint64_t ms, char *out, size_t n)
{
    char name[64];
    int there = pad_name(i, ms, name, sizeof name);
    if (!there && i > 0)
        return 0;
    snprintf(out, n, "PLAYER %d: %s", i + 1, there ? name : dkr_touch_there() ? "TOUCH" : "KEYBOARD");
    letters(out);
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
