/* bossracemode.cpp: the course of a race against a boss: how the level is set up, what is done in each frame, the steps
   from the start signs to the way out, where the player goes afterwards, the parts of the display, and how far the player
   has come. The steps themselves are methods kept in the object: the next one is noted and taken up in the next frame. */
#include "ds.h"
#include "nitro.h"

extern "C" {

/* one step of the race, a pointer to a method: the function, or the place in the table when bit 0 of the second word is set */
struct BossRace;
typedef void (BossRace::*Method)();

struct LevelInfo {
    s32 id;                         /* 0: the number of the level */
    u8 pad4[0x4];
    s16 skyA;                       /* 8 */
    s32 trackFile;                  /* C */
    s32 trackFile2;                 /* 10 */
    s32 placeFile;                  /* 14: what stands on the track */
    s32 mapFile;                    /* 18 */
    s16 skyB;                       /* 1C: -1 for none */
    s16 skyEnd;                     /* 1E */
    void *fog;                      /* 20: the level has one */
};

struct RaceBoss {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24(); virtual void f28(); virtual void f2C();
    virtual void f30(); virtual void f34(); virtual void f38(); virtual void f3C();
    virtual void f40(); virtual void f44();
    virtual void setDifficulty(s32 difficulty);         /* +48 */
    u8 pad4[0x1F2];
    s16 behind;                     /* 1F6 */
    fx32 lapPart;                   /* 1F8 */
    fx32 progress;                  /* 1FC */
    fx32 best;                      /* 200 */
    _Bool finished;                 /* 204 */
    u8 pad205[0x3];
    s32 laps;                       /* 208 */
};

/* the third in the race against others */
struct Rival {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24(); virtual void f28(); virtual void f2C();
    virtual void f30(); virtual void f34(); virtual void f38(); virtual void f3C();
    virtual void f40(); virtual void f44(); virtual void f48();
    virtual void stop();                                /* +4C */
    virtual void setMode(s32 mode);                     /* +50 */
    u8 pad4[0x44];
    s32 mode;                       /* 48 */
};

struct RacePlayer {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24(); virtual void f28(); virtual void f2C();
    virtual void f30(); virtual void f34(); virtual void f38(); virtual void f3C();
    virtual void f40(); virtual void f44(); virtual void f48(); virtual void f4C();
    virtual void ready();                               /* +50 */
    u8 pad4[0x1C];
    Vec pos;                        /* 20 */
    u8 pad2C[0x4C];
    s32 barIcon;                    /* 78 */
    u32 lapTimes[3];                /* 7C */
    s16 lap;                        /* 88 */
    u16 node;                       /* 8A */
    s8 place;                       /* 8C: 0 before the boss, 1 behind it */
    s16 lapsBack;                   /* 8E: times over the line the wrong way */
    s32 wrongWay;                   /* 90: frames */
    u32 totalTime;                  /* 94 */
    fx32 lapPart;                   /* 98 */
    fx32 progress;                  /* 9C: laps and the part of this one */
    fx32 lastProgress;              /* A0 */
    fx32 best;                      /* A4 */
    u8 padA8;
    _Bool finished;                 /* A9 */
    u8 padAA[0x7E6];
    u8 canUpgrade;                  /* 890: its item can be made stronger */
    u8 pad891[0x8B];
    s32 readsKeys;                  /* 91C: of the hovercraft: it obeys the keys although it has a control */
};

/* the two heads on the bar of the course */
struct Bar {
    virtual void drawLines();                           /* +00 */
    virtual void hide();                                /* +04 */
    virtual void show();                                /* +08 */
    virtual s32 add(s32 kind, s32 icon, s32 palette);   /* +0C */
    virtual void remove(s32 icon);                      /* +10 */
    virtual void setProgress(s32 icon, fx32 part);      /* +14 */
    virtual void setPlace();                            /* +18: does nothing */
    virtual void raise(s32 icon);                       /* +1C */
    virtual void update();                              /* +20 */
    virtual void reset();                               /* +24 */
};

/* what is drawn in 3D */
struct CourseScene {
    virtual void f00(); virtual void f04();
    virtual void begin(void *memory);                   /* +08 */
    virtual void f0C();
    virtual void end(s32 frame);                        /* +10 */
    u8 pad4[0x50];
    _Bool useBoxes;                 /* 54: what is out of sight by its box is left out */
};

struct RaceObject {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24();
    virtual void drawPaused();                          /* +28 */
};

struct RaceScene {
    virtual void f00(); virtual void f04(); virtual void f08();
    virtual void draw(fx32 x, fx32 y, fx32 z, Mtx43 *view);     /* +0C */
};

struct HudPart {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24();
    virtual void setNumber(s32 which, s32 n);           /* +28 */
    u8 pad4[0x6C];
    fx32 pictureSpeed;              /* 70: how fast its pictures change */
};

struct Intro { u8 pad0[0x28]; s32 signKind; };
struct Outro { u8 pad0[0x10]; };
struct Camera { u8 pad0[0x34]; Mtx43 view; };
struct Cameras { Camera *now; u8 pad4[0x24]; Vec pos; };
struct Keys { void *prev, *next; u16 pressed, held; u8 padC[2]; u16 mask; };
struct CoursePath { u8 pad0[0x8]; fx32 length; };

/* the numbers of an object in the file of places, and of a player's vehicle */
struct Place {
    s16 kind;                       /* 0 */
    s16 own;                        /* 2: means what the kind says */
    s16 range;                      /* 4: how near the player must be for it to be there */
    s16 group;                      /* 6 */
    s32 x, y, z;                    /* 8 */
    s32 number;                     /* 14: of the racer who starts there */
    s32 yaw;                        /* 18 */
};
struct PlayerSetup {
    Place place;                    /* 0 */
    u8 computer;                    /* 1C: nobody steers it */
    u8 pad1D[0xF];
    s32 control;                    /* 2C: 1 is steered on this machine */
    u8 pad30[0x18];
};
struct BossOfLevel { s32 kind, laps; };

struct BossRace {
    virtual void f00();
    u8 pad4[0xC];
    s32 frame;                      /* 10 */
    u8 pad14[0xA];
    s16 fadeStep;                   /* 1E: how much lighter in a frame */
    u8 pad20[0x8];
    u8 objects28[0x38];             /* 28 */
    RaceBoss *boss;                 /* 60 */
    s32 hud;                        /* 64: one bit for each part of the display that is up */
    LevelInfo *level;               /* 68 */
    s32 bossIndex;                  /* 6C */
    s32 mode;                       /* 70: 0 the first race, 1 the second, 2 against others */
    u8 objects74[0x38];             /* 74: the objects of the track */
    u8 nodes[0x21C];                /* AC */
    u8 places[0x40];                /* 2C8 */
    u8 colliders[0x208];            /* 308 */
    void *track;                    /* 510 */
    CourseScene scene;              /* 514 */
    u8 pad56C[0x48];
    u8 sprites[0xC];                /* 5B4 */
    s32 nextLevel;                  /* 5C0: the screen after the race */
    Method state;                   /* 5C4 */
    Method nextState;               /* 5CC */
    _Bool stateNew;                 /* 5D4 */
    Intro *intro;                   /* 5D8 */
    Outro *outro;                   /* 5DC */
    Keys keys;                      /* 5E0 */
    u8 pad5F0[0x4];
    u8 cameras[0x64];               /* 5F4 */
    u8 waterPlaces[0x24];           /* 658 */
    void *effects;                  /* 67C */
    u8 triggers[0x14];              /* 680 */
    CoursePath path;                /* 694 */
    Bar bar;                        /* 6A0 */
    u8 pad6A4[0x44];
    s32 lastNode;                   /* 6E8 */
    s32 laps;                       /* 6EC */
    fx32 lapShare;                  /* 6F0: one through the number of laps */
    u32 startTime;                  /* 6F4 */
    s32 shownLap;                   /* 6F8 */
    s32 shownPlace;                 /* 6FC */
    s32 hudCleared;                 /* 700: set to 0 with the display, not read here */
    u8 pad704[0x4];
    s32 lapFlash;                   /* 708: frames the time of the last lap still blinks */
    _Bool lapShown;                 /* 70C */
    s32 shownItems;                 /* 710 */
    _Bool wrongWayShown;            /* 714 */
    s32 wrongWayVoice;              /* 718 */
    s32 rightWay;                   /* 71C: frames */
    u8 upgradeShown;                /* 720: the display says that the item can be made stronger */
    s32 result;                     /* 724: 1 won, 2 lost */
    Rival *rival;                   /* 728 */
    s32 nodeCount;                  /* 72C */
    fx32 lapLength;                 /* 730 */
    s32 fade;                       /* 734 */
};

extern u8 vtBossRace[];
extern u8 vtBossRacePart[];
extern u8 vtBossCourseBar[];
extern u8 bossRaceNoText[];                            /* a text without a letter */
extern const Method bossRaceStateRun;
extern const Method bossRaceStateIntro;
extern const Method bossRaceStateLeaveNow;
extern const Method bossRaceStateLeave;
extern const Method bossRaceStateOutro;
extern BossOfLevel bossOfLevel[6];
extern s32 gLastLevel;
extern s32 gRaceKind;                                  /* the way to play: 0 the story, 3 against others */
extern s32 gameKind;
extern s32 gRacerCount;
extern u8 gSavingSign[];
extern u8 gPlayTime[];
extern u8 gameOptions[];                                 /* the volumes of music and sounds */
extern PlayerSetup gameChoices[];
extern u8 gameProgress[];                                 /* what is saved */
extern _Bool gFirstTime;
extern s32 gTitlesBackScene;
extern s32 gBossRound;
extern s32 gNetRacerCount;
extern u8 gMirroredTracks;
extern Cameras *gCameras;
extern u32 gTime;                                  /* the time in frames */
extern void *gSprites;
extern void *gObjects;                                /* the objects of the track */
extern void *gScreenObjects;
extern void *gSetups;
extern void *gAreas;
extern s32 gLevel;                                  /* the level */
extern s32 gVehicle;                                  /* the vehicle */
extern void *gSubScene;
extern Bar *gCourseBar;
extern void *gColliders;                                /* the boxes that hit each other */
extern void *gNodes;
extern RaceScene *gGround;
extern CoursePath *gCoursePath;                          /* the path of the course */
extern void *gTrack;
extern RacePlayer *gRacers[8];
extern u8 gPad[];

s32 playersGetLocal(void);
s32 divideS32(s32 a, s32 b);
void drawSetMirrored(s32 mirror);
void collidersRun(void *boxes);
void gameModeBeginPicture(BossRace *self);
void trackPartsSetFog(void *track);
void cameraControlInit(void *cameras);
void cameraControlUpdate(Cameras *self, fx32 *x, fx32 *y, fx32 *z, Mtx43 *view);
void cameraGetPlaces(Camera *self, Vec *eye, Vec *target);
void *assetGet(s32 file);
void spawnerInit(void *places);
void spawnerSetFile(void *places, void *file);
void spawnerWakeNear(void *places, void *objects);
void spawnerSleepFar(void *places);
void spawnerWakeGroup(void *places, void *objects, s32 kind);
Place *spawnerFindFirst(void *places, s32 kind);
Place *spawnerFindNext(void *places);
void objectListInit(void *objects);
void objectListUpdate(void *objects, void *places);
RacePlayer *objectListMakeFrom(void *objects, PlayerSetup *setup, s32 player);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void *objectListFindKind(void *objects, s32 kind);
s32 fxClamp(s32 v, s32 low, s32 high);
s32 planeGetSide(void *area, Vec *at);
void hitMeshesClear2(void);
void spriteListInit(void *sprites);
void spriteListDraw(void *sprites);
void spriteListClean(void *sprites);
void objListsInit(s32 a);
void objListFinish(void);
void objListFinishSub(void);
void objLoadMain(void);
void objLoadSub(void);
void *textGet(s32 file, s32 a);
void touchInit(void);
void touchRead(s32 a, s32 b);
void vramInit(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 mode);
void padAddUser(void *self, Keys *keys, s32 a);
void padReadUser(void *self, Keys *keys);
void drawBudgetNextFrame(void);
void mainSceneInit(void *self);
void colliderListInit(void *self);
void triggerSetInit(void *self);
void soundUpdate(void);
void soundRunDriver(void);
void musicStart(s16 sky, u8 volume, s32 a);
void musicStop(s32 frames);
void musicUpdate(void);
BOOL musicIsOver(void);
void musicSetTempo(fx32 volume);
void soundEffectsInit(void);
void soundEffectsUpdate(void);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
void soundStopAll(void);
void soundSetEffectsVolume(fx32 volume, s32 frames);
BOOL soundGetEffectsVolume(void);
void soundSetListener(Vec *at, Vec *way, s32 a);
void waterPlacesMake(void *self);
void waterPlacesUpdate(void *self);
void waterPlacesStir(void *self);
void *heapMakeInPlain(void *start, u32 size);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void objectFree(void *p);
void trapsClear(void);
void trapsUpdate(void);
void racerSetControl(RacePlayer *self, s32 how);
s32 racerGetItemNumber(RacePlayer *self);
void racerSetDriver(RacePlayer *self, Rival *rival);
void racerSetSoundOn(RacePlayer *self, s32 a);
void gameTakeTuning(s32 vehicle, s32 player);
void gameSetCourse(void *self);
void gameSetBodies(void *self);
void gameSetNextScene(s32 screen);
BOOL freezeIsOn(void);
void progressAddCoins(void *save, s32 n);
void progressSet(void *save, u32 bit);
BOOL progressHas(void *save, u32 bit);
void progressSetInAdventure(void *save, u32 bit);
BOOL progressHasInAdventure(void *save, u32 bit);
void progressUnlock(void *save, u32 bit);
BOOL progressIsUnlocked(void *save, u32 bit);
void progressCountRace(void *save);
void progressCountWin(void *save);
void saveGame(void);
void saveCommon(void);
void savingSignUpdate(void *self, s32 a);
void playTimeStart(void *self, s32 a);
void playTimeStop(void *self, s32 a);
void playTimePause(void *self);
void playTimeResume(void *self);
void gameSceneInit(BossRace *self);
void gameSceneStartWipe(BossRace *self, s32 screens, s32 open, s32 a, s32 b);
void gameSceneMoveWipe(BossRace *self);
BOOL gameSceneIsWiping(BossRace *self);
BOOL gameSceneIsFading(BossRace *self);
void gameSceneFade(BossRace *self);
void gameSceneSetFade(BossRace *self, s32 screen, s32 to, s32 how);
void gameSceneFadeInSub(BossRace *self, s32 a);
LevelInfo *sceneGetData(s32 level);
void *trackInit(void *self, void *a, void *file, s32 b, void *c);
void trackScrollUpdate(void *track);
void pauseMenuSetEnabled(void *object, s32 on);
void coursePathInit(CoursePath *self);
s32 coursePathMake(CoursePath *self, void *places);
s32 coursePathSide(CoursePath *path, s32 node, Vec *at);
s32 coursePathGetCount(CoursePath *path);
s32 coursePathNext(CoursePath *path, s32 node);
s32 coursePathPrevious(CoursePath *path, s32 node);
fx32 coursePathDistance(CoursePath *path, Vec *at, s32 node);
s32 coursePathCountToLast(CoursePath *path, void *places);
fx32 coursePathBetween(CoursePath *path, s32 from, s32 to);
void coursePathPlaneAlong(CoursePath *path, s32 from, s32 to, void *area);
void hudWidgetSetSpin(void *part, s32 a);
void hudWidgetSetRunning(void *part, s32 on);
void hudWidgetSetPriority(void *part, s32 a);
void hudCreate(void);
void hudUpdate(void);
void hudSend(s32 part, s32 how, s32 value);
void *hudAdd(s32 part, s32 x, s32 y, s32 a, s32 how, s32 from, s32 frames, fx32 speed);
HudPart *hudAddUsual(s32 part, s32 x, s32 y, s32 a, s32 how);
void hudSetSlide(s32 a, s32 b, fx32 speed);
void *hudFind(s32 part, s32 which);
void hudNumberSet(void *part, s32 n);
void hudTextSet(void *part, void *picture);
void *mapInit(void *self);
void mapUpdate(void *self);
void mapShow(void *self);
void mapStartById(void *self, s32 a, s32 file, s32 b, void *places);
void mapUpdateBackground(void *self);
void mapSetWhich(void *self, s32 a);
void mapForgetSprites(void *self);
void mapShowMarkers(void *self, s32 on);
void mapChoose(s32 a);

void *nodeTableInit(void *self);
Intro *bossIntroInit(Intro *self);
Intro *bossIntroDestroy(Intro *self);
BOOL bossIntroUpdate(Intro *self, BossRace *race);
Outro *bossOutroInit(Outro *self);
Outro *bossOutroDestroy(Outro *self);
BOOL bossOutroUpdate(Outro *self, BossRace *race);
void bossRaceTrackBoss(BossRace *self);
void bossTell(RaceBoss *self, s32 what);
void bossCallSoon(RaceBoss *self);
void bossStopCall(RaceBoss *self);

void bossRaceBlank(BossRace *self, BOOL top, BOOL bottom);
void bossRaceFindBoss(BossRace *self, s32 *index, RaceBoss **boss);
void bossRaceShowTimer(BossRace *self);
void bossRaceSetTimer(BossRace *self, s32 on);
void bossRaceRunState(BossRace *self);
s32 bossRaceScreenAfter(BossRace *self, BOOL won);
s32 bossRaceScreenAfterAgain(BossRace *self);
u32 bossRaceSaveBit(BossRace *self, s32 mode);
u32 bossRaceVersusBit(BossRace *self);
BOOL bossRaceIsWonTwice(BossRace *self);
BOOL bossRaceIsVersusWon(BossRace *self);
void bossRaceSetState(BossRace *self, Method next);
void bossRaceMakePlayer(BossRace *self, BOOL versus);
Place *bossRaceFindStart(BossRace *self, s32 player);
void bossRaceUpdateWeather(BossRace *self);
void bossRaceClearHud(BossRace *self);
void bossRaceShowHud(BossRace *self, s32 parts);
void bossRaceUpdateHud(BossRace *self);
void bossRaceHideWrongWay(BossRace *self);
void bossRaceTrackPlayer(BossRace *self);
void bossRaceSetPlayerControl(BossRace *self, s32 how);
void bossRaceUpdateFade(BossRace *self);

/* @implements ov3:020E2200 ds bossRivalSetMode */
void bossRivalSetMode(Rival *self, s32 mode)
{
    self->mode = mode;
}

/* @implements ov3:020E2204 ds bossRaceInit
   sets up video memory, screens and sky, loads the track and what stands on it, and makes the racers, the display and
   the first step.  The table of players is cleared for its first 8 bytes only, as in the original */
BossRace *bossRaceInit(BossRace *self)
{
    s32 mapFile;
    s32 parts;

    gameSceneInit(self);
    *(void **) self = vtBossRace;
    objectListInit(self->objects28);
    objectListInit(self->objects74);
    nodeTableInit(self->nodes);
    spawnerInit(self->places);
    colliderListInit(self->colliders);
    mainSceneInit(&self->scene);
    spriteListInit(self->sprites);
    self->keys.next = NULL;
    self->keys.prev = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = 0x2FFF;
    cameraControlInit(self->cameras);
    triggerSetInit(self->triggers);
    coursePathInit(&self->path);
    *(void **) &self->bar = vtBossCourseBar;
    *(void **) &self->bar = vtBossRacePart;
    self->outro = NULL;
    self->intro = NULL;
    gNetRacerCount = 0;
    MI_CpuFill8(gRacers, 0, 8);
    self->level = sceneGetData(gLevel);
    gLastLevel = self->level->id;
    self->nextLevel = 3;

    vramInit();
    vramSetBanks(0, 7);
    vramMakeHeap(0, 7);
    vramSetBanks(4, 0x20);
    vramMakeHeap(4, 4);
    vramSetBanks(1, 0x10);
    vramMakeHeap(1, 4);
    vramSetBanks(7, 0x40);
    vramMakeHeap(7, 9);
    vramSetBanks(8, 0x100);
    vramMakeHeap(8, 9);
    vramSetBanks(3, 0x80);
    vramMakeHeap(3, 5);
    vramSetBanks(5, 8);
    vramMakeHeap(5, 4);
    objListsInit(0);

    gObjects = self->objects74;
    gScreenObjects = self->objects28;
    gSprites = self->sprites;
    drawSetMirrored(gMirroredTracks);
    self->scene.begin(heapMakeInPlain((void *) 0x21013A0, 0x43C00));
    self->scene.useBoxes = 1;
    gameSetCourse(&self->scene);
    gameSetBodies(self->colliders);
    gCameras = (Cameras *) self->cameras;
    gNodes = self->nodes;
    gAreas = self->triggers;
    gCoursePath = &self->path;
    gCourseBar = &self->bar;
    spawnerSetFile(self->places, assetGet(self->level->placeFile));
    gSetups = self->places;
    waterPlacesMake(self->waterPlaces);
    heapNameNext(0x21);
    {
        void *track = objectNew(0x2C);

        if (track != NULL) {
            LevelInfo *level = self->level;

            track = trackInit(track, &self->scene, assetGet(level->trackFile), level->trackFile2, self->waterPlaces);
        }
        self->track = track;
    }
    if (self->level->fog != NULL) {
        trackPartsSetFog(self->track);
    }
    gTrack = self->track;
    self->frame = 0;
    if (gRaceKind == 3 && gLevel == 0x85) {
        GX_SetDispSelect(0);
    }

    GX_SetGraphicsMode(1, 4, 1);
    GX_SetVisiblePlane(0x11);
    G2_BlendNone();
    bossRaceBlank(self, 1, 1);
    reg_G2_BG3CNT = (u16) ((reg_G2_BG3CNT & 0x43) | 0x4084);
    G3X_AlphaBlend(1);
    G3X_AntiAlias(1);
    G3X_SetShading(0);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, 1);
    G3_ViewPort(0, 0, 255, 191);
    G3_SwapBuffers(0, 1);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    GXS_SetGraphicsMode(0);
    GXS_SetVisiblePlane(0x14);
    G2_SetBGPriority(reg_G2S_DB_BG0CNT, 3);

    if (self->level->skyB != -1) {
        musicStart(self->level->skyB, gameOptions[0], 0);
    } else {
        u8 volume = divideS32(gameOptions[0], 2);

        musicStart(self->level->skyA, volume, 0);
        musicSetTempo(0x800);
    }
    soundEffectsInit();
    touchInit();
    padAddUser(gPad, &self->keys, 0xB);
    self->fade = 3;
    self->effects = NULL;
    if (gLevel == 0x87 && gRaceKind == 3) {
        mapFile = 0x46;
    } else {
        mapFile = self->level->mapFile;
    }
    heapNameNext(0x1B);
    {
        void *effects = objectNew(0x184);

        if (effects != NULL) {
            effects = mapInit(effects);
        }
        self->effects = effects;
    }
    mapStartById(self->effects, 0, mapFile, 1, self->places);
    if (gRaceKind == 3) {
        mapSetWhich(self->effects, 0);
        mapShow(self->effects);
    }
    gSubScene = self->effects;
    self->bar.reset();

    switch (gRaceKind) {
    case 0:
        self->mode = 0;
        if (progressHas(gameProgress, bossRaceSaveBit(self, 0))) {
            self->mode = 1;
        }
        break;
    case 1:
        self->mode = 0;
        break;
    case 2:
        self->mode = 1;
        break;
    case 3:
        self->mode = 2;
        break;
    }
    switch (self->mode) {
    case 0:
        gBossRound = 1;
        break;
    case 1:
        gBossRound = 2;
        break;
    case 2:
        gBossRound = 3;
        break;
    }
    if (self->level->placeFile != 0) {
        self->nodeCount = coursePathMake(&self->path, self->places);
        spawnerWakeNear(self->places, self->objects74);
        if (self->mode == 0) {
            spawnerWakeGroup(self->places, self->objects74, 0x6A);
        }
        if (self->mode == 1) {
            spawnerWakeGroup(self->places, self->objects74, 0x6A);
            spawnerWakeGroup(self->places, self->objects74, 0x68);
        } else if (self->mode == 2) {
            spawnerWakeGroup(self->places, self->objects74, 0x68);
            spawnerWakeGroup(self->places, self->objects74, 0x69);
        }
        bossRaceFindBoss(self, &self->bossIndex, &self->boss);
        bossRaceMakePlayer(self, self->mode == 2 ? 1 : 0);
    }

    self->laps = bossOfLevel[self->bossIndex].laps;
    self->lapShare = FX_Div(FX_ONE, self->laps << 12);
    if ((u32) (gLevel - 0x84) <= 1) {
        self->lastNode = coursePathCountToLast(&self->path, self->places);
        s32 after = coursePathGetCount(&self->path) - self->lastNode;

        self->lapLength = self->path.length - coursePathBetween(&self->path, self->nodeCount - after, 0);
    } else {
        self->lastNode = 0;
        self->lapLength = self->path.length;
    }
    self->result = 0;
    self->boss->laps = self->laps;
    self->boss->setDifficulty(self->mode);
    if (self->rival != NULL) {
        self->rival->setMode(self->mode);
    }
    self->startTime = gTime;
    bossRaceShowTimer(self);
    parts = 0x31;
    if (gLevel != 0x84 && gLevel != 0x85) {
        parts |= 0x1C6;
    }
    bossRaceClearHud(self);
    bossRaceShowHud(self, parts);
    {
        s32 player = playersGetLocal();

        gCourseBar->raise(gRacers[player]->barIcon);
    }
    trapsClear();
    bossRaceSetState(self, bossRaceStateIntro);
    bossRaceRunState(self);
    playTimeStart(gPlayTime, 6);
    switch (gVehicle) {
    case 0:
        playTimeStart(gPlayTime, 3);
        break;
    case 1:
        playTimeStart(gPlayTime, 4);
        break;
    case 2:
        playTimeStart(gPlayTime, 5);
        break;
    }
    return self;
}

