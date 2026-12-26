/* loading.cpp: the screen that is shown while the next place is loaded: it swaps the overlays, reads the files on a
   second thread, and with several machines sends to each what it cannot read from a cartridge of its own. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {
#include "game.h"

#define REG_DISPCNT (*(volatile u32 *) 0x4000000)
#define REG_POWCNT1 (*(volatile u16 *) 0x4000304)
#define REG_DISPCNT_SUB (*(volatile u32 *) 0x4001000)

#define STACK_SIZE 0x1800
#define NO_KEY 0xFFFF

/* The numbers of the overlays are addresses that the linker makes. */
extern u8 OVERLAY_0_ID[], OVERLAY_1_ID[], OVERLAY_2_ID[], OVERLAY_3_ID[], OVERLAY_4_ID[];
extern u8 OVERLAY_5_ID[], OVERLAY_6_ID[], OVERLAY_7_ID[];
#define OVERLAY_RACE ((s32) OVERLAY_0_ID)
#define OVERLAY_HUB ((s32) OVERLAY_1_ID)
#define OVERLAY_MENU ((s32) OVERLAY_2_ID)
#define OVERLAY_BOSS ((s32) OVERLAY_3_ID)
#define OVERLAY_FOUR ((s32) OVERLAY_4_ID)
#define OVERLAY_NET ((s32) OVERLAY_5_ID)
#define OVERLAY_NONE ((s32) OVERLAY_6_ID)               /* only the end of the first five */
#define OVERLAY_MENU_MORE ((s32) OVERLAY_7_ID)

/* A picture that fills a screen. */
typedef struct { u8 f0[0x1C]; } Backdrop;

/* What a place needs. */
typedef struct {
    s32 f0;                         /* 0 */
    const char *files;              /* 4: the list of its files, NULL for a place without any */
    s16 music;                      /* 8 */
    u8 padA[0x2];
    s16 raceSounds[2];              /* C */
    u8 pad10[0xC];
    s16 bossSounds[2];              /* 1C */
} PlaceInfo;

/* The work is done in steps; vtLoading, size 0x17C. */
struct LoadingScreen {
    virtual void destroy();                 /* +00 */
    u8 pad4[0x24];
    u8 sprites[0xC];                /* 28 */
    u8 *stack;                      /* 34 */
    PlaceInfo *place;               /* 38 */
    Sprite *title;                  /* 3C */
    Sprite *dial;                   /* 40 */
    Sprite *needle;                 /* 44 */
    u8 pad48[0x8];
    Sprite *signal;                 /* 50: how good the connection is */
    Sprite *text;                   /* 54: "loading" with one, two and three dots */
    s32 textFrames;                 /* 58 */
    Backdrop top;                   /* 5C */
    Backdrop bottom;                /* 78 */
    s32 step;                       /* 94 */
    s32 entered;                    /* 98: the step has begun */
    fx32 shown;                     /* 9C: how far the needle has come */
    u8 showsSignal;                 /* A0 */
    u8 small;                       /* A1: the dial alone, at half its size */
    u8 hidden;                      /* A2: nothing is shown */
    u8 padA3;
    void *files;                    /* A4: the list of files, of a class for each kind of place */
    void *heap;                     /* A8 */
    void *assets;                   /* AC */
    OSThread *mainThread;           /* B0 */
    u8 firstTime;                   /* B4: the overlays are sent even when they are the same */
    u8 waitForOthers;               /* B5 */
    u8 padB6[0x2];
    fx32 progress;                  /* B8: of this step */
    OSThread thread;                /* BC */
};

/* The two overlays that are in memory. */
typedef struct {
    u8 sent;                        /* 0: they have been sent once to the others */
    u8 startSecond;                 /* 1: the second is loaded and has to be started */
    u8 receiveSecond;               /* 2: the second is the one that arrives */
    u8 startFirst;                  /* 3 */
    u8 pad4[0x1C];
    FSOverlayInfo first;            /* 20: one of 0 to 4 */
    FSOverlayInfo second;           /* 4C: 5 or 7 */
} Overlays;

typedef struct { s32 second, first; } OverlayIds;

/* How much of the whole a step is, and when it is left out. */
typedef struct {
    u8 weight;                      /* 0 */
    u8 onlyLinked : 1;              /* 1 */
    u8 onlyAlone : 1;
    u8 notChild : 1;
} LoadingStep;

typedef struct { u16 *text[3]; } LoadingTexts;

typedef struct {
    u8 pad0[0x32];
    u16 emblem;                     /* 32 */
    u16 portrait;                   /* 34 */
} OwnPictures;

