/* object.h: the things of a level and what holds them: the object itself, the one that is drawn, the one that is a
   picture, the one that is a model, the list of all, and the spawner that makes them when the player comes near.
   worldobject.h shows the same object to those who only use it; do not include both. */
#ifndef DS_OBJECT_H
#define DS_OBJECT_H
#include "ds.h"
#include "nitro.h"
#include "model.h"
#include "sprite.h"
#include "listener.h"

typedef struct Object Object;
typedef void (Object::*ObjectState)();          /* what the object does now: two words */

/* One record of the level's object file; behind it stand the values of its kind. */
typedef struct {
    s16 kind;                                   /* 00 */
    s16 f02;
    s16 range;                                  /* 04: how near the player must be; 1 it is not made by the spawner */
    s16 group;                                  /* 06: 0, or made only when the group is called */
    s32 x, y, z;                                /* 08 */
} Placement;

#define OBJECT_DEAD 1
#define OBJECT_NEW_STATE 2
#define OBJECT_JUST_MADE 4                      /* not yet updated in the frame it came in */

struct Object {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C */
    virtual void v10(); virtual void v14(); virtual void v18();
    virtual void receive(void *message);        /* +1C */
    Object *prev, *next;                        /* 04, 08 */
    s32 kind;                                   /* 0C */
    u32 id;                                     /* 10: 0 to 7 racers, from 0x100 the spawner's, from 1 << 28 made in the race */
    Placement *place;                           /* 14 */
    ObjectState state;                          /* 18 */
    Vec pos, scale, rot;                        /* 20, 2C, 38 */
    u8 flags;                                   /* 44 */
    u8 range;                                   /* 45 */
    u8 order;                                   /* 46: place in the list */
    u8 f47;
};                                              /* 48 bytes */

/* The second table of whatever is drawn, and its box among the areas of the course. */
typedef struct ObjectPart {
    const void *vt;                             /* 00 */
    struct ObjectPart *prev, *next;             /* 04, 08 */
    Vec boxMin, boxSize;                        /* 0C, 18 */
    s16 list;                                   /* 24: the kept display list, -1 none */
    u8 seen;                                    /* 26 */
    u8 f27;
    s16 areas[4];                               /* 28: -1 not looked up yet */
} ObjectPart;                                   /* 30 bytes */

struct SolidObject : Object {
    virtual s32 getAreas(void *tree, s16 **areas);      /* +20 */
    virtual void v24(); virtual void v28();     /* two words that begin the second table */
    ObjectPart part;                            /* 48 */
};                                              /* 78 bytes */

/* A flat picture made from a model file: the size of its vertices, the first of its textures. */
typedef struct {
    ModelFile *file;                            /* 00 */
    s32 f04;
    Texture *texture;                           /* 08 */
    fx32 width, height;                         /* 0C, 10 */
    u32 flags;                                  /* 14: how billboardDraw draws it */
} Billboard;                                    /* 18 bytes */

struct SpriteObject : SolidObject {
    Billboard picture;                          /* 78 */
    Vec middle;                                 /* 90 */
    fx32 sin, cos;                              /* 9C, A0: turned by so much */
};                                              /* A4 bytes */

/* what a thing is drawn for */
typedef struct {
    Vec eye;                                    /* 00 */
    Mtx43 matrix;                               /* 0C */
    Mtx44 *projection;                          /* 3C */
} ObjectView;

struct ModelObject : SolidObject {
    virtual void v2C(); virtual void v30();
    virtual void drawModel(ObjectView *view, Model *model, void *anim, Mtx43 *matrix, s16 *list);       /* +34 */
    virtual void draw(ObjectView *view);        /* +38 */
    Model model;                                /* 078 */
    u8 anim[0xB8];                              /* 09C */
    Mtx43 matrix;                               /* 154 */
};                                              /* 184 bytes */

/* A model shown on the screen itself: its position is counted in dots. */
struct ScreenModel : ModelObject {
    virtual void drawPlaced(ObjectView *view);  /* +3C: with everything set up */
    s32 turnOrder;                              /* 184 */
};

struct TouchObject;
struct TouchObjectListener : Listener { TouchObject *owner; };          /* 20 bytes */

typedef BOOL (*SurfaceTest)(u32 surface);

