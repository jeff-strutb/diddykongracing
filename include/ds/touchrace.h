/* touchrace.h: the balloon touch challenge: the carpet flies along a rail through a track, the player pops
   balloons with the pen and drags coins to a purse. */
#ifndef DS_TOUCHRACE_H
#define DS_TOUCHRACE_H
#include "hub.h"

#define TOUCH_BALLOONS 50               /* what one must pop for the best medal */
#define KIND_TOUCH_BALLOON 0x56
#define KIND_TOUCH_COIN 0x58
#define KIND_CARPET 0x104
#define KIND_PURSE 0x105
#define PANEL_COINS 0x1D
#define FLAG_TOUCH_EXPLAINED 0x20000    /* in the progress: the text has been shown */

struct TouchRace;

/* what the program knows of one of these tracks */
typedef struct {
    s32 level;                          /* 00 */
    const char *name;                   /* 04: file name of the level */
    s16 music;                          /* 08 */
    u8 pad0A[2];
    s16 model;                          /* 0C */
    s16 sky;                            /* 0E: number of a file, 0 none */
    s16 places;                         /* 10: the placement file */
    u8 pad12[2];
    void *fog;                          /* 14 */
    u16 silver;                         /* 18: balloons for the silver medal */
    u16 gold;                           /* 1A: and for the gold one */
    s16 jingle;                         /* 1C: music for the result */
    s16 resultMusic;                    /* 1E: and what follows it */
} TouchLevel;                           /* 20 */

/* a camera that follows a path */
struct TouchCamera {
    virtual void f00();
    virtual void update();              /* +04 */
    virtual void f08();
    virtual void free();                /* +0C */
    u8 pad04[0xC];
    Vec pos;                            /* 10 */
    Vec look;                           /* 1C */
    u8 pad28[0xC];
    Mtx43 mtx;                          /* 34 */
    u8 pad64[0x60];
    fx32 way;                           /* C4: how far along the path */
    fx32 speed;                         /* C8 */
    Mtx43 rail;                         /* CC */
};                                      /* FC */

typedef void (HubCamera::*TouchBlend)();
typedef struct {
    TouchCamera *current;               /* 00 */
    u8 pad04[0x10];
    Vec look;                           /* 14 */
    u8 pad20[8];
    Vec pos;                            /* 28 */
    u8 pad34[0x28];
    TouchBlend blend;                   /* 5C: how it goes from one camera to the next */
} TouchCameras;                         /* 64 */

struct TouchSprite : HubSprite {
    u8 pad04[0x2C];
    fx32 x, y;                          /* 30 */
};

/* what the pen can meet: a thing says what it is, and a zone answers when it is asked for that */
typedef struct {
    s32 type;                           /* 00 */
    s32 kind;                           /* 04: of the object */
    s32 id;                             /* 08 */
} ZoneId;                               /* C */
typedef struct {
    ZoneId what;                        /* 00 */
    s32 x, y;                           /* 0C */
} ZoneQuestion;                         /* 14 */
typedef struct {
    void *vt;                           /* 00 */
    ZoneId what;                        /* 04 */
    u8 pad10[0xC];
    void *owner;                        /* 1C */
} TouchZone;                            /* 20 */
typedef struct { u8 pad00[0x2C]; } ZoneNode;

typedef struct {
    u8 pad00[0xC];
    fx32 width, height;                 /* 0C */
    u8 pad14[4];
    s32 asset;                          /* 18 */
    u8 pad1C[0x18];
    fx32 scaleX, scaleY;                /* 34 */
} TouchPicture;                         /* 3C */

/* a picture in the world that the pen can touch */
struct TouchObject : HubObject {
    u8 pad78[0x110];
    ZoneId what;                        /* 188 */
    TouchZone zone;                     /* 194 */
    ZoneNode node;                      /* 1B4 */
    _Bool isTouchable;                  /* 1E0 */
    u8 pad1E1[0xF];
    fx32 range;                         /* 1F0 */
    Vec box;                            /* 1F4 */
    s32 screenX, screenY;               /* 200 */
    u8 pad208[8];
    fx32 radius;                        /* 210: of what is touched */
    fx32 height;                        /* 214 */
    u8 pad218[4];
    _Bool isShown;                      /* 21C */
    TouchPicture picture;               /* 220 */
};                                      /* 25C */

