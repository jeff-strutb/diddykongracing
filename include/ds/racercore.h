/* racercore.h: the racer as car, hovercraft and plane have him in common, with the functions of his table that are
   called through it. racer.h is the same object as the car's code sees it. */
#ifndef RACERCORE_H
#define RACERCORE_H
#include "courseobject.h"

#define NO_WATER_LEVEL ((fx32) 0x90000000)      /* wheelWater where there is none */
#define RACER_ANGLE_MASK 0xFFFFF                /* angles: 1 << 20 is the full turn */

typedef struct RacerCore RacerCore;
typedef struct RacerPathNode RacerPathNode;
typedef struct RacerBalance RacerBalance;

/* what a driver is made of; the other values belong to the car */
typedef struct {
    fx32 bodyReach;                             /* 00 */
    u8 pad04[0x10];
    fx32 topSpeed;                              /* 14 */
    fx32 steer;                                 /* 18 */
    fx32 turnRate;                              /* 1C */
    fx32 lowerSpeed;                            /* 20: close under the top speed; what is made of it nobody reads */
    u8 pad24[0x10];
} RacerStats;                                   /* 34 */

/* one step of improvement: shares of the driver's values that are added to them */
typedef struct {
    u8 pad00[4];
    s16 topSpeed;                               /* 04 */
    u8 pad06[4];
    s16 lowerSpeed;                             /* 0A */
    u8 pad0C[8];
    s16 turnRate;                               /* 14 */
    s16 steer;                                  /* 16 */
} RacerUpgrade;                                 /* 18 */

typedef struct {
    u8 pad00[8];
    fx32 x, y, z;                               /* 08 */
    u8 pad14[4];
    fx32 heading;                               /* 18 */
    u8 isComputer;                              /* 1C */
    u8 pad1D[3];
    s32 team;                                   /* 20: his colour where racers play in teams */
    s32 driver;                                 /* 24 */
    s32 buttons;                                /* 28: the setting of the buttons */
    s32 control;                                /* 2C: 0 the buttons, 1 those of the ghost, 2 the path */
    u8 pad30[4];
    u8 parts[8];                                /* 34 */
    s32 upgrade;                                /* 3C */
} RacerSetup;

typedef struct { u8 pad00[0xC]; s16 boost; } RacerGhost;                /* a race kept as buttons */

struct RacerPathNode {
    u8 pad00[8];
    fx32 y;                                     /* 08 */
    u8 pad0C[8];
    fx32 size;                                  /* 14: how high the way is */
    u8 pad18[6];
    u8 speed;                                   /* 1E: 16 is the full one, 255 no limit */
};

typedef struct { s32 flame, time; u8 pad08[0x14]; } RacerBoost;         /* 1C */
typedef struct { CourseObject *object; s32 kind; } RacerShield;
typedef struct { u8 pad00[0xC]; } RacerSprite;
typedef struct { u8 pad00[0x1C4]; } RacerMark;
typedef struct { const void *vt; RacerMark mark; u8 pad1C8[4]; } HoverWake;             /* 1CC */

struct RacerBalance {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C();
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    virtual void v20(); virtual void v24(); virtual void v28();
    virtual fx32 getPitchStep();                /* +2C */
};

