/* hubthings.h: the things of the island that are not racers: the base every object has, the ones that can be tapped with
   the stylus, and what they call. Include it inside extern "C", after ds.h and nitro.h. */
#ifndef DS_HUBTHINGS_H
#define DS_HUBTHINGS_H

struct HubThing;
typedef void (HubThing::*ThingState)();         /* two words: the function, and what to add to self */

/* Where the level's file puts an object; what follows the place depends on its kind. */
typedef struct {
    u8 pad00[8];
    Vec pos;                                    /* 08 */
    union {                                     /* 14 */
        struct { fx32 scale; s32 yaw; } sized;          /* Taj, and props whose size comes first */
        struct { s32 yaw; fx32 scale; } turned;         /* the lamp, and props whose turn comes first */
        struct { s32 number, yaw; } mark;               /* a place for others, found by its number */
        struct { fx32 width, depth; s16 angle, spread; } grass;     /* whole parts of 0x100000 to a turn, >> 12 */
    } own;
} PlaceRecord;

struct HubThing {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C */
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    HubThing *prev, *next;                      /* 04, 08 */
    s32 kind;                                   /* 0C */
    s32 id;                                     /* 10 */
    PlaceRecord *record;                        /* 14 */
    ThingState state;                           /* 18 */
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38: y is where it looks, 0x100000 to a turn */
    u8 flags;                                   /* 44 */
    u8 pad45[3];
};

/* One that is drawn. */
struct DrawnThing : HubThing {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    const void *vtDrawn;                        /* 48: also what sceneItemHide hides */
    u8 pad4C[0x20];
    s16 list;                                   /* 6C */
    u8 seen;                                    /* 6E */
    u8 pad6F;
    s16 area;                                   /* 70 */
    u8 pad72[6];
};

typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } ThingModel;            /* 24 bytes */
typedef struct { u8 pad00[0xB8]; } ThingAnimator;

/* One that can be tapped: it shows an icon while the player is near. */
struct TapThing : DrawnThing {
    virtual void v38(); virtual void v3C(); virtual void v40(); virtual void tapped();
    virtual void allowTap(BOOL allow);          /* +48 */
    ThingModel model;                           /* 78 */
    ThingAnimator animator;                     /* 9C */
    Mtx43 matrix;                               /* 154 */
    u8 pad184[0x5C];
    u8 near;                                    /* 1E0: the player is near enough to tap it */
    u8 pad1E1[0xF];
    fx32 tapRange;                              /* 1F0 */
    u8 pad1F4[0x1C];
    fx32 iconHeight;                            /* 210 */
    u8 pad214[8];
};

typedef struct { void *head, *tail; s16 count; u8 pad0A[2]; } ThingList;

typedef struct {
    void *prev, *next;                          /* 00, 04 */
    u16 pressed;                                /* 08 */
    u16 held;                                   /* 0A */
    u8 pad0C[2];
    u16 mask;                                   /* 0E: the keys it takes from the others */
    u8 pad10[4];
} ThingKeys;

/* What a thing is run into with. */
typedef struct HitBody HitBody;
struct HitBody {
    const void *vt;
    u8 pad04[8];
    Vec from, to;                               /* 0C, 18: the way of this frame */
    u8 pad24[4];
    s32 flags;                                  /* 28: 1 off, 2 stands still */
    s32 id;                                     /* 2C */
    s32 kind;                                   /* 30: 4 a racer, 0xB a thing of the island */
    u8 pad34[4];
    u32 mask;                                   /* 38 */
    fx32 radius;                                /* 3C */
    void *owner;                                /* 40 */
};
typedef struct { u8 pad00[0x20]; HitBody *body; } Hit;

typedef struct { u8 pad00[0x10]; fx32 *lengths; s32 count; u8 pad18[0x1C]; } ThingPath;  /* 34 bytes */

/* What was found on the way down to the ground. */
typedef struct { void *filter; u16 max; u16 count; u8 found[0x40]; } GroundHits;

