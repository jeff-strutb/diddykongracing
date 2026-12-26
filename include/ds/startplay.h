/* startplay.h: the play with stylus or microphone before the start lights, whose power gives the boost at the start. */
#ifndef DS_STARTPLAY_H
#define DS_STARTPLAY_H
#include "ds.h"

typedef struct StartSprite {
    virtual void vanish(); virtual void del(); virtual void measure(s32 *x, s32 *y, s32 *width, s32 *height);
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10 */
    u8 pad04[0x1B];
    u8 order;                                   /* 1F: in its list */
    u8 pad20[0x10];
    fx32 x, y;                                  /* 30, 34 */
} StartSprite;

typedef struct { void *head, *tail; s16 count; } StartSpriteList;

typedef struct { void *prev, *next; u16 pressed; u16 held; u16 order; u16 mask; } StartButtons;

#define START_LAMPS 18

struct StartPlay {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy(); virtual void del();                                                 /* +08: the six of every object */
    virtual void moved(); virtual void hit(); virtual void trigger(); virtual void receive(void *message);
    virtual void updateMessage();               /* +20 */
    virtual void updateLamps();                 /* +24 */
    virtual void hide();                        /* +28 */
    u8 pad04[0x44];
    StartSpriteList sprites;                    /* 48 */
    StartSprite *lamps[START_LAMPS];            /* 54: the bar that shows the power */
    u8 icons[0x1C];                             /* 9C */
    s32 power;                                  /* B8 */
    StartSprite *message;                       /* BC */
    u16 messageTime;                            /* C0 */
    s16 messageText;                            /* C2 */
    StartButtons buttons;                       /* C4 */
    u8 padD4[4];
    u8 running;                                 /* D8 */
    u8 messageHidden;                           /* D9 */
    s32 sound;                                  /* DC: the engine */
    s32 pitch;                                  /* E0 */
};

/* the car: its wheel is spun by strokes down the screen */
struct StartPlayCar : StartPlay {
    StartSprite *tyre, *rim;                    /* E4, E8 */
    StartSprite *arrows[2];                     /* EC */
    u8 stroking;                                /* F4 */
    s32 strokeFrom, strokeTo;                   /* F8, FC */
};

/* the plane: its propeller is spun by circles */
struct StartPlayPlane : StartPlay {
    StartSprite *propeller;                     /* E4 */
    StartSprite *arrows[2];                     /* E8 */
    s32 quarter;                                /* F0: where the stylus is, -1 not down */
    s32 quarterTime;                            /* F4 */
};

/* the hovercraft: its fan is blown at */
struct StartPlayHover : StartPlay {
    StartSprite *fan;                           /* E4 */
    u32 pitchHeard;                             /* E8: the middle of the sound's spectrum a frame ago */
};

#endif
