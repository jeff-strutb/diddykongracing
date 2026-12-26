/* game.cpp: the game as a whole: its first moments, the loop that runs one scene after the other, what is kept between
   them, the choices for the next race, new records, sleep, and the messages when a card is pulled out. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"
#include "gamescene.h"

#define NO_TIME ((u32) -1)
#define RESET_KEYS (PAD_BUTTON_L | PAD_BUTTON_R | PAD_BUTTON_START | PAD_BUTTON_SELECT)
#define SEEN_FIRST_PLACE 0x200                           /* in the flags of each adventure */
#define ALL_FOUR_WORLDS 0x1540

#define reg_IRQ_CHECK (*(u32 *) ((u32) gListSending + 0x3FF8))  /* the interrupts that came, for those that wait */

/* the menu of the pause, as far as sleep asks for it */
struct PauseMenu {
    virtual void v00();
    u8 pad04[0x14];
    void (PauseMenu::*state)();                         /* 18 */

    void pauseMenuStayOff();
};
typedef void (PauseMenu::*PauseMenuState)();

typedef struct { u8 pad00[0x20]; Vec pos; } Racer;
typedef struct { u8 pad00[0x10]; Vec pos; } Camera;
typedef struct { Camera *camera; } Cameras;
typedef struct { u8 pad00[0xA]; u16 held; } Keys;
typedef struct { u8 pad00[0x14]; u32 file; } KeysHead;

/* who set a new record in the last race, and with a lap, and in which lap; -1 nobody */
extern s32 gameData, newRecordLapBy, newRecordLap;
extern const char *gPlaceFiles;                     /* the list of files of the place, to be thrown away with the scene */
extern PauseMenuState gameMenuIsOff;                /* the state in which the pause menu cannot be opened */
const char *gPlaceFiles = NULL;
s32 newRecordLap = -1;
s32 newRecordLapBy = NOBODY;
s32 gameData = NOBODY;
PauseMenuState gameMenuIsOff = &PauseMenu::pauseMenuStayOff;
extern u8 overlayBootId[];                                 /* the number of the menus' overlay, which the linker gives */

static inline PauseMenuState pauseMenuState(PauseMenu *menu) {
    return menu->state;
}

extern u8 gListSending[];                                 /* the fast memory */
extern u8 gMirroredTracks;                                   /* the tracks are mirrored */
extern u8 gHostsDownload, gHostsGame, gChooseTrackAgain, gSharing, gInNetGame, gTrophyRace, gTajRace, gChooseRacerAgain;
extern u8 gIsDownloaded, gOverInternet, gHasStrangers;
extern s32 gFrame;                                  /* the frame counter */
extern Cameras *gCameras;
extern s32 gTime;
extern void *gSprites;                                /* the texts on the screen */
extern void *gObjects;                                /* the maker of objects */
extern void *gScreenObjects;                                /* the objects */
extern void *gNet;                                /* the wireless game */
extern void *gAreas;
extern GameScene *gScene;
extern s32 gLevel;                                  /* the scene's number */
extern s32 gVehicle;                                  /* the vehicle */
extern void *gCourseBar;
extern void *gColliders;
extern void *gNodes;
extern void *gGround;
extern void *gCoursePath;
extern Random16 gRandom16;
extern Random gRandom;
extern Racer *gRacers[RACERS];
extern Keys gPad;

