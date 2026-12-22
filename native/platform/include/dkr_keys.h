/* dkr_keys.h: which keys and game controller buttons are the console pad's (os/si.c).
 *
 * An input is one of the console pad's buttons or one of its stick's four ways. Player 1
 * has a set of keys, player 2 another while no second game controller is there; the
 * buttons are the same for every game controller. Each has up to two keys and two
 * buttons. They are kept in the save folder, in keys.cfg, which is written with these
 * defaults when it is missing; a line that is left out keeps its default. */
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
    const char *name;           /* as keys.cfg and the scripts call it */
    uint16_t button;            /* the console pad's; 0 for the stick's ways */
    uint8_t key[2][2];          /* player 1's keys, player 2's */
    int8_t pad[2];              /* the game controllers' buttons, -1 none */
} DkrInput;
extern const DkrInput dkr_inputs[DKR_INPUTS];

/* Keys and Pad, the options' screen for them (src/menus/keysandpad.c); set: 0 player 1's keys,
 * 1 player 2's. What it changes is written to keys.cfg at once */
/* an input's keys ("RETURN, ESCAPE") and buttons ("LT, RT") as keys.cfg names them, "NONE" for none */
void dkr_keys_labels(int set, int in, char *keys, int nkeys, char *pad, int npad);
void dkr_keys_reset(void);                  /* the defaults, for both players and the buttons */
/* wait for the next key or button that is pressed: it becomes the input's only one; another input
 * of the set that had only that one gets this input's old one for it (ESCAPE: all stays as it was). While it waits, and until what ended
 * it is let go, the game sees nothing pressed */
void dkr_keys_capture(int set, int in);
int  dkr_keys_capturing(void);              /* the input waited for, -1 none */
void dkr_keys_leave(void);                  /* a touch while it waits: all stays as it was (under the input's lock) */

/* Whose game controller is whose (src/menus/padnames.c): for three seconds after one came or went
 * the lines that say it, "PLAYER 1: XBOX WIRELESS CONTROLLER"; gives how many, 0 at any other time.
 * Those there at the start are not news: the systems name them over the first moments */
#define DKR_PADS 4
#define DKR_PAD_LINE 48
int  dkr_pads_news(char lines[DKR_PADS][DKR_PAD_LINE]);

#endif
