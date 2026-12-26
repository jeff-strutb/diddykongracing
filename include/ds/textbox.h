/* textbox.h: a window with a text that is written letter by letter and turned page by page. */
#ifndef DS_TEXTBOX_H
#define DS_TEXTBOX_H
#include "menuparts.h"

struct TextBox : Actor {
    SpriteGroup sprites;                        /* 48 */
    KeyListener keys;                           /* 54 */
    u8 pad64[4];
    KeyRepeat up;                               /* 68 */
    KeyRepeat down;                             /* 78 */
    s32 left, top, right, bottom;               /* 88: the window in points */
    void *window;                               /* 98: what draws the window */
    Sprite *text;                               /* 9C */
    s32 screen;                                 /* A0: 1 the lower one */
    u16 insert[6];                              /* A4: what is put into the text */
    u8 style;                                   /* B0 */
    u8 unusedB1;                                /* B1: only set to 0 */
    u8 letterDelay;                             /* B2 */
    u8 wait;                                    /* B3: frames until the next text begins */
    u8 closed;                                  /* B4 */
    u8 quick;                                   /* B5: the text is there at once */
    u8 busy;                                    /* B6: letters are still coming */
    bool everySecond;                           /* B7: a sound for every second letter only */
    bool second;                                /* B8 */
    u8 frozen;                                  /* B9 */
    u8 hasInsert;                               /* BA */
    u8 unusedBB;                                /* BB: only set to 0 */
    u8 locked;                                  /* BC: no key turns the page */
    u8 stays;                                   /* BD: open after the last page */
    u8 wasUnlocked;                             /* BE */
    u8 shown;                                   /* BF */
    u8 centreX;                                 /* C0 */
    u8 centreY;                                 /* C1 */
    u8 page;                                    /* C2 */
    u8 pageCount;                               /* C3 */
    u16 (*pages)[2];                            /* C4: first and last letter of each */
    s16 message;                                /* C8 */
    u8 hadText;                                 /* CA */
    u8 fCB;

    void textBoxStateOpening();
    void textBoxStateShowing();
    void textBoxStateClosing();
    void textBoxStateClosed();
};

typedef struct { u8 on; u8 pad01[3]; Sprite *sprite; } Choice;

struct ChoiceBox : TextBox {
    u16 choiceCount;                            /* CC */
    u8 padCE[2];
    Choice choices[1];                          /* D0 */
};

#endif
