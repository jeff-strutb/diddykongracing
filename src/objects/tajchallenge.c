/* tajchallenge.c: the race against the genie in the open world. A second racer is made beside the
 * player's, both run round three laps, and all is put back when it is over. With it a few small
 * things the object code says to others.
 */
#include "game.h"
#include "gamestate.h"
#include "level.h"
#include "objectparts.h"
#include "racepath.h"

#define BEHAVIOR_START 11
#define BEHAVIOR_TAJ 62
#define BEHAVIOR_GOLDEN_BALLOON 77
#define BEHAVIOR_KIND87 87

#define TAJ_OBJECT 218
#define TAJ_VEHICLE 10                  /* Racer.vehicle of the genie's carpet */
#define TAJ_TALKS 20                    /* Object.prop0 of the genie */
#define TAJ_AFTER_RACE 31
#define CHALLENGE_MUSIC 29
#define CHALLENGE_LAPS 3
#define COUNTDOWN 80
#define FIRST_CHALLENGE_BIT 3           /* of GameState.challengeFlags, one for each vehicle */
#define RACE_TYPE_ADVENTURE 5
#define START_BESIDE 35.0f              /* how far beside the checkpoint the two start */

#define CHALLENGE_LEFT 0                /* how it ended */
#define CHALLENGE_LEFT_FOR_GOOD 2

extern u8 gFadeChallengeStart[];                 /* a fade of the screen */
extern s8 gBossIndex;
extern s8 gBossRace;
extern s32 gRaceCountdown;
extern s32 gRaceOver;
extern s32 gRaceCountdownBefore;
extern s32 gNextFinishPlace;
extern s8 gDoorsHeldOpen;
extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern Checkpoint *gCheckpoints;
extern s32 gCheckpointCount;
extern Object **gRacers;             /* the racers' objects */
extern Object **gRacersByPlace;             /* by their places */
extern Object **gRacersByIndex;             /* by the players */
extern s32 gRacerCount;
extern s8 gChallenge;
extern s8 gChallengeDelay;
extern s8 gChallengeOldMusic;
extern s32 gChallengeOldInstruments;

void musicUnlock(void);
void musicStop(void);
void lineJinglesAllow(void);
Object *objectSpawn(void *entry, s32 flags);
void objectFree(Object *obj);
void checkpointSetPath(s32 path);
Object *racerGet(s32 player);
s32 blockAt(f32 x, f32 y, f32 z);
s32 blockHeightsAt(s32 cell, f32 x, f32 z, f32 *heights);
void wardenCallSet(s32 mode);
void modelsLimitMotions(s32 frames);
void cameraSetActive(s32 view);
Camera *cameraGetPlayer(void);
void levelStartMusic(f32 a);
s32 levelGetType(void);
LevelHeader *levelGetHeader(void);
GameState *gameStateGet(void);
void saveRequestGameWrite(s32 a);
void gameHoldPause(s8 on);
s32 mathAtan2f(f32 x, f32 z);
s32 menuSaveSlot(void);
void dialogueSetResult(s32 a);
void hudReset(void);
void hudStopSounds(void);
void hudHideNow(s32 a);
s32 transitionBegin(void *fade);
void textboxShow(s32 text);
f32 sqrtf(f32 x);

Checkpoint *racerPutAtLastCheckpoint(Object *obj, Racer *racer);

/* @implements 0x800228EC us challengePrepare
   WHAT IT DOES: begins a race against the genie
   HOW: the race itself starts three frames later (challengeStart), when the checkpoints of its course
   are there
   WAITS: no
   entry: the course; exit: gChallengeDelay, the player's laps and checkpoints 0 */
void challengePrepare(s32 path) {
    Racer *racer;

    gChallengeDelay = 3;
    racer = racerGet(0)->data.racer;
    racer->checkpointsPassed = 0;
    racer->nextCheckpoint = 0;
    racer->lap = 0;
    racer->pathSide = 0;
    checkpointSetPath(path);
    gameHoldPause(10);
}

/* @draft 0x80022948 us challengeStart
   WHAT IT DOES: when the delay is over, starts the race against the genie
   HOW: changes the level's header to a race of three laps, puts the player at the last checkpoint and
   makes the genie's racer on the other side of it
   WAITS: no
   entry: gChallengeDelay; exit: two racers in all three lists, the countdown */
