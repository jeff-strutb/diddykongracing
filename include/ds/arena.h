/* arena.h: the scene of the races and games with other rules (levels 80 to 83 and the races for coins), the things that lie
   and move in it, and the messages that go round when several machines play. */
#ifndef DS_ARENA_H
#define DS_ARENA_H
#include "ds.h"
#include "nitro.h"
#include "anim.h"
#include "model.h"
#include "random.h"

#define ARENA_RACERS 8
#define ARENA_NO_GROUND ((fx32) 0x90000000)
#define ARENA_NOBODY (-1)
#define LEVEL_EGGS 0x80                 /* three eggs brought to the own nest and hatched */
#define LEVEL_BALLOONS 0x81             /* four balloons each; who has none left is out */
#define LEVEL_BALLOONS2 0x82
#define LEVEL_TREASURE 0x83             /* ten coins brought to the own base */
#define NET_EVERYBODY 0xFFFF
#define THING_ENDED 1                   /* Thing.flags44 */

/* What a thing does now: two words, the function and what leads to its part of the object. */
struct Thing;
typedef void (Thing::*Method)();

/* what a file of a level says of one thing in it */
typedef struct {
    s16 kind;                           /* 00 */
    s16 unread;                         /* 02: only copied */
    s16 range;                          /* 04: how near the player must be for it to be made */
    s16 group;                          /* 06: 0, or made only when the group is called */
    fx32 x, y, z;                       /* 08 */
    s32 value;                          /* 14: number, radius or heading, after its kind */
    fx32 size;                          /* 18 */
    s32 path;                           /* 1C: number of its path */
} ThingSetup;

/* a ball that the others may run into */
typedef struct Hitbox {
    u8 pad00[0xC];
    Vec from, to;                       /* 0C, 18: its way in this frame */
    u8 pad24[4];
    u32 flags;                          /* 28: 1 off, 2 */
    s32 owner;                          /* 2C */
    s32 kind;                           /* 30 */
    u8 pad34[8];
    fx32 radius;                        /* 3C */
    void *thing;                        /* 40 */
} Hitbox;                               /* 44 */
typedef struct { u8 pad00[0x20]; Hitbox *other; } Hit;

/* the ground under a way, found by the search */
typedef struct {
    void *accept;                       /* 00 */
    s16 f4, f6;
    s64 part;                           /* 08: how far on the way it is */
    u8 pad10[8];
    s16 normalX, normalY, normalZ;      /* 18 */
    u8 pad1E[0x22];
    u32 surface;                        /* 40 */
} GroundHit;                            /* 44 */

/* all things of a level */
struct Thing {
    virtual void init();                /* +00 */
    virtual void update();              /* +04 */
    virtual void destroy();             /* +08 */
    virtual void free();                /* +0C */
    virtual void v10();
    virtual void touch(Hit *hit);       /* +14 */
    virtual void activate();            /* +18 */
    virtual void message(u8 *message);  /* +1C */
    virtual void v20();
    u8 pad04[0xC];
    s32 id;                             /* 10 */
    ThingSetup *setup;                  /* 14 */
    Method state;                       /* 18 */
    Vec pos;                            /* 20 */
    Vec scale;                          /* 2C */
    fx32 pitch, heading, roll;          /* 38 */
    u8 flags44;                         /* 44 */
    u8 pad45;
    u8 order;                           /* 46: its place in the list goes by it */
    u8 pad47;
    void *vtDrawable;                   /* 48 */
    u8 pad4C[0x20];
    s16 list;                           /* 6C: the display list kept for it, -1 none */
    u8 flags6E;                         /* 6E */
    u8 pad6F;
};

/* a thing drawn as a flat picture */
struct PictureThing : Thing {
    u8 pad70[0x10];
    s32 light;                          /* 80 */
    fx32 width, height;                 /* 84, 88 */
    s32 frame;                          /* 8C */
    Vec centre;                         /* 90 */
    u8 pad9C[8];
};

/* what drags behind a racer or another thing: the links of a row */
typedef struct {
    const void *vt;                     /* 00 */
    u8 pad04[0x18];
    s32 place;                          /* 1C: in the row */
} Follower;                             /* 20 */

struct CoinThing;
struct EggThing;

