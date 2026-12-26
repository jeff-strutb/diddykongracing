/* racer.h: the racer on the track (base of car, hovercraft and plane), as the car's code sees it. */
#ifndef RACER_H
#define RACER_H
#include "ds.h"

typedef struct Racer Racer;

#define WHEEL_IN_AIR ((fx32) 0x90000000)       /* wheelGround of a wheel that has nothing below it */
#define RACER_ANGLE_MASK 0xFFFFF                /* angles: 1 << 20 is the full turn */

typedef struct { u8 pad00[0x10]; u16 topSpeed; u16 driftSpeed; } RacerStats;

typedef struct { u8 pad00[0x1C]; u8 isComputer; u8 pad1D[0xF]; s32 control; } RacerSetup;  /* control: 2 the path steers him */

typedef struct { u8 pad00[0x1D]; u8 speed; } RacerPathNode;     /* speed: 16 is the full one, 255 no limit */

typedef struct { s32 kind; fx32 time; } RacerEvent;

/* the smoke and marks behind the wheels */
typedef struct {
    u8 pad00[0x3C];
    fx32 heading;
    u8 pad40[0xCA - 0x40];
    u8 active;
    u8 padCB;
    Vec left, right;                            /* CC, D8 */
    Vec velocity;                               /* E4 */
} RacerTrail;

typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } RacerModel;    /* 24 bytes */
typedef struct { u8 pad00[0xC]; } RacerSprite;                                  /* a wheel's picture */
typedef struct { u8 pad00[0x1C4]; } RacerSkid;

/* Seen from C++ the racer has virtual functions, named after their place in the table; a call through them only
   compiles to the game's code there. From C the table is a pointer. */
