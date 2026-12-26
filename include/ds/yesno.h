/* yesno.h: a question with the answers yes and no. */
#ifndef DS_YESNO_H
#define DS_YESNO_H
#include "menuparts.h"

enum { YESNO_GONE, YESNO_OPEN, YESNO_OPENING, YESNO_CLOSING };

typedef struct YesNo {
    KeyListener keys;                           /* 00 */
    u8 pad10[4];
    Sprite *picture;                            /* 14 */
    Sprite *question;                           /* 18 */
    Sprite *yes;                                /* 1C */
    Sprite *no;                                 /* 20 */
    s32 state;                                  /* 24 */
    s32 nextState;                              /* 28 */
    s32 answer;                                 /* 2C: 1 yes, 2 no */
    s32 isText;                                 /* 30: a question in words, not the picture */
    fx32 away;                                  /* 34: 1 when all of it is off the screen */
    s32 questionY;                              /* 38 */
    fx32 questionWay;                           /* 3C */
    s32 answerY;                                /* 40 */
    fx32 answerWay;                             /* 44 */
    u8 closing;                                 /* 48 */
    u8 single;                                  /* 49: only one answer, OK */
    u8 pad4A[2];
} YesNo;

#endif