void vecZero(Vec *v);
void gameVBlank(void);
void gameHBlank(void);
void saveChipReset(void);
void animSystemInit(void);
Racer *cameraControlGetOwner(Cameras *self);
s32 netSessionGetKind(void);                                /* the state of the wireless game */
void netSessionUpdate(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);
void netSessionGetName(s32 player, u16 *name);
BOOL netSessionIsConnected(s32 player);                         /* is there such a player? */
void inetCheckSettings(void);
void inetMakeUser(void);
void *netMessagesInit(void *self);
void netMessagesDestroy(void *self);
void netMessagesReceive(void *self);
void netMessagesSend(void *self);
void assetsStartFiles(void);
void assetsLoadAlways(void);
void assetsFreeLevel(void);
void errorPrint(const char *text, s32 x, s32 y, s32 colour);
void errorClear(s32 screen);
void errorOpenScreen(void);
void objectsClearKeys(void *self);
PauseMenu *objectListFindKind(void *objects, s32 kind);
void hitMeshesClear(void);
void spriteListUpdate(void *self);
void textCopy(const u16 *from, u16 *to);
u16 *textGet(s32 text, s32 a);
u16 letterUpper(u16 letter);                          /* as a capital */
void texturesInit(void);
void vramInit(void);
void vramWipe(void);
void padRead(Keys *self);
void padUserListEmpty(void *self);
void drawBudgetReset(void);
void sceneResetHardware(void);
void rumbleInit(void);
void rumbleSwitchOn(void);                               /* the rumble on, */
void rumbleSwitchOff(void);                               /* off, */
BOOL rumbleIsOn(void);                               /* is it on? */
void soundInit(void);
void soundRunDriver(void);
void soundFreeLevel(void);
u8 soundGetVolumeOfStep(s32 step);
void musicSetVolume(s32 volume, s32 frames);
void soundSetEffectsVolume(fx32 volume, s32 frames);
void soundFreeSamples(void);
void stackInit(s32 size, u8 a);
void stackEnd(void);
void heapPurge(s32 a);
void heapKeep(void *p);
void heapLetGo(void *p);
void *objectNew(u32 size);
void objectFree(void *p);
s32 trackOfScene(s32 scene);
GameScene *sceneMake(s32 scene);
void saveDoLater(void);
BOOL saveStep(s32 *percent);
BOOL saveIsBusy(void);
void saveGame(void);
void saveGameLater(void);
void gameFindRegion(void);
void savingSignReset(SavingSign *self);
void playTimeKeep(PlayTime *self);
void playTimeStopAll(PlayTime *self);
Tuning *tuningInit(Tuning *self);
void tuningClear(Tuning *self);
void pauseMenuOpen(PauseMenu *self);
void downloadChildStart(void);
void savesOpen(void);
BOOL playersAreMany(void);
s32 playersGetLocal(void);

s32 characterGetName(s32 character);
BOOL sceneIsNetMenu(s32 scene);
void recordsSetTotal(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player);
s32 recordsGetTotal(Records *self, s32 track, s32 vehicle, s32 way);
void recordsSetLap(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player);
s32 recordsGetLap(Records *self, s32 track, s32 vehicle, s32 way);
void freezeUpdate(void);
void progressInit(GameProgress *self);
void progressClear(GameProgress *self);
BOOL progressHas(GameProgress *self, u32 flags);
void progressSetInAdventure(GameProgress *self, u16 flags);
BOOL progressHasInAdventure(GameProgress *self, u16 flags);
BOOL progressHasAnyPlace(GameProgress *self, s32 kind, s32 place);
u8 progressIsComplete(GameProgress *self);
s32 progressGetDetour(GameProgress *self, s32 scene);

void gameClearPoints(void);
void gameClearWins(void);
void gameSwapCharacter(s32 character);
void gameTakeCharacters(void);
void gameChangeScene(void);
void gameFindLanguage(void);
void gameWarnCardOut(void);
void gameAskReset(void);
void gameBeforeSleep(void *arg);
void gameAfterSleep(void *arg);
BOOL gameOnCardOut(void);
void gameOnVCount(void);
void gameOnCard(void);

/* 0 to max-1, as the library has it: the product of two unsigned 64-bit values. Exact for a limit that is a variable */
static inline u32 randomTo(Random *r, u32 max) {
    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0)
        return (u32) (r->x >> 32);
    return (u32) ((r->x >> 32) * max >> 32);
}