extern const void *const vtLoading[];
extern OverlayIds gOverlayIds;                           /* the overlays in memory */
extern const LoadingStep loadingSteps[8];
extern const LoadingTexts gLoadingTexts;
extern const char *gPlaceFiles;                          /* the list of files of the place */
extern Overlays gOverlays;
extern s32 gLastTrack;                                  /* the track */
extern s32 gNextScene;                                  /* the place to go to */
extern s32 gNetError;
extern OwnPictures gPictures;
extern u8 gMirroredTracks;                                   /* mirrored */
extern u8 gConnectionLost;                                   /* the connection is lost */
extern u8 gInNetGame;                                   /* against others over the air */
extern u8 gTajRace;                                   /* a cup of races */
extern u8 gIsDownloaded;                                   /* the game was loaded over the air */
extern u8 gOverInternet;                                   /* over the internet */
extern void *gSprites;                                /* the sprites */
extern s32 gLevel;                                  /* the place */
extern s32 gVehicle;                                  /* the vehicle */

BOOL sceneIsRace(s32 place);
BOOL sceneIsTrackThird(s32 place);
BOOL sceneIsTajRace(s32 place);
void gameModeBeginPicture(LoadingScreen *self);
void bgSetInit(Backdrop *self);
void bgSetDestroy(Backdrop *self);
void bgSetLoadNumber(Backdrop *self, s32 file, s32 screen);
void bgSetScroll(Backdrop *self, s32 x, s32 y);
void bgSetClear(Backdrop *self);
void bgSetFlush(Backdrop *self);
void netSessionClose(void);
void netSessionUpdate(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);
BOOL netSessionIsHosting(void);
BOOL netSessionCountOthers(void);
s32 netSessionGetStrength(void);
void netTransferOpen(void);
BOOL netTransferIsBusy(void);
s32 netTransferGetSize(void);
s32 netTransferGetDone(void);
s32 netTransferCountFinished(void);
void netTransferClearFinished(void);
void netTransferSend(void *data, u32 size, s32 kind);
void netTransferSetReceived(s32 kind, void (*received)(void));
void netTransferSetAllocate(s32 kind, void *(*target)(void));
void inetCheckSettings(void);
void assetListDestroy(void *files);
void assetsUnpackLevel(void);
void assetsInitLevel(void);
void assetsOpenLevel(const char *list, void *files);
void assetsReadLevel(void);
fx32 assetsGetLevelProgress(void);
void assetsSetReserve(void *heap);
void assetsFinishLevel(s32 child);
void assetsShare(s32 kind);
void assetsShareReceived(void);
void *assetsGetShareRoom(void);
void assetExtrasForget(void);
void assetExtrasBegin(void *heap);
void assetExtrasAdd(s32 kind, s32 key, s32 file);
void assetExtrasEnd(void *heap);
fx32 fxClamp(fx32 v, fx32 low, fx32 high);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, u16 turn);
void spriteSetFrame(Sprite *self, s32 frame);
void spriteListInit(void *sprites);
void spriteListDestroy(void *sprites);
void spriteListDraw(void *sprites);
void spriteListRemoveAll(void *sprites, s32 all);
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
Sprite *spriteListAddTextAt(void *sprites, u16 *text, s32 flags, s32 x, s32 y, s32 screen);
void objListsInit(s32 a);
void objListsEnd(void);
void objListFinish(void);
void objListFinishSub(void);
void objLoadMain(void);
void objLoadSub(void);
void textSpriteCentreAt(Sprite *text, s32 x, s32 y);
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 a);
void soundLoadLevel(const char *list, s16 *sounds, s32 count, s32 a, s32 b, void *files);
void soundSetHeapEnd(void *heap);
void soundStateLoaded(void);
void *soundStateGetBuffer(void);
void soundStateSave(s32 kind);
void *heapAlloc(u32 size, s32 tag);
void *heapOpen(s32 a, u32 size);
void heapFree(void *p);
void heapClose(void *heap);
void *heapSetCurrent(void *heap);
void *objectNew(u32 size);
void objectFree(void *p);
s32 recordsGetTotalLetter(void *self, s32 track, s32 vehicle, s32 mirror);
s32 recordsGetLapLetter(void *self, s32 track, s32 vehicle, s32 mirror);
BOOL sceneIsWorld(s32 place);
BOOL sceneIsBoss(s32 place);
BOOL sceneIsArena(s32 place);
BOOL sceneIsCoinRace(s32 place);
BOOL sceneIsSilverCoins(s32 place);
BOOL sceneIsMenu(s32 place);
BOOL sceneIsStory(s32 place);
void gameLeaveNet(void);
s32 gameGetFirstScene(void);
void gameSetNextScene(s32 place);
s32 trackOfScene(s32 place);
void gameSceneInit(LoadingScreen *self);
void gameSceneDestroyBase(LoadingScreen *self);
BOOL gameSceneIsFading(LoadingScreen *self);
void gameSceneFade(LoadingScreen *self);
void gameSceneFadeInSub(LoadingScreen *self, s32 a);
void gameSceneFadeOutSub(LoadingScreen *self, s32 a);
void gameSceneFadeInMain(LoadingScreen *self, s32 a);
void gameSceneFadeOutMain(LoadingScreen *self, s32 a);
void sceneMakerDestroy(void *self);
PlaceInfo *sceneGetData(s32 place);
s32 driveKeyMake(s32 racer, s32 level, s32 vehicle);
s32 racerPictureFile(s32 racer);
s32 recordPictureFile(s32 racer);
void racePickCharacters(void);
void *raceFilesInit(void *files);
void *hubFilesDestroy(void *files);
void *cutsceneFilesInit(void *files);
void *bossRaceFilesInit(void *files);
void *menuFilesInit(void *files);
fx32 fxStep(fx32 v, fx32 to, fx32 step);
s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);
BOOL playersAreMany(void);
s32 playersGetLocal(void);

