/* game.c: the game's own thread. Every frame it hands the last display list over, reads the
 * joypads and runs what is on: the company screens at the start, a menu (with or without a level
 * behind it), a race, or the pages of the crash screen. It also keeps the game state, the buffers
 * the display lists are built in, and the bits that ask for the cartridge's saves.
 */
#include "game.h"
#include "gamestate.h"
#include "sched.h"

#define NONE -1
#define COLOUR_BUFFER_1 0xFF0000FF
#define COLOUR_BUFFER_2 0xFFFF00FF
#define MAX_UPDATE_RATE 6
#define INTRO_FRAMES 8
#define LINE_BYTES 1280
#define FRAME_BYTES_NTSC 0x25800
#define FRAME_BYTES_PAL 0x29400

/* gGameMode */
#define MODE_INTRO -1
#define MODE_RACE 0
#define MODE_MENU 1
#define MODE_LOCKED 4
#define MODE_CRASH 5

/* joypad bits; while a race runs the same word says how it is left */
#define BUTTON_A 0x8000
#define BUTTON_START 0x1000
#define LEAVE_RESTART 0x2000            /* the same level again */
#define LEAVE 0x20
#define LEAVE_TO_TITLE 0x10

/* where a race is left to, besides a level */
#define TO_CHARACTERS 1
#define TO_TROPHY_ROUND 2
#define TO_RANKINGS 3
#define TO_TROPHY_SCENE 4
#define TO_TROPHY_END 5
#define TO_TRACKS 6
#define TO_RESULTS 7
#define TO_CREDITS 8

/* what the menus answer */
#define MENU_NOTHING -1
#define MENU_NO_SCENE -2
#define MENU_LOAD_LEVEL 0x200           /* the low 7 bits are the level */
#define MENU_LEAVE_RACE 0x100           /* the low 7 bits say where to */
#define MENU_TAKE_ENTRY 0x80            /* the low 7 bits are the entry of gLevelReturn */
#define MENU_NUMBER 0x7F

/* gExitKind */
#define EXIT_AGAIN 1
#define EXIT_RANKINGS 2
#define EXIT_SCENE_LAST 3
#define EXIT_SCENE 4

#define LEVEL_FINAL_SCENE 35
#define LEVEL_STAR_SCENE 45
#define CUTSCENE_NONE 100
#define EXIT_FRAMES 40

/* gSaveRequests: what the joypad and save code is to do */
#define SAVE_TIMES_READ 1
#define SAVE_LAPS_READ 2
#define SAVE_GAME_READ 4                /* the slot in bits 8 and 9 */
#define SAVE_ALL_READ 8
#define SAVE_TIMES_WRITE 0x10
#define SAVE_LAPS_WRITE 0x20
#define SAVE_GAME_WRITE 0x40            /* the slot in bits 10 and 11 */
#define SAVE_GAME_ERASE 0x80            /* the slot in bits 10 and 11 */
#define SAVE_OPTIONS_READ 0x100
#define SAVE_OPTIONS_WRITE 0x200

/* the end of a display list for the RDP and for the RSP */
#define gDPFullSync(pkt) gImmp1(pkt, 0xE9, 0)
#define gSPEndDisplayList(pkt) gImmp1(pkt, 0xB8, 0)

/* The object that sends a player to another level, as the level's object map has it */
typedef struct ExitEntry {
    s16 ext_0[4];               /* 0x00  kind and place */
    s8 levels[2];               /* 0x08 */
    s8 entrances[2];            /* 0x0A */
    s8 unreadA[2];              /* 0x0C  copied into LevelReturn, never read there */
    s8 cutscenes[2];            /* 0x0E */
    s8 ext_10[2];               /* 0x10 */
    s8 unreadB[2];              /* 0x12  copied into LevelReturn, never read there */
    s8 levelCutscenes[2];       /* 0x14 */
    s8 unreadC;                 /* 0x16  copied into LevelReturn, never read there */
    s8 entrance;                /* 0x17 */
} ExitEntry;

extern Gfx *gGfxBuffers[2];
extern Gfx *gGfx;
extern Mtx *gMtxBuffers[2];
extern Mtx *gMtx;
extern Vertex *gVertexBuffers[2];
extern Vertex *gVertices;
extern Triangle *gTriangleBuffers[2];
extern Triangle *gTriangles;
extern LevelReturn gLevelReturn;
extern Scheduler gScheduler;
extern u64 gSchedStack[0x400];
extern s32 gFrameIndex;                 /* 0 or 1: the buffers being written */
extern s32 gGameMode;
extern s32 gMenuHasScene;
extern s32 gNextLevel;                  /* the level that runs, or is about to be loaded */
extern s32 gLoadRequest;
extern s32 gLeaveRequest;               /* 1: by an exit, 2: to where it came from */
extern s32 gNextPlayers;                /* less one */
extern s32 gNextEntrance;
extern s32 gNextCutscene;
extern s32 gBuffersFor;                 /* the players the buffers were made for, less one */
extern GameState *gGameState;
extern s8 gMenuKeepsScene;
extern s8 gPaused;
extern s8 gAfterRace;
extern s32 gNextVehicle;
extern s32 gLoadedVehicle;
extern s32 gIntroCount;
extern s8 gExitKind;
extern s8 gExitLevel;
extern s8 gExitMark;
extern s32 gGfxCount;
extern s32 gMtxCount;
extern s32 gTriangleCount;
extern s32 gVertexCount;
extern SchedClient gResetClient;
extern OSMesg gResetMessage[1];
extern OSMesgQueue gResetQueue;
extern s32 gResetPressed;
extern s8 gStartAlwaysDown;
extern s32 gSaveRequests;
extern s32 gFrameAnswer;                /* how the last display list ended: 8, the RDP hung */
extern s32 gJoypadError;
extern s8 gFrameDone;
extern s8 gSceneTimer;
extern s16 gExitTimer;
extern s8 gPauseDelay;
extern s8 gFinalScenePlays;
extern s8 gSlowDown;
extern s32 gGfxCounts[4];               /* by the players */
extern s32 gVertexCounts[4];
extern s32 gMtxCounts[4];
extern s32 gTriangleCounts[4];
extern s8 gSkipFrames;                  /* the picture on the screen stays for so many frames */
extern u8 gFadeLevelFreed[8];                /* fades */
extern u8 gFadeToScene[8];
extern u8 gFadeExit[8];
extern u8 gFadeExitSlow[8];
extern s32 gPakListWanted;
extern u8 *gVideoDrawBuffer;                  /* the picture that is drawn */
extern u8 *gVideoShowBuffer;                  /* the picture that is shown */
extern u8 *gVideoShowDepth;                  /* the depth buffer */

