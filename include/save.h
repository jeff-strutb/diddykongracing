/* save.h: what the game keeps: in the cartridge's EEPROM (512 bytes) and on a controller pak.
 *
 * EEPROM, in blocks of 8 bytes:
 *   blocks 0, 5, 10   the three adventures, 5 blocks each, packed bit by bit (gameUnpack)
 *   block 15          the settings: 56 bits and a checksum on top (settingsLoad)
 *   blocks 16 to 39   the record lap times (timesUnpack)
 *   blocks 40 to 63   the record race times (timesUnpack)
 * On a controller pak each file starts with a word that says what it is; the same packing follows.
 */
#ifndef SAVE_H
#define SAVE_H

#include "game.h"
#include "gamestate.h"

#define CONTROLLERS 4

/* EEPROM blocks */
#define EEPROM_BLOCK 8
#define EEPROM_OFFSET(block) ((block) << 3)
#define GAME_BLOCKS 5
#define SETTINGS_BLOCK 15
#define TIMES_BLOCKS 24
#define LAPS_FIRST_BLOCK 16
#define RACES_FIRST_BLOCK 40

/* sizes of the packed data */
#define GAME_BYTES (GAME_BLOCKS * EEPROM_BLOCK)
#define TIMES_BYTES (TIMES_BLOCKS * EEPROM_BLOCK)

/* which half of the record times: bits */
#define TIMES_LAPS 1
#define TIMES_RACES 2

/* the first word of a file on a pak */
#define FILE_GAME 0x47414D44            /* "GAMD" */
#define FILE_TIMES 0x54494D44           /* "TIMD" */
#define FILE_GHOSTS 0x47485353          /* "GHSS" */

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
#define PAK_NO_GHOST_SLOT 6             /* the ghost file holds six other ghosts */
#define PAK_IS_RUMBLE 7
#define PAK_GHOST_SLOT_FREE 8           /* no ghost of this course, and room for one */
#define PAK_ERROR 9
#define PAK_RESULT(controller, result) (((controller) << 30) | (result))

/* libultra's controller pak: its errors and structures */
#define PFS_ERR_NOPACK 1
#define PFS_ERR_NEW_PACK 2
#define PFS_ERR_INCONSISTENT 3
#define PFS_ERR_INVALID 5
#define PFS_DATA_FULL 7
#define PFS_DIR_FULL 8
#define PFS_ERR_ID_FATAL 10
#define PFS_ERR_DEVICE 11
#define PFS_INITIALIZED 1
#define PFS_READ 0
#define PFS_WRITE 1
#define PFS_FILES 16
#define PFS_NAME_LENGTH 16
#define PFS_EXT_LENGTH 4

typedef struct OSPfs {
    s32 status;                 /* 0x00 */
    OSMesgQueue *queue;         /* 0x04 */
    s32 channel;                /* 0x08 */
    u8 id[32];                  /* 0x0C */
    u8 label[32];               /* 0x2C */
    s32 version;                /* 0x4C */
    s32 dir_size;               /* 0x50 */
    s32 inode_table;            /* 0x54 */
    s32 minode_table;           /* 0x58 */
    s32 dir_table;              /* 0x5C */
    s32 inode_start_page;       /* 0x60 */
    u8 banks;                   /* 0x64 */
    u8 activebank;              /* 0x65 */
} OSPfs;                        /* 0x68 */

typedef struct OSPfsState {
    u32 file_size;              /* 0x00 */
    u32 game_code;              /* 0x04 */
    u16 company_code;           /* 0x08 */
    u8 ext_name[4];             /* 0x0A */
    u8 game_name[16];           /* 0x0E */
} OSPfsState;                   /* 0x20 */

#define COMPANY_CODE 0x3459             /* "4Y" */
#define GAME_CODE_EUROPE 0x4E445950     /* "NDYP" */
#define GAME_CODE_USA 0x4E445945        /* "NDYE" */
#define GAME_CODE_JAPAN 0x4E44594A      /* "NDYJ" */

/* The file of ghosts: the word FILE_GHOSTS, a table of six and an end mark, then the ghosts */
#define GHOST_SLOTS 6
#define GHOST_FREE 255
#define GHOST_BYTES 4352                /* the room of one ghost: 17 pages; a recording has up to 360 nodes */
#define GHOST_DATA_START 256

typedef struct GhostEntry {
    u8 level;                   /* 0x00  GHOST_FREE: none */
    u8 vehicle;                 /* 0x01 */
    s16 offset;                 /* 0x02  from the file's start; the next entry's is the end */
} GhostEntry;

/* One place a ghost was at: 12 bytes */
typedef struct GhostNode {
    s16 x, y, z;                /* 0x00 */
    s16 roll, pitch, yaw;       /* 0x06 */
} GhostNode;

typedef struct GhostHeader {
    s16 checksum;               /* 0x00  the sum of all bytes after it */
    u8 character;               /* 0x02 */
    u8 unread;                  /* 0x03  cleared, never read */
    s16 time;                   /* 0x04 */
    s16 nodeCount;              /* 0x06  the nodes follow */
} GhostHeader;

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

extern OSMesgQueue *gPakQueue;          /* 0x80124010  the serial interface's messages */
extern OSPfs gPaks[CONTROLLERS];        /* 0x80124018 */
extern Rumble gRumbles[CONTROLLERS];    /* 0x801241B8 */
extern s16 *gRumbleKinds;               /* 0x801241E0  asset 19 */
extern u8 gRumbleOn;                    /* 0x801241E4 */
extern u8 gRumblePaks;                  /* 0x801241E5  a bit for each controller with a rumble pak */
extern u8 gRumbleActive;                /* 0x801241E6  a bit for each that shakes */
extern u8 gRumbleMotorOn;               /* 0x801241E7  a bit for each motor that runs */
extern s32 gRumbleScanTimer;            /* 0x801241E8 */
extern s32 gRumbleReset;                /* 0x800DE48C  frames in which every motor is stopped */

#endif
