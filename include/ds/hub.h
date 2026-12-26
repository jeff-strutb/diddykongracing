/* hub.h: the island and its worlds, where the player drives about between the races: the scene, the objects that stand
   in it, the doors, exits and puzzles, and what of the rest of the program they call. */
#ifndef DS_HUB_H
#define DS_HUB_H
#include "ds.h"
#include "nitro.h"

/* levels that are no race tracks */
#define LEVEL_WORLD_FIRST 0x79          /* 79 to 7C the four worlds, 7D the fifth */
#define LEVEL_WORLD_2 0x7A
#define LEVEL_WORLD_3 0x7B
#define LEVEL_WORLD_5 0x7D
#define LEVEL_ISLAND 0x7E
#define LEVEL_CAVE 0x7F
#define LEVEL_BOSS_LAST 0x88
#define LEVEL_CHALLENGE 0x8A

/* kinds of records in the file that says what stands where */
#define PLACE_DOOR_LEVEL 0x65
#define PLACE_DOOR_AREA 0x66
#define PLACE_EXIT_START 0x6D
#define PLACE_START 0xC1

struct HubObject;
struct HubPlayer;
struct HubSprite;
struct HubText;

/* one record of the placement file */
typedef struct {
    s16 kind;                           /* 00 */
    s16 links, range, group;
    fx32 x, y, z;                       /* 08 */
    union { s32 number, way, row, angle, radius, statueSize; };     /* 14: these four mean what the kind says: of a start, a door, a statue */
    union { s32 size, heading; };       /* 18 */
    union { s32 choice, balloons, isFirst; };       /* 1C */
    s32 isSecond;                       /* 20: of the row of races in a door */
} HubPlace;                             /* 24 */

/* where and how a vehicle comes back to the island; made from a record of kind 6D */
typedef struct {
    s32 next;                           /* 00 */
    fx32 x, y, z;                       /* 04 */
    s32 way, size, choice;              /* 10 */
    u8 f1C, speed, f1E;                 /* 1C: 16 is the full one */
} HubReturn;                            /* 20 */

/* what an object has run into */
typedef struct {
    Vec *at;                            /* 00: the way it came, point by point */
    Vec *next;                          /* 04 */
    u8 pad08[0x24];
    s64 part;                           /* 2C: how far from at to next */
} HubContact;

typedef struct {
    u8 pad00[0xC];
    Vec eye;                            /* 0C */
    u8 pad18[0x1C];
    Mtx43 mtx;                          /* 34 */
} HubCamera;

typedef struct {
    HubCamera *current;                 /* 00 */
    u8 pad04[0x24];
    Vec pos;                            /* 28 */
    u8 pad34[0x24];
    u8 f58;                             /* 58 */
    u8 pad59[3];
    s32 moving;                         /* 5C: not 0 on the way from one camera to the next */
} HubCameras;

typedef void (HubObject::*HubObjectState)();

/* what everything that stands in the world begins with */
struct HubObject {
    virtual void start();               /* +00 */
    virtual void update();              /* +04 */
    virtual void destroy();             /* +08 */
    virtual void free();                /* +0C */
    virtual void f10();                 /* +10 */
    virtual void hit(HubContact *contact); /* +14 */
    virtual void f18();                 /* +18 */
    virtual void f1C();                 /* +1C */
    virtual void f20();                 /* +20 */
    virtual void f24();                 /* +24: here and at +28 stands the head of the second table */
    virtual void f28();
    virtual void f2C();                 /* +2C: from here on this is the second table too */
    virtual void f30();                 /* +30 */
    virtual void drawModel(HubCamera *view, void *model, void *anim, Mtx43 *mtx, s16 *list); /* +34 */
    virtual void draw(HubCamera *view); /* +38 */
    virtual void setTouchSize();        /* +3C */
    virtual BOOL canTouch(BOOL whole);  /* +40 */
    virtual void touched();             /* +44 */
    virtual void show(BOOL on);         /* +48 */
    HubObject *prev, *next;             /* 04 */
    s32 kind;                           /* 0C */
    s32 id;                             /* 10 */
    HubPlace *place;                    /* 14 */
    HubObjectState state;               /* 18 */
    Vec pos;                            /* 20 */
    Vec scale;                          /* 2C */
    Vec rot;                            /* 38: a whole turn is 100000 */
    u8 flags;                           /* 44: 1 dead, 2 the state has just changed */
    u8 f45;
    u8 order;                           /* 46: place in the list of objects */
    u8 f47;
    void *vt2;                          /* 48: the second table, of what is drawn */
    u8 pad4C[0x20];
    s16 list;                           /* 6C: the kept list of drawing commands */
    u8 f6E, f6F;
    s16 f70;                            /* 70 */
    u8 pad72[6];
};                                      /* 78 */