struct TouchBalloon : TouchObject {
    u32 material;                       /* 25C: of its shadow */
    _Bool isPopped;                     /* 260: in this frame */
    TouchSprite *pop;                   /* 264 */
    u8 isOnScreen;                      /* 268 */
    _Bool isOn;                         /* 269: may be popped */
};                                      /* 26C */

struct TouchCoin : TouchObject {
    TouchSprite *sprite;                /* 25C: the coin in the hand of the player */
    u16 frame;                          /* 260 */
    u8 pad262[2];
    u8 anim[0xC];                       /* 264 */
    u32 material;                       /* 270 */
    _Bool isOn;                         /* 274 */

    void touchCoinStateIdle();
    void touchCoinStateDragged();
    void touchCoinStateInPurse();
    void touchCoinStateDropped();
};                                      /* 278 */

/* the carpet that flies ahead */
struct TouchCarpet : HubObject {
    u8 model[0x24];                     /* 78 */
    u8 anim[0xB8];                      /* 9C */
    Mtx43 mtx;                          /* 154 */
};                                      /* 184 */

struct TouchPurse;
typedef struct {
    void *vt;                           /* 00 */
    ZoneId what;                        /* 04 */
    u8 pad10[0xC];
    u8 isHit;                           /* 1C: the answer */
    TouchPurse *purse;                  /* 20 */
} PurseZone;                            /* 24 */

/* the purse on the lower screen; its place is counted in dots */
struct TouchPurse {
    void *vt;                           /* 00 */
    u8 pad04[8];
    s32 kind;                           /* 0C */
    s32 id;                             /* 10 */
    u8 pad14[0xC];
    s32 x, y;                           /* 20 */
    u8 pad28[0x20];
    PurseZone zone;                     /* 48 */
    TouchSprite *sprite;                /* 6C */
    s32 homeX;                          /* 70 */
    s32 awayX;                          /* 74: outside the screen */
    fx32 distance;                      /* 78: from home to there */
    fx32 part;                          /* 7C: how much of it lies behind the purse */
    s32 state;                          /* 80 */
};
enum { PURSE_COMES, PURSE_GOES, PURSE_HERE, PURSE_AWAY };

/* a tree or another thing of the scenery that shakes when it is touched */
struct TouchScenery : HubObject {
    virtual void shake();               /* +4C */
    u8 pad78[0x1B8];
    fx32 size;                          /* 230 */
    u8 pad234[0x18];
    fx32 sine, cosine;                  /* 24C: of its lean */
    u8 pad254[0xC];
    u8 collider[0x48];                  /* 260 */
    u16 phase;                          /* 2A8 */
    u16 lean;                           /* 2AA: how far it goes, gets smaller */
    u8 pad2AC[0x18];
    TouchZone zone;                     /* 2C4 */
    ZoneId what;                        /* 2E4 */
    ZoneNode node;                      /* 2F0 */
    fx32 radius;                        /* 31C */
    fx32 height;                        /* 320: of its middle */
    s32 screenX, screenY;               /* 324 */
    s32 screenDepth;                    /* 32C */
    s32 screenRadius;                   /* 330 */
    u8 isTouchable;                     /* 334 */
};                                      /* 338 */

struct TouchText : HubObject {
    u8 pad78[0x20];
    void *back;                         /* 98: the background it is drawn on */
    u8 pad9C[4];
    s32 screen;                         /* A0: 1 the lower one */
    u8 padA4[0xC];
    u8 style;                           /* B0 */
    u8 padB1[3];
    u8 isRead;                          /* B4: the player has closed it */
};

typedef struct { fx32 x, z; } TouchPoint;
typedef struct { s32 x, y; _Bool isShown; } TouchIcon;          /* C */

/* what is shown before the start: the text, Ready, Go */
typedef struct {
    s16 frames;                         /* 00: in this state */
    s32 state;                          /* 04 */
    s32 oldState;                       /* 08 */
    TouchSprite *sign;                  /* 0C */
    TouchText *text;                    /* 10 */
} TouchIntro;                           /* 14 */
enum { INTRO_TEXT = 1, INTRO_READY, INTRO_GO, INTRO_DONE };

