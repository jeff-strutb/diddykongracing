/* game.h: what is kept over all scenes: the state of the game, the player's options, the progress of a saved game and
   its records. Include it inside extern "C", after nitro.h. */
#ifndef DS_GAME_H
#define DS_GAME_H
#include "ds.h"

#define NOBODY (-1)
#define TRACKS 28                       /* places in the records; the tracks proper are 0 to 19 */
#define RACERS 8

/* how a vehicle has been tuned: three factors and three more, all 0 at first */
typedef struct {
    Vec16 factor;                       /* 00 */
    s32 body, colourSet, engine;        /* 08: which of the 14 parts of the model */
} Tuning;                               /* 14 */

/* what each racer of the race to come has chosen */
typedef struct {
    u8 pad00[0x24];
    s32 character;                      /* 24: 1 to 12 */
    s32 buttons;                        /* 28: the setting of the buttons */
    u8 pad2C[8];
    Tuning tuning;                      /* 34 */
} RacerChoice;                          /* 48 */

/* the times of the race just run, one for each racer */
typedef struct {
    s32 place;                          /* 00: -1 when it has none: -1 when it has none */
    u32 total;                          /* 04 */
    u32 laps[3];                        /* 08 */
    s32 marks, driver;                  /* 14 */
} RaceTimes;                            /* 1C */

/* the options, saved with each game */
typedef struct {
    u8 music;                           /* 000: 0 to 127 */
    u8 effects;                         /* 001: 0 to 127 */
    u8 unread;  /* set to 0 */
    u8 rumble;                          /* 003 */
    u8 characters[RACERS];              /* 004 */
    Tuning tuning[3][RACERS];           /* 00C: for each vehicle; the player's is the first */
    u8 unreadOne, unreadZero1, unreadZero2, unreadZero3;  /* 1EC */
    u8 character;                       /* 1F0: the last one played */
    u8 pad1F1;
    u16 billboard;                      /* 1F2: a letter or picture, FFFF none */
    u16 initial;                        /* 1F4: stands beside this player's records */
    u16 name[11];                       /* 1F6 */
} GameOptions;                          /* 20C */

typedef struct SignSprite SignSprite;
struct SignSprite {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C();
    virtual void free();                /* +10 */
};
typedef struct { SignSprite *sprite; s32 x, y; } SavingSign;

/* clocks for the time spent in seven parts of the game, in frames; -1 when one does not run */
typedef struct {
    s32 start[7];                       /* 00 */
    s32 pausedAt;                       /* 1C */
    s32 now;                            /* 20: frames since the start */
} PlayTime;                             /* 24 */

/* the state of the whole game */
typedef struct {
    u8 saveWanted;                      /* 000: save at the next change of scene */
    u8 coinRace;  /* the race for eight silver coins */
    u8 languageKnown;                   /* 002 */
    u8 cardMessageOff;                  /* 003 */
    u8 lastListTrack;
    u8 rumbleAtSleep;                   /* 005 */
    u8 lastListKind;
    u8 resetWanted;                     /* 007 */
    u8 rumbleAtFold;                    /* 008 */
    u8 pad009[3];
    s32 slot;                           /* 00C: the saved game that is played, -1 none */
    s32 lastLevel;                      /* 010 */
    s32 track;                          /* 014: of the scene, -1 none */
    s32 lastTrack;                      /* 018 */
    s32 lastScene;                      /* 01C */
    s32 raceKind, frontSheet;           /* 020 */
    s32 kind;                           /* 028: 0 the adventure, 2 the second adventure */
    s32 afterLoading;                   /* 02C: the scene behind the loading picture */
    s32 nextScene;                      /* 030: 0 stay */
    s32 racers;                         /* 034 */
    s32 slotIcon, netError;             /* 038 */
    s32 region;                         /* 040: 1 America, 2 Europe, 3 Japan */
    s32 language;                       /* 044: 0 English, 1 to 4 the European ones, 5 Japanese */
    PMSleepCallbackInfo afterSleep;     /* 048 */
    u8 pad054[0xC];
    SavingSign savingSign;              /* 060 */
    PMSleepCallbackInfo beforeSleep;    /* 06C */
    s32 wins[RACERS];                   /* 078 */
    s32 slots[RACERS];                  /* 098: whose saved game each racer of a game of many plays, -1 none */
    s32 points[RACERS];                 /* 0B8: in the trophy race */
    PlayTime playTime;                  /* 0D8 */
    Tuning sent[3][RACERS];             /* 0FC: the tuning of all players of a game of many */
    u16 names[RACERS][11];              /* 2DC */
    RaceTimes times[RACERS];            /* 38C */
    GameOptions options;                /* 46C */
    RacerChoice choices[RACERS];        /* 678 */
} GameState;                            /* 8B8 */

