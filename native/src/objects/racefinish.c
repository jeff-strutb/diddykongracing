/* racefinish.c: who is where in a race, who has finished, and what happens when it is over.
 */
#include "game.h"
#include "gamestate.h"
#include "level.h"
#include "netrace.h"

#define RACE_NORMAL 0
#define RACE_KIND_3 3
#define RACE_BOSS 8
#define RACE_CHALLENGE 0x40             /* the bit all battles have */
#define RACE_BATTLE 64
#define RACE_EGGS 66

#define COURSE_WON 2
#define COURSE_COINS_WON 4
#define CAMERA_MODE_FINISH 5
#define BUTTON_A 0x8000
#define FINISH_SEEN 0x40000             /* GameState.cutsceneFlags */
#define PLACE_STEADY 2                  /* thirtieths of a second a place is held before it is shown */

extern s8 gSharedTurn;
extern s8 gRacersSwapDue;                   /* the second player goes first now */
extern s8 gSharedSecondView;
extern Transition gFadeFinishSkipped;           /* screen changes */
extern Transition gFadeFinishStart;
extern Transition gFadeFinishScene;
extern s8 gBossRace;
extern s16 gFinishTimer;                /* ticks until the finish scene, -1: over */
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

/* @draft 0x80019808 us raceUpdatePlaces
   WHAT IT DOES: each tick puts the racers in order, notes who finishes, and ends the race when all
   players are done
   HOW: in a battle one is out when it has no bananas or balloons left; the rest are ranked by their
   score at the end. In a race the order is by checkpoints passed, then by the way to the next one,
   and those who finished keep their places. At the end it sets the next start order, counts a win
   and starts either the results or the winning scene
   WAITS: no
   entry: ticks; exit: each racer's place, the list by places, the game state */
void raceUpdatePlaces(s32 updateRate) {
    s32 i;
    s32 place;                  /* also counts the racers at the end of a battle */
    s32 j;                      /* also the tune, a place, all buttons */
    s32 oldPlace;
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
    s8 found;
    s16 bestScore;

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
                        if (racers[place]->playerIndex != -1 && racers[place]->finishPlace == 1
                            && (!netRaceIsOn() || racers[place]->playerIndex == netRaceLocal())) {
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
                if (racer->placeSteadyCount < tickCount(PLACE_STEADY)) {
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
                            cameraGetPlayer()->mode = CAMERA_MODE_FINISH;
                        }
                        racer->finished = 1;
                        racer->finishPlace = gNextFinishPlace;
                        gNextFinishPlace++;
                    }
                    i++;
                } while (i < gRacerCount);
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
   HOW: 300 ticks from now
   WAITS: no
   entry: kept in gFinishWon; exit: the timer and state set */
void finishStart(s32 won) {
    gFinishTimer = 300;
    gFinishState = 0;
    gFinishWon = won;
}

/* takes a racer that is about to be freed out of a list of racers. The cartridge left it in
   gRacersByIndex, whose first gRacerCount the sounds and the race display go on to read */
static void racerUnlist(Object **list, Object *gone) {
    s32 i;

    i = 0;
    while (i < gRacerCount && list[i] != gone) {
        i++;
    }
    for (; i < gRacerCount - 1; i++) {
        list[i] = list[i + 1];
    }
}

/* @implements 0x8001A8F4 us finishUpdate
   WHAT IT DOES: runs the scene after a won race step by step
   HOW: state 0 waits, then stops all sounds and puts the winner first; 1 takes the other racers away,
   one each thirtieth of a second; 2 makes the winner ready and starts cutscene 10; 3 opens the screen; 4 shows the
   scene until it ends or a player who saw it before presses A
   WAITS: no
   entry: ticks; exit: the state, the racers, the screen */
void finishUpdate(s32 updateRate) {
    s32 i;                      /* in the end whether A was pressed */
    Racer *racer;
    Object *obj;
    s32 winner;
    s32 oldTimer;
    GameState *state;

    gameHoldPause(1);
    oldTimer = gFinishTimer;
    gFinishTimer -= updateRate;
    if (gFinishTimer <= 0) {
        gFinishTimer = -1;
    }
    if (oldTimer > 50 && gFinishTimer <= 50) {
        transitionBegin(&gFadeFinishStart);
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
    if (gFinishState == 1 && gTickWhole) {
        hudSetOn(0);
        gFinishRacer--;
        if (gFinishRacer > 0) {
            racerUnlist(gRacersByPlace, gRacers[gFinishRacer]);
            racerUnlist(gRacersByIndex, gRacers[gFinishRacer]);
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
        cameraMarkCut(-1);
        racer->finished = 0;
        gFinishState = 3;
        cutsceneSetId(10);
        gFinishSceneTime = 0;
        cutsceneInit();
    }
    if (gFinishState == 3) {
        transitionBegin(&gFadeFinishScene);
        gFinishState = 4;
        trackSetBatchFlags(1);
    }
    if (gFinishState == 4) {
        trackSetBatchFlags(1);
        racersHold();
        if (!(levelGetType() & RACE_CHALLENGE)) {
            gFinishSceneTime += updateRate;
            if (gFinishSceneTime < 540) {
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
                transitionBegin(&gFadeFinishSkipped);
            }
            exitStart(2);
            gFinishState = 5;
            state->cutsceneFlags |= FINISH_SEEN;
        }
    }
}

/* @implements 0x8001AE44 us finishGetTimer
   WHAT IT DOES: ticks until the scene after a won race
   HOW: gFinishTimer
   WAITS: no
   entry: nothing; exit: the ticks, 0: none, -1: it runs */
s16 finishGetTimer(void) {
    return gFinishTimer;
}

/* @implements 0x8001AE54 us finishGetSceneTime
   WHAT IT DOES: ticks the scene after a won race has run
   HOW: gFinishSceneTime
   WAITS: no
   entry: nothing; exit: the ticks */
s32 finishGetSceneTime(void) {
    return gFinishSceneTime;
}