/* a player's tuning for a vehicle: the one sent when many play, else the one of the options */
static inline const Tuning *gameGetTuning(s32 vehicle, s32 player) {
    return playersAreMany() ? &gameState.sent[vehicle][player] : &gameState.options.tuning[vehicle][player];
}

static inline BOOL bootIsChild(void) {
    return HW_BOOT_TYPE == 2 ? TRUE : FALSE;
}

/* @implements main:0203E824 ds gameInitOptions
   as they are before anything is saved: volumes in the middle, the name of the machine's owner */
void gameInitOptions(void) {
    OSOwnerInfo owner;
    s32 i;

    gameState.options.music = soundGetVolumeOfStep(4);
    gameState.options.effects = soundGetVolumeOfStep(4);
    gameState.options.unread = 0;
    gameState.options.rumble = TRUE;
    gameState.options.initial = 0xFFFF;
    gameState.options.billboard = 0xFFFF;
    OS_GetOwnerInfo(&owner);
    for (i = 0; i < owner.nickNameLength; i++)
        gameOptions.name[i] = letterUpper(owner.nickName[i]);
    gameState.options.name[owner.nickNameLength] = 0;
    for (i = 0; i < RACERS; i++) {
        tuningClear(&gameState.options.tuning[0][i]);
        tuningClear(&gameState.options.tuning[1][i]);
        tuningClear(&gameState.options.tuning[2][i]);
    }
    gameState.options.unreadOne = 1;
    gameState.options.unreadZero1 = 0;
    gameState.options.unreadZero2 = 0;
    gameState.options.unreadZero3 = 0;
}

/* @implements main:0203E8D8 ds gameFindLanguage
   from the region of the card and the language of the machine */
void gameFindLanguage(void) {
    OSOwnerInfo owner;

    if (gameState.languageKnown)
        return;
    OS_GetOwnerInfo(&owner);
    gameFindRegion();
    if (gameState.region == 3) {
        gameState.language = 5;
    } else if (gameState.region == 1) {
        gameState.language = 0;
    } else if (gameState.region == 2) {
        if (owner.language == 2)
            gameState.language = 1;
        else if (owner.language == 3)
            gameState.language = 2;
        else if (owner.language == 4)
            gameState.language = 3;
        else if (owner.language == 5)
            gameState.language = 4;
        else
            gameState.language = 0;
    }
    gameState.languageKnown = TRUE;
}

/* @implements main:0203E948 ds gameInit */
void gameInit(void) {
    OSOwnerInfo owner;

    OS_GetOwnerInfo(&owner);
    gameFindLanguage();
    gameClearPoints();
    progressInit(&gameProgress);
    gTajRace = 0;
    gTrophyRace = 0;
    gVehicle = 0;
    gameState.slot = -1;
}

/* @implements main:0203E98C ds gameLeaveNet
   forgets a game of many players and what they sent */
void gameLeaveNet(void) {
    gInNetGame = 0;
    gIsDownloaded = 0;
    gHostsGame = 0;
    gHostsDownload = 0;
    gChooseTrackAgain = 0;
    gChooseRacerAgain = 0;
    gHasStrangers = 0;
    gTrophyRace = 0;
    gameClearPoints();
    gameClearWins();
    for (s32 i = 0; i < RACERS; i++) {
        Tuning car, hover, plane;
        Tuning *sentCar = &gameState.sent[0][i];
        Tuning *sentHover = &gameState.sent[1][i];
        Tuning *sentPlane = &gameState.sent[2][i];
        tuningInit(&car);
        *sentCar = car;
        tuningInit(&hover);
        *sentHover = hover;
        tuningInit(&plane);
        *sentPlane = plane;
        gameSlots[i] = -1;
    }
}

/* @implements main:0203EA74 ds gameClearPoints */
void gameClearPoints(void) {
    for (s32 i = 0; i < RACERS; i++)
        gameGetPoints[i] = 0;
}

/* @implements main:0203EA88 ds gameClearWins */
void gameClearWins(void) {
    for (s32 i = 0; i < RACERS; i++)
        gameGetWins[i] = 0;
}

