/* bossstates.h: a boss as its own methods see it, for the sources that hold the states each boss goes through.  The view
   of the race's side is bossrace.h; the two are not included together. */
#ifndef DS_BOSSSTATES_H
#define DS_BOSSSTATES_H
#include "ds.h"

/* What a boss does in a frame, its state: a pointer to a method, two words: the function, or the place in the table
   when bit 0 of the second is set.  The sources name the constants, which the compiler made, by their address. */
struct Boss;
typedef void (Boss::*Method)();

typedef struct { u8 pad0[0x18]; s16 normal[3]; u8 pad1E[0x2A]; } GroundHit;

/* a ball that runs from one point to the other in a frame */
typedef struct {
    u8 pad0[0xC];
    Vec from;                       /* C */
    Vec to;                         /* 18 */
    fx32 weight;                    /* 24 */
    u32 flags;                      /* 28: bit 0 in use */
    u32 id;                         /* 2C: the number of its object, for a racer his own */
    s32 kind;                       /* 30: 7 a racer, 0xB hurts, 0xD stops, 0xE a balloon, 0x15 a rocket */
    u8 pad34[0x8];
    fx32 scale;                     /* 3C */
    void *owner;                    /* 40 */
} Hitbox;

typedef struct { u8 pad0[0x20]; Hitbox *box; } Hit;

/* the object that leaves dust, spray or smoke behind a boss */
typedef struct {
    u8 pad0[0x20];
    Vec pos;                        /* 20 */
    u8 pad2C[0x10];
    fx32 angle;                     /* 3C */
    u8 pad40[0x88];
    s32 kind;                       /* C8: 1 dust, 2 heavier */
    Vec from;                       /* CC */
    Vec to;                         /* D8 */
    Vec speed;                      /* E4 */
    fx32 far;                       /* F0: nothing is drawn beyond this */
} Trail;

/* a point of the rail, as it stands in the file of places */
typedef struct {
    s16 kind;                       /* 0: 0xBE one with a meaning */
    u8 pad2[0x6];
    Vec pos;                        /* 8 */
    s32 what;                       /* 14: 1 a jump begins, or a long throw is allowed */
} RailPoint;

typedef struct {
    u8 pad0[0x10];
    fx32 *lengths;                  /* 10: how far along each point lies */
    s32 count;                      /* 14 */
    u8 pad18[0x1C];
} Rail;

typedef struct { u8 pad0[0x14]; fx32 height, scale; } BossKind;
typedef struct { u8 pad0[0x10]; s32 listSize; u8 pad14[0x10]; } Model;

struct Boss {
    virtual void start();                               /* +00 */
    virtual void update();                              /* +04 */
    virtual void destroy();                             /* +08 */
    virtual void free();                                /* +0C */
    virtual void slot10();                              /* +10: empty in every boss */
    virtual void takeHit(Hit *hit);                     /* +14 */
    virtual void slot18();                              /* +18: empty in every boss */
    virtual void receive(void *message);                /* +1C */
    virtual s32 getAreas(void *tree, s16 **areas);      /* +20 */
    virtual void slot24();                              /* +24: here and at +28 the table has data */
    virtual void slot28();                              /* +28 */
    virtual void partDraw();                            /* +2C */
    virtual void partDestroy();                         /* +30 */
    virtual void wait();                                /* +34: a state */
    virtual void run();                                 /* +38: a state */
    virtual void say(s32 which);                        /* +3C */
    virtual void moveBody();                            /* +40 */
    virtual void draw(void *view);                      /* +44 */
    virtual void setDifficulty(s32 difficulty);         /* +48 */
    virtual void ready();                               /* +4C */
    virtual void go();                                  /* +50 */
    virtual void halt();                                /* +54 */
    u8 pad4[0x10];
    const BossKind *kind;           /* 14 */
    Method state;                   /* 18 */
    Vec pos;                        /* 20 */
    Vec scale;                      /* 2C */
    Vec rot;                        /* 38: y is the way it looks */
    u8 f44;                         /* 44: bit 0 to be removed, bit 1 the state is new */
    u8 pad45[0x3];
    void *vt2;                      /* 48 */
    u8 pad4C[0x20];
    s16 polygon;                    /* 6C */
    u8 flags;                       /* 6E */
    u8 pad6F[0xD];
    Rail rail;                      /* 7C */
    fx32 way;                       /* B0: how far along the rail */
    Model model;                    /* B4 */
    u8 anim[0xB8];                  /* D8 */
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
    s16 behind;                     /* 1F6 */
    fx32 lapPart;                   /* 1F8 */
    fx32 progress;                  /* 1FC */
    fx32 best;                      /* 200 */
    _Bool finished;                 /* 204 */
    u8 pad205[0x3];
    s32 laps;                       /* 208 */
    s32 difficulty;                 /* 20C: 0 the first race, 1 the second, 2 against others */
};

/* the bar of the course with a head for each racer */
struct CourseBar {
    virtual void slot00(); virtual void slot04(); virtual void slot08();     /* not called here */
    virtual s32 add(s32 kind, s32 icon, s32 palette);   /* +0C */
};