/* @implements ov3:020E291C ds bossRaceStartEffects */
void bossRaceStartEffects(BossRace *self)
{
    mapSetWhich(self->effects, 0);
    mapShow(self->effects);
}

/* @implements ov3:020E2938 ds bossRaceBlank
   makes one screen black or both */
void bossRaceBlank(BossRace *self, BOOL top, BOOL bottom)
{
    if (top) {
        gameSceneSetFade(self, 0, -16, 1);
    }
    if (bottom) {
        gameSceneSetFade(self, 1, -16, 1);
    }
}

/* @implements ov3:020E2964 ds bossRaceUpdateFade
   2 waits for the dark, 0 begins to brighten, 1 waits for that and starts the bar of the course, 3 is over */
void bossRaceUpdateFade(BossRace *self)
{
    BOOL moving;

    if (self->fade == 3) {
        return;
    }
    moving = gameSceneIsFading(self);
    switch (self->fade) {
    case 2:
        if (!moving) {
            mapChoose(0);
            self->fade = 0;
        }
        break;
    case 0:
        self->fade = 1;
        self->fadeStep = 0x4CD;
        gameSceneFadeInSub(self, 0);
        break;
    case 1:
        if (!moving) {
            self->fade = 3;
            self->bar.show();
        }
        break;
    }
}

