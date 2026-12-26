/* keyboard.h: the keyboard on the lower screen, for names of up to ten letters. */
#ifndef DS_KEYBOARD_H
#define DS_KEYBOARD_H
#include "ds.h"
#include "menuparts.h"

#define KEYBOARD_LETTERS 36
#define KEYBOARD_MOST 10

typedef struct { u16 letter; u16 end; s32 x, y; } KeyboardLetter;   /* the letter and a 0: also a text */
typedef struct { s16 text; s32 x, y; } KeyboardButton;

/* the place of the cursor: the letters in rows of 10, 10, 9 and 7, then the buttons */
enum { KEY_ERASE = 36, KEY_SPACE = 37, KEY_ENTER = 38 };

struct Keyboard : Actor {
    KeyListener keys;                           /* 048 */
    u8 pad58[4];
    KeyRepeat up, down, left, right;            /* 05C */
    u8 pad9C[4];
    Sprite *letterTexts[64];                    /* 0A0: 36 of them in use */
    Sprite *buttonTexts[3];                     /* 1A0 */
    Sprite *textSprite;                         /* 1AC */
    u16 text[12];                               /* 1B0 */
    Sprite *letterPlate;                        /* 1C8 */
    Sprite *buttonPlate;                        /* 1CC */
    u8 done;                                    /* 1D0 */
    u8 closing;                                 /* 1D1 */
    u8 pad1D2[2];
    s32 oldBackground;                          /* 1D4 */
    u8 embedded;                                /* 1D8: in a page with its own background, without plates */
    u8 pad1D9[3];
    s32 font;                                   /* 1DC */
    s32 spare1E0;                               /* 1E0: set with the layout, 22 or 40, never read */
    s32 textY;                                  /* 1E4 */
    s32 cursor;                                 /* 1E8 */
    const KeyboardLetter *letters;              /* 1EC */
    const KeyboardButton *buttons;              /* 1F0 */
};

extern "C" {
void keyboardSetText(Keyboard *self, const u16 *text);
u16 *keyboardGetText(Keyboard *self);
void keyboardSetLayout(Keyboard *self, s32 font, s32 spare, s32 textY, const KeyboardLetter *letters,
                       const KeyboardButton *buttons);
void keyboardEnter(Keyboard *self);
}

#endif