/* The triangles of the ground under a shadow. */
typedef struct { void *filter; u16 max, count; u8 pad08[8]; u8 triangles[8][56]; } ThingShadow;
typedef struct {
    s32 format;                                 /* 00 */
    s32 s, t;                                   /* 04, 08: the sizes as the hardware has them */
    s32 repeat;                                 /* 0C */
    s32 width, height;                          /* 10, 14: in points */
    u32 address, palette;                       /* 18, 1C */
    s32 clear;                                  /* 20 */
} TextureInfo;

/* A sprite of the two screens; places are in points times 4096. */
struct HubSprite {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void remove();                      /* +10 */
    virtual void v14(); virtual void v18();
    virtual void show();                        /* +1C */
    u8 pad04[0x1D];
    u8 done;                                    /* 21: its pictures have all been shown */
    u8 pad22[0xE];
    fx32 x, y;                                  /* 30 */
    u8 pad38[0x1C];
    s32 width;                                  /* 54 */
    u8 pad58[4];
    s32 height;                                 /* 5C */
};

/* The window with a text (its own structure is TextBox in textbox.h). */
typedef struct {
    u8 pad00[0xB0];
    u8 style;                                   /* B0 */
    u8 padB1[3];
    u8 closed;                                  /* B4: the player has turned the last page */
    u8 quick;                                   /* B5 */
    u8 padB6[5];
    u8 toldByTaj;                               /* BB: set to 1 when Taj makes the box; nothing here reads it */
} HubTextBox;

/* The picture that is drawn behind the lower screen's menus. */
struct HubPicture : HubThing {
    u8 pad48[0x10];
    u8 left;                                    /* 58: the player has touched "back" */
    u8 gone;                                    /* 59: it is off the screen */

    void cornerButtonSlideOut();
};

typedef struct { Vec push; fx32 heading, pitch, roll, rest; } PlayerMotion;

/* The player's racer, as far as the island uses it. */
struct HubPlayer : DrawnThing {
    virtual void v38(); virtual void v3C(); virtual void v40();
    virtual void halt();                        /* +44 */
    virtual void v48(); virtual void v4C(); virtual void v50(); virtual void v54();
    virtual void letGo(BOOL free);              /* +58 */
    u8 pad78[0xE0];
    PlayerMotion motion;                        /* 158 */
    u8 pad174[0xC];
    s32 busy;                                   /* 180: may not drive */
    u8 pad184[0x3FC];
    s8 onGround;                                /* 580 */
};

typedef struct { u8 pad00[0x10]; Vec pos; u8 pad1C[4]; s32 yaw; } HubCamera;
typedef struct {
    HubCamera *now;                             /* 00 */
    u8 pad04[0x24];
    Vec eye;                                    /* 28 */
    u8 pad34[0x24];
    u8 locked;                                  /* 58: the camera stays */
    u8 pad59[3];
    void *moving;                               /* 5C: on the way from one camera to the next */
} HubCameras;
typedef struct { u8 pad00[4]; void *ground; } HubCourse;

typedef struct {
    u8 pad00[0x24];
    s32 language;                               /* 24 */
} GameSettings;

/* A maker of particles keeps an array for each thing its particles have. */
struct HubEmitter : DrawnThing {
    virtual void v38();
    virtual void moveAll();                     /* +3C */
    u8 pad78[0x18];
    Vec16 *offset;                              /* 90 */
    Vec16 *speed;                               /* 94 */
    u8 pad98[0xC];
    s16 *size;                                  /* A4 */
    u16 *colour;                                /* A8 */
    u8 padAC[8];
    u8 *alpha;                                  /* B4 */
    u8 padB8[0xC];
    s32 stays;                                  /* C4 */
};

