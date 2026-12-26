/* hubobjects.h: what the objects of the open world share that are made in overlay 1: the head of every object of a level,
   the ones with a model, the ones the player can talk to, and the functions they call. */
#ifndef HUBOBJECTS_H
#define HUBOBJECTS_H
#include "ds.h"
#include "nitro.h"
#include "random.h"

struct Thing;
typedef void (Thing::*Think)();                 /* what an object does in a frame */

/* An object as the level file places it. */
struct Placement {
    s16 kind, size;
    s32 id;
    Vec pos;                                    /* 08 */
    union {                                     /* 14: what these mean depends on the kind */
        struct { s32 angle; fx32 scale; s32 camera; } turned;   /* most things; the camera a cannon is used with */
        struct { fx32 scale; s32 angle; } sized;                /* candles, and the target of kind 49 */
        struct { s32 route; fx32 near, far; } gate;             /* a gate of a race: the number of the race it begins, else 0 */
        struct { s32 number, angle; } start;                    /* where a racer is put */
        s32 values[4];
    };
};

struct Thing {
    virtual void init();                        /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void remove();                      /* +0C */
    virtual void v10();
    virtual void hit();                         /* +14 */
    virtual void v18();
    virtual void v1C();
    Thing *prev, *next;                         /* 04, 08 */
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    Placement *place;                           /* 14 */
    Think think;                                /* 18 */
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38: 0x100000 to a turn */
    u8 flags;                                   /* 44: 1 is to be removed, 2 think has just been set, 4 not updated */
    u8 range;                                   /* 45 */
    u8 order;                                   /* 46: place in the list of objects */
    u8 f47;
#ifdef THING_THINKS
    THING_THINKS                                /* the states a source defines constants for: a constant of an heir's type would
                                                   have to be made into a Think when the program starts */
#endif
};

/* An object that is drawn. Its second table lies right behind the first, so both are written here as one. */
struct Drawn : Thing {
    void *vt2;                                  /* 48 */
    u8 pad4C[0x20];
    s16 polygon;                                /* 6C: -1 before the first drawing */
    u16 drawFlags;                              /* 6E: 0x10 hidden */
    s16 light;                                  /* 70 */
    u8 pad72[6];
    virtual void v20();
    virtual void head24();                      /* the two words in front of the second table */
    virtual void head28();
    virtual void drawPart();                    /* +2C */
    virtual void v30();
    virtual void drawModel(void *view, void *model, void *anim, Mtx43 *matrix, s16 *polygon);      /* +34 */
    virtual void draw(void *view);              /* +38 */
    virtual void v3C();
    virtual void v40();
    virtual void chosen();                      /* +44: the player has touched its bubble */
    virtual void showBubble(BOOL on);           /* +48 */
};

struct Model {
    u8 pad00[0x10];
    s32 listSize;                               /* 10: bytes of its display list */
    u8 pad14[0x10];
};                                              /* 0x24 */
struct Anim { u8 pad00[0xB8]; };
struct BigModel { u8 pad00[0x188]; };           /* a model that can bend, with its animation */

/* An object with a model: a plain one at 0x78, or a big one behind the matrix. */
struct Modelled : Drawn {
    Model model;                                /* 78 */
    Anim anim;                                  /* 9C */
    Mtx43 matrix;                               /* 154 */
};                                              /* 184 */

struct BigThing : Modelled {
    BigModel big;                               /* 184 */
};                                              /* 30C */

/* An object with a bubble over it that starts something when it is touched. */
struct Talker : Modelled {
    u8 pad184[0x6C];
    fx32 talkRange;                             /* 1F0 */
    Vec talkBox;                                /* 1F4 */
    s32 bubbleX, bubbleY;                       /* 200 */
    u8 pad208[8];
    fx32 bubbleRadius;                          /* 210 */
    fx32 bubbleHeight;                          /* 214: above its place */
    u8 pad218[4];
};                                              /* 21C */