void musicInit(Scheduler *sched);
void musicUnlock(void);
void musicUpdate(u8 ticks);
void soundCancelDelayed(void);
void audioManagerStop(void);
void soundSetGroupVolume(s32 channel, s32 volume);
void audioLinesInit(void);
void objectsInit(void);
void sharedTurnPass(void);
void objectsFlushFreed(void);
void objectsTick(s32 updateRate);
s32 raceCountdown(void);
void nodesInit(void);
void *assetGet(s32 table);
s32 actorsGetSignals(void);
void challengeEnd(s32 kind);
s32 bossRaceGet(void);
void trackDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Triangle **triangles, s32 updateRate);
void trackSetBatchFlags(s32 on);
void ghostRecordInit(void);
void modelsInit(void);
void bootCheckStack(void);
void cameraInit(void);
s32 cameraGetLayout(void);
s8 cameraInCutscene(void);
void cameraEndCutscene(void);
void screensUpdate(void);
s32 joypadInit(void);
s32 joypadRead(s32 saves, s32 updateRate);
void joypadSwapFirst(void);
u16 joypadHeld(s32 player);
u16 joypadNew(s32 player);
void levelListInit(void);
s32 levelGetVehicle(s32 level);
void levelGetCounts(s32 *levels, s32 *worlds);
void levelLoad(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene);
void levelFree(void);
void levelPush(s32 level, s32 entrance, s32 vehicle, s32 cutscene);
void levelPop(s32 *level, s32 *entrance, s32 *vehicle, s32 *cutscene);
void levelStackClear(void);
s16 levelStackDepth(void);
s8 levelBossReplay(void);
void memCopy16(void *from, void *to, void *end);
void memInit(void);
void *memAllocSafe(s32 size, u32 colour);
void *memAllocAt(s32 size, void *address, u32 colour);
void memSetFreeDelay(s32 delay);
void memFree(void *data);
void memTickFrees(void);
void rumbleEnable(s32 on);
void rumbleStopAll(void);
void pakInit(void);
void romInit(void);
void viewDrawBars(Gfx **dlist);
void viewDrawWideBars(Gfx **dlist);
s32 rcpStart(Gfx *start, Gfx *end, s32 a);
s32 rcpWait(void);
void backgroundClear(Gfx **dlist, Mtx **mtx, s32 a);
void rcpStartDrawing(Gfx **dlist);
void rcpResetState(Gfx **dlist);
void rcpInit(Scheduler *sched);
void schedCreate(Scheduler *sched, void *stack, OSPri priority, u8 mode, u8 retraces);
void schedAddClient(Scheduler *sched, SchedClient *client, OSMesgQueue *queue, u8 kind);
void schedSetSegment(Gfx **dlist, s32 segment, u32 address);
void videoInit(s32 mode, Scheduler *sched);
s32 videoShowFrame(s32 answer);
void texturesInit(void);
void menuInit(void);
void menuSkipTitleFade(void);
void menuOpen(s32 menu);
s32 menuUpdate(Gfx **dlist, Mtx **mtx, Vertex **vertices, Triangle **triangles, s32 updateRate);
void menuDrawBlinkingText(Gfx **dlist, s32 updateRate);
void gameSetKind(s32 kind, s32 *entry);
void pauseMenuInit(void);
s32 pauseMenuLoop(Gfx **dlist, s32 updateRate);
void pauseMenuCancel(void);
s32 postRaceLoop(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate);
void trophyRaceStart(void);
void menuControllersReset(void);
s32 menuSaveSlot(void);
s32 menuNextLevel(void);
s32 menuControllerOf(s32 player);
s32 menuVehicleOf(s32 player);
s32 menuIsTracksMode(void);
s32 menuPlayerCount(void);
s32 menuRacingPlayerCount(void);
s32 menuIsTwoPlayerAdventure(void);
s32 menuCodeBit0(void);
s32 menuCodeBit1(void);
void hudInit(s32 layout);
void hudFree(void);
void hudDrawAll(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate);
void weatherInit(void);
void particlesFree(void);
void emittersInit(void);
void particlesInit(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);
void printInit(void);
int printText(const char *format, ...);
void printDraw(Gfx **dlist);
s32 crashLoad(void);
void crashTurnPage(s32 updateRate);
void crashPrint(void);
s32 transitionBegin(void *fade);
s32 transitionUpdate(s32 updateRate);
void transitionDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void textboxInit(void);
void textboxFree(void);
void textboxCancelDelayed(void);
s32 textboxState(void);
void textboxUpdate(s32 updateRate);
void fontInit(void);
void textWindowClear(s32 window);
void textWindowHide(s32 window);
void textWindowsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void inflateInit(void);
void menuSceneThreadStart(void);
void menuSceneThreadStop(void);
s32 sceneLoadPending(void);
void osDpSetStatus(u32 data);
void osSetTime(u64 time);

void gameInit(void);
void gameFrame(void);
void gameLoadLevel(s32 level, s32 players, s32 entrance, s32 vehicle);
void gameFreeLevel(void);
void raceUpdate(s32 updateRate);
void raceTakeReturn(s32 a);
void gameOpenMenu(s32 menu, s32 level, s32 cutscene);
void menuLoadScene(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene);
void menuFreeScene(void);
void menuDrawScene(s32 updateRate);
void menuFrame(s32 updateRate);
void gameStateInit(void);
void gameStateLoadTimes(GameState *state, s32 which);
void gameStateClear(GameState *state);
s32 gameResetPressed(void);
void saveRequestGameWrite(s32 slot);
void buffersMake(s32 players);
s32 dmemIsEmpty(void);
void buffersInit(void);
void racersSwap(void);
void frameKeepPicture(void);
void introUpdate(void);
s32 gameNoJoypads(void);
s32 imemIsCic6103(void);

/* @implements 0x8006C330 us gameThread
   WHAT IT DOES: the game's thread: sets everything up, then one frame after the other
   HOW: when the reset button was pressed it stops the sound, the joypads and the RSP and waits
   WAITS: for the frames
   entry: the thread's argument (not used); exit: never (unreached) */
void gameThread(void *arg) {
    gameInit();
    gSaveRequests = joypadRead(gSaveRequests, 0);
    gIntroCount = 0;
    gGameMode = MODE_INTRO;
    while (TRUE) {
        if (gameResetPressed()) {
            rumbleStopAll();
            audioManagerStop();
            menuSceneThreadStop();
            __osSpSetStatus(0xAAAA82);
            osDpSetStatus(470);
            while (TRUE) {}
        }
        gameFrame();
        bootCheckStack();
    }
}

/* @implements 0x8006C3E0 us gameInit
   WHAT IT DOES: starts every part of the game
   HOW: also looks at what the boot code left in the RSP's memory: the wrong words there make the
   start button always pressed, or slow every frame down
   WAITS: for the cartridge
   entry: nothing; exit: all of it */
void gameInit(void) {
    s32 mode;

    memInit();
    inflateInit();
    gStartAlwaysDown = TRUE;
    if (imemIsCic6103()) {
        gStartAlwaysDown = FALSE;
    }
    gMenuKeepsScene = FALSE;
    gNextVehicle = 0;
    if (osTvType == OS_TV_PAL) {
        mode = 14;
    } else if (osTvType == OS_TV_NTSC) {
        mode = 0;
    } else if (osTvType == OS_TV_MPAL) {
        mode = 28;
    }
    schedCreate(&gScheduler, &gSchedStack[0x400], 13, mode, 1);
    gSlowDown = FALSE;
    if (!dmemIsEmpty()) {
        gSlowDown = TRUE;
    }
    videoInit(1, &gScheduler);
    romInit();
    rcpInit(&gScheduler);
    musicInit(&gScheduler);
    audioLinesInit();
    gJoypadError = joypadInit();
    texturesInit();
    modelsInit();
    objectsInit();
    printInit();
    ghostRecordInit();
    emittersInit();
    weatherInit();
    gameStateInit();
    buffersInit();
    fontInit();
    pakInit();
    menuInit();
    menuSceneThreadStart();
    osCreateMesgQueue(&gResetQueue, gResetMessage, 1);
    schedAddClient(&gScheduler, &gResetClient, &gResetQueue, 3);
    gResetPressed = FALSE;
    gNextEntrance = 0;
    gNextCutscene = 0;
    gFrameIndex = 0;
    gGfx = gGfxBuffers[gFrameIndex];
    gDPFullSync(gGfx++);
    gSPEndDisplayList(gGfx++);
    osSetTime(0);
}

/* @implements 0x8006C60C us gameFrame
   WHAT IT DOES: one frame: sends the last display list off and builds the next
   HOW: runs the intro, the menu, the race or the crash screen by gGameMode, then the sound, the text
   and the fades, waits for the list that was sent, and shows its picture
   WAITS: for the RDP and the retrace
   entry: nothing; exit: gUpdateRate: how many sixtieths it took, 6 at most */