extern Random gRandom;
extern s32 gFrame;                          /* the frame counter */
extern HubCameras *gCameras;
extern void *gSprites;                        /* the sprites of the lower screen */
extern void *gObjects;                        /* the maker of objects */
extern void *gSetups;                        /* the places of the level's file */
extern u8 *gScene;                          /* the level */
extern s32 gVehicle;                          /* the player's vehicle: 0 car, 1 hovercraft, 2 plane */
extern void *gColliders;                        /* all bodies */
extern HubCourse *gGround;
extern void *gTrack;                        /* the ground */
extern HubPlayer *gRacers;
extern u8 gPad[];                         /* who hears the keys */
extern u8 gameProgress[];                         /* the saved game */
extern GameSettings gameChoices;

#define LEVEL_TALKING 0x69D                     /* a byte of the level: somebody talks to the player */

/* the object */
extern void objectDestroy2(void *self);                          /* unmade */
extern BOOL objectIsNewState(void *self);                          /* is this the state's first frame? */
extern void objectSetState(void *self, ThingState state);
extern void objectKill(void *self);                          /* to be removed */
extern void objectSetBody(void *self, HitBody *body, s32 kind, fx32 radius);
extern void solidObjectDestroy2(void *self);
extern void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
extern void objectMakeMtx(void *self, Vec *at, Mtx43 *m);
extern s32 assetGet(s32 file);
extern PlaceRecord *spawnerFindFirst(void *places, s32 kind);
extern PlaceRecord *spawnerFindNext(void *places);
extern void objectListDestroy(ThingList *list);
extern void objectListUpdate(ThingList *list, s32 a);
extern void *objectListMakeOwn(void *maker, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
extern void objectListEmpty(ThingList *list);
extern void *objectListFindKind(void *maker, s32 kind);
extern void modelObjectDraw(void *self, void *view);
extern void touchObjectStart(void *self);
extern BOOL touchObjectCheck(void *self, s32 a);
extern void touchObjectMakeMarker(void *self);
extern void touchModelDestroy2(void *self);
extern void touchModelStart(void *self);
extern void touchModelUpdate(void *self);
extern s32 fxClamp(s32 x, s32 low, s32 high);
extern s32 fxWrap(s32 x, s32 low, s32 high);
extern void placedGetMtx(void *self, Mtx43 *m);
extern s32 placedGetDistance(void *self, Vec *to);              /* the way it lies in, as an angle */
extern void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
extern void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
extern void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
extern void sceneItemHide(void *drawn, BOOL hide);
extern void colliderPlace(HitBody *body, const Vec *to);
extern void colliderSetKind(HitBody *body, s32 with);
extern void colliderListAdd(void *bodies, HitBody *body);
extern void colliderListTake(void *bodies, HitBody *body);
extern void *objectNew(u32 size);
extern void *arrayNew(u32 size);
extern void objectFree(void *p);
extern void arrayFree(void *p);
extern void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);
extern void mapRemove(void *self);

/* keys and stylus */
extern void padAddUser(void *hearers, ThingKeys *keys, s32 order);
extern void padRemoveUser(void *hearers, ThingKeys *keys);
extern void padSetUserOrder(void *hearers, ThingKeys *keys, s32 order);
extern void padReadUser(void *hearers, ThingKeys *keys);
extern BOOL touchIsDown(void);                                /* the stylus is down */
extern BOOL touchIsPressed(void);                                /* it has just come down */
extern void touchGetMove(s32 *dx, s32 *dy);
extern void touchGetPlace(s32 *x, s32 *y);

