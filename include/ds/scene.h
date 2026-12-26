/* scene.h: a scene, the list of what stands in it, and how it gets on the screens. */
#ifndef DS_SCENE_H
#define DS_SCENE_H
#include "ds.h"
#include "nitro.h"

struct SceneView;

/* What stands in a scene. Its box says when it is out of sight. */
struct SceneItem {
    virtual void draw(SceneView *view);                     /* +00 */
    virtual s32 getRooms(void *rooms, const s16 **list);    /* +04: the rooms it stands in; 0: always tested by its box */
    SceneItem *prev;                /* 04 */
    SceneItem *next;                /* 08 */
    Vec corner;                     /* 0C */
    Vec size;                       /* 18 */
    s16 polygon;                    /* 24: its group of polygons, -1 none yet */
    u8 flags;                       /* 26: 1 2 seen on the upper, lower half; 4 8 only there; 10 hidden */
    u8 priority;                    /* 27: the lowest is drawn first */
};

typedef struct { SceneItem *head, *tail; s16 count; } SceneList;

/* The part of a scene an item is given to draw with. */
struct SceneView {
    Vec eye;                        /* 00 */
    Mtx43 matrix;                   /* 0C */
};

struct Scene {
    virtual Scene *destroy();                               /* +00 */
    virtual Scene *remove();                                /* +04 */
    virtual void begin(s32 kind);                           /* +08 */
    virtual void draw(fx32 x, fx32 y, fx32 z, const Mtx43 *matrix);   /* +0C: seen from there */
    virtual void end(s32 frame);                            /* +10 */
    virtual void makeProjection();                          /* +14 */
    void *rooms;                    /* 04: which room sees which */
    SceneView view;                 /* 08 */
    Mtx44 *projection;              /* 44 */
    SceneList items;                /* 48 */
    u8 useBoxes;                    /* 54 */
    u8 drawing;                     /* 55 */
    u32 *seenRooms;                 /* 58: a bit for each */
    s32 angle;                      /* 5C: of the view, 0x100000 a turn */
};

/* One picture on one screen. */
struct MainScene : Scene {
    Mtx44 matrix;                   /* 60 */
};

/* One picture over both screens, drawn half by half, a half in each frame. */
struct TallScene : Scene {
    s32 centreX;                    /* 60 */
    s32 centreY;                    /* 64 */
    Mtx44 matrix;                   /* 68 */
    Mtx44 upper;                    /* A8 */
    Mtx44 lower;                    /* E8 */
};

extern "C" {
Scene *sceneInit(Scene *self);
void sceneSetRooms(Scene *self, void *rooms);
void sceneSetAngle(Scene *self, s32 angle);
void sceneAdd(Scene *self, SceneItem *item, s32 priority);
void sceneRemove(Scene *self, SceneItem *item);
void sceneItemSetBox(SceneItem *self, const Vec *centre, fx32 x, fx32 y, fx32 z);
void sceneItemHide(SceneItem *self, BOOL hide);
}

#endif