/* @implements ov3:020E29C4 ds bossRaceFindBoss
   which of the six bosses stands on the track */
void bossRaceFindBoss(BossRace *self, s32 *index, RaceBoss **boss)
{
    for (u32 i = 0; i < 6; i++) {
        RaceBoss *found = (RaceBoss *) objectListFindKind(gObjects, bossOfLevel[i].kind);

        if (found != NULL) {
            *index = i;
            *boss = found;
            return;
        }
    }
}

/* @implements ov3:020E29F8 ds bossRaceSetPlayerControl */
void bossRaceSetPlayerControl(BossRace *self, s32 how)
{
    racerSetControl(gRacers[playersGetLocal()], how);
}

/* @implements ov3:020E2A14 ds bossRaceShowTimer
   puts up the object of kind 0xEC and switches it on */
void bossRaceShowTimer(BossRace *self)
{
    objectListMakeOwn(self->objects28, 0xEC, 2, 0, 0, 0);
    bossRaceSetTimer(self, 1);
}

/* @implements ov3:020E2A38 ds bossRaceSetTimer */
void bossRaceSetTimer(BossRace *self, s32 on)
{
    void *object = objectListFindKind(self->objects28, 0xEC);

    if (object != NULL) {
        pauseMenuSetEnabled(object, on);
    }
}

