/* hovercraftview.h: the hovercraft's own part of the racer: how it turns, hops and sounds. Include it inside extern "C",
   after ds.h and nitro.h. */
#ifndef DS_HOVERCRAFTVIEW_H
#define DS_HOVERCRAFTVIEW_H
#include "racerbase.h"

typedef struct { u8 pad00[0xC]; } FanSprite;

/* a driver's numbers as the hovercraft reads them */
typedef struct {
    fx32 weight;
    u8 pad04[0x20];
    fx32 topSpeed;                              /* 24 */
    fx32 turnStep;                              /* 28 */
    fx32 turnMost;                              /* 2C */
    fx32 power;                                 /* 30 */
} HovercraftStats;

/* what the parts add, as a share of them */
typedef struct { s16 f00, topSpeed, f04, f06, power, f0A, f0C, f0E, turnMost, turnStep; } HovercraftParts;

struct Hovercraft : Racer {
    virtual s32 getWheelBone(s32 wheel);        /* +FC */
    virtual void hop();                         /* +100 */
    u8 pad8AC[4];
    FanSprite fan;                              /* 8B0: the propeller's picture */
    fx32 turnSpeed;                             /* 8BC: of the heading, in a frame */
    fx32 rudder;                                /* 8C0: how far the driver steers */
    fx32 unused8C4;                             /* only set to 0 */
    fx32 fanTurn;                               /* 8C8: the fan's angle, it swings with the steering */
    fx32 unused8CC;                             /* only set to 0 */
    fx32 flatSpeed;                             /* 8D0 */
    fx32 hopHeading;                            /* 8D4: where it looked when it hopped */
    s16 hopTime;                                /* 8D8 */
    s16 fanFrame;                               /* 8DA: 0 to 3 */
    s32 fanSound;                               /* 8DC */
    s32 motorSound;                             /* 8E0: only the player's own */
    s32 fanPitch;                               /* 8E4 */
    s32 motorPitch;                             /* 8E8 */
    u8 hitWall;                                 /* 8EC: its fan slows down for it */
    u8 hopReleased;                             /* 8ED */
    u8 pad8EE[2];
    fx32 topSpeed;                              /* 8F0 */
    fx32 power;                                 /* 8F4: on land */
    fx32 waterPower;                            /* 8F8 */
    fx32 turnMost;                              /* 8FC */
    fx32 turnStep;                              /* 900 */
};

#define HOVER_FIELD(self, type, at) (*(type *) ((u8 *) (self) + (at)))
typedef struct { u8 pad000[0x5CC]; Vec pos[4]; } HoverWheels;          /* where the corners hang */
#define HOVER_WHEEL_POS(self, i) (&((HoverWheels *) (self))->pos[i])
#define HOVER_PATH_SPEED(self) HOVER_FIELD((self)->pathNode, u8, 0x1C)          /* 16 is the full one */

#endif
