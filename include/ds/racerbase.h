/* racerbase.h: the racer as the code common to car, hovercraft and plane sees it: what it carries, what hits it, how the
   computer drives it, its place in a race over the network. A field called fXXX is not explained yet.
   Not to be included together with racer.h, which is the car's own view of the same object. */
#ifndef RACERBASE_H
#define RACERBASE_H
#include "ds.h"
#include "nitro.h"
#include "surface.h"

typedef struct Racer Racer;

#define NO_WATER ((fx32) 0x90000000)            /* the height of the water where there is none */
#define RACERS 8
enum { VEHICLE_CAR, VEHICLE_HOVER, VEHICLE_PLANE };                     /* gVehicle */
enum { ITEM_NONE, ITEM_MISSILE, ITEM_BOOST, ITEM_TRAP, ITEM_SHIELD, ITEM_MAGNET };      /* Racer.item */
enum { CONTROL_PLAYER = 1, CONTROL_COMPUTER, CONTROL_NETWORK };         /* RacerSetup.control */
enum { HIT_BOOST = 1, HIT_SPIN = 0x6, HIT_SPIN_LONG = 8, HIT_ROLL = 0x10, HIT_BUBBLE = 0x20, HIT_SPIN_KEEP = 0x40 };

/* ---- the objects round a racer ---- */
#define PLACED void *vt; u8 pad004[0x1C]; Vec pos, scale, rot           /* 20, 2C, 38; ends at 44 */
typedef struct { PLACED; } Placed;

typedef struct { void *vt; u8 camera[0xC]; Vec ear; } View;             /* the camera begins at 4 */
typedef struct { View *view; } Views;

typedef struct { void *thing[5]; s32 count; } Cargo;                    /* what trails behind a racer */
typedef struct { PLACED; u8 pad044[0xBD]; u8 staysUp; } Trap;                /* 101: set, it does not fall */
typedef struct { PLACED; u8 pad044[0x100]; u8 isOwn; } LastShot;       /* 144: this machine makes the gate it opens */
typedef struct { PLACED; u8 pad044[0xDC]; fx32 height; Vec velocity, ringAt; u8 pad13C[4]; s32 mode; s16 puffTime; } Flame;     /* 120: of its particles; 124: the racer's; 130; 140: 0 off, 1 on, 2 the puff at the end */
typedef struct { PLACED; u8 pad044[0x90]; u8 *camera; } HudFace;        /* D4 */
typedef struct { PLACED; u8 pad044[0x88]; Vec left, right, velocity; u8 pad0F0[8]; u8 leftOnly, fast; } Trail;    /* CC, D8, E4, F8, F9 */
typedef struct { u8 pad000[0xCA]; u8 on; } Skid;
typedef struct {
    PLACED;
    u8 pad044[0x84];
    Vec way;                                    /* C8 */
    u8 pad0D4[4];
    fx32 radius, flatness, startSpeed;          /* D8: of the ball they begin in; 0x1000 a round one */
    s16 colour, tipColour;                      /* E4 */
    s32 width;                                  /* E8 */
    s32 gravity;                                /* EC */
} Wind;                                         /* the lines of a slipstream */
typedef struct Aura Aura;                       /* a shield or a magnet round a racer, object 0x14A */
typedef struct Carried {
    virtual void v00();
    virtual void update();                      /* +04 */
    u8 pad004[0xC];
    s32 f10;
    u8 pad014;
    u8 alive;                                   /* 15 */
    u8 pad016[2];
    s32 started;                                /* 18: 1 once it has begun */
} Carried;

typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } RacerModel;    /* 24 */
typedef struct { u8 pad00[0xC]; Vec from, to; fx32 weight; u32 flags; u8 pad2C[4]; s32 kind; u8 pad34[0x10]; } HitSphere;  /* 44; flags 1: off */
typedef struct { s32 flame, time, idleUse, use; fx32 speed, idleSpeed, part; } BoostKind;    /* gBoostKinds */
typedef struct { fx32 weight; u8 pad04[0xC]; u16 topSpeed; } RacerStats;
/* the colour of the body (signed), the step of its parts, and two choices of two bits that are only handed on */
typedef struct { u16 red, green, blue; s32 parts; s32 choiceA, choiceB; } RacerKit;
typedef struct {
    u8 pad00[0x1C];
    u8 isComputer;                              /* 1C */
    u8 pad1D[7];
    s32 character;                              /* 24 */
    s32 buttonSetting;                          /* 28 */
    s32 control;                                /* 2C */
    u8 pad30[4];
    RacerKit kit;                               /* 34 */
} RacerSetup;

/* a point of the course; those of one place stand in a list, the first way being kind 0 */
typedef struct PathNode {
    struct PathNode *next;
    Vec pos;                                    /* 04 */
    u32 way;                                    /* 10 */
    s32 f14;
    s32 choice;                                 /* 18: 1 here the ways part, 2 to 5 take this way less 2 */
} PathNode;
typedef struct { u8 pad00[0x50]; PathNode *nodes; u8 pad54[8]; } PathPlace;     /* 5C */

/* a race kept as the buttons of every frame */
typedef struct {
    s32 track;                                  /* 00 */
    s32 character;                              /* 04 */
    s32 vehicle;                                /* 08 */
    u8 pad0C[8];
    s32 buttonSetting;                          /* 14 */
    u16 name[0x10];                             /* 18 */
    RacerKit kit;                               /* 38 */
    u8 buttons[0x4B0];                          /* 4C */
} Ghost;

typedef struct ButtonTape ButtonTape;
typedef struct {
    void *prev, *next;                          /* 00: the others that read the keys */
    u16 pressed, held;                          /* 08, 0A */
    u16 order, mask;                            /* 0C, 0E */
    s32 f10;
    u8 recording : 1;                           /* 14 */
    u8 playing : 1;
    u8 running : 1;
    u8 full : 1;
    u8 pad15[3];
    ButtonTape *tape;                           /* 18 */
    u8 upsideDown;                              /* 1C: up and down change places */
    u8 pad1D[3];
} RacerPad;                                     /* 20 */

typedef struct { u8 accel, brake, hop, useItem, upgradeItem, dropItem, f6, left, right, up, down, brakePressed; } RacerButtons;
typedef struct { Aura *object; s32 kind; } RacerAura;           /* 1 to 4 shields, 5 to 7 magnets */

/* the parts of a driver that swing: a tail of three bones, or two ears of two */
typedef union {
    struct { fx32 want[3], now[3], speed[3]; s32 time[3]; fx32 f30; fx32 tilt, tiltSpeed; } tail;       /* 118 124 130 13C, 14C 150 */
    struct { fx32 want[2][2], now[2][2], speed[2][2]; s32 time[2][2]; } ears;                           /* 118 128 138 148 */
} RacerSwing;

