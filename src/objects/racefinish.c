/* racefinish.c: who is where in a race, who has finished, and what happens when it is over.
 */
#include "game.h"
#include "gamestate.h"
#include "level.h"
#include "testprint.h"

#define RACE_NORMAL 0
#define RACE_KIND_3 3
#define RACE_BOSS 8
#define RACE_CHALLENGE 0x40             /* the bit all battles have */
#define RACE_BATTLE 64
#define RACE_EGGS 66

#define COURSE_WON 2
#define COURSE_COINS_WON 4
#define CAMERA_MODE_FINISH 5
#define TV_TYPE (osTvType)
#define TV_PAL 0
#define BUTTON_A 0x8000
#define FINISH_SEEN 0x40000             /* GameState.cutsceneFlags */
#define PI_STATUS 0x04600010
#define COPY_CHECK 0x574                /* a place in the cartridge's boot code */

extern s32 osTvType;
extern s8 gSharedTurn;
extern s8 gRacersSwapDue;                   /* the second player goes first now */
extern s8 gSharedSecondView;
extern u8 gFadeFinishSkipped[];                 /* screen changes */
extern u8 gFadeFinishStart[];
extern u8 gFadeFinishScene[];
extern s8 gBossRace;
extern s16 gFinishTimer;                /* frames until the finish scene, -1: over */
extern s8 gFinishState;
extern s8 gFinishRacer;                 /* the racer that is taken away next */
extern s8 gFinishWon;
extern s32 gRaceOver;                  /* the race is over */
extern s32 gNextFinishPlace;                  /* the place the next to finish gets */
extern s8 gRaceWon;
extern u32 gFinishSceneTime;
extern s8 gSilverCoinsOut;                   /* the silver coins are out */
extern Object **gRacers;             /* the racers' objects */
extern Object **gRacersByPlace;             /* the same by their places */
extern Object **gRacersByIndex;             /* the same by the players */
extern s32 gRacerCount;                  /* how many */
extern u8 gTimeTrial;                   /* time trial */
extern s8 gChallenge;

void musicPlay(u8 music);
void soundPlay(u16 soundId, void **handle);
void soundStop(void *sound);
void soundStopLooped(void);
void vehicleSoundFree(Object *obj);
void soundPointStop(void *sound);
void objectFree(Object *obj);
s32 actorsGetSignals(void);
void challengeEnd(s32 kind);
void racerPutAtLastCheckpoint(Object *obj, Racer *racer);
s32 trackSetViewportLayout(s32 layout);
void trackSetBatchFlags(s32 flags);
void rocketSoundsReset(void);
void racerAiCountEggs(Object **racers);
void racersHold(void);
s32 cameraSetLayout(s32 layout);
void cameraSetActive(s32 player);
Camera *cameraGetPlayer(void);
u16 joypadNew(s32 player);
u8 levelGetType(void);
LevelHeader *levelGetHeader(void);
void levelPush(s32 level, s32 entrance, s32 vehicle, s32 cutscene);
s32 gameGetMode(void);
GameState *gameStateGet(void);
void exitStart(s32 kind);
void gameHoldPause(s8 frames);
void racersSwap(void);
void postRaceInit(s32 won, s32 delay);
s32 trophyRaceWorld(void);
s32 menuIsTracksMode(void);
s32 menuPlayerCount(void);
s32 menuIsTwoPlayerAdventure(void);
void hudStopSounds(void);
void hudHide(s32 on);
void hudSetOn(s32 on);
s32 transitionActive(void);
s32 transitionBegin(void *change);

void timesUpdateRecords(void);
void cutsceneSetId(s32 id);
void cutsceneInit(void);
s32 raceMarkWon(GameState *state);
void finishStart(s32 won);

/* @implements 0x80019808 us raceUpdatePlaces
   WHAT IT DOES: each frame puts the racers in order, notes who finishes, and ends the race when all
   players are done
   HOW: in a battle one is out when it has no bananas or balloons left; the rest are ranked by their
   score at the end. In a race the order is by checkpoints passed, then by the way to the next one,
   and those who finished keep their places. At the end it sets the next start order, counts a win
   and starts either the results or the winning scene
   WAITS: no
   entry: frames; exit: each racer's place, the list by places, the game state
   note: an unexpected word in the boot code takes the win away */