/* an object that is a picture turned to the camera */
struct HubSpriteObject : HubObject {
    u8 picture[0xC];                    /* 78 */
    fx32 width, height;                 /* 84 */
    u8 pad8C[0x18];
};                                      /* A4 */

/* the prize that rests on the ball of the rolling puzzle */
struct PuzzlePrize : HubSpriteObject {
    s32 shadow;                         /* A4 */
    fx32 fullHeight, fullWidth;         /* A8 */
    fx32 from;                          /* B0: the height it rises from */
    u8 rising;                          /* B4 */
    u8 shown;                           /* B5 */
    u8 hasShadow;                       /* B6 */
};

/* the player's vehicle, as far as the island asks for it */
struct HubPlayer : HubObject {
    virtual void f4C();                 /* +4C */
    virtual void chooseEngine();        /* +50 */
    virtual void f54(); virtual void f58(); virtual void f5C();
    virtual void f60(); virtual void f64(); virtual void f68(); virtual void f6C();
    virtual void f70v(); virtual void f74(); virtual void f78(); virtual void f7C();
    virtual void f80(); virtual void f84(); virtual void f88(); virtual void f8C();
    virtual void f90(); virtual void f94(); virtual void f98(); virtual void f9C();
    virtual void fA0(); virtual void fA4(); virtual void fA8(); virtual void fAC();
    virtual void fB0(); virtual void fB4(); virtual void fB8(); virtual void fBC();
    virtual void fC0(); virtual void fC4(); virtual void fC8(); virtual void fCC();
    virtual void fD0();
    virtual void updateSound();         /* +D4 */
    u8 pad78[0x108];
    s32 busy;                           /* 180: 1 while a puzzle has the player's attention */
    u8 pad184[0x3FC];
    s8 wheels;                          /* 580: how many are on the ground */
    u8 pad581[0x265];
    u8 hasVoice;                        /* 7E6 */
};

/* where the player comes back, and with what: the choice of racer 0 */
typedef struct {
    s16 kind;                           /* 00: F7 car, F8 hovercraft, F9 plane */
    s16 links, range, group;
    fx32 x, y, z;                       /* 08 */
    s32 number, heading;                /* 14 */
    u8 isComputer;                      /* 1C */
    u8 pad1D[7];
    s32 character;                      /* 24 */
    s32 buttons;                        /* 28 */
    s32 control;                        /* 2C */
} HubStart;

/* what an area of the ground sets off when the player comes in, leaves or stays */
typedef struct { void *vt; u8 pad04[0xC]; } HubTrigger;         /* 10 */

/* an exit: leads to a level, or asks first how the level is to be played */
struct ExitTrigger {
    HubTrigger base;
    s32 level;                          /* 10 */
    HubReturn *start;                   /* 14 */
};                                      /* 18 */



typedef struct HubNode { u8 pad00[0x10]; struct HubNode *next; } HubNode;
typedef struct { HubNode *head, *tail; } HubNodeList;
typedef struct HubShape { u8 pad00[4]; struct HubShape *prev, *next; } HubShape;
typedef struct { HubShape *head, *tail; s16 count; } HubShapeList;

struct HubNodes {
    void *vt;                           /* 000 */
    HubNodeList lists[64];              /* 004 */
    s32 size;                           /* 204 */
};                                      /* 208 */

struct HubGround {
    virtual void f00();
    virtual void f04();
    virtual void load(void *file);      /* +08 */
    virtual void draw(fx32 x, fx32 y, fx32 z, Mtx43 *view); /* +0C */
    virtual void update(s32 frame);     /* +10 */
    void *mesh;                         /* 04: what is run into and driven on */
    u8 pad08[0x4C];
    u8 useBoxes;                        /* 54 */
    u8 pad55[0x4B];
};                                      /* A0 */

