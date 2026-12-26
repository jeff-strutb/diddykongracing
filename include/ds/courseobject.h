/* courseobject.h: what everything placed on a course has in common, the sphere it is hit by, and the views of the
   world that such objects use. Things that are thrown, dropped, picked up or rubbed build on it. */
#ifndef COURSEOBJECT_H
#define COURSEOBJECT_H
#include "ds.h"
extern "C" {
#include "nitro.h"
}

typedef struct CourseObject CourseObject;

/* what an object does each frame until it is told otherwise */
typedef void (CourseObject::*ObjectStep)();

#define ABS(x) (((x) ^ ((x) >> 31)) - ((x) >> 31))

#define COLLIDER_OFF 1
#define COLLIDER_ON 2

/* the sphere, or the way of one between two frames, that others run into */
typedef struct {
    u8 pad00[0xC];
    Vec from, to;                               /* 0C, 18 */
    fx32 weight;                                /* 24 */
    u32 flags;                                  /* 28 */
    u32 owner;                                  /* 2C: the number of its object */
    s32 kind;                                   /* 30 */
    s32 one;                                    /* 34: set to 1 as the sphere is made; no reader found */
    u32 meets;                                  /* 38: a bit for each kind it reacts to */
    fx32 radius;                                /* 3C */
    CourseObject *object;                       /* 40 */
} Collider;                                     /* 44 */

typedef struct {
    u8 pad00[0x14];
    Vec speed;                                  /* 14 */
    Collider *other;                            /* 20 */
} ObjectContact;

/* what is sent to the other machines: the first byte holds the kind in its lower six bits */
#define MESSAGE_KIND(m) ((m)->head & 0x3F)
typedef struct { u8 head; u8 player; u8 pad02[2]; s32 id; u8 target, shooter; u8 pad0A[2]; } ObjectMessage;

struct CourseObject {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void destroyAndFree();              /* +0C */
    virtual void v10();
    virtual void hit(ObjectContact *contact);   /* +14 */
    virtual void v18();
    virtual void message(ObjectMessage *m);     /* +1C */
    virtual void v20();
    virtual void v24();                         /* two words that belong to the second table */
    virtual void v28();
    virtual void v2C(void *cam);
    virtual void v30();
    u8 pad04[8];
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10: a racer's number, otherwise one of its own */
    void *setup;                                /* 14 */
    ObjectStep step;                            /* 18 */
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38: degrees, 360 << 12 to the turn */
    u8 flags;                                   /* 44: 1 is to be removed, 2 the step is new */
    u8 pad45[3];
    const void *vtDrawable;                     /* 48 */
    u8 pad4C[0x20];
    s16 list;                                   /* 6C: the cached display list, -1 none */
    u8 inView;                                  /* 6E: a bit for each screen */
    u8 pad6F[9];
};                                              /* 78 */

/* the step it is at, as a value of its own */
static inline ObjectStep objectGetStep(CourseObject *self) {
    return self->step;
}

static inline fx32 fxAbs(fx32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void vecCopy(Vec *v, const Vec *from) {
    v->x = from->x;
    v->y = from->y;
    v->z = from->z;
}

/* the game's generator, 0 to max - 1. The upper half is taken as 64 bits, which is what makes the compiler load each upper
   word of the product on its own */
static inline s32 randomBelow(Random *r, s32 max) {
    r->x = (s64) r->mul * (s64) r->x + r->add;
    return (s32) ((s64) ((u64) r->x >> 32) * max >> 32);
}
#define RANDOM(max) randomBelow(&gRandom, max)

static inline s32 objectGetId(CourseObject *self) {
    return self->id;
}

/* the parts of the world in the order the ground gives them for a place or a line */
typedef struct { u8 pad00[8]; Vec16 normal; u8 pad0E[0x2A]; } GroundHit;                /* 38 */
typedef struct { const void *filter; s16 max, count; fx64c nearest; GroundHit hit[1]; } GroundHits;
typedef struct { const void *filter; s16 max, count; fx64c nearest; GroundHit hit[8]; } GroundHits8;
typedef struct { const void *filter; s16 max, count; fx64c nearest; GroundHit hit[10]; } GroundHits10;

typedef struct { u8 pad00[4]; void *ground; } Course;
typedef struct { Vec *listener; u8 pad04[0x24]; Vec player; } Scene;            /* 28: where the player is */
typedef struct { u8 pad00[0xC]; Vec pos; } Camera;
typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } Model;                 /* 24 */
typedef struct { u8 pad00[0x24]; } MaterialState;