/* @implements main:0203EA9C ds gameClearModes
   neither mirrored nor harder */
void gameClearModes(void) {
    gameState.coinRace = 0;
    gMirroredTracks = 0;
    gTajRace = 0;
    gTrophyRace = 0;
}

/* @implements main:0203EAC0 ds gameInitChoices */
void gameInitChoices(void) {
    gameState.racers = RACERS;
    gameTakeCharacters();
    for (s32 i = 0; i < RACERS; i++)
        gameChoices[i].buttons = 3;
}

/* @implements main:0203EAE8 ds gameTakeTuning
   a racer's tuning for a vehicle, its own or the one sent */
void gameTakeTuning(s32 vehicle, s32 player) {
    if (vehicle == 0)
        gameState.choices[player].tuning = *gameGetTuning(0, player);
    else if (vehicle == 1)
        gameState.choices[player].tuning = *gameGetTuning(1, player);
    else
        gameState.choices[player].tuning = *gameGetTuning(2, player);
}

/* @implements main:0203EBD0 ds gameDrawCharacters
   the other seven racers are given characters by chance, each only once */
void gameDrawCharacters(void) {
    u8 taken[RACERS];

    if (gameState.choices[0].character == 0)
        gameState.choices[0].character = 3;
    for (s32 i = 0; i < RACERS; i++)
        taken[i] = FALSE;
    taken[gameState.choices[0].character - 1] = TRUE;
    for (s32 i = 1; i < RACERS; i++) {
        u32 skip = randomTo(&gRandom, RACERS - i);
        s32 c;
        for (c = 0; c < RACERS; c++) {
            if (!taken[c]) {
                if (skip == 0)
                    break;
                skip--;
            }
        }
        gameChoices[i].character = c + 1;
        taken[c] = TRUE;
    }
}

/* @implements main:0203EC64 ds gameTakeCharacters
   from the options; the second adventure has the player's own */
void gameTakeCharacters(void) {
    for (s32 i = 0; i < RACERS; i++)
        gameChoices[i].character = gameOptions.characters[i];
    if (gameState.kind == 2)
        gameSwapCharacter(gameState.options.character);
}

/* @implements main:0203EC9C ds gameKeepCharacters */
void gameKeepCharacters(void) {
    for (s32 i = 0; i < RACERS; i++)
        gameOptions.characters[i] = gameChoices[i].character;
}

#pragma opt_common_subs off

/* @implements main:0203ECBC ds gameSwapCharacter
   gives the player a character; a racer that had it takes the player's old one, or the first that is free if that
   was not one of the first eight */
void gameSwapCharacter(s32 character) {
    s32 old = gameState.choices[0].character;
    BOOL found = FALSE;
    s32 i;

    for (i = 0; i < RACERS; i++) {
        if (character == gameChoices[i].character) {
            found = TRUE;
            break;
        }
    }
    if (found) {
        if (gameState.choices[0].character <= 8) {
            gameState.choices[i].character = old;
        } else {
            for (s32 c = 1; c <= 8; c++) {
                if (character != c) {
                    BOOL used = FALSE;
                    for (s32 j = 1; j < RACERS; j++) {
                        if (c == gameChoices[j].character) {
                            used = TRUE;
                            break;
                        }
                    }
                    if (!used) {
                        gameState.choices[i].character = c;
                        break;
                    }
                }
            }
        }
    }
    gameState.choices[0].character = character;
}

#pragma opt_common_subs on

/* @implements main:0203ED40 ds gameGetFirstScene
   after a reset it goes on where the reset was asked for */
s32 gameGetFirstScene(void) {
    if (gIsDownloaded)
        return 0xA;
    if (HW_RESET_PARAMETER)
        return 7;
    return 0xCC;
}

/* @implements main:0203ED64 ds gameFindName
   what stands over a racer: the name another player sent, the player's own, the machine's owner, or the character's */