/* a round body that others run into; it remembers where it was before the last step */
typedef struct {
    u8 pad00[0xC];
    Vec before, after;                  /* 0C */
    u8 pad24[4];
    u32 flags;                          /* 28 */
    u8 pad2C[4];
} HubHitBox;                            /* 30 */

/* what is found when something is tried against the ground */
typedef struct {
    u8 pad00[0x18];
    Vec16 normal;                       /* 18 */
    u8 pad1E[0x2A];
} HubHit;                               /* 48 */

/* a line through points of the placement file */
typedef struct {
    u8 pad00[0x10];
    fx32 *lengths;                      /* 10: how far each point is from the beginning */
    s32 count;                          /* 14: how many of them there are, two more than parts of the way */
    u8 pad18[0x1C];
} HubPath;                              /* 34 */

/* what an object hears of the buttons */
typedef struct {
    u8 pad00[8];
    u16 pressed;                        /* 08 */
    u8 pad0A[4];
    u16 mask;                           /* 0E: which buttons nobody after it hears */
    u8 pad10[4];
} HubKeys;                              /* 14 */

/* the button that leaves a puzzle */
typedef struct {
    u8 pad00[0x58];
    u8 pressed;                         /* 58 */
    u8 done;                            /* 59: it has gone from the screen */
} HubBackButton;

/* drawing commands, and the colour of a shadow among them */
typedef struct { u32 colour; u16 alpha; } HubShadow;
typedef struct {
    GXDLInfo list;                      /* 00 */
    HubShadow shadow;                   /* 14 */
    u8 pad1C[0x238];
} HubDrawList;                          /* 254 */
typedef struct { u8 pad00[0x24]; } HubTexture;

/* what the program knows of a level */
typedef struct {
    s32 level;                          /* 00 */
    u8 pad04[4];
    s16 music;                          /* 08 */
    s16 f0A;
    s16 model;                          /* 0C */
    s16 sky;                            /* 0E */
    s16 places;                         /* 10: the placement file, 0 or -1 none */
    s16 scene;                          /* 12: -1 none */
    void *fog;                          /* 14 */
} HubLevel;

/* the scene of the island and its worlds */
struct Hub {
    typedef void (Hub::*State)();
    void *vt;                           /* 000 */
    u8 pad004[0xC];
    s32 frame;                          /* 010 */
    u8 pad014[0x14];
    u8 backdrop[0x1C];                  /* 028 */
    u8 screenObjects[0x38];             /* 044: the objects that are not in the world */
    u8 textures[0x24];                  /* 07C: the textures that move */
    HubLevel *level;                    /* 0A0 */
    u8 objects[0x38];                   /* 0A4 */
    HubNodes nodes;                     /* 0DC */
    u8 pad2E4[0x14];
    u8 places[0x40];                    /* 2F8: the placement file */
    u8 areas[0x14];                     /* 338 */
    u8 path[0xC];                       /* 34C */
    void *world;                        /* 358: the model of the level */
    HubGround ground;                   /* 35C */
    HubShapeList shapes;                /* 3FC: what can be run into */
    u8 pad408[0x1FC];
    u8 sprites[0xC];                    /* 604 */
    s32 nextLevel;                      /* 610 */
    State oldState;                     /* 614 */
    State state;                        /* 61C */
    u8 entered;                         /* 624: the state has just changed */
    u8 pad625[3];
    HubCameras cameras;                 /* 628 */
    u8 pad688[4];
    s32 stylus[2];                      /* 68C */
    void *scene;                        /* 694 */
    u8 pad698[4];
    u8 fadeScreens;                     /* 69C */
    u8 puzzleOn;                        /* 69D */
    u8 musicFading;                     /* 69E */
};

/* a sprite of the screen */
struct HubSprite {
    virtual void f00();
    virtual void f04();
    virtual void f08();
    virtual void moveTo(fx32 x, fx32 y); /* +0C */
    virtual void release();             /* +10 */
};
struct HubText : HubSprite { };

