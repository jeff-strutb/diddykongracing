/* save.h: what the game keeps: the adventures, the settings and the record times, each in a file of its own (machine.h),
 * and files on a controller pak. src/saves/savefile.c says how the bytes lie in them, src/saves/ghostfile.c those of the
 * ghosts. On a pak each file starts with a word that says what it is. Numbers of more than a byte have their high byte
 * first: savedGet16 and its kind read and write them.
 *
 * What the cartridge kept, 512 bytes in blocks of 8, is read when there is no newer file, and never written:
 *   blocks 0, 5, 10   the three adventures, 5 blocks each, packed bit by bit (gameUnpack)
 *   block 15          the settings: 56 bits and a checksum on top (settingsLoad)
 *   blocks 16 to 39   the record lap times (timesFromEeprom)
 *   blocks 40 to 63   the record race times
 */
#ifndef SAVE_H
#define SAVE_H

#include "game.h"
#include "gamestate.h"

#define CONTROLLERS 4

/* the cartridge's blocks */
#define EEPROM_BLOCK 8
#define EEPROM_OFFSET(block) ((block) << 3)
#define GAME_BLOCKS 5
#define SETTINGS_BLOCK 15
#define TIMES_BLOCKS 24
#define LAPS_FIRST_BLOCK 16
#define RACES_FIRST_BLOCK 40

/* sizes of what is packed in them */
#define OLD_GAME_BYTES (GAME_BLOCKS * EEPROM_BLOCK)
#define TIMES_BYTES (TIMES_BLOCKS * EEPROM_BLOCK)

/* which half of the record times: bits */
#define TIMES_LAPS 1
#define TIMES_RACES 2

/* the first word of a file on a pak */
#define FILE_GAME 0x47414D44            /* "GAMD": as the cartridge writes them */
#define FILE_ALL_GAME 0x47414D41        /* "GAMA": everything at its full size (gamePack) */
#define FILE_TIMES 0x54494D44           /* "TIMD": as the cartridge writes them */
#define FILE_ALL_TIMES 0x54494D41       /* "TIMA": every track with every vehicle (timesPack) */
#define FILE_GHOSTS 0x47485353          /* "GHSS": as the cartridge writes them, six at most */
#define FILE_ALL_GHOSTS 0x47485341      /* "GHSA": as many as there are (ghostfile.c) */

/* what pakListFiles says of a file; as SAVE_PAK_... in menu.h */
#define PAK_FILE_GAME 3
#define PAK_FILE_TIMES 4
#define PAK_FILE_GHOSTS 5
#define PAK_FILE_OTHER 6

/* what the functions here answer; many add the controller's number in the top two bits */
#define PAK_OK 0
#define PAK_MISSING 1
#define PAK_INCONSISTENT 2
#define PAK_BAD_ID 3
#define PAK_FULL 4
#define PAK_NOT_FOUND 5                 /* no such file; from pakOpen: another pak was put in */
#define PAK_NO_GHOST_SLOT 6             /* the ghost file holds GHOSTS others: more than there are courses and vehicles */
/* 7 was a rumble pak in the place of a controller pak. Every controller has both */
#define PAK_GHOST_SLOT_FREE 8           /* no ghost of this course, and room for one */
#define PAK_ERROR 9
#define PAK_RESULT(controller, result) (((controller) << 30) | (result))

#define PAK_FILES 16
#define PAK_NAME_LENGTH 16
#define PAK_EXT_LENGTH 4

#define COMPANY_CODE 0x3459             /* "4Y" */
#define GAME_CODE_USA 0x4E445945        /* "NDYE" */
#define GAME_CODE_JAPAN 0x4E44594A      /* "NDYJ" */

/* The most ghosts on a pak: one for each course with each vehicle fits several times over */
#define GHOSTS 240
#define GHOST_FREE 255                  /* the level where there is none */

/* One place a ghost was at: 12 bytes */
typedef struct GhostNode {
    s16 x, y, z;                /* 0x00 */
    s16 roll, pitch, yaw;       /* 0x06 */
} GhostNode;

/* A ghost of the cartridge's own, one for each course: PACK_GHOST n, in the order of the table */
typedef struct CourseGhostRecord {
    s16 time;                   /* in sixtieths of a second */
    s16 nodeCount;
    GhostNode nodes[];
} CourseGhostRecord;

/* Which course has which: PACK_GHOST_COURSES 0, as many as there are and one with GHOST_FREE */
typedef struct CourseGhost {
    u8 level;                   /* GHOST_FREE: the end */
    u8 vehicle;
    s16 ghost;                  /* the n of PACK_GHOST */
} CourseGhost;

/* What shakes a controller now: 10 bytes, one for each */
typedef struct Rumble {
    s16 kind;                   /* 0x00  -1: none */
    s16 strength;               /* 0x02 */
    s16 time;                   /* 0x04  what is left of it */
    s16 duty;                   /* 0x06  the motor runs each time this passes 256 */
    s16 age;                    /* 0x08 */
} Rumble;

/* The ways to shake: a strength and a time for each */
#define RUMBLE_STRENGTH(kind) gRumbleKinds[(kind) << 1]
#define RUMBLE_TIME(kind) gRumbleKinds[((kind) << 1) + 1]

extern Rumble gRumbles[CONTROLLERS];    /* 0x801241B8 */
extern const s16 *gRumbleKinds;         /* 0x801241E0  ASSET_RUMBLES */
extern u8 gRumbleOn;                    /* 0x801241E4 */
extern u8 gRumblePaks;                  /* 0x801241E5  a bit for each controller that is there */
extern u8 gRumbleActive;                /* 0x801241E6  a bit for each that shakes */
extern u8 gRumbleMotorOn;               /* 0x801241E7  a bit for each motor that runs */
extern s32 gRumbleScanTimer;            /* 0x801241E8 */
extern s32 gRumbleReset;                /* 0x800DE48C  ticks in which every motor is stopped */

/* numbers as a save has them */
static inline u16 savedGet16(const u8 *from) { return from[0] << 8 | from[1]; }
static inline u32 savedGet32(const u8 *from) { return (u32) savedGet16(from) << 16 | savedGet16(from + 2); }
static inline void savedPut16(u8 *to, u16 value) {
    to[0] = value >> 8;
    to[1] = value;
}
static inline void savedPut32(u8 *to, u32 value) {
    savedPut16(to, value >> 16);
    savedPut16(to + 2, value);
}

#endif