/* model and animation */
extern void animPlayerInit(ThingAnimator *animator);
extern void animPlayerSetData(ThingAnimator *animator, void (*joint)(s32 joint, Mtx43 *m, void *user), void *user);
extern void animPlayerAddAllBones(ThingAnimator *animator);
extern void animPlayerStartFile(ThingAnimator *animator, s32 file, s32 a, s32 b, s32 mode, fx32 speed);
extern void animPlayerUpdateSame(ThingAnimator *animator);
extern u16 animPlayerGetLoops(ThingAnimator *animator);
extern void mtx43MakeAt(Mtx43 *m, fx32 x, fx32 y, fx32 z);
extern void mtx43GetRow(const Mtx43 *m, Vec *out, s32 row);
extern void modelLoad(ThingModel *model, s32 file);
extern void modelDestroy(ThingModel *model);
extern BOOL modelHasJoints(ThingModel *model);
extern void modelFinish(ThingModel *model, GXDLInfo *info);
extern void modelBegin(ThingModel *model, void *eye, Mtx43 *matrix, GXDLInfo *info);
extern void modelPose(ThingModel *model, ThingAnimator *animator, void *eye, Mtx43 *matrix, GXDLInfo *info, s32 a);
extern void textureGetState(void *texture, TextureInfo *out);
extern void textureSetAdd(s32 textures, s32 a);
extern void *textureUse(u32 hash, s32 a);
extern void listVtx16(GXDLInfo *info, fx16 x, fx16 y, fx16 z);
extern void listTexCoord(GXDLInfo *info, fx32 s, fx32 t);
extern void drawListBegin(GXDLInfo *info);
extern void drawListEnd(GXDLInfo *info);
extern void keptListBegin(s32 size, s16 *list, GXDLInfo *info);
extern void keptListDraw(s32 list);
extern void keptListEnd(s32 list, GXDLInfo *info);
extern s32 shadowListSize(s32 triangles);
extern void shadowDraw(void *ground, void *shadow, s32 a, Vec *at, fx32 size, TextureInfo *light, GXDLInfo *info, s32 b, s32 c);

/* places and angles */
extern void surfaceHitsInit(GroundHits *hits, s32 max, u32 (*filter)(u32 surface));
extern BOOL areaTreeFindGround(void *ground, const Vec *from, Vec *to, s32 a, s32 b, void *hits);   /* down to the ground */
extern fx32 vecDistanceSquared(const Vec *a, const Vec *b);          /* the distance, squared */
extern fx32 vecDistanceSquaredFlat(const Vec *a, const Vec *b);          /* the same on the level */
extern fx32 vecLengthSquared(const Vec *v);                        /* the length, squared */
extern void vecGetAngles(const Vec *way, s32 *yaw, s32 *pitch, s32 *roll);
extern void vecZero(Vec *v);
extern void vecToFx16(const Vec *from, Vec16 *to);
extern fx32 fxSin(s32 angle);                           /* sine, 0x100000 to a turn */
extern fx32 fxCos(s32 angle);
extern fx32 fxSinCos(s32 angle, fx32 *sine);               /* returns the cosine */
extern s32 randomBetween(Random *random, s32 low, s32 high);
extern void mtx43FromAngles(Mtx43 *m, const Vec *angles, s32 order);
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern BOOL vecIsZero(const Vec *v);
extern s32 divideS32(s32 a, s32 b);
extern void splineDestroy(ThingPath *path);
extern void splineStartAtId(ThingPath *path, s32 id, void *paths, s32 kind);
extern void splineGetMatrix(ThingPath *path, fx32 *distance, Vec *pos, Vec *scale, Mtx43 *matrix);

/* cameras */
extern void cameraControlChange(HubCameras *cameras, void *camera, s32 a, s32 b, s32 c);
extern void *fixedCameraInit(void *camera, fx32 x, fx32 y, fx32 z, fx32 toX, fx32 toY, fx32 toZ);
extern void *pointCameraInit(void *camera, s32 which, void *places);

/* sound */
extern void soundMenuMove(void);                                /* of the menus: moved, chosen, back, picked */
extern void soundMenuChoose(void);
extern void soundMenuBack(void);
extern void soundMenuOpen(void);
extern s32 soundPlaySimple(s16 sound, s32 volume, s32 a, s32 b);
extern BOOL soundIsPlaying(s32 sound);
extern void soundStop(s32 sound);
extern void soundSetVolume(s32 sound, s32 volume);
extern void soundSetPitch(s32 sound, s32 pitch);