/* what is shown at the end: the medals, balloons and coins */
typedef struct {
    s16 frames;                         /* 00 */
    s32 state;                          /* 04 */
    s32 oldState;                       /* 08 */
    TouchSprite *medalLeft;             /* 0C */
    TouchSprite *medal;                 /* 10: the one that was won, or the sign for none */
    TouchSprite *medalRight;            /* 14 */
    TouchSprite *balloonText;           /* 18 */
    TouchSprite *balloon;               /* 1C */
    TouchSprite *coinText;              /* 20 */
    TouchSprite *coin;                  /* 24 */
    fx32 balloonX;                      /* 28: where they come to rest */
    fx32 coinX;                         /* 2C */
    s32 sound;                          /* 30: the applause */
    fx32 volume;                        /* 34 */
    _Bool isLoud;                       /* 38: it only gets quieter from now on */
} TouchOutro;                           /* 3C */
enum { OUTRO_START = 1, OUTRO_COUNT, OUTRO_WAIT, OUTRO_4, OUTRO_DONE };

typedef void (TouchRace::*TouchState)();

struct TouchRace {
    void *vt;                           /* 000 */
    u8 pad004[0xC];
    s32 frame;                          /* 010 */
    u8 pad014[0x14];
    TouchLevel *level;                  /* 028 */
    u8 screenObjects[0x38];             /* 02C */
    u8 objects[0x38];                   /* 064 */
    u8 zones[0x21C];                    /* 09C: what can be touched with the pen */
    u8 places[0x40];                    /* 2B8: the placement file */
    u8 textures[0x24];                  /* 2F8: the ones that move */
    u8 shapes[0x208];                   /* 31C */
    void *world;                        /* 524 */
    HubGround ground;                   /* 528 */
    u8 sprites[0xC];                    /* 5C8 */
    s32 buttonsPrev, buttonsNext;       /* 5D4: listens to the buttons */
    u16 buttonsHeld, buttonsPressed;    /* 5DC */
    u16 buttonsF0C, buttonsMask;        /* 5E0 */
    s32 pad5E4;
    u8 cameras[0x64];                   /* 5E8 */
    u8 backs[2][0x1C];                  /* 64C: the background of each screen */
    TouchCamera *railCamera;            /* 684 */
    TouchCamera *freeCamera;            /* 688 */
    s32 isFree;                         /* 68C: which of the two is used */
    u8 areas[0x14];                     /* 690 */
    TouchCarpet *carpet;                       /* 6A4 */
    s32 nextLevel;                      /* 6A8 */
    TouchState oldState;                /* 6AC */
    TouchState state;                   /* 6B4 */
    _Bool isEntered;                    /* 6BC: the state has just begun */
    u32 idle;                           /* 6C0: frames without a touch */
    u8 isPopping;                       /* 6C4 */
    u32 balloons;                       /* 6C8: how many there are */
    u32 balloonsLeft;                   /* 6CC */
    s32 coinsLeft;                      /* 6D0 */
    s32 coins;                          /* 6D4 */
    TouchCoin *heldCoin;                /* 6D8 */
    TouchPurse *purse;              /* 6DC */
    TouchSprite *balloonIcon;           /* 6E0 */
    TouchIcon *icons;                   /* 6E4 */
    TouchSprite *silverIcon;            /* 6E8 */
    TouchSprite *goldIcon;              /* 6EC */
    TouchSprite *bestIcon;              /* 6F0 */
    TouchPoint lastPos;                 /* 6F4: of the camera */
    s32 laps;                           /* 6FC: how often the finish line was crossed */
    TouchPoint finishA, finishB;        /* 700 */
    s32 drum;                           /* 710: a sound after each medal */
    fx32 drumVolume;                    /* 714 */
    _Bool isDrumRising;                 /* 718 */
    u8 isPenUsed;                       /* 719 */
    TouchIntro *intro;                  /* 71C */
    TouchOutro *outro;                  /* 720 */

    void touchRaceStateFadeIn();
    void touchRaceStateIntro();
    void touchRaceStatePlay();
    void touchRaceStateResult();
    void touchRaceStateLeave();
};                                      /* 724 */

#define TOUCH_CAMERAS ((TouchCameras *) gCameras)

#endif
