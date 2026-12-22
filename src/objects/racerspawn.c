/* racerspawn.c: makes the racers of a level at its starting places, and what the race needs with
 * them: who starts where, the ghosts, the count down.
 */
#include "objectparts.h"

#define COUNTDOWN 80

#define RACE_DEFAULT 0
#define RACE_TIME_TRIAL 5
#define RACE_CUTSCENE_A 6
#define RACE_CUTSCENE_B 7
#define RACE_BOSS 8
#define RACE_CHALLENGE 0x40

#define KIND_START 11
#define KIND_GHOST 58

#define CHARACTERS 10
#define CHARACTER_STAFF_GHOST 8
#define CAR_VEHICLES 5                  /* the first five vehicles have a model for each character */

#define CHEAT_BIG 0x10
#define CHEAT_SMALL 0x20
#define CHEAT_80 0x80

/* a racer's object number: the low byte and the ninth bit in an entry */
#define ENTRY_SIZE(id) ((((id) & 0x100) >> 1) | sizeof(RacerEntry))

extern s16 gStartTurn;
extern s32 gCourseGhostLevel;
extern s8 gRaceIsScene;
extern s16 gGhostVehicle;
extern s16 gGhostCharacter;
extern s8 gGhostIsNew;
extern s8 gSharedTurn;
extern s8 gSharedRace;
extern s8 gSharedSecondView;
extern s16 gRacerObjectIds[];           /* ten characters for each of the first five vehicles */
extern s16 gBossObjectIds[];            /* from vehicle 5 on */
extern s8 gBossRaceVehicles[][2];
extern s8 gSceneCharacters[];
extern s8 gRacersMixed;
extern s8 gRacersJustSpawned;
extern s8 gBossIndex;
extern Object *gGhostObject;
extern s32 gGhostLoadResult;
extern s8 gBossRace;
extern Object *gVehicleChangeRacer;
extern s8 gVehicleChangeDelay;
extern s8 gVehicleChangeTo;
extern s16 gVehicleChangeX;
extern s16 gVehicleChangeY;
extern s16 gVehicleChangeZ;
extern s16 gVehicleChangeYaw;
extern s16 gFinishTimer;
extern s32 gRaceCountdown;
extern s32 gRaceOver;
extern s8 gRaceWon;
extern s8 gStartVehicle;
extern s8 gAirZippersShown;
extern s8 gSilverCoinsOut;
extern Object **gObjects;
extern s32 gObjectCount;
extern s16 gPlayerVehicle;
extern s16 gCourseGhostVehicle;
extern Object **gRacers;
extern Object **gRacersByPlace;
extern Object **gRacersByIndex;
extern s32 gRacerCount;
extern u8 gTimeTrialChosen;
extern u8 gTimeTrial;
extern s8 gIntroSkipState;

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void memSetFreeDelay(s32 frames);
void wardenCallSet(s32 mode);
LevelHeader *levelGetHeader(void);
Camera *cameraGetAll(void);
s32 gameGetMode(void);
GameState *gameStateGet(void);
void *assetGet(s32 asset);
s32 levelIsTimeTrial(void);
void trackSetViewportLayout(s32 a);
s32 levelStackDepth(void);
s32 menuRacerCount(void);
s32 menuVehicleOf(s32 player);
void modelsLimitMotions(s32 a);
s32 menuActiveCodes(void);
void *vehicleSoundNew(s32 character, s32 vehicle);
void bossClimbInit(Object *obj, Racer *racer);
void ghostFreeStaff(void);
void ghostStart(void);
s32 ghostLoad(s32 a);
s32 ghostFits(void);
s32 levelGetId(void);
s32 courseGhostPrepare(s32 level);
void racerUpdate(Object *obj, s32 ticks);
s32 menuIsAdventureTwo(void);
void dialogueSetResult(s32 a);
s32 menuIsTracksMode(void);
void wardenSetGreeting(s32 a);
s32 menuSaveSlot(void);
void saveRequestGameWrite(s32 a);
void rumbleEnable(s32 a);
void levelStartMusic(f32 a);
s32 ghostIsFull(void);
void gameSetVehicle(s32 vehicle);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
s32 raceIsScene(void);
u8 timeTrialIsChosen(void);