/* one of the balloons that are a racer's lives */
struct LifeBalloon : PictureThing, Follower {
    virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    virtual void release();             /* +38 */
    s32 player;                         /* C4: whose it is */
    u32 ticks;                          /* C8: since it is loose */
    u8 padCC[4];
    Vec velocity;                       /* D0 */
    GroundHit hit;                      /* DC */
};

/* the racer, as these games see it */
struct ArenaRacer : Thing {
    virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34(); virtual void v38();
    virtual void v3C(); virtual void v40(); virtual void v44(); virtual void v48();
    virtual void soundOff();            /* +4C */
    virtual void chooseEngine();        /* +50 */
    virtual void v54(); virtual void v58(); virtual void v5C(); virtual void v60(); virtual void v64(); virtual void v68();
    virtual void v6C(); virtual void v70(); virtual void v74(); virtual void v78(); virtual void v7C(); virtual void v80();
    virtual void v84(); virtual void v88(); virtual void v8C(); virtual void v90(); virtual void v94(); virtual void v98();
    virtual void v9C(); virtual void vA0(); virtual void vA4(); virtual void vA8(); virtual void vAC(); virtual void vB0();
    virtual void vB4(); virtual void vB8(); virtual void vBC(); virtual void vC0(); virtual void vC4(); virtual void vC8();
    virtual void vCC(); virtual void vD0();
    virtual void updateSound();         /* +D4 */
    u8 pad70[0x1A];
    u16 node;                           /* 08A: of the course */
    s8 place;                           /* 08C: 0 first */
    u8 pad8D[0x1C];
    u8 finished;                        /* 0A9 */
    u8 padAA[0x17];
    u8 frozen;                          /* 0C1 */
    u8 padC2[0x106];
    u8 inGame : 1;                      /* 1C8 */
    u8 pad1C9[0x3F];
    EggThing *egg;                      /* 208: the one it carries */
    s32 eggsInNest;                     /* 20C */
    s32 coins;                          /* 210: that it carries */
    void *trail;                        /* 214: the row behind it */
    u8 pad218[8];
    s32 score;                          /* 220: eggs hatched, coins banked or balloons left */
    u32 outTime;                        /* 224 */
    u32 gotTime;                        /* 228: when it took the last one */
    u32 bankTime;                       /* 22C: when it brought the last ones home */
    u8 pad230[0x5DC];
    fx32 boost;                         /* 80C */
};

/* a picture on the screen */
struct ArenaSprite {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();             /* +10 */
    u8 pad04[0x2C];
    fx32 x, y;                          /* 30 */
};
static inline void arenaSpritePlace(ArenaSprite *self, s32 x, s32 y) { self->moveTo(x << 12, y << 12); }

typedef struct { u8 pad00[0x10]; Vec pos; u8 pad1C[0x18]; Mtx43 matrix; } ArenaCamera;
struct IntroCamera {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void free();                /* +0C */
    u8 pad04[0x8C];
    Thing *target;                      /* 90 */
};
typedef struct {
    void *current;                      /* 00 */
    u8 pad04[0x24];
    Vec eye, target;                    /* 28, 34 */
    u8 pad40[0x1C];
    s32 moving;                         /* 5C: on the way from one camera to the next */
} ArenaCameras;

typedef struct {
    s32 number;                         /* 00 */
    u8 pad04[4];
    s16 music, fA, overMusic, resultMusic;      /* 08 */
    s32 ground, sky, things, map;       /* 10: numbers of files, -1 none; the sky 0 for none */
    s32 fog;                            /* 20: 0 none */
} ArenaLevel;

/* the buttons as one part of the game gets them */
typedef struct {
    void *next;                         /* 00 */
    void *prev;
    u16 pressed, held, fC, mask;        /* 08 */
} InputLink;                            /* 10 */
static inline void inputLinkInit(InputLink *self)
{
    self->prev = NULL;
    self->next = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = 0x2FFF;
}

/* a new boost at the start, for who presses in time */
typedef struct { InputLink input; u8 pad10[0x14]; } StartBoost;         /* 24 */