struct Racer {
    virtual void v00();
    virtual void update();                                      /* +04 */
    virtual void destroy(); virtual void v0C(); virtual void v10(); virtual void handleHit(void *hit);
    virtual void v18(); virtual void receive(u8 *message); virtual void v20(); virtual void v24(); virtual void v28();
    virtual void draw(); virtual void v30();
    virtual void steerTo(Vec *to);                              /* +34 */
    virtual void updateBonus();                                 /* +38 */
    virtual void setStats(RacerStats *stats, BOOL a);           /* +3C */
    virtual void v40();
    virtual void stop();                                        /* +44 */
    virtual void v48(); virtual void v4C(); virtual void v50();
    virtual void reset();                                       /* +54 */
    virtual void makeCamera(BOOL slides);                       /* +58 */
    virtual void setState(s32 state);                           /* +5C */
    virtual void spinOut(s32 amount);                           /* +60 */
    virtual void updateSpin();                                  /* +64 */
    virtual void turnAround(s32 frames, BOOL toRight);          /* +68 */
    virtual void sendState(s32 to, BOOL all); virtual void sendWay(s32 to, BOOL all);           /* +6C, +70 */
    virtual u32 firstWay();                                     /* +74: the ways this vehicle may take */
    virtual u32 lastWay();                                      /* +78 */
    virtual void v7C(); virtual void v80(); virtual void v84(); virtual void v88();
    virtual void initPath();                                    /* +8C */
    virtual void v90(); virtual void v94(); virtual void v98(); virtual void v9C(); virtual void vA0();
    virtual void getScale(fx32 *x, fx32 *y, fx32 *z);           /* +A4 */
    virtual void getSlopeWays(Vec *wheels, Vec *ahead, Vec *aside);             /* +A8 */
    virtual void getWheelWays(Vec *wheels, Vec *ahead, Vec *aside);             /* +AC */
    virtual void updateWheels(Vec *wheels, fx32 *fall, fx32 more, fx32 rest);   /* +B0 */
    virtual BOOL updateWheel(Vec *wheels, fx32 *fall, s32 wheel);       /* +B4 */
    virtual void vB8(); virtual void vBC();
    virtual void updateSpeeds();                                /* +C0 */
    virtual void vC4();
    virtual void updateFlame();                                 /* +C8 */
    virtual void updateMotion();                                /* +CC */
    virtual void drive();                                       /* +D0 */
    virtual void updateSound();                                 /* +D4 */
    virtual void updateTrail();                                 /* +D8 */
    virtual void updateDust();                                  /* +DC */
    virtual void updateLean();                                  /* +E0 */
    virtual void getTilt(Vec *up, fx32 heading, fx32 *pitch, fx32 *roll);       /* +E4 */
    virtual void updateWeight();                                /* +E8 */
    virtual s32 getSteerFrame(void *anim);                      /* +EC */
    virtual void updateState();                                 /* +F0 */
    virtual void steerOtherwise();                              /* +F4 */
    virtual void useItem(BOOL tell, s32 id);                    /* +F8 */