void gameFindName(s32 player) {
    OSOwnerInfo owner;

    if (playersAreMany() && netSessionIsConnected(player)) {
        netSessionGetName(player, gameNames[player]);
        return;
    }
    if (!playersAreMany() && player == playersGetLocal()) {
        if (gameState.slot != -1)
            textCopy(gameState.options.name, gameNames[player]);
        if (gameState.slot == -1 || !gameNames[player][0]) {
            s32 i;
            OS_GetOwnerInfo(&owner);
            for (i = 0; i < owner.nickNameLength; i++)
                gameNames[player][i] = letterUpper(owner.nickName[i]);
            gameNames[player][owner.nickNameLength] = 0;
        }
        return;
    }
    textCopy(textGet(characterGetName(gameState.choices[player].character), 0), gameNames[player]);
}

/* @implements main:0203EE4C ds characterGetPicture
   the picture of its head and that picture's colours */
void characterGetPicture(s32 character, s32 *picture, s32 *palette) {
    switch (character) {
    case 1:
        *picture = 0xE7B;
        *palette = 0x7FC;
        break;
    case 2:
        *picture = 0xE78;
        *palette = 0x7F8;
        break;
    case 3:
        *picture = 0xE72;
        *palette = 0x7ED;
        break;
    case 4:
        *picture = 0xE7A;
        *palette = 0x7F7;
        break;
    case 5:
        *picture = 0xE74;
        *palette = 0x7FB;
        break;
    case 6:
        *picture = 0xE79;
        *palette = 0x7FA;
        break;
    case 7:
        *picture = 0xE75;
        *palette = 0x7F6;
        break;
    case 8:
        *picture = 0xE77;
        *palette = 0x7F9;
        break;
    case 9:
        *picture = 0xE76;
        *palette = 0x996;
        break;
    case 10:
        *picture = 0xE73;
        *palette = 0x995;
        break;
    case 11:
        *picture = 0x1344;
        *palette = 0x956;
        break;
    case 12:
        *picture = 0x1345;
        *palette = 0x11BE;
        break;
    default:
        *picture = 0xE72;
        *palette = 0x7ED;
        break;
    }
}

/* @implements main:0203EF58 ds gameKeepRecords
   compares the times of the race with the records; TRUE when there is a new one */
BOOL gameKeepRecords(void) {
    u32 total;
    u32 lap;

    if (gameState.track == -1)
        return FALSE;
    total = recordsGetTotal(&gameProgress.records, gameState.track, gVehicle, gMirroredTracks);
    lap = recordsGetLap(&gameProgress.records, gameState.track, gVehicle, gMirroredTracks);
    gameData = NOBODY;
    newRecordLapBy = NOBODY;
    newRecordLap = -1;
    for (s32 i = 0; i < RACERS; i++) {
        const RaceTimes *times = &gameState.times[i];
        if (times->place != -1 && (i == playersGetLocal() || (playersAreMany() && netSessionIsConnected(i)))) {
            if (times->total < total) {
                total = times->total;
                gameData = i;
            }
            for (s32 j = 0; j < 3; j++) {
                u32 time = times->laps[j];
                if (time < lap && time != NO_TIME) {
                    lap = time;
                    newRecordLapBy = i;
                    newRecordLap = j;
                }
            }
        }
    }
    if (gameData != NOBODY)
        recordsSetTotal(&gameProgress.records, gameState.track, gVehicle, gMirroredTracks, total, gameData);
    if (newRecordLapBy != NOBODY)
        recordsSetLap(&gameProgress.records, gameState.track, gVehicle, gMirroredTracks, lap, newRecordLapBy);
    return gameData != NOBODY || newRecordLapBy != NOBODY;
}

/* @implements main:0203F078 ds gameRun
   starts the machine and the game, then one scene after another; never comes back */