/* @implements ov3:020E2A50 ds bossRaceUpdate
   one frame: what has to be loaded in the blank, then the race or, while it is paused, only its pictures, then the view */
void bossRaceUpdate(BossRace *self)
{
    s32 frame;
    Mtx43 view;
    fx32 x, y, z;

    if (self->frame & 1) {
        OS_WaitVBlankIntr();
    }
    OS_WaitVBlankIntr();
    frame = self->frame;
    if (self->effects != NULL) {
        mapUpdateBackground(self->effects);
    }
    objListFinish();
    objListFinishSub();
    objLoadMain();
    objLoadSub();
    drawBudgetNextFrame();
    hitMeshesClear2();
    trackScrollUpdate(self->track);
    soundUpdate();
    musicUpdate();
    soundEffectsUpdate();
    gameSceneMoveWipe(self);
    gameSceneFade(self);
    padReadUser(gPad, &self->keys);
    touchRead(0, 0);
    objectListUpdate(self->objects28, NULL);
    if (!freezeIsOn()) {
        bossRaceRunState(self);
        self->bar.update();
        if (self->outro == NULL) {
            bossRaceUpdateHud(self);
        }
        hudUpdate();
        if (self->level->placeFile != 0) {
            spawnerWakeNear(self->places, self->objects74);
            spawnerSleepFar(self->places);
        }
        bossRaceUpdateWeather(self);
        objectListUpdate(self->objects74, self->places);
        bossRaceUpdateFade(self);
        collidersRun(gColliders);
        if (self->effects != NULL) {
            mapUpdate(self->effects);
        }
        trapsUpdate();
        playTimeResume(gPlayTime);
    } else {
        if (self->effects != NULL) {
            mapForgetSprites(self->effects);
            mapShowMarkers(self->effects, 0);
            mapUpdate(self->effects);
            mapShowMarkers(self->effects, 1);
        }
        if (self->intro != NULL) {
            RaceObject *sign = (RaceObject *) objectListFindKind(gObjects, self->intro->signKind);

            if (sign != NULL) {
                sign->drawPaused();
            }
        }
        playTimePause(gPlayTime);
    }

    if (!freezeIsOn()) {
        cameraControlUpdate(gCameras, &x, &y, &z, &view);
    } else {
        Cameras *cameras = gCameras;

        view = cameras->now->view;

        Vec pos = cameras->pos;

        x = pos.x;
        y = pos.y;
        z = pos.z;
    }
    {
        Vec at;
        Vec target;
        Vec way;

        at.x = x;
        at.y = y;
        at.z = z;
        cameraGetPlaces(gCameras->now, &at, &target);
        VEC_Subtract(&target, &at, &way);
        soundSetListener(&at, &way, 0);
    }
    gGround->draw(x, y, z, &view);
    savingSignUpdate(gSavingSign, 1);
    if (freezeIsOn()) {
        spriteListClean(self->sprites);
    } else {
        spriteListDraw(self->sprites);
    }
    trackScrollUpdate(self->track);
    soundRunDriver();
    if (self->frame == frame) {
        OS_WaitVBlankIntr();
    }
}