void *loadingGetOverlayInfo(void);
void *loadingGetOverlayImage(void);
void loadingOverlayArrived(void);
void loadingRead(void *self);
void loadingFinish(void *self);

static inline void spritePlace(Sprite *sprite, s32 x, s32 y)
{
    sprite->moveTo(x << 12, y << 12);
}

static inline void setStep(LoadingScreen *self, s32 step)
{
    self->step = step;
    self->entered = FALSE;
    self->progress = 0;
}

/* The weight of the first steps together, those left out that are not done this time. */
static inline s32 weightOf(s32 count)
{
    s32 sum = 0;
    BOOL linked = TRUE;
    if (!gIsDownloaded && !gInNetGame) {
        linked = FALSE;
    }

    for (s32 i = 0; i < count; i++) {
        const LoadingStep *step = &loadingSteps[i];

        if ((!step->onlyLinked || linked) && (!step->notChild || !gIsDownloaded) && (!step->onlyAlone || !linked)) {
            sum += step->weight;
        }
    }
    return sum;
}

/* @implements main:02046C60 ds loadingDelete */
LoadingScreen *loadingDelete(LoadingScreen *self)
{
    void *files;

    *(const void **) self = vtLoading;
    files = self->files;
    if (files != NULL) {
        if (files != NULL) {
            assetListDestroy(files);
            objectFree(files);
        }
    }
    if (gInNetGame || gIsDownloaded) {
        netSessionClose();
    }
    heapFree(self->stack);
    spriteListRemoveAll(self->sprites, 1);
    bgSetClear(&self->top);
    bgSetClear(&self->bottom);
    vramEnd();
    objListsEnd();
    heapSetCurrent(self->assets);
    heapClose(self->heap);
    bgSetDestroy(&self->bottom);
    bgSetDestroy(&self->top);
    spriteListDestroy(self->sprites);
    gameSceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02046D04 ds loadingVBlank */
void loadingVBlank(LoadingScreen *self)
{
    gameModeBeginPicture(self);
    if (OSi_ThreadInfo.current == &self->thread) {
        OS_YieldThread();
    }
}

/* @implements main:02046D20 ds loadingFrame
   One picture, with a piece of the present step. */
void loadingFrame(LoadingScreen *self)
{
    objLoadMain();
    objLoadSub();
    gameSceneFade(self);
    if (playersAreMany()) {
        netSessionUpdate();
        if (gInNetGame && (!netSessionIsHosting() || !netSessionCountOthers())) {
            gConnectionLost = TRUE;
        }
        if (self->signal == NULL && self->showsSignal) {
            if (gOverInternet) {
                self->signal = spriteListAdd(gSprites, 0xD5A, 0xD5D, 0);
            } else {
                self->signal = spriteListAdd(gSprites, 0x832, 0x830, 0);
            }
            self->signal->moveTo(0xF6000, 0xB6000);
        }
        if (self->signal != NULL) {
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());
        }
    } else if (gInNetGame) {
        gConnectionLost = TRUE;
    }

    switch (self->step) {
    case 1: {
        /* the overlays */
        s32 id;

        if (self->entered) {
            break;
        }
        self->waitForOthers = FALSE;
        gOverlays.startFirst = FALSE;
        gOverlays.startSecond = FALSE;
        id = -1;
        if (!gInNetGame && !gIsDownloaded && (gNextScene == 9 || gNextScene == 0xA)) {
            id = OVERLAY_NET;
        } else if (!gOverInternet) {
            if (sceneIsMenu(gNextScene)) {
                id = OVERLAY_MENU_MORE;
            } else {
                id = OVERLAY_NONE;
            }
        }
        if ((id != -1 && id != gOverlayIds.second) || self->firstTime) {
            self->waitForOthers = TRUE;
            if (gOverlayIds.second != OVERLAY_NONE && (!gIsDownloaded || gOverlayIds.second != OVERLAY_NET)) {
                FS_UnloadOverlayImage(&gOverlays.second);
            }
            gOverlayIds.second = id;
            if (!gIsDownloaded) {
                if (id != OVERLAY_NONE && FS_LoadOverlayInfo(&gOverlays.second, 0, id)
                    && FS_LoadOverlayImage(&gOverlays.second)) {
                    gOverlays.startSecond = TRUE;
                }
                if (gOverlayIds.second == OVERLAY_NET) {
                    inetCheckSettings();
                }
            }
        }
        id = -1;
        if (sceneIsRace(gNextScene) || sceneIsTrackThird(gNextScene) || sceneIsArena(gNextScene)
            || sceneIsCoinRace(gNextScene) || sceneIsSilverCoins(gNextScene) || sceneIsTajRace(gNextScene)) {
            id = OVERLAY_RACE;
        } else if (sceneIsWorld(gNextScene)) {
            id = OVERLAY_HUB;
        } else if (sceneIsMenu(gNextScene)) {
            id = OVERLAY_MENU;
        } else if (sceneIsBoss(gNextScene)) {
            id = OVERLAY_BOSS;
        } else if (sceneIsStory(gNextScene)) {
            id = OVERLAY_FOUR;
        }
        if (id != gOverlayIds.first || self->firstTime) {
            if (gOverlayIds.first != -1) {
                FS_UnloadOverlayImage(&gOverlays.first);
            }
            gOverlayIds.first = id;
            if (id != -1) {
                self->waitForOthers = TRUE;
                if (!gIsDownloaded && FS_LoadOverlayInfo(&gOverlays.first, 0, gOverlayIds.first)
                    && FS_LoadOverlayImage(&gOverlays.first)) {
                    gOverlays.startFirst = TRUE;
                }
            }
        }
        if (!gConnectionLost && self->waitForOthers && (gIsDownloaded || gInNetGame)) {
            setStep(self, 2);
        } else {
            setStep(self, 3);
            if (gOverlays.startFirst) {
                gOverlays.startFirst = FALSE;
                FS_StartOverlay(&gOverlays.first);
            }
            if (gOverlays.startSecond) {
                gOverlays.startSecond = FALSE;
                FS_StartOverlay(&gOverlays.second);
            }
        }
        break;
    }
    case 2: {
        /* the overlays go to the machines without a cartridge */
        BOOL done;

        if (!self->entered) {
            gOverlays.receiveSecond = FALSE;
            if (!gConnectionLost) {
                netTransferOpen();
                if (gIsDownloaded) {
                    netTransferSetAllocate(7, loadingGetOverlayInfo);
                    netTransferSetAllocate(8, loadingGetOverlayImage);
                    netTransferSetReceived(7, NULL);
                    netTransferSetReceived(8, loadingOverlayArrived);
                }
                netTransferClearFinished();
            }
            self->entered = TRUE;
        }
        done = FALSE;
        if (gConnectionLost) {
            done = TRUE;
        } else {
            s32 count = netTransferCountFinished();
            s32 all = 4;

            if (gOverlayIds.second == OVERLAY_NONE) {
                all = 2;
            }
            if (netTransferCountFinished() >= 2) {
                gOverlays.receiveSecond = TRUE;
            }
            if (gIsDownloaded) {
                if (count == all) {
                    done = TRUE;
                }
            } else {
                if (!netTransferIsBusy() && count == 0) {
                    netTransferSend(&gOverlays.first, sizeof(FSOverlayInfo), 7);
                }
                if (!netTransferIsBusy() && count == 1) {
                    netTransferSend(gOverlays.first.ram_address, gOverlays.first.ram_size, 8);
                }
                if (!netTransferIsBusy() && all > 2 && count == 2) {
                    netTransferSend(&gOverlays.second, sizeof(FSOverlayInfo), 7);
                }
                if (!netTransferIsBusy() && all > 2 && count == 3) {
                    netTransferSend(gOverlays.second.ram_address, gOverlays.second.ram_size, 8);
                }
                if (!netTransferIsBusy() && count == all) {
                    done = TRUE;
                }
            }
            if (netTransferIsBusy()) {
                self->progress = FX_Div(count, all);
                count = netTransferGetDone();
                self->progress += divideS32(FX_Div(count, netTransferGetSize()), all);
            }
        }
        if (done) {
            if (gOverlays.startFirst) {
                gOverlays.startFirst = FALSE;
                FS_StartOverlay(&gOverlays.first);
            }
            if (gOverlays.startSecond) {
                gOverlays.startSecond = FALSE;
                FS_StartOverlay(&gOverlays.second);
            }
            netSessionClose();
            setStep(self, 3);
        }
        break;
    }
    case 3: {
        /* the pictures that depend on who races where */
        bool ghosts, portraits, emblem, records, cup;

        assetExtrasForget();
        records = FALSE;
        emblem = FALSE;
        portraits = FALSE;
        ghosts = FALSE;
        cup = FALSE;
        if (!gIsDownloaded && !gInNetGame) {
            if (sceneIsRace(gNextScene) || sceneIsTajRace(gNextScene)) {
                if (gTajRace) {
                    cup = TRUE;
                } else {
                    records = TRUE;
                }
                if (!sceneIsTajRace(gNextScene)) {
                    emblem = TRUE;
                }
            } else if (sceneIsCoinRace(gNextScene) || sceneIsArena(gNextScene) || sceneIsTrackThird(gNextScene)) {
                records = TRUE;
                emblem = TRUE;
            }
            if (sceneIsMenu(gNextScene) || sceneIsRace(gNextScene) || sceneIsCoinRace(gNextScene)
                || sceneIsTajRace(gNextScene) || sceneIsArena(gNextScene)) {
                portraits = TRUE;
            } else if (sceneIsSilverCoins(gNextScene) || gNextScene == 0x92) {
                emblem = TRUE;
            }
            if (gNextScene == 0x13) {
                ghosts = TRUE;
            }
            assetExtrasBegin(self->assets);
            if (records) {
                assetExtrasAdd(2, gameProgress.records.numbers[0], 0x10FA);
                assetExtrasAdd(2, gameProgress.records.numbers[1], 0x10FB);
                assetExtrasAdd(2, gameProgress.records.numbers[2], 0x10FC);
                assetExtrasAdd(2, gameProgress.records.numbers[3], 0x10FD);
                assetExtrasAdd(2, gameProgress.records.numbers[4], 0x10FE);
            }
            if (cup) {
                s32 level = trackOfScene(gNextScene);

                assetExtrasAdd(3, driveKeyMake(0, level, gVehicle), 0x1118);
                for (s32 i = 0; i < 5; i++) {
                    s32 key = driveKeyMake(i, level, gVehicle);

                    assetExtrasAdd(4, key, recordPictureFile(i));
                }
            }
            if (portraits) {
                if (gPictures.portrait != NO_KEY) {
                    s32 file = racerPictureFile(playersGetLocal());

                    assetExtrasAdd(1, gPictures.portrait, file);
                }
                for (s32 i = 0; i < 8; i++) {
                    if (i != playersGetLocal() && gameSlots[i] != -1) {
                        s32 file = racerPictureFile(i);

                        assetExtrasAdd(1, gameSlots[i] + 0xFFE0, file);
                    }
                }
            }
            if (ghosts) {
                s32 race = recordsGetTotalLetter(&gameProgress.records, gLastTrack, gVehicle, gMirroredTracks);
                s32 lap = recordsGetLapLetter(&gameProgress.records, gLastTrack, gVehicle, gMirroredTracks);

                if (race != NO_KEY) {
                    assetExtrasAdd(1, race, 0x1223);
                }
                if (lap != NO_KEY) {
                    assetExtrasAdd(1, lap, 0x1224);
                }
            }
            if (emblem && gPictures.emblem != NO_KEY) {
                assetExtrasAdd(6, gPictures.emblem, 0x10FF);
            }
            assetExtrasEnd(self->assets);
        }
        setStep(self, 4);
        break;
    }
    case 4:
        /* the files of the place, on the second thread */
        if (!self->entered) {
            self->place = sceneGetData(gNextScene);
            gPlaceFiles = self->place->files;
            if (gPlaceFiles == NULL) {
                setStep(self, 7);
                break;
            }
            if (sceneIsRace(gNextScene) || sceneIsCoinRace(gNextScene) || sceneIsArena(gNextScene)
                || sceneIsTajRace(gNextScene)) {
                racePickCharacters();
            }
            if (!gIsDownloaded) {
                s16 sounds[6];
                s32 count = 0;

                if (self->place->music != -1) {
                    sounds[count++] = self->place->music;
                }
                if (sceneIsRace(gNextScene)) {
                    PlaceInfo *place = self->place;

                    if (place->raceSounds[0] > 0) {
                        sounds[count++] = place->raceSounds[0];
                    }
                    if (place->raceSounds[1] > 0) {
                        sounds[count++] = place->raceSounds[1];
                    }
                }
                if (sceneIsCoinRace(gNextScene) || sceneIsArena(gNextScene)) {
                    PlaceInfo *place = self->place;

                    if (place->raceSounds[0] > 0) {
                        sounds[count++] = place->raceSounds[0];
                    }
                    if (place->raceSounds[1] > 0) {
                        sounds[count++] = place->raceSounds[1];
                    }
                }
                if (sceneIsSilverCoins(gNextScene)) {
                    PlaceInfo *place = self->place;

                    if (place->bossSounds[0] > 0) {
                        sounds[count++] = place->bossSounds[0];
                    }
                    if (place->bossSounds[1] > 0) {
                        sounds[count++] = place->bossSounds[1];
                    }
                }
                if (sceneIsBoss(gNextScene)) {
                    PlaceInfo *place = self->place;

                    if (place->bossSounds[0] > 0) {
                        sounds[count++] = place->bossSounds[0];
                    }
                    if (place->bossSounds[1] > 0) {
                        sounds[count++] = place->bossSounds[1];
                    }
                }
                if (gNextScene == 0x7E) {
                    sounds[count++] = 0x44;
                }
                self->files = NULL;
                if (sceneIsRace(gNextScene) || sceneIsCoinRace(gNextScene) || sceneIsArena(gNextScene)
                    || sceneIsTajRace(gNextScene)) {
                    void *files = objectNew(0x1C);

                    if (files != NULL) {
                        files = raceFilesInit(files);
                    }
                    self->files = files;
                } else if (sceneIsWorld(gNextScene)) {
                    void *files = objectNew(0x1C);

                    if (files != NULL) {
                        files = hubFilesDestroy(files);
                    }
                    self->files = files;
                } else if (sceneIsStory(gNextScene)) {
                    void *files = objectNew(0x1C);

                    if (files != NULL) {
                        files = cutsceneFilesInit(files);
                    }
                    self->files = files;
                } else if (sceneIsBoss(gNextScene)) {
                    void *files = objectNew(0x1C);

                    if (files != NULL) {
                        files = bossRaceFilesInit(files);
                    }
                    self->files = files;
                } else if (gNextScene == 0x13) {
                    void *files = objectNew(0x1C);

                    if (files != NULL) {
                        files = menuFilesInit(files);
                    }
                    self->files = files;
                }
                FS_ChangeDir("/game");
                soundLoadLevel(gPlaceFiles, sounds, count, 0, 0, self->files);
                assetsInitLevel();
                assetsOpenLevel(gPlaceFiles, self->files);
                OS_CreateThread(&self->thread, loadingRead, self, self->stack + STACK_SIZE, STACK_SIZE,
                                self->mainThread->priority);
                OS_WakeupThreadDirect(&self->thread);
            }
            self->entered = TRUE;
        }
        if (gIsDownloaded) {
            setStep(self, 5);
            break;
        }
        self->progress = assetsGetLevelProgress();
        if (OS_IsThreadTerminated(&self->thread)) {
            if (!gInNetGame || gConnectionLost) {
                setStep(self, 7);
            } else {
                setStep(self, 5);
            }
        }
        break;
    case 5: {
        /* the files go to the machines without a cartridge */
        BOOL done;

        if (!self->entered) {
            if (!gConnectionLost) {
                netTransferOpen();
                if (gIsDownloaded) {
                    netTransferSetAllocate(0, assetsGetShareRoom);
                    netTransferSetAllocate(2, assetsGetShareRoom);
                    netTransferSetReceived(0, assetsShareReceived);
                    netTransferSetReceived(2, assetsShareReceived);
                    netTransferSetAllocate(4, soundStateGetBuffer);
                    netTransferSetAllocate(5, soundStateGetBuffer);
                    netTransferSetReceived(4, soundStateLoaded);
                    netTransferSetReceived(5, soundStateLoaded);
                }
                netTransferClearFinished();
            }
            self->entered = TRUE;
        }
        done = FALSE;
        if (gConnectionLost) {
            done = TRUE;
        } else {
            s32 count, all;

            if (gIsDownloaded || gInNetGame) {
                all = 4;
            } else {
                all = 2;
            }
            count = netTransferCountFinished();
            if (gIsDownloaded) {
                if (count == all) {
                    done = TRUE;
                } else {
                    done = FALSE;
                }
            } else {
                if (!netTransferIsBusy() && count == 0) {
                    soundStateSave(4);
                }
                if (!netTransferIsBusy() && count == 1) {
                    soundStateSave(5);
                } else if (!netTransferIsBusy() && count == 2) {
                    assetsShare(0);
                } else if (!netTransferIsBusy() && count == 3) {
                    assetsShare(2);
                } else if (!netTransferIsBusy() && count == 4) {
                    done = TRUE;
                }
            }
            if (netTransferIsBusy()) {
                self->progress = FX_Div(count, all);
                count = netTransferGetDone();
                self->progress += divideS32(FX_Div(count, netTransferGetSize()), all);
            }
        }
        if (done) {
            setStep(self, 6);
        }
        break;
    }
    case 6:
        /* the files are made ready, on the second thread */
        if (!self->entered) {
            OS_CreateThread(&self->thread, loadingFinish, self, self->stack + STACK_SIZE, STACK_SIZE,
                            self->mainThread->priority);
            OS_WakeupThreadDirect(&self->thread);
            self->entered = TRUE;
        } else if (OS_IsThreadTerminated(&self->thread)) {
            setStep(self, 7);
        } else {
            self->progress = assetsGetLevelProgress();
        }
        break;
    case 7:
        /* the picture fades away */
        if (!self->entered) {
            self->entered = TRUE;
            if (gPlaceFiles != NULL) {
                assetsFinishLevel(gIsDownloaded);
            }
            gameSceneFadeOutMain(self, 0);
            gameSceneFadeOutSub(self, 0);
            if (gConnectionLost && playersAreMany() && !netSessionIsIdle()) {
                netSessionReset();
            }
        } else if (gConnectionLost) {
            if (playersAreMany() && netSessionIsIdle()) {
                netSessionClose();
            }
            if (!playersAreMany() && !gameSceneIsFading(self)) {
                gameLeaveNet();
                gNetError = 4;
                gLevel = gNextScene;
                gameSetNextScene(0xB);
            }
        } else if (!gameSceneIsFading(self)) {
            gameSetNextScene(gNextScene);
        }
        break;
    }

    if (!self->hidden) {
        s32 whole = weightOf(8);
        s32 done = weightOf(self->step);
        fx32 goal, angle, scale;
        s32 x, y;

        self->progress = fxClamp(self->progress, 0, FX_ONE);
        goal = FX_Div(done, whole);
        goal = fxClamp(goal + FX_MulFunc(FX_Div(loadingSteps[self->step].weight, whole), self->progress), 0, FX_ONE);
        if (self->shown < goal) {
            self->shown = fxStep(self->shown, goal, 0x29);
        }
        angle = FX_MulFunc(0x8000, self->shown);
        x = 0x80;
        y = 0xB4;
        scale = 0x1000;
        if (self->small) {
            x = 0x80;
            y = 0xA0;
            scale = 0x800;
        }
        spriteSetSize(self->needle, scale, scale, angle - 0x4000);
        spriteSetSize(self->dial, scale, scale, 0);
        spritePlace(self->dial, x, y);
        spritePlace(self->needle, x, y);
        if (!self->small) {
            self->title->moveTo(0x80000, 0x60000);
        }
        if (!self->small && (gInNetGame || gIsDownloaded)) {
            s32 now = divideS32(self->textFrames, 20);
            s32 next = divideS32(self->textFrames + 1, 20);

            if (self->text == NULL || now != next) {
                LoadingTexts texts;
                u16 *text;

                if (self->text != NULL) {
                    self->text->release();
                }
                texts = gLoadingTexts;
                text = texts.text[remainderS32(next, 3)];
                self->text = spriteListAddTextAt(self->sprites, text, 0x200, 0, 0, 0);
                textSpriteCentreAt(self->text, 0x80, 0xA0);
            }
            self->textFrames++;
        }
    }
    spriteListDraw(self->sprites);
    objListFinish();
    objListFinishSub();
    if (self->step == 4 || self->step == 6) {
        if (!OS_IsThreadTerminated(&self->thread)) {
            OS_YieldThread();
        }
    } else {
        OS_WaitVBlankIntr();
    }
}