extern "C" {

extern u8 gameState;                   /* the game is to be saved at the next change of scene */
extern s32 gLastLevel;                  /* the level the player comes from */
extern s32 gLastScene;                  /* the level of the scene before */
extern s32 gRaceKind;                  /* the way to play */
extern s32 gameKind;                  /* 0 the adventure, 2 the second adventure */
extern u8 gSavingSign[];                 /* the sign that says the game is being saved */
extern u8 gPlayTime[];                 /* the clocks of the parts of the game */
extern u8 gameOptions[];                 /* the options: music, effects */
extern HubStart gameChoices;             /* the choice of the player */
extern u8 gameProgress[];                 /* the progress of the saved game */
extern s32 gNetRacerCount;                  /* how many racers there are */
extern u8 gTrophyRace;
extern u32 gFrame;                  /* the frame counter */
extern u32 gTime;                  /* the frames since the scene began */
extern HubCameras *gCameras;
extern void *gSprites;                /* the sprites of the screen */
extern void *gObjects;                /* the objects of the world */
extern void *gScreenObjects;                /* the objects that are not in the world */
extern void *gSetups;                /* the placement file */
extern void *gAreas;                /* the areas */
extern Hub *gScene;
extern s32 gLevel;                  /* the level */
extern s32 gVehicle;                  /* the vehicle: 0 car, 1 hovercraft, 2 plane */
extern void *gSubScene;                /* the scene of the lower screen */
extern void *gSubBack;
extern HubShapeList *gColliders;
extern HubNodes *gNodes;
extern HubGround *gGround;
extern void *gCoursePath;                /* the course */
extern void *gTrack;
extern Random gRandom;
extern HubPlayer *gRacers[8];
extern u8 gPad[];                 /* who listens to the buttons */

#define PROGRESS gameProgress
#define OPTION_MUSIC (gameOptions[0])
#define OPTION_EFFECTS (gameOptions[1])
#define PLAYER (gRacers[0])

/* arithmetic */
s32 divideS32(s32 a, s32 b);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 a, fx32 b, fx32 step);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
void vecScale(fx32 s, const Vec *v, Vec *out);
BOOL vecEqual(const Vec *a, const Vec *b);
BOOL vecIsZero(const Vec *v);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
s32 playersGetLocal(void);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(void *self, Mtx43 *out);
void vecReflect(const Vec *way, const Vec *of, fx32 much);
fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
fx32 vecToUnit(const Vec *v, Vec *out);                     /* to the length of one; returns the length */
fx32 fxSin(fx32 angle);         /* sine */
fx32 fxCos(fx32 angle);         /* cosine */
fx32 fxAtan2(fx32 y, fx32 x);     /* the angle of a direction */
s32 fxClamp(s32 x, s32 low, s32 high);
s32 fxWrap(s32 x, s32 low, s32 high);
BOOL isNearMiddle(fx32 x, fx32 y, fx32 atX, fx32 atY, fx32 halfWidth, fx32 halfHeight);
fx32 randomBetween(Random *r, fx32 low, fx32 high);

/* memory and files */
void *assetGet(s32 file);
void *heapAllocAligned(u32 size, s32 align, s32 tag);
void *heapMakeInPlain(void *at, u32 size);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void *objectNewTagged(u32 size, s32 tag);
void objectFree(void *p);