/* A thing on the lower screen that belongs to an object: the back button, the microphone sign. */
struct Sign : Thing {
    u8 pad48[0x10];
    u8 pressed;                                 /* 58 */
    u8 gone;                                    /* 59 */
};

/* The racer of the player. */
struct Player : Drawn {
    u8 pad78[0xE0];
    Vec velocity;                               /* 158 */
    u8 pad164[0x1C];
    s32 state;                                  /* 180: 1 held still */
    u8 pad184[0x3FC];
    s8 wheelsOnGround;                          /* 580 */
    s8 wheelsOnWater;                           /* 581 */
};

/* A racer as the functions of its table see it. */
struct Driver {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void v0C();
    virtual void v10();
    virtual void v14();
    virtual void v18();
    virtual void v1C();
    virtual void v20();
    virtual void v24();
    virtual void v28();
    virtual void v2C();
    virtual void v30();
    virtual void v34();
    virtual void v38();
    virtual void v3C();
    virtual void v40();
    virtual void stop();                        /* +44 */
    virtual void v48();
    virtual void v4C();
    virtual void v50();
    virtual void v54();
    virtual void v58();
    virtual void setState(s32 state);           /* +5C */
    virtual void v60();
    virtual void v64();
    virtual void v68();
    virtual void v6C();
    virtual void v70();
    virtual void v74();
    virtual void v78();
    virtual void v7C();
    virtual void v80();
    virtual void v84();
    virtual void v88();
    virtual void v8C();
    virtual void v90();
    virtual void v94();
    virtual void v98();
    virtual void v9C();
    virtual void vA0();
    virtual void vA4();
    virtual void vA8();
    virtual void vAC();
    virtual void vB0();
    virtual void vB4();
    virtual void vB8();
    virtual void vBC();
    virtual void vC0();
    virtual void vC4();
    virtual void vC8();
    virtual void vCC();
    virtual void vD0();
    virtual void vD4();
    virtual void vD8();
    virtual void vDC();
    virtual void vE0();
    virtual void vE4();
    virtual void vE8();
    virtual void vEC();
    virtual void vF0();
    virtual void vF4();
    virtual void vF8();
    virtual void vFC();
    virtual void setSpeed(fx32 speed);          /* +100 */
    virtual fx32 getSpeed();                    /* +104 */
};
#define DRIVER(racer) ((Driver *) (racer))

struct Sprite {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10 */
    u8 pad04[0x2C];
    fx32 x, y;                                  /* 30 */
    s16 f38, f3A;
    u32 flags;                                  /* 3C */
};
static inline void spriteMoveTo(Sprite *sprite, s32 x, s32 y) { sprite->moveTo(x << 12, y << 12); }

struct Sprites { Sprite *first; s32 f04, f08; };
struct ObjectList { s32 f00[14]; };                 /* 0x38 */

/* A listener for the buttons. */
struct Input {
    Input *prev, *next;
    u16 pressed, held;                          /* 08 */
    u16 priority, mask;                         /* 0C */
};                                              /* 0x10 */

struct Collider {
    void *vt;
    u8 pad04[8];
    Vec pos;                                    /* 0C */
    Vec oldPos;                                 /* 18 */
    s32 f24;
    s32 flags;                                  /* 28: 1 off, 2 does not move */
    u8 pad2C[0x18];
};                                              /* 0x44 */

/* A picture on the lower screen that the pen draws into. */
struct Surface {
    void *cells;
    s32 x, y;                                   /* 04 */
    s32 columns, rows;                          /* 0C */
    s32 width, height;                          /* 14 */
    s32 f1C, f20, stepX, stepY;
    u8 pad2C[0xC];
    u16 colour, colour2;                        /* 38 */
    s32 brush;                                  /* 3C */
    s16 palette;                                /* 40 */
    u8 f42, f43;
    void (*mark)(s32 x, s32 y, Surface *self);  /* 44 */
};                                              /* 0x48 */