/* the words before the start: name of the game, its rule, the lights */
typedef struct {
    s16 frames;                         /* 00 */
    s16 pad02;
    s32 state, lastState;               /* 04 */
    IntroCamera *camera;                /* 0C */
    void *raceCamera;                   /* 10 */
    ArenaSprite *sign;                  /* 14: READY, then GO */
    ArenaSprite *title;                 /* 18 */
    struct ArenaText *text;             /* 1C */
    InputLink input;                    /* 20 */
    u8 pad30[4];
    u32 waitSince;                      /* 34: for the other players, -1 when the sign is up */
    StartBoost boost;                   /* 38 */
    u8 slow;                            /* 5C */
} ArenaIntro;                           /* 60 */

struct ArenaText : Thing {
    u8 pad70[0x28];
    void *font;                         /* 98 */
    u8 pad9C[0x14];
    u8 style;                           /* B0 */
    u8 padB1[4];
    u8 quick;                           /* B5: the text is there at once */
};

/* the two parts of the scene that are called through their tables */
struct ArenaFrames {
    virtual void v00(); virtual void v04();
    virtual void begin(void *memory);   /* +08 */
    virtual void v0C();
    virtual void frame(s32 what);       /* +10: once for each picture shown */
    u8 pad04[0x50];
    u8 active;                          /* 54 */
    u8 pad55[0x4B];
};
struct ArenaStream {
    virtual void v00(); virtual void v04();
    virtual void stop();                /* +08 */
    u8 pad04[0xA8];
};
struct ArenaView {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void draw(fx32 x, fx32 y, fx32 z, Mtx43 *matrix);           /* +0C */
    void *ground;                       /* 04 */
};

typedef struct {
    void *vt;                           /* 000 */
    u8 pad004[0xC];
    s32 frame;                          /* 010 */
    u8 drawn;                           /* 014 */
    u8 pad015[9];
    s16 fadeSpeed;                      /* 01E */
    u8 pad020[8];
    u8 nodes[0x24];                     /* 028 */
    u8 signs[0x38];                     /* 04C: a list of things, those of the screen */
    ArenaLevel *level;                  /* 084 */
    u8 things[0x38];                    /* 088: a list of things */
    u8 lights[0x21C];                   /* 0C0 */
    u8 setups[0x40];                    /* 2DC: what the level's file holds */
    u8 boxes[0x208];                   /* 31C: all hitboxes */
    void *track;                        /* 524 */
    ArenaFrames frames;                 /* 528 */
    u8 sprites[0xC];                    /* 5C8 */
    u8 textures[0x1C];                  /* 5D4 */
    struct ArenaMap *map;               /* 5F0 */
    s32 item;                           /* 5F4: the one shown */
    u8 pad5F8[4];
    s32 nextScene;                      /* 5FC */
    Method state;                       /* 600: the one that ran last */
    Method nextState;                   /* 608 */
    u8 entered;                         /* 610: its first frame */
    u8 pad611[3];
    u32 ticks;                          /* 614: in this state */
    ArenaIntro *intro;                  /* 618 */
    ArenaSprite *winSign;               /* 61C */
    u8 pad620[4];
    InputLink input;                    /* 624 */
    u8 pad634[4];
    u8 cameras[0x64];                   /* 638 */
    ArenaStream stream;                 /* 69C: pictures sent from another machine */
    ThingSetup *bases[4];               /* 748: nests or treasure bases by the number of the place */
    s32 localPlayer;                    /* 758 */
    s32 places[ARENA_RACERS];           /* 75C: as shown */
    u8 over;                            /* 77C */
    u8 pad77D;
    u16 overPlayers;                    /* 77E: one bit for each whose end has come in */
    u8 placesShown;                     /* 780 */
    u8 pad781[3];
    u32 watchFrom;                      /* 784: when a player who is out begins to watch the others */
    IntroCamera *watchCamera;           /* 788 */
    s32 watched;                        /* 78C */
    s32 coinPlaces;                     /* 790 */
    s32 lastCoinPlace;                  /* 794 */
    u8 leave;                           /* 798 */
    u8 resultMusic;                     /* 799 */
    u8 pad79A[2];
    u8 path[0xC];                       /* 79C */
    u8 coinRace;                        /* 7A8: five coins that come up one after another */
    u8 pad7A9[3];
    s32 cheer;                          /* 7AC: a sound */
    s32 coinsMade;                      /* 7B0 */
} Arena;                                /* 7B4 */

typedef struct ArenaMap { u8 pad00[0x84]; u8 font[4]; } ArenaMap;

