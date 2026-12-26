/* worldobject.h: what every object of a level has: its place, the function of its present state, its box; and the emitter
   of particles that is built on it. Include it inside extern "C", after ds.h and nitro.h. */
#ifndef DS_WORLDOBJECT_H
#define DS_WORLDOBJECT_H

typedef struct WorldObject WorldObject;
typedef void (WorldObject::*ObjectState)();     /* two words: the function, and what to add to self */

typedef struct Racer Racer;
typedef struct { u8 pad00[0x10]; Vec pos; } ViewCamera;
typedef struct { ViewCamera *camera; u8 pad04[0x24]; u8 detail; } ViewCameras;          /* detail 28: how far things are drawn fully */
typedef struct { s32 f00; void *ground; } Course;
typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } ObjectModel;           /* 24 bytes */
typedef struct { u8 f00[0x24]; } ObjectLight;

/* What a thing standing still or going along a path runs into others with. */
typedef struct {
    const void *vt;
    u8 pad04[8];
    Vec from, to;                               /* 0C, 18: the way of this frame */
    u8 pad24[8];
    s32 id;                                     /* 2C: of the object */
    s32 kind;                                   /* 30 */
    s32 shape;                                  /* 34: 1 a ball, 2 a cylinder */
    u32 mask[1];                                /* 38 */
    fx32 radius;                                /* 3C */
    WorldObject *owner;                         /* 40 */
} ObjectBody;

/* Where something is on one of the course's paths. */
typedef struct { u8 pad00[0x10]; fx32 *lengths; s32 count; u8 pad18[0x1C]; } ObjectPath;

/* The triangles of the ground under a shadow; a list has room for so many. */
#define SHADOW_LIST(n) struct { u32 f00; u16 max; u16 f06; u32 f08, f0C; u8 triangles[n][56]; }

struct WorldObject {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C */
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    s32 f04, f08;
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    void *setup;                                /* 14: its record in the level's file */
    ObjectState state;                          /* 18 */
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38 */
    u8 flags;                                   /* 44: 1 to be removed, 2 the state is new */
    u8 range;                                   /* 45: how near the player must be */
    u8 order;                                   /* 46: its place in the list goes by it */
    u8 f47;
};

/* An object that is drawn: the second table and its own place among the areas of the course. */
struct VisibleObject : WorldObject {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30();
    const void *vtDrawable;                     /* 48 */
    u8 pad4C[8];
    Vec boxMin, boxSize;                        /* 54, 60 */
    s16 list;                                   /* 6C: the kept display list, -1 none */
    u8 seen;                                    /* 6E: which views see it, one bit each */
    u8 f6F;
    s16 area;                                   /* 70 */
    u8 pad72[6];
};

/* An emitter keeps an array for each thing its particles have; the flags say which. */
#define EMIT_POS 1
#define EMIT_OFFSET 2
#define EMIT_SPEED 4
#define EMIT_COLOUR 0x20
#define EMIT_AGE 0x40
#define EMIT_DEAD 0x80

struct Emitter : VisibleObject {
    virtual void spawn(u16 i);                  /* +34 */
    virtual void move(u16 i);                   /* +38 */
    virtual void moveAll();                     /* +3C */
    virtual void copy(u16 to, u16 from);        /* +40 */
    virtual void draw(void *view);              /* +44 */
    void *model;                                /* 78 */
    u8 pad7C[4];
    void *material;                             /* 80 */
    void *arrays;                               /* 84 */
    u32 has;                                    /* 88 */
    Vec *at;                                    /* 8C */
    Vec16 *offset;                              /* 90 */
    Vec16 *speed;                               /* 94 */
    u16 *angle;                                 /* 98 */
    s16 *cosine;                                /* 9C */
    s16 *sine;                                  /* A0 */
    s16 *sizes;                                 /* A4: of each */
    u16 *colour;                                /* A8 */
    u16 *age;                                   /* AC */
    u8 *dead;                                   /* B0 */
    u8 *life;                                   /* B4: also how opaque, 31 is full */
    u16 max;                                    /* B8 */
    u16 count;                                  /* BA */
    s16 size;                                   /* BC */
    u16 drawColour;                             /* BE */
    u8 plain;                                   /* C0: drawn without turning */
    u8 opaque;                                  /* C1: the life is not used for drawing */
    u8 unseen;                                  /* C2: makes particles even where no view sees it */
    u8 fC3;
    u32 drawFlags;                              /* C4: 4 the places are in the world */
};

extern Random gRandom;
extern s32 gFrame;                          /* the frame counter */
extern ViewCameras *gCameras;
extern void *gObjects;                        /* the maker of objects */
extern s32 gLevel;                          /* the track */
extern Course *gGround;

