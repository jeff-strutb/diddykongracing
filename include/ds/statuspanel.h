/* statuspanel.h: what the player has won in the adventure: balloons, coins, amulets, keys and trophies. */
#ifndef DS_STATUSPANEL_H
#define DS_STATUSPANEL_H
#include "ds.h"
#include "menuparts.h"

typedef struct {
    SpriteGroup *sprites;                       /* 00 */
    s32 screen;                                 /* 04 */
    Sprite *balloon;                            /* 08 */
    Sprite *balloonText;                        /* 0C */
    Sprite *coin;                               /* 10 */
    Sprite *coinText;                           /* 14 */
    Sprite *rightPieces[4];                     /* 18: of an amulet */
    Sprite *leftPieces[4];                      /* 28: and of the other */
    Sprite *keys[4];                            /* 38 */
    Sprite *worlds[4];                          /* 48 */
    Sprite *trophies[4];                        /* 58 */
    s32 clearedWords[6];                        /* 68: these four are only set when the panel is made */
    u8 pad80[4];
    u16 clearedFirst, clearedSecond;            /* 84 */
    u8 setFlag;                                 /* 88 */
    u8 pad89[3];
} StatusPanel;                                  /* 8C */

extern "C" {
StatusPanel *statusPanelInit(StatusPanel *self, SpriteGroup *sprites, s32 screen);
StatusPanel *statusPanelDestroy(StatusPanel *self);
void statusPanelSetCoins(StatusPanel *self, s32 coins);
}

#endif
