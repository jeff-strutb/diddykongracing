/* racetimes.c: the times after a race, the records, and the ghosts of the time trial: the player's
 * own and the one of the course that opens a prize when beaten on every course.
 */
#include "game.h"
#include "gamestate.h"
#include "level.h"

#define TIME_NONE 36001                 /* ten minutes in frames */
#define GHOST_MAX_TIME 10800
#define MAX_LAPS 5
#define TABLE_COURSE_GHOSTS 48          /* files */
#define ASSET_GHOST_COURSES 28          /* the courses with a ghost, ended by -1 */
#define ASSET_GHOST_TIMES 24            /* the time that calls each */
#define ALL_GHOSTS 0xFFFFF0             /* bits 4 to 23: one for each course */
#define RECORD_RACE 0x80                /* RacerSetup.newRecords: bits 0 to 4 are for the laps */

/* A ghost of the ROM: 8 bytes; the next entry's offset is its end */
typedef struct CourseGhost {
    u8 level;                   /* 0x00  255: the end */
    u8 vehicle;                 /* 0x01 */
    s32 offset;                 /* 0x04 */
} CourseGhost;

extern s32 osTvType;                  /* 0: PAL */
extern s32 gCourseGhostLevel;
extern s16 gGhostTime;                  /* the player's ghost: its time, vehicle and character */
extern s16 gGhostVehicle;
extern s16 gGhostCharacter;
extern u8 gGhostIsNew;                  /* and whether it can be saved */
extern u8 gCourseGhostLoaded;
extern u8 gCourseGhostUnbeaten;
extern s32 gGhostObject;
extern s16 gCourseGhostTime;                  /* the course ghost's time */
extern s16 gPlayerVehicle;                  /* the player's vehicle */
extern s16 gCourseGhostVehicle;
extern Object **gRacersByPlace;             /* the racers' objects by their places */
extern s32 gRacerCount;
extern u8 gTimeTrial;                   /* time trial */
extern s16 gGhostLevel;                  /* the level of the player's ghost */

void soundPlayDelayed(u16 soundId, void **handle, f32 delay);
void soundPlay(u16 soundId, void **handle);
void ghostKeep(s32 level);
s32 ghostLevel(void);
s32 ghostLoadPak(s32 controller, s32 level, s16 vehicle, s16 *character, s16 *time);
s32 ghostLoadStaff(s32 offset, s32 size, s16 *time);
void ghostFreeStaff(void);
s32 ghostSavePak(s32 controller, s32 level, s16 vehicle, s16 character, s16 time);
s32 levelGetVehicle(s32 level);
s32 levelGetId(void);
LevelHeader *levelGetHeader(void);
GameState *gameStateGet(void);
void memFree(void *data);
void *romLoadFile(u32 file);
void menuUnlockCodes(s32 flags);
s32 menuPlayerCount(void);
u64 menuSettingsSet(u64 flags);
u64 menuSettingsGet(void);
void hudSayResult(Racer *racer);
void textboxShow(s32 textId);

s32 *assetGet(s32 index);
void courseGhostBeaten(s32 level, Racer *racer);

/* @implements 0x8001AE64 us timesUpdateRecords
   WHAT IT DOES: after a race copies the players' times to the game state, finds the best lap and the
   best race, and keeps the records and the ghost of a time trial
   HOW: a record is only kept in a time trial and when the best racer is the first one. The ghost is
   kept when it is faster than the last on the same level with the same vehicle
   WAITS: no
   entry: the racers; exit: the game state's times and records, the ghost
   bug: a racer's setup has room for three laps; the times of a fourth go into the next one's */
