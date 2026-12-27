/* game.c: the game's own thread. Every tick it reads the joypads, runs what is on and hands the
 * finished display list over: the company screens at the start, a menu (with or without a level
 * behind it) or a race. It also keeps the game state, the buffers the display lists are built in,
 * and the bits that ask for the cartridge's saves.
 */
#include "game.h"
#include "gamestate.h"
#include "menuselect.h"
#include "menu.h"
#include "kinds.h"
#include "assets.h"
#include "netrace.h"
#include "netgame.h"
#include <stdio.h>
#include <stdlib.h>

#define NONE -1
#define COLOUR_STATE 0xFFFFFFFF
#define COLOUR_BUFFERS 0xFF0000FF
#define INTRO_FRAMES 8
#define BUFFER_ROOM 32                  /* times what the console had for four players */
#define TRIANGLE_ROOM 1024              /* the same for the triangles: each of several views has its own of what mirrors */
#define TILE 32                         /* pixels of the picture: a background's textures */
#define TILE_COMMANDS 32                /* for each of them that fits into the window */

/* gGameMode */
#define MODE_INTRO -1
#define MODE_RACE 0
#define MODE_MENU 1
#define MODE_LOCKED 4
#define MODE_NET_RACE 5                 /* never in gGameMode: a race over the network (src/net) */

/* joypad bits; while a race runs the same word says how it is left */
#define BUTTON_A 0x8000
#define BUTTON_START 0x1000
#define LEAVE_RESTART 0x2000            /* the same level again */
#define LEAVE 0x20
#define LEAVE_TO_TITLE 0x10

#define RACE_NORMAL 0                   /* race types */
#define RACE_CHALLENGE 0x40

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

extern Gfx *gGfxBuffers[2];
extern Gfx *gGfx;
extern Mtx *gMtxBuffers[2];
extern Mtx *gMtx;
extern Vertex *gVertexBuffers[2];
extern Vertex *gVertices;
extern Triangle *gTriangleBuffers[2];
extern Triangle *gTriangles;
extern LevelReturn gLevelReturn;
extern s32 gFrameIndex;                 /* 0 or 1: the buffers being written */
extern s32 gGameMode;
extern s32 gMenuHasScene;
extern s32 gNextLevel;                  /* the level that runs, or is about to be loaded */
extern s32 gLoadRequest;
extern s32 gLeaveRequest;               /* 1: by an exit, 2: to where it came from */
extern s32 gNextPlayers;                /* less one */
extern s32 gNextEntrance;
extern s32 gNextCutscene;
extern GameState *gGameState;
extern s8 gMenuKeepsScene;
extern s8 gPaused;
extern s8 gAfterRace;
extern s32 gNextVehicle;
extern s32 gLoadedVehicle;
extern s32 gIntroCount;
extern s8 gExitKind;
extern s8 gExitLevel;
extern s32 gSaveRequests;
extern s32 gJoypadError;
extern s8 gSceneTimer;
extern s16 gExitTimer;
extern s8 gPauseDelay;
extern s8 gFinalScenePlays;
extern s32 gGfxCounts[4];               /* what the console had room for, by the players */
extern s32 gVertexCounts[4];
extern s32 gMtxCounts[4];
extern s32 gTriangleCounts[4];
extern s8 gSkipFrames;                  /* for so many ticks the picture on the screen stays */
extern Transition gFadeLevelFreed[1];
extern Transition gFadeToScene[1];
extern Transition gFadeExit[1];
extern Transition gFadeExitSlow[1];
extern s32 gPakListWanted;
extern s32 gMenuControllers;            /* how many play */
extern s32 gTrophyWorld;                /* the world whose trophy race is on, 0 none */

s32 gTickRate = 1;                      /* tick.h */
s32 gTickWhole = 1;
static s32 sMayPause;                   /* the race could be paused in this tick */
OUTSIDE_RACE static s32 gGfxRoom[2] = { 0 };       /* commands there is room for */
OUTSIDE_RACE static s8 gPictureStayed = 0;         /* the next list has none before it to be blended with */