void raceUpdatePlaces(s32 updateRate) {
    s32 i;
    s32 place;                  /* also counts the racers at the end of a battle */
    s32 j;                      /* also the tune, a place, all buttons */
    s16 oldPlace;
    s16 bestScore;
    u32 status;
    s16 players;
    s16 playersDone;
    s16 finished;
    s16 best;
    Racer *racer;
    Racer *other;
    Racer *racers[4];
    GameState *state;
    LevelHeader *header;
    Object *obj;
    s8 scores[4];
    s8 trophyWon;
    s8 tampered;
    s8 found;
    Camera *camera;

    header = levelGetHeader();
    state = gameStateGet();
    playersDone = 0;
    players = 0;
    finished = 0;
    if (header->raceType != RACE_NORMAL && header->raceType != RACE_KIND_3 && header->raceType != RACE_BOSS) {
        if (header->raceType & RACE_CHALLENGE) {
            if (header->raceType == RACE_EGGS) {
                racerAiCountEggs(gRacers);
            }
            if (gRaceOver == 0) {
                for (i = 0; i < gRacerCount; i++) {
                    racers[i] = gRacers[i]->data.racer;
                    if (header->raceType == RACE_BATTLE) {
                        if (racers[i]->bananas <= 0 && racers[i]->finished == 0) {
                            racers[i]->finished = 1;
                            racers[i]->balloonUses = 0;
                            vehicleSoundFree(gRacers[i]);
                            gRacers[i]->trans.flags |= 0x4000;
                            gRacers[i]->interaction->flags = 0;
                            racers[i]->finishPlace = 5 - gNextFinishPlace;
                            gNextFinishPlace++;
                        }
                    }
                    if (racers[i]->playerIndex != -1) {
                        if (racers[i]->finished != 0) {
                            playersDone++;
                        }
                        players++;
                    }
                    if (racers[i]->finished != 0) {
                        finished++;
                        if (racers[i]->finishPlace == 0) {
                            racers[i]->finishPlace = gNextFinishPlace;
                            gNextFinishPlace++;
                        }
                    }
                }
                if ((header->raceType != RACE_BATTLE && finished > 0) || (players == 1 && playersDone == 1)
                    || (players >= 2 && playersDone >= players) || finished >= 3) {
                    for (i = 0; i < gRacerCount; i++) {
                        if (header->raceType == RACE_BATTLE) {
                            scores[i] = 10 - racers[i]->bananas;
                        } else {
                            scores[i] = racers[i]->lap;
                            if (header->raceType == RACE_EGGS) {
                                scores[i] *= 3;
                                if (racers[i]->eggsInNest != 0) {
                                    scores[i] += 2;
                                } else if (racers[i]->heldObject != NULL) {
                                    scores[i]++;
                                }
                            }
                        }
                        if (scores[i] > 10) {
                            scores[i] = 10;
                        }
                        if (scores[i] < 0) {
                            scores[i] = 0;
                        }
                    }
                    do {
                        best = -1;
                        bestScore = -1;
                        for (i = 0; i < gRacerCount; i++) {
                            if (racers[i]->finished == 0 && scores[i] >= bestScore) {
                                bestScore = scores[i];
                                best = i;
                            }
                        }
                        if (best != -1) {
                            if (header->raceType == RACE_BATTLE) {
                                racers[best]->finishPlace = 5 - gNextFinishPlace;
                            } else {
                                racers[best]->finishPlace = gNextFinishPlace;
                            }
                            gNextFinishPlace++;
                            racers[best]->finished = 1;
                        }
                    } while (best != -1);
                    i = 0;
                    gRacersSwapDue = 0;
                    if (menuIsTracksMode() == 0
                        && (racers[0]->finishPlace == 1 || (menuIsTwoPlayerAdventure() && racers[1]->finishPlace == 1))) {
                        if (!(state->courseFlags[state->level] & COURSE_WON)) {
                            state->courseFlags[state->level] |= COURSE_WON;
                            i = state->ttAmuletPieces + 1;
                            if (i > 4) {
                                i = 4;
                            }
                            state->ttAmuletPieces = i;
                        }
                    }
                    for (place = 0; place < MAX_RACERS; place++) { state->racers[place].startPosition = -1; }
                    j = 62;
                    for (place = 0; place < gRacerCount; place++) {
                        if (racers[place]->playerIndex != -1 && racers[place]->finishPlace == 1) {
                            j = 61;
                        }
                        state->racers[place].startPosition = racers[place]->finishPlace - 1;
                    }
                    musicPlay(j);
                    j = 4;
                    for (place = 0; place < MAX_RACERS; place++) {
                        if (state->racers[place].startPosition == -1) {
                            state->racers[place].startPosition = j;
                            j++;
                        }
                    }
                    gRacersSwapDue = 0;
                    if (menuIsTwoPlayerAdventure() && state->racers[1].startPosition < state->racers[0].startPosition) {
                        gRacersSwapDue = 1;
                    }
                    if (i == 0) {
                        if (menuIsTwoPlayerAdventure()) {
                            if (gRacersSwapDue) {
                                gRacersSwapDue = 0;
                                racersSwap();
                                if (gSharedTurn) {
                                    gSharedSecondView = 1;
                                }
                            } else if (gSharedTurn) {
                                gSharedSecondView = 1;
                            }
                        }
                        postRaceInit(0, 30);
                    } else {
                        levelPush(-1, 0, 0, 0);
                        levelPush(44, 0, -1, state->ttAmuletPieces - 1);
                        finishStart(1);
                    }
                    gRaceOver = 1;
                }
            }
        }
        return;
    }
    i = 0;
    do {
        racer = gRacers[i]->data.racer;
        place = 1;
        oldPlace = racer->racePlace;
        j = 0;
        do {
            if (j != i) {
                other = gRacers[j]->data.racer;
                if (racer->finished == 0 && other->finished != 0) {
                    place++;
                } else if (racer->checkpointsPassed < other->checkpointsPassed) {
                    place++;
                } else if (racer->checkpointsPassed == other->checkpointsPassed) {
                    if (other->checkpointDistance < racer->checkpointDistance) {
                        place++;
                    }
                    if (racer->checkpointDistance == other->checkpointDistance && i < j) {
                        place++;
                    }
                }
            }
            j++;
        } while (j < gRacerCount);
        racer->racePlace = place;
        if (racer->lap < header->laps) {
            if (oldPlace == racer->racePlace) {
                if (racer->placeSteadyCount < 2) {
                    if (racer->vehicle != 4) {
                        racer->placeSteadyCount++;
                    }
                } else if (racer->racePlace != racer->place) {
                    racer->placeChangeTime = 10;
                    racer->place = racer->racePlace;
                }
            } else {
                racer->placeSteadyCount = 0;
            }
        }
        i++;
    } while (i < gRacerCount);
    i = 0;
    do {
        racer = gRacers[i]->data.racer;
        if (racer->lap >= header->laps && racer->finished == 0) {
            if (gameGetMode() != 4) {
                racer->finished = 1;
                racer->finishPlace = gNextFinishPlace;
                if (gNextFinishPlace == 1 && racer->playerIndex == -1) {
                    soundPlay(572, NULL);
                }
                gNextFinishPlace++;
            }
        }
        if (racer->playerIndex != -1) {
            players++;
            if (racer->finished != 0) {
                playersDone++; finished++;
            }
        } else if (racer->finished != 0) {
            finished++;
        }
        i++;
    } while (i < gRacerCount);
    i = 0;
    do {
        gRacersByPlace[i] = NULL;
        i++;
    } while (i < gRacerCount);
    i = 0;
    do {
        obj = gRacers[i];
        racer = obj->data.racer;
        if (racer->finished != 0) {
            place = racer->finishPlace - 1;
        } else {
            place = racer->racePlace - 1;
        }
        gRacersByPlace[place] = obj;
        i++;
    } while (i < gRacerCount);
    i = 0;
    do {
        found = FALSE;
        for (j = 0; j < gRacerCount; j++) {
            if (gRacersByPlace[j] == gRacers[i]) {
                found = TRUE;
                j = gRacerCount;
            }
        }
        if (!found) {
            testPrint("RO error %d!!\n", i);
            for (j = 0; j < gRacerCount; j++) {
                if (gRacersByPlace[j] == NULL) {
                    gRacersByPlace[j] = gRacers[i];
                    j = gRacerCount;
                }
            }
        }
        i++;
    } while (i < gRacerCount);
    j = 0;
    for (i = 0; i < 4; i++) {
        j |= joypadNew(i);
    }
    if (gChallenge != 0 && playersDone != 0) {
        challengeEnd(0);
    } else if (gBossRace != 0 && finished != 0) {
        racer = gRacers[0]->data.racer;
        if (racer->finished == 0) {
            racer->finished = 1;
            racer->finishPlace = gNextFinishPlace;
            gNextFinishPlace++;
        }
    } else if (gRaceOver == 0) {
        trophyWon = FALSE;
        if (menuIsTwoPlayerAdventure() && playersDone > 0 && trophyRaceWorld() == 0 && raceMarkWon(state)) {
            trophyWon = TRUE;
        }
        if (playersDone == players || (players >= 2 && finished >= gRacerCount - 1) || trophyWon) {
            if (playersDone != players) {
                i = 0;
                do {
                    racer = gRacersByPlace[i]->data.racer;
                    if (racer->finished == 0) {
                        if (racer->playerIndex >= 0) {
                            cameraSetActive(racer->playerIndex);
                            camera = cameraGetPlayer();
                            camera->mode = CAMERA_MODE_FINISH;
                        }
                        racer->finished = 1;
                        racer->finishPlace = gNextFinishPlace;
                        gNextFinishPlace++;
                    }
                    i++;
                } while (i < gRacerCount);
            }
            tampered = FALSE;
            status = IO_READ(PI_STATUS);
            while (status & 3) {
                status = IO_READ(PI_STATUS);
            }
            if ((*(u32 *) (0xB0000000 + COPY_CHECK) & 0xFFFF) != 27655) {
                tampered = TRUE;
            }
            if (gTimeTrial == 0) {
                i = 0;
                do {
                    racer = gRacersByPlace[i]->data.racer;
                    place = racer->racerIndex;
                    state->racers[place].startPosition = i;
                    i++;
                } while (i < gRacerCount);
            }
            gRacersSwapDue = 0;
            if (menuIsTwoPlayerAdventure() && state->racers[1].startPosition < state->racers[0].startPosition) {
                gRacersSwapDue = 1;
            }
            racer = gRacersByPlace[0]->data.racer;
            gRaceWon = 0;
            if ((state->playerCount == 1 || menuIsTwoPlayerAdventure()) && racer->playerIndex != -1
                && menuIsTracksMode() == 0 && trophyRaceWorld() == 0) {
                gRaceWon = 1;
            }
            i = FALSE;
            if (gRaceWon != 0 && !trophyWon) {
                i = raceMarkWon(state);
            }
            if (trophyWon) {
                gRaceWon = 1;
                i = TRUE;
            }
            if (tampered) {
                i = FALSE;
                gRaceWon = 0;
            }
            if (!i) {
                if (menuIsTwoPlayerAdventure()) {
                    if (gRacersSwapDue) {
                        gRacersSwapDue = 0;
                        racersSwap();
                        if (gSharedTurn) {
                            gSharedSecondView = 1;
                        }
                    } else if (gSharedTurn) {
                        gSharedSecondView = 1;
                    }
                }
                postRaceInit(gRaceWon, 30);
            } else {
                state->balloons[state->world]++;
                if (state->world != 0) {
                    state->balloons[0]++;
                }
                finishStart(1);
            }
            gRaceOver = -1;
            if (menuPlayerCount() == 1) {
                timesUpdateRecords();
            }
        }
    }
}