/* @draft 0x8000CC7C us racersSpawn
   WHAT IT DOES: makes all racers of a level and sets the race up: who drives what and starts where,
   the ghosts of a time trial, the count down, and the call when enough balloons are won
   HOW: the level's starting places give eight positions; players keep the place they were given
   and the rest are dealt out. Nothing is done in the two kinds of cutscene levels
   WAITS: no
   entry: the vehicle, which entrance, the number of players less one; exit: gRacers and the rest */
void racersSpawn(s32 vehicle, s32 entrance, s32 playerCount) {
    s32 i;
    s32 j;
    s32 players;
    Object *obj;
    Racer *racer;
    s32 cutscene;
    s32 who;
    s32 savedZoom;
    ModelInstance *model;
    s8 *counts;                         /* a number for each character, later the balloons a call needs */
    s8 lastVehicle;
    s8 taken[MAX_RACERS];
    s8 homeless[MAX_RACERS];
    s32 startX[MAX_RACERS];
    s32 startY[MAX_RACERS];
    s32 startZ[MAX_RACERS];
    s32 startAngle[MAX_RACERS];
    s32 flags;
    s32 objectId;
    RacerEntry *entry;
    GameState *state;
    u8 homelessCount;
    StartEntry *start;
    LevelHeader *level;
    Camera *camera;
    s32 k;
    s32 raceType;

    gRacersMixed = FALSE;
    gRaceCountdown = 0;
    gRaceWon = 0;
    gRacerCount = 0;
    gIntroSkipState = 0;
    wardenCallSet(0);
    level = levelGetHeader();
    raceType = *(u8 *) &level->raceType;
    if (*(u8 *) &level->raceType == RACE_CUTSCENE_A || *(u8 *) &level->raceType == RACE_CUTSCENE_B) {
        return;
    }
    if (raceType == RACE_BOSS || (raceType & RACE_CHALLENGE)) {
        gTimeTrial = 0;
        gTimeTrialChosen = 0;
    }
    savedZoom = -1;
    if (timeTrialIsChosen() && raceType == RACE_DEFAULT) {
        camera = cameraGetAll();
        savedZoom = ((u8 *) camera)[0x3B];
        ((u8 *) camera)[0x3B] = 1;
    }
    cutscene = gameGetMode();
    state = gameStateGet();
    counts = assetGet(3);
    gPlayerVehicle = gStartVehicle;
    if (!(state->courseFlags[state->level] & 1)) {
        state->courseFlags[state->level] |= 1;
        gIntroSkipState = 2;
    }
    if (raceType != RACE_DEFAULT) {
        gIntroSkipState = 2;
    }
    for (j = 0; j < MAX_RACERS; j++) {
        startX[j] = 0;
        startY[j] = 0;
        startZ[j] = 0;
    }
    for (j = 0; j < gObjectCount; j++) {
        obj = gObjects[j];
        if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->behaviorId == KIND_START && obj->prop1.i == entrance) {
            if (obj->prop0.i < MAX_RACERS) {
                startX[obj->prop0.i] = obj->trans.x;
                startY[obj->prop0.i] = obj->trans.y;
                startZ[obj->prop0.i] = obj->trans.z;
                startAngle[obj->prop0.i] = obj->trans.yaw;
            }
            start = (StartEntry *) obj->entry;
            if (start->vehicle != -1) {
                vehicle = start->vehicle;
            }
        }
    }
    gStartVehicle = vehicle;
    gPlayerVehicle = gStartVehicle;
    players = playerCount + 1;
    gRacerCount = MAX_RACERS;
    gSharedRace = FALSE;
    if (levelIsTimeTrial()) {
        players = 2;
        gSharedRace = TRUE;
        trackSetViewportLayout(1);
    }
    if (raceType == RACE_TIME_TRIAL) {
        gTimeTrialChosen = 0;
    }
    gTimeTrial = gTimeTrialChosen;
    if (gTimeTrial) {
        raceType = RACE_TIME_TRIAL;
    }
    if (raceType == RACE_TIME_TRIAL || players >= 3) {
        gRacerCount = players;
        if (levelStackDepth() == 0 && gStartTurn != 0) {
            startAngle[0] += gStartTurn;
            gStartTurn = 0;
        }
    } else if (players == 2) {
        gRacerCount = menuRacerCount();
    }
    if (raceType & RACE_CHALLENGE) {
        gRacerCount = 4;
    }
    gBossRace = 0;
    if (raceType == RACE_BOSS) {
        gRacerCount = 2;
        players = 1;
        gBossRace = 1;
    }
    gRaceIsScene = FALSE;
    if (cutscene == 1 && raceType == RACE_DEFAULT) {
        gRacerCount = 6;
        gRaceIsScene = TRUE;
        gBossRace = 2;
    }

    for (i = 0; i < gRacerCount; i++) {
        taken[i] = FALSE;
    }
    homelessCount = 0;
    for (i = 0; i < players; i++) {
        if (SIGNED(state->racers[i].startPosition) < gRacerCount && !taken[SIGNED(state->racers[i].startPosition)]) {
            taken[SIGNED(state->racers[i].startPosition)] = TRUE;
        } else {
            homeless[homelessCount++] = i;
        }
    }
    for (i = players; i < gRacerCount; i++) {
        if (SIGNED(state->racers[i].startPosition) < gRacerCount && !taken[SIGNED(state->racers[i].startPosition)]) {
            taken[SIGNED(state->racers[i].startPosition)] = TRUE;
        } else {
            homeless[homelessCount++] = i;
        }
    }
    for (i = 0; i < homelessCount; i++) {
        for (j = 0; j < gRacerCount; j++) {
            if (!taken[j]) {
                taken[j] = TRUE;
                state->racers[homeless[i]].startPosition = j;
                j = gRacerCount;
            }
        }
    }

    entry = memAllocSafe(sizeof(RacerEntry), COLOUR_ENTRY);
    entry->angle = 0;
    entry->pitch = 0;
    entry->roll = 0;
    if (level->usualVehicle == 0) {
        gAirZippersShown = 0;
    } else {
        gAirZippersShown = 1;
    }
    gBossIndex = SIGNED(level->bossIndex[0]);
    lastVehicle = -1;
    for (i = 0; i < gRacerCount; i++) {
        /* (raceType | 0) is raceType: written so, the constant comes first in the compare */
        if ((raceType | 0) != RACE_TIME_TRIAL && !(raceType & RACE_CHALLENGE) && gBossRace == 0) {
            who = 0;
            j = 0;
            do {
                if (i == SIGNED(state->racers[j].startPosition)) {
                    who = j;
                    j = gRacerCount;
                }
                j++;
            } while (j < gRacerCount);
        } else {
            who = i;
        }
        if (who < players) {
            entry->playerIndex = who;
        } else {
            entry->playerIndex = NO_PLAYER;
        }
        if ((raceType | 0) != RACE_TIME_TRIAL || entry->playerIndex != NO_PLAYER) {
            if (who >= MAX_RACERS); /* a test that left no code */
            flags = SPAWN_LISTED;
            if (gBossRace == 1) {
                if (i == 0) {
                    vehicle = gBossRaceVehicles[gBossIndex][0];
                } else {
                    vehicle = gBossRaceVehicles[gBossIndex][1];
                }
            } else if (gBossRace == 2) {
                vehicle = level->usualVehicle;
            } else if (entry->playerIndex == NO_PLAYER || levelIsTimeTrial()) {
                vehicle = menuVehicleOf(0);
            } else if (players >= 2) {
                vehicle = menuVehicleOf(entry->playerIndex);
            }
            if (gBossRace == 2) {
                objectId = gRacerObjectIds[gSceneCharacters[i] + vehicle * CHARACTERS];
            } else if (vehicle < CAR_VEHICLES) {
                objectId = gRacerObjectIds[SIGNED(state->racers[who].character) + vehicle * CHARACTERS];
            } else {
                objectId = gBossObjectIds[vehicle - CAR_VEHICLES];
            }
            entry->common.objectId = objectId;
            entry->common.size = ENTRY_SIZE(objectId);
            entry->common.x = startX[i];
            entry->common.y = startY[i];
            entry->common.z = startZ[i];
            entry->angle = startAngle[i];
            if (entry->playerIndex == NO_PLAYER) {
                modelsLimitMotions(1);
            }
            if (entry->playerIndex == NO_PLAYER) {
                flags |= SPAWN_NO_MODEL_0;
                if (players >= 2) {
                    flags |= SPAWN_NO_MODEL_1;
                }
            }
            if (entry->playerIndex != NO_PLAYER && players == 1) {
                flags |= SPAWN_ONE_MODEL;
            }
            if (vehicle >= CAR_VEHICLES) {
                flags = SPAWN_LISTED;
                modelsLimitMotions(0);
            }
            obj = objectSpawn(&entry->common, flags);
            obj->trans.yaw = startAngle[i];
            gRacers[i] = obj;
            gRacersByPlace[i] = obj;
            gRacersByIndex[who] = obj;
            racer = obj->data.racer;
            obj->entry = NULL;
            racer->vehicle = vehicle;
            racer->vehicleBefore = vehicle;
            if (lastVehicle != -1 && lastVehicle != vehicle) {
                gRacersMixed = TRUE;
            }
            lastVehicle = vehicle;
            if (racer->vehicle == 2 || racer->vehicle == 7 || racer->vehicle == 8) {
                gAirZippersShown = 1;
            }
            racer->startVehicle = vehicle;
            if (racer->startVehicle < 0 || racer->startVehicle >= 3) {
                racer->startVehicle = 0;
            }
            racer->racerIndex = who;
            racer->characterId = SIGNED(state->racers[who].character);
            if (gBossRace == 2) {
                racer->characterId = gSceneCharacters[i];
            } else {
                racer->characterId = SIGNED(state->racers[who].character);
            }
            if (raceType == RACE_CHALLENGE) {
                racer->bananas = 8;
            } else {
                racer->bananas = 0;
            }
            if ((menuActiveCodes() & CHEAT_80) && !(raceType & RACE_CHALLENGE) && racer->playerIndex != -1) {
                racer->bananas = 10;
            }
            if ((cutscene != 1 || gBossRace == 2) && vehicle < CAR_VEHICLES) {
                racer->vehicleSound = vehicleSoundNew(racer->characterId, racer->vehicle);
            } else {
                racer->vehicleSound = NULL;
            }
            obj->interaction->weight = counts[racer->characterId] + 1;
            switch (racer->vehicle) {
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 11:
                case 12:
                case 13:
                    bossClimbInit(obj, racer);
                    break;
                default:
                    break;
            }
        }
    }

    who = 0;                            /* from here on: the colour of every second one */
    if (raceType != RACE_BOSS) {
        gBossRace = 0;
    }
    if (gBossRace != 0) {
        gRacersMixed = FALSE;
    }
    if (state->playerCount >= 2); /* a test that left no code */
    if (gameGetMode() == 0) {
        for (j = 0; j < gObjectCount; j++) {
            obj = gObjects[j];
            i = obj->header->flags;
            if ((i & 0x20) && gTimeTrial) {
                objectFree(obj);
            } else if ((i & 0x40) && players >= 2) {
                objectFree(obj);
            }
        }
    }
    gCourseGhostLevel = 0;
    ghostFreeStaff();
    gGhostLoadResult = -1;
    if (gTimeTrial && players == 1) {
        ghostStart();
        gGhostLoadResult = ghostLoad(0);
        gGhostIsNew = 0;
        if (gGhostVehicle >= CAR_VEHICLES) {
            gGhostVehicle = 0;
        }
        if (ghostFits()) {
            objectId = gRacerObjectIds[gGhostCharacter + gGhostVehicle * CHARACTERS];
            entry->common.size = ENTRY_SIZE(objectId);
            entry->common.objectId = objectId;
            entry->common.x = startX[0];
            entry->common.y = startY[0];
            entry->common.z = startZ[0];
            entry->angle = startAngle[0];
            obj = objectSpawn(&entry->common, SPAWN_LISTED);
            obj->entry = NULL;
            obj->behaviorId = KIND_GHOST;
            obj->shadow->scale = 0.01f;
            obj->interaction->flags = 0;
            gGhostObject = obj;
            racer = gGhostObject->data.racer;
            racer->opacity = 96;
        }
        i = levelGetId();
        if (courseGhostPrepare(i)) {
            objectId = gRacerObjectIds[CHARACTER_STAFF_GHOST + gCourseGhostVehicle * CHARACTERS];
            entry->common.size = ENTRY_SIZE(objectId);
            entry->common.objectId = objectId;
            entry->common.x = startX[0];
            entry->common.y = startY[0];
            entry->common.z = startZ[0];
            entry->angle = startAngle[0];
            obj = objectSpawn(&entry->common, SPAWN_LISTED);
            obj->entry = NULL;
            obj->behaviorId = KIND_GHOST;
            obj->shadow->scale = 0.01f;
            obj->interaction->flags = 0;
            gCourseGhostLevel = (s32) obj;
            racer = ((Object *) gCourseGhostLevel)->data.racer;
            racer->opacity = 96;
        }
    }

    gRaceCountdown = 100;
    for (j = 0; j < gRacerCount; j++) {
        obj = gRacers[j];
        racer = obj->data.racer;
        for (k = 0; k < 10; k++) {
            racerUpdate(obj, 2);
        }
        if (racer->playerIndex == -1) {
            who = (who + 1) & 1;
            for (k = 0; k < obj->header->numberOfModelIds; k++) {
                model = obj->models[k];
                if (model != NULL && model->modelType != 0) {
                    model->modelType = who << 1;
                }
            }
        } else {
            for (k = 0; k < obj->header->numberOfModelIds; k++) {
                model = obj->models[k];
                if (model != NULL && model->modelType != 0) {
                    model->modelType = 0;
                }
            }
        }
        if (menuActiveCodes() & CHEAT_BIG) {
            obj->trans.scale *= 1.4f;
        }
        if (menuActiveCodes() & CHEAT_SMALL) {
            obj->trans.scale *= 0.714f;
        }
        racer->stretchWanted = 1.0f;
        racer->stretch = 1.0f;
    }
    if (raceType == RACE_DEFAULT || (raceType & RACE_CHALLENGE) || gTimeTrial || gBossRace != 0) {
        gRaceCountdown = COUNTDOWN;
    } else {
        gRaceCountdown = 0;
    }
    if (raceType == RACE_DEFAULT && playerCount + 1 == 1 && !menuIsAdventureTwo() && !levelIsTimeTrial()) {
        for (j = 0; j < 3; j++) {
            entry->common.objectId = 50;
            entry->common.size = 8;
            entry->common.x = 0;
            entry->common.y = 0;
            entry->common.z = 0;
            obj = objectSpawn(&entry->common, SPAWN_LISTED);
            obj->prop0.i = j;
            obj->entry = NULL;
        }
    }
    gFinishTimer = 0;
    gRaceOver = 0;
    dialogueSetResult(0);
    if (state->world == 0 && !menuIsTracksMode()) {
        counts = assetGet(16);
        j = 0;                          /* the world whose warden calls */
        if (!(state->challengeFlags & 1) && state->balloons[0] >= counts[0]) {
            j = 1;
        } else if (!(state->challengeFlags & 2) && state->balloons[0] >= counts[1]) {
            j = 2;
        } else if (!(state->challengeFlags & 4) && state->balloons[0] >= counts[2]) {
            j = 3;
        }
        if (j != 0) {
            wardenSetGreeting(592);
            state->challengeFlags |= 1 << (j + 31);
            wardenCallSet(2);
            dialogueSetResult(j);
            i = menuSaveSlot();
            saveRequestGameWrite(i);
        }
    }
    gRacersJustSpawned = 1;
    if (savedZoom >= 0) {
        ((u8 *) camera)[0x3B] = savedZoom;
    }
    if (raceIsScene()) {
        rumbleEnable(0);
        gRaceCountdown = 0;
        levelStartMusic(1.0f);
    }
    memSetFreeDelay(0);
    memFree(entry);
    memSetFreeDelay(2);
}