/* A model that can be touched with the pen: a circle on the lower screen follows it. */
struct TouchObject : ModelObject {
    virtual void measure();                     /* +3C: sets radius and height */
    virtual BOOL setCircle(s32 distance);       /* +40: FALSE when it is not on the screen */
    virtual void touched();                     /* +44 */
    virtual void setTouchable(BOOL on);         /* +48 */
    Sprite *marker;                             /* 184: shows where to touch; may be nothing */
    EventFilter event;                          /* 188 */
    TouchObjectListener listener;               /* 194 */
    u8 circle[0x2C];                            /* 1B4: the touch area */
    u8 isTouchable;                             /* 1E0 */
    u8 pad1E1[0xF];
    fx32 range;                                 /* 1F0: how far the player may be, squared */
    Vec box;                                    /* 1F4 */
    s32 screen[3];                              /* 200: where it is on the screen, and how deep */
    s32 screenRadius;                           /* 20C */
    fx32 radius, height;                        /* 210, 214: of what is touched, above the place */
    SurfaceTest blocks;                         /* 218: the surfaces one cannot touch it through */
};                                              /* 21C bytes */

/* The same with a flat picture in place of the model. */
struct TouchPicture : TouchObject {
    u8 isShown;                                 /* 21C */
    Billboard picture;                          /* 220 */
    s32 asset;                                  /* 238 */
    s32 f23C;
    Vec middle;                                 /* 240 */
    fx32 sin, cos;                              /* 24C, 250 */
    fx32 scaleX, scaleY;                        /* 254, 258 */
};                                              /* 25C bytes */

/* the arguments are read from the last to the first, as the original does everywhere */
static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

typedef struct SpawnEntry {
    struct SpawnEntry *prev, *next;             /* 00, 04 */
    Object *object;                             /* 08: nothing while it sleeps */
    Placement *place;                           /* 0C */
    s16 id;                                     /* 10 */
} SpawnEntry;                                   /* 14 bytes */

typedef struct { SpawnEntry *head, *tail; s16 count; } SpawnList;

typedef struct {
    s32 count;                                  /* 00: records in the file */
    s32 spawnable;                              /* 04: of them for the spawner */
    Placement *places;                          /* 08 */
    SpawnEntry *entries;                        /* 0C */
    s32 soughtKind;                             /* 10: a search through the records */
    Placement *cursor;                          /* 14 */
    s32 size;                                   /* 18: of the records, bytes */
    SpawnList awake, asleep, grouped;           /* 1C, 28, 34 */
} Spawner;                                      /* 40 bytes */

typedef struct {
    Object *head, *tail;                        /* 00, 04 */
    s16 count;                                  /* 08 */
    Object *cursor;                             /* 0C: a search */
    u32 sought;                                 /* 10: the kind or the id */
    Object *byId[8];                            /* 14: the racers */
    u8 updating;                                /* 34 */
} ObjectList;                                   /* 38 bytes */

extern "C" {
/* object.cpp */
Object *objectInit(Object *self);
Object *objectDestroy2(Object *self);
BOOL objectIsNewState(Object *self);
void objectSetState(Object *self, ObjectState state);
void objectKill(Object *self);
BOOL objectIsNear(Object *self);
void objectSetIdentity(Object *self, s32 kind, u32 id, s32 order);
void objectSetPlacement(Object *self, Placement *place, u32 id, s32 order);
SolidObject *solidObjectInit(SolidObject *self);
SolidObject *solidObjectDestroy2(SolidObject *self);
void solidObjectSetBox(SolidObject *self, Vec *middle, fx32 x, fx32 y, fx32 z);

/* modelobject.cpp, touchobject.cpp */
void modelObjectDraw(ModelObject *self, ObjectView *view);
void modelObjectDrawModel(ModelObject *self, ObjectView *view, Model *model, void *anim, Mtx43 *matrix, s16 *list);
void touchObjectStart(TouchObject *self);
void touchObjectUpdate(TouchObject *self);
void touchObjectMoveMarker(TouchObject *self);

/* drawing/billboardModel.cpp */
void billboardLoad(Billboard *self, ModelFile *file, u32 flags);
void billboardDrawAt(Billboard *self, void *view, GXDLInfo *list, const Vec *pos);
void billboardDrawTurnedAt(Billboard *self, void *view, GXDLInfo *list, const Vec *pos, fx32 sin, fx32 cos);

/* spawner.cpp */
void spawnerForget(Spawner *self, Object *object);

/* objectlist.cpp */
Object *objectListMakeFrom(ObjectList *self, Placement *place, u32 id);
}

#endif