/* @implements 0x8001A7D8 us raceMarkWon
   WHAT IT DOES: notes in the adventure that the course was won, the first time or with all silver
   coins
   HOW: only when a player came first and it is no time trial; the coins need 8
   WAITS: no
   entry: the game state; exit: whether something new was won, also in gRaceWon */
s32 raceMarkWon(GameState *state) {
    Racer *racer;

    racer = gRacersByPlace[0]->data.racer;
    if (racer->playerIndex == -1) {
        return FALSE;
    }
    gRaceWon = 0;
    if (!(state->courseFlags[state->level] & COURSE_WON)) {
        if (gTimeTrial == 0) {
            gRaceWon = 1;
            state->courseFlags[state->level] |= COURSE_WON;
        }
    } else if (gSilverCoinsOut != 0 && racer->silverCoins >= 8 && gTimeTrial == 0) {
        gRaceWon = 1;
        state->courseFlags[state->level] |= COURSE_COINS_WON;
    }
    return gRaceWon;
}

/* @implements 0x8001A8D4 us finishStart
   WHAT IT DOES: starts the scene after a won race
   HOW: 300 frames from now
   WAITS: no
   entry: kept in gFinishWon; exit: the timer and state set */
void finishStart(s32 won) {
    gFinishTimer = 300;
    gFinishState = 0;
    gFinishWon = won;
}