void gameRun(void) {
    OS_DisableIrqMask(0x2001);
    OS_EnableIrq();
    OS_Init();
    OS_InitTick();
    OS_InitAlarm();
    RTC_Init();
    rumbleInit();
    PXI_Init();
    FX_Init();
    GX_Init();
    G3X_Init();
    GX_SetDefaultDMA(3);
    gRandom.x = 0x03F1A78B2F45D307LL;
    gRandom.mul = 0x5D588B656C078965LL;
    gRandom.add = 0x269EC3;
    gRandom16.x = 0x3F1A78B2;
    gRandom16.mul = 0x5D588B65;
    gRandom16.add = 0x269EC3;
    IC_Enable();
    DC_Enable();
    OS_EnableITCM();
    OS_EnableDTCM();
    vramInit();
    soundInit();
    OS_SetIrqFunction(1, gameVBlank);
    OS_SetIrqFunction(2, gameHBlank);
    OS_SetIrqFunction(0x2000, gameOnCard);
    OS_SetIrqFunction(4, gameOnVCount);
    OS_EnableIrqMask(0x2001);
    GX_VBlankIntr(TRUE);
    CTRDG_SetPulledOutCallback(gameOnCardOut);
    gameState.beforeSleep.callback = gameBeforeSleep;
    gameState.beforeSleep.arg = NULL;
    gameState.afterSleep.callback = gameAfterSleep;
    gameState.afterSleep.arg = NULL;
    PM_AppendPreSleepCallback(&gameState.beforeSleep);
    PM_AppendPostSleepCallback(&gameState.afterSleep);
    gameState.resetWanted = FALSE;
    gInNetGame = 0;
    gameState.saveWanted = FALSE;
    gameInitOptions();
    gameInit();
    if (bootIsChild()) {
        downloadChildStart();
    } else {
        assetsStartFiles();
        assetsLoadAlways();
        FS_LoadOverlay(0, (u32) overlayBootId);
        inetCheckSettings();
        inetMakeUser();
        savesOpen();
    }
    musicSetVolume(gameState.options.music, 0);
    soundSetEffectsVolume(FX_MulFunc(gameState.options.effects << 12, 0x20), 0);
    gFrame = 0;
    gTime = 0;
    progressClear(&gameProgress);
    gameInitChoices();
    gameState.coinRace = 0;
    gameState.lastListTrack = 0;
    gameState.lastListKind = 0;
    gameState.frontSheet = 0;
    gameState.slotIcon = 0;
    gameState.raceKind = 0;
    gLevel = 0;
    gameState.nextScene = gameGetFirstScene();
    gameState.lastLevel = gLevel;
    gameState.track = -1;
    gameState.lastTrack = -1;
    gameState.netError = 0;
    while (TRUE) {
        gameChangeScene();
        OS_WaitVBlankIntr();
        do {
            padRead(&gPad);
            if ((gPad.held & RESET_KEYS) == RESET_KEYS)
                gameAskReset();
            if (gameState.resetWanted && !saveIsBusy()) {
                GX_DispOff();
                GXS_DispOff();
                if (netSessionGetKind() != 2 && netSessionGetKind() != 4 && playersAreMany() && !netSessionIsIdle()) {
                    netSessionReset();
                    while (!netSessionIsIdle()) {
                        netSessionUpdate();
                        OS_WaitVBlankIntr();
                    }
                }
                gScene = NULL;
                sceneResetHardware();
                OS_ResetSystem(0);
            }
            freezeUpdate();
            if (gNet)
                netMessagesReceive(gNet);
            gScene->update();
            if (gNet)
                netMessagesSend(gNet);
            gFrame++;
            if (saveIsBusy())
                saveStep(NULL);
            if (PAD_DetectFold()) {
                if (!saveIsBusy()) {
                    if (playersAreMany()) {
                        PM_SetLCDPower(0);
                        if (rumbleIsOn())
                            gameState.rumbleAtFold = TRUE;
                        rumbleSwitchOff();
                    } else {
                        PM_GoSleepMode(0xC, 0, 0);
                    }
                }
            } else if (PM_GetLCDPower() != 1) {
                PM_SetLCDPower(1);
                if (gameState.rumbleAtFold) {
                    rumbleSwitchOn();
                    gameState.rumbleAtFold = FALSE;
                }
            }
        } while (gameState.nextScene == 0);
    }
}

