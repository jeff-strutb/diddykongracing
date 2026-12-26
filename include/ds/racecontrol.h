/* racecontrol.h: the racers of the boss races and of the races driven with the pen, and what steers them. Such a racer
   does not read the buttons itself: it asks a control object, which watches the touch screen, where to go. */
#ifndef DS_RACECONTROL_H
#define DS_RACECONTROL_H
#include "ds.h"
#include "nitro.h"

typedef struct RaceControl RaceControl;
typedef struct Racer Racer;

/* what a line drawn on the map, or the wheel on the touch screen, asks for */
#define STEER_LINE 1
#define STEER_UP 8
#define STEER_RIGHT 0x10
#define STEER_DOWN 0x20
#define STEER_LEFT 0x40
#define STEER_HARD 0x80

#define KIND_PEN_CAR 0xFD
#define KIND_PEN_HOVER 0xFE
#define KIND_PEN_PLANE 0xFF
#define KIND_CONTROL_CAR 0x152                  /* the pen control with a tyre, then with a propeller */
#define KIND_CONTROL_HOVER 0x153
#define KIND_BOSS_SHOT 0x156                    /* can be flicked away */
#define KIND_BOSS_SHOT_2 0x157                  /* can be tapped away */
#define KIND_BOSS_BUBBLE 0x15A

/* anything on the course, as one who touches it on the map sees it */
struct MapObject {
    virtual void start(); virtual void update(); virtual void destroy(); virtual void free();
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C();
    virtual void v30(); virtual void v34(); virtual void v38();
    virtual void take(u32 player);              /* +3C */
    u8 pad04[8];
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    void *setup;                                /* 14 */
    s32 state[2];                               /* 18 */
    Vec pos;                                    /* 20 */
};

typedef void (RaceControl::*ControlState)();

struct RaceControl {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C */
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    virtual BOOL wantsBrake();                  /* +20 */
    virtual BOOL wantsGo();                     /* +24 */
    virtual void getLine(Vec *from, Vec *to, u32 *steer);       /* +28 */
    virtual fx32 getPitch();                    /* +2C */
    virtual MapObject *takeTapped();            /* +30: what was tapped on the map since the last time */
    virtual MapObject *takeDoubleTapped();      /* +34 */
    virtual MapObject *takeFlicked(s32 *length, fx32 *angle);   /* +38 */
    virtual void jam();                         /* +3C: no lines for a while */
    virtual void show();                        /* +40 */
    virtual void showHorn();                    /* +44 */
    virtual void hide();                        /* +48 */
    virtual void stop();                        /* +4C */
    virtual void setSide(s32 side);             /* +50 */
    u8 pad04[8];
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    void *setup;                                /* 14 */
    ControlState state;                         /* 18 */
    Vec pos, scale, rot;                        /* 20, 2C, 38 */
    u8 flags, pad45[2];                         /* 44 */
    u8 stopped;                                 /* 47 */
};                                              /* 48 */

/* a picture on one of the screens; which image and what it does is the library's */
struct ScreenSprite {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10 */
    u8 pad04[8];
    u16 palette;                                /* 0C */
    u8 pad0E[0x22];
    fx32 x, y;                                  /* 30 */
};
typedef struct { void *head, *tail; s32 count; } ScreenSprites;                         /* C */

/* the line drawn on the map: a ring of points that fade */
#define TRAIL_POINTS 80
enum { TRAIL_MIDDLE, TRAIL_FIRST, TRAIL_LAST };
typedef struct {
    s16 x, y;                                   /* on the whole map */
    u8 kind;                                    /* 4: TRAIL_ */
    u8 image;                                   /* 5 */
    s8 life;                                    /* 6 */
    u8 counts;                                  /* 7: 0 when its line was used already */
} TrailPoint;                                   /* 8 */