/* @implements 0x8006C330 us gameThread
   WHAT IT DOES: the game's thread: sets everything up, then one tick after the other
   HOW: 60 a second; with DKR_TICK=30 one every second retrace, as long as two. Once the run ends it
   saves the adventure being played, as leaving it by the pause menu does, and all else that is still
   to be saved, and stops the motors
   WAITS: for the ticks
   entry: nothing; exit: when the window was closed */
void gameThread(void) {
    const char *rate;
    s32 i;

    rate = getenv("DKR_TICK");
    if (rate != NULL && atoi(rate) == 30) {
        gTickRate = 2;
    }
    gameInit();
    netRaceKeepStart();
    gSaveRequests = joypadRead(gSaveRequests, 0);
    gIntroCount = 0;
    gGameMode = MODE_INTRO;
    gTickWhole = 0;
    while (TRUE) {
        for (i = 0; i < gTickRate; i++) {
            MachineRetraceWait();
        }
        if (MachineRunEnds()) {
            break;
        }
        gTickWhole = gTickRate == 2 || gTickWhole == 0;
        gameFrame();
    }
    saveRequestGameWrite(menuSaveSlot());
    joypadRead(gSaveRequests, 0);
    for (i = 0; i < 4; i++) {
        MachineRumbleSet(i, FALSE);
    }
}

/* @implements 0x8006C3E0 us gameInit
   WHAT IT DOES: starts every part of the game
   HOW: one after the other, as each needs those before it
   WAITS: no
   entry: nothing; exit: all of it */
void gameInit(void) {
    memInit();
    gMenuKeepsScene = FALSE;
    gNextVehicle = 0;
    videoInit();
    musicInit();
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
    pauseScreenInit();
    gNextEntrance = 0;
    gNextCutscene = 0;
}

/* The display list begins again: what was drawn in this tick shows things that are gone now. The
   picture before stays on the screen for the tick */
static void frameDropList(void) {
    gGfx = gGfxBuffers[gFrameIndex];
    gMtx = gMtxBuffers[gFrameIndex];
    gVertices = gVertexBuffers[gFrameIndex];
    gTriangles = gTriangleBuffers[gFrameIndex];
    if (gSkipFrames == 0) {
        gSkipFrames = 1;
    }
}

/* Stops the run when a tick wrote past the end of a buffer: what lies behind it is spoilt */
static void frameCheckRoom(const char *what, ptrdiff_t used, s32 room) {
    if (used > room) {
        fprintf(stderr, "dkr: a tick took %td %s, more than the %d there is room for\n", used, what, room);
        abort();
    }
}

/* Sees to a display list long enough for the window as it is now: pictures tiled across it take the
   more commands the more the window shows. The old list was read long ago */
static void frameMakeRoom(void) {
    f32 wide;
    f32 tall;
    s32 tiles;
    s32 room;

    MachineView(&wide, &tall);
    tiles = (s32) (320.0f * wide / TILE + 2.0f) * (s32) (240.0f * tall / TILE + 2.0f);
    room = gGfxCounts[3] * BUFFER_ROOM + tiles * TILE_COMMANDS;
    if (room > gGfxRoom[gFrameIndex]) {
        memFree(gGfxBuffers[gFrameIndex]);
        gGfxBuffers[gFrameIndex] = memAllocOutside(room * sizeof(Gfx), COLOUR_BUFFERS);
        gGfxRoom[gFrameIndex] = room;
    }
}

/* @implements 0x8006C60C us gameFrame
   WHAT IT DOES: one tick: builds a display list and hands it over
   HOW: runs the intro, the menu or the race by gGameMode, then the sound, the text and the fades. All
   the list points at has been read when it was handed over, so what was freed may go then
   WAITS: no
   entry: nothing; exit: the other buffers are next */