struct Camera {
    void *view;                                 /* 00: where it looks from now */
    u8 pad04[0x24];
    Vec pos;                                    /* 28 */
    Vec rot;                                    /* 34 */
    u8 pad40[0x1C];
    void *blending;                             /* 5C */
};
static inline BOOL cameraIsMoving(Camera *camera) { return camera->blending ? TRUE : FALSE; }

struct World;
typedef void (World::*WorldThink)();
struct LevelRecord { u8 pad00[8]; s16 kind; };
struct World {
    u8 pad00[0x44];
    ObjectList objects;                         /* 44 */
    u8 pad7C[0x24];
    LevelRecord *record;                        /* A0 */
    u8 padA4[0x254];
    u8 places[0x40];                            /* 2F8 */
    u8 paths[0x2E4];                            /* 338 */
    WorldThink think;                           /* 61C */
    u8 pad624[0x79];
    u8 busy;                                    /* 69D: the player is doing something with an object */

    void hubStateLeave();
    void hubStateLeaving();
};

/* The states of a drawing. The big one has the colours worked out from the ground. */
struct DrawState { u8 pad00[0x14]; };
/* The triangles of the ground under a shadow. */
struct GroundShadow { u32 f00; u16 max; u16 f06; u32 f08, f0C; u8 triangles[8][56]; };
struct LightState { u8 pad00[0x24]; };
struct Ground { s32 f00; void *mesh; };

