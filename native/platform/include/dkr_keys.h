/* dkr_keys.h: which keys and game controller buttons do what (os/si.c), and the controls of the menu
 * that changes them (src/menus/pausescreen.c).
 *
 * An input is one of the console pad's buttons or one of its stick's four ways. Each of the four
 * players has a set of buttons, for his own game controller; players 1 and 2 have a set of keys as
 * well, player 2's while no second game controller is there. An input has up to two keys and two
 * buttons. They are kept in the save folder, in keys.cfg, which is written with the defaults when it
 * is missing; a line that is left out keeps its default. */
#ifndef DKR_KEYS_H
#define DKR_KEYS_H
#include <stdint.h>

enum {
    DKR_IN_A, DKR_IN_B, DKR_IN_Z, DKR_IN_START, DKR_IN_L, DKR_IN_R,
    DKR_IN_C_UP, DKR_IN_C_DOWN, DKR_IN_C_LEFT, DKR_IN_C_RIGHT,
    DKR_IN_UP, DKR_IN_DOWN, DKR_IN_LEFT, DKR_IN_RIGHT,                  /* the cross */
    DKR_IN_STICK_UP, DKR_IN_STICK_DOWN, DKR_IN_STICK_LEFT, DKR_IN_STICK_RIGHT,
    DKR_INPUTS
};

/* the game controllers' buttons, host_pad's numbering */
enum {
    DKR_PAD_A, DKR_PAD_B, DKR_PAD_X, DKR_PAD_Y, DKR_PAD_LB, DKR_PAD_RB, DKR_PAD_VIEW, DKR_PAD_MENU,
    DKR_PAD_L3, DKR_PAD_R3, DKR_PAD_LT, DKR_PAD_RT, DKR_PAD_UP, DKR_PAD_RIGHT, DKR_PAD_DOWN, DKR_PAD_LEFT,
    DKR_PAD_BUTTONS
};

/* keys that are not a letter or a digit (those are their own character), Win32's
 * virtual keys, which is what the hosts' key events carry; 0 is none */
enum {
    DKR_KEY_BACKSPACE = 0x08, DKR_KEY_TAB = 0x09, DKR_KEY_RETURN = 0x0D, DKR_KEY_SHIFT = 0x10, DKR_KEY_CTRL = 0x11,
    DKR_KEY_ALT = 0x12, DKR_KEY_ESCAPE = 0x1B, DKR_KEY_SPACE = 0x20, DKR_KEY_PAGEUP = 0x21, DKR_KEY_PAGEDOWN = 0x22,
    DKR_KEY_END = 0x23, DKR_KEY_HOME = 0x24, DKR_KEY_LEFT = 0x25, DKR_KEY_UP = 0x26, DKR_KEY_RIGHT = 0x27,
    DKR_KEY_DOWN = 0x28, DKR_KEY_INSERT = 0x2D, DKR_KEY_DELETE = 0x2E, DKR_KEY_NUM0 = 0x60,
    DKR_KEY_NUMTIMES = 0x6A, DKR_KEY_NUMPLUS = 0x6B, DKR_KEY_NUMMINUS = 0x6D, DKR_KEY_NUMPOINT = 0x6E,
    DKR_KEY_NUMSLASH = 0x6F, DKR_KEY_F1 = 0x70, DKR_KEY_SEMICOLON = 0xBA, DKR_KEY_EQUALS = 0xBB, DKR_KEY_COMMA = 0xBC,
    DKR_KEY_MINUS = 0xBD, DKR_KEY_POINT = 0xBE, DKR_KEY_SLASH = 0xBF, DKR_KEY_GRAVE = 0xC0, DKR_KEY_LBRACKET = 0xDB,
    DKR_KEY_BACKSLASH = 0xDC, DKR_KEY_RBRACKET = 0xDD, DKR_KEY_QUOTE = 0xDE
};
#define DKR_NUM(n) (DKR_KEY_NUM0 + (n))