void gameFrame(void) {
    static s32 gUpdateRate = 12; /* at 0x800DD404 */
    s32 i;
    s32 size;

    osSetTime(0);
    if (gFrameAnswer == 8) {
        gGfx = gGfxBuffers[gFrameIndex];
        schedSetSegment(&gGfx, 0, 0);
        schedSetSegment(&gGfx, 1, (u32) gVideoDrawBuffer);
        schedSetSegment(&gGfx, 2, (u32) gVideoShowDepth);
        schedSetSegment(&gGfx, 4, (u32) (gVideoDrawBuffer - LINE_BYTES));
    }
    if (gSkipFrames == 0) {
        rcpStart(gGfxBuffers[gFrameIndex], gGfx, 0);
        gFrameIndex++;
        gFrameIndex &= 1;
    }
    if (gSkipFrames) {
        gSkipFrames--;
    }
    gGfx = gGfxBuffers[gFrameIndex];
    gMtx = gMtxBuffers[gFrameIndex];
    gVertices = gVertexBuffers[gFrameIndex];
    gTriangles = gTriangleBuffers[gFrameIndex];
    schedSetSegment(&gGfx, 0, 0);
    schedSetSegment(&gGfx, 1, (u32) gVideoShowBuffer);
    schedSetSegment(&gGfx, 2, (u32) gVideoShowDepth);
    schedSetSegment(&gGfx, 4, (u32) (gVideoShowBuffer - LINE_BYTES));
    rcpResetState(&gGfx);
    rcpStartDrawing(&gGfx);
    backgroundClear(&gGfx, &gMtx, 1);
    gSaveRequests = joypadRead(gSaveRequests, gUpdateRate);
    if (crashLoad()) {
        crashPrint();
        gGameMode = MODE_CRASH;
    }
    if (gSlowDown) {
        i = 0;
        while (i < 10000000) {
            i++;
        }
        if (i > 20000000) {
            printText("BBB\n");
        }
    }
    switch (gGameMode) {
        case MODE_INTRO:
            introUpdate();
            break;
        case MODE_MENU:
            menuFrame(gUpdateRate);
            break;
        case MODE_RACE:
            raceUpdate(gUpdateRate);
            break;
        case MODE_CRASH:
            crashTurnPage(gUpdateRate);
            break;
    }
    musicUpdate(gUpdateRate);
    printDraw(&gGfx);
    textWindowsDraw(&gGfx, &gMtx, &gVertices);
    textWindowHide(4);
    textWindowClear(4);
    if (transitionUpdate(gUpdateRate)) {
        transitionDraw(&gGfx, &gMtx, &gVertices);
    }
    if (gIntroCount >= INTRO_FRAMES && gameNoJoypads()) {
        menuDrawBlinkingText(&gGfx, gUpdateRate);
    }
    gDPFullSync(gGfx++);
    gSPEndDisplayList(gGfx++);
    screensUpdate();
    if (gSkipFrames != 1) {
        if (!gFrameDone) {
            gFrameAnswer = rcpWait();
        }
    } else {
        gSkipFrames = 0;
    }
    gFrameDone = FALSE;
    memTickFrees();
    if (!gPaused) {
        cameraEndCutscene();
    }
    if (gSkipFrames == 2) {
        size = FRAME_BYTES_NTSC;
        if (osTvType == OS_TV_PAL) {
            size = FRAME_BYTES_PAL;
        }
        memCopy16(gVideoShowBuffer, gVideoDrawBuffer, gVideoDrawBuffer + size);
    }
    i = videoShowFrame(gFrameAnswer);
    gUpdateRate = i;
    if (i > MAX_UPDATE_RATE) {
        gUpdateRate = MAX_UPDATE_RATE;
    }
}

/* @implements 0x8006CAE4 us gameStartLevel
   WHAT IT DOES: loads the level chosen in the menus
   HOW: -1 takes the one the menus have
   WAITS: for the cartridge
   entry: players, level or -1, vehicle; exit: the level runs */
void gameStartLevel(s32 players, s32 level, s32 vehicle) {
    gNextPlayers = players - 1;
    if (level == NONE) {
        gNextLevel = menuNextLevel();
    } else {
        gNextLevel = level;
    }
    gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, vehicle);
}

/* @implements 0x8006CB58 us gameLoadLevel
   WHAT IT DOES: loads a level to be played
   HOW: with buffers for that many players, the cameras, the text boxes and the particles anew
   WAITS: for the cartridge
   entry: level, players less one, entrance, vehicle; the cutscene is gNextCutscene; exit: it runs */
void gameLoadLevel(s32 level, s32 players, s32 entrance, s32 vehicle) {
    buffersMake(players);
    memSetFreeDelay(0);
    cameraInit();
    textboxInit();
    levelLoad(level, players, entrance, vehicle, gNextCutscene);
    hudInit(cameraGetLayout());
    particlesInit(8, 16, 150, 100, 50, 0);
    nodesInit();
    osSetTime(0);
    memSetFreeDelay(2);
    rumbleEnable(1);
}

/* @implements 0x8006CC14 us gameFreeLevel
   WHAT IT DOES: gives a level back
   HOW: waits first for the picture being drawn, then empties the display list
   WAITS: for the RDP
   entry: nothing; exit: no level, gFrameDone */
void gameFreeLevel(void) {
    memSetFreeDelay(0);
    if (!gFrameDone) {
        if (gSkipFrames != 1) {
            rcpWait();
        }
        gFrameDone = TRUE;
    }
    levelFree();
    transitionBegin(gFadeLevelFreed);
    particlesFree();
    hudFree();
    textboxFree();
    gGfx = gGfxBuffers[gFrameIndex];
    gDPFullSync(gGfx++);
    gSPEndDisplayList(gGfx++);
    memSetFreeDelay(2);
}

/* @implements 0x8006CCF0 us raceUpdate
   WHAT IT DOES: a frame of a level that is played, and what comes after it
   HOW: objects, drawing, then the pause menu, the menu after the race and the text boxes; each can
   ask to leave. Levels put aside by levelPush come first; then another level or a menu is loaded
   WAITS: for the cartridge when it changes levels
   entry: the frame's length; exit: the level drawn, or another one or a menu begun */