/* particles */
extern void particlesDestroyBase(void *self);
extern void particlesCreate(void *self, u32 has, s32 max);
extern void particlesSetTexture(void *self, s32 textures);
extern void particlesEmit(void *self, u16 count);               /* that many more */
extern void particlesKill(void *self, u16 i);                   /* this one is over */
extern void particlesSetScale(void *self, s32 size);
extern void particlesSetOffset(void *self, u16 i, s16 x, s16 y, s16 z);
extern void particlesSetOffsetIn(void *self, u16 i, s32 radius);
extern void particlesSetSpread(void *self, u16 i, s32 up, s32 aside, s16 spread);
extern void particlesSetVelocityIn(void *self, u16 i, s16 speed);
extern void particlesSetAnyLife(void *self, u16 i, s32 low, s32 high);
extern void particlesAddRise(void *self, u16 i, s16 gravity);
extern void particlesMoveOffset(void *self, u16 i);                   /* the offset goes on by the speed */
extern void particlesGrow(void *self, u16 i, fx32 by);          /* grows */
extern void particlesFade(void *self, u16 i);                   /* fades */

/* sprites, texts, the saved game */
extern void spriteGetPlace(HubSprite *sprite, s32 *x, s32 *y);
extern void spriteSetFlags(HubSprite *sprite, s32 a);
extern void spriteSetPriority(HubSprite *sprite, u8 a);
extern void spriteSetSize(HubSprite *sprite, fx32 x, fx32 y, s32 turn);
extern void spritePlayOnce(HubSprite *sprite, fx32 speed);
extern void spriteDrawAt(HubSprite *sprite, s32 x, s32 y, s32 flip);
extern void spriteListDestroy(ThingList *sprites);
extern void spriteListDraw(ThingList *sprites);
extern void spriteListRemoveAll(ThingList *sprites, s32 a);
extern HubSprite *spriteListAddAt(void *sprites, s32 file, s32 colours, s32 x, s32 y, s32 a);
extern HubSprite *spriteListAddTextAt(void *sprites, u16 *text, s32 font, s32 x, s32 y, s32 a);
extern void textFromNumber(s32 number, u16 *out);
extern u16 *textGet(s16 text, s32 a);
extern void pauseSetEnabled(BOOL show);                           /* the race's own signs */
extern void textBoxClose(HubTextBox *box);
extern void textBoxSetText(HubTextBox *box, s32 text);
extern void textBoxOpen(HubTextBox *box, s32 text);
extern void textBoxSetInsert(HubTextBox *box, u16 *number);
extern void textBoxLockKeys(HubTextBox *box);
extern void textBoxUnlockKeys(HubTextBox *box);
extern BOOL freezeIsOn(void);
extern void gameSave(void);                                /* saves */
extern s32 progressGetBalloons(void *saved);                          /* golden balloons */
extern void progressSetWizpigAmulet(void *saved, s32 stage);
extern s32 progressGetWizpigAmulet(void *saved);
extern void progressSet(void *saved, u32 won);
extern BOOL progressHas(void *saved, u32 won);
extern void hubLeaveTo(void *level, s32 scene, s32 a);

/* Taj's challenges as the saved game marks them when they are won */
#define WON_TORCHES 1
#define WON_TOKENS 2
#define WON_CAR 4
#define WON_HOVER 8
#define WON_PLANE 0x10

/* 0 .. max-1. MATH_Rand32 of nitro.h does the same, but the upper half is not taken into a value of its own here. */
static inline u32 randomBelow(u32 max) {
    Random *r = &gRandom;
    r->x = (s64) r->mul * (s64) r->x + r->add;
    u64 x = r->x >> 32;
    if (max == 0)
        return (u32) x;
    return (u32) (x * max >> 32);
}

static inline s32 distanceOf(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline ThingState thingState(HubThing *self) {
    return self->state;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void vecCopy(Vec *to, const Vec *from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static inline void spriteTo(HubSprite *sprite, s32 x, s32 y) {
    sprite->moveTo(x << 12, y << 12);
}

static inline BOOL cameraMoves(HubCameras *cameras) {
    return cameras->moving != NULL ? TRUE : FALSE;
}

#endif