/* @implements 0x8000E0B0 us ghostSaveProblem
   WHAT IT DOES: a number for the menu from what gGhostLoadResult says
   HOW: racersSpawn put the result of ghostLoad there; for some results the racing code is asked
   WAITS: no
   entry: gGhostLoadResult; exit: a number, -1 for the first kind of failure */
s32 ghostSaveProblem(void) {
    switch (gGhostLoadResult) {
        case 1:
            return -1;
        case 7:
            return 0;
        case 2:
        case 3:
            return 3;
        case 4:
        case 6:
            return 2;
        case 0:
        case 5:
        case 8:
            return ghostIsFull();
    }
    return 0;
}

/* @implements 0x8000E128 us raceStartTurnedRound
   WHAT IT DOES: makes the first racer of the next race face the other way
   HOW: racersSpawn adds the angle once
   WAITS: no
   entry: nothing; exit: gStartTurn */
void raceStartTurnedRound(void) {
    gStartTurn = -0x8000;
}

/* @implements 0x8000E138 us racersAreMixed
   WHAT IT DOES: whether the racers drive different vehicles
   HOW: as racersSpawn found
   WAITS: no
   entry: nothing; exit: the flag */
s32 racersAreMixed(void) {
    return gRacersMixed;
}

/* @implements 0x8000E148 us raceIsScene
   WHAT IT DOES: whether the race is the one of six the computer drives as a scene
   HOW: as racersSpawn set it
   WAITS: no
   entry: nothing; exit: the flag */