void challengeStart(void) {
    Checkpoint *checkpoint;
    Object *obj;
    Racer *racer;
    s32 i;
    f32 y;
    LevelHeader *header;
    RacerEntry entry;
    GameState *state;
    f32 heights[10];
    s32 cell;

    gChallengeDelay--;
    if (gChallengeDelay == 0) {
        header = levelGetHeader();
        gChallengeOldMusic = header->music;
        gChallengeOldInstruments = header->instruments;
        header->music = CHALLENGE_MUSIC;
        header->instruments = 0xFFFF;
        obj = racerGet(0);
        racer = obj->data.racer;
        gChallenge = racer->vehicle + 1;
        checkpoint = racerPutAtLastCheckpoint(obj, racer);
        racer->cameraYaw = 0x8000 - racer->heading;
        racer->wrongWayTime = 0;
        racer->startPressed = 0;
        racer->checkpointsPassed = 0;
        racer->nextCheckpoint = 0;
        racer->lap = 0;
        racer->lapShown = 0;
        racer->lapTimes = 0;
        racer->lapTime1 = 0;
        racer->lapTime2 = 0;
        racer->pathSide = 0;
        state = gameStateGet();
        gRaceCountdown = COUNTDOWN;
        gRaceOver = 0;
        gNextFinishPlace = 1;
        header->laps = CHALLENGE_LAPS;
        header->raceType = 0;
        hudReset();
        for (i = 0; i < 5; i++) { (&racer->lapTimes)[i] = 0; }
        entry.common.x = checkpoint->x + checkpoint->dirZ * START_BESIDE;
        entry.common.z = checkpoint->z - checkpoint->dirX * START_BESIDE;
        cell = blockAt(entry.common.x, checkpoint->y, entry.common.z);
        if (blockHeightsAt(cell, entry.common.x, entry.common.z, heights)) {
            entry.common.y = heights[0];
        } else {
            entry.common.y = checkpoint->y;
        }
        entry.common.size = sizeof(RacerEntry);
        entry.angle = racer->heading;
        entry.pitch = 0;
        entry.roll = 0;
        entry.playerIndex = NO_PLAYER;
        entry.common.objectId = TAJ_OBJECT;
        modelsLimitMotions(0);
        obj = objectSpawn(&entry, SPAWN_LISTED);
        gRacers[1] = obj;
        gRacersByPlace[1] = obj;
        gRacersByIndex[1] = obj;
        obj->entry = NULL;
        gRacerCount = 2;
        racer = obj->data.racer;
        racer->vehicle = TAJ_VEHICLE;
        racer->vehicleBefore = racer->vehicle;
        racer->racerIndex = 1;
        racer->characterId = state->racers[0].character;
        racer->stretchWanted = 1.0f;
        racer->stretch = 1.0f;
        racer->opacity = 255;
        racer->vehicleSound = NULL;
        obj->interaction->weight = 2;
        for (i = gFirstTickedObject; i < gObjectCount; i++) {
            obj = gObjects[i];
            if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->behaviorId == BEHAVIOR_TAJ) {
                racer->carrier = obj;
            }
        }
        gameHoldPause(20);
        transitionBegin(gFadeChallengeStart);
    }
}

/* @implements 0x80022CFC us challengeDropBalloon
   WHAT IT DOES: puts the golden balloon of a won race where it can be taken
   HOW: each balloon whose number has its bit set in what was won goes to the place, 10 above it
   WAITS: no
   entry: the level block, the place; exit: the balloon there, not visible yet */
void challengeDropBalloon(s32 cell, f32 x, f32 y, f32 z) {
    s32 i;
    s32 number;
    Object *obj;
    GameState *state;

    state = gameStateGet();
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj->behaviorId == BEHAVIOR_GOLDEN_BALLOON) {
            if (obj->entry != NULL) {
                number = ((s8 *) obj->entry)[10];
                if (number > 0) {
                    if (state->challengeFlags != 0 && (state->challengeFlags & (1 << (number + 2)))) {
                        obj->trans.x = x;
                        obj->trans.y = y + 10.0;
                        obj->trans.z = z;
                        obj->cell = cell;
                        obj->prop0.i = 0;
                        obj->opacity = 0;
                    }
                }
            }
        }
    }
}

