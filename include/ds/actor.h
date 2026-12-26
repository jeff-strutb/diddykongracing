/* actor.h: what every object of a level is built on: its place, its state, the body others run into, how it is drawn;
   and the functions of the game that such objects call. */
#ifndef DS_ACTOR_H
#define DS_ACTOR_H
#include "ds.h"
extern "C" {
#include "nitro.h"
}

struct Actor;
typedef void (Actor::*ActorState)();            /* two words: the function, or its place in the table */

#define ACTOR_DEAD 1                            /* flags: to be taken away */
#define ACTOR_NEW_STATE 2                       /* the state has not run yet */

typedef struct { u8 head; u8 player; u8 pad02[2]; s32 id; u8 target; u8 pad09[3]; } ActorMessage;     /* C */
#define MESSAGE_KIND(m) ((m)->head & 0x3F)

struct HitBody;

/* A thing without a body: a place, a state, and what the level's file says of it. */
struct Actor {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void deleteSelf();                  /* +0C */
    virtual void onMeet(HitBody *mine, void *other);    /* +10 */
    virtual void onHit(void *contact);          /* +14 */
    virtual void trigger();                     /* +18 */
    virtual void receive(ActorMessage *message);        /* +1C */
    u8 pad04[8];
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    s32 *setup;                                 /* 14: the level file's record */
    ActorState state;                           /* 18: runs once a frame */
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38: 360 << 12 to the turn; y is the heading */
    u8 flags;                                   /* 44 */
    u8 range;                                   /* 45 */
    u8 order;                                   /* 46: place in the list of objects */
    u8 f47;
};

/* A thing that is drawn: a second table for the list of drawn things at 48, and in the first one more functions behind
   the place of that second table. */
struct Solid : Actor {
    virtual void v20();                         /* +20 */
    virtual void v24();                         /* +24: these two are words of the second table */
    virtual void v28();                         /* +28 */
    virtual void v2C();                         /* +2C */
    virtual void v30();                         /* +30 */
    const void *vtDrawn;                        /* 48 */
    u8 pad4C[0x20];
    s16 list;                                   /* 6C: the cached display list, -1 none */
    u8 seen;                                    /* 6E: bits 0 and 1 set while a view shows it */
    u8 f6F;
    u8 pad70[8];
};

/* the ball, or the way of one in this frame, that others run into */
struct HitBody {
    const void *vt;                             /* 00 */
    u8 pad04[8];
    Vec from, to;                               /* 0C, 18 */
    u8 pad24[4];
    u32 flags;                                  /* 28: 1 off, 2 the way from the last place is tried too */
    s32 id;                                     /* 2C: of its object */
    s32 kind;                                   /* 30 */
    s32 one;                                    /* 34: set to 1 as it is made; no reader found */
    u32 meets;                                  /* 38: a bit for each kind it reacts to */
    fx32 radius;                                /* 3C */
    Actor *owner;                               /* 40 */
};                                              /* 44 */

/* the numbers of a texture in video memory */
typedef struct { s32 format, sizeS, sizeT, f0C, width, height; u32 address, palette; s32 f20; } Texture;         /* 24 */
/* a texture with frames */
typedef struct { s16 f0, f2, f4; u16 f6; void *file; } TextureAnim;     /* 0C */
typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } ActorModel;    /* 24 */
/* a flat picture that always faces the view */
typedef struct { s32 f00, f04; s32 texture; fx32 width, height; s32 colour; } Billboard;        /* 18 */
/* where something is on one of the level's paths */
typedef struct { u8 pad00[0x34]; } PathMover;

/* the triangles of the ground under a shadow */
typedef struct { u32 f00; u16 max; u16 f06; u32 f08, f0C; u8 triangle[20][0x38]; } Shadow;

typedef struct { Vec eye; u8 pad0C[4]; Vec pos; } ViewCamera;
/* what an object is drawn for: where it is seen from */
typedef struct { Vec eye; Mtx43 matrix; } DrawView;
typedef struct { ViewCamera *camera; u8 pad04[0x24]; u8 detail; } Views;        /* 28: what drawBudgetPayObject measures from */
typedef struct { s32 f00; void *ground; } Course;

/* what a line hits in the ground; there is room for one */
typedef struct { const void *filter; s16 max, count; u32 nearest[2]; u8 hit[0x38]; } GroundHits;        /* 48 */