void raceUpdate(s32 updateRate) {
    s32 pressed;
    s32 held;
    s32 i;
    s32 next;
    s32 again;

    next = 0;
    held = 0;
    pressed = 0;
    for (i = 0; i < menuRacingPlayerCount(); i++) {
        held |= joypadHeld(i);
        pressed |= joypadNew(i);
    }
    if (gStartAlwaysDown) {
        pressed |= BUTTON_START;
    }
    if (!gPaused) {
        objectsTick(updateRate);
        if ((!cameraInCutscene() || raceCountdown()) && (pressed & BUTTON_START) && !levelStackDepth() && gSceneTimer == 0 && gGameMode == MODE_RACE && !gAfterRace && gExitTimer == 0 && gPauseDelay == 0) {
            pressed = 0;
            gPaused = TRUE;
            pauseMenuInit();
        }
    } else {
        trackSetBatchFlags(1);
    }
    gPauseDelay -= updateRate;
    if (gPauseDelay < 0) {
        gPauseDelay = 0;
    }
    if (gAfterRace) {
        gPaused = FALSE;
    }
    objectsFlushFreed();
    nodesInit();
    trackDraw(&gGfx, &gMtx, &gVertices, &gTriangles, updateRate);
    if (gGameMode == MODE_RACE) {
        held &= ~(LEAVE_RESTART | LEAVE | LEAVE_TO_TITLE);
    }
    if (gAfterRace) {
        i = postRaceLoop(&gGfx, &gMtx, &gVertices, updateRate);
        switch (i) {
            case 2:
                held |= LEAVE_RESTART | LEAVE;
                break;
            case 1:
                gAfterRace = FALSE;
                raceTakeReturn(-1);
                break;
            case 4:
                levelStackClear();
                gSceneTimer = 0;
                held |= LEAVE | LEAVE_TO_TITLE;
                break;
            case 5: held |= LEAVE; next = TO_CHARACTERS; break;
            case 8: held |= LEAVE; next = TO_TROPHY_ROUND; break;
            case 9: held |= LEAVE; next = TO_RANKINGS; break;
            case 10: held |= LEAVE; next = TO_TROPHY_SCENE; break;
            case 11: held |= LEAVE; next = TO_TROPHY_END; break;
            case 12: held |= LEAVE; next = TO_TRACKS; break;
            case 13: held |= LEAVE; next = TO_RESULTS; break;
        }
    }
    textboxUpdate(updateRate);
    i = textboxState();
    if (i) {
        if (i == 2) {
            gPaused = TRUE;
        }
        if (textboxState() != 2) {
            gPaused = FALSE;
            pauseMenuCancel();
        }
    }
    if (gPaused) {
        i = pauseMenuLoop(&gGfx, updateRate);
        switch (i) {
            case 1:
                gPaused = FALSE;
                break;
            case 2:
                soundCancelDelayed();
                textboxCancelDelayed();
                if (bossRaceGet() && menuIsTwoPlayerAdventure()) {
                    racersSwap();
                }
                held |= LEAVE_RESTART | LEAVE;
                break;
            case 3:
                soundCancelDelayed();
                textboxCancelDelayed();
                if (bossRaceGet() && menuIsTwoPlayerAdventure()) {
                    racersSwap();
                }
                held |= LEAVE;
                break;
            case 5:
                next = TO_CHARACTERS;
                textboxCancelDelayed();
                held |= LEAVE;
                break;
            case 12:
                next = TO_TRACKS;
                textboxCancelDelayed();
                held |= LEAVE;
                break;
            case 6:
                gPaused = FALSE;
                break;
            case 7:
                challengeEnd(1);
                gPaused = FALSE;
                break;
            case 4:
                gSceneTimer = 0;
                soundCancelDelayed();
                textboxCancelDelayed();
                levelStackClear();
                held |= LEAVE | LEAVE_TO_TITLE;
                break;
        }
    }
    rcpStartDrawing(&gGfx);
    viewDrawBars(&gGfx);
    hudDrawAll(&gGfx, &gMtx, &gVertices, updateRate);
    viewDrawWideBars(&gGfx);
    if (gFinalScenePlays && actorsGetSignals()) {
        gNextLevel = LEVEL_FINAL_SCENE;
        gLoadRequest = TRUE;
        gNextEntrance = 0;
        gFinalScenePlays = FALSE;
    }
    again = FALSE;
    if (gSceneTimer != 0) {
        gSceneTimer -= updateRate;
        if (gSceneTimer <= 0) {
            gSceneTimer = 0;
            levelPush(0, 0, 0, 0);
            levelPush(43, 0, -1, 10);
            again = TRUE;
        }
    }
    if (gExitTimer > 0) {
        gExitTimer -= updateRate;
        if (gExitTimer <= 0) {
            held = LEAVE;
            again = TRUE;
            switch (gExitKind) {
                case EXIT_AGAIN:
                    held = LEAVE_RESTART | LEAVE;
                    break;
                case EXIT_RANKINGS:
                    next = TO_RANKINGS;
                    trophyRaceStart();
                    gLeaveRequest = 2;
                    break;
                case EXIT_SCENE_LAST:
                    gFinalScenePlays = TRUE;
                    /* fall through */
                case EXIT_SCENE:
                    gLoadRequest = TRUE;
                    gNextLevel = gExitLevel;
                    gNextEntrance = 0;
                    gNextCutscene = 0;
                    held = 0;
                    break;
            }
            gExitKind = 0;
            gExitTimer = 0;
        }
    }
    if (again) {
        if (levelStackDepth()) {
            levelPop(&gNextLevel, &gNextEntrance, &i, &gNextCutscene);
            frameKeepPicture();
            if (gNextLevel < 0) {
                if (gNextLevel == -1 || gNextLevel == -10) {
                    if (gNextLevel == -10 && menuIsTwoPlayerAdventure()) {
                        racersSwap();
                    }
                    held |= LEAVE;
                    gLeaveRequest = 2;
                } else {
                    held = 0;
                    gLeaveRequest = 1;
                    next = TO_CREDITS;
                }
            } else {
                gLeaveRequest = 0;
                gLoadRequest = TRUE;
                held = 0;
            }
        }
    } else {
        again = levelBossReplay();
        if (levelStackDepth() && gExitTimer == 0) {
            i = actorsGetSignals();
            if (i || ((pressed & BUTTON_A) && again)) {
                if (again) {
                    musicUnlock();
                }
                frameKeepPicture();
                levelPop(&gNextLevel, &gNextEntrance, &i, &gNextCutscene);
                if (gNextLevel < 0) {
                    if (gNextLevel == -1 || gNextLevel == -10) {
                        if (gNextLevel == -10 && menuIsTwoPlayerAdventure()) {
                            racersSwap();
                        }
                        held |= LEAVE;
                        gLeaveRequest = 2;
                    } else {
                        held = 0;
                        gLeaveRequest = 1;
                        next = TO_CREDITS;
                    }
                } else {
                    gLoadRequest = TRUE;
                }
            }
        }
    }
    if (((held & LEAVE) && gGameMode == MODE_RACE) || gLeaveRequest) {
        gPaused = FALSE;
        gExitTimer = 0;
        gAfterRace = FALSE;
        gameFreeLevel();
        saveRequestGameWrite(menuSaveSlot());
        if (next) {
            gMenuKeepsScene = FALSE;
            switch (next) {
                case TO_CHARACTERS:
                    gameOpenMenu(15, -1, 1);
                    break;
                case TO_TROPHY_ROUND:
                    gameOpenMenu(17, 34, 0);
                    break;
                case TO_RANKINGS:
                    gameOpenMenu(20, 34, 0);
                    break;
                case TO_TROPHY_SCENE:
                    gameOpenMenu(21, 34, 0);
                    break;
                case TO_TROPHY_END:
                    gameOpenMenu(22, 34, 0);
                    break;
                case TO_TRACKS:
                    i = 0;
                    if (menuCodeBit1()) {
                        i ^= 1;
                    }
                    if (menuCodeBit0()) {
                        i ^= 3;
                    }
                    gameSetKind(1, NULL);
                    gameOpenMenu(3, 22, i);
                    break;
                case TO_RESULTS:
                    gMenuKeepsScene = TRUE;
                    gameOpenMenu(23, -1, 0);
                    gMenuKeepsScene = FALSE;
                    break;
                case TO_CREDITS:
                    gameOpenMenu(25, -1, 0);
                    break;
            }
        } else if (gLeaveRequest == 1) {
            if (gLevelReturn.levels[0] == NONE) {
                gameOpenMenu(8, -1, 0);
            } else {
                gMenuKeepsScene = TRUE;
                gameOpenMenu(5, -1, -1);
            }
        } else if (!(held & LEAVE_TO_TITLE)) {
            if (!(held & LEAVE_RESTART)) {
                gNextLevel = gLevelReturn.level;
                gNextEntrance = gLevelReturn.entrance;
                gNextCutscene = gLevelReturn.cutscenes[gLevelReturn.choice];
                gNextVehicle = levelGetVehicle(gNextLevel);
                if (gNextCutscene < 0) {
                    gNextCutscene = CUTSCENE_NONE;
                }
            }
            gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
        } else {
            saveRequestGameWrite(menuSaveSlot());
            gameOpenMenu(0, -1, 0);
        }
        gLeaveRequest = 0;
    }
    if (gLoadRequest) {
        gAfterRace = FALSE;
        gameFreeLevel();
        gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
        saveRequestGameWrite(menuSaveSlot());
        gLoadRequest = FALSE;
    }
}

/* @implements 0x8006D8A4 us raceStartScene
   WHAT IT DOES: 44 frames from now, leaves the level for the scene of level 43
   HOW: fades out; raceUpdate counts gSceneTimer down
   WAITS: no
   entry: nothing; exit: gSceneTimer, not paused */
void raceStartScene(void) {
    gSceneTimer = 44;
    gPaused = FALSE;
    pauseMenuCancel();
    transitionBegin(gFadeToScene);
}

/* @implements 0x8006D8E0 us raceOpenAfterMenu
   WHAT IT DOES: opens the menu after the race
   HOW: a flag, one more than the number given
   WAITS: no
   entry: the number; exit: gAfterRace */
void raceOpenAfterMenu(s32 kind) {
    gAfterRace = kind + 1;
}

/* @implements 0x8006D8F0 us raceTakeReturn
   WHAT IT DOES: asks for the level the player came from
   HOW: entrance and cutscene from gLevelReturn when they are not negative
   WAITS: no
   entry: a number that is not used; exit: what to load, gLoadRequest */
void raceTakeReturn(s32 a) {
    s32 entry;

    if (gGameMode != MODE_LOCKED) {
        gNextLevel = gLevelReturn.level;
        gNextEntrance = 0;
        gNextCutscene = CUTSCENE_NONE;
        entry = gLevelReturn.choice;
        if (gLevelReturn.entrance >= 0) {
            gNextEntrance = gLevelReturn.entrance;
        }
        if (gLevelReturn.cutscenes[entry] >= 0) {
            gNextCutscene = gLevelReturn.cutscenes[entry];
        }
        gLoadRequest = TRUE;
    }
}

/* @implements 0x8006D968 us raceTakeExit
   WHAT IT DOES: leaves the level through an exit
   HOW: copies what the exit says into gLevelReturn
   WAITS: no
   entry: the exit's entry in the object map; exit: gLevelReturn, gLeaveRequest */