struct RacerCore : CourseObject {
    virtual void steerTo(Vec *to);              /* +34 */
    virtual void updateBonus();
    virtual void v3C();
    virtual void setTopSpeed(fx32 speed);       /* +40 */
    virtual void stop();
    virtual void v48(); virtual void v4C(); virtual void v50();
    virtual void reset();                       /* +54 */
    virtual void makeCamera(BOOL isNear);       /* +58 */
    virtual void setState(s32 state);           /* +5C */
    virtual void spinOut(s32 x);                /* +60 */
    virtual void updateSpin();                  /* +64 */
    virtual void v68(); virtual void v6C(); virtual void v70();
    virtual s32 getFirstWay();                  /* +74 */
    virtual s32 getLastWay();                   /* +78 */
    virtual void initStats();                   /* +7C */
    virtual void initModels();                  /* +80 */
    virtual void initTrails();                  /* +84 */
    virtual void initWheels();                  /* +88 */
    virtual void initPath();                    /* +8C */
    virtual fx32 getBodyRadius();               /* +90 */
    virtual fx32 getFrontRadius();              /* +94 */
    virtual fx32 getBackRadius();               /* +98 */
    virtual fx32 v9C();
    virtual fx32 getWheelHeight();              /* +A0 */
    virtual void vA4(); virtual void vA8(); virtual void vAC();
    virtual void updateWheelFall(Vec *wheels, fx32 *fall, fx32 rise, fx32 drop);        /* +B0 */
    virtual void dropWheel(Vec *wheels, fx32 *fall, s32 wheel);                         /* +B4 */
    virtual void vB8(); virtual void vBC(); virtual void vC0(); virtual void vC4();
    virtual void vC8(); virtual void vCC(); virtual void vD0(); virtual void vD4();
    virtual void vD8(); virtual void vDC(); virtual void vE0(); virtual void vE4();
    virtual void vE8(); virtual void vEC(); virtual void vF0(); virtual void vF4();
    virtual void vF8();
    virtual s32 getWheelBone(s32 wheel);        /* +FC */
    virtual void setPush(fx32 push);            /* +100 */
    virtual fx32 getPush();                     /* +104 */
    s32 barIcon;                                /* 078: his dot on the bar of the course */
    s32 lapTime;                                /* 07C: the first of three */
    u8 pad080[0x8];
    u16 lap;                                    /* 088 */
    u16 pathIndex;                              /* 08A */
    u8 slot;                                    /* 08C: the how manieth racer he is */
    u8 pad08D[0x1];
    s16 linesBack;                              /* 08E: lines crossed the wrong way */
    s32 wrongWay;                               /* 090 */
    s32 raceTime;                               /* 094: -1 before he is through */
    fx32 lapPart;                               /* 098 */
    fx32 progress, lastProgress, bestProgress;   /* 09C: laps and the part of this one */
    u8 pad0A8[0x1];
    u8 seesNear;                                /* 0A9 */
    u8 pad0AA[0x2];
    s32 squashTime;                             /* 0AC: -1 not squashed */
    s32 frames;                                 /* 0B0 */
    const RacerStats *stats;                    /* 0B4 */
    const RacerStats *carStats;                 /* 0B8 */
    RacerSetup *setup;                          /* 0BC */
    u8 atChute;                                 /* 0C0 */
    u8 inChute;                                 /* 0C1: carried along a pipe or a slide */
    u8 pad0C2[0x2];
    fx32 spin;                                  /* 0C4: added to the heading when drawn */
    u8 pad0C8[0xC];
    fx32 slip;                                  /* 0D4: the pull of a slipstream */
    u8 pad0D8[0x14];
    fx32 sideSpeed;                             /* 0EC */
    fx32 forwardSpeed;                          /* 0F0 */
    fx32 speed;                                 /* 0F4 */
    u8 straight;                                /* 0F8 */
    u8 pad0F9[0x5F];
    Vec velocity;                               /* 158 */
    fx32 heading;                               /* 164 */
    fx32 pitch, roll;                            /* 168 */
    u8 pad170[0x4];
    u8 accel;                                   /* 174: the buttons he holds */
    u8 brake;                                   /* 175 */
    u8 drift;                                   /* 176 */
    u8 useItem, upgradeItem, dropItem;            /* 177: buttons that went down in this frame */
    u8 hop;                                     /* 17A */
    u8 left, right, noseDown, noseUp;              /* 17B */
    u8 brakePressed;                            /* 17F: in this frame */
    s32 control;                                /* 180: 1 at the start, 3 in the race */
    const s16 *buttons;                         /* 184: the masks of the buttons, by the setting */
    u8 pad[0xE];                                /* 188: his buttons, recorded or played */
    u16 padMask;                                /* 196 */
    u8 pad198[0xC];
    u8 upsideDown;                              /* 1A4: up and down change places */
    u8 pad1A5[0x3];
    fx32 turnedBy;                              /* 1A8: how far he is thrown round */
    Random random;                              /* 1AC: a generator of his own */
    u8 pad1C4[0x4];
    u8 visible : 1;      /* 1C8 */
    u8 isGhost : 1;
    u8 hasNoName : 1;
    u8 : 5;
    u8 pad1C9[0x3];
    RacerGhost *ghost;                          /* 1CC */
    u8 moved;                                   /* 1D0 */
    u8 pad1D1[0x1];
    u8 spinning, notDrifting;                    /* 1D2 */
    s32 spinTime;                               /* 1D4 */
    fx32 pathHeight;                            /* 1D8 */
    RacerPathNode *pathNode;                    /* 1DC */
    s32 lastPlace;                              /* 1E0: of the path */
    s32 landPlace;                              /* 1E4: the last one with a wheel on the ground */
    s32 wayTime;                                /* 1E8 */
    s32 stuckTime;                              /* 1EC */
    s32 nextPlace;                              /* 1F0 */
    s32 reverseTime;                            /* 1F4 */
    fx32 topSpeedBonus, powerBonus;              /* 1F8 */
    u8 pad200[0x8];
    CourseObject *egg;                          /* 208 */
    s32 eggsInNest;                             /* 20C */
    u8 pad210[0x4];
    void *cargoList;                            /* 214 */
    u8 pad218[0x4];
    s32 cargoSound;                             /* 21C */
    s32 lives;                                  /* 220 */
    s32 outTime;                                /* 224: when the last one went */
    s32 gotTime, bankTime;                       /* 228: of what he carries: when he took and when he brought it */
    u8 pad230[0x4];
    s32 coins;                                  /* 234 */
    u8 pad238[0x4];
    CourseObject *trail;                        /* 23C */
    CourseObject *exhaust;                      /* 240 */
    s32 exhaustBone;                            /* 244 */
    CourseObject *face;                         /* 248 */
    CourseObject *wind;                         /* 24C */
    CourseObject *skid;                         /* 250 */
    CourseObject *dust[3];                      /* 254 */
    u8 pad260[0x4];
    s32 leftBone, rightBone;                     /* 264 */
    RacerShield shields[3];                     /* 26C */
    u32 hitFlags;                               /* 284 */
    s32 hitTime;                                /* 288 */
    CourseObject *hitBy;                        /* 28C */
    u8 groundHits[0x210];                       /* 290 */
    Collider body;                              /* 4A0 */
    Collider front;                             /* 4E4 */
    u8 pad528[0xC];
    Collider back;                              /* 534 */
    fx32 turnLeft, pitchLeft;                    /* 578: what a blow has left of turning him */
    s8 wheelsOnGround, wheelsOnWater;            /* 580 */
    u8 lostTime;                                /* 582 */
    u8 groundWheels;                            /* 583: a bit for each wheel */
    u8 lastGroundWheels, lastWaterWheels;        /* 584 */
    u8 waterWheels;                              /* 586: a bit for each wheel over water */
    u8 pad587[0x1];
    u32 surface;                                /* 588 */
    u8 pad58C[0xC];
    Vec up;                                     /* 598 */
    Vec lastPos, lastPos2;                       /* 5A4 */
    fx32 wheelFall[4];                          /* 5BC */
    Vec wheelBone[4];                           /* 5CC */
    u8 pad5FC[0x28];
    fx32 wheelWater[4];                         /* 624: the height of the water there */
    fx32 light;                                 /* 634 */
    fx32 unread638;                             /* 638: set to 0xC80 and not read */
    u8 pad63C[0x4];
    u8 hopping;                                 /* 640: from a hop until he stands again */
    u8 pad641[0x17];
    s32 shieldTime;                             /* 658 */
    s16 shieldAura, magnetAura, targetAura;       /* 65C */
    u8 pad662[0x2];
    s32 magnetTime, magnetWait;                  /* 664 */
    u8 pad66C[0x4];
    s32 magnetState, magnetTarget;               /* 670 */
    fx32 pull;                                  /* 678 */
    u8 pad67C[0xC];
    fx32 pullSpeed;                             /* 688 */
    u8 pad68C[0x4];
    Model bodyModel;                            /* 690 */
    Model driverModel;                          /* 6B4 */
    Mtx43 bodyMtx;                              /* 6D8 */
    u8 anim[0xB8];                              /* 708 */
    s16 driverList;                             /* 7C0 */
    u8 pad7C2[0x2];
    fx32 shakeHeading, shakePitch, shakeRoll;    /* 7C4: added when he is drawn */
    fx32 height;                                /* 7D0: over the ground */
    u8 hidden;                                  /* 7D4 */
    u8 pad7D5[0x3];
    s32 scrapeSound, scrapeTime;                 /* 7D8 */
    s32 boostSound;                             /* 7E0 */
    u8 soundOn;                                 /* 7E4 */
    u8 bubbleLifts;                             /* 7E5 */
    u8 hasVoice;                                /* 7E6 */
    u8 pad7E7[0x1];
    void *material;                             /* 7E8 */
    u8 pad7EC[0xC];
    s32 itemLevel;                              /* 7F8: of the balloon he carries, 0 to 3 */
    s32 item;                                   /* 7FC */
    void *carried;                              /* 800 */
    s16 itemShots;                              /* 804: that are left of it */
    u8 itemSign;                                /* 806 */
    u8 pad807[0x1];
    const RacerBoost *boostKind;                /* 808 */
    s32 boost;                                  /* 80C: what is left of it, 0 none */
    u8 boostAside;                              /* 810: does not point the way the boost goes yet */
    u8 pad811[0x3];
    Vec boostWay;                               /* 814: the angles it sets */
    fx32 boostSpeed;                            /* 820 */
    u8 pad824[0x1C];
    s32 bubbleTime;                             /* 840: caught in a bubble */
    u8 pad844[0x8];
    s32 boostTold;                              /* 84C: the boost begun since the others were told */
    u8 pad850[0x30];
    RacerBalance *balance;                      /* 880 */
    u8 pad884[0x4];
    s32 driveKind;                              /* 888 */
    s32 itemId;                                 /* 88C: the number of the last shot */
    u8 hasBalloon;                              /* 890 */
    u8 pad891[0xB];
    s32 state;                                  /* 89C */
    u8 pad8A0[0x8];
    fx32 skill;                                 /* 8A8 */
    s32 machine;                                /* 8AC */
};                                              /* 8B0 */