extern "C" {

extern Random gRandom;
extern Views *gCameras;
extern u32 gFrame;                          /* the frame counter */
extern void *gObjects;                        /* all objects */
extern void *gNet;                        /* the other machines */
extern void *gSetups;                        /* the level's paths */
extern s32 gLevel;                          /* the level */
extern void *gColliders;                        /* all bodies */
extern Course *gGround;

/* an object */
void *solidObjectInit(void *self);                /* made and unmade, the drawn kind */
void solidObjectDestroy2(void *self);
void objectDestroy2(void *self);                 /* unmade, the plain kind */
BOOL objectIsNewState(void *self);                 /* TRUE once after the state was set */
void objectSetState(void *self, ActorState next);
void objectKill(void *self);                 /* to be taken away */
void objectMakeMtx(void *self, const Vec *way, Mtx43 *m);
void objectSetBody(void *self, HitBody *body, s32 kind, fx32 radius);
void objectReceive(void *self, ActorMessage *message);
void solidObjectSetBox(void *self, const Vec *middle, fx32 x, fx32 y, fx32 z);      /* the box that is tested against the views */
void *objectListMakeOwn(void *all, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);        /* a new one */
void *objectListFindId(void *all, s32 id);         /* the one with this number */
void objectFree(void *p);
void netMessagesPost(void *net, void *data, s32 size, s32 to);
void placedGetMtx(void *self, Mtx43 *m);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedGetPos(void *self, fx32 *x, fx32 *y, fx32 *z);
void placedGetRot(void *self, fx32 *x, fx32 *y, fx32 *z);
BOOL playersAreMany(void);
s32 playersGetLocal(void);
BOOL sceneIsBoss(s32 level);                  /* one of the battle levels */
void mapAdd(void *self, s32 icon, s32 icon2, s32 a, s32 b);      /* a mark on the map */
void mapRemove(void *self);                 /* no longer */

/* its body, its path */
void colliderInit(HitBody *body);
void colliderPlace(HitBody *body, const Vec *at);
void colliderSetKind(HitBody *body, s32 kind);    /* it reacts to this kind */
void colliderListAdd(void *all, HitBody *body);
void colliderListTake(void *all, HitBody *body);
void splineDestroy(PathMover *path);
void splineStartAtId(PathMover *path, s32 id, void *paths, s32 kind);
void splineGetPos(PathMover *path, fx32 *distance, Vec *pos);

/* numbers */
fx32 fxSin(fx32 angle);                 /* sine */
fx32 fxCos(fx32 angle);                 /* cosine */
fx32 fxSinCos(fx32 angle, fx32 *sine);     /* both, returns the cosine */
fx32 vecDistanceSquared(const Vec *a, const Vec *b); /* the square of the distance */
fx32 vecLengthSquared(const Vec *v);               /* the length */
void vecFill(Vec *v, fx32 all);
s32 fxClamp(s32 x, s32 low, s32 high);    /* held between */
s32 fxWrap(s32 x, s32 low, s32 high);    /* round and round between */
fx32 fxStep(fx32 x, fx32 to, fx32 step);
s32 remainderS32(s32 a, s32 b);
void vecScale(fx32 s, const Vec *v, Vec *out);
void mtx43FromAngles(Mtx43 *m, const Vec *angle, s32 order);

/* files and drawing */
void *assetGet(s32 file);
void modelLoad(ActorModel *model, s32 file);
void modelDestroy(ActorModel *model);
void modelFinish(ActorModel *model, GXDLInfo *list);
void modelBegin(ActorModel *model, void *eye, Mtx43 *at, GXDLInfo *list);
void billboardLoad(Billboard *b, void *file, s32 a);
void billboardDrawAt(Billboard *b, void *view, GXDLInfo *list, Vec *at);
void textureGetState(s32 texture, Texture *out);
s32 textureUse(u32 hash, s32 a);
void texFlipInit(TextureAnim *anim, void *file, s32 a);
void texFlipSetFrame(TextureAnim *anim, Texture *out, s32 frame);
void texFlipDestroy(TextureAnim *anim);
fx32 drawBudgetPayObject(u8 *detail, Vec *at, s32 id, s32 far);       /* 0 to 1, the nearer the more */
void listVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z);     /* a vertex */
void listTexCoord(GXDLInfo *list, fx32 s, fx32 t);             /* a texture coordinate */
void drawListBegin(GXDLInfo *list);             /* begins a list, ends it */
void drawListEnd(GXDLInfo *list);
void keptListBegin(s32 size, s16 *id, GXDLInfo *list);          /* a list that is kept */
void keptListDraw(s32 id);
void keptListEnd(s32 id, GXDLInfo *list);
void billboardDraw(void *eye, GXDLInfo *list, Vec *at, fx32 width, fx32 height, s32 colour, Texture *texture);
s32 shadowListSize(s32 triangles);               /* the room a shadow takes in a list */
void shadowDraw(void *ground, Shadow *shadow, s32 a, Vec *at, fx32 size, Texture *texture, GXDLInfo *list, s32 b, s32 c);

/* sounds */
s32 soundPlaySimple(s32 sound, s32 volume, s32 a, s32 b);
s32 soundPlayAt(s32 sound, s32 volume, s32 a, Vec *at, s32 b);
s32 soundPlay(s32 sound, s32 volume, s32 a, s32 b, s32 pan, fx32 pitch, s32 c, s32 d);
BOOL soundIsPlaying(s32 sound);                  /* still plays */
void soundStop(s32 sound);                  /* stops */
void soundSetVolume(s32 sound, s32 volume);
s32 soundGetVolumeAt(s32 volume, Vec *at, Vec *ear, fx32 range, s32 falloff);
s32 soundGetVolumeFrom(s32 volume, Vec *at, ViewCamera *camera);

}

/* 0 to max-1. MATH_Rand32 of nitro.h, but with a product of two 64-bit values, as the game's objects have it */
static inline u32 actorRand(u32 max)
{
    gRandom.x = (s64) gRandom.mul * (s64) gRandom.x + gRandom.add;
    if (max == 0)
        return (u32) (gRandom.x >> 32);
    return (u32) ((s64) (gRandom.x >> 32) * max >> 32);
}

static inline ActorState actorGetState(Actor *self)
{
    return self->state;
}

static inline fx32 actorAbs(fx32 x)
{
    fx32 sign = x >> 31;
    return (x ^ sign) - sign;
}

/* the heading of a direction */
static inline fx32 actorHeading(const Vec *way)
{
    return (fx32) (((s64) FX_Atan2Idx(way->x, -way->z) * 0x1680000 + 0x80000) >> 20);
}

#endif