void timesUpdateRecords(void) {
    s32 vehicle;
    s32 bestLap;
    s32 i;
    s32 j;
    s32 bestRace;
    s32 total;
    s32 level;
    Racer *racer;
    Racer *winner;
    GameState *state;
    LevelHeader *header;

    header = levelGetHeader();
    state = gameStateGet();
    bestRace = TIME_NONE;
    bestLap = TIME_NONE;
    state->bestRacers[0] = 0;
    state->bestLap = 0;
    state->bestRacers[1] = 0;
    winner = gRacersByPlace[0]->data.racer;
    for (i = 0; i < gRacerCount; i++) {
        racer = gRacersByPlace[i]->data.racer;
        if (racer->racerIndex >= 0 && racer->racerIndex < menuPlayerCount()) {
            state->racers[racer->racerIndex].newRecords = 0;
            vehicle = racer->vehicleBefore;
            if (vehicle >= 0 && vehicle < VEHICLES) {
                total = 0;
                for (j = 0; j < header->laps && j != MAX_LAPS; j++) {
                    state->racers[racer->racerIndex].lapTimes[j] = (&racer->lapTimes)[j];
                    total += (&racer->lapTimes)[j];
                    if ((&racer->lapTimes)[j] < bestLap) {
                        bestLap = (&racer->lapTimes)[j];
                        state->bestLap = j;
                        state->bestRacers[1] = racer->racerIndex;
                    }
                }
                state->racers[racer->racerIndex].raceTime = total;
                if (total < bestRace) {
                    bestRace = total;
                    state->bestRacers[0] = racer->racerIndex;
                    winner = racer;
                }
            }
        }
    }
    state->isTimeTrial = 0;
    if (gTimeTrial != 0) {
        vehicle = gPlayerVehicle;
        if (vehicle >= VEHICLES || vehicle < 0) {
            vehicle = 0;
        }
        state->isTimeTrial = 1;
        if (state->bestRacers[1] == 0) {
            if (state->recordsB[vehicle][state->level] == 0 || bestLap < state->recordsB[vehicle][state->level]) {
                state->recordsB[vehicle][state->level] = bestLap;
                state->racers[state->bestRacers[1]].newRecords |= 1 << state->bestLap;
            }
        }
        if (state->bestRacers[0] == 0) {
            if (state->recordsD[vehicle][state->level] == 0 || bestRace < state->recordsD[vehicle][state->level]) {
                state->recordsD[vehicle][state->level] = bestRace;
                state->racers[state->bestRacers[0]].newRecords |= RECORD_RACE;
            }
        }
        if (vehicle >= VEHICLES); /* a test that left no code */
        if (state->bestRacers[0] == 0) {
            if (bestRace < GHOST_MAX_TIME) {
                if (vehicle != gGhostVehicle || ghostLevel() != levelGetId() || bestRace < gGhostTime) {
                    gGhostTime = bestRace;
                    gGhostVehicle = gPlayerVehicle;
                    gGhostCharacter = state->racers[0].character;
                    level = levelGetId();
                    ghostKeep(level);
                    gGhostIsNew = TRUE;
                }
            }
            if (osTvType == 0) {
                bestRace = bestRace * 6 / 5;
            }
            if (bestRace < gCourseGhostTime) {
                if (gCourseGhostLoaded) {
                    courseGhostBeaten(levelGetId(), winner);
                } else {
                    hudSayResult(winner);
                }
            } else {
                hudSayResult(winner);
            }
        }
    }
}

/* @implements 0x8001B288 us ghostFits
   WHAT IT DOES: whether the player's ghost is one of this level and vehicle
   HOW: compares both
   WAITS: no
   entry: nothing; exit: TRUE when it is */
s32 ghostFits(void) {
    if (ghostLevel() != levelGetId()) {
        return FALSE;
    }
    if (gGhostVehicle != gPlayerVehicle) {
        return FALSE;
    }
    return TRUE;
}

/* @implements 0x8001B2E0 us ghostGetObject
   WHAT IT DOES: gives gGhostObject
   HOW: reads it
   WAITS: no
   entry: nothing; exit: the value */
s32 ghostGetObject(void) {
    return gGhostObject;
}

/* @implements 0x8001B2F0 us courseGhostLoad
   WHAT IT DOES: loads the ghost the ROM has for a course and the vehicle that belongs to it
   HOW: looks both up in a table; the ghost's time comes with it
   WAITS: for the ROM
   entry: the level; exit: 0 when loaded, 1 when there is none; gCourseGhostTime */
s32 courseGhostLoad(s32 level) {
    CourseGhost *table;
    CourseGhost *next;
    s32 failed;
    CourseGhost *entry;

    gCourseGhostVehicle = levelGetVehicle(level);
    table = (CourseGhost *) romLoadFile(TABLE_COURSE_GHOSTS);
    next = table;
    do {
        entry = next;
        if (level == entry->level && entry->vehicle == gCourseGhostVehicle) {
            break;
        }
        next++;
    } while (entry->level != 255);
    failed = TRUE;
    if (entry->level != 255) {
        failed = ghostLoadStaff(next[0].offset, next[1].offset - next[0].offset, &gCourseGhostTime);
    }
    memFree(table);
    return failed;
}

/* @implements 0x8001B3AC us courseGhostIsBeaten
   WHAT IT DOES: whether a number is the level of the course ghost
   HOW: compares it with gCourseGhostLevel
   WAITS: no
   entry: the number; exit: TRUE when equal */
s32 courseGhostIsBeaten(s32 level) {
    return level == gCourseGhostLevel;
}

/* @implements 0x8001B3C4 us courseGhostBeaten
   WHAT IT DOES: the player was faster than the course's ghost: throws the ghost away, notes the
   course and says so; with the last course the prize is opened
   HOW: each course has a bit from 16 on, in the order of its list
   WAITS: no
   entry: the level, the racer; exit: the bits kept with the options, sounds, a text */
