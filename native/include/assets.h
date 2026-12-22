/* assets.h: the game's small tables, which the code asks for by number: assetGet(n) gives one to
 * read, assetOwn(n) the one copy of it that play writes to (system/romload.c). Each is a record of
 * its own in the pack (PACK_ASSET, n) of the type said here; convert/tables.c makes it so.
 */
#ifndef ASSETS_H
#define ASSETS_H

#include "game.h"
#include "level.h"
#include "racepath.h"             /* BoostEffect, WheelPoint */

#define ASSET_COUNT 70

/* By the character: 10 of them, in the order of Racer.characterId */
#define ASSET_ARROW_HEIGHTS 0           /* s8[10]: how high the arrow over a racer stands */
#define ASSET_RIVALS 1                  /* s8[10][10]: how a computer's racer likes each other one */
#define ASSET_AGGRESSION 2              /* s8[5][2] */
#define ASSET_RACER_COUNTS 3            /* s8[12]: how many racers of each sort a race has (racerspawn.c) */
#define ASSET_DISTANCE_SCALES 4         /* f32[10]: by the character, for the choice of the model */
#define ASSET_MODEL_DISTANCES 5         /* 5 to 7, by the vehicle: s8[4][2][5]: by the views and
                                         * whether it is the view's own racer: where each model ends */
#define ASSET_BACKING_TURN 8            /* f32[10]: a car's turn when it goes backwards */
#define ASSET_WEIGHTS 9                 /* f32[10] */
#define ASSET_HANDLINGS 10              /* f32[10] */
#define ASSET_UNUSED_STATS 11           /* f32[10] */
#define ASSET_BALLOON_WEAPONS 12        /* s8[5][5][2]: by balloon and level: the weapon and how many */
#define ASSET_FOGS 13                   /* AssetFog[7] */
#define ASSET_FADE_COLOURS 14           /* u8[5][3] */
/* 15: 20 bytes nobody asks for */
#define ASSET_WARDEN_BALLOONS 16        /* s8[3]: the balloons at which the park warden calls */
#define ASSET_CHALLENGE_SPEEDS 17       /* f32[3] */
#define ASSET_BOSS_SPEEDS 18            /* f32[10] */
#define ASSET_RUMBLES 19                /* s16[19][2]: strength and time of each way to shake */
#define ASSET_BOOSTS 20                 /* BoostEffect[10]; play writes to it: assetOwn */
#define ASSET_SHIELDS 21                /* ShieldPlace[3][10]: by the vehicle and the racer */
#define ASSET_MAGNETS 22                /* f32[3][5]: by the vehicle: x, y, z, scale, stretch */
#define ASSET_FIRST_TIMES 23            /* u16[48][3][4]: the records of a new game: by level and vehicle */
#define ASSET_GHOST_TIMES 24            /* u16[20]: the time that calls each of the courses' ghosts */
#define ASSET_CUTSCENES 25              /* s8[]: lists of three numbers each entry, each list ended by -1 */
#define ASSET_TROPHY_LEVELS 26          /* s8[5][6], -1: none */
#define ASSET_WORLD_HUBS 27             /* s8[6] */
#define ASSET_LEVEL_ORDER 28            /* s8[21]: the levels in the order they are shown, -1 at the end */
#define ASSET_CHALLENGE_LEVELS 29       /* s8[5]: -1 at the end; nobody asks for it */
#define ASSET_BOSS_SCENES 30            /* s8[10]: nobody asks for it */
#define ASSET_TROPHY_CUTSCENES 31       /* s8[]: as 25, three lists to a world */
#define ASSET_STUCK_WHEELS 32           /* f32[5]: what is left of the drive, by the wheels that are stuck */
#define ASSET_ACCELERATION 33           /* 33 to 45: f32[16]: by the speed; ObjectHeader.stepLists says which */
#define ASSET_ACCELERATION_LAST 45
#define ASSET_STEPS 46                  /* 46 to 50: StepList; ObjectHeader's bytes after stepLists say which */
#define ASSET_STEPS_LAST 50
#define ASSET_WHEELS 51                 /* 51 to 55: WheelPoint[4]; ObjectHeader.wheelPoints says which */
#define ASSET_WHEELS_LAST 55
#define ASSET_VEHICLE_RADII 56          /* f32[14]: by Racer.vehicleBefore */
#define ASSET_COLOUR_CYCLES 57          /* 57 to 63: ColourCycle; levels, lights and particles name them */
#define ASSET_PAK_COLOURS 58            /* the one of them the race display uses for itself */
#define ASSET_COLOUR_CYCLES_LAST 63
#define ASSET_LIGHT_CYCLE 64            /* LightCycle */
#define ASSET_CODES 65                  /* CodeTable: the magic codes */
#define ASSET_TITLE_DEMOS 66            /* s8[13][3]: level, players, cutscene; -1 at the end */
#define ASSET_BOSS_LEVELS 67            /* s8[10][2]: a boss's level and its cutscene's */
#define ASSET_HUB_CUTSCENES 68          /* s8[8]: the levels of the cutscenes in the hubs */
#define ASSET_CREDITS_SCENES 69         /* s8[]: pairs, -1 at the end */

/* What the fog changes to in a cutscene */
typedef struct AssetFog {
    u8 near;                    /* from 900 */
    u8 far;
    u8 r, g, b;
} AssetFog;

/* Where a racer's shield is */
typedef struct ShieldPlace {
    s16 x, y, z;
    s16 bob;
    f32 scale;
    f32 stretch;
} ShieldPlace;

/* The frames of an animation in which a foot comes down */
typedef struct StepList {
    s8 count;
    u8 distance;                /* how far the shake reaches, in units of 8 */
    s8 strength;
    s8 frames[5];               /* count of them */
} StepList;

/* The magic codes. starts holds two numbers for each code: where its letters begin and where its
 * name does, in bytes from the start of the table; the texts follow */
typedef struct CodeTable {
    u16 count;
    u16 starts[1][2];
} CodeTable;

#endif