/* @draft 0x80022E18 us challengeEnd
   WHAT IT DOES: ends the race against the genie and puts the level's header back
   HOW: frees his racer; when the player won for the first time with this vehicle, remembers it and
   says which reward is due
   WAITS: no
   entry: 0 the race was run, else it was broken off, 2 for good; exit: one racer, the genie's state */
void challengeEnd(s32 result) {
    s32 bit;
    s32 i;
    Racer *racer;
    GameState *state;
    Object *taj;
    LevelHeader *header;
    Object *obj;

    header = levelGetHeader();
    header->raceType = RACE_TYPE_ADVENTURE;
    header->music = gChallengeOldMusic;
    header->instruments = gChallengeOldInstruments;
    hudHideNow(1);
    i = 0;
    do {
        racer = gRacers[i]->data.racer;
        racer->finished = 0;
        racer->lap = 0;
        racer->nextCheckpoint = 0;
        racer->checkpointsPassed = 0;
        i++;
    } while (i < gRacerCount);
    objectFree(gRacers[1]);
    gRacersByPlace[0] = gRacers[0];
    gRacerCount = 1;
    for (i = gFirstTickedObject; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->behaviorId == BEHAVIOR_TAJ) {
            taj = obj;
        }
    }
    racer = gRacers[0]->data.racer;
    if (racer->markerOrLoopNode != NULL) {
        objectFree(racer->markerOrLoopNode);
        racer->markerOrLoopNode = NULL;
    }
    if (result == CHALLENGE_LEFT) {
        if (racer->finishPlace == 1) {
            state = gameStateGet();
            bit = 1 << (racer->vehicle + FIRST_CHALLENGE_BIT);
            if (state->challengeFlags & bit) {
                dialogueSetResult(5);
            } else {
                dialogueSetResult(racer->vehicle + 6);
                state->challengeFlags |= bit;
                saveRequestGameWrite(menuSaveSlot());
            }
        } else {
            dialogueSetResult(4);
        }
        taj->prop0.i = TAJ_AFTER_RACE;
        wardenCallSet(2);
    } else {
        musicUnlock();
        musicStop();
        dialogueSetResult(0);
        lineJinglesAllow();
        if (result == CHALLENGE_LEFT_FOR_GOOD) {
            textboxShow(0);
        }
        gRaceCountdown = 0;
        gRaceCountdownBefore = 0;
        taj->prop0.i = TAJ_TALKS;
    }
    musicUnlock();
    hudStopSounds();
    levelStartMusic(1.0f);
    gChallenge = 0;
}

/* @draft 0x800230D0 us racerPutAtLastCheckpoint
   WHAT IT DOES: puts a racer beside the last checkpoint, looking along the track, with all that hangs on
   its place
   HOW: without checkpoints it takes the first starting place; the height is the ground's
   WAITS: no
   entry: the racer's object, the racer; exit: the checkpoint or NULL. With no checkpoints and no
   objects either, the angle comes from nowhere */