/* how each racer of this race is set up */
typedef struct {
    ThingSetup start;                   /* 00: without the last word */
    s32 slot;                           /* 20: number of its place at the start */
    s32 character;                      /* 24 */
    s32 buttons;                        /* 28: the setting of the buttons */
    s32 control;                        /* 2C: 0 not there, 1 this machine's player, 3 another machine's */
    u8 pad30[0x18];
} ArenaPlayer;                          /* 48 */

typedef struct {
    s32 place;                          /* 00: -1 not there */
    s32 total;                          /* 04: its time, -1 none */
    u8 pad08[0xC];
    s32 score, character;               /* 14 */
} ArenaResult;                          /* 1C */

typedef struct { u16 letters[11]; } ArenaName;

/* ---- the messages: the kind in six bits, then what all have to get (40) and in their order (80) ---- */
#define MESSAGE_KIND 0x3F
typedef struct { u8 head; u8 bits[1]; } MessageMeter;                   /* 2C */
typedef struct { u8 head; u8 bits[3]; s32 id; } MessageTake;            /* 10 */
typedef struct { u8 head; u8 pad01[3]; s32 id; u32 time; u8 hatched; } MessageNest;     /* 1C */
typedef struct { u8 head; u8 bits[8]; } MessageNew;                     /* 1B */
typedef struct { u8 head; u8 bits[3]; } MessageEggs;                    /* 1D */
typedef struct { u8 head; u8 bits[8]; } MessageBank;                    /* 1E */
typedef struct { u8 head; u8 bits[9]; } MessageOut;                     /* 1F */
typedef struct { u8 head; u8 bits[18]; } MessageDrop;                   /* 1A */
typedef struct { u8 head; u8 what; } MessageEnd;                        /* 07 */
typedef struct { u8 head; u8 player; s8 watched; } MessageWatch;        /* 25 */
typedef struct { void *bits; s32 at; } BitStream;