extern "C" {

extern void *gObjects;                        /* all objects */
extern void *gNet;                        /* the other machines */
extern void *gColliders;                        /* all colliders */
extern Course *gGround;
extern Scene *gCameras;
extern s32 gLevel;                          /* the track */
extern u32 gFrame;                          /* the frame counter */
extern Random gRandom;

BOOL playersAreMany(void);
s32 playersGetLocal(void);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedGetPos(void *self, fx32 *x, fx32 *y, fx32 *z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(void *self, Mtx43 *m);
void mtx43FromAngles(Mtx43 *m, const Vec *rot, s32 order);
fx32 fxStep(fx32 x, fx32 to, fx32 step);
fx32 fxApproach(fx32 x, fx32 to, fx32 share);
void vecMultAdd64(fx64c t, const Vec *way, const Vec *from, Vec *out);

s32 assetGet(s32 file);
BOOL objectIsNewState(void *self);                                 /* the step is new */
void objectSetState(void *self, ObjectStep step);
void objectKill(void *self);                                 /* is removed at the end of the frame */
void objectMakeMtx(void *self, const Vec *way, Mtx43 *m);
void objectSetBody(void *self, Collider *c, s32 kind, fx32 radius);
void objectReceive(void *self, ObjectMessage *m);
void *solidObjectDestroy2(void *self);
void solidObjectSetBox(void *self, const Vec *pos, fx32 w, fx32 h, fx32 d);
void *spriteObjectDestroy2(void *self);
void spriteObjectDraw(void *self, void *cam);
void spriteObjectSetAsset(void *self, s32 file);
s32 objectNewId(s32 player);
CourseObject *objectListMake(void *all, s32 kind, s32 x4, fx32 x, fx32 y, fx32 z, s32 id);
CourseObject *objectListMakeOwn(void *all, s32 kind, s32 x4, fx32 x, fx32 y, fx32 z);
CourseObject *objectListFindId(void *all, s32 id);
s32 fxClamp(s32 x, s32 low, s32 high);
s32 fxWrap(s32 x, s32 low, s32 high);                    /* round and round between the two */
void netMessagesPost(void *net, void *message, s32 size, s32 to);
void modelLoad(Model *m, s32 file);
void modelDestroy(Model *m);
void modelFinish(Model *m, GXDLInfo *l);
void modelBegin(Model *m, const Vec *eye, const Mtx43 *at, GXDLInfo *l);
void textureGetState(void *material, MaterialState *out);
void *textureUse(u32 id, s32 x);
s32 soundPlaySimple(s16 sound, s32 volume, u8 group, s32 x);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundSetVolume(s32 sound, s32 volume);
void soundSetPitch(s32 sound, s32 pitch);
void soundSetPos(s32 sound, const Vec *pos);
s32 soundGetVolumeFrom(fx32 volume, const Vec *pos, const Vec *listener);
void colliderPlace(Collider *c, const Vec *pos);
void colliderSetKind(Collider *c, s32 kind);
void colliderListAdd(void *all, Collider *c);
void colliderListTake(void *all, Collider *c);
void bitsWrite(u8 *bits, u32 at, u32 value, u32 count);
s32 bitsRead(const u8 *bits, u32 at, u32 count, BOOL isSigned);
void objectFree(void *p);
void mapAdd(void *self, s32 image, s32 palette, s32 turnKind, s32 kind);
void mapRemove(void *self);
fx32 fxSin(fx32 angle);                                 /* sine */
fx32 fxCos(fx32 angle);                                 /* cosine */
fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
fx32 vecLengthSquared(const Vec *v);                               /* the length */
void drawListBegin(GXDLInfo *l);
void drawListEnd(GXDLInfo *l);
void keptListBegin(s32 size, s16 *id, GXDLInfo *l);
void keptListDraw(s32 id);
void keptListEnd(s32 id, GXDLInfo *l);
s32 shadowListSize(s32 count);
BOOL sceneIsRace(s32 track);
void surfaceHitsInit(void *hits, s16 max, const void *filter);
BOOL areaTreeFindGround(void *ground, const Vec *from, Vec *out, Vec *normal, s32 *light, void *hits);
void areaTreeCollectNear(void *ground, const Vec *pos, fx32 radius, void *hits, BOOL x);
BOOL areaTreeHitBallLine(void *ground, const Vec *from, const Vec *to, fx32 radius, void *hits);
void shadowDrawOn(void *ground, GroundHit *hit, s32 count, fx32 size, const Vec *pos, s32 x, MaterialState *state,
                   GXDLInfo *l);
void shadowDraw(void *ground, void *hits, s32 x, const Vec *pos, fx32 size, MaterialState *state, GXDLInfo *l,
                   s32 y, s32 z);

}

#endif
