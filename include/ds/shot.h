/* shot.h: the missile a racer fires, base of all that fly. */
#ifndef SHOT_H
#define SHOT_H
#include "courseobject.h"

/* the smoke is an object of its own that is carried along */
typedef struct ShotSmoke ShotSmoke;

typedef struct Shot Shot;
struct Shot : CourseObject {
    virtual void fly();                         /* +34 */
    virtual void explode();                     /* +38 */
    virtual void move();                        /* +3C */
    virtual void draw(Camera *cam);             /* +40 */
    virtual void launch(u32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead,
                        bool isAnimated);       /* +44 */
    CourseObject *shooter;                      /* 078 */
    Collider collider;                          /* 07C */
    ShotSmoke *smoke;                           /* 0C0 */
    void *material;                             /* 0C4 */
    Model model;                                /* 0C8 */
    Mtx43 mtx;                                  /* 0EC */
    u32 owner;                                  /* 11C: the number of the racer who fired it */
    Vec way;                                    /* 120: its direction, of length one */
    fx32 speed;                                 /* 12C */
    u16 age;                                    /* 130: frames */
    u32 life;                                   /* 134 */
    _Bool followsGround;                        /* 138 */
    _Bool hitsWalls;                            /* 139 */
    _Bool hitsOwner;                            /* 13A */
    _Bool isOurs;                               /* 13B: this machine decides whom it hits */
    u32 hitFlags;                               /* 13C: what the racer gets that it hits */
    s32 sound;                                  /* 140 */
};

#endif
