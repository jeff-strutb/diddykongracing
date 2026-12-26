/* bossrace.h: the race against a boss: its course of events, and the bosses. */
#ifndef DS_BOSSRACE_H
#define DS_BOSSRACE_H
#include "ds.h"

/* A pointer to a member function as the C++ compiler keeps it: the function, or the place in the table when bit 0 of adj is set. */
typedef struct { void *fn; s32 adj; } BossMethod;

typedef struct Sprite Sprite;
typedef struct {
    void *f0, *f4, *f8;
    void (*moveTo)(Sprite *self, fx32 x, fx32 y);
    void (*destroy)(Sprite *self);
} SpriteVt;
struct Sprite {
    const SpriteVt *vt;             /* 0 */
    u8 pad4[0x2C];
    fx32 x;                         /* 30 */
    fx32 y;                         /* 34 */
};

typedef struct Level {
    u8 pad0[0x8];
    s16 skyA;                       /* 8 */
    u8 padA[0x12];
    s16 skyB;                       /* 1C */
    s16 skyEnd;                     /* 1E */
} Level;

typedef struct Racer {
    u8 pad0[0x20];
    Vec pos;                        /* 20 */
    u8 pad2C[0x5C];
    s16 lap;                        /* 88 */
    u8 pad8A[0x2];
    s8 lapsDone;                    /* 8C */
} Racer;

/* Lists of nodes, one linked to the next only and one linked both ways, and a table of 64 of the first. */
typedef struct BossNode { u8 pad0[0x10]; struct BossNode *next; } BossNode;
typedef struct { BossNode *head, *tail; } BossList;
typedef struct { const void *vt; BossList lists[64]; s32 size; } NodeTable;
typedef struct BossNode2 { s32 f0; struct BossNode2 *prev, *next; } BossNode2;
typedef struct { BossNode2 *head, *tail; s16 count; } BossList2;

typedef struct CourseBar CourseBar;
#ifdef __cplusplus
struct CourseBar {
    virtual void destroy();                                     /* +00 */
    virtual void free();                                        /* +04 */
    virtual void start();                                       /* +08 */
    virtual s32 add(s32 kind, s32 icon, s32 palette);           /* +0C */
    virtual void v10();
    virtual void place(s32 icon, fx32 part);                    /* +14 */
};
#else
typedef struct {
    void *f0, *f4;
    void (*start)(CourseBar *self);
    s32 (*add)(CourseBar *self, s32 kind, s32 icon, s32 palette);
    void *f10;
    void (*place)(CourseBar *self, s32 icon, fx32 part);
} CourseBarVt;
struct CourseBar { const CourseBarVt *vt; };
#endif

typedef struct Boss Boss;
typedef struct {
    void *slots00[12];
    void *slot30;
    void (*wait)(Boss *self);                                                                   /* 34: the state at the line */
    void (*run)(Boss *self);                                                                    /* 38: the state of the race */
    void (*say)(Boss *self, s32 which);                                                         /* 3C */
    void (*moveBody)(Boss *self);                                                               /* 40 */
    void (*draw)(Boss *self, u8 *view);                                                         /* 44 */
    void (*setDifficulty)(Boss *self, s32 difficulty);                                          /* 48 */
    void (*ready)(Boss *self);                                                                  /* 4C */
    void (*go)(Boss *self);                                                                     /* 50 */
    void (*idle)(Boss *self);                                                                   /* 54 */
} BossVt;
typedef struct { u8 pad0[0x14]; fx32 height, scale; } BossKind;
typedef struct { u8 pad0[0x10]; void *listSize; u8 pad14[0x10]; } BossModel;
struct Boss {
    const BossVt *vt;               /* 0 */
    u8 pad4[0x10];
    const BossKind *kind;           /* 14 */
    u8 pad18[0x8];
    Vec pos;                        /* 20 */
    Vec velocity;                   /* 2C */
    u8 pad38[0x4];
    fx32 angle;                     /* 3C */
    u8 pad40[0x8];
    const void *vt2;                /* 48 */
    u8 pad4C[0x20];
    s16 polygon;                    /* 6C */
    u8 flags;                       /* 6E */
    u8 pad6F[0x9];
    s32 turnCount;                  /* 78 */
    u8 body;                        /* 7C */
    u8 pad7D[0x33];
    s32 bodyAngle;                  /* B0 */
    BossModel model;                /* B4 */
    u8 anim;                        /* D8 */
    u8 padD9[0xB7];
    Mtx43 matrix;                   /* 190 */
    s32 light;                      /* 1C0 */
    fx32 shadowScale;               /* 1C4 */
    s32 tilt;                       /* 1C8 */
    fx32 speed;                     /* 1CC */
    fx32 radiusX;                   /* 1D0 */
    fx32 radiusY;                   /* 1D4 */
    fx32 radiusZ;                   /* 1D8 */
    s32 voice;                      /* 1DC */
    s32 barIcon;                    /* 1E0 */
    u32 lapTimes[3];                /* 1E4 */
    s32 lap;                        /* 1F0 */
    u16 node;                       /* 1F4 */
    u16 behind;                     /* 1F6: the player is before it */
    fx32 lapPart;                   /* 1F8: of the lap done */
    fx32 progress;                  /* 1FC: laps and the part of this one */
    fx32 best;                      /* 200: the furthest it has been */
    u8 finished;                    /* 204 */
    u8 pad205[0x3];
    s32 laps;                       /* 208 */
    s32 difficulty;                 /* 20C */
};