    u8 pad004[8];
    s32 kind;                                   /* 00C: the number of the object */
    s32 player;                                 /* 010 */
    u8 pad014[0xC];
    Vec pos;                                    /* 020 */
    Vec scale;                                  /* 02C */
    Vec rot;                                    /* 038 */
    u8 pad044[4];
    u8 drawable[0x24];                          /* 048 */
    s16 bodyList;                               /* 06C */
    u8 flags;                                   /* 06E: 3 while in sight */
    u8 pad06F[0xD];
    s32 lapTimes[3];                            /* 07C */
    s16 lap;                                    /* 088 */
    u16 place;                                  /* 08A: the last place of the course it came by */
    s8 rank;                                    /* 08C: 0 the first */
    u8 finalRank;                               /* 08D */
    u8 pad08E[6];
    s32 raceTime;                               /* 094 */
    u8 pad098[4];
    fx32 progress;                              /* 09C: laps and the part of this one, 0x4000 the finish */
    u8 pad0A0[8];
    u8 finishTold;                              /* 0A8: its times came from its own machine */
    u8 finished;                                /* 0A9 */
    u8 pad0AA[2];
    s32 squashTime;                             /* 0AC: -1 not squashed */
    s32 frames;                                 /* 0B0 */
    RacerStats *stats;                          /* 0B4 */
    RacerStats *machineStats;                   /* 0B8: the car's or the hovercraft's own numbers */
    RacerSetup *setup;                          /* 0BC */
    u8 atChute;                                 /* 0C0 */
    u8 inChute;                                 /* 0C1: carried along a pipe or a slide */
    u8 noFriction;                              /* 0C2 */
    u8 pad0C3;
    fx32 spin;                                  /* 0C4: added to the heading when drawn */
    u8 pad0C8[8];
    Racer *slipRacer;                           /* 0D0: in whose slipstream it is */
    fx32 slip;                                  /* 0D4 */
    Vec slipWay;                                /* 0D8 */
    s32 slipShow;                               /* 0E4 */
    s32 slipWait;                               /* 0E8 */
    fx32 sideSpeed;                             /* 0EC */
    fx32 forwardSpeed;                          /* 0F0 */
    fx32 speed;                                 /* 0F4 */
    u8 straight;                                /* 0F8 */
    u8 pad0F9[3];
    fx32 headX, headY;                          /* 0FC, 100: how the driver holds the head */
    fx32 headWantX, headWantY;                  /* 104, 108 */
    s32 headTime;                               /* 10C */
    fx32 headPart;                              /* 110 */
    s32 headBone;                               /* 114: -1 none */
    RacerSwing swing;                           /* 118 */
    Vec velocity;                               /* 158 */
    fx32 heading;                               /* 164 */
    fx32 pitch, roll;                           /* 168, 16C */
    fx32 f170;
    RacerButtons buttons;                       /* 174 */
    s32 control;                                /* 180: 1 at the start, 3 in the race */
    s16 *buttonMap;                             /* 184: hop, item, drop */
    RacerPad pad;                               /* 188 */
    fx32 turnedBy;                              /* 1A8: how far it is thrown round */
    Random random;                              /* 1AC */
    fx32 steerAngle;                            /* 1C4 */
    u8 visible : 1;                             /* 1C8 */
    u8 isGhost : 1;
    u8 : 6;
    u8 finishKind;                              /* 1C9 */
    u8 pad1CA[2];
    Ghost *ghost;                               /* 1CC */
    u8 moved;                                   /* 1D0 */
    u8 still;                                   /* 1D1: hardly moves and is neither driven nor braked */
    u8 spinning;                                /* 1D2 */
    u8 notDrifting;                             /* 1D3 */
    s32 spinTime;                               /* 1D4 */
    s32 f1D8;
    PathNode *pathNode;                         /* 1DC */
    s32 lastPlace;                              /* 1E0 */
    s32 landPlace;                              /* 1E4: the last one with a wheel on the ground */
    s32 wayTime;                                /* 1E8 */
    s32 stuckTime;                              /* 1EC */
    s32 nextPlace;                              /* 1F0 */
    s32 reverseTime;                            /* 1F4 */
    fx32 topSpeedBonus;                         /* 1F8 */
    fx32 powerBonus;                            /* 1FC */
    s32 itemWait;                               /* 200: frames until the computer thinks of its item, -1 not set */
    s32 itemTries;                              /* 204 */
    Placed *egg;                                /* 208 */
    s32 f20C;
    s32 cargo;                                  /* 210 */
    Cargo *cargoList;                           /* 214 */
    s32 leaving;                                /* 218 */
    s32 cargoSound;                             /* 21C */
    s32 lives;                                  /* 220 */
    u32 outTime;                                /* 224: when the last one went */
    u8 pad228[8];
    u32 lifeTime;                               /* 230: when one went */
    s32 f234;
    s32 bananas;                                /* 238 */
    Trail *trail;                               /* 23C */
    Flame *flame;                               /* 240 */
    s32 flameBone;                              /* 244 */
    HudFace *face;                              /* 248 */
    Wind *wind;                                 /* 24C */
    Skid *skid;                                 /* 250 */
    Trail *dust[3];                             /* 254 */
    fx32 trailTime;                             /* 260 */
    s32 leftBone, rightBone;                    /* 264, 268 */
    RacerAura auras[3];                         /* 26C */
    u32 hits;                                   /* 284: HIT_ */
    s32 hurtWait;                               /* 288 */
    Racer *hitBy;                               /* 28C */
    u8 shade[0x210];                            /* 290 */
    HitSphere bodySphere;                       /* 4A0 */
    HitSphere frontSphere;                      /* 4E4 */
    Vec bodyOffset;                             /* 528 */
    HitSphere backSphere;                       /* 534 */
    fx32 slideAngle;                            /* 578 */
    u8 pad57C[4];
    s8 wheelsOnGround;                          /* 580 */
    s8 wheelsOnWater;                           /* 581 */
    s8 lostTime;                                /* 582 */
    u8 groundWheels;                            /* 583: a bit for each wheel */
    u8 lastGroundWheels;                        /* 584 */
    u8 lastWaterWheels;                         /* 585 */
    u8 waterWheels;                             /* 586: a bit for each wheel over water */
    u8 pad587;
    u32 surface;                                /* 588 */
    Vec forward;                                /* 58C */
    Vec up;                                     /* 598 */
    Vec lastPos, lastPos2;                      /* 5A4, 5B0 */
    fx32 wheelFall[4];                          /* 5BC */
    u8 pad5CC[0x58];
    fx32 wheelWater[4];                         /* 624: the height of the water there */
    fx32 light;                                 /* 634 */
    u8 pad638[4];
    u32 surfaceBelow;                           /* 63C: of all that was met below the wheels */
    u8 hopping;                                 /* 640: from a hop until it stands again */
    u8 pad641[3];
    fx32 wheelStretch[4];                       /* 644 */
    u8 blinkTime;                               /* 654 */
    u8 blinkOn;                                 /* 655 */
    u8 pad656[2];
    s32 shieldTime;                             /* 658 */
    s16 shieldAura;                             /* 65C: its number in auras, -1 none */
    s16 magnetAura;                             /* 65E */
    s16 targetAura;                             /* 660: among those of the racer pulled at */
    u8 pad662[2];
    s32 magnetTime;                             /* 664 */
    s32 magnetWait;                             /* 668 */
    s32 magnetDone;                             /* 66C: 1 pulled by another */
    s32 magnetState;                            /* 670 */
    s32 magnetTarget;                           /* 674 */
    fx32 pull;                                  /* 678 */
    Vec pullWay;                                /* 67C */
    fx32 pullSpeed;                             /* 688 */
    fx32 magnetRange;                           /* 68C */
    RacerModel body;                            /* 690 */
    RacerModel driver;                          /* 6B4 */
    Mtx43 bones;                                /* 6D8 */
    u8 anim[0xB8];                              /* 708 */
    s16 driverList;                             /* 7C0 */
    u8 pad7C2[2];
    fx32 shakeHeading, shakePitch, shakeRoll;   /* 7C4: added when drawn */
    u8 shadeList[4];                            /* 7D0 */
    u8 hidden;                                  /* 7D4 */
    u8 pad7D5[0xB];
    s32 boostSound;                             /* 7E0 */
    u8 soundOn;                                 /* 7E4 */
    u8 bubbleLifts;                             /* 7E5 */
    u8 pad7E6[2];
    s32 lightKind;                              /* 7E8 */
    Vec shadePos;                               /* 7EC */
    s32 itemLevel;                              /* 7F8: 0 to 3 */
    s32 item;                                   /* 7FC: ITEM_ */
    Carried *carried;                           /* 800 */
    s16 itemShots;                              /* 804 */
    u8 itemSign;                                /* 806 */
    u8 pad807;
    const BoostKind *boostKind;                 /* 808 */
    s32 boost;                                  /* 80C: what is left of a boost, 0 none */
    u8 boostAside;                              /* 810: does not point the way the boost goes yet */
    u8 pad811[3];
    Vec boostWay;                               /* 814 */
    fx32 boostSpeed;                            /* 820 */
    s32 slowTotal, slowTime;                    /* 824, 828 */
    fx32 spinFall;                              /* 82C */
    fx32 thrown;                                /* 830: 0 to 1 thrown aside, to 2 coming back */
    s32 f834;
    fx32 thrownBy;                              /* 838 */
    fx32 thrownRate;                            /* 83C */
    s32 bubbleTime;                             /* 840: caught in a bubble */
    fx32 bubbleTop;                             /* 844 */
    u8 jumped;                                  /* 848: put somewhere else; the others are told */
    u8 sendWhole;                               /* 849: a bit for each racer */
    u8 pad84A[2];
    s32 boostTold;                              /* 84C: the boost begun since the others were told */
    u32 sentTime[RACERS];                       /* 850 */
    u8 pad870[0x10];
    s32 steeredBy;                              /* 880: what steers it in place of the pad */
    u8 pad884[4];
    s32 driveKind;                              /* 888 */
    s32 itemId;                                 /* 88C */
    u8 canUpgrade;                              /* 890 */
    u8 tuneDone;                                /* 891 */
    u8 tuneRises;                               /* 892 */
    u8 pad893;
    s32 tune;                                   /* 894 */
    fx32 tuneVolume;                            /* 898 */
    s32 state;                                  /* 89C: what the driver does */
    fx32 cheerSpeed;                            /* 8A0 */
    s32 cheerWay;                               /* 8A4 */
    fx32 skill;                                 /* 8A8: of the computer */
};