/* @implements 0x8001A8F4 us finishUpdate
   WHAT IT DOES: runs the scene after a won race step by step
   HOW: state 0 waits, then stops all sounds and puts the winner first; 1 takes the other racers away,
   one each frame; 2 makes the winner ready and starts cutscene 10; 3 opens the screen; 4 shows the
   scene until it ends or a player who saw it before presses A
   WAITS: no
   entry: frames; exit: the state, the racers, the screen */
void finishUpdate(s32 updateRate) {
    s32 i;                      /* in the end whether A was pressed */
    Racer *racer;
    Object *obj;
    s32 winner;
    s32 oldTimer;
    s32 limit;
    GameState *state;

    gameHoldPause(1);
    oldTimer = gFinishTimer;
    gFinishTimer -= updateRate;
    if (gFinishTimer <= 0) {
        gFinishTimer = -1;
    }
    if (oldTimer > 50 && gFinishTimer <= 50) {
        transitionBegin(gFadeFinishStart);
    }
    winner = 0;
    if (gFinishState == 0 && gFinishTimer == -1) {
        for (i = 0; i < gRacerCount; i++) {
            racer = gRacers[i]->data.racer;
            racer->itemTarget = NULL;
            if (racer->playerIndex != -1 && racer->finishPlace == 1) {
                winner = i;
            }
            if (racer->magnetSound != NULL) {
                soundStop(racer->magnetSound);
            }
            if (racer->shieldSound != NULL) {
                soundPointStop(racer->shieldSound);
            }
        }
        obj = gRacers[0];
        gRacers[0] = gRacers[winner];
        gRacers[winner] = obj;
        vehicleSoundFree(gRacers[0]);
        hudStopSounds();
        rocketSoundsReset();
        soundStopLooped();
        if (menuIsTwoPlayerAdventure()) {
            trackSetViewportLayout(0);
            cameraSetLayout(0);
            obj = gRacersByIndex[0];
            racer = gRacers[0]->data.racer;
            gRacersByIndex[0] = gRacers[0];
            gRacersByIndex[1] = obj;
            if (gRacersSwapDue) {
                gRacersSwapDue = 0;
                racersSwap();
                racer->playerIndex = 0;
            }
        }
        gFinishRacer = gRacerCount;
        gFinishState = 1;
    }
    if (gFinishState == 1) {
        hudSetOn(0);
        gFinishRacer--;
        if (gFinishRacer > 0) {
            i = 0;
            while (i < gRacerCount && gRacersByPlace[i] != gRacers[gFinishRacer]) {
                i++;
            }
            if (i < gRacerCount) {
                for (; i < gRacerCount - 1; i++) {
                    gRacersByPlace[i] = gRacersByPlace[i + 1];
                }
            }
            objectFree(gRacers[gFinishRacer]);
            gRacers[gFinishRacer] = NULL;
            gRacerCount--;
        } else {
            gFinishState = 2;
        }
    }
    if (gFinishState == 2) {
        obj = gRacers[0];
        racer = obj->data.racer;
        racerPutAtLastCheckpoint(obj, racer);
        racer->finished = 0;
        gFinishState = 3;
        cutsceneSetId(10);
        gFinishSceneTime = 0;
        cutsceneInit();
    }
    if (gFinishState == 3) {
        transitionBegin(gFadeFinishScene);
        gFinishState = 4;
        trackSetBatchFlags(1);
    }
    if (gFinishState == 4) {
        trackSetBatchFlags(1);
        racersHold();
        if (!(levelGetType() & RACE_CHALLENGE)) {
            if (TV_TYPE == TV_PAL) {
                limit = 415;
            } else {
                limit = 540;
            }
            gFinishSceneTime += updateRate;
            if (gFinishSceneTime < limit) {
                hudHide(1);
            } else {
                hudSetOn(1);
            }
        }
        i = joypadNew(0) & BUTTON_A;
        state = gameStateGet();
        if (!(state->cutsceneFlags & FINISH_SEEN)) {
            i = 0;
        }
        if (actorsGetSignals() != 0 || (i && transitionActive() == 0)) {
            if (i) {
                transitionBegin(gFadeFinishSkipped);
            }
            exitStart(2);
            gFinishState = 5;
            state->cutsceneFlags |= FINISH_SEEN;
        }
    }
}

/* @implements 0x8001AE44 us finishGetTimer
   WHAT IT DOES: frames until the scene after a won race
   HOW: gFinishTimer
   WAITS: no
   entry: nothing; exit: the frames, 0: none, -1: it runs */
s16 finishGetTimer(void) {
    return gFinishTimer;
}

/* @implements 0x8001AE54 us finishGetSceneTime
   WHAT IT DOES: frames the scene after a won race has run
   HOW: gFinishSceneTime
   WAITS: no
   entry: nothing; exit: the frames */
s32 finishGetSceneTime(void) {
    return gFinishSceneTime;
}