extern "C" {

/* the program's globals */
extern u32 gFrame;                                  /* frames */
extern ArenaCameras *gCameras;
extern u32 gTime;                                  /* the clock all machines share */
extern void *gSprites;                                /* sprites */
extern void *gObjects;                                /* things */
extern void *gNet;                                /* net play, NULL for one player */
extern void *gSetups;                                /* the level's setups */
extern Arena *gScene;
extern s32 gLevel;                                  /* number of the level */
extern s32 gVehicle;                                  /* vehicle: 0 car, 1 hovercraft, 2 plane */
extern void *gMainBack;                                /* letters */
extern void *gColliders;                                /* all hitboxes */
extern ArenaView *gGround;
extern void *gCoursePath;                                /* the course */
extern void *gTrack;                                /* the track */
extern Random gRandom;
extern ArenaRacer *gRacers[ARENA_RACERS];
extern u8 gPad[];                                 /* buttons */
extern s32 gNetRacerCount;                                  /* number of racers */
extern s32 gNetGameKind;                                  /* 4: play over the internet */
extern s32 gNetPlaces[ARENA_RACERS];                    /* the racers by their place */
extern u8 gPlayTime[];
extern ArenaPlayer gameChoices[ARENA_RACERS];
extern const s32 arenaCheers[5];

BOOL playersAreMany(void);
s32 playersGetLocal(void);
s32 playersGetLocalSlot(void);
void placedSetPos(Thing *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(Thing *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(Thing *self, Mtx43 *m);
s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);
fx32 fxStep(fx32 a, fx32 b, fx32 step);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxEaseOut(fx32 a, fx32 b, fx32 t);
void vecScale(fx32 s, const Vec *v, Vec *out);
BOOL vecIsZero(const Vec *v);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);

BOOL sceneIsCoinRace(s32 level);                          /* a race for coins */
s32 netSessionGetFirst(void);                                /* the machine that decides */
BOOL netSessionIsConnected(s32 player);                         /* that player is there */
BOOL freezeHas(s32 what);                           /* that part of the game is paused */
BOOL touchIsPressed(void);                               /* the screen is touched */

/* things */
BOOL objectIsNewState(Thing *self);                        /* the first frame of a state */
void objectSetState(Thing *self, Method next);
void objectKill(Thing *self);                        /* ends it */
void objectSetBody(Thing *self, Hitbox *box, s32 kind, fx32 radius);
void objectReceive(Thing *self, u8 *message);
void solidObjectDestroy2(Thing *self);
void solidObjectSetBox(Thing *self, const Vec *centre, fx32 x, fx32 y, fx32 z);
void spriteObjectDestroy2(Thing *self);
void spriteObjectDraw(void);
void spriteObjectSetAsset(Thing *self, s32 picture);
s32 objectNewId(s32 player);                          /* a new number for a thing */
void *objectListMake(void *things, s32 kind, s32 order, fx32 x, fx32 y, fx32 z, s32 id);
void *objectListMakeFrom(void *things, ThingSetup *setup, s32 id);
void *objectListMakeOwn(void *things, s32 kind, s32 order, fx32 x, fx32 y, fx32 z);
void *objectListFindKind(void *things, s32 kind);            /* the first of a kind, then the next */
void *objectListFindNext(void *things);
void *objectListFindId(void *things, u32 id);
ThingSetup *spawnerFindFirst(void *setups, s32 kind);
ThingSetup *spawnerFindNext(void *setups);
s32 spawnerGetFirst(void *setups);
ThingSetup *pathNodeGetPrev(ThingSetup *setup, s32 which, s32 setups);
void *assetGet(s32 file);
void objectFree(void *block);
void *objectNew(u32 size);
void heapNameNext(s32 group);

/* hitboxes, ground, ways */
void colliderPlace(Hitbox *self, const Vec *at);
void colliderSetKind(Hitbox *self, s32 kind);
void colliderListAdd(void *boxes, Hitbox *box);
void colliderListTake(void *boxes, Hitbox *box);
BOOL areaTreeHitLine(void *ground, const Vec *from, const Vec *to, GroundHit *hit);
BOOL areaTreeFindGround(void *ground, const Vec *from, Vec *to, s32 a, s32 b, s32 c);
void surfaceHitsInit(GroundHit *self, s32 count, void *accept);
fx32 vecLengthSquared(const Vec *v);                       /* length, squared */
fx32 fxSin(fx32 angle);                         /* sine */
fx32 fxCos(fx32 angle);                         /* cosine */
fx32 fxSinCos(fx32 angle, fx32 *sine);             /* cosine, and the sine */
s32 fxClamp(s32 x, s32 low, s32 high);            /* kept between */
s32 fxWrap(s32 x, s32 low, s32 high);            /* turned round between */

/* sounds and the numbers on the screen */
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
s32 soundPlayAt(s16 id, fx32 volume, s32 group, const Vec *at, u8 loop);
fx32 soundGetVolumeAt(fx32 volume, const Vec *at, const Vec *ear, fx32 distance, fx32 factor);
fx32 soundGetVolumeFrom(fx32 volume, const Vec *at, void *camera);
ArenaSprite *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
void spriteSetFlags(ArenaSprite *self, u32 flags);       /* 40: hidden */
void spriteClearFlags(ArenaSprite *self, u32 flags);
void hudSend(s32 widget, s32 what, s32 value);
void hudSendTo(s32 widget, s32 player, s32 what, s32 value);
void mapAddFixed(Thing *self, s32 file, s32 palette, s32 a, s32 b);
void mapAdd(Thing *self, s32 file, s32 palette, s32 a, s32 b);
void mapRemove(Thing *self);
void mapRemoveFixed(Thing *self);
void racerSetControl(ArenaRacer *self, s32 what);

/* models, their animations and the drawing */
typedef struct { u8 pad00[0x24]; } ArenaLight;
typedef struct { u32 f0; u16 polygon; u16 f6; s64 depth; u8 pad10[0x1C0]; } ArenaShadow;    /* 1D0: depth is how far down the ground is */
typedef struct { u8 pad00[0xC]; Vec eye; } ArenaEye;
typedef struct { u8 pad00[0x34]; } ArenaPath;
s32 shadowListSize(s32 what);                            /* room for one shadow in a display list */
void drawListBegin(GXDLInfo *list);
void drawListEnd(GXDLInfo *list);
void keptListBegin(s32 size, s16 *number, GXDLInfo *list);
void keptListDraw(s32 number);
void keptListEnd(s32 number, GXDLInfo *list);
void shadowDraw(void *ground, ArenaShadow *shadow, s32 a, const Vec *at, fx32 size, ArenaLight *light, GXDLInfo *list, s32 b, s32 c);
void billboardDrawTurned(const Vec *eye, GXDLInfo *list, const Vec *at, fx32 width, fx32 height, s32 a, fx32 scale, s32 frame, ArenaLight *light);
void modelLoad(Model *self, s32 file);
void modelDestroy(Model *self);
void modelFinish(Model *self, GXDLInfo *list);
void modelPose(Model *self, AnimPlayer *player, const Vec *eye, const Mtx43 *matrix, GXDLInfo *list, s32 a);
fx32 animStateGetPos(AnimState *self);
s32 animStateGetFrames(AnimState *self);
void animStateSetPos(AnimState *self, fx32 position);
void animStateSetSpeed(AnimState *self, fx32 speed);
void animPlayerInit(AnimPlayer *self);
void animPlayerAddAllBones(AnimPlayer *self);
AnimTrack *animPlayerGetLast(AnimPlayer *self);             /* the last one */
void animPlayerStartFile(AnimPlayer *self, s32 file, s32 fade, s32 delay, s32 mode, fx32 speed);
void animPlayerUpdateSame(AnimPlayer *self);
void animTrackSetData(AnimTrack *self, void *bone, void *arg);
void splineDestroy(ArenaPath *self);
void splineStartAtId(ArenaPath *self, s32 number, void *setups, s32 a);
void splineGetMatrix(ArenaPath *self, fx32 *distance, Vec *pos, Vec *scale, Mtx43 *matrix);

/* messages */
void netMessagesPost(void *net, const void *message, s32 size, u16 players);
void bitsWrite(void *bits, u32 at, u32 value, u32 size);
s32 bitsRead(const void *bits, u32 at, u32 size, BOOL sign);
void bitStreamInit(BitStream *self, void *bits);
void bitStreamSeek(BitStream *self, s32 size);
s32 bitStreamRead(BitStream *self, u32 size, BOOL sign);
void bitStreamWrite(BitStream *self, u32 value, u32 size);
void bitStreamWriteFx(BitStream *self, fx32 value, s32 whole, s32 size);
fx32 bitStreamReadFx(BitStream *self, s32 whole, s32 size);

/* rows */
void followerGetPos(Follower *self, Vec *pos);       /* where it hangs now */
void followerTrailAdd(void *trail, Follower *link, const Vec *at);
void followerTrailBringHome(void *trail, ThingSetup *base);
void followerTrailRemove(void *trail, Follower *link);

/* the arena's own */
void arenaShowPlaces(Arena *self);
void arenaSendToThing(u8 *message, u32 id);
void arenaMakeCoin(Arena *self);
void arenaPutCoin(Arena *self, s32 place, s32 id);
void arenaSetState(Arena *self, Method next);
void arenaSetNextScene(Arena *self, s32 scene);
void arenaLeave(Arena *self);
void arenaBankCoins(Arena *self, u8 player, u32 time);
void arenaSortPlaces(Arena *self);
void arenaChooseSounds(Arena *self);
void arenaStopRacers(Arena *self);
void arenaWatchOthers(Arena *self);
void arenaFollowCourse(Arena *self);
void arenaMakeRacers(Arena *self);
void arenaRemoveSigns(Arena *self);
void arenaUpdateThings(Arena *self);
void arenaMakeHud(Arena *self);
BOOL arenaIsBehind(s32 a, s32 b);
ArenaIntro *arenaIntroInit(ArenaIntro *self);
ArenaIntro *arenaIntroDestroy(ArenaIntro *self);
BOOL arenaIntroUpdate(ArenaIntro *self, Arena *scene);
void arenaCoinReset(CoinThing *self);

}