void raceTakeExit(ExitEntry *entry) {
    s32 i;

    if (gGameMode != MODE_LOCKED) {
        gLevelReturn.level = gNextLevel;
        for (i = 0; i < 2; i++) {
            gLevelReturn.levels[i] = entry->levels[i];
            gLevelReturn.entrances[i] = entry->entrances[i];
            gLevelReturn.unreadA[i] = entry->unreadA[i];
            gLevelReturn.cutscenes[i] = entry->cutscenes[i];
            gLevelReturn.unreadB[i] = entry->unreadB[i];
            gLevelReturn.levelCutscenes[i] = entry->levelCutscenes[i];
        }
        gLevelReturn.unreadC = entry->unreadC;
        gLevelReturn.entrance = entry->entrance;
        gLeaveRequest = 1;
    }
}

/* @implements 0x8006DA0C us gameGetMode
   WHAT IT DOES: what is running
   HOW: reads it
   WAITS: no
   entry: nothing; exit: -1 the start, 0 a race, 1 a menu, 5 the crash screen */
s32 gameGetMode(void) {
    return gGameMode;
}

/* @implements 0x8006DA1C us gameSetMode
   WHAT IT DOES: says what runs from the next frame
   HOW: stores it
   WAITS: no
   entry: the mode; exit: gGameMode (unreached) */
void gameSetMode(s32 mode) {
    gGameMode = mode;
}

/* @implements 0x8006DA28 us gameOpenMenu
   WHAT IT DOES: opens a menu
   HOW: with a level behind it unless the level is negative or one is kept
   WAITS: for the cartridge
   entry: the menu, the level behind it, its cutscene; exit: the menu runs */
void gameOpenMenu(s32 menu, s32 level, s32 cutscene) {
    buffersMake(0);
    gGameMode = MODE_MENU;
    gMenuHasScene = TRUE;
    soundSetGroupVolume(0, 0x7FFF);
    soundSetGroupVolume(1, 0x7FFF);
    soundSetGroupVolume(2, 0x7FFF);
    cameraInit();
    if (!gMenuKeepsScene) {
        gMenuKeepsScene = FALSE;
        if (level < 0) {
            gMenuKeepsScene = TRUE;
        } else {
            menuLoadScene(level, -1, 0, 2, cutscene);
        }
    }
    if (menu == 2 || menu == 1 || menu == 0) {
        menuSkipTitleFade();
    }
    menuOpen(menu);
    gNextEntrance = 0;
}

/* @implements 0x8006DB14 us gameSetVehicle
   WHAT IT DOES: sets the vehicle of the next level
   HOW: stores it
   WAITS: no
   entry: the vehicle; exit: gNextVehicle */
void gameSetVehicle(s32 vehicle) {
    gNextVehicle = vehicle;
}

/* @implements 0x8006DB20 us gameSetLoadedVehicle
   WHAT IT DOES: notes the vehicle a level was loaded with
   HOW: it becomes gNextVehicle when the menu took the player there
   WAITS: no
   entry: the vehicle; exit: gLoadedVehicle */
void gameSetLoadedVehicle(s32 vehicle) {
    gLoadedVehicle = vehicle;
}

/* @implements 0x8006DB2C us gameGetVehicle
   WHAT IT DOES: the vehicle of the next level
   HOW: reads it
   WAITS: no
   entry: nothing; exit: the vehicle */
s32 gameGetVehicle(void) {
    return gNextVehicle;
}

/* @implements 0x8006DB3C us menuLoadScene
   WHAT IT DOES: loads the level behind a menu
   HOW: as gameLoadLevel, with fewer particles and the buffers as they are
   WAITS: for the cartridge
   entry: level, players less one or -1, entrance, vehicle, cutscene; exit: it runs */
void menuLoadScene(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene) {
    memSetFreeDelay(0);
    cameraInit();
    textboxInit();
    levelLoad(level, players, entrance, vehicle, cutscene);
    hudInit(cameraGetLayout());
    particlesInit(4, 4, 110, 48, 32, 0);
    nodesInit();
    osSetTime(0);
    memSetFreeDelay(2);
}

/* @implements 0x8006DBE4 us menuFreeScene
   WHAT IT DOES: gives back the level behind a menu
   HOW: nothing when there is none
   WAITS: no
   entry: nothing; exit: gMenuKeepsScene cleared */
void menuFreeScene(void) {
    if (!gMenuKeepsScene) {
        gMenuKeepsScene = TRUE;
        memSetFreeDelay(0);
        levelFree();
        transitionBegin(gFadeLevelFreed);
        particlesFree();
        hudFree();
        textboxFree();
        memSetFreeDelay(2);
    }
    gMenuKeepsScene = FALSE;
}

/* @implements 0x8006DC58 us menuDrawScene
   WHAT IT DOES: runs and draws the level behind a menu
   HOW: as raceUpdate, without its menus
   WAITS: no
   entry: the frame's length; exit: the display list */
void menuDrawScene(s32 updateRate) {
    if (!sceneLoadPending()) {
        objectsTick(updateRate);
        objectsFlushFreed();
        nodesInit();
        trackDraw(&gGfx, &gMtx, &gVertices, &gTriangles, updateRate);
        textboxUpdate(updateRate);
        rcpStartDrawing(&gGfx);
        viewDrawBars(&gGfx);
        viewDrawWideBars(&gGfx);
    }
}

/* @implements 0x8006DCF8 us menuFrame
   WHAT IT DOES: a frame of a menu, and what the player chose
   HOW: the menu answers a number: a level to load, where a race is left to, an entry of the exit
   taken, or how many players begin the level chosen
   WAITS: for the cartridge when a level is loaded
   entry: the frame's length; exit: the menu drawn, or a level or another menu begun */
void menuFrame(s32 updateRate) {
    s32 answer;
    s32 vehicle;
    s32 entry;

    gPaused = FALSE;
    gAfterRace = FALSE;
    if (!gMenuKeepsScene && gMenuHasScene) {
        menuDrawScene(updateRate);
    }
    answer = menuUpdate(&gGfx, &gMtx, &gVertices, &gTriangles, updateRate);
    gMenuHasScene = TRUE;
    if (answer == MENU_NO_SCENE) {
        gMenuHasScene = FALSE;
    } else if (answer != MENU_NOTHING && (answer & MENU_LOAD_LEVEL)) {
        menuFreeScene();
        gGfx = gGfxBuffers[gFrameIndex];
        gDPFullSync(gGfx++);
        gSPEndDisplayList(gGfx++);
        gNextLevel = answer & MENU_NUMBER;
        gNextVehicle = levelGetVehicle(gNextLevel);
        gNextEntrance = 0;
        gNextCutscene = CUTSCENE_NONE;
        gGameMode = MODE_RACE;
        gPaused = FALSE;
        gAfterRace = FALSE;
        gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
        saveRequestGameWrite(menuSaveSlot());
    } else if (answer != MENU_NOTHING && (answer & MENU_LEAVE_RACE)) {
        gameFreeLevel();
        gPaused = FALSE;
        gAfterRace = FALSE;
        switch (answer & MENU_NUMBER) {
            case 5:
                gameOpenMenu(15, -1, 1);
                break;
            case 14:
                gNextLevel = 0;
                gNextEntrance = 0;
                gNextCutscene = CUTSCENE_NONE;
                gGameMode = MODE_RACE;
                gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
                saveRequestGameWrite(menuSaveSlot());
                break;
            case 1:
                gNextLevel = gLevelReturn.level;
                gNextEntrance = 0;
                gNextCutscene = CUTSCENE_NONE;
                gGameMode = MODE_RACE;
                entry = gLevelReturn.choice;
                if (gLevelReturn.entrance >= 0) {
                    gNextEntrance = gLevelReturn.entrance;
                }
                if (gLevelReturn.cutscenes[entry] >= 0) {
                    gNextCutscene = gLevelReturn.cutscenes[entry];
                }
                gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
                saveRequestGameWrite(menuSaveSlot());
                break;
            case 2:
                gGameMode = MODE_RACE;
                gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
                break;
            case 3:
                gGameMode = MODE_RACE;
                gNextLevel = gLevelReturn.level;
                gNextEntrance = gLevelReturn.entrance;
                gNextCutscene = gLevelReturn.cutscenes[gLevelReturn.choice];
                gNextVehicle = levelGetVehicle(gNextLevel);
                gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, gNextVehicle);
                break;
            default:
                gameOpenMenu(0, -1, 0);
                break;
        }
    } else if ((answer & MENU_TAKE_ENTRY) && answer != MENU_NOTHING) {
        menuFreeScene();
        gGfx = gGfxBuffers[gFrameIndex];
        gDPFullSync(gGfx++);
        gSPEndDisplayList(gGfx++);
        answer &= MENU_NUMBER;
        gLevelReturn.choice = answer;
        gLevelReturn.level = gNextLevel;
        gNextLevel = gLevelReturn.levels[answer];
        gNextEntrance = gLevelReturn.entrances[answer];
        gGameMode = MODE_RACE;
        gNextCutscene = gLevelReturn.levelCutscenes[answer];
        vehicle = menuVehicleOf(0);
        gNextPlayers = gGameState->playerCount - 1;
        gameLoadLevel(gNextLevel, gNextPlayers, gNextEntrance, vehicle);
        gLeaveRequest = 0;
        gNextVehicle = gLoadedVehicle;
    } else if (answer > 0) {
        menuFreeScene();
        gGfx = gGfxBuffers[gFrameIndex];
        gDPFullSync(gGfx++);
        gSPEndDisplayList(gGfx++);
        gGameMode = MODE_RACE;
        gameStartLevel(answer, -1, gNextVehicle);
        if (gGameState->newGame && !menuIsTracksMode()) {
            musicUnlock();
            gGameState->newGame = FALSE;
        }
    }
}

