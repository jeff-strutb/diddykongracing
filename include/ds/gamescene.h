/* gamescene.h: what is common to all scenes of the game: menu, race, story. One runs at a time (gScene). */
#ifndef DS_GAMESCENE_H
#define DS_GAMESCENE_H
#include "ds.h"

typedef struct GameScene GameScene;
struct GameScene {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void start();                       /* +08 */
    virtual void update();                      /* +0C */
    virtual void end();                         /* +10 */
    virtual void onVBlank();                    /* +14 */
    virtual void onVCount();                    /* +18 */
    virtual void onHBlank();                    /* +1C */
    s32 wiping;                                 /* 04: the wipe across the screen runs */
    s16 wipeWay;                                /* 08 */
    u8 pad0A[2];
    fx32 wipe;                                  /* 0C: 0 to 1 */
    s32 frame;                                  /* 10: its lowest bit says which picture the wipe shows */
    u8 pad14[2];
    s16 fadeTo[2];                              /* 16: for the main and the other screen: -1 black, 1 white, 0 all to see */
    s16 fade[2];                                /* 1A */
    s16 fadeStep;                               /* 1E */
    u8 fadeAll[2];                              /* 20: the sprites fade as well */
    u8 pad22[2];
    s32 noneAtStart;                            /* 24: set to -1 when the scene is made */
};                                              /* 28 */

#endif