/* objects */
void *objectInit(void *self);
void *objectDestroy2(void *self);
BOOL objectIsNewState(void *self);         /* whether the state has just been entered */
void objectSetState(void *self, HubObjectState state);
void objectKill(void *self);
void objectSetBody(void *self, void *hitBox, s32 kind, fx32 radius);
void objectSetBody2(void *self, void *hitBox, s32 kind, fx32 a, fx32 b);
void *solidObjectInit(void *self);
void *solidObjectDestroy2(void *self);
void solidObjectGetAreas(void *self);
void solidObjectSetBox(void *self, Vec *pos, fx32 a, fx32 b, fx32 c);
void *spriteObjectInit(void *self);
void *spriteObjectDestroy2(void *self);
void spriteObjectDraw(void *self, HubCamera *view);
void spriteObjectSetAsset(void *self, s32 file);
void *objectListInit(void *list);
void *objectListDestroy(void *list);
u32 objectNewId(s32 player);
void objectListUpdate(void *list, void *places);
void *objectListMakeFrom(void *list, void *place, u32 id);
void *objectListMakeOwn(void *list, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectListEmpty(void *list);
void *objectListFindKind(void *list, s32 kind);
void *objectListFindId(void *list, s32 id);
void *objectListFindNear(void *list, const s32 *kinds, u32 count, void *to, fx32 near2);
void touchObjectDestroy2(void *self);
void touchObjectStart(void *self);
void touchObjectUpdate(void *self);
void touchObjectCheck(void *self, BOOL on);
void touchObjectMakeMarker(void *self);
void touchModelDestroy2(void *self);
void touchModelStart(void *self);
void touchModelUpdate(void *self);
void touchModelDraw(void *self, HubCamera *view);

/* the placement file */
void *spawnerInit(void *self);
void *spawnerDestroy(void *self);
void spawnerSetFile(void *self, void *file);
void spawnerWakeNear(void *self, void *list);
void spawnerSleepFar(void *self);
HubPlace *spawnerFindFirst(void *self, s32 kind);
HubPlace *spawnerFindNext(void *self);
u8 *spawnerGetFirst(void *self);
s32 pathNodeCountPrev(HubPlace *place, u8 *base);
s32 pathNodeCountNext(HubPlace *place, u8 *base);
HubPlace *pathNodeGetPrev(HubPlace *place, s32 i, u8 *base);
HubPlace *pathNodeGetNext(HubPlace *place, s32 i, u8 *base);

/* textures that move, models and what is drawn */
void *bgSetInit(void *self);
void *bgSetDestroy(void *self);
void bgSetClear(void *self);
void waterPlacesMake(void *self, void *places);
void *waterPlacesDestroy(void *self);
void waterPlacesUpdate(void *self);
void waterPlacesStir(void *self);
void drawListBegin(GXDLInfo *l);
void drawListEnd(GXDLInfo *l);
void keptListBegin(s32 size, s16 *id, GXDLInfo *l);
void keptListDraw(s32 id);
void keptListEnd(s32 id, GXDLInfo *l);
void collidersRun(void *shapes);
void billboardDrawAt(void *picture, HubCamera *view, GXDLInfo *l, Vec *pos);
void *hitMeshSetFresh(void *model);
void hitMeshLoad(void *model, s32 file);
void *hitMeshDestroy(void *model);
void hitMeshPlace(void *model, Vec *scale, Vec *rot, Vec *pos);
void modelLoad(void *model, s32 file);
void modelDestroy(void *model);
void modelHidePart(void *model, s32 part);
void modelChangeTexture(void *model, u32 name, void *file, s32 which);
void modelAddTextures(void *model, void *file);
void modelFinish(void *model, GXDLInfo *l);
void modelBegin(void *model, Vec *eye, Mtx43 *mtx, GXDLInfo *l);
void modelPose(void *model, void *anim, Vec *eye, Mtx43 *mtx, GXDLInfo *l, s32 detail);
s32 textureUse(u64 name);
void *animPlayerInit(void *anim);
void *animPlayerGetLast(void *anim);
void animPlayerStartFile(void *anim, s32 file, s32 b, s32 c, s32 d, fx32 speed);
void animPlayerUpdateSame(void *anim);
u16 animPlayerGetLoops(void *anim);
void animStateSetPos(void *of, fx32 frame);
u16 animStateGetFrames(void *of);

/* the model of the level, cameras */
void trackPartsDestroy(void *world);
void trackPartsSetFog(void *world, void *fog);
void *trackInit(void *self, HubGround *ground, void *file, s32 b, void *textures);
void trackScrollUpdate(void *world);
void *cameraControlInit(void *cameras);
void *cameraControlDestroy(void *cameras);
void cameraControlDrop(void *cameras);
void cameraControlChange(void *cameras, void *camera, s32 slow, s32 frames, s32 how);
void cameraControlUpdate(void *cameras, fx32 *x, fx32 *y, fx32 *z, Mtx43 *view);
void cameraGetPlaces(HubCamera *camera, Vec *eye, Vec *at);
void *pointCameraInit(void *self, s32 id, void *places);
void *pointObjectCameraInit(void *self, s32 id, void *places, void *target);
void *objectCameraInit(void *self, void *target, fx32 x, fx32 y, fx32 z);

/* sprites and letters of the screen */
void *spriteListInit(void *sprites);
void *spriteListDestroy(void *sprites);
void spriteListDraw(void *sprites);
void spriteListClean(void *sprites);
void spriteListRemoveAll(void *sprites, s32 all);
HubSprite *spriteListAddAt(void *sprites, s32 file, s32 frame, s32 x, s32 y, s32 screen);
HubText *spriteListAddTextAt(void *sprites, void *string, s32 font, s32 x, s32 y, s32 screen);
void textSpriteCentreAt(void *text, s32 x, s32 y);
void spriteGetPlace(void *sprite, s32 *x, s32 *y);
void spriteSetSize(void *sprite, fx32 scaleX, fx32 scaleY, u16 angle);
void spriteDrawAt(void *sprite, s32 x, s32 y, s32 frame);
void *textGet(s32 id, s32 a);
void textFromNumber(s32 n, u16 *out);
void boxLoadChars(void *a, s32 b);
void objListsInit(s32 a);
void objListsEnd(void);
void objListFinish(void);
void objListFinishSub(void);
void objLoadMain(void);
void objLoadSub(void);
void hitMeshesClear2(void);
void touchInit(void);
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 a, s32 b);
void vramMakeHeap(s32 a, s32 b);
void drawBudgetNextFrame(void);
void soundUpdate(void);
void soundRunDriver(void);
void soundMicInit(void);
void soundMicFree(void);
void soundMicListen(s32 a);
void soundMicStop(void);