/* @implements 0x8006E2E8 us menuChangeScene
   WHAT IT DOES: puts another level behind the menu
   HOW: frees the one there is; -1 leaves nothing there
   WAITS: for the cartridge
   entry: the level or -1, players less one or -1, cutscene; exit: gMenuKeepsScene 1 when there is
   none */
void menuChangeScene(s32 level, s32 players, s32 cutscene) {
    if (!gMenuKeepsScene) {
        menuFreeScene();
        if (!sceneLoadPending()) {
            gGfx = gGfxBuffers[gFrameIndex];
            gDPFullSync(gGfx++);
            gSPEndDisplayList(gGfx++);
        }
    }
    if (level != NONE) {
        menuLoadScene(level, players, 0, 2, cutscene);
        gMenuKeepsScene = FALSE;
    } else {
        gMenuKeepsScene = TRUE;
    }
}

/* @implements 0x8006E3BC us gameStateInit
   WHAT IT DOES: makes the game state and asks for the saves to be read
   HOW: one piece of memory: the state, then its arrays, by how many levels and worlds there are
   WAITS: for the cartridge
   entry: nothing; exit: gGameState, gSaveRequests */
void gameStateInit(void) {
    s32 size;
    s32 offsets[15];
    s32 worlds;
    s32 levels;

    levelListInit();
    menuControllersReset();
    levelGetCounts(&levels, &worlds);
    offsets[0] = sizeof(GameState);
    offsets[1] = offsets[0] + levels * sizeof(s32);
    offsets[2] = offsets[1] + worlds * sizeof(s16);
    offsets[3] = offsets[2] + levels * sizeof(u16);
    offsets[4] = offsets[3] + levels * sizeof(u16);
    offsets[5] = offsets[4] + levels * sizeof(u16);
    offsets[6] = offsets[5] + levels * sizeof(u16);
    offsets[7] = offsets[6] + levels * sizeof(u16);
    offsets[8] = offsets[7] + levels * sizeof(u16);
    offsets[9] = offsets[8] + levels * sizeof(u16);
    offsets[10] = offsets[9] + levels * sizeof(u16);
    offsets[11] = offsets[10] + levels * sizeof(u16);
    offsets[12] = offsets[11] + levels * sizeof(u16);
    offsets[13] = offsets[12] + levels * sizeof(u16);
    offsets[14] = offsets[13] + levels * sizeof(u16);
    size = offsets[14];
    gGameState = memAllocSafe(size, 0xFFFFFFFF);
    gGameState->courseFlags = (s32 *) (offsets[0] + (u8 *) gGameState);
    gGameState->balloons = (s16 *) (offsets[1] + (u8 *) gGameState);
    gGameState->challengeFlags = 0;
    gGameState->recordsA[0] = (u16 *) (offsets[2] + (u8 *) gGameState);
    gGameState->recordsA[1] = (u16 *) (offsets[3] + (u8 *) gGameState);
    gGameState->recordsA[2] = (u16 *) (offsets[4] + (u8 *) gGameState);
    gGameState->recordsB[0] = (u16 *) (offsets[5] + (u8 *) gGameState);
    gGameState->recordsB[1] = (u16 *) (offsets[6] + (u8 *) gGameState);
    gGameState->recordsB[2] = (u16 *) (offsets[7] + (u8 *) gGameState);
    gGameState->recordsC[0] = (u16 *) (offsets[8] + (u8 *) gGameState);
    gGameState->recordsC[1] = (u16 *) (offsets[9] + (u8 *) gGameState);
    gGameState->recordsC[2] = (u16 *) (offsets[10] + (u8 *) gGameState);
    gGameState->recordsD[0] = (u16 *) (offsets[11] + (u8 *) gGameState);
    gGameState->recordsD[1] = (u16 *) (offsets[12] + (u8 *) gGameState);
    gGameState->recordsD[2] = (u16 *) (offsets[13] + (u8 *) gGameState);
    gGameState->levelReturn = &gLevelReturn;
    gSaveRequests = SAVE_OPTIONS_READ | SAVE_GAME_READ | SAVE_LAPS_READ | SAVE_TIMES_READ;
}

/* @implements 0x8006E5BC us gameStateSetRacers
   WHAT IT DOES: sets up the eight racers for a new round
   HOW: characters from the menus; they start in order, or behind the computer's when one plays
   WAITS: no
   entry: the menus' choice; exit: the game state's racers without points */
void gameStateSetRacers(void) {
    s32 i;
    s32 j;

    gGameState->playerCount = menuPlayerCount();
    for (i = 0; i < MAX_RACERS; i++) {
        gGameState->racers[i].newRecords = 0;
        gGameState->racers[i].character = menuControllerOf(i);
        if (gGameState->playerCount >= 2) {
            gGameState->racers[i].startPosition = i;
        } else if (menuIsTwoPlayerAdventure()) {
            gGameState->racers[i].startPosition = 5 - i;
        } else {
            gGameState->racers[i].startPosition = 7 - i;
        }
        gGameState->racers[i].unread = 0;
        for (j = 0; j < 4; j++) {
            gGameState->racers[i].placeCounts[j] = 0;
        }
        gGameState->racers[i].raceTime = 0;
        for (j = 0; j < 3; j++) {
            gGameState->racers[i].lapTimes[j] = 0;
        }
    }
    gGameState->bestRacers[0] = 0;
    gGameState->bestRacers[1] = 0;
    gGameState->bestLap = 0;
    gGameState->isTimeTrial = 0;
    gGameState->world = 0;
    gGameState->level = 0;
}

/* @implements 0x8006E770 us gameStateLoadTimes
   WHAT IT DOES: puts the times the game comes with into the game state
   HOW: from a table: four numbers for each vehicle of each level
   WAITS: no
   entry: the state, 1 and 2 for the two pairs of tables; exit: its records */
void gameStateLoadTimes(GameState *state, s32 which) {
    s32 vehicle;
    s32 level;
    s32 worlds;
    s32 levels;
    u16 *row;
    u16 *times;

    levelGetCounts(&levels, &worlds);
    times = assetGet(23);
    for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
        for (level = 0; level < levels; level++) {
            row = (u16 *) ((u8 *) times + (level * 12 + vehicle * 4) * 2);
            if (which & 1) {
                state->recordsA[vehicle][level] = row[3];
                state->recordsB[vehicle][level] = row[2];
            }
            if (which & 2) {
                state->recordsC[vehicle][level] = row[1];
                state->recordsD[vehicle][level] = row[0];
            }
        }
    }
}

/* @implements 0x8006E994 us gameStateClear
   WHAT IT DOES: makes the adventure new
   HOW: no balloons, no courses won, nothing shown; the times stay
   WAITS: no
   entry: the state; exit: cleared */