s32 raceIsScene(void) {
    return gRaceIsScene;
}

/* @implements 0x8000E158 us sharedTurn
   WHAT IT DOES: which of the two players of a shared adventure has his turn
   HOW: 0 when only one plays
   WAITS: no
   entry: nothing; exit: 0 or 1 */
s32 sharedTurn(void) {
    if (gSharedRace) {
        return gSharedTurn;
    }
    return 0;
}

/* @implements 0x8000E184 us sharedTurnShowsSecond
   WHAT IT DOES: gives gSharedSecondView
   HOW: a flag cleared when a level's objects are freed
   WAITS: no
   entry: nothing; exit: the flag */
s32 sharedTurnShowsSecond(void) {
    return gSharedSecondView;
}

/* @implements 0x8000E194 us sharedTurnPass
   WHAT IT DOES: passes the turn to the other of the two players
   HOW: flips gSharedTurn; the next race decides again whether two play
   WAITS: no
   entry: nothing; exit: the two flags */
void sharedTurnPass(void) {
    gSharedTurn = 1 - gSharedTurn;
    gSharedRace = FALSE;
}

/* @implements 0x8000E1B8 us sharedTurnReset
   WHAT IT DOES: gives the turn to the first player
   HOW: clears both flags
   WAITS: no
   entry: nothing; exit: the two flags */