/* Is the state another one than the constant?  The original says "self->state != &EggThing::carried", and the compiler makes for each
   such place a constant of its own.  It reads the function through the first constant of the file, `block`, the rest at the constant
   itself, `own`, and the state again before it looks whether that is NULL. */
typedef struct { void *fn; s32 adj; } MethodWords;
typedef struct { MethodWords state[24]; } MethodBlock;           /* all constants of a file, by the address of the first */

static inline BOOL thingStateDiffers(const Thing *self, const MethodWords *inBlock, const Method *own)
{
    BOOL elsewhere;
    BOOL differs = TRUE;
    MethodWords now = *(const MethodWords *) &self->state;
    void *other = inBlock->fn;
    const MethodWords *mine = &now;
    const MethodWords *rest = (const MethodWords *) own;

    if (now.fn == other) {
        elsewhere = FALSE;
        if (mine->adj != rest->adj) {
            void *fn = ((const MethodWords *) &self->state)->fn;
            s32 adj = ((const MethodWords *) &self->state)->adj;

            now.fn = fn;
            now.adj = adj;
            if (fn != NULL) {
                elsewhere = TRUE;
            }
        }
        if (!elsewhere) {
            differs = FALSE;
        }
    }
    return differs;
}
/* the same for a method that is not taken a copy of */
static inline BOOL methodDiffers(const Method *method, const MethodWords *inBlock, const Method *own)
{
    const MethodWords *now = (const MethodWords *) method;
    void *fn = now->fn;
    void *other = inBlock->fn;
    BOOL differs = TRUE;
    const MethodWords *rest = (const MethodWords *) own;

    if (fn == other && (now->adj == rest->adj || fn == NULL)) {
        differs = FALSE;
    }
    return differs;
}
#define STATE_DIFFERS(self, block, index, own) thingStateDiffers(self, &block.state[index], &own)
#define STATE_IS(self, block, index, own) (!thingStateDiffers(self, &block.state[index], &own))