/* ---- what the game keeps for all ---- */
typedef struct { void *f0; void *tree; } Ground;
typedef struct { u32 id; s32 low, high; s32 red, green, blue; } SurfaceKind;
extern u32 gFrame;                          /* the frame counter */
extern Views *gCameras;
extern u32 gTime;                          /* the time of the race */
extern void *gObjects;                        /* the objects of the level */
extern void *gNet;                        /* the network */
extern void *gScene;
extern s32 gLevel;                          /* what is played */
extern s32 gVehicle;                          /* the vehicle of this race */
extern Ground *gGround;
extern void *gCoursePath;                        /* the path of the course */
extern void *gTrack;                        /* the water */
extern Random gRandom;
extern Racer *gRacers[RACERS];
extern u8 gPad[];                         /* the list of pads */
extern s32 gRaceTrack;                          /* the track */
extern s32 gRaceKind;
extern u8 gameProgress[];                         /* what the player has done */
extern Vec racerBodyPlace, racerBackPlace, racerFrontPlace;  /* where the spheres stand on a racer: body, back, front */
extern u16 gameNames[][11];                    /* names */
extern const SurfaceKind surfaceKinds[5];

extern "C" {

/* ---- what others do ---- */
fx32 fxEaseOut(fx32 a, fx32 b, fx32 t);
fx32 fxApproach(fx32 a, fx32 b, fx32 part);
fx32 fxStep(fx32 a, fx32 b, fx32 step);
s32 divideS32(s32 a, s32 b);
void vecScale(fx32 s, const Vec *v, Vec *out);
void vecScaleRounded(fx32 s, const void *v, Vec *out);
BOOL vecIsZero(const Vec *v);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
void mtx33FromAngles(Mtx33 *m, const Vec *angle);
void mtxScaledZ(fx32 s, const Mtx33 *m, Vec *out);
BOOL playersAreMany(void);
s32 playersGetLocal(void);
s32 playersGetLocalSlot(void);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(void *self, Mtx43 *m);
fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
void vecZero(Vec *v);
void vecTurnX(const Vec *v, Vec *out, fx32 sin, fx32 cos); /* turned round x */
void vecTurnY(const Vec *v, Vec *out, fx32 sin, fx32 cos); /* turned round y */
fx32 vecToUnit(const Vec *v, Vec *out);                     /* to the length of one; returns the length */
void vecShiftRight(const Vec *v, Vec *out, s32 shift);
fx32 fxSin(fx32 angle);                                 /* sine */
fx32 fxCos(fx32 angle);                                 /* cosine */
fx32 fxSinCos(fx32 angle, fx32 *sin);                      /* both */
fx32 fxAtan2(fx32 y, fx32 x);                             /* the angle of a direction */
s32 fxClamp(s32 x, s32 low, s32 high);
fx32 angleWay(fx32 a, fx32 b);                             /* from one angle to another, the short way */
void mtx33Mul(const Mtx33 *a, const Mtx33 *b, Mtx33 *ab);
s32 randomBetween(Random *r, s32 low, s32 high);
BOOL sceneIsRace(s32 mode);
BOOL sceneIsTajRace(s32 mode);
BOOL sceneIsWorld(s32 mode);
BOOL sceneIsBoss(s32 mode);
BOOL sceneIsArena(s32 mode);
BOOL sceneIsCoinRace(s32 mode);
BOOL freezeIsOn(void);                                       /* TRUE while the game stands still */
void *objectListMakeOwn(void *objects, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
s32 soundPlaySimple(s16 sound, s32 volume, s32 a, s32 b);
void soundStop(s32 sound);
BOOL soundIsPlaying(s32 sound);
void soundSetVolume(s32 sound, s32 volume);
s32 soundGetVolumeAt(s32 volume, const Vec *pos, const Vec *ear, fx32 range, s32 a);
s32 soundGetVolumeFrom(s32 volume, const Vec *pos, View *view);
void rumbleStartHard(fx32 strength, s32 a);                       /* the picture shakes, four ways */
void rumbleStartLight(fx32 strength, s32 a);
void rumbleStartShort(fx32 strength, s32 a);
void rumbleStartWeak(fx32 strength, s32 a);
void racerStartBoost(Racer *self, s32 boost);
void hudSend(s32 widget, s32 what, s32 value);
void hudSendTo(s32 widget, s32 player, s32 what, s32 value);
void hudDrop(s32 widget, s32 a);
void objectFree(void *p);
void modelGetPointAt(RacerModel *m, s32 bone, void *bones, Vec *out);
void modelSetAlpha(RacerModel *m, s32 texture);
fx32 trackPartsGetWater(void *water, fx32 x, fx32 z, fx32 none, fx32 top);
fx32 racerGetHeight(Racer *self, fx32 below, fx32 above);         /* how far the ground is under it */
void arenaEggDrop(Placed *egg);
void followerTrailDropLast(Cargo *cargo);
void followerTrailDropAll(Cargo *cargo);

/* ---- messages: a byte that says which, then bits ---- */
typedef struct { u8 *bits; s32 at; } BitStream;
void bitStreamInit(BitStream *s, u8 *bits);
void bitStreamSeek(BitStream *s, s32 at);
s32 bitStreamRead(BitStream *s, s32 count, BOOL sign);
void bitStreamWrite(BitStream *s, u32 value, s32 count);
s32 bitsRead(u8 *bits, s32 at, s32 count, BOOL sign);
void bitsWrite(u8 *bits, s32 at, u32 value, s32 count);
void bitStreamWriteFx(BitStream *s, fx32 value, s32 whole, s32 count);
fx32 bitStreamReadFx(BitStream *s, s32 whole, s32 count);
void netMessagesPost(void *network, void *message, u16 size, u16 to);

static inline void messageStart(u8 *head, s32 kind) {
    *head = kind;
    *head |= 0x40;
    *head |= 0x80;
}

typedef struct { u8 head; u8 bits[1]; } ItemMessage;            /* 0x11 */
static inline void itemMessageSet(ItemMessage *m, s32 player, s32 item, s32 level) {
    BitStream s;
    messageStart(&m->head, 0x11);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 3);
    bitStreamWrite(&s, item, 3);
    bitStreamWrite(&s, level, 2);
}

typedef struct { u8 head; u8 bits[0x12]; } EggMessage;          /* 0x1A */
static inline void eggMessageSet(EggMessage *m, s32 player, const Vec *pos) {
    BitStream s;
    messageStart(&m->head, 0x1A);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 32);
    bitStreamWriteFx(&s, pos->x, 9, 20);
    bitStreamWriteFx(&s, pos->z, 9, 20);
    bitStreamWriteFx(&s, pos->y, 9, 20);
    bitStreamWrite(&s, 0, 8);
    bitStreamWrite(&s, 0, 12);
    bitStreamWrite(&s, 0, 32);
}