void sharedTurnReset(void) {
    gSharedTurn = 0;
    gSharedRace = FALSE;
}

/* @implements 0x8000E1CC us airZippersAreShown
   WHAT IT DOES: gives gAirZippersShown
   HOW: 1 when a racer flies or the level's usual vehicle is not the car
   WAITS: no
   entry: nothing; exit: the flag */
s32 airZippersAreShown(void) {
    return gAirZippersShown;
}

/* @implements 0x8000E1DC us silverCoinsAreOut
   WHAT IT DOES: gives gSilverCoinsOut
   HOW: objectMapLoad works it out from the progress in the level
   WAITS: no
   entry: nothing; exit: the flag */
s32 silverCoinsAreOut(void) {
    return gSilverCoinsOut;
}

/* @implements 0x8000E1EC us racerChangeVehicle
   WHAT IT DOES: takes the player's racer away, to come back in another vehicle
   HOW: notes where it stands; racerChangeVehicleTick makes the new one four frames later
   WAITS: no
   entry: the racer's object, the new vehicle; exit: no racers */
void racerChangeVehicle(Object *obj, s32 vehicle) {
    gVehicleChangeRacer = obj;
    gVehicleChangeDelay = 4;
    gVehicleChangeTo = vehicle;
    gVehicleChangeX = obj->trans.x;
    gVehicleChangeY = obj->trans.y;
    gVehicleChangeZ = obj->trans.z;
    gVehicleChangeYaw = obj->trans.yaw;
    objectFree(obj);
    gRacerCount = 0;
}