/* @implements main:0203F398 ds gameChangeScene
   saves what is to be saved, ends the scene, throws away everything it made and starts the next. Between two scenes
   stands scene 1, the loading picture. The way to a world may lead to a story first */
void gameChangeScene(void) {
    GameScene *scene;
    void *net;

    playTimeStopAll(&gameState.playTime);
    playTimeKeep(&gameState.playTime);
    if (gLevel != 1 &&
        (gameState.nextScene == 0x79 || gameState.nextScene == 0x7A || gameState.nextScene == 0x7B || gameState.nextScene == 0x7C ||
         gameState.nextScene == 0x7D) &&
        !progressHasInAdventure(&gameProgress, SEEN_FIRST_PLACE) && progressHasAnyPlace(&gameProgress, gameState.kind, 0)) {
        progressSetInAdventure(&gameProgress, SEEN_FIRST_PLACE);
        gameState.nextScene = 0xD0;
        saveGameLater();
    }
    if (gameState.saveWanted) {
        saveGameLater();
        gameState.saveWanted = FALSE;
    }
    saveDoLater();
    if (saveIsBusy()) {
        while (!saveStep(NULL)) {
        }
    }
    scene = gScene;
    OS_DisableIrq();
    gScene = NULL;
    OS_EnableIrq();
    sceneResetHardware();
    if (scene) {
        scene->end();
        if (scene)
            scene->free();
    }
    if (gSprites)
        spriteListUpdate(gSprites);
    if (gObjects)
        objectsClearKeys(gObjects);
    savingSignReset(&gameState.savingSign);
    vramWipe();
    gSprites = NULL;
    gObjects = NULL;
    gScreenObjects = NULL;
    gNodes = NULL;
    gGround = NULL;
    gAreas = NULL;
    gCameras = NULL;
    gCoursePath = NULL;
    gCourseBar = NULL;
    texturesInit();
    drawBudgetReset();
    animSystemInit();
    hitMeshesClear();
    saveChipReset();
    if (gLevel != 1) {
        soundFreeSamples();
        if (gPlaceFiles) {
            soundFreeLevel();
            assetsFreeLevel();
            gPlaceFiles = NULL;
        }
        gameState.lastScene = gLevel;
        gameState.afterLoading = gameState.nextScene;
        gameState.nextScene = 1;
        if (gameState.afterLoading == 0x7E && progressHas(&gameProgress, ALL_FOUR_WORLDS) && !progressHas(&gameProgress, 0x10000))
            gameState.afterLoading = 0xB5;
        {
            s32 instead = progressGetDetour(&gameProgress, gameState.afterLoading);
            if (instead)
                gameState.afterLoading = instead;
        }
    }
    gLevel = gameState.nextScene;
    if (gameState.track != -1)
        gameState.lastTrack = gameState.track;
    gameState.track = trackOfScene(gLevel);
    gameState.nextScene = 0;
    stackEnd();
    net = gNet;
    if (net && gameState.afterLoading == 9) {
        gNet = NULL;
        heapLetGo(net);
        if (net) {
            netMessagesDestroy(net);
            objectFree(net);
        }
    }
    heapPurge(0);
    if (!gNet && sceneIsNetMenu(gameState.afterLoading)) {
        void *made = objectNew(0x4540);
        if (made)
            made = netMessagesInit(made);
        gNet = made;
        heapKeep(made);
    }
    stackInit(0x2000, 0);
    scene = sceneMake(gLevel);
    scene->start();
    OS_DisableIrq();
    gScene = scene;
    OS_EnableIrq();
}

/* @implements main:0203F608 ds gameSetCourse */
void gameSetCourse(void *course) {
    gGround = course;
}