void gameFrame(void) {
    Gfx *over;
    s32 holds;

    netGameFrame();
    if (pauseScreenToTitle() && netGameState() != NET_OFF) {
        netGameLeave();
    }
    frameMakeRoom();
    gGfx = gGfxBuffers[gFrameIndex];
    gMtx = gMtxBuffers[gFrameIndex];
    gVertices = gVertexBuffers[gFrameIndex];
    gTriangles = gTriangleBuffers[gFrameIndex];
    gxCut(gGfx++, gPictureStayed);
    rcpResetState(&gGfx);
    rcpStartDrawing(&gGfx);
    backgroundClear(&gGfx, &gMtx, 1);
    gSaveRequests = joypadRead(gSaveRequests, gTickRate);
    switch (netRaceIsOn() ? MODE_NET_RACE : gGameMode) {
        case MODE_NET_RACE:
            netGameRace();
            break;
        case MODE_INTRO:
            introUpdate();
            break;
        case MODE_MENU:
            if (pauseScreenToTitle() && netGameState() == NET_OFF) {
                menuLeaveToTitle();
            } else {
                menuFrame(gTickRate);
            }
            break;
        case MODE_RACE:
            raceUpdate(gTickRate);
            break;
    }
    musicUpdate(gTickRate);
    printDraw(&gGfx);
    textWindowsDraw(&gGfx, &gMtx, &gVertices);
    textWindowHide(4);
    textWindowClear(4);
    if (transitionUpdate(gTickRate)) {
        transitionDraw(&gGfx, &gMtx, &gVertices);
    }
    if (gIntroCount >= tickCount(INTRO_FRAMES) && gameNoJoypads()) {
        menuDrawBlinkingText(&gGfx, gTickRate);
    }
    over = gGfx;
    fpsDraw(&gGfx);
    padNamesDraw(&gGfx);
    holds = pauseScreenFrame(&gGfx, &gMtx, gSkipFrames == 0);
    gSPEndDisplayList(gGfx++);
    screensUpdate();
    frameCheckRoom("drawing commands", gGfx - gGfxBuffers[gFrameIndex], gGfxRoom[gFrameIndex]);
    frameCheckRoom("matrices", gMtx - gMtxBuffers[gFrameIndex], gMtxCounts[3] * BUFFER_ROOM);
    frameCheckRoom("vertices", gVertices - gVertexBuffers[gFrameIndex], gVertexCounts[3] * BUFFER_ROOM);
    frameCheckRoom("triangles", gTriangles - gTriangleBuffers[gFrameIndex], gTriangleCounts[3] * TRIANGLE_ROOM);
    if (gSkipFrames != 0) {
        gSkipFrames--;
        gPictureStayed = TRUE;
    } else {
        MachineFrameDraw(gGfxBuffers[gFrameIndex]);
        gFrameIndex ^= 1;
        gPictureStayed = FALSE;
        if (holds) {
            gSPEndDisplayList(over);    /* (without what lay over it, which is drawn anew) */
            pauseScreenRun(gGfxBuffers[gFrameIndex ^ 1]);
        }
    }
    netRaceShown();
    memTickFrees();
    if (!gPaused) {
        cameraEndCutscene();
    }
}

/* @implements 0x8006CAE4 us gameStartLevel
   WHAT IT DOES: loads the level chosen in the menus
   HOW: -1 takes the one the menus have
   WAITS: no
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
   HOW: the display list, the cameras, the text boxes and the particles anew
   WAITS: no
   entry: level, players less one, entrance, vehicle; the cutscene is gNextCutscene; exit: it runs */
void gameLoadLevel(s32 level, s32 players, s32 entrance, s32 vehicle) {
    sMayPause = FALSE;
    buffersMake();
    memSetFreeDelay(0);
    cameraInit();
    textboxInit();
    levelLoad(level, players, entrance, vehicle, gNextCutscene);
    hudInit(cameraGetLayout());
    particlesInit(8, 16, 150, 100, 50);
    nodesInit();
    memSetFreeDelay(2);
    rumbleEnable(1);
}

/* @implements 0x8006CC14 us gameFreeLevel
   WHAT IT DOES: gives a level back
   HOW: what was drawn of it in this tick is not shown
   WAITS: no
   entry: nothing; exit: no level */
void gameFreeLevel(void) {
    memSetFreeDelay(0);
    frameDropList();
    levelFree();
    transitionBegin(gFadeLevelFreed);
    particlesFree();
    hudFree();
    textboxFree();
    memSetFreeDelay(2);
}