/* stylus and buttons */
void touchRead(s32 *a, s32 *b);
BOOL touchIsDown(void);               /* the stylus is down */
BOOL touchIsPressed(void);               /* it has just touched */
void touchGetMove(s32 *dx, s32 *dy);
void touchGetPlace(s32 *x, s32 *y);
void padAddUser(void *pad, void *listener, s32 before);
void padRemoveUser(void *pad, void *listener);
void padReadUser(void *pad, void *listener);
void keyRepeatInit(void *timer);
BOOL keyRepeatUpdate(void *timer, BOOL down, s32 a);

/* areas and what they set off, hit boxes, the ground */
void *mainSceneDestroy(void *ground);
void *mainSceneInit(void *ground);
void colliderPlace(void *hitBox, Vec *pos);
void colliderSetKind(void *hitBox, s32 n);
void *colliderListInit(void *shapes);
void colliderListAdd(void *shapes, void *hitBox);
void colliderListTake(void *shapes, void *hitBox);
void *triggerActionInit(void *trigger);
void *triggerActionDestroy2(void *trigger);
void triggerActionSetCondition(void *trigger, void *condition);
void *triggerZoneInit(void *area);
void *triggerZoneInit2(void *area);
void *triggerZoneDestroy2(void *area);
void triggerZonePlace(void *area, fx32 x, fx32 z, fx32 radius, s32 a);
void triggerZoneAddAction(void *area, void *trigger);
void *triggerZoneGetAction(void *area, s32 i);
void *triggerCylinderInit(void *area);
void triggerCylinderSetHeight(void *area, fx32 low, fx32 high);
void *triggerSetInit(void *areas);
void *triggerSetDestroy(void *areas);
void triggerSetAddZone(void *areas, void *area);
void triggerSetDeleteZones(void *areas);
void triggerSetAddVisitor(void *areas, void *object);
void triggerSetRemoveVisitor(void *areas, void *object);
void triggerSetUpdate(void *areas);
void *triggerSetFindZone(void *areas, fx32 x, fx32 z, fx32 radius);
void *coursePathInit(void *course);
void *coursePathDestroy(void *course);
void gameSetCourse(void *ground);
void gameSetBodies(void *shapes);

/* the ground: whether something is under or in the way of a body */
BOOL areaTreeFindGround(void *mesh, Vec *from, Vec *to, Vec *normal, fx32 *depth, HubHit *hit);
BOOL areaTreeHitBallLine(void *mesh, Vec *from, Vec *to, fx32 radius, HubHit *hit);
void surfaceHitsInit(HubHit *hit, s32 a, void *filter);
void surfaceForStanding(void);
void shadowDraw(void *mesh, u32 *colour, s32 a, Vec *at, fx32 size, HubTexture *texture, GXDLInfo *l, s32 b, s32 c);
s32 shadowListSize(s32 triangles);       /* the room a shadow takes in a list */
void textureGetState(s32 texture, HubTexture *out);

