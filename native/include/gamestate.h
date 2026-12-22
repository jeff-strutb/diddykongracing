/* gamestate.h: what the game remembers between levels: the adventure's progress, the record times
 * and the racers of the next race. gameStateGet returns the one there is; gameStateInit makes it
 * and the arrays it points to.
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
    s8 ret_6[2];                /* 0x06 */
    s8 cutscenes[2];            /* 0x08  for the way back */
    s8 ret_A[2];                /* 0x0A */
    s8 levelCutscenes[2];       /* 0x0C  for the way there */
    s8 ret_E;                   /* 0x0E */
    s8 entrance;                /* 0x0F  for the way back */
} LevelReturn;

/* One racer of the next race: 24 bytes */
typedef struct RacerSetup {
    s32 points;                  /* 0x00  the points in a trophy race */
    s8 newRecords;              /* 0x04  bits 0 to 4: the lap's, bit 7: the race's */
    s8 character;               /* 0x05 */
    s8 startPosition;           /* 0x06 */
    u8 stp_7;                   /* 0x07 */
    u16 placeCounts[4];               /* 0x08 */
    u16 raceTime;                 /* 0x10 */
    u16 lapTimes[3];              /* 0x12 */
} RacerSetup;

typedef struct GameState {
    s16 *balloons;              /* for each world */
    s32 *courseFlags;           /* for each level */
    u16 keys;                   /* a bit for each world */
    u16 gst_A;
    u16 bosses;                 /* a bit for each world */
    u16 trophies;               /* two bits for each world */
    u32 cutsceneFlags;          /* what has been shown */
    u16 challengeFlags;
    u8 ttAmuletPieces;
    u8 bossAmuletPieces;
    u16 *recordsA[VEHICLES];    /* for each level, by the vehicle: record file words 3 */
    u16 *recordsB[VEHICLES];    /* words 2 */
    u16 *recordsC[VEHICLES];    /* words 1 */
    u16 *recordsD[VEHICLES];    /* words 0 */
    u8 world;
    u8 level;
    u8 playerCount;
    u8 newGame;
    LevelReturn *levelReturn;
    s32 playerName;
    RacerSetup racers[MAX_RACERS];
    s8 bestRacers[2];
    s8 bestLap;
    s8 isTimeTrial;
} GameState;

#endif