void gameStateClear(GameState *state) {
    s32 i;
    s32 worlds;
    s32 levels;

    levelGetCounts(&levels, &worlds);
    state->newGame = TRUE;
    for (i = 0; i < worlds; i++) {
        state->balloons[i] = 0;
    }
    for (i = 0; i < levels; i++) {
        state->courseFlags[i] = 0;
    }
    state->keys = 0;
    state->unread = 0;
    state->bosses = 0;
    state->trophies = 0;
    state->cutsceneFlags = 0;
    state->challengeFlags = 0;
    state->ttAmuletPieces = 0;
    state->bossAmuletPieces = 0;
}

/* @implements 0x8006EA58 us gameStateReset
   WHAT IT DOES: a new adventure with the times the game comes with
   HOW: both of the functions above
   WAITS: no
   entry: nothing; exit: gGameState (unreached) */
void gameStateReset(void) {
    gameStateLoadTimes(gGameState, 3);
    gameStateClear(gGameState);
}

/* @implements 0x8006EA90 us gameStateGet
   WHAT IT DOES: the game state
   HOW: its address
   WAITS: no
   entry: nothing; exit: the state */
GameState *gameStateGet(void) {
    return gGameState;
}

/* @implements 0x8006EAA0 us gameIsPaused
   WHAT IT DOES: whether the race is paused
   HOW: reads it
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s8 gameIsPaused(void) {
    return gPaused;
}

/* @implements 0x8006EAB0 us gameIsAfterRace
   WHAT IT DOES: whether the menu after the race is open
   HOW: reads it
   WAITS: no
   entry: nothing; exit: 0: no */
s8 gameIsAfterRace(void) {
    return gAfterRace;
}

/* @implements 0x8006EAC0 us gameResetPressed
   WHAT IT DOES: whether the console's reset button was pressed
   HOW: the scheduler sends a message; once seen it is remembered
   WAITS: no
   entry: gResetQueue; exit: 1 or 0 */
s32 gameResetPressed(void) {
    if (!gResetPressed) {
        gResetPressed = osRecvMesg(&gResetQueue, NULL, OS_MESG_NOBLOCK) != -1;
    }
    return gResetPressed;
}

/* @implements 0x8006EB14 us gameGetLevel
   WHAT IT DOES: the level that was asked for last
   HOW: reads it
   WAITS: no
   entry: nothing; exit: the level */
s32 gameGetLevel(void) {
    return gNextLevel;
}

/* @implements 0x8006EB24 us saveRequestTimesRead
   WHAT IT DOES: asks for bit 0's part of the times to be read
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests (unreached) */
void saveRequestTimesRead(void) {
    gSaveRequests |= SAVE_TIMES_READ;
}

/* @implements 0x8006EB40 us saveRequestLapsRead
   WHAT IT DOES: asks for bit 1's part of the times to be read
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests (unreached) */
void saveRequestLapsRead(void) {
    gSaveRequests |= SAVE_LAPS_READ;
}

/* @implements 0x8006EB5C us saveRequestBothRead
   WHAT IT DOES: asks for all the times to be read
   HOW: both bits
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestBothRead(void) {
    gSaveRequests |= SAVE_TIMES_READ | SAVE_LAPS_READ;
}

/* @implements 0x8006EB78 us saveRequestGameRead
   WHAT IT DOES: asks for an adventure to be read
   HOW: the slot goes into bits 8 and 9
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameRead(s32 slot) {
    gSaveRequests &= ~0x300;
    gSaveRequests = gSaveRequests | SAVE_GAME_READ | ((slot & 3) << 8);
}

/* @implements 0x8006EBA8 us saveRequestAllRead
   WHAT IT DOES: asks for all three adventures to be read
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestAllRead(void) {
    gSaveRequests |= SAVE_ALL_READ;
}

/* @implements 0x8006EBC4 us saveRequestTimesWrite
   WHAT IT DOES: asks for bit 4's part of the times to be written
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestTimesWrite(void) {
    gSaveRequests |= SAVE_TIMES_WRITE;
}

/* @implements 0x8006EBE0 us saveRequestLapsWrite
   WHAT IT DOES: asks for bit 5's part of the times to be written
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestLapsWrite(void) {
    gSaveRequests |= SAVE_LAPS_WRITE;
}

/* @implements 0x8006EBFC us saveRequestBothWrite
   WHAT IT DOES: asks for all the times to be written
   HOW: both bits
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestBothWrite(void) {
    gSaveRequests |= SAVE_TIMES_WRITE | SAVE_LAPS_WRITE;
}

/* @implements 0x8006EC18 us saveRequestGameWriteAlways
   WHAT IT DOES: asks for the adventure to be written
   HOW: the slot goes into bits 10 and 11
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameWriteAlways(s32 slot) {
    gSaveRequests &= ~0xC00;
    gSaveRequests = gSaveRequests | SAVE_GAME_WRITE | ((slot & 3) << 10);
}

/* @implements 0x8006EC48 us saveRequestGameWrite
   WHAT IT DOES: asks for the adventure to be written, when one is being played
   HOW: only in a level and not when tracks are raced on their own
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameWrite(s32 slot) {
    if (gGameMode == MODE_RACE && !menuIsTracksMode()) {
        gSaveRequests &= ~0xC00;
        gSaveRequests = gSaveRequests | SAVE_GAME_WRITE | ((slot & 3) << 10);
    }
}

/* @implements 0x8006ECAC us saveRequestGameErase
   WHAT IT DOES: asks for an adventure to be erased
   HOW: forgets every other request
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameErase(s32 slot) {
    gSaveRequests = ((slot & 3) << 10) | SAVE_GAME_ERASE;
}

/* @implements 0x8006ECC4 us saveRequestOptionsRead
   WHAT IT DOES: asks for the options to be read
   HOW: bit 8 for joypadRead: the same bit as an adventure's slot
   WAITS: no
   entry: nothing; exit: gSaveRequests (unreached) */
void saveRequestOptionsRead(void) {
    gSaveRequests |= SAVE_OPTIONS_READ;
}

/* @implements 0x8006ECE0 us saveRequestOptionsWrite
   WHAT IT DOES: asks for the options to be written
   HOW: bit 9 for joypadRead: the same bit as an adventure's slot
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestOptionsWrite(void) {
    gSaveRequests |= SAVE_OPTIONS_WRITE;
}

/* @implements 0x8006ECFC us buffersMake
   WHAT IT DOES: makes the buffers for display list, matrices, triangles and vertices anew
   HOW: only when the number of players changes; at the same addresses, or anywhere if that fails.
   Then the pointers go to the start of this frame's
   WAITS: no
   entry: players less one; exit: the buffers and their sizes */
void buffersMake(s32 players) {
    s32 size;                           /* later the index of the first buffers, 0 */
    s32 count;

    if (gBuffersFor != players) {
        count = players;
        gBuffersFor = count;
        memSetFreeDelay(0);
        memFree(gGfxBuffers[0]);
        memFree(gGfxBuffers[1]);
        size = gGfxCounts[count] * sizeof(Gfx) + gMtxCounts[count] * sizeof(Mtx) + gVertexCounts[count] * sizeof(Vertex) + gTriangleCounts[count] * sizeof(Triangle);
        gGfxBuffers[0] = memAllocAt(size, gGfxBuffers[0], COLOUR_BUFFER_1);
        gGfxBuffers[1] = memAllocAt(size, gGfxBuffers[1], COLOUR_BUFFER_2);
        size = 0;
        if (gGfxBuffers[0] == NULL || gGfxBuffers[1] == NULL) {
            if (gGfxBuffers[0] != NULL) {
                memFree(gGfxBuffers[0]);
                gGfxBuffers[0] = NULL;
            }
            if (gGfxBuffers[1] != NULL) {
                memFree(gGfxBuffers[1]);
                gGfxBuffers[1] = NULL;
            }
            buffersInit();
        }
        gMtxBuffers[size] = (Mtx *) &gGfxBuffers[0][gGfxCounts[count]];
        gTriangleBuffers[size] = (Triangle *) &gMtxBuffers[0][gMtxCounts[count]];
        gVertexBuffers[size] = (Vertex *) &gTriangleBuffers[0][gTriangleCounts[count]];
        gMtxBuffers[size + 1] = (Mtx *) &gGfxBuffers[1][gGfxCounts[count]];
        gTriangleBuffers[size + 1] = (Triangle *) &gMtxBuffers[1][gMtxCounts[count]];
        gVertexBuffers[size + 1] = (Vertex *) &gTriangleBuffers[1][gTriangleCounts[count]];
        gGfxCount = gGfxCounts[count];
        gMtxCount = gMtxCounts[count];
        gTriangleCount = gTriangleCounts[count];
        gVertexCount = gVertexCounts[count];
        memSetFreeDelay(2);
    }
    gGfx = gGfxBuffers[gFrameIndex];
    gMtx = gMtxBuffers[gFrameIndex];
    gTriangles = gTriangleBuffers[gFrameIndex];
    gVertices = gVertexBuffers[gFrameIndex];
    gDPFullSync(gGfx++);
    gSPEndDisplayList(gGfx++);
}

