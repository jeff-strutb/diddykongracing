/* snowballStart.cpp: how the snowball begins. snowball.cpp has all the rest of it. */
#include "actor.h"

typedef struct { u8 pad00[0xC]; void *face; } SnowballIcon;

struct SnowballThing : Solid {
    u8 rolling;                                 /* 78 */
    u8 pad79[3];
    PathMover path;                             /* 7C */
    fx32 distance;                              /* B0 */
    u8 padB4[0x30];
    ActorModel model;                           /* E4 */
    Mtx43 matrix;                               /* 108 */
    s32 shadowTexture;                          /* 138 */
    fx32 shadowSize, speed, turn;               /* 13C */
    fx32 angle;                                 /* 148 */
    Vec box;                                    /* 14C */
    HitBody body;                               /* 158 */
    fx32 size, fullSize;                        /* 19C */
    fx32 radius;                                /* 1A4 */
    s32 sound;                                  /* 1A8 */
    SnowballIcon *icon;                         /* 1AC: on the map */
};

extern "C" {

void *mapGet(void);
SnowballIcon *mapFindMarker(void *map, void *thing, s32 layer, s32 a);
void snowballGrow(SnowballThing *self);        /* its size, and all that follows from it */
void snowballFindPath(SnowballThing *self);        /* its path */

/* @implements main:02025CC8 ds snowballStart */
void snowballStart(SnowballThing *self)
{
    void *map;

    modelLoad(&self->model, 0x36B);
    self->size = 0x1000;
    self->fullSize = 0x4000;
    snowballGrow(self);
    self->shadowTexture = textureUse(0x3DF99785, 0);
    snowballFindPath(self);
    self->rolling = 0;
    self->angle = 0;
    mapAdd(self, 0x756, 0x79F, 1, 1);
    map = mapGet();
    if (map)
        self->icon = mapFindMarker(map, self, 0, 0);
    self->rot.y += 0x40000;
    objectSetBody(self, &self->body, 0xD, 0x666);
    colliderListAdd(gColliders, &self->body);
    self->body.flags |= 2;
}

}