extern "C" {

extern void *gScene;                        /* the race */
extern s32 gVehicle;                          /* the vehicle: 0 car, 1 hovercraft, 2 plane */
extern s32 gRaceKind;                          /* the world of the track */
extern u8 gameProgress[];                         /* what the player has done so far */

fx32 fxEaseOut(fx32 from, fx32 to, fx32 share);
fx32 angleLerp(fx32 from, fx32 to, fx32 share);
void vecScale(fx32 by, const Vec *v, Vec *out);
BOOL vecIsZero(const Vec *v);
void vecReflect(const Vec *normal, Vec *v, fx32 share);      /* thrown back by a wall */
void vecZero(Vec *v);                                     /* zero */
void vecShiftRight(const Vec *v, Vec *out, s32 shift);
void vecTurnX(const Vec *v, Vec *out, fx32 sin, fx32 cos); /* turned round x */
void vecTurnY(const Vec *v, Vec *out, fx32 sin, fx32 cos); /* turned round y */
fx32 vecToUnit(const Vec *v, Vec *unit);                    /* the length */
s32 vecLongestAxis(const Vec *v);                                /* the axis that is the greatest */
fx32 fxSinCos(fx32 angle, fx32 *sin);                      /* the cosine */
fx32 fxAtan2(fx32 y, fx32 x);                             /* the angle of a direction */
void keptListKeep(s32 id);
fx32 angleWay(fx32 from, fx32 to);                         /* between two angles, the short way */
void modelInit(Model *m, s32 file);
void modelHidePart(Model *m, s32 x);
void modelGetPoint(Model *m, s32 bone, Vec *out);
void modelGetPointAt(Model *m, s32 bone, const Mtx43 *at, Vec *out);
void modelPose(Model *m, void *anim, const Vec *eye, const Mtx43 *at, GXDLInfo *l, s32 detail);
void rumbleStartHard(fx32 strength, s32 x);                       /* the picture shakes */
s32 drawBudgetPayCar(void *cam, const Vec *pos);
BOOL drawBudgetPayShadow(void *cam, const Vec *pos);
s32 assetFind(s32 file);
void animPlayerInit(void *anim);
s32 animStateGetFrames(void *anim);
void racerStartBoost(RacerCore *self, s32 boost);
void *racerInit(RacerCore *self);
void *racerDestroy2(RacerCore *self);
void racerIsVisible(RacerCore *self, void *cam);
void racerDrawShadow(RacerCore *self, GXDLInfo *l);
BOOL racerIsPlayer(RacerCore *self);                            /* the computer drives him */
BOOL racerIsMine(RacerCore *self);                            /* he is the player of this machine */
void racerUpdateFlame(RacerCore *self);
void racerGetStream(RacerCore *self, Vec *out);
BOOL racerFindWater(RacerCore *self, fx32 *height);              /* a ceiling, and where */
fx32 racerGetHeight(RacerCore *self, fx32 below, fx32 above);    /* the height over the ground */
void racerGetWind(RacerCore *self, Vec *out);
void *driverFiles(void);
BOOL sceneIsWorld(s32 track);
BOOL sceneIsBoss(s32 track);
BOOL sceneIsArena(s32 track);
BOOL sceneIsCoinRace(s32 track);
BOOL freezeIsOn(void);                                       /* the game stands still */
void progressCountItem(void *done, s32 what);

}

#endif
