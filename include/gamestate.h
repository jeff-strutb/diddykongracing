/* gamestate.h: what the game remembers between levels: the adventure's progress, the record times
 * and the racers of the next race. gameStateGet returns the one there is; gameStateInit makes it
 * and the arrays it points to in one piece of memory.
 */
#ifndef GAMESTATE_H
#define GAMESTATE_H

#include "game.h"

#define MAX_RACERS 8
#define VEHICLES 3

/* Where the player goes after the level that runs; read from the object that sends him there */
typedef struct LevelReturn {
    s8 level;                   /* 0x00  the level it was started in, or to go back to */
    s8 choice;                  /* 0x01  which of the two entries below was taken */
    s8 levels[2];               /* 0x02 */
    s8 entrances[2];            /* 0x04 */
    s8 unreadA[2];              /* 0x06  from the exit, never read */
    s8 cutscenes[2];            /* 0x08  for the way back */
    s8 unreadB[2];              /* 0x0A  from the exit, never read */
    s8 levelCutscenes[2];       /* 0x0C  for the way there */
    s8 unreadC;                 /* 0x0E  from the exit, never read */
    s8 entrance;                /* 0x0F  for the way back */
} LevelReturn;

/* One racer of the next race: 24 bytes */
typedef struct RacerSetup {
    s32 points;                  /* 0x00  the points in a trophy race */
    s8 newRecords;              /* 0x04  bits 0 to 4: the lap's, bit 7: the race's */
    s8 character;               /* 0x05 */
    s8 startPosition;           /* 0x06 */
    u8 unread;                  /* 0x07  cleared, never read */
    u16 placeCounts[4];               /* 0x08 */
    u16 raceTime;                 /* 0x10 */
    u16 lapTimes[3];              /* 0x12 */
} RacerSetup;

typedef struct GameState {
    s16 *balloons;              /* 0x00  for each world */
    s32 *courseFlags;           /* 0x04  for each level */
    u16 keys;                   /* 0x08  a bit for each world */
    u16 unread;                 /* 0x0A  cleared, never read */
    u16 bosses;                 /* 0x0C  a bit for each world */
    u16 trophies;               /* 0x0E  two bits for each world */
    u32 cutsceneFlags;          /* 0x10  what has been shown */
    u16 challengeFlags;                 /* 0x14 */
    u8 ttAmuletPieces;                  /* 0x16 */
    u8 bossAmuletPieces;                  /* 0x17 */
    u16 *recordsA[VEHICLES];    /* 0x18  for each level, by the vehicle: record file words 3 */
    u16 *recordsB[VEHICLES];    /* 0x24  words 2 */
    u16 *recordsC[VEHICLES];    /* 0x30  words 1 */
    u16 *recordsD[VEHICLES];    /* 0x3C  words 0 */
    u8 world;                   /* 0x48 */
    u8 level;                   /* 0x49 */
    u8 playerCount;             /* 0x4A */
    u8 newGame;                 /* 0x4B */
    LevelReturn *levelReturn;   /* 0x4C */
    s32 playerName;                 /* 0x50 */
    RacerSetup racers[MAX_RACERS]; /* 0x54 */
    s8 bestRacers[2];              /* 0x114 */
    s8 bestLap;                 /* 0x116 */
    s8 isTimeTrial;                 /* 0x117 */
} GameState;

#endif