struct RacerView {
    u8 pad0[0x20];
    Vec pos;                        /* 20 */
    u8 pad2C[0x95];
    u8 frozen;                      /* C1: nothing can hurt it now */
    u8 padC2[0x1C2];
    u32 hitFlags;                   /* 284: what has happened to it, one bit each: 2 blown up, 0x40 flattened */
    s32 hitTime;                    /* 288: frames it cannot be hurt */
};

/* as the original asked for it: a copy, compared with a constant that stands first */
static inline Method bossGetState(Boss *self)
{
    return self->state;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

extern "C" {

extern Random gRandom;
extern struct GameCameras { struct GameCamera { u8 pad0[0x10]; Vec pos; } *now; } *gCameras;
extern void *gObjects;                                /* the objects of the track */
extern void *gSetups;                                /* the places in the level's file */
extern s32 gLevel;                                  /* the level */
extern CourseBar *gCourseBar;
extern void *gColliders;                                /* the boxes that hit each other */
extern struct GameGround { u8 pad0[4]; void *ground; } *gGround;
extern void *gTrack;                                /* the shape of the track */
extern RacerView *gRacers[8];

s32 playersGetLocal(void);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxBump(fx32 a, fx32 b, fx32 t);
void vecLerp(Vec *a, Vec *b, Vec *to, fx32 t);
void mtx43FromAngles(Mtx43 *m, Vec *angles, s32 order);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void placedGetPos(void *self, fx32 *x, fx32 *y, fx32 *z);
void placedGetMtx(void *self, Mtx43 *m);
fx32 placedGetDistance(void *self, Vec *to);
BOOL areaTreeFindGround(void *ground, Vec *from, Vec *to, s32 a, s32 b, GroundHit *hit);
void surfaceHitsInit(GroundHit *self, s32 a, s32 b);
fx32 fxSin(fx32 angle);                         /* the sine */
fx32 fxCos(fx32 angle);                         /* the cosine */
fx32 fxAtan2(fx32 y, fx32 x);                     /* the angle */
fx32 animStateGetPos(void *skeleton);                     /* the frame it is at */
s32 animStateGetFrames(void *skeleton);                      /* the number of frames */
void animPlayerInit(void *anim);
void animPlayerAddAllBones(void *anim);
void *animPlayerGetLast(void *anim);
void animPlayerStartFile(void *anim, s32 file, s32 a, s32 b, s32 how, fx32 speed);
void animPlayerUpdate(void *anim, s32 which, fx32 speed);
void animPlayerUpdateSame(void *anim);
void animTrackSetData(void *skeleton, void *each, void *arg);
fx32 trackPartsGetWater(void *track, fx32 x, fx32 z, fx32 y, fx32 a);
BOOL objectIsNewState(void *self);                         /* is the state new? */
void objectSetState(void *self, Method next);            /* sets the state */
void objectKill(void *object);
void objectSetBody(void *self, Hitbox *box, s32 kind, fx32 scale);
void solidObjectSetBox(void *self, Vec *at, fx32 x, fx32 y, fx32 z);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
s32 randomBetween(Random *random, s32 low, s32 high);
void mtx43GetRow(Mtx43 *m, Vec *row, s32 which);
void modelLoad(Model *self, s32 file);
void modelDestroy(Model *self);
s32 textureUse(u32 name, s32 a);
void colliderSetKind(Hitbox *self, s32 with);
void colliderListAdd(void *boxes, Hitbox *box);
void colliderListTake(void *boxes, Hitbox *box);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
BOOL soundIsPlaying(s32 sound);                          /* does it still play? */
void soundStop(s32 sound);                          /* stops it */
void soundSetPitch(s32 sound, s32 pitch);
fx32 soundGetVolumeAt(fx32 volume, Vec *from, Vec *ear, fx32 reach, s32 a);
void splineStartAtId(Rail *self, s32 a, void *places, s32 kind);
void splineGetBetween(Rail *self, fx32 way, RailPoint **from, RailPoint **to, s32 a, s32 *next, fx32 *part);
s32 animPlayerGetLoops(void *anim);                          /* 1 at its end */
void splineGetMatrix(Rail *self, fx32 *way, Vec *pos, Vec *speed, Mtx43 *m);
void bossDustSetKind(Trail *self, s32 kind);
void bossDustSetLight(Trail *self, s32 tilt);
void bossDustEmit(Trail *self, s16 width, s32 a);
void objectFree(void *p);
void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);     /* its pictures on the map */
void mapRemove(void *self);

void bossDestroyBase(Boss *self);
void bossStart(Boss *self);
void bossUpdate(Boss *self);
void bossSetDifficulty(Boss *self, s32 difficulty);
void bossFaceWay(Boss *self);
void bossStopVoice(Boss *self);
s32 bossTiltWithGround(Boss *self, GroundHit *hit);

}

/* a number from 0 to n - 1 */
static inline u32 randomBelow(u32 n)
{
    gRandom.x = (s64) gRandom.mul * (s64) gRandom.x + gRandom.add;
    return (u32) (((gRandom.x >> 32) * n) >> 32);
}

#endif