typedef struct Trail {
    u8 pad0[0x3C];
    fx32 angle;                     /* 3C */
    u8 pad40[0x8C];
    Vec from;                       /* CC */
    Vec to;                         /* D8 */
    u8 padE4[0xC];
    fx32 far;                       /* F0: nothing is drawn beyond this */
} Trail;

typedef struct { u8 pad0[0x28]; s32 flags; u8 pad2C[0x18]; } Hitbox;
typedef struct WalkerBoss {
    Boss b;                         /* 0 */
    void *skeleton;                 /* 210 */
    u8 pad214[0x4];
    u8 stepped;                     /* 218: the first two feet are down */
    u8 pad219[0x3];
    s32 stepSound;                  /* 21C */
    u8 pad220[0x4];
    Vec feet[4];                    /* 224 */
    Vec head;                       /* 254 */
    Hitbox legs[2];                 /* 260 */
    Hitbox headBox;                 /* 2E8 */
    Hitbox bodyBox;                 /* 32C */
    Trail *trail;                   /* 370 */
    u8 pad374[0x4];
    fx32 height;                    /* 378 */
} WalkerBoss;

typedef struct { u8 pad0[0xC8]; s32 path; } IntroCamera;
typedef struct BossIntro {
    s16 frames;                     /* 0 */
    u8 pad2[0x2];
    s32 state;                      /* 4 */
    s32 lastState;                  /* 8 */
    Sprite *sign;                   /* C: READY, then GO */
    IntroCamera *camera;            /* 10 */
    void *raceCamera;               /* 14 */
    fx32 zoom;                      /* 18 */
    u32 since;                      /* 1C */
    _Bool falseStart;               /* 20 */
    u8 pad21[0x3];
    s32 boost;                      /* 24: 11 good, 12 perfect */
    s32 music;                      /* 28 */
    s64 level;                      /* 2C: of the microphone, then its mean */
} BossIntro;

typedef struct BossOutro {
    s16 frames;                     /* 0 */
    u8 pad2[0x2];
    s32 state;                      /* 4 */
    s32 lastState;                  /* 8 */
    Sprite *sign;                   /* C */
} BossOutro;

/* A thing that is seen on the touch screen, and what the player drives with there. */
typedef struct { u8 pad0[0xC]; s32 kind; } MapObject;
typedef struct RaceControl RaceControl;
typedef struct {
    void *slots00[12];
    MapObject *(*takeTapped)(RaceControl *self);                /* 30: what was tapped since the last time */
    void *slots34[3];
    void (*show)(RaceControl *self);                            /* 40 */
    void (*showHorn)(RaceControl *self);                        /* 44 */
} RaceControlVt;
struct RaceControl { const RaceControlVt *vt; };

typedef struct BossRace {
    const void *vt;                 /* 0 */
    u8 pad4[0xC];
    s32 frame;                      /* 10 */
    u8 pad14[0xA];
    s16 fadeSpeed;                  /* 1E */
    u8 pad20[0x8];
    u8 objects28;                   /* 28: a list of objects */
    u8 pad29[0x37];
    Boss *boss;                     /* 60 */
    s32 hud;                        /* 64: one bit for each part of the display that is up */
    const Level *level;             /* 68 */
    s32 bossIndex;                  /* 6C */
    s32 mode;                       /* 70: 0 the first race, 1 the second, 2 against others */
    u8 objects74;                   /* 74: the objects of the track */
    u8 pad75[0x37];
    NodeTable nodes;                /* AC */
    u8 pad2B4[0x14];
    u8 places;                      /* 2C8: what stands on the track and makes it */
    u8 pad2C9[0x3F];
    BossList2 colliders;            /* 308 */
    u8 pad314[0x1FC];
    void *track;                    /* 510 */
    u8 scene;                       /* 514: what is drawn in 3D */
    u8 pad515[0x9F];
    u8 sprites5B4;                  /* 5B4 */
    u8 pad5B5[0x1F];
    u8 stateNew;                    /* 5D4 */
    u8 pad5D5[0x3];
    BossIntro *intro;               /* 5D8 */
    BossOutro *outro;               /* 5DC */
    u8 keys;                        /* 5E0 */
    u8 pad5E1[0x13];
    u8 cameras;                     /* 5F4 */
    u8 pad5F5[0x63];
    u8 waterPlaces;                 /* 658 */
    u8 pad659[0x23];
    void *map;                      /* 67C */
    u8 triggers;                    /* 680 */
    u8 pad681[0x13];
    u8 path;                        /* 694 */
    u8 pad695[0xB];
    CourseBar bar;                  /* 6A0: the two heads on the bar of the course */
    u8 pad6A4[0x44];
    s32 lastNode;                   /* 6E8 */
    s32 laps;                       /* 6EC */
    fx32 lapShare;                  /* 6F0: one through the number of laps */
    u32 startTime;                  /* 6F4 */
    u8 pad6F8[0x2C];
    s32 result;                     /* 724: 1 won, 2 lost */
    RaceControl *control;           /* 728: how the player drives against others: the pen or the wheel */
    u8 pad72C[0x4];
    fx32 lapLength;                 /* 730 */
    s32 fade;                       /* 734 */
} BossRace;

#endif