/* whole dots */
static inline s32 fxWhole(fx32 x)
{
    return x >> 12;
}

static inline fx32 arenaAbs(fx32 x)
{
    s32 sign = x >> 31;

    return (x ^ sign) - sign;
}

static inline BOOL arenaIsOnline(void)
{
    return gNetGameKind == 4;
}

/* ---- making and sending the messages ---- */
#define NET_SEND(message, players) netMessagesPost(gNet, &message, sizeof(message), players)
static inline void messageNestMake(MessageNest *self, s32 id, u32 time, BOOL hatched)
{
    self->head = 0x1C;
    self->head |= 0x40;
    self->head |= 0x80;
    self->id = id;
    self->time = time;
    self->hatched = hatched;
}
/* there is ground between the two places */
static inline BOOL groundHit(const Vec *from, const Vec *to, GroundHit *hit)
{
    return areaTreeHitLine(gGround->ground, from, to, hit) ? TRUE : FALSE;
}
static inline void messageNewMake(MessageNew *self, s32 what, s32 id)
{
    self->head = 0x1B;
    self->head |= 0x40;
    self->head |= 0x80;
    bitsWrite(self->bits, 0, what, 0x20);
    bitsWrite(self->bits, 0x20, id, 0x20);
}
static inline void messageTakeMake(MessageTake *self, s32 id, s32 player, s32 from)
{
    self->head = 0x10;
    self->head |= 0x40;
    bitsWrite(self->bits, 0, player, 3);
    bitsWrite(self->bits, 3, player, 3);
    self->id = id;
    if (from != ARENA_NOBODY) {
        bitsWrite(self->bits, 3, from, 3);
    }
}
static inline void messageDropMake(MessageDrop *self, s32 id, const Vec *at, u8 angle, s32 rise, u32 time)
{
    BitStream out;

    self->head = 0x1A;
    self->head |= 0x40;
    self->head |= 0x80;
    bitStreamInit(&out, self->bits);
    bitStreamWrite(&out, id, 0x20);
    bitStreamWriteFx(&out, at->x, 9, 0x14);
    bitStreamWriteFx(&out, at->z, 9, 0x14);
    bitStreamWriteFx(&out, at->y, 9, 0x14);
    bitStreamWrite(&out, angle, 8);
    bitStreamWrite(&out, rise, 0xC);
    bitStreamWrite(&out, time, 0x20);
}
static inline void messageOutMake(MessageOut *self, s32 player, s32 score, s32 coins, u32 time, u32 gotTime)
{
    BitStream out;

    self->head = 0x1F;
    self->head |= 0x40;
    self->head |= 0x80;
    bitStreamInit(&out, self->bits);
    bitStreamWrite(&out, (u8) player, 2);
    bitStreamWrite(&out, (u8) score, 4);
    bitStreamWrite(&out, (u8) coins, 2);
    bitStreamWrite(&out, time, 0x20);
    bitStreamWrite(&out, gotTime, 0x20);
}

#endif