/* lines through points, and the way from one point to another */
void *splineDestroy(HubPath *path);
void splineFree(HubPath *path);
void splineStartAtId(HubPath *path, s32 id, void *places, s32 a);
void splineStartList(HubPath *path, void **points, s32 count, s32 a);
void splineGetPos(HubPath *path, fx32 *distance, Vec *out);
void splineGetMatrix(HubPath *path, fx32 *distance, Vec *pos, Vec *scale, Mtx43 *mtx);
void *splineGetSegment(HubPath *path, s32 *part, void **point);
void splineGetBetween(HubPath *path, fx32 distance, void **from, void **to, s32 *part, s32 *next, fx32 *much);
fx32 splineGetLengthTo(HubPath *path, s32 part);
void heapFree(void *p);
void routeDistance(void);
void *routeFinderDestroy(void *finder);
void routeFinderSetPath(void *finder, void *from, void *cost, u8 *base);
void *routeSearch(void *finder, void *from, void *to);
void routeFree(void *finder);

/* sound */
void musicInit(s32 a);
void musicPlay(s32 a, s32 b, s32 c, s32 frames);
void musicStart(s32 music, s32 volume, s32 a);
void musicStop(s32 frames);
void musicUpdate(void);
s32 musicIsOver(void);
void musicFadeTracks(u16 tracks, s32 volume, s32 frames);
void musicAddZones(void *areas, void *places, s32 a, s32 b);
void soundEffectsInit(void);
void soundEffectsUpdate(void);
s32 soundPlaySimple(s16 id, fx32 pitch, s32 group, s32 a);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundStopAll(void);
void soundSetVolume(s32 sound, s32 volume);
void soundSetPitch(s32 sound, s32 pitch);
void soundSetEffectsVolume(fx32 volume, s32 frames);
s32 soundGetEffectsVolume(void);
void soundSetListener(Vec *eye, Vec *way, s32 a);
void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);
void mapAddAtEdge(void *self, s32 a, s32 b);
void mapRemove(void *self);
void mapRemoveAtEdge(void *self);

/* the lower screen, fades and other parts of the program */
void savingSignUpdate(void *sign, s32 a);
void playTimeStart(void *clocks, s32 which);
void playTimeStop(void *clocks, s32 which);
void playTimePause(void *clocks);
void playTimeResume(void *clocks);
void *gameSceneInit(void *self);
void *gameSceneDestroyBase(void *self);
void gameSceneStartWipe(void *self, s32 a, s32 b, s32 c, u8 screens);
void gameSceneMoveWipe(void *self);
BOOL gameSceneIsWiping(void *self);
void gameSceneFadeTo(void *self, s32 screen, s32 level, BOOL on);
void gameSceneFade(void *self);
void gameSceneSetFade(void *self, s32 screen, s32 level, BOOL on);
void gameSceneSetFadeStep(void *self, fx32 step);
void gameSceneFadeInSub(void *self, s32 a);
void gameSceneFadeInMain(void *self, s32 a);
HubLevel *sceneGetData(s32 level);
void gameModeBeginPicture(void *self);
void racerFilesAdd(void *self, s32 character, s32 vehicles, s32 a);
void racerFilesEnd(void *self);
void assetListAdd(void *self, s32 file, BOOL on);
void assetListRemove(void *self, s32 file, BOOL on);
void assetListBuild(void *self);
void soundMenuMove(void);
void soundMenuDenied(void);
void soundMenuOpen(void);
void pauseMenuSetEnabled(void *menu, BOOL on);
void pauseSetEnabled(s32 a);
void textBoxSetText(void *text, s32 id);
void textBoxOpen(void *text, s32 id);
void textBoxSetInsert(void *text, u16 *string);
void textBoxLockKeys(void *text);
void textBoxDimBehind(void *text);
void textBoxSetQuick(void *text);
void hudCreate(void);
void hudRemove(void);
void hudUpdate(void);
void hudSend(s32 parts, s32 how, s32 a);
void *hudAdd(s32 part, s32 x, s32 y, s32 a, s32 b, s32 c, s32 d, s32 e);
void hudSetSlide(s32 a, s32 b, s32 c);
void hudNumberSet(void *panel, s32 number);
void *mapInit(void *scene);
void *mapDestroy(void *scene);
void mapUpdate(void *scene);
void mapShow(void *scene);
void mapStartById(void *scene, s32 a, s32 file, s32 b, void *places);
void mapUpdateBackground(void *scene);
void mapSetWhich(void *scene, s32 a);
void mapForgetSprites(void *scene);
void mapShowMarkers(void *scene, s32 a);