/* @implements ov3:020E2C90 ds bossRaceRunState
   takes up the next step if it is another, and does the present one */
void bossRaceRunState(BossRace *self)
{
    self->stateNew = 0;
    if (self->nextState != self->state) {
        self->stateNew = 1;
        self->state = self->nextState;
    }
    (self->*self->nextState)();
}

/* @implements ov3:020E2D10 ds bossRaceRunIntro */
void bossRaceRunIntro(BossRace *self)
{
    if (self->stateNew) {
        Intro *intro;

        self->intro = NULL;
        heapNameNext(0x2A);
        intro = (Intro *) objectNew(0x34);
        if (intro != NULL) {
            intro = bossIntroInit(intro);
        }
        self->intro = intro;
        gameSceneStartWipe(self, 1, 1, 0, 0);
    }
    bossRaceTrackBoss(self);
    bossRaceTrackPlayer(self);
    if (bossIntroUpdate(self->intro, self)) {
        Intro *intro = self->intro;

        if (intro != NULL) {
            bossIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
        playTimeStart(gPlayTime, 1);
        bossRaceSetState(self, bossRaceStateRun);
    }
}

/* @implements ov3:020E2DA0 ds bossRaceRunRace */
void bossRaceRunRace(BossRace *self)
{
    bossRaceTrackBoss(self);
    bossRaceTrackPlayer(self);
    if (gRacers[playersGetLocal()]->finished) {
        self->result = 1;
    } else if (self->boss->finished) {
        self->result = 2;
    }
    if (self->result != 0) {
        bossRaceSetState(self, bossRaceStateOutro);
    }
}

/* @implements ov3:020E2DFC ds bossRaceRunOutro
   shows how it ended, then settles the prize, what is saved and the screen that follows */
void bossRaceRunOutro(BossRace *self)
{
    if (self->stateNew) {
        Outro *outro;

        self->outro = NULL;
        playTimeStop(gPlayTime, 1);
        heapNameNext(0x2A);
        outro = (Outro *) objectNew(0x10);
        if (outro != NULL) {
            outro = bossOutroInit(outro);
        }
        self->outro = outro;
        bossRaceHideWrongWay(self);
        bossRaceSetPlayerControl(self, 2);
        bossTell(self->boss, 1);
        if (self->rival != NULL) {
            self->rival->stop();
        }
    }
    if (bossOutroUpdate(self->outro, self)) {
        u32 bit;
        Outro *outro = self->outro;

        if (outro != NULL) {
            bossOutroDestroy(outro);
            objectFree(outro);
        }
        self->outro = NULL;
        musicStop(0x1E);
        gRaceKind = 0;
        if (self->mode == 2) {
            if (bossRaceIsVersusWon(self)) {
                if (self->result == 1) {
                    progressAddCoins(gameProgress, 1);
                    saveGame();
                }
                self->nextLevel = bossRaceScreenAfterAgain(self);
            } else {
                if (self->result == 1) {
                    progressAddCoins(gameProgress, 100);
                    saveGame();
                }
                self->nextLevel = bossRaceScreenAfter(self, self->result == 1 ? 1 : 0);
            }
        } else if (bossRaceIsWonTwice(self)) {
            self->nextLevel = bossRaceScreenAfterAgain(self);
        } else {
            self->nextLevel = bossRaceScreenAfter(self, self->result == 1 ? 1 : 0);
        }

        if (self->result == 1) {
            progressCountRace(gameProgress);
            if (self->mode == 2) {
                bit = bossRaceVersusBit(self);
                gFirstTime = !progressHasInAdventure(gameProgress, bit);
            } else {
                bit = bossRaceSaveBit(self, self->mode);
                gFirstTime = !progressHas(gameProgress, bit);
            }
            if (gFirstTime) {
                if (self->mode == 2) {
                    progressSetInAdventure(gameProgress, bit);
                } else {
                    progressSet(gameProgress, bit);
                }
                if (bit == 0x4000) {
                    if (gameKind == 0) {
                        if (!progressIsUnlocked(gameProgress, 0x200)) {
                            progressUnlock(gameProgress, 0x200);
                            gTitlesBackScene = 0xCE;
                            saveCommon();
                        }
                    } else if (gameKind == 2) {
                        if (!progressIsUnlocked(gameProgress, 0x400)) {
                            progressUnlock(gameProgress, 0x400);
                            gTitlesBackScene = 0xCF;
                            saveCommon();
                        }
                    }
                }
                saveGame();
            }
        } else {
            progressCountWin(gameProgress);
        }
        bossRaceSetState(self, bossRaceStateLeave);
    }
}

/* @implements ov3:020E3028 ds bossRaceScreenAfter
   the scene for a boss just beaten or not */
s32 bossRaceScreenAfter(BossRace *self, BOOL won)
{
    switch (gLevel) {
    case 0x84:
        if (won) {
            return 0x9F;
        }
        return 0x9E;
    case 0x85:
        if (won) {
            return 0xA2;
        }
        return 0xA1;
    case 0x86:
        if (won) {
            return 0xA5;
        }
        return 0xA4;
    case 0x87:
        if (won) {
            return 0xA8;
        }
        return 0xA7;
    case 0x88:
        if (won) {
            return 0x95;
        }
        return 0xBB;
    case 0x89:
        if (won) {
            return 0xB8;
        }
        return 0xB4;
    }
    return 0;
}

/* @implements ov3:020E309C ds bossRaceScreenAfterAgain
   the world to go back to when the boss had been beaten before */
s32 bossRaceScreenAfterAgain(BossRace *self)
{
    switch (gLevel) {
    case 0x84:
        return 0x79;
    case 0x85:
        return 0x7B;
    case 0x86:
        return 0x7A;
    case 0x87:
        return 0x7C;
    case 0x88:
        return 0x7E;
    case 0x89:
        return 0x7D;
    }
    return 0;
}

/* @implements ov3:020E30E0 ds bossRaceSaveBit
   the bit that is saved when the first or the second race against this boss is won */
u32 bossRaceSaveBit(BossRace *self, s32 mode)
{
    if (mode == 0) {
        switch (gLevel) {
        case 0x84:
            return 0x20;
        case 0x85:
            return 0x80;
        case 0x86:
            return 0x200;
        case 0x87:
            return 0x800;
        case 0x88:
            return 0x2000;
        case 0x89:
            return 0x4000;
        }
    } else if (mode == 1) {
        switch (gLevel) {
        case 0x84:
            return 0x40;
        case 0x85:
            return 0x100;
        case 0x86:
            return 0x400;
        case 0x87:
            return 0x1000;
        case 0x88:
            return 0x2000;
        case 0x89:
            return 0x4000;
        }
    }
    return 0x20;
}

/* @implements ov3:020E3178 ds bossRaceVersusBit
   the same for the race against others: another word of the save */
u32 bossRaceVersusBit(BossRace *self)
{
    switch (gLevel) {
    case 0x84:
        return 0x20;
    case 0x85:
        return 0x40;
    case 0x86:
        return 0x80;
    case 0x87:
        return 0x100;
    }
    return 0;
}

/* @implements ov3:020E31B0 ds bossRaceIsWonTwice */
BOOL bossRaceIsWonTwice(BossRace *self)
{
    u32 bit;

    switch (gLevel) {
    case 0x84:
        bit = 0x40;
        break;
    case 0x85:
        bit = 0x100;
        break;
    case 0x86:
        bit = 0x400;
        break;
    case 0x87:
        bit = 0x1000;
        break;
    case 0x88:
        bit = 0x2000;
        break;
    case 0x89:
        bit = 0x4000;
        break;
    }
    return progressHas(gameProgress, bit);
}

/* @implements ov3:020E3204 ds bossRaceIsVersusWon */
BOOL bossRaceIsVersusWon(BossRace *self)
{
    u32 bit;

    switch (gLevel) {
    case 0x84:
        bit = 0x20;
        break;
    case 0x85:
        bit = 0x40;
        break;
    case 0x86:
        bit = 0x80;
        break;
    case 0x87:
        bit = 0x100;
        break;
    }
    return progressHasInAdventure(gameProgress, bit);
}

/* @implements ov3:020E3244 ds bossRaceRunLeave
   fades picture and sound out, then goes to the next screen */
void bossRaceRunLeave(BossRace *self)
{
    if (self->stateNew) {
        void *object;

        musicStop(0x1E);
        soundSetEffectsVolume(0, 0x1E);
        gameSceneStartWipe(self, 1, 0, 0, 0);
        object = objectListFindKind(self->objects28, 0xEC);
        if (object != NULL) {
            pauseMenuSetEnabled(object, 0);
        }
    } else if (!gameSceneIsWiping(self) && musicIsOver() == 1 && !soundGetEffectsVolume()) {
        gameSetNextScene(self->nextLevel);
        soundStopAll();
        soundSetEffectsVolume(FX_MulFunc(gameOptions[1] << 12, 0x20), 0);
    }
}

/* @implements ov3:020E32CC ds bossRaceSetState */
void bossRaceSetState(BossRace *self, Method next)
{
    self->nextState = next;
}

/* @implements ov3:020E32E4 ds bossRaceLeave */
void bossRaceLeave(BossRace *self)
{
    bossRaceSetState(self, bossRaceStateLeaveNow);
}

/* @implements ov3:020E32F4 ds bossRaceSetNextLevel */
void bossRaceSetNextLevel(BossRace *self, s32 level)
{
    self->nextLevel = level;
}

/* @implements ov3:020E32FC ds bossRaceDraw */
void bossRaceDraw(BossRace *self)
{
    self->scene.end(self->frame);
    gameModeBeginPicture(self);
    self->frame++;
}

/* @implements ov3:020E3320 ds bossRaceMakePlayer
   the player's vehicle for this boss, at its place on the line, and against others the third in the race */
void bossRaceMakePlayer(BossRace *self, BOOL versus)
{
    s32 player = playersGetLocal();
    s32 rivalKind = 0;
    s32 kind = 0;
    s32 vehicle;
    Place *start;
    RacePlayer *racer;

    self->rival = NULL;
    switch (gLevel) {
    case 0x84:
        vehicle = 0;
        kind = 0xFD;
        rivalKind = 0x152;
        break;
    case 0x87:
    case 0x89:
        vehicle = 2;
        kind = 0xFF;
        rivalKind = 0x155;
        break;
    case 0x85:
        vehicle = 1;
        kind = 0xFE;
        rivalKind = 0x154;
        break;
    case 0x88:
        vehicle = versus ? 1 : 0;
        kind = versus ? 0xFE : 0xFD;
        rivalKind = 0x154;
        break;
    case 0x86:
        vehicle = 1;
        kind = 0xFE;
        rivalKind = 0x153;
        break;
    }
    gRacerCount = 1;
    gameChoices[player].control = 1;
    gameChoices[player].computer = 0;
    start = bossRaceFindStart(self, player);
    gameChoices[player].place.kind = start->kind;
    gameChoices[player].place.own = start->own;
    gameChoices[player].place.range = start->range;
    gameChoices[player].place.group = start->group;
    gameChoices[player].place.x = start->x;
    gameChoices[player].place.y = start->y;
    gameChoices[player].place.z = start->z;
    gameChoices[player].place.number = start->number;
    gameChoices[player].place.yaw = start->yaw;
    gameChoices[player].place.kind = kind;
    gameTakeTuning(vehicle, player);
    racer = objectListMakeFrom(self->objects74, &gameChoices[player], player);
    if (versus) {
        self->rival = (Rival *) objectListMakeOwn(self->objects74, rivalKind, 4, 0, 0, 0);
        racerSetDriver(racer, self->rival);
        if (gLevel == 0x85) {
            racer->readsKeys = 1;
        }
    } else {
        racerSetDriver(racer, NULL);
    }
    racer->ready();
    racerSetSoundOn(racer, 1);
    gRacers[player] = racer;
}

/* @implements ov3:020E34B4 ds bossRaceFindStart
   the place on the line with the player's number */
Place *bossRaceFindStart(BossRace *self, s32 player)
{
    Place *place;

    for (place = spawnerFindFirst(self->places, 0xC1); place != NULL; place = spawnerFindNext(self->places)) {
        if (place->number == player) {
            break;
        }
    }
    return place;
}

/* @implements ov3:020E34E0 ds bossRaceUpdateWeather */
void bossRaceUpdateWeather(BossRace *self)
{
    waterPlacesStir(self->waterPlaces);
    waterPlacesUpdate(self->waterPlaces);
}

/* @implements ov3:020E34FC ds bossRaceClearHud */
void bossRaceClearHud(BossRace *self)
{
    hudCreate();
    hudSetSlide(3, 0, 0xCD);
    self->shownLap = 1;
    self->shownPlace = 1;
    self->wrongWayShown = 0;
    self->wrongWayVoice = 0;
    self->hudCleared = 0;
    self->lapFlash = 0;
    self->upgradeShown = 0;
    self->hud = 0;
}

/* @implements ov3:020E3540 ds bossRaceShowHud
   puts up the parts of the display whose bits are set */
void bossRaceShowHud(BossRace *self, s32 parts)
{
    self->hud |= parts;
    if (parts & 0x100) {
        HudPart *part = hudAddUsual(0x17, 0x37, 0x12, 0, 1);

        hudWidgetSetPriority(part, 1);
        part->pictureSpeed = 0xC00;
    }
    if (parts & 2) {
        HudPart *part = hudAddUsual(8, 0x2A, 0xA, 0, 1);

        hudWidgetSetPriority(part, 0);
        part->setNumber(0, self->laps);
        hudNumberSet(part, 1);
    }
    if (parts & 4) {
        HudPart *part = hudAddUsual(9, 0xC, 0xA, 0, 1);

        hudTextSet(part, textGet(0xFBF, 0));
    }
    if (parts & 8) {
        hudAddUsual(0xA, 0xBE, 0xA, 0, 1);
    }
    if (parts & 0x10) {
        hudAddUsual(0xD, 0x6E, 0xE, 0, 1);
    }
    if (parts & 0x20) {
        hudAddUsual(0xC, 0x80, 0x60, 0, 3);
    }
    if (parts & 0x40) {
        hudAdd(0x11, 0x80, 0x60, 0, 1, 3, 0x14, 0xCD);
    }
    if (parts & 0x80) {
        hudAdd(0x14, 0x80, 0x60, 0, 1, 3, 0x14, 0xCD);
    }
    if (parts & 1) {
        hudWidgetSetSpin(hudAdd(0xE, 0x1A, 0xA6, 0, 2, 3, 0, 0x333), 1);
    }
    if (parts & 0x200) {
        hudAddUsual(0x10, 0xE2, 0xA0, 1, 3);
    }
    if (parts & 0x400) {
        hudAddUsual(0x12, 0xA, 0x46, 0, 3);
    }
    if (parts & 0x800) {
        hudTextSet(hudAdd(0x16, 0xA, 0x32, 0, 1, 3, 0x3C, 0xCD), bossRaceNoText);
    }
}

/* @implements ov3:020E36E8 ds bossRaceUpdateHud
   the lap with its signs, the place, the sign for the wrong way, the time of the lap, the number of things held.  Who
   turns round for a second in the first boss's race against others has lost */
void bossRaceUpdateHud(BossRace *self)
{
    RacePlayer *player = gRacers[playersGetLocal()];

    if ((self->hud & 2) && player->lap < self->laps + 1 && self->shownLap < player->lap) {
        self->shownLap = player->lap;
        switch (player->lap) {
        case 2:
            if (self->hud & 0x80) {
                soundPlaySimple(0x59, 0x1000, 0, 0);
                hudSend(0x14, 3, 0);
                break;
            }
        case 3:
            if (self->hud & 0x40) {
                soundPlaySimple(0x69, 0x1000, 0, 0);
                hudSend(0x11, 3, 0);
            }
            if (self->hud & 0x100) {
                hudSend(0x17, 3, 0);
            }
            break;
        }
        hudSend(8, 0, self->shownLap);
    }
    if (self->hud & 0x10) {
        self->shownPlace = player->place;
        hudSend(0xD, 0, self->shownPlace + 1);
    }
    if (self->hud & 0x20) {
        if (player->wrongWay > 0x3C) {
            player->wrongWay = 0x3D;
            if (!self->wrongWayShown) {
                if (gLevel == 0x84 && self->mode == 2) {
                    self->boss->finished = 1;
                } else {
                    s32 voice;

                    if (self->wrongWayVoice == 0) {
                        soundPlaySimple(0x58, 0x1000, 0, 0);
                        voice = 1;
                    } else {
                        soundPlaySimple(0x57, 0x1000, 0, 0);
                        voice = 0;
                    }
                    self->wrongWayVoice = voice;
                    hudSend(0xC, 3, 0);
                    self->wrongWayShown = 1;
                }
            }
        } else if (self->wrongWayShown == 1) {
            hudSend(0xC, 4, 0);
            self->wrongWayShown = 0;
        }
    }
    if (self->hud & 8) {
        if (self->lapFlash != 0) {
            self->lapFlash--;
            if (!(self->lapFlash & 3)) {
                void *part = hudFind(0xA, -1);

                if (self->lapFlash == 0) {
                    self->lapShown = 1;
                    hudWidgetSetRunning(part, self->lapShown);
                } else if (self->lapShown) {
                    self->lapShown = 0;
                    hudWidgetSetRunning(part, self->lapShown);
                } else {
                    self->lapShown = 1;
                    hudWidgetSetRunning(part, self->lapShown);
                }
            }
            hudSend(0xA, 0, player->lapTimes[player->lap - 2]);
        } else if (player->finished) {
            hudSend(0xA, 0, player->totalTime);
        }
    }
    if (self->hud & 1) {
        s32 items = racerGetItemNumber(player);

        if (items != self->shownItems) {
            self->shownItems = items;
            hudSend(0xE, 0, items);
        }
    }
    if (self->hud & 0x200) {
        u8 on = player->canUpgrade;

        if (self->upgradeShown != on && self->intro == NULL) {
            self->upgradeShown = on;
            if (on == 1) {
                hudSend(0x10, 3, 0);
            } else {
                hudSend(0x10, 4, 0);
            }
        }
    }
}

/* @implements ov3:020E3950 ds bossRaceHideWrongWay */
void bossRaceHideWrongWay(BossRace *self)
{
    if ((self->hud & 0x20) && self->wrongWayShown == 1) {
        hudSend(0xC, 4, 0);
        self->wrongWayShown = 0;
    }
}

/* @implements ov3:020E397C ds bossRaceHideHud
   takes away the parts of the display whose bits are set; the caller hands over the outro, which is not used */
void bossRaceHideHud(Outro *self, s32 parts)
{
    if (parts & 0x10) {
        hudSend(0xD, 4, 0);
    }
    if (parts & 0x100) {
        hudSend(0x17, 4, 0);
    }
    if (parts & 2) {
        hudSend(8, 4, 0);
    }
    if (parts & 4) {
        hudSend(9, 4, 0);
    }
    if (parts & 8) {
        hudSend(0xA, 4, 0);
    }
    if (parts & 1) {
        hudSend(0xE, 0, 0);
    }
    if (parts & 0x200) {
        hudSend(0x10, 4, 0);
    }
    if (parts & 0x400) {
        hudSend(0x12, 4, 0);
    }
    hudSend(0x15, 4, 0);
}

/* @implements ov3:020E3A14 ds bossRaceIsBetweenNodes */
BOOL bossRaceIsBetweenNodes(BossRace *self, s32 from, s32 to, Vec *at)
{
    s32 area[4];

    coursePathPlaneAlong(&self->path, from, to, area);
    if (planeGetSide(area, at) == 1) {
        return 1;
    }
    return 0;
}

/* @implements ov3:020E3A40 ds bossRaceTrackPlayer
   the next point of the course the player makes for, the laps with their times, the place against the boss and how long
   the player has been going the wrong way.  In the first boss's level a player on that point's ground ends the race */
void bossRaceTrackPlayer(BossRace *self)
{
    RacePlayer *player = gRacers[playersGetLocal()];
    s32 node = player->node;
    s32 next = coursePathNext(gCoursePath, node);
    s32 ahead, side;
    s32 place;
    fx32 way;

    if (gLevel == 0x84 && bossRaceIsBetweenNodes(self, node, next, &player->pos)) {
        self->boss->finished = 1;
    }
    ahead = coursePathSide(gCoursePath, next, &player->pos);
    side = coursePathSide(gCoursePath, node, &player->pos);
    if (ahead != 1) {
        player->node = next;
        if (next == 0 || next == self->lastNode) {
            if (player->lap < self->laps + 1) {
                player->lap++;
            }
            if (player->lapsBack == 0) {
                s32 last = player->lap - 2;
                s32 now = player->lap - 1;

                if (!player->finished) {
                    if (last >= 0) {
                        player->lapTimes[last] = gTime - self->startTime - player->lapTimes[last];
                    }
                    if (now < self->laps) {
                        player->lapTimes[now] = gTime - self->startTime;
                    }
                }
                self->lapFlash = 0x28;
            }
            player->lapsBack = 0;
        }
    } else if (side == 1) {
        player->node = coursePathPrevious(gCoursePath, node);
        if (node == 0) {
            if (player->lapsBack == 0) {
                player->lap--;
            }
            player->lapsBack++;
        }
    }

    way = coursePathDistance(&self->path, &player->pos, player->node);
    if (way > self->lapLength) {
        way = self->lapLength;
    }
    player->lapPart = FX_Div(way, self->lapLength);
    player->progress = player->lapPart + (player->lap << 12);
    if (gLevel == 0x85 && self->mode == 2 && player->progress < FX_ONE) {
        player->progress = FX_ONE;
    }
    if (player->progress > player->best) {
        player->best = player->progress;
    }
    self->bar.setProgress(player->barIcon, fxClamp(FX_MulFunc(player->best - FX_ONE, self->lapShare), 0, FX_ONE));

    place = player->place;
    if (player->progress >= self->boss->progress) {
        player->place = 0;
        self->boss->behind = 1;
    } else {
        player->place = 1;
        self->boss->behind = 0;
    }
    if (player->place != place) {
        if (player->place == 1) {
            bossCallSoon(self->boss);
        } else {
            bossStopCall(self->boss);
        }
    }
    if (player->progress < player->lastProgress) {
        player->wrongWay++;
        self->rightWay = 0;
    } else {
        if (player->progress > player->lastProgress) {
            self->rightWay++;
        }
        if (self->rightWay > 5) {
            player->wrongWay = 0;
        }
    }
    player->lastProgress = player->progress;
    if (player->lap > self->laps) {
        player->finished = 1;
    }
}

}