/* @implements 0x8006CCF0 us raceUpdate
   WHAT IT DOES: a frame of a level that is played, and what comes after it
   HOW: objects, drawing, then the pause menu, the menu after the race and the text boxes; each can
   ask to leave. Levels put aside by levelPush come first; then another level or a menu is loaded
   WAITS: no
   entry: the tick's length; exit: the level drawn, or another one or a menu begun */
void raceUpdate(s32 updateRate) {
    s32 pressed;
    s32 held;
    s32 i;
    s32 next;
    s32 again;
    s32 answer;

    sMayPause = FALSE;
    answer = pauseScreenAnswer();
    if (answer) {
        gPaused = TRUE;                 /* for this tick, as it is under the cartridge's pause menu */
    }
    next = 0;
    held = 0;
    pressed = 0;
    for (i = 0; i < menuRacingPlayerCount(); i++) {
        held |= joypadHeld(i);
        pressed |= joypadNew(i);
    }
    if (!gPaused) {
        objectsTick(updateRate);
        sMayPause = (!cameraInCutscene() || raceCountdown()) && !levelStackDepth() && gSceneTimer == 0 && gGameMode == MODE_RACE && !gAfterRace && gExitTimer == 0 && gPauseDelay == 0;
        if (sMayPause && (pressed & BUTTON_START)) {
            pressed = 0;
            for (i = 0; i < menuRacingPlayerCount() - 1 && !(joypadNew(i) & BUTTON_START); i++) {
            }
            if (!pauseScreenAsk(joypadPlug(i))) {
                gPaused = TRUE;
                pauseMenuInit();
            }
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
    if (gAfterRace && pauseScreenToTitle()) {
        screenTurnOff(0, 0);
        postRaceFree();
        textWindowHide(7);
        textWindowClear(7);
    } else if (gAfterRace) {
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
        i = answer ? answer : pauseMenuLoop(&gGfx, updateRate);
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
    if (pauseScreenToTitle()) {         /* as the cartridge's pause menu does it, whatever was to come next */
        pauseScreenAtTitle();
        gTrophyWorld = 0;
        gSceneTimer = 0;
        gExitTimer = 0;
        gExitKind = 0;
        gLeaveRequest = 0;
        gLoadRequest = FALSE;
        soundCancelDelayed();
        textboxCancelDelayed();
        levelStackClear();
        next = 0;
        held = LEAVE | LEAVE_TO_TITLE;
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

/* raceMayPause: whether the cartridge would let the race be paused now, and so be begun again or left */
s32 raceMayPause(void) {
    return sMayPause && gGameMode == MODE_RACE && textboxState() == 0;
}

/* @implements 0x8006D8A4 us raceStartScene
   WHAT IT DOES: 44 sixtieths of a second from now, leaves the level for the scene of level 43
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
            gLevelReturn.ret_6[i] = entry->exit_C[i];
            gLevelReturn.cutscenes[i] = entry->cutscenes[i];
            gLevelReturn.ret_A[i] = entry->exit_12[i];
            gLevelReturn.levelCutscenes[i] = entry->levelCutscenes[i];
        }
        gLevelReturn.ret_E = entry->exit_16;
        gLevelReturn.entrance = entry->entrance;
        gLeaveRequest = 1;
    }
}

/* @implements 0x8006DA0C us gameGetMode
   WHAT IT DOES: what is running
   HOW: reads it
   WAITS: no
   entry: nothing; exit: -1 the start, 0 a race, 1 a menu */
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
   WAITS: no
   entry: the menu, the level behind it, its cutscene; exit: the menu runs */
void gameOpenMenu(s32 menu, s32 level, s32 cutscene) {
    buffersMake();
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
   WAITS: no
   entry: level, players less one or -1, entrance, vehicle, cutscene; exit: it runs */
void menuLoadScene(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene) {
    memSetFreeDelay(0);
    cameraInit();
    textboxInit();
    levelLoad(level, players, entrance, vehicle, cutscene);
    hudInit(cameraGetLayout());
    particlesInit(4, 4, 110, 48, 32);
    nodesInit();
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
   entry: the tick's length; exit: the display list */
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
   WAITS: no
   entry: the tick's length; exit: the menu drawn, or a level or another menu begun */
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
        frameDropList();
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
        frameDropList();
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
        frameDropList();
        gGameMode = MODE_RACE;
        gameStartLevel(answer, -1, gNextVehicle);
        if (gGameState->newGame && !menuIsTracksMode()) {
            musicUnlock();
            gGameState->newGame = FALSE;
        }
    }
}

/* menuLeaveToTitle: from any menu to the title: what the menu and the scene behind it have loaded is given back */
void menuLeaveToTitle(void) {
    pauseScreenAtTitle();
    soundCancelDelayed();
    textboxCancelDelayed();
    menuCloseOpen();
    sceneLoadCancel();
    menuChangeScene(NONE, NONE, 0);
    levelStackClear();
    gTrophyWorld = 0;
    gLeaveRequest = 0;
    gLoadRequest = FALSE;
    gPaused = FALSE;
    gAfterRace = FALSE;
    gameOpenMenu(0, NONE, 0);
}

/* @implements 0x8006E2E8 us menuChangeScene
   WHAT IT DOES: puts another level behind the menu
   HOW: frees the one there is; -1 leaves nothing there
   WAITS: no
   entry: the level or -1, players less one or -1, cutscene; exit: gMenuKeepsScene 1 when there is
   none */
void menuChangeScene(s32 level, s32 players, s32 cutscene) {
    if (!gMenuKeepsScene) {
        menuFreeScene();
        if (!sceneLoadPending()) {
            frameDropList();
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
   HOW: the state and its arrays, by how many levels and worlds there are
   WAITS: no
   entry: nothing; exit: gGameState, gSaveRequests */
void gameStateInit(void) {
    s32 vehicle;
    s32 worlds;
    s32 levels;

    levelListInit();
    menuControllersReset();
    levelGetCounts(&levels, &worlds);
    gGameState = memAllocSafe(sizeof(GameState), COLOUR_STATE);
    gGameState->courseFlags = memAllocSafe(levels * sizeof(s32), COLOUR_STATE);
    gGameState->balloons = memAllocSafe(worlds * sizeof(s16), COLOUR_STATE);
    for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
        gGameState->recordsA[vehicle] = memAllocSafe(levels * sizeof(u16), COLOUR_STATE);
        gGameState->recordsB[vehicle] = memAllocSafe(levels * sizeof(u16), COLOUR_STATE);
        gGameState->recordsC[vehicle] = memAllocSafe(levels * sizeof(u16), COLOUR_STATE);
        gGameState->recordsD[vehicle] = memAllocSafe(levels * sizeof(u16), COLOUR_STATE);
    }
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
        gGameState->racers[i].stp_7 = 0;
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
    const LevelHeader *header;
    const u16 (*times)[VEHICLES][4];

    levelGetCounts(&levels, &worlds);
    times = assetGet(ASSET_FIRST_TIMES);
    for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
        for (level = 0; level < levels; level++) {
            if (levelIsBonus(level)) {
                header = packFile(PACK_LEVEL_HEADER, level);
                if (which & 1) {
                    state->recordsA[vehicle][level] = namePack("DKR", 3);
                    state->recordsB[vehicle][level] = header->firstLap[vehicle];
                }
                if (which & 2) {
                    state->recordsC[vehicle][level] = namePack("DKR", 3);
                    state->recordsD[vehicle][level] = header->firstRace[vehicle];
                }
                continue;
            }
            if (which & 1) {
                state->recordsA[vehicle][level] = times[level][vehicle][3];
                state->recordsB[vehicle][level] = times[level][vehicle][2];
            }
            if (which & 2) {
                state->recordsC[vehicle][level] = times[level][vehicle][1];
                state->recordsD[vehicle][level] = times[level][vehicle][0];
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
    state->gst_A = 0;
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
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_TIMES_READ;
}

/* @implements 0x8006EB40 us saveRequestLapsRead
   WHAT IT DOES: asks for bit 1's part of the times to be read
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests (unreached) */
void saveRequestLapsRead(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_LAPS_READ;
}

/* @implements 0x8006EB5C us saveRequestBothRead
   WHAT IT DOES: asks for all the times to be read
   HOW: both bits
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestBothRead(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_TIMES_READ | SAVE_LAPS_READ;
}

/* @implements 0x8006EB78 us saveRequestGameRead
   WHAT IT DOES: asks for an adventure to be read
   HOW: the slot goes into bits 8 and 9
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameRead(s32 slot) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests &= ~0x300;
    gSaveRequests = gSaveRequests | SAVE_GAME_READ | ((slot & 3) << 8);
}

/* @implements 0x8006EBA8 us saveRequestAllRead
   WHAT IT DOES: asks for all three adventures to be read
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestAllRead(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_ALL_READ;
}

/* @implements 0x8006EBC4 us saveRequestTimesWrite
   WHAT IT DOES: asks for bit 4's part of the times to be written
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestTimesWrite(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_TIMES_WRITE;
}

/* @implements 0x8006EBE0 us saveRequestLapsWrite
   WHAT IT DOES: asks for bit 5's part of the times to be written
   HOW: a bit for joypadRead
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestLapsWrite(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_LAPS_WRITE;
}

/* @implements 0x8006EBFC us saveRequestBothWrite
   WHAT IT DOES: asks for all the times to be written
   HOW: both bits
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestBothWrite(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_TIMES_WRITE | SAVE_LAPS_WRITE;
}

/* @implements 0x8006EC18 us saveRequestGameWriteAlways
   WHAT IT DOES: asks for the adventure to be written
   HOW: the slot goes into bits 10 and 11
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameWriteAlways(s32 slot) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests &= ~0xC00;
    gSaveRequests = gSaveRequests | SAVE_GAME_WRITE | ((slot & 3) << 10);
}

/* @implements 0x8006EC48 us saveRequestGameWrite
   WHAT IT DOES: asks for the adventure to be written, when one is being played
   HOW: only in a level and not when tracks are raced on their own
   WAITS: no
   entry: the slot; exit: gSaveRequests */
void saveRequestGameWrite(s32 slot) {
    if (netRaceIsOn()) {
        return;
    }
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
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests = ((slot & 3) << 10) | SAVE_GAME_ERASE;
}

/* @implements 0x8006ECC4 us saveRequestOptionsRead
   WHAT IT DOES: asks for the options to be read
   HOW: bit 8 for joypadRead: the same bit as an adventure's slot
   WAITS: no
   entry: nothing; exit: gSaveRequests (unreached) */
void saveRequestOptionsRead(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_OPTIONS_READ;
}

/* @implements 0x8006ECE0 us saveRequestOptionsWrite
   WHAT IT DOES: asks for the options to be written
   HOW: bit 9 for joypadRead: the same bit as an adventure's slot
   WAITS: no
   entry: nothing; exit: gSaveRequests */
void saveRequestOptionsWrite(void) {
    if (netRaceIsOn()) {
        return;
    }
    gSaveRequests |= SAVE_OPTIONS_WRITE;
}

/* @implements 0x8006ECFC us buffersMake
   WHAT IT DOES: begins the display list again, for a level or menu that starts
   HOW: the buffers are as large for one player as for four
   WAITS: no
   entry: nothing; exit: the pointers at the start of this tick's buffers */
void buffersMake(void) {
    frameDropList();
}

/* @implements 0x8006EFDC us buffersInit
   WHAT IT DOES: makes the buffers for display list, matrices, vertices and triangles
   HOW: two of each, used in turn, with room for more than any view can ask for; the display list's
   are made by frameMakeRoom, which knows the window
   WAITS: no
   entry: nothing; exit: the buffers */
void buffersInit(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gMtxBuffers[i] = memAllocOutside(gMtxCounts[3] * BUFFER_ROOM * sizeof(Mtx), COLOUR_BUFFERS);
        gVertexBuffers[i] = memAllocOutside(gVertexCounts[3] * BUFFER_ROOM * sizeof(Vertex), COLOUR_BUFFERS);
        gTriangleBuffers[i] = memAllocOutside(gTriangleCounts[3] * TRIANGLE_ROOM * sizeof(Triangle), COLOUR_BUFFERS);
    }
    for (gFrameIndex = 1; gFrameIndex >= 0; gFrameIndex--) {
        frameMakeRoom();
    }
    gFrameIndex = 0;
}

/* @implements 0x8006F140 us exitStart
   WHAT IT DOES: leaves the level in a while
   HOW: 40 sixtieths of a second, or longer with a slower fade for the kinds 3 and 4, or at once for 0
   WAITS: no
   entry: the kind of fade; exit: gExitTimer unless it already ran */
void exitStart(s32 kind) {
    if (gExitTimer == 0) {
        gExitTimer = EXIT_FRAMES;
        gExitKind = 0;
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
   WHAT IT DOES: starts the level again in 40 sixtieths of a second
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
   WHAT IT DOES: goes to the trophy race's rankings in 40 sixtieths of a second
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
   WHAT IT DOES: goes to a level in 40 sixtieths of a second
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
   WHAT IT DOES: keeps the picture on the screen while the scene changes
   HOW: the list being built is not shown; the time is one of the console's frames
   WAITS: no
   entry: nothing; exit: gSkipFrames */
void frameKeepPicture(void) {
    gSkipFrames = tickCount(1);
}

/* DKR_CHARACTERS=character[,character...]: who races, the players first, however the run begins */
static void introCharacters(void) {
    const char *next;
    s32 i;

    next = getenv("DKR_CHARACTERS");
    for (i = 0; next != NULL && i < MAX_RACERS; i++) {
        gRacerCharacters[i] = atoi(next);
        next = strchr(next, ',');
        next = next != NULL ? next + 1 : NULL;
    }
}

/* DKR_START=level[,players[,vehicle[,cutscene[,entrance]]]]: the level the run begins with instead of
   the company screens, set up as the menus do: a race or a challenge as in the tracks mode, any other
   level as in an adventure; "film": the film a new game begins with, and what follows it. FALSE without it */
static s32 introStartLevel(void) {
    const char *start;
    s32 level;
    s32 players;
    s32 vehicle;
    s32 i;

    start = getenv("DKR_START");
    players = 1;
    vehicle = NONE;
    gNextCutscene = CUTSCENE_NONE;
    if (start != NULL && strcmp(start, "film") == 0 && storyIsThere()) {
        gMenuControllers = 1;
        gameStateSetRacers();
        cutsceneMenuSetList(assetGet(ASSET_CUTSCENES), 0, 1, 0, 0, 0);
        gameOpenMenu(MENU_STORY, NONE, 0);
        return TRUE;
    }
    if (start == NULL || sscanf(start, "%d,%d,%d,%d,%d", &level, &players, &vehicle, &gNextCutscene, &gNextEntrance) < 1) {
        return FALSE;
    }
    if (vehicle == NONE) {
        vehicle = levelGetVehicle(level);
    }
    gMenuControllers = players;
    menuSetTracksMode(levelGetRaceType(level) == RACE_NORMAL || (levelGetRaceType(level) & RACE_CHALLENGE));
    for (i = 0; i < players; i++) {
        menuSetVehicleOf(i, vehicle);
    }
    gNextVehicle = vehicle;
    gameStateSetRacers();
    gGameState->newGame = FALSE;
    gGameMode = MODE_RACE;
    gameStartLevel(players, level, vehicle);
    return TRUE;
}

/* @implements 0x8006F43C us introUpdate
   WHAT IT DOES: waits eight of the console's frames, then the company screens
   HOW: remembers whether start was held on any joypad
   WAITS: no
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
    if (gIntroCount >= tickCount(INTRO_FRAMES)) {
        introCharacters();
    }
    if (gIntroCount >= tickCount(INTRO_FRAMES) && !introStartLevel() && !netTestStart() && !netTestMenu()) {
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