/* @implements main:0203F614 ds gameSetBodies */
void gameSetBodies(void *bodies) {
    gColliders = bodies;
}

/* @implements main:0203F620 ds gameSetNextScene */
void gameSetNextScene(s32 scene) {
    gameState.nextScene = scene;
}

/* @implements main:0203F62C ds gameOnVCount */
void gameOnVCount(void) {
    if (gScene)
        gScene->onVCount();
    reg_IRQ_CHECK |= 4;
}

/* @implements main:0203F658 ds gameOnCard */
void gameOnCard(void) {
    reg_IRQ_CHECK |= 0x2000;
}

/* @implements main:0203F670 ds gameAskReset
   not while a program is being sent, and not in one that was sent */
void gameAskReset(void) {
    u8 busy = gSharing;
    BOOL child = bootIsChild() ? TRUE : FALSE;

    if (gOverInternet || child || busy)
        gameState.resetWanted = FALSE;
    else
        gameState.resetWanted = TRUE;
}

/* @implements main:0203F6BC ds gameOnCardOut */
BOOL gameOnCardOut(void) {
    if (!gameState.cardMessageOff)
        gameWarnCardOut();
    return TRUE;
}

/* @implements main:0203F6D4 ds gameWarnCardOut */
void gameWarnCardOut(void) {
    errorOpenScreen();
    errorClear(0);
    if (gameState.language == 0) {
        errorPrint("The Game Card has been", 15, 75, 0x7FFF);
        errorPrint("removed. Please turn the", 15, 85, 0x7FFF);
        errorPrint("power off and reinsert", 15, 95, 0x7FFF);
        errorPrint("the Game Card firmly.", 15, 105, 0x7FFF);
    }
}

/* @implements main:0203F734 ds gameBeforeSleep
   the music goes silent and the pause menu opens, if it can be opened; no rumble while it sleeps */
void gameBeforeSleep(void *arg) {
    if (gScreenObjects) {
        PauseMenu *menu = objectListFindKind(gScreenObjects, 0xEC);
        if (menu) {
            if (pauseMenuState(menu) != gameMenuIsOff) {
                musicSetVolume(0, 0);
                soundRunDriver();
                pauseMenuOpen(menu);
            }
        }
    }
    gameState.rumbleAtSleep = rumbleIsOn();
    rumbleSwitchOff();
}

/* @implements main:0203F7B4 ds gameAfterSleep */
void gameAfterSleep(void *arg) {
    musicSetVolume(gameState.options.music, 0);
    if (gameState.rumbleAtSleep)
        rumbleSwitchOn();
}

/* @implements main:0203F7D8 ds gameSave
   an adventure in which everything was opened by a cheat is not saved */
void gameSave(void) {
    if (gameState.kind == 2 || (gameState.kind == 0 && !progressIsComplete(&gameProgress)))
        saveGame();
}

/* @implements main:0203F800 ds gameGetEar
   where sounds are heard: the player's racer when the camera follows it, else the camera. FALSE without either */
BOOL gameGetEar(Vec *out) {
    Racer *racer = gRacers[playersGetLocal()];

    if (racer && racer == cameraControlGetOwner(gCameras)) {
        const Vec *pos = &racer->pos;
        out->x = pos->x;
        out->y = pos->y;
        out->z = pos->z;
        return TRUE;
    }
    if (gCameras->camera) {
        Camera *camera = gCameras->camera;
        const Vec *pos = &camera->pos;
        out->x = pos->x;
        out->y = pos->y;
        out->z = pos->z;
        return TRUE;
    }
    vecZero(out);
    return FALSE;
}

/* @implements main:0203F864 ds keysDestroy */
KeysHead *keysDestroy(KeysHead *self) {
    padUserListEmpty(&self->file);
    return self;
}

/* @implements main:0203F874 ds racerChoiceInit */
RacerChoice *racerChoiceInit(RacerChoice *self) {
    tuningInit(&self->tuning);
    return self;
}

}