void courseGhostBeaten(s32 level, Racer *racer) {
    s32 i;
    s8 *courses;

    gCourseGhostLevel = 0;
    ghostFreeStaff();
    gCourseGhostLoaded = FALSE;
    courses = (s8 *) assetGet(ASSET_GHOST_COURSES);
    i = 0;
    while (courses[i] != -1 && level != courses[i]) {
        i++;
    }
    if (gCourseGhostUnbeaten) {
        menuSettingsSet(16 << i);
        if ((menuSettingsGet() & ALL_GHOSTS) == ALL_GHOSTS) {
            menuUnlockCodes(1);
            soundPlay(590, NULL);
            soundPlayDelayed(591, NULL, 1.5f);
            textboxShow(84);
        } else {
            soundPlay(588, NULL);
            soundPlayDelayed(589, NULL, 1.0f);
            textboxShow(83);
        }
        gCourseGhostUnbeaten = FALSE;
    } else {
        hudSayResult(racer);
    }
}

/* @implements 0x8001B4FC us courseGhostPrepare
   WHAT IT DOES: loads the course's ghost when the player's record is good enough to meet it
   HOW: only for the vehicle that belongs to the course and when the record is not above the time
   that calls the ghost
   WAITS: for the ROM
   entry: the level; exit: whether it is there */
s32 courseGhostPrepare(s32 level) {
    s32 i;
    s8 *courses;
    u16 *times;
    GameState *state;

    gCourseGhostUnbeaten = FALSE;
    gCourseGhostLoaded = FALSE;
    state = gameStateGet();
    if (levelGetVehicle(level) == gPlayerVehicle) {
        courses = (s8 *) assetGet(ASSET_GHOST_COURSES);
        times = (u16 *) assetGet(ASSET_GHOST_TIMES);
        i = 0;
        while (courses[i] != -1 && level != courses[i]) {
            i++;
        }
        if (courses[i] != -1) {
            if (times[i] >= state->recordsD[gPlayerVehicle][level]) {
                if (!(menuSettingsGet() & (16 << i))) {
                    gCourseGhostUnbeaten = TRUE;
                }
                if (courseGhostLoad(level) == 0) {
                    gCourseGhostLoaded = TRUE;
                }
            }
        }
    }
    return gCourseGhostLoaded;
}

/* @implements 0x8001B640 us courseGhostGetLevel
   WHAT IT DOES: gives gCourseGhostLevel
   HOW: reads it
   WAITS: no
   entry: nothing; exit: the value */
s32 courseGhostGetLevel(void) {
    return gCourseGhostLevel;
}

/* @implements 0x8001B650 us courseGhostWasBeaten
   WHAT IT DOES: whether the course's ghost was beaten before, or now
   HOW: the opposite of gCourseGhostUnbeaten
   WAITS: no
   entry: nothing; exit: TRUE when it was */
s32 courseGhostWasBeaten(void) {
    return gCourseGhostUnbeaten == 0;
}

/* @implements 0x8001B668 us ghostLoad
   WHAT IT DOES: reads the player's ghost of this level and vehicle from a controller pak
   HOW: when the ghost in memory is already the right one only asks whether the pak has it
   WAITS: for the controller pak
   entry: the controller; exit: the pak's answer, 0: fine; the ghost's time, vehicle and character */
s32 ghostLoad(s32 controller) {
    s16 character;
    s16 time;
    s32 result;

    if (ghostLevel() != levelGetId() || gGhostVehicle != gPlayerVehicle) {
        result = ghostLoadPak(controller, levelGetId(), gPlayerVehicle, &character, &time);
        if (result == 0) {
            gGhostVehicle = gPlayerVehicle;
            gGhostCharacter = character;
            gGhostTime = time;
        }
        return result;
    }
    return ghostLoadPak(controller, levelGetId(), gPlayerVehicle, NULL, NULL);
}

/* @implements 0x8001B738 us ghostSave
   WHAT IT DOES: writes the player's ghost to a controller pak
   HOW: with its level, vehicle, character and time
   WAITS: for the controller pak
   entry: the controller; exit: the pak's answer */
s32 ghostSave(s32 controller) {
    return ghostSavePak(controller, ghostLevel(), gGhostVehicle, gGhostCharacter, gGhostTime);
}

/* @implements 0x8001B780 us ghostCanBeSaved
   WHAT IT DOES: whether there is a new ghost
   HOW: gGhostIsNew
   WAITS: no
   entry: nothing; exit: TRUE when there is */
u8 ghostCanBeSaved(void) {
    return gGhostIsNew;
}

/* @implements 0x8001B790 us ghostForget
   WHAT IT DOES: the player's ghost belongs to no level any more
   HOW: level -1
   WAITS: no
   entry: nothing; exit: gGhostLevel, gGhostIsNew */
void ghostForget(void) {
    gGhostLevel = -1;
    gGhostIsNew = FALSE;
}