void racerPutBack(Racer *self, s32 a);                         /* back on the course */

/* ---- small things done everywhere ---- */
static inline fx32 racerAbs(fx32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline s32 racerGetPlayer(Racer *self) {
    return self->player;
}

static inline s32 racerGetItem(Racer *self) {
    return self->item;
}

static inline s32 racerGetItemLevel(Racer *self) {
    return self->itemLevel;
}

static inline BOOL racerIsLocal(Racer *self) {
    return playersGetLocal() == racerGetPlayer(self);
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline BOOL racerHasShieldInline(Racer *self) {
    BOOL has = FALSE;
    s32 kind = self->auras[self->shieldAura].kind;
    if (kind >= 1 && kind <= 4)
        has = TRUE;
    return has;
}

static inline u32 randomBelow(Random *r, u32 max) {
    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0)
        return (u32) (r->x >> 32);
    return (u32) ((s64) (r->x >> 32) * max >> 32);
}

static inline s32 racerRandom(Racer *self, s32 low, s32 count) {
    return low + (s32) randomBelow(&self->random, count);
}

/* a line from one place to another; its way is worked out after */
static inline void raySet(Ray *ray, fx32 x, fx32 y, fx32 z, fx32 toY) {
    ray->from.x = x;
    ray->from.y = y;
    ray->from.z = z;
    ray->to.x = x;
    ray->to.y = toY;
    ray->to.z = z;
}

/* ---- the functions of these files that call one another ---- */
s32 racerGetItemNumber(Racer *self);
void racerUpgradeItem(Racer *self);
void racerLoseItem(Racer *self, BOOL tell);
void racerStartShield(Racer *self, s32 kind, s32 frames);
void racerEndShield(Racer *self);
void racerUpdateShield(Racer *self);
void racerUpdateCarried(Racer *self);
void racerHideItemSign(Racer *self);
void racerShowItemShots(Racer *self, s32 shots);
void racerThrowAside(Racer *self, fx32 by, BOOL a);
void racerCatchInBubble(Racer *self, s32 frames);
void racerPullOut(Racer *self, s32 wait, s32 frames, fx32 range);
void racerPullBy(Racer *self, s32 frames, fx32 range, s32 player);
s32 racerAddAura(Racer *self, s32 kind);
void racerEndAura(Racer *self, s32 aura);
void racerUpdateAuras(Racer *self);
void racerUpdateMagnet(Racer *self);
void racerPullAt(Racer *self, s32 player, s32 kind);
void racerThink(Racer *self);
PathNode *racerPickWay(Racer *self, s32 place, u32 first, u32 last, u8 any);
void racerUpdateBoost(Racer *self);
void racerUpdateHits(Racer *self);
void racerUpdateSquash(Racer *self);
void racerUpdateSlipstream(Racer *self);
void racerPlaceFlame(Racer *self);
void racerDropCargo(Racer *self);
void racerLoseLife(Racer *self, BOOL always);
void racerPlace(Racer *self, fx32 x, fx32 y, fx32 z, fx32 heading);
void racerHide(Racer *self);
void racerResetView(Racer *self);
void racerUpdateTune(Racer *self);
void racerSetDust(Racer *self, Trail **dust, s32 which, const Vec *left, const Vec *right);
void racerSetUpDriver(Racer *self);
BOOL racerIsHelpless(Racer *self);
void racerUpdateBubble(Racer *self);
void racerUpdateChute(Racer *self);
void racerUpdateSlide(Racer *self);
void racerUpdateButtons(Racer *self);
void racerPlaceSpheres(Racer *self);
void racerComeBack(Racer *self);
void racerCheckLost(Racer *self);
void racerSquash(Racer *self);
void racerPlayHurt(Racer *self);
void colliderPlace(HitSphere *s, const Vec *at);
void racerUpdateState(Racer *self);
void padStartTape(RacerPad *self, u8 record, u8 *data, s32 size);
void padUpdate(RacerPad *self, u8 *pads, s16 *map);

}

#endif
