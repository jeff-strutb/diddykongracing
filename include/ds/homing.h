/* homing.h: the missile that others are built on, with what a homing one adds. shot.cpp has the functions of the plain one. */
#ifndef DS_HOMING_H
#define DS_HOMING_H
#include "actor.h"

struct TargetMark;                              /* the sign over the racer who is aimed at */
struct HomingShot;

/* a racer as a missile sees him */
struct ShotRacer : Solid {
    virtual void v34(); virtual void v38(); virtual void v3C(); virtual void v40(); virtual void v44(); virtual void v48();
    virtual void v4C(); virtual void v50(); virtual void v54(); virtual void v58(); virtual void v5C();
    virtual void blowUp(s32 a);                 /* +60 */
    u8 pad78[0x31];
    u8 finished;                                /* 0A9 */
    u8 padAA[0x17];
    u8 frozen;                                  /* 0C1 */
    u8 padC2[0x1C6];
    s32 hitTime;                                /* 288: still suffers from the last hit */
};

struct HomingShot : Solid {
    virtual void fly();                         /* +34 */
    virtual void explode();                     /* +38 */
    virtual void move();                        /* +3C */
    virtual void draw(void *view);              /* +40 */
    virtual void launch(s32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead, bool isAnimated);
    virtual void chase();                       /* +48 */
    virtual void hold();                        /* +4C */
    s32 f78;
    HitBody body;                               /* 7C */
    void *smoke;                                /* C0 */
    s32 material;                               /* C4 */
    ActorModel model;                           /* C8 */
    Mtx43 matrix;                               /* EC */
    s32 owner;                                  /* 11C: the number of the racer who fired it */
    Vec way;                                    /* 120: its direction, of length one */
    fx32 speed;                                 /* 12C */
    u16 age;                                    /* 130: frames */
    u32 life;                                   /* 134 */
    _Bool followsGround;                        /* 138 */
    _Bool hitsWalls;                            /* 139 */
    _Bool hitsOwner;                            /* 13A */
    _Bool isOurs;                               /* 13B */
    u32 hitFlags;                               /* 13C */
    s32 sound;                                  /* 140 */
    u8 isOwn;                                   /* 144: this console makes the gate it opens; others keep a distance here */
    u8 pad145[7];
    fx32 steerMost;                             /* 14C: how much of its way it gives up for the target's in a frame */
    fx32 steer;                                 /* 150: the same now */
    fx32 steerStep;                             /* 154: how fast that grows */
    s32 targetId;                               /* 158: the racer it is after, -1 none */
    s32 flySound;                               /* 15C */
    TargetMark *mark;                           /* 160 */
    s32 f164;
    union {
        struct {
            Vec place;                          /* 168: where the ring wants it */
            fx32 wantedSpeed;                   /* 174 */
            _Bool followsLater;                  /* 178: keeps to the ground once it is let go */
            u8 pad179[3];
            u8 pad17C[0x18];
        } orbit;
        struct {
            u8 pad168[8];
            ShotRacer *target;                  /* 170: the one in its sight */
            fx32 wandered;                      /* 174: set on the way without a target; no reader found */
            TargetMark *mark;                   /* 178 */
            ShotRacer *lastTarget;              /* 17C */
            s32 aura;                           /* 180: the one the target has, -1 none */
            fx32 pulse;                         /* 184: how fast it swells and shrinks */
            u8 shrinks;                         /* 188 */
            u8 pad189[3];
            s32 flash;                          /* 18C: how bright the screen gets */
            u8 flashing;                        /* 190 */
            u8 exploded;                        /* 191 */
        } bomb;
    } u;
};

extern "C" {

extern ShotRacer *gRacers[8];

/* the plain missile */
void shotStopSound(HomingShot *self);           /* its sound ends */
void shotMoveSound(HomingShot *self);           /* its sound goes with it */
void shotInitModel(HomingShot *self, s32 file); /* model and shadow */
void shotLaunch(HomingShot *self, s32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead,
                   bool isAnimated);            /* sends it off */
void shotEnd(HomingShot *self);           /* explodes in the next frame */
void shotAimAlong(HomingShot *self, Vec *way);
void shotMessage(HomingShot *self, ActorMessage *message);
void shotFly(HomingShot *self);           /* flies on */
void shotSetBox(HomingShot *self);           /* its box */
void shotInitCollider(HomingShot *self);           /* its body */
void shotCheckWalls(HomingShot *self, Vec *from, Vec *to);       /* the walls on its way */
void shotRemoveCollider(HomingShot *self);           /* no body any more */
void shotStartSmoke(HomingShot *self);           /* the smoke begins, goes with it, ends */
void shotMoveSmoke(HomingShot *self);
void shotEndSmoke(HomingShot *self);
/* the homing one */
void *missileDestroyBase(HomingShot *self);          /* unmade */
void missileSetSteer(HomingShot *self, fx32 most);
void missileStartHum(HomingShot *self);           /* its other sound begins, goes with it, ends */
void missileStopHum(HomingShot *self);
void missileMoveHum(HomingShot *self);
void pathMissileFindPlace(HomingShot *self);
void pathMissileSteer(HomingShot *self);           /* follows the way of the course */
void guidedMissileUpdate(HomingShot *self);           /* its update, chase and explosion */
void guidedMissileHunt(HomingShot *self);
void guidedMissileExplode(HomingShot *self);
void targetMarkSet(TargetMark *mark, ShotRacer *racer);

}

#endif