extern "C" {
extern s32 gFrame;                          /* counts the frames */
extern Camera *gCameras;
extern Sprites *gSprites;                     /* of the lower screen */
extern ObjectList *gObjects;                  /* all objects of the level */
extern void *gSetups;                        /* the placements of the level */
extern World *gScene;
extern s32 gLevel;                          /* the level */
extern s32 gVehicle;                          /* 2 plane */
extern void *gColliders;                        /* all colliders */
extern Ground *gGround;
extern Random gRandom;
extern Player *gRacers;
extern u8 gPad[];                       /* the listeners for the buttons */
extern s32 gameProgress[];                        /* the saved progress */

/* objects */
void objectSetState(Thing *self, Think next);    /* sets think */
BOOL objectIsNewState(Thing *self);                /* TRUE once after think was set */
void objectKill(Thing *self);                /* is to be removed */
void objectDestroy2(Thing *self);
void solidObjectDestroy2(Thing *self);
void touchObjectDestroy2(Thing *self);
void touchModelDestroy2(Thing *self);
void spriteObjectDestroy2(Thing *self);
void objectFree(void *p);
void *objectNew(u32 size);
void heapNameNext(u32 size);
void placedSetPos(Thing *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(Thing *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(Thing *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(Thing *self, Mtx43 *m);
void solidObjectSetBox(Thing *self, Vec *pos, fx32 x, fx32 y, fx32 z);      /* the box that must be in view */
void modelObjectDraw(Drawn *self, void *view);
void touchObjectCheck(Talker *self, BOOL hide);    /* shows the bubble when the player is near */
void touchObjectMakeMarker(Talker *self);
void touchModelStart(Talker *self);
void touchModelUpdate(Talker *self);
void touchModelDraw(Talker *self, void *view);
Thing *objectListMakeOwn(ObjectList *list, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
Thing *objectListFindKind(ObjectList *list, s32 kind);
Thing *objectListFindNext(ObjectList *list);
void objectListUpdate(ObjectList *list, s32 a);
void objectListEmpty(ObjectList *list);           /* empties it */
void objectListDestroy(ObjectList *list);
Placement *spawnerFindFirst(void *places, s32 kind);
Placement *spawnerFindNext(void *places);

/* colliders */
void objectSetBody(Thing *self, Collider *collider, s32 type, fx32 radius);
void objectSetBody2(Thing *self, Collider *collider, s32 type, fx32 radius, fx32 height);
void colliderPlace(Collider *collider, Vec *pos);
void colliderSetKind(Collider *collider, s32 group);
void colliderListAdd(void *colliders, Collider *collider);
void colliderListTake(void *colliders, Collider *collider);

/* models and drawing */
void *assetGet(s32 asset);
void animPlayerInit(Anim *anim);
void animPlayerStart(Anim *anim, void *data, s32 a, s32 b, s32 frames, fx32 speed);
void animPlayerStartFile(Anim *anim, s32 asset, s32 a, s32 b, s32 frames, fx32 speed);
void animPlayerUpdateSame(Anim *anim);
BOOL animPlayerGetLoops(Anim *anim);                 /* has it ended */
void hitMeshLoad(BigModel *model, s32 asset);
void hitMeshDestroy(BigModel *model);
void hitMeshPlace(BigModel *model, Vec *scale, Vec *rot, Vec *pos);
void modelLoad(Model *model, s32 asset);
void modelDestroy(Model *model);
void modelHidePart(void *model, s32 part);      /* hides a part */
void modelFinish(Model *model, DrawState *state);
void modelBegin(Model *model, void *camera, Mtx43 *matrix, DrawState *state);
u32 textureUse(u32 name, u32 b);
void textureGetState(u32 light, LightState *state);
void drawListBegin(DrawState *state);
void drawListEnd(DrawState *state);
void keptListBegin(s32 size, s16 *polygon, DrawState *state);
void keptListDraw(s32 polygon);
void keptListEnd(s32 polygon, DrawState *state);
void shadowDraw(void *mesh, GroundShadow *shadow, s32 a, Vec *at, fx32 scale, LightState *light, DrawState *state, s32 b, s32 c);

void animStateSetPos(void *bone, s32 angle);
void *animPlayerGetLast(Anim *anim);
void sceneItemHide(void *part, BOOL hidden);    /* the part of an object at 0x48 */
void G2x_SetBlendAlpha_(u32 reg, s32 first, s32 second, s32 a, s32 b);

/* vectors and numbers */
void mtx43FromAngles(Mtx43 *m, const Vec *angle, s32 order);
void mtx43GetRow(const Mtx43 *m, Vec *out, s32 row);
fx32 vecDistanceSquared(const Vec *a, const Vec *b); /* the square of the distance */
fx32 vecDistanceSquaredFlat(const Vec *a, const Vec *b); /* the same without the height */
fx32 fxSin(s32 angle);                  /* sine */
fx32 fxCos(s32 angle);                  /* cosine */
s32 fxClamp(s32 x, s32 min, s32 max);
s32 fxWrap(s32 x, s32 min, s32 max);     /* wraps round */
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 a, fx32 b, fx32 step);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
void vecScale(fx32 s, const Vec *v, Vec *out);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);

static inline Think thingThink(Thing *self) { return self->think; }

/* Is the state another one than the constant?  For a constant that lies in a table which other sources use as well: the original
   reads the function through the start of the table of its file, `block`, and the rest at the constant itself, `own`.  Where one source
   has the table to itself it defines the constants, and a plain comparison gives the same code. */
typedef struct { void *fn; s32 adj; } ThinkWords;
static inline BOOL thingThinkDiffers(const Thing *self, const ThinkWords *inBlock, const Think *own)
{
    BOOL elsewhere;
    BOOL differs = TRUE;
    ThinkWords now = *(const ThinkWords *) &self->think;
    void *other = inBlock->fn;
    const ThinkWords *mine = &now;
    const ThinkWords *rest = (const ThinkWords *) own;

    if (now.fn == other) {
        elsewhere = FALSE;
        if (mine->adj != rest->adj) {
            void *fn = ((const ThinkWords *) &self->think)->fn;
            s32 adj = ((const ThinkWords *) &self->think)->adj;

            now.fn = fn;
            now.adj = adj;
            if (fn != NULL)
                elsewhere = TRUE;
        }
        if (!elsewhere)
            differs = FALSE;
    }
    return differs;
}

static inline s32 absS32(s32 x) { s32 sign = x >> 31; return (x ^ sign) - sign; }

/* sound */
s32 soundPlaySimple(s32 sound, fx32 volume, s32 a, s32 b);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundSetVolume(s32 sound, fx32 volume);
void soundSetPitch(s32 sound, fx32 pitch);
void soundSetTempo(s32 sound, fx32 speed);
fx32 soundGetVolumeFrom(fx32 volume, Vec *from, void *view);
void soundMicGetHistogram(u32 **levels, s32 *count);   /* the spectrum of the microphone */

/* the lower screen */
Sprite *spriteListAddAt(Sprites *sprites, s32 frames, s32 palette, s32 x, s32 y, s32 screen);
s32 objGetPriority(void);
void spriteListSetOrder(Sprites *sprites, Sprite *sprite, s32 order, s32 screen);
void spriteListRemoveAll(Sprites *sprites, s32 now);
void spriteListDraw(Sprites *sprites);
void spriteListDestroy(Sprites *sprites);
void spriteSetFlags(Sprite *sprite, s32 flags);
void spritePlay(Sprite *sprite, fx32 step);
void spriteDrawAt(Sprite *sprite, s32 x, s32 y, s32 a);
BOOL touchGetPlace(s32 *x, s32 *y);             /* where the pen is */
BOOL touchIsDown(void);                       /* the pen is down */
BOOL touchIsPressed(void);                       /* it has just been put down */
BOOL touchGetMove(s32 *dx, s32 *dy);
void padAddUser(void *inputs, Input *input, s32 priority);
void padRemoveUser(void *inputs, Input *input);
BOOL padHasUser(void *inputs, Input *input);
void padReadUser(void *inputs, Input *input);
void *canvasDestroy(void *surface);
void canvasSetSize(Surface *surface, s32 width, s32 height, s32 cellWidth, s32 cellHeight);
void canvasShow(Surface *surface, s32 x, s32 y, s32 screen, Sprites *sprites, s32 palette);
void canvasShowAt(Surface *surface, s32 x, s32 y, s32 screen, Sprites *sprites, s32 palette, s32 order);
void canvasUpdate(Surface *surface);           /* sends what was drawn to the screen */
void canvasRelease(Surface *surface);
void canvasClear(Surface *surface, s32 colour);
s32 canvasGet(Surface *surface, s32 x, s32 y);
void canvasPaint(Surface *surface, s32 x, s32 y);
void canvasDrawTwice(Surface *surface, s32 x, s32 y, s32 brush);
void canvasLoadPixels(Surface *surface, void *picture, s32 stride);

/* effects at an object */
BOOL mapAdd(Thing *self, s32 effect, s32 second, s32 a, s32 kind);
BOOL mapAddAtEdge(Thing *self, s32 effect, s32 second);
void mapRemove(Thing *self);
void mapRemoveAtEdge(Thing *self);
void *mapGet(void);
u8 *mapFindMarker(void *effects, Thing *self, s32 layer, s32 kind);

/* the game */
BOOL freezeIsOn(void);                       /* a page is open */
void cameraControlChange(Camera *camera, void *view, s32 blend, s32 speed, s32 frames);
void *pointCameraInit(void *self, s32 id, void *places);
void pauseSetEnabled(BOOL on);                    /* the display of the race */
void hudSend(s32 part, s32 message, s32 value);   /* tells a part of the display */
s32 progressGetCoins(void *progress);              /* the coins */
void progressSetCoins(void *progress, s32 coins);
BOOL progressWorldIs(void *progress, s32 bit);
void progressSet(void *progress, s32 bit);
BOOL progressHas(void *progress, s32 bit);
void progressSetInAdventure(void *progress, s32 bit);
BOOL progressHasInAdventure(void *progress, s32 bit);
void saveGame(void);                       /* saves */
void hubLeaveTo(World *world, s32 level, s32 how);       /* goes to a level */
}
#endif