/* the levels and what has been reached */
BOOL sceneIsRace(s32 level);
BOOL sceneIsTajRace(s32 level);
void racerRemove(void *racer);
void racerDriveTo(void *racer, HubReturn *start);
void racerSetSoundOn(void *racer, BOOL on);
BOOL sceneIsWorld(s32 level);
BOOL sceneIsBoss(s32 level);
BOOL sceneIsSilverCoins(s32 level);
void gameInitChoices(void);
void gameTakeTuning(s32 vehicle, s32 racer);
void gameSetNextScene(s32 level);
void freezeAdd(s32 a, s32 b);
BOOL freezeIsOn(void);
s32 progressGetBalloons(void *progress);      /* balloons */
s32 progressGetCoins(void *progress);      /* coins */
BOOL progressHasKey(void *progress, u32 mask);
BOOL progressWorldIs(void *progress, u32 mask);
s32 progressCountTtAmulet(void *progress);
BOOL progressHasTtAmulet(void *progress, u32 mask);
s32 progressGetWizpigAmulet(void *progress);
void progressSet(void *progress, u32 flag);
BOOL progressHas(void *progress, u32 flag);
BOOL progressHasInAdventure(void *progress, s32 a);
BOOL progressSeeWorld(void *progress, s32 level);
void progressSetPuzzleFlag(void *progress, u32 bit);
BOOL progressHasPuzzleFlag(void *progress, u32 bit);
BOOL progressHasWon(void *progress, s32 race);
BOOL progressHasCoins(void *progress, s32 race);
s32 progressGetPlace(void *progress, s32 adventure, s32 race);
s32 progressGetNewBalloons(void *progress);
s32 progressAddNewBalloon(void *progress);
void progressSetLastWorld(void *progress, s32 adventure, s32 level);
void progressSetLastVehicle(void *progress, s32 adventure, s32 vehicle);
s32 progressGetLastVehicle(void *progress, s32 adventure);
BOOL progressHasStory(void *progress, u32 mask);
s32 progressWorldBit(s32 world);
s32 saveGame(void);
s32 trackGetScene(s32 race, s32 stage);
s32 trackOfScene(s32 level);
void worldGetTracks(s32 world, s32 *races);
s32 sceneGetWorld(s32 level);
s32 trackGetWorld(s32 race);
s32 trackGetBoss(s32 race);
s32 worldGetBoss(s32 world);
BOOL sceneIsOfTrack(s32 level, s32 race);
s32 trackRowGetTrack(s32 i);
s32 trackRowGetScene(s32 i, s32 stage);
s32 trackGetFirstVehicle(s32 race);

/* puzzles and what they give */
void puzzlePrizeRise(PuzzlePrize *self);

/* the island itself */
Hub *hubDestroy(Hub *self);
void hubUpdateTextures(Hub *self);
void hubMakeCounters(Hub *self);
void hubSetState(Hub *self, Hub::State state);
void hubSetNextLevel(Hub *self, s32 level);
void hubLeaveTo(Hub *self, s32 level, u8 screens);
HubPlace *hubFindStart(Hub *self, s32 id);
HubPlace *hubFindStartFrom(Hub *self, s32 from);
void hubMakeExit(Hub *self, s32 level, HubPlace *place);
void hubMakeExits(Hub *self);
void hubPlacePlayer(Hub *self, s32 vehicle);
void hubRemovePlayer(Hub *self);

/* exits and areas that say something */
struct ExitTrigger;
struct TextArea;
struct WorldChoice;
ExitTrigger *exitTriggerInit(ExitTrigger *self);
ExitTrigger *exitTriggerInit2(ExitTrigger *self);
void exitTriggerSetLevel(ExitTrigger *self, s32 level);
void exitTriggerSetStart(ExitTrigger *self, HubPlace *start);
TextArea *textAreaInit(TextArea *self);
void textAreaSetText(TextArea *self, s32 text);
void worldChoiceSetRace(WorldChoice *self, s32 race);
void worldChoiceSetStart(WorldChoice *self, HubReturn *start);
void worldChoiceSetKind(WorldChoice *self, s32 kind);
void levelNameSay(s32 level);
BOOL levelNameIsSaid(void);

}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* whether the player is up in the air with the plane */
static inline BOOL hubPlayerFlies(void)
{
    BOOL flies = FALSE;

    if (PLAYER != NULL) {
        flies = gVehicle == 2 && PLAYER->wheels == 0;
    }
    return flies;
}

static inline BOOL hubCamerasMoving(void)
{
    return gCameras->moving != 0;
}

#endif