/* @implements 0x8000E2B4 us racerChangeVehicleTick
   WHAT IT DOES: counts down to the new racer and makes it
   HOW: with the first player's character, where the old one stood
   WAITS: no
   entry: what racerChangeVehicle noted; exit: one racer */
void racerChangeVehicleTick(void) {
    Object *obj;
    RacerEntry entry;
    GameState *state;
    Racer *racer;
    s16 objectId;

    if (gVehicleChangeDelay != 0) {
        gVehicleChangeDelay--;
        if (gVehicleChangeDelay == 0) {
            state = gameStateGet();
            entry.playerIndex = 0;
            entry.common.size = sizeof(RacerEntry);
            if (gVehicleChangeTo < CAR_VEHICLES) {
                objectId = gRacerObjectIds[SIGNED(state->racers[0].character) + gVehicleChangeTo * CHARACTERS];
            } else {
                objectId = gBossObjectIds[gVehicleChangeTo - CAR_VEHICLES];
            }
            gameSetVehicle(gVehicleChangeTo);
            entry.common.size |= (objectId & 0x100) >> 1;
            entry.common.objectId = objectId;
            entry.common.x = gVehicleChangeX;
            entry.common.y = gVehicleChangeY;
            entry.common.z = gVehicleChangeZ;
            entry.pitch = 0;
            entry.roll = 0;
            entry.angle = gVehicleChangeYaw;
            wardenCallSet(1);
            obj = objectSpawn(&entry.common, SPAWN_LISTED | SPAWN_ONE_MODEL);
            gRacerCount = 1;
            gRacers[0] = obj;
            gRacersByIndex[0] = obj;
            gRacersByPlace[0] = obj;
            racer = obj->data.racer;
            racer->vehicle = gVehicleChangeTo;
            racer->vehicleBefore = gVehicleChangeTo;
            racer->racerIndex = 0;
            racer->characterId = SIGNED(state->racers[0].character);
            racer->playerIndex = 0;
            racer->vehicleSound = NULL;
            if (menuActiveCodes() & CHEAT_BIG) {
                obj->trans.scale *= 1.4f;
            }
            if (menuActiveCodes() & CHEAT_SMALL) {
                obj->trans.scale *= 0.714f;
            }
            obj->entry = NULL;
            obj->trans.yaw = gVehicleChangeYaw;
            obj->trans.y = gVehicleChangeY;
        }
    }
}

/* @implements 0x8000E4BC us timeTrialSet
   WHAT IT DOES: chooses the time trial for the next races or takes it back
   HOW: racersSpawn copies it to gTimeTrial when the level allows one
   WAITS: no
   entry: on or off; exit: gTimeTrialChosen */
void timeTrialSet(s32 on) {
    gTimeTrialChosen = on;
}

/* @implements 0x8000E4C8 us timeTrialIsChosen
   WHAT IT DOES: whether the time trial is chosen
   HOW: gTimeTrialChosen
   WAITS: no
   entry: nothing; exit: the flag */
u8 timeTrialIsChosen(void) {
    return gTimeTrialChosen;
}

/* @implements 0x8000E4D8 us raceIsTimeTrial
   WHAT IT DOES: whether the race that runs is a time trial
   HOW: gTimeTrial
   WAITS: no
   entry: nothing; exit: the flag */
u8 raceIsTimeTrial(void) {
    return gTimeTrial;
}