/* the best times: total and lap, for each track, vehicle and way round */
typedef struct {
    u16 total[TRACKS][3][2];            /* 000 */
    u16 lap[TRACKS][3][2];              /* 150 */
    s8 totalBy[TRACKS][3][2];           /* 2A0: -1 the makers, -2 - n the saved game n, else a letter - FFE0 */
    s8 lapBy[TRACKS][3][2];             /* 348 */
    u32 flags;                          /* 3F0: what has been opened, for all saved games */
    u16 numbers[5];                     /* 3F4: of the files with recorded voices, FFFF none */
    u16 pad3FE;
} Records;                              /* 400 */

/* a scene that another takes the place of for once */
typedef struct { s32 scene, instead; } Detour;

/* what has been reached in a saved game; the first 28 bytes begin again with a new adventure */
typedef struct {
    u32 worlds;                         /* 000: four bits for each of five worlds, only one of them set */
    u32 flags;                          /* 004 */
    u32 won;                            /* 008: one bit a track */
    u32 coinsWon;                       /* 00C: the same for the races for silver coins */
    Detour detours[2];                  /* 010 */
    u16 stories;                           /* 020 */
    u8 wizpigAmulet;                    /* 022: 4 parts */
    u8 balloons;                        /* 023: 47 golden ones */
    u8 keys;                            /* 024: one bit a world */
    u8 ttAmulet;                        /* 025: one bit a part */
    u8 newBalloons;                     /* 026 */
    u8 pad027;
    u32 coins;                          /* 028: up to 9999 */
    u32 timesBeaten[3];                 /* 02C: for each vehicle, one bit a track */
    u32 allCoins[2];                    /* 038: won with all eight coins, for each way round */
    u32 played[6];                      /* 040: seconds */
    u32 partsBought[3];                 /* 058: for each vehicle */
    u8 complete;                        /* 064: everything open */
    u8 pad065;
    u16 races, racesWon;                /* 066 */
    u8 worldsSeen;                      /* 06A */
    u8 pad06B;
    u32 characterTime[13];              /* 06C: seconds */
    u32 itemsUsed[21];                  /* 0A0 */
    u32 places[2][3];                   /* 0F4: for each adventure third, second, first; one bit a track */
    u8 world[2];                        /* 10C: the world last visited in each adventure */
    u8 lastVehicle[2];                  /* 10E: one for each adventure */
    u16 adventureFlags[2];              /* 110 */
    u8 puzzleFlags[2];                  /* 114: one for each adventure */
    u8 pad116[2];
    Records records;                    /* 118 */
} GameProgress;                         /* 518 */

typedef struct { s32 raceBy, lapBy, lap; } NewRecords;

extern GameState gameState;
extern s32 gameSlot;                    /* gameState.slot and others, as the rest of the program names them */
extern s32 gameKind;
extern s32 gameRegion;
extern s32 gameLanguage;
extern s32 gameGetWins[RACERS];
extern s32 gameSlots[RACERS];
extern s32 gameGetPoints[RACERS];
extern u16 gameNames[RACERS][11];
extern GameOptions gameOptions;
extern RacerChoice gameChoices[RACERS];
extern GameProgress gameProgress;
extern u8 gameFriends[0x9C0];           /* the DWCUserData of the wireless service and its friends */

#endif