/* the object */
extern WorldObject *objectInit(void *self);                  /* made */
extern void objectDestroy2(void *self);                          /* unmade */
extern BOOL objectIsNewState(void *self);                          /* is this the state's first frame? */
extern void objectSetState(void *self, ObjectState state);
extern void objectKill(void *self);                          /* to be removed */
extern void objectSetBody(void *self, ObjectBody *body, s32 kind, fx32 radius);
extern void objectReceive(void *self, u8 *message);
extern void *solidObjectInit(void *self);
extern void *solidObjectDestroy2(void *self);
extern void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
extern s32 assetGet(s32 file);
extern void *objectListMakeOwn(void *maker, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
extern void objectFree(void *p);
extern void mapRemove(void *self);
extern void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);
extern void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
extern void placedGetPos(void *self, fx32 *x, fx32 *y, fx32 *z);
extern void placedGetMtx(void *self, Mtx43 *m);
extern BOOL playersAreMany(void);
extern s32 playersGetLocal(void);
extern s32 playersGetLocalSlot(void);

/* its body, its path */
extern void colliderSetKind(ObjectBody *body, s32 with);
extern void colliderListAdd(void *bodies, ObjectBody *body);
extern void splineDestroy(ObjectPath *path);
extern void splineStartAtId(ObjectPath *path, s32 id, void *paths, s32 kind);
extern void splineGetMatrix(ObjectPath *path, fx32 *distance, Vec *pos, Vec *scale, Mtx43 *matrix);

/* drawing */
extern void drawListBegin(GXDLInfo *info);
extern void drawListEnd(GXDLInfo *info);
extern void keptListBegin(s32 size, s16 *list, GXDLInfo *info);
extern void keptListDraw(s32 list);
extern void keptListKeep(s32 list);
extern void keptListEnd(s32 list, GXDLInfo *info);
extern s32 shadowListSize(s32 triangles);                        /* the room a shadow takes in a list */
extern void shadowDraw(void *ground, void *shadow, s32 a, Vec *at, fx32 size, ObjectLight *light, GXDLInfo *info, s32 b, s32 c);
extern void modelLoad(ObjectModel *model, s32 file);
extern void modelDestroy(ObjectModel *model);
extern void modelFinish(ObjectModel *model, GXDLInfo *info);
extern void modelBegin(ObjectModel *model, void *eye, Mtx43 *matrix, GXDLInfo *info);
extern void textureGetState(void *light, ObjectLight *out);
extern void *textureUse(u32 hash, s32 a);

/* sound: a volume over 0x143 is heard */
extern s32 soundPlaySimple(s16 sound, s32 volume, s32 a, s32 b);
extern s32 soundPlay(s16 sound, s32 volume, s32 a, s32 pitch, s32 pan, fx32 speed, s32 loop, s32 b);
extern BOOL soundIsPlaying(s32 sound);
extern void soundStop(s32 sound);
extern void soundSetVolume(s32 sound, s32 volume);
extern void soundSetPitch(s32 sound, s32 pitch);
extern s32 soundGetVolumeAt(s32 volume, Vec *pos, Vec *ear, fx32 range, fx32 part);
extern s32 soundGetVolumeFrom(s32 volume, Vec *pos, ViewCamera *camera);

/* the emitter */
extern s32 drawBudgetPayObject(u8 *detail, Vec *pos, s32 id, s32 max);                        /* 0 to 1, by the distance to the view */
extern void particlesCreate(void *self, u32 has, s32 max);
extern void particlesAlloc(void *self, u32 has);
extern void particlesDestroyBase(void *self);
extern void particlesSetMax(void *self, u16 max);
extern void particlesSetTexture(void *self, s32 model);
extern void particlesEmit(void *self, u16 count);                                       /* that many more */
extern void particlesKill(void *self, u16 i);                                           /* this one is over */
extern void particlesSetScale(void *self, s32 size);
extern void particlesSetOffset(void *self, u16 i, s16 x, s16 y, s16 z);                      /* the offset */
extern void particlesSetOffsetIn(void *self, u16 i, s32 radius);                               /* anywhere in a ball */
extern void particlesSetPosIn(void *self, u16 i, fx32 radius);
extern void particlesSetVelocity(void *self, u16 i, s16 x, s16 y, s16 z);                      /* the speed */
extern void particlesSetSpread(void *self, u16 i, s32 up, s32 aside, s16 spread);
extern void particlesSetVelocityIn(void *self, u16 i, s16 speed);
extern void particlesAddRise(void *self, u16 i, s16 gravity);
extern void particlesMoveOffset(void *self, u16 i);                                           /* the offset goes on by the speed */
extern void particlesMove(void *self, u16 i);                                           /* the place does */

static inline void objectSetPos(WorldObject *self, const Vec *to) {
    self->pos.x = to->x;
    self->pos.y = to->y;
    self->pos.z = to->z;
}

/* 0 .. max-1. The upper half is not taken into a value of its own, as MATH_Rand32 of nitro.h does. */
static inline u32 objectRandom(u32 max) {
    Random *r = &gRandom;

    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0)
        return (u32) (r->x >> 32);
    return (u32) ((s64) (r->x >> 32) * (s64) max >> 32);
}

static inline void objectCopyVec(Vec *to, const Vec *from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

#endif