/* @implements 0x8006EFB8 us dmemIsEmpty
   WHAT IT DOES: whether the boot code left -1 in the first word of the RSP's data memory
   HOW: reads it
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 dmemIsEmpty(void) {
    if (IO_READ(0x04000000) != 0xFFFFFFFF) {
        return FALSE;
    }
    return TRUE;
}

/* @implements 0x8006EFDC us buffersInit
   WHAT IT DOES: makes the buffers for the first time, as large as for four players
   HOW: here the vertices come before the triangles
   WAITS: no
   entry: nothing; exit: the buffers and their sizes */
void buffersInit(void) {
    s32 players;
    s32 size;

    players = 3;
    gBuffersFor = players;
    size = gGfxCounts[players] * sizeof(Gfx) + gMtxCounts[players] * sizeof(Mtx) + gVertexCounts[players] * sizeof(Vertex) + gTriangleCounts[players] * sizeof(Triangle);
    gGfxBuffers[0] = memAllocSafe(size, COLOUR_BUFFER_1);
    gMtxBuffers[0] = (Mtx *) &gGfxBuffers[0][gGfxCounts[players]];
    gVertexBuffers[0] = (Vertex *) &gMtxBuffers[0][gMtxCounts[players]];
    gTriangleBuffers[0] = (Triangle *) &gVertexBuffers[0][gVertexCounts[players]];
    gGfxBuffers[1] = memAllocSafe(size, COLOUR_BUFFER_2);
    gMtxBuffers[1] = (Mtx *) &gGfxBuffers[1][gGfxCounts[players]];
    gVertexBuffers[1] = (Vertex *) &gMtxBuffers[1][gMtxCounts[players]];
    gTriangleBuffers[1] = (Triangle *) &gVertexBuffers[1][gVertexCounts[players]];
    gGfxCount = gGfxCounts[players];
    gMtxCount = gMtxCounts[players];
    gTriangleCount = gTriangleCounts[players];
    gVertexCount = gVertexCounts[players];
}

/* @implements 0x8006F140 us exitStart
   WHAT IT DOES: leaves the level in a while
   HOW: 40 frames, or longer with a slower fade for the kinds 3 and 4, or at once for 0
   WAITS: no
   entry: the kind of fade; exit: gExitTimer unless it already ran */
void exitStart(s32 kind) {
    if (gExitTimer == 0) {
        gExitTimer = EXIT_FRAMES;
        gExitKind = 0;
        gExitMark = 0;
        if (kind == 1) {
            transitionBegin(gFadeExit);
        }
        if (kind == 3) {
            gExitTimer = 282;
            transitionBegin(gFadeExitSlow);
        }
        if (kind == 4) {
            gExitTimer = 360;
            transitionBegin(gFadeExitSlow);
        }
        if (kind == 0) {
            gExitTimer = 2;
        }
    }
}

/* @implements 0x8006F20C us exitStartAgain
   WHAT IT DOES: starts the level again in 40 frames
   HOW: fades out
   WAITS: no
   entry: nothing; exit: gExitTimer unless it already ran (unreached) */
void exitStartAgain(void) {
    if (gExitTimer == 0) {
        transitionBegin(gFadeExit);
        gExitTimer = EXIT_FRAMES;
        gExitKind = EXIT_AGAIN;
    }
}

/* @implements 0x8006F254 us exitStartRankings
   WHAT IT DOES: goes to the trophy race's rankings in 40 frames
   HOW: fades out
   WAITS: no
   entry: nothing; exit: gExitTimer unless it already ran */
void exitStartRankings(void) {
    if (gExitTimer == 0) {
        transitionBegin(gFadeExit);
        gExitTimer = EXIT_FRAMES;
        gExitKind = EXIT_RANKINGS;
    }
}

/* @implements 0x8006F29C us exitStartStarScene
   WHAT IT DOES: goes to the scene of level 45, once in an adventure
   HOW: when all four trophies are gold and the first boss is beaten
   WAITS: no
   entry: nothing; exit: gExitTimer, the scene marked as shown */
void exitStartStarScene(void) {
    if (gExitTimer == 0) {
        if ((gGameState->trophies & 0xFF) == 0xFF && !(gGameState->cutsceneFlags & 1) && (gGameState->bosses & 1)) {
            gGameState->cutsceneFlags |= 1;
            transitionBegin(gFadeExit);
            gExitTimer = EXIT_FRAMES;
            gExitLevel = LEVEL_STAR_SCENE;
            gExitKind = EXIT_SCENE_LAST;
        }
    }
}

/* @implements 0x8006F338 us exitStartLevel
   WHAT IT DOES: goes to a level in 40 frames
   HOW: fades out
   WAITS: no
   entry: the level; exit: gExitTimer unless it already ran */
void exitStartLevel(s32 level) {
    if (gExitTimer == 0) {
        gExitLevel = level;
        transitionBegin(gFadeExit);
        gExitTimer = EXIT_FRAMES;
        gExitKind = EXIT_SCENE;
    }
}

/* @implements 0x8006F388 us gameHoldPause
   WHAT IT DOES: keeps the race from being paused for a while
   HOW: raceUpdate counts it down
   WAITS: no
   entry: how long; exit: gPauseDelay */
void gameHoldPause(s8 time) {
    gPauseDelay = time;
}

/* @implements 0x8006F398 us racersSwap
   WHAT IT DOES: makes the first two players change places
   HOW: their joypads, their objects' numbers and their entries in the game state
   WAITS: no
   entry: nothing; exit: racers 0 and 1 of the state swapped */
void racersSwap(void) {
    s32 i;
    u8 *first;
    u8 *second;
    u8 swap;

    joypadSwapFirst();
    sharedTurnPass();
    first = (u8 *) &gGameState->racers[0];
    second = (u8 *) &gGameState->racers[1];
    for (i = 0; i < sizeof(RacerSetup); i++) {
        swap = first[i];
        first[i] = second[i];
        second[i] = swap;
    }
}

/* @implements 0x8006F42C us frameKeepPicture
   WHAT IT DOES: keeps the picture on the screen while a level is loaded
   HOW: the next two frames are not shown
   WAITS: no
   entry: nothing; exit: gSkipFrames */
void frameKeepPicture(void) {
    gSkipFrames = 2;
}

/* @implements 0x8006F43C us introUpdate
   WHAT IT DOES: the first eight frames, then the company screens
   HOW: remembers whether start was held on any joypad
   WAITS: for the cartridge
   entry: nothing; exit: gIntroCount, gPakListWanted */
void introUpdate(void) {
    s32 held;
    s32 i;

    held = 0;
    for (i = 0; i < 4; i++) {
        held |= joypadHeld(i);
    }
    if (held & BUTTON_START) {
        gPakListWanted = 1;
    }
    gIntroCount++;
    if (gIntroCount >= INTRO_FRAMES) {
        gameOpenMenu(26, 39, 2);
    }
}

/* @implements 0x8006F4C8 us gameNoJoypads
   WHAT IT DOES: whether no joypad was found at the start
   HOW: joypadInit answered -1
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 gameNoJoypads(void) {
    if (gJoypadError == -1) {
        return TRUE;
    }
    return FALSE;
}

/* @implements 0x8006F4EC us imemIsCic6103
   WHAT IT DOES: whether the boot code left 6103 in the first word of the RSP's code memory
   HOW: reads it
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 imemIsCic6103(void) {
    if (IO_READ(0x04001000) != 6103) {
        return FALSE;
    }
    return TRUE;
}