Checkpoint *racerPutAtLastCheckpoint(Object *obj, Racer *racer) {
    Checkpoint *checkpoint;
    s32 i;
    f32 heights[10];
    Object *start;
    Camera *camera;
    s32 count;

    if (gCheckpointCount == 0) {
        checkpoint = NULL;
        for (i = 0; i < gObjectCount; i++) {
            start = gObjects[i];
            if (!(start->trans.flags & OBJECT_IS_PARTICLE) && start->behaviorId == BEHAVIOR_START && start->prop0.i == 0) {
                obj->trans.x = start->trans.x;
                obj->trans.y = start->trans.y;
                obj->trans.z = start->trans.z;
                obj->cell = start->cell;
                i = gObjectCount;
            }
        }
    } else {
        checkpoint = &gCheckpoints[gCheckpointCount - 1];
        obj->trans.x = checkpoint->x - checkpoint->dirZ * START_BESIDE;
        obj->trans.y = checkpoint->y;
        obj->trans.z = checkpoint->z + checkpoint->dirX * START_BESIDE;
        obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    }
    count = blockHeightsAt(obj->cell, obj->trans.x, obj->trans.z, heights);
    if (count != 0) {
        obj->trans.y = heights[count - 1];
    }
    racer->prevX = obj->trans.x;
    racer->prevY = obj->trans.y;
    racer->prevZ = obj->trans.z;
    if (checkpoint != NULL) {
        racer->heading = mathAtan2f(checkpoint->dirX, checkpoint->dirZ);
    } else {
        racer->heading = start->trans.yaw;
    }
    racer->nextCheckpoint = 0;
    racer->checkpointsPassed = racer->lap * gCheckpointCount;
    obj->trans.yaw = racer->heading;
    racer->wheelPlaces = obj->trans.x;
    racer->wheelY0 = obj->trans.y + 15.0f;
    racer->wheelZ0 = obj->trans.z;
    racer->wheelX1 = obj->trans.x;
    racer->wheelY1 = obj->trans.y + 15.0f;
    racer->wheelZ1 = obj->trans.z;
    racer->wheelX2 = obj->trans.x;
    racer->wheelY2 = obj->trans.y + 15.0f;
    racer->wheelZ2 = obj->trans.z;
    racer->wheelX3 = obj->trans.x;
    racer->wheelY3 = obj->trans.y + 15.0f;
    racer->wheelZ3 = obj->trans.z;
    obj->interaction->x = obj->trans.x;
    obj->interaction->y = obj->trans.y;
    obj->interaction->z = obj->trans.z;
    racer->forwardSpeed = 0.0f;
    racer->sideSpeed = 0.0f;
    obj->velX = 0.0f;
    obj->velZ = 0.0f;
    racer->vehicle = racer->vehicleBefore;
    if (racer->playerIndex != -1) {
        cameraSetActive(racer->playerIndex);
        camera = cameraGetPlayer();
        camera->trans.x = obj->trans.x;
        camera->trans.y = obj->trans.y;
        camera->trans.z = obj->trans.z;
    }
    return checkpoint;
}

/* @implements 0x8002341C us challengeGet
   WHAT IT DOES: says if a race against the genie runs
   HOW: as challengeStart and challengeEnd left it
   WAITS: no
   entry: nothing; exit: 0, or the vehicle's number and 1 */
s8 challengeGet(void) {
    return gChallenge;
}

/* @draft 0x8002342C us kind87FindFarthest
   WHAT IT DOES: the object of behaviour 87 that is the farthest from a place
   HOW: the distance on the ground
   WAITS: no
   entry: x, z; exit: the object or NULL */
Object *kind87FindFarthest(f32 x, f32 z) {
    s32 i;
    Object *obj;
    Object *farthest;
    f32 distance;
    f32 best;
    f32 dx;
    f32 dz;

    best = 0.0f;
    farthest = NULL;
    for (i = 0; i < gObjectCount; i++) {
        if (!(gObjects[i]->trans.flags & OBJECT_IS_PARTICLE) && gObjects[i]->behaviorId == BEHAVIOR_KIND87) {
            obj = gObjects[i];
            dx = obj->trans.x - x;
            dz = obj->trans.z - z;
            distance = sqrtf(dx * dx + dz * dz);
            if (best < distance) {
                best = distance;
                farthest = obj;
            }
        }
    }
    return farthest;
}

/* @implements 0x80023568 us bossRaceGet
   WHAT IT DOES: gives gBossIndex plus one when gBossRace is set or the race is of type 8
   HOW: 0 in all other races
   WAITS: no
   entry: nothing; exit: the number */
s32 bossRaceGet(void) {
    if (gBossRace != 0) {
        return gBossIndex + 1;
    } else if (levelGetType() == 8) {
        return gBossIndex + 1;
    }
    return 0;
}

/* @implements 0x800235C0 us doorsAreHeldOpen
   WHAT IT DOES: gives gDoorsHeldOpen
   HOW: as doorsHoldOpen stored it
   WAITS: no
   entry: nothing; exit: the byte */
s8 doorsAreHeldOpen(void) {
    return gDoorsHeldOpen;
}

/* @implements 0x800235D0 us doorsHoldOpen
   WHAT IT DOES: sets gDoorsHeldOpen
   HOW: the doors read it with doorsAreHeldOpen
   WAITS: no
   entry: the byte; exit: gDoorsHeldOpen */
void doorsHoldOpen(s32 value) {
    gDoorsHeldOpen = value;
}