struct Racer {
#ifdef __cplusplus
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C();
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C();
    virtual void v30();
    virtual void steerTo(Vec *to);                              /* +34 */
    virtual void updateBonus();                                 /* +38 */
    virtual void v3C();                                         /* the car: carSetSteering */
    virtual void setTopSpeed(fx32 speed);                       /* +40 */
    virtual void stop();                                        /* +44 */
    virtual void v48();                                         /* the car: carDoNothing */
    virtual void freeEngine();                                  /* +4C: the car's name */
    virtual void chooseEngine();                                /* +50: the car's name */
    virtual void reset();                                       /* +54 */
    virtual void makeCamera(BOOL isNear);                       /* +58 */
    virtual void setState(s32 state);                           /* +5C */
    virtual void spinOut(s32 x);                                /* +60 */
    virtual void updateSpin();                                  /* +64 */
    virtual void turnAround(s32 frames, BOOL toRight);          /* +68 */
#else
    const void *vt;
#endif
    u8 pad004[0xC];
    s32 player;                                 /* 010 */
    u8 pad014[0xC];
    Vec pos;                                    /* 020 */
    Vec scale;                                  /* 02C */
    Vec rot;                                    /* 038 */
    u8 pad044[4];
    const void *vtDrawable;                     /* 048 */
    u8 pad04C[0x20];
    s16 bodyList;                               /* 06C: the cached display list, -1 none */
    u8 flags;                                   /* 06E */
    u8 pad06F[0x3A];
    u8 finished;                                /* 0A9 */
    u8 pad0AA[2];
    s32 squashTime;                             /* 0AC: -1 not squashed */
    u8 pad0B0[4];
    RacerStats *stats;                          /* 0B4 */
    RacerStats *carStats;                       /* 0B8: the car's own numbers */
    RacerSetup *setup;                          /* 0BC */
    u8 pad0C0;
    u8 frozen;                                  /* 0C1 */
    u8 onRails;                                 /* 0C2 */
    u8 pad0C3;
    fx32 spin;                                  /* 0C4: added to the heading when drawn */
    u8 pad0C8[0xC];
    s32 tuning;                                 /* 0D4 */
    u8 pad0D8[0x14];
    fx32 sideSpeed;                             /* 0EC */
    fx32 forwardSpeed;                          /* 0F0 */
    fx32 speed;                                 /* 0F4 */
    u8 straight;                                /* 0F8 */
    u8 pad0F9[0x5F];
    Vec velocity;                               /* 158 */
    fx32 heading;                               /* 164 */
    fx32 pitch, roll;                           /* 168, 16C */
    u8 pad170[4];
    u8 accel;                                   /* 174 */
    u8 brake;                                   /* 175 */
    u8 driftButton;                             /* 176 */
    u8 useItem, upgradeItem, dropItem;          /* 177: buttons that went down in this frame */
    u8 hop;                                     /* 17A */
    u8 steerLeft;                               /* 17B */
    u8 steerRight;                              /* 17C */
    u8 noseDown, noseUp;                        /* 17D */
    u8 brakePressed;                            /* 17F: in this frame */
    s32 control;                                /* 180: 1 at the start, 3 in the race */
    u8 pad184[0x40];
    fx32 steerAngle;                            /* 1C4 */
    u8 visible : 1;                             /* 1C8 */
    u8 isGhost : 1;
    u8 hasNoName : 1;
    u8 : 5;
    u8 pad1C9[7];
    u8 moved;                                   /* 1D0 */
    u8 still;                                   /* 1D1: hardly moves and is neither driven nor braked */
    u8 spinning;                                /* 1D2 */
    u8 notDrifting;                             /* 1D3 */
    u8 pad1D4[8];
    RacerPathNode *pathNode;                    /* 1DC */
    u8 pad1E0[0xC];
    s32 stuckTime;                              /* 1EC */
    u8 pad1F0[4];
    s32 reverseTime;                            /* 1F4 */
    fx32 topSpeedBonus;                         /* 1F8 */
    fx32 powerBonus;                            /* 1FC */
    u8 pad200[0x50];
    RacerTrail *trail;                          /* 250 */
    u8 pad254[0x32C];
    s8 wheelsOnGround;                          /* 580 */
    s8 wheelsOnWater;                           /* 581: 4 all */
    u8 pad582[0xA];
    Vec forward;                                /* 58C */
    Vec up;                                     /* 598 */
    u8 pad5A4[0x18];
    fx32 wheelFall[4];                          /* 5BC */
    u8 pad5CC[0x58];
    fx32 wheelGround[4];                        /* 624 */
    fx32 light;                                 /* 634 */
    u8 pad638[0xC];
    fx32 wheelStretch[4];                       /* 644 */
    u8 pad654[0x3C];
    RacerModel body;                            /* 690 */
    RacerModel driver;                          /* 6B4 */
    u8 bones[0x30];                             /* 6D8 */
    u8 anim[0xB8];                              /* 708 */
    s16 driverList;                             /* 7C0 */
    u8 pad7C2[0x12];
    u8 hidden;                                  /* 7D4 */
    u8 pad7D5[0xF];
    u8 soundOn;                                 /* 7E4 */
    u8 pad7E5[0x23];
    RacerEvent *event;                          /* 808 */
    fx32 boost;                                 /* 80C: what is left of a boost, 0 none */
    u8 pad810[0x10];
    fx32 boostSpeed;                            /* 820 */
    fx32 slowTotal, slowTime;                   /* 824, 828: slowed down for so long, and what is left */
    fx32 spinFall;                              /* 82C: added to the pitch when drawn */
    fx32 thrown;                                /* 830: 0 to 1 thrown aside, to 2 coming back */
    u8 pad834[0xC];
    s32 bubbleTime;                             /* 840: caught in a bubble */
    u8 pad844[0x58];
    s32 state;                                  /* 89C */
    u8 pad8A0[0x10];
    RacerSprite wheelSprite[4];                 /* 8B0 */
    fx32 wheelTurn[4];                          /* 8E0 */
    u8 pad8F0[4];
    u8 skidding[4];                             /* 8F4: a wheel's mark goes on */
    RacerSkid skid[4];                          /* 8F8 */
    u8 pad1008[8];
    /* the car's own part */
    s32 driftDir;                               /* 1010: -1, 0, 1 */
    fx32 bumpAngle;                             /* 1014 */
    u32 brakeTime;                              /* 1018 */
    fx32 leanSteer;                             /* 101C */
    fx32 leanBump;                              /* 1020 */
    s32 driftTime;                              /* 1024 */
    fx32 frontWheelTurn;                        /* 1028 */
    fx32 driftLean;                             /* 102C */
    fx32 topSpeed;                              /* 1030 */
    fx32 power;                                 /* 1034 */
    fx32 steerRate;                             /* 1038 */
    fx32 steerSlow, steerFast;                  /* 103C, 1040: the steering angle at rest and at full speed */
    s16 airTime;                                /* 1044 */
    s16 reversing;                              /* 1046 */
    s32 engineSound;                            /* 1048 */
    s32 engineSoundId;                          /* 104C */
    fx32 enginePitch;                           /* 1050 */
    fx32 enginePitchRange;                      /* 1054 */
    s32 skidSound;                              /* 1058 */
    fx32 engineRev;                             /* 105C */
};

#endif