struct PenControl : RaceControl {
    s32 side;                                   /* 048 */
    s32 hasWheel;                               /* 04C */
    s32 potIsRed;                               /* 050 */
    s32 cleared;                                /* 054: set to 0 at the start; nothing reads it */
    s32 wheelPalette;                           /* 058 */
    s32 wheelFile;                              /* 05C: a file that goes with the wheel; nothing reads it */
    ScreenSprite *pot;                          /* 060: of ink */
    ScreenSprite *inkBar;                       /* 064 */
    ScreenSprite *wheel;                        /* 068: a tyre or a propeller, to be rubbed */
    ScreenSprite *spark;                        /* 06C: flies off the wheel when it is held */
    ScreenSprite *trailImages[8];               /* 070 */
    ScreenSprites sprites;                      /* 090 */
    ScreenSprites trailSprites;                 /* 09C */
    s32 tail, head;                             /* 0A8, 0AC */
    TrailPoint points[TRAIL_POINTS];            /* 0B0 */
    s16 lastX, lastY;                           /* 330: where the line has come to */
    u8 pad334[4];
    s32 ink;                                    /* 338 */
    u32 waitTime;                               /* 33C */
    s32 rubX, rubY;                             /* 340 */
    s32 rubWay;                                 /* 348: -1 goes, 1 does not */
    u32 holdTime;                               /* 34C */
    s32 sparkFromX, sparkFromY;                 /* 350 */
    s32 sparkToX, sparkToY;                     /* 358 */
    fx32 sparkPart;                             /* 360 */
    u32 tapTime;                                /* 364 */
    s32 tapX, tapY;                             /* 368 */
    s32 flickLength;                            /* 370: times itself */
    fx32 flickAngle;                            /* 374 */
    u32 flickTime;                              /* 378 */
    s32 jamTime;                                /* 37C */
    u32 idleTime;                               /* 380 */
    s32 wheelX;                                 /* 384 */
    s32 startMapX, startMapY;                   /* 388 */
    u8 isNew;                                   /* 390 */
    u8 shown;                                   /* 391 */
    u8 brake;                                   /* 392 */
    u8 go;                                      /* 393 */
    u8 lineReady;                               /* 394 */
    u8 jammed;                                  /* 395 */
    u8 drawing;                                 /* 396 */
    u8 wheelOn;                                 /* 397 */
    u32 steer;                                  /* 398 */
    Vec lineFrom, lineTo;                       /* 39C, 3A8 */
    MapObject *touched;                         /* 3B4 */
    MapObject *tapped;                          /* 3B8 */
    MapObject *doubleTapped;                    /* 3BC */
    MapObject *flicked;                         /* 3C0 */
    s32 penSound;                               /* 3C4 */
    s32 brakeSound;                             /* 3C8 */
    s32 goState;                                /* 3CC: 0 not gone yet, 1 going, 2 rolling out */
    s32 wheelWait;                              /* 3D0: frames until the wheel may leave the screen */
};                                              /* 3D4 */

struct WheelControl : RaceControl {
    u8 pad48[4];
    ScreenSprite *wheel;                        /* 4C */
    ScreenSprite *horn;                         /* 50: the wheel with its middle pressed */
    ScreenSprites sprites;                      /* 54 */
    s32 frame;                                  /* 60: how far it is pushed or pulled */
    s32 penX, penY;                             /* 64 */
    u32 steer;                                  /* 6C */
    s32 cleared[2];                             /* 70: set to 0 at the start; nothing reads them */
    s16 turn;                                   /* 78 */
    fx32 pitch;                                 /* 7C: 0 to 1 */
    fx32 roll;                                  /* 80 */
    u8 view[0x1C];                              /* 84 */
    s32 hornTime;                               /* A0 */
    u8 hornPressed;                             /* A4 */
    u8 hornShown;                               /* A5 */
};                                              /* A8 */

struct NoControl : RaceControl {
    u8 pad48[4];
    s32 tapTime;                                /* 4C: starts at 15 like that of PenControl */
    u8 pad50[0x2C];
    MapObject *tapped;                          /* 7C: stands before the two others as in PenControl */
    MapObject *doubleTapped;                    /* 80 */
    MapObject *flicked;                         /* 84 */
};                                              /* 88 */

typedef struct { u8 accel, brake, hop, useItem, upgradeItem, dropItem, f6, left, right, up, down, fB; } RacerButtons;
typedef struct { s16 key[8]; s16 dropItem; } ButtonMap;
typedef struct {
    u8 pad00[8];
    u16 pressed, held;                          /* 08, 0A */
    u8 pad0C[0x10];
    u8 upsideDown;                              /* 1C: up and down change places */
    u8 pad1D[3];
} RacerPad;                                     /* 20 */
typedef struct { void *next; Vec pos; s32 way; fx32 size; s32 choice; } RacerPathNode;            /* 1C */