/* @implements main:02047CFC ds loadingGetOverlayInfo
   Where the description of an overlay from another machine goes. */
void *loadingGetOverlayInfo(void)
{
    return !gOverlays.receiveSecond ? &gOverlays.first : &gOverlays.second;
}

/* @implements main:02047D18 ds loadingGetOverlayImage
   Where its code goes. */
void *loadingGetOverlayImage(void)
{
    return !gOverlays.receiveSecond ? gOverlays.first.ram_address : gOverlays.second.ram_address;
}

/* @implements main:02047D2C ds loadingOverlayArrived */
void loadingOverlayArrived(void)
{
    if (!gOverlays.receiveSecond) {
        gOverlays.startFirst = TRUE;
    } else if (gOverlayIds.second != OVERLAY_NONE) {
        gOverlays.startSecond = TRUE;
    }
}

/* @implements main:02047D58 ds loadingRead
   The second thread: reads the files, and makes them ready at once when they need not be sent first. */
void loadingRead(void *self)
{
    assetsReadLevel();
    if (!gInNetGame || gConnectionLost) {
        assetsUnpackLevel();
    }
}

/* @implements main:02047D7C ds loadingFinish */
void loadingFinish(void *self)
{
    assetsUnpackLevel();
}

/* @implements main:02047D84 ds loadingDestroy */
LoadingScreen *loadingDestroy(LoadingScreen *self)
{
    void *files;

    *(const void **) self = vtLoading;
    files = self->files;
    if (files != NULL) {
        if (files != NULL) {
            assetListDestroy(files);
            objectFree(files);
        }
    }
    if (gInNetGame || gIsDownloaded) {
        netSessionClose();
    }
    heapFree(self->stack);
    spriteListRemoveAll(self->sprites, 1);
    bgSetClear(&self->top);
    bgSetClear(&self->bottom);
    vramEnd();
    objListsEnd();
    heapSetCurrent(self->assets);
    heapClose(self->heap);
    bgSetDestroy(&self->bottom);
    bgSetDestroy(&self->top);
    spriteListDestroy(self->sprites);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements main:02047E24 ds loadingMakerDestroy */
void *loadingMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* No machine sends files to another. */
static inline BOOL loadingIsAlone(void)
{
    if (gIsDownloaded || gInNetGame) {
        return FALSE;
    }
    return TRUE;
}

/* Between two menus, and on the way back to the same place, nothing is shown. */
static inline BOOL loadingIsHidden(void)
{
    if (gIsDownloaded || gInNetGame) {
        return FALSE;
    }
    s32 first = gameGetFirstScene();
    if (gNextScene == first) {
        return TRUE;
    }
    if (sceneIsMenu(gNextScene)) {
        return TRUE;
    }
    if (gNextScene == 0x90) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02047E30 ds loadingMake
   Makes the loading screen; the table of the one who makes it lies at 02099954. */
LoadingScreen *loadingMake(void *maker)
{
    LoadingScreen *self = (LoadingScreen *) objectNew(sizeof(LoadingScreen));

    if (self != NULL) {
        gameSceneInit(self);
        *(const void **) self = vtLoading;
        spriteListInit(self->sprites);
        bgSetInit(&self->top);
        bgSetInit(&self->bottom);
        gConnectionLost = FALSE;
        gameSceneFadeInMain(self, 0);
        gameSceneFadeInSub(self, 0);
        self->heap = heapOpen(0, 0xF000);
        self->assets = heapSetCurrent(self->heap);
        assetsSetReserve(self->assets);
        soundSetHeapEnd(self->assets);
        self->mainThread = OSi_ThreadInfo.current;
        self->hidden = loadingIsHidden();
        self->small = loadingIsAlone();
        if (gIsDownloaded || gInNetGame) {
            self->hidden = FALSE;
            self->small = FALSE;
        }
        self->showsSignal = FALSE;
        if (!self->hidden && !self->small) {
            self->showsSignal = TRUE;
        }
        REG_POWCNT1 |= 0x8000;
        GX_DispOn();
        GX_SetGraphicsMode(1, 5, 0);
        REG_DISPCNT = (REG_DISPCNT & ~0x1F00) | 0x1100;
        REG_DISPCNT &= ~0xE000;
        REG_DISPCNT_SUB |= 0x10000;
        GXS_SetGraphicsMode(5);
        REG_DISPCNT_SUB = (REG_DISPCNT_SUB & ~0x1F00) | 0x1100;
        REG_DISPCNT_SUB &= ~0xE000;
        REG_POWCNT1 |= 0x8000;
        setStep(self, 1);
        self->stack = (u8 *) heapAlloc(STACK_SIZE, 0x2E);
        vramInit();
        GX_SetBankForLCDC(7);
        vramSetBanks(4, 0x20);
        vramMakeHeap(4, 4);
        vramSetBanks(5, 8);
        vramMakeHeap(5, 4);
        vramSetBanks(2, 0x10);
        vramMakeHeap(2, 5);
        vramSetBanks(3, 0x80);
        vramMakeHeap(3, 5);
        vramSetBanks(7, 0x40);
        vramMakeHeap(7, 9);
        vramSetBanks(8, 0x100);
        vramMakeHeap(8, 9);
        objListsInit(0);
        gSprites = self->sprites;
        if (!self->hidden) {
            self->dial = spriteListAdd(self->sprites, 0x782, 0x784, 1);
            self->needle = spriteListAdd(self->sprites, 0x783, 0x785, 1);
            if (!self->small) {
                self->title = spriteListAdd(self->sprites, 0x384, 0x383, 0);
                bgSetLoadNumber(&self->top, 0x58, 0);
                bgSetScroll(&self->top, 0, 0);
                bgSetFlush(&self->top);
                bgSetLoadNumber(&self->bottom, 0x58, 1);
                bgSetScroll(&self->bottom, 0, 0);
                bgSetFlush(&self->bottom);
            }
        }
        self->firstTime = FALSE;
        if (gIsDownloaded || gInNetGame) {
            if (!gOverlays.sent) {
                self->firstTime = TRUE;
                gOverlays.sent = TRUE;
            }
        } else {
            gOverlays.sent = FALSE;
        }
    }
    return self;
}

/* @implements main:02048144 ds bossRaceMakerDestroy */
void *bossRaceMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

}