typedef struct DkrInput {
    const char *name;           /* as the scripts call it, and an older keys.cfg */
    const char *does;           /* what it does in the game, as keys.cfg calls it; NULL: nothing, it has no key */
    uint16_t button;            /* the console pad's; 0 for the stick's ways */
    uint8_t key[2][2];          /* player 1's keys, player 2's */
    int8_t pad[2];              /* the game controllers' buttons, -1 none */
} DkrInput;
extern const DkrInput dkr_inputs[DKR_INPUTS];

#define DKR_PADS 4
#define DKR_KEY_SETS 2          /* the players who have keys: the first two */

/* What the menu shows and changes; players count from 0. A change is written to keys.cfg at once */
/* an input's keys ("C, SHIFT") and buttons ("LT, LB") as keys.cfg names them, "" for none */
void dkr_keys_labels(int player, int in, char *keys, int nkeys, char *pad, int npad);
void dkr_keys_reset(int player);            /* a player's defaults */
/* wait for the next key, or button of the player's own controller, that is pressed: it becomes the
 * input's only one; another input of his that had only that one gets this input's old one for it.
 * What was held already as it begins is not taken before it was let go. Escape, or VIEW on a
 * controller, leaves all as it was; F11 and F12 are not taken */
void dkr_keys_capture(int player, int in);
int  dkr_keys_capturing(void);              /* the input waited for, -1 none */
void dkr_keys_leave(void);                  /* all stays as it was (under the input's lock) */

/* ---- the menu's own controls ------------------------------------------------------------------ */
/* The menu is worked with keys and buttons that are always the same, so that no change can lead to
 * where it cannot be worked any more: the arrows, RETURN, TAB and ESCAPE; a controller's cross or left
 * stick, A, B, LB and RB, MENU and VIEW; and the pointer or a finger. ESCAPE and VIEW are the menu's alone */
typedef struct DkrMenuInput {
    int x, y;                   /* a step: 1 right, 1 down; repeated while it is held */
    int choose, back;           /* RETURN, SPACE or A; ESCAPE, B, MENU or VIEW */
    int side;                   /* TAB, LB, RB: the player before or after, -1 or 1 */
    int pointed, clicked;       /* the pointer has moved, or was pressed: */
    float px, py;               /* where, as the menus count */
} DkrMenuInput;
int  dkr_menu_asked(void);                  /* ESCAPE or VIEW was pressed since the last call: whose, from 1; 0: no */
void dkr_menu_open(int on);                 /* it is there, and the game sees nothing pressed until all is let go again */
int  dkr_menu_is_open(void);
void dkr_menu_read(DkrMenuInput *in);       /* once a tick while it is open; reads the controllers too */
int  dkr_pad_name(int player, char *name, int n);   /* his game controller's name; 0 when he has none */

/* ---- the picture (os/settings.c) ------------------------------------------------------------- */
/* Optional CRT controls. The host publishes a snapshot and handles edits on its UI thread. */
enum { CRT_ENABLED, CRT_CURVE, CRT_LINES, CRT_MASK, CRT_VIGNETTE, CRT_RESET, CRT_BACK, CRT_ROWS };
typedef void (*CrtEdit)(int row, int delta);
void dkr_crt_publish(CrtEdit edit, int enabled, const int levels[4]);
int dkr_crt_value(int row);  /* -1 when unavailable */
void dkr_crt_edit(int row, int delta);

/* kept in the save folder, in display.cfg */
int  dkr_full_screen(void);                 /* 1 full screen, 0 a window, -1: there is no choice here */
void dkr_set_full_screen(int on);
int  dkr_fps_shown(void);                   /* the counter is wanted */
void dkr_set_fps_shown(int on);
int  dkr_karts_original(void);              /* the vehicles as the N64 cartridge has them, without the DS game's bodywork */
void dkr_set_karts_original(int on);        /* (seen in the next list that is handed over, the paused one too) */
int  dkr_fps(void);                         /* pictures the last second showed; -1: not known yet */

/* Whose game controller is whose (src/menus/padnames.c): for three seconds after one came or went
 * the lines that say it, "PLAYER 1: XBOX WIRELESS CONTROLLER"; gives how many, 0 at any other time.
 * Those there at the start are not news: the systems name them over the first moments */
#define DKR_PAD_LINE 48
int  dkr_pads_news(char lines[DKR_PADS][DKR_PAD_LINE]);

#endif