/* how a racer that follows lines stands to them */
enum { LINE_FOLLOW, LINE_LOST, LINE_WAIT, LINE_NONE };

struct Racer {
    virtual void start(); virtual void update(); virtual void destroy(); virtual void free();
    virtual void v10();
    virtual void handleHit(void *hit);          /* +14 */
    virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24(); virtual void v28();
    virtual void draw(void *view);              /* +2C */
    virtual void v30();
    virtual void steerTo(Vec *to);              /* +34 */
    virtual void v38(); virtual void v3C();
    virtual void setTopSpeed(fx32 speed);       /* +40 */
    virtual void standStill();                  /* +44 */
    virtual void v48(); virtual void v4C(); virtual void v50(); virtual void v54(); virtual void v58();
    virtual void setState(s32 state);           /* +5C */
    virtual void spinOut(s32 amount);           /* +60 */
    u8 pad04[8];
    s32 kind;                                   /* 00C */
    s32 player;                                 /* 010 */
    void *setup;                                /* 014 */
    u8 pad018[8];
    Vec pos;                                    /* 020 */
    Vec scale;                                  /* 02C */
    Vec rot;                                    /* 038 */
    u8 pad044[0x46];
    u16 courseNode;                             /* 08A: the point of the course behind it */
    u8 pad08C[0x35];
    u8 inChute;                                 /* 0C1 */
    u8 pad0C2[0x2E];
    fx32 forwardSpeed;                          /* 0F0 */
    fx32 speed;                                 /* 0F4 */
    u8 pad0F8[0x60];
    Vec velocity;                               /* 158 */
    fx32 heading;                               /* 164: 0x100000 to a turn */
    u8 pad168[0xC];
    RacerButtons buttons;                       /* 174 */
    s32 driveState;                             /* 180: 1 at the start, 2 at the end, 3 in the race */
    ButtonMap *buttonMap;                       /* 184 */
    RacerPad pad;                               /* 188 */
    u8 pad1A8[0x34];
    RacerPathNode *pathNode;                    /* 1DC */
    u8 pad1E0[0xA4];
    u32 hits;                                   /* 284 */
    s32 hurtWait;                               /* 288 */
    void *hitBy;                                /* 28C */
    u8 pad290[0x2F0];
    s8 wheelsOnGround;                          /* 580 */
    u8 pad581[0x27B];
    s32 item;                                   /* 7FC */
    u8 pad800[0x40];
    s32 bubbleTime;                             /* 840: caught in a bubble */
    u8 pad844[0x3C];
    RaceControl *control;                       /* 880: NULL when it reads the buttons */
    s32 lineState;                              /* 884: LINE_ */
};                                              /* 888 */

struct PenCar : Racer {
    u8 pad888[0x7A8];
    fx32 topSpeed;                              /* 1030 */
    u8 pad1034[0x2C];
    u32 goTime;                                 /* 1060: frames since it was told to go */
    u32 waitTime;                               /* 1064 */
    Vec lineEnd;                                /* 1068: the end of the last line it was given */
    Vec target;                                 /* 1074: far beyond that, in the line's direction */
};                                              /* 1080 */

struct PenHover : Racer {
    u8 pad888[0x48];
    fx32 hoverSpeed;                            /* 8D0 */
    u8 pad8D4[0x30];
    Vec lineEnd;                                /* 904 */
    Vec target;                                 /* 910 */
    s32 usesKeys;                               /* 91C: reads the cross and the buttons although it has a control */
    u8 pad920[4];
    u32 goTime;                                 /* 924 */
    u32 waitTime;                               /* 928 */
};                                              /* 92C */

struct PenPlane : Racer {
    u8 pad888[0x3FC];
    fx32 push;                                  /* C84: the speed the engine gives */
    u8 padC88[0xC8];
    s32 stunTime;                               /* D50 */
    Vec landAt;                                 /* D54 */
    RacerPathNode landNode;                     /* D60 */
    u8 padD7C[4];
    s32 landTime;                               /* D80 */
    u8 landed;                                  /* D84 */
};                                              /* D88 */

#endif
