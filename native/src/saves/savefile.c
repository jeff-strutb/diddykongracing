/* savefile.c: the adventures, the record times and the settings: a file for each in the save folder, and files on a
 * controller pak. What the cartridge packed bit by bit is read, and never written.
 */
#include "save.h"
#include "level.h"

#define COLOUR_LOAD 0xFF
#define COLOUR_SAVE 0xFFFFFFFF
#define CHECKSUM_START 5
#define SAVED_TRACKS 256                /* levels: the cartridge's, and from SAVED_BONUS on the DS cartridge's tracks */
#define SAVED_BONUS 128
/* An adventure, all numbers with the high byte first. The flags of a level are at the number savedTrack gives it, the
   balloons at the world's */
#define GAME_STATE 0                    /* a byte, GAME_NEVER... */
#define GAME_SUM 4                      /* of all that follows it */
#define GAME_CHALLENGES 6
#define GAME_TROPHIES 8
#define GAME_BOSSES 10
#define GAME_KEYS 12
#define GAME_TT_AMULET 14               /* bytes */
#define GAME_BOSS_AMULET 15
#define GAME_CUTSCENES 16               /* four bytes each */
#define GAME_NAME 20
#define GAME_BALLOONS 24                /* two bytes for each world */
#define GAME_FLAGS (GAME_BALLOONS + GAME_WORLDS * 2)    /* four bytes for each level */
#define GAME_WORLDS 16
#define GAME_BYTES (GAME_FLAGS + SAVED_TRACKS * 4)
#define GAME_NEVER 0                    /* nothing was written: what was saved before there was the file counts */
#define GAME_SAVED 1
#define GAME_ERASED 2
/* the file of the adventures: ADVENTURES_MARK, then the three */
#define ADVENTURES_MARK 0x444B5241      /* "DKRA" */
#define ADVENTURES_HEAD 4
#define ADVENTURES 3
#define ADVENTURES_BYTES (ADVENTURES_HEAD + ADVENTURES * GAME_BYTES)
/* the file of the settings: SETTINGS_MARK, the sum of the settings, two bytes of 0, the settings */
#define SETTINGS_MARK 0x444B524F        /* "DKRO" */
#define SETTINGS_HEAD 8
#define SETTINGS_BYTES (SETTINGS_HEAD + 8)
#define SETTINGS_FIRST 0x3000000        /* subtitles, and bit 24 */
/* the file of the record times: TIMES_MARK, the sum of the rest, and for each track and vehicle the lap, who made it,
   the race, who made it: two bytes each, the high one first, 0 where nothing was saved */
#define TIMES_MARK 0x444B5254           /* "DKRT" */
#define TIMES_HEAD 6
#define TIME_BYTES 8
/* the same on a controller pak, only the tracks that are raced: FILE_ALL_TIMES, the sum of the entries, how many, and
   for each the track, the vehicle and its times */
#define PAK_TIMES_HEAD 8
#define PAK_TIME_BYTES (2 + TIME_BYTES)
#define PAK_PAGE 256
#define TIMES_FILE_BYTES (TIMES_HEAD + SAVED_TRACKS * VEHICLES * TIME_BYTES)
/* the file "ds-times", from before there was one for all: a sum, then as above for eight tracks */
#define DS_TIMES_TRACKS 8
#define DS_TIMES_BYTES (2 + DS_TIMES_TRACKS * VEHICLES * TIME_BYTES)
#define LETTER_FIRST 'A'
#define LETTER_LAST 'Z'

/* the levels whose flags are saved with two bits each: races, bosses and kind 8 */
#define LEVEL_HAS_FLAGS(kind) ((kind) == 0 || ((kind) & 0x40) || (kind) == 8)
#define LEVEL_FLAG_BITS 68
#define LEVEL_FLAGS 7                   /* visited, won, silver coins */
#define HUB_FLAGS 0xFFFF0000            /* a hub's doors and balloons */

extern u8 *gPackData;                   /* the byte the bits go to or come from next */
extern u32 gPackByte;                   /* the byte in hand */
extern u32 gPackBit;                    /* its next bit; 0: take a new byte */

/* @implements 0x80072C54 us packRead
   WHAT IT DOES: takes the next bits out of packed data
   HOW: the highest bit first
   WAITS: no
   entry: how many bits; exit: their value */
u32 packRead(s32 bits) {
    u32 bit;
    u32 value;

    value = 0;
    if (bits <= 0) {
        return 0;
    }
    bit = 1 << (bits - 1);
    while (bits != 0) {
        if (gPackBit == 0) {
            gPackByte = *gPackData++;
            gPackBit = 128;
        }
        if (gPackByte & gPackBit) {
            value |= bit;
        }
        bit >>= 1;
        gPackBit >>= 1;
        bits--;
    }
    return value;
}

/* @implements 0x8007306C us gameUnpack
   WHAT IT DOES: reads an adventure out of the 40 bytes the cartridge has it in
   HOW: clears it first; stays a new game when the checksum is wrong
   WAITS: no
   entry: the game, the bytes; exit: the game */
void gameUnpack(GameState *game, u8 *data) {
    s32 levels;
    s32 worlds;
    s32 i;
    s32 used;
    s16 sum;
    s32 kind;
    u8 flags;

    gameStateClear(game);
    levelGetCounts(&levels, &worlds);
    levels = levelCountOwn();
    gPackData = data;
    gPackByte = gPackBit = 0;
    sum = packRead(16) - CHECKSUM_START;
    for (i = 2; i < OLD_GAME_BYTES; i++) { sum -= data[i]; }
    if (sum == 0) {
        for (i = 0, used = 0; i < levels; i++) {
            kind = levelGetRaceType(i);
            if (LEVEL_HAS_FLAGS(kind)) {
                flags = packRead(2);
                if (flags > 0) {
                    game->courseFlags[i] |= 1;
                }
                if (flags > 1) {
                    game->courseFlags[i] |= 2;
                }
                if (flags > 2) {
                    game->courseFlags[i] |= 4;
                }
                used += 2;
            }
        }
        packRead(LEVEL_FLAG_BITS - used);
        game->challengeFlags = packRead(6);
        game->trophies = packRead(10);
        game->bosses = packRead(12);
        for (i = 0; i < worlds; i++) {
            game->balloons[i] = packRead(7);
        }
        game->ttAmuletPieces = packRead(3);
        game->bossAmuletPieces = packRead(3);
        for (i = 0; i < worlds; i++) {
            used = packRead(16);
            game->courseFlags[levelGetHub(i)] |= used << 16;
        }
        game->keys = packRead(8);
        game->cutsceneFlags = packRead(32);
        game->playerName = packRead(16);
        packRead(8);
        game->newGame = 0;
    }
}

/* the sum of what is saved: size bytes from data */
static s32 savedSum(const u8 *data, s32 size) {
    s32 i;
    s32 sum;

    sum = CHECKSUM_START;
    for (i = 0; i < size; i++) {
        sum += data[i];
    }
    return sum & 0xFFFF;
}

/* the number a level has where something is kept for each: a level of the cartridge its own, a bonus track from SAVED_BONUS on, so
   that a game built without the DS cartridge leaves those alone. -1: there is no place for it */
static s32 savedTrack(s32 level) {
    s32 bonus;

    bonus = levelIsBonus(level);
    if (bonus != 0) {
        return SAVED_BONUS + bonus - 1 < SAVED_TRACKS ? SAVED_BONUS + bonus - 1 : -1;
    }
    return level < SAVED_BONUS ? level : -1;
}

/* which of a level's flags are saved; the others last as long as the game runs */
static u32 levelSavedFlags(s32 level, s32 worlds) {
    s32 kind;
    s32 i;
    u32 flags;

    kind = levelGetRaceType(level);
    flags = LEVEL_HAS_FLAGS(kind) ? LEVEL_FLAGS : 0;
    for (i = 0; i < worlds; i++) {
        if (levelGetHub(i) == level) {
            flags |= HUB_FLAGS;
        }
    }
    return flags;
}

/* @implements 0x800732E8 us gamePack
   WHAT IT DOES: puts an adventure together as it is saved
   HOW: everything at its full size
   WAITS: no
   entry: the game, room for GAME_BYTES; exit: the bytes */
void gamePack(GameState *game, u8 *data) {
    s32 levels;
    s32 worlds;
    s32 i;

    memset(data, 0, GAME_BYTES);
    levelGetCounts(&levels, &worlds);
    data[GAME_STATE] = GAME_SAVED;
    data[GAME_TT_AMULET] = game->ttAmuletPieces;
    data[GAME_BOSS_AMULET] = game->bossAmuletPieces;
    savedPut16(data + GAME_CHALLENGES, game->challengeFlags);
    savedPut16(data + GAME_TROPHIES, game->trophies);
    savedPut16(data + GAME_BOSSES, game->bosses);
    savedPut16(data + GAME_KEYS, game->keys);
    savedPut32(data + GAME_CUTSCENES, game->cutsceneFlags);
    savedPut32(data + GAME_NAME, game->playerName);
    for (i = 0; i < worlds && i < GAME_WORLDS; i++) {
        savedPut16(data + GAME_BALLOONS + i * 2, game->balloons[i]);
    }
    for (i = 0; i < levels; i++) {
        if (savedTrack(i) >= 0) {
            savedPut32(data + GAME_FLAGS + savedTrack(i) * 4, game->courseFlags[i] & levelSavedFlags(i, worlds));
        }
    }
    savedPut16(data + GAME_SUM, savedSum(data + GAME_SUM + 2, GAME_BYTES - GAME_SUM - 2));
}

/* gameTake: the other way round
   Entry: the game, GAME_BYTES; exit: the game, a new one when it was erased; FALSE when there is nothing, or it is
   spoiled */
static s32 gameTake(GameState *game, const u8 *data) {
    s32 levels;
    s32 worlds;
    s32 i;

    gameStateClear(game);
    if (data[GAME_STATE] == GAME_ERASED) {
        return TRUE;
    }
    if (data[GAME_STATE] != GAME_SAVED
        || savedGet16(data + GAME_SUM) != savedSum(data + GAME_SUM + 2, GAME_BYTES - GAME_SUM - 2)) {
        return FALSE;
    }
    levelGetCounts(&levels, &worlds);
    game->ttAmuletPieces = data[GAME_TT_AMULET];
    game->bossAmuletPieces = data[GAME_BOSS_AMULET];
    game->challengeFlags = savedGet16(data + GAME_CHALLENGES);
    game->trophies = savedGet16(data + GAME_TROPHIES);
    game->bosses = savedGet16(data + GAME_BOSSES);
    game->keys = savedGet16(data + GAME_KEYS);
    game->cutsceneFlags = savedGet32(data + GAME_CUTSCENES);
    game->playerName = savedGet32(data + GAME_NAME);
    for (i = 0; i < worlds && i < GAME_WORLDS; i++) {
        game->balloons[i] = savedGet16(data + GAME_BALLOONS + i * 2);
    }
    for (i = 0; i < levels; i++) {
        if (savedTrack(i) >= 0) {
            game->courseFlags[i] |= savedGet32(data + GAME_FLAGS + savedTrack(i) * 4);
        }
    }
    game->newGame = 0;
    return TRUE;
}

/* where the times of a level for a vehicle are in the file, or NULL */
static u8 *timesAt(u8 *data, s32 level, s32 vehicle) {
    s32 track;

    track = savedTrack(level);
    return track < 0 ? NULL : &data[TIMES_HEAD + (track * VEHICLES + vehicle) * TIME_BYTES];
}

/* the lap and the race of a level with a vehicle, as they are kept: the halves asked for */
static void timesPut(u8 *at, const GameState *game, s32 level, s32 vehicle, u8 halves) {
    if (halves & TIMES_LAPS) {
        savedPut16(at, game->recordsB[vehicle][level]);
        savedPut16(at + 2, game->recordsA[vehicle][level]);
    }
    if (halves & TIMES_RACES) {
        savedPut16(at + 4, game->recordsD[vehicle][level]);
        savedPut16(at + 6, game->recordsC[vehicle][level]);
    }
}

/* the other way round; what was never saved stays as it is */
static void timesTake(const u8 *at, GameState *game, s32 level, s32 vehicle, u8 halves) {
    if ((halves & TIMES_LAPS) && savedGet16(at) != 0) {
        game->recordsB[vehicle][level] = savedGet16(at);
        game->recordsA[vehicle][level] = savedGet16(at + 2);
    }
    if ((halves & TIMES_RACES) && savedGet16(at + 4) != 0) {
        game->recordsD[vehicle][level] = savedGet16(at + 4);
        game->recordsC[vehicle][level] = savedGet16(at + 6);
    }
}

/* timesFromEeprom: takes one half of the times out of the EEPROM, where they were before they had a file, and where
   a save of the cartridge has them
   Entry: the file's bytes, the half's first block, where in a place its lap or race goes; exit: the bytes */
static void timesFromEeprom(u8 *data, s32 block, s32 part) {
    u8 old[TIMES_BYTES];
    u8 *at;
    s32 levels;
    s32 level;
    s32 vehicle;
    s32 from;

    MachineSaveRead(MACHINE_SAVE_OLD_EEPROM, EEPROM_OFFSET(block), TIMES_BYTES, old);
    if (savedGet16(old) != savedSum(old + 2, TIMES_BYTES - 2)) {
        return;
    }
    levels = levelCountOwn();
    from = 2;
    for (level = 0; level < levels; level++) {
        for (vehicle = 0; vehicle < VEHICLES && levelGetRaceType(level) == 0; vehicle++) {
            if ((levelGetVehicles(level) & 1 << vehicle) && from + 4 <= TIMES_BYTES) {
                at = timesAt(data, level, vehicle);
                if (at != NULL) {
                    memcpy(at + part, old + from, 4);
                }
                from += 4;
            }
        }
    }
}

/* timesFileRead: the file of the record times. When there is none, or a spoiled one, it is made of what was saved
   before there was one
   Entry: room for TIMES_FILE_BYTES; exit: the bytes */
static void timesFileRead(u8 *data) {
    u8 old[DS_TIMES_BYTES];

    MachineSaveRead(MACHINE_SAVE_TIMES, 0, TIMES_FILE_BYTES, data);
    if (savedGet32(data) == TIMES_MARK &&
        savedGet16(data + 4) == savedSum(data + TIMES_HEAD, TIMES_FILE_BYTES - TIMES_HEAD)) {
        return;
    }
    memset(data, 0, TIMES_FILE_BYTES);
    timesFromEeprom(data, LAPS_FIRST_BLOCK, 0);
    timesFromEeprom(data, RACES_FIRST_BLOCK, 4);
    MachineSaveRead(MACHINE_SAVE_OLD_DS_TIMES, 0, DS_TIMES_BYTES, old);
    if (savedGet16(old) == savedSum(old + 2, DS_TIMES_BYTES - 2)) {
        memcpy(&data[TIMES_HEAD + SAVED_BONUS * VEHICLES * TIME_BYTES], old + 2, DS_TIMES_BYTES - 2);
    }
}

/* @implements 0x80073588 us timesUnpack
   WHAT IT DOES: reads the record times out of the cartridge's bytes, laps, whole races or both: a pak's older files
   HOW: a half with a wrong checksum, and what the bytes do not have, stay as they are
   WAITS: no
   entry: the game, 384 bytes, which halves; exit: the game's records */
void timesUnpack(GameState *game, u8 *data, u8 halves) {
    s32 levels;
    s32 worlds;
    s32 i;
    s16 sum;
    s16 vehicles;

    levelGetCounts(&levels, &worlds);
    levels = levelCountOwn();
    if (halves & TIMES_LAPS) {
        gPackData = data;
        gPackByte = 0;
        gPackBit = 0;
        for (i = 2, sum = CHECKSUM_START; i < TIMES_BYTES; i++) {
            sum += gPackData[i];
        }
        sum -= packRead(16);
        if (sum == 0) {
            for (i = 0; i < levels; i++) {
                if (levelGetRaceType(i) == 0) {
                    vehicles = levelGetVehicles(i);
                    if (vehicles & 1) {
                        game->recordsB[0][i] = packRead(16);
                        game->recordsA[0][i] = packRead(16);
                    }
                    if (vehicles & 2) {
                        game->recordsB[1][i] = packRead(16);
                        game->recordsA[1][i] = packRead(16);
                    }
                    if (vehicles & 4) {
                        game->recordsB[2][i] = packRead(16);
                        game->recordsA[2][i] = packRead(16);
                    }
                }
            }
        }
    }
    if (halves & TIMES_RACES) {
        gPackData = data + TIMES_BYTES;
        gPackByte = 0;
        gPackBit = 0;
        for (i = 2, sum = CHECKSUM_START; i < TIMES_BYTES; i++) {
            sum += gPackData[i];
        }
        sum -= packRead(16);
        if (sum == 0) {
            for (i = 0; i < levels; i++) {
                if (levelGetRaceType(i) == 0) {
                    vehicles = levelGetVehicles(i);
                    if (vehicles & 1) {
                        game->recordsD[0][i] = packRead(16);
                        game->recordsC[0][i] = packRead(16);
                    }
                    if (vehicles & 2) {
                        game->recordsD[1][i] = packRead(16);
                        game->recordsC[1][i] = packRead(16);
                    }
                    if (vehicles & 4) {
                        game->recordsD[2][i] = packRead(16);
                        game->recordsC[2][i] = packRead(16);
                    }
                }
            }
        }
    }
}

/* @implements 0x800738A4 us timesPack
   WHAT IT DOES: puts the record times together as a controller pak's file has them, laps and whole races
   HOW: every track that is raced, with every vehicle
   WAITS: no
   entry: the game, room for pakTimesBytes; exit: the bytes */
void timesPack(GameState *game, u8 *data) {
    u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 vehicle;
    s32 count;

    memset(data, 0, pakTimesBytes());
    levelGetCounts(&levels, &worlds);
    at = data + PAK_TIMES_HEAD;
    count = 0;
    for (level = 0; level < levels; level++) {
        if (levelGetRaceType(level) != 0 || savedTrack(level) < 0) {
            continue;
        }
        for (vehicle = 0; vehicle < VEHICLES; vehicle++, at += PAK_TIME_BYTES, count++) {
            at[0] = savedTrack(level);
            at[1] = vehicle;
            timesPut(at + 2, game, level, vehicle, TIMES_LAPS | TIMES_RACES);
        }
    }
    savedPut32(data, FILE_ALL_TIMES);
    savedPut16(data + 4, savedSum(data + PAK_TIMES_HEAD, count * PAK_TIME_BYTES));
    savedPut16(data + 6, count);
}

/* timesFromPak: the other way round
   Entry: the game, the file's bytes, how many; exit: its records, FALSE when the file is spoiled */
static s32 timesFromPak(GameState *game, const u8 *data, s32 size) {
    const u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 count;

    count = savedGet16(data + 6);
    if (PAK_TIMES_HEAD + count * PAK_TIME_BYTES > size
        || savedGet16(data + 4) != savedSum(data + PAK_TIMES_HEAD, count * PAK_TIME_BYTES)) {
        return FALSE;
    }
    levelGetCounts(&levels, &worlds);
    for (at = data + PAK_TIMES_HEAD; count > 0; count--, at += PAK_TIME_BYTES) {
        for (level = 0; level < levels; level++) {
            if (savedTrack(level) == at[0] && at[1] < VEHICLES) {
                timesTake(at + 2, game, level, at[1], TIMES_LAPS | TIMES_RACES);
            }
        }
    }
    return TRUE;
}

/* @implements 0x80073C4C us pakGameBytes
   WHAT IT DOES: the size of an adventure's file on a controller pak
   HOW: the word FILE_ALL_GAME and the adventure, in whole pages
   WAITS: no
   entry: nothing; exit: bytes */
s32 pakGameBytes(void) {
    return (4 + GAME_BYTES + PAK_PAGE - 1) & ~(PAK_PAGE - 1);
}

/* @implements 0x80073C54 us pakTimesBytes
   WHAT IT DOES: the size of the record times' file on a controller pak
   HOW: as many pages as the tracks that are raced need
   WAITS: no
   entry: nothing; exit: bytes */
s32 pakTimesBytes(void) {
    s32 levels;
    s32 worlds;
    s32 level;
    s32 size;

    levelGetCounts(&levels, &worlds);
    size = PAK_TIMES_HEAD;
    for (level = 0; level < levels; level++) {
        if (levelGetRaceType(level) == 0 && savedTrack(level) >= 0) {
            size += VEHICLES * PAK_TIME_BYTES;
        }
    }
    return (size + PAK_PAGE - 1) & ~(PAK_PAGE - 1);
}

/* @implements 0x80073C5C us pakFreeExtension
   WHAT IT DOES: finds a letter for a new file of adventures or times
   HOW: the one after the highest in use; when that is Z, the first that is free
   WAITS: no
   entry: controller, PAK_FILE_GAME or other: times; exit: the letter as a string, a PAK_ result */
s32 pakFreeExtension(s32 controller, s32 type, char *extension) {
    char *names[PAK_FILES];
    char *extensions[PAK_FILES];
    u8 types[PAK_FILES];
    s32 sizes[PAK_FILES];
    s32 i;
    s32 usedLetters;
    u8 letter;
    s32 result;

    letter = ' ';
    usedLetters = 0;
    result = pakListFiles(controller, PAK_FILES, names, extensions, sizes, types);
    if (result == PAK_OK) {
        for (i = 0; i < PAK_FILES; i++) {
            if (names[i] == NULL) {
                continue;
            }
            if (type == PAK_FILE_GAME) {
                if (memcmp(names[i], "DKRACING-ADV", strlen("DKRACING-ADV")) != 0) {
                    continue;
                }
            } else if (memcmp(names[i], "DKRACING-TIMES", strlen("DKRACING-TIMES")) != 0) {
                continue;
            }
            if (letter < (u8) extensions[i][0]) {
                letter = extensions[i][0];
            }
            usedLetters |= 1 << (((u8) extensions[i][0] - LETTER_FIRST) & 31);
        }
        if (letter == ' ') {
            letter = LETTER_FIRST;
        } else if (letter == LETTER_LAST) {
            for (letter = LETTER_FIRST; letter <= LETTER_LAST; letter++) {
                if (!(usedLetters & 1)) {
                    break;
                }
                usedLetters >>= 1;
            }
        } else {
            letter++;
        }
        extension[0] = letter;
        extension[1] = '\0';
    }
    return result;
}

/* @implements 0x80073E1C us pakLoadGame
   WHAT IT DOES: loads an adventure from a controller pak
   HOW: finds the file by its extension; an adventure that is empty counts as not found
   WAITS: no
   entry: controller, extension, the game; exit: the game, a PAK_ result with the controller */
s32 pakLoadGame(s32 controller, char *extension, GameState *game) {
    u8 *data;
    s32 result;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return PAK_RESULT(controller, result);
    }
    result = pakFindFile(controller, "DKRACING-ADV", extension, &file);
    if (result == PAK_OK) {
        result = pakFileSize(controller, file, &size);
        if (size == 0) {
            result = PAK_ERROR;
        }
        if (result == PAK_OK) {
            data = memAllocSafe(size + 2 * TIMES_BYTES, COLOUR_LOAD);
            result = pakReadFile(controller, file, data, size);
            if (result == PAK_OK) {
                if (savedGet32(data) == FILE_ALL_GAME && size >= 4 + GAME_BYTES) {
                    if (!gameTake(game, data + 4)) {
                        result = PAK_ERROR;
                    } else if (game->newGame) {
                        result = PAK_NOT_FOUND;
                    }
                } else if (savedGet32(data) == FILE_GAME) {
                    gameUnpack(game, data + 4);
                    if (game->newGame) {
                        result = PAK_NOT_FOUND;
                    }
                } else {
                    result = PAK_ERROR;
                }
            }
            memFree(data);
        }
    }
    if (result != PAK_OK) {
        result |= controller << 30;
    }
    return result;
}

/* @implements 0x80073F5C us pakSaveGame
   WHAT IT DOES: saves an adventure as a new file on a controller pak
   HOW: under the next free letter
   WAITS: no
   entry: controller, the game; exit: a PAK_ result with the controller */
s32 pakSaveGame(s32 controller, GameState *game) {
    char extension[8];
    u8 *data;
    s32 result;
    s32 size;

    size = pakGameBytes();
    data = memAllocSafe(size, COLOUR_SAVE);
    savedPut32(data, FILE_ALL_GAME);
    gamePack(game, data + 4);
    result = pakFreeExtension(controller, PAK_FILE_GAME, extension);
    if (result == PAK_OK) {
        result = pakWriteFile(controller, -1, "DKRACING-ADV", extension, data, size);
    }
    memFree(data);
    if (result != PAK_OK) {
        result |= controller << 30;
    }
    return result;
}

/* @implements 0x80074018 us pakLoadTimes
   WHAT IT DOES: loads the record times from a controller pak
   HOW: finds the file by its extension
   WAITS: no
   entry: controller, extension, the game; exit: its records, a PAK_ result with the controller */
s32 pakLoadTimes(s32 controller, char *extension, GameState *game) {
    u8 *data;
    s32 result;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return PAK_RESULT(controller, result);
    }
    result = pakFindFile(controller, "DKRACING-TIMES", extension, &file);
    if (result == PAK_OK) {
        result = pakFileSize(controller, file, &size);
        if (size == 0) {
            result = PAK_ERROR;
        }
        if (result == PAK_OK) {
            data = memAllocSafe(size + 2 * TIMES_BYTES, COLOUR_LOAD);
            result = pakReadFile(controller, file, data, size);
            if (result == PAK_OK) {
                if (savedGet32(data) == FILE_ALL_TIMES) {
                    result = timesFromPak(game, data, size) ? PAK_OK : PAK_ERROR;
                } else if (savedGet32(data) == FILE_TIMES) {
                    timesUnpack(game, data + 4, TIMES_LAPS | TIMES_RACES);
                } else {
                    result = PAK_ERROR;
                }
            }
            memFree(data);
        }
    }
    if (result != PAK_OK) {
        result |= controller << 30;
    }
    return result;
}

/* @implements 0x80074148 us pakSaveTimes
   WHAT IT DOES: saves the record times as a new file on a controller pak
   HOW: under the next free letter
   WAITS: no
   entry: controller, the game; exit: a PAK_ result with the controller */
s32 pakSaveTimes(s32 controller, GameState *game) {
    u8 *data;
    s32 result;
    s32 size;
    char extension[8];

    size = pakTimesBytes();
    data = memAllocSafe(size, COLOUR_SAVE);
    timesPack(game, data);
    result = pakFreeExtension(controller, PAK_FILE_TIMES, extension);
    if (result == PAK_OK) {
        result = pakWriteFile(controller, -1, "DKRACING-TIMES", extension, data, size);
    }
    memFree(data);
    if (result != PAK_OK) {
        result |= controller << 30;
    }
    return result;
}

/* the file of the adventures; one that is missing or spoiled has none. exit: room for ADVENTURES_BYTES */
static void adventuresRead(u8 *data) {
    MachineSaveRead(MACHINE_SAVE_ADVENTURES, 0, ADVENTURES_BYTES, data);
    if (savedGet32(data) != ADVENTURES_MARK) {
        memset(data, 0, ADVENTURES_BYTES);
    }
}

/* writes one adventure into the file, as GAME_BYTES; the others stay as they are */
static void adventureWrite(s32 slot, const u8 *game) {
    u8 *data;

    data = memAllocSafe(ADVENTURES_BYTES, COLOUR_SAVE);
    adventuresRead(data);
    savedPut32(data, ADVENTURES_MARK);
    memcpy(data + ADVENTURES_HEAD + slot * GAME_BYTES, game, GAME_BYTES);
    MachineSaveWrite(MACHINE_SAVE_ADVENTURES, ADVENTURES_BYTES, data);
    memFree(data);
}

/* @implements 0x80074204 us gameLoad
   WHAT IT DOES: loads one of the three adventures
   HOW: from their file; what was never written there comes from the cartridge's bytes
   WAITS: no
   entry: slot, the game; exit: 1 for a new game, 0 for one that was saved */
s32 gameLoad(s32 slot, GameState *game) {
    u8 old[OLD_GAME_BYTES];
    u8 *data;

    data = memAllocSafe(ADVENTURES_BYTES, COLOUR_LOAD);
    adventuresRead(data);
    if (slot >= ADVENTURES) {
        slot = ADVENTURES - 1;
    }
    if (!gameTake(game, data + ADVENTURES_HEAD + slot * GAME_BYTES)) {
        MachineSaveRead(MACHINE_SAVE_OLD_EEPROM, EEPROM_OFFSET(slot * GAME_BLOCKS), OLD_GAME_BYTES, old);
        gameUnpack(game, old);
    }
    memFree(data);
    return game->newGame;
}

/* @implements 0x8007431C us gameErase
   WHAT IT DOES: makes an adventure new, in memory and in the file
   HOW: the file says that it was erased, so that the cartridge's bytes do not bring it back
   WAITS: no
   entry: slot, the game; exit: the game */
void gameErase(s32 slot, GameState *game) {
    s32 i;
    s32 levels;
    s32 worlds;
    u8 data[GAME_BYTES];

    levelGetCounts(&levels, &worlds);
    for (i = 0; i < levels; i++) {
        game->courseFlags[i] = 0;
    }
    for (i = 0; i < worlds; i++) {
        game->balloons[i] = 0;
    }
    game->trophies = 0;
    game->bosses = 0;
    game->challengeFlags = 0;
    game->cutsceneFlags = 0;
    game->newGame = 1;
    memset(data, 0, GAME_BYTES);
    data[GAME_STATE] = GAME_ERASED;
    adventureWrite(slot < ADVENTURES ? slot : ADVENTURES - 1, data);
}

/* @implements 0x800744DC us gameSave
   WHAT IT DOES: saves an adventure
   HOW: in the file of the three
   WAITS: no
   entry: slot, the game; exit: 0 */
s32 gameSave(s32 slot, GameState *game) {
    u8 data[GAME_BYTES];

    gamePack(game, data);
    adventureWrite(slot < ADVENTURES ? slot : ADVENTURES - 1, data);
    return 0;
}

/* @implements 0x800745D0 us timesLoad
   WHAT IT DOES: loads the record times, laps, whole races or both
   HOW: from their file; what was never saved is the game's own first time
   WAITS: no
   entry: the game, which halves; exit: its records; 0 */
s32 timesLoad(GameState *game, u8 halves) {
    u8 *data;
    u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 vehicle;

    gameStateLoadTimes(game, halves);
    data = memAllocSafe(TIMES_FILE_BYTES, COLOUR_LOAD);
    timesFileRead(data);
    levelGetCounts(&levels, &worlds);
    for (level = 0; level < levels; level++) {
        for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
            at = timesAt(data, level, vehicle);
            if (at != NULL) {
                timesTake(at, game, level, vehicle, halves);
            }
        }
    }
    memFree(data);
    return 0;
}

/* @implements 0x800746F0 us timesSave
   WHAT IT DOES: saves the record times, laps, whole races or both
   HOW: in their file, every race with every vehicle; the rest of the file stays as it is
   WAITS: no
   entry: the game, which halves; exit: 0 */
s32 timesSave(GameState *game, u8 halves) {
    u8 *data;
    u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 vehicle;

    data = memAllocSafe(TIMES_FILE_BYTES, COLOUR_SAVE);
    timesFileRead(data);
    levelGetCounts(&levels, &worlds);
    for (level = 0; level < levels; level++) {
        for (vehicle = 0; vehicle < VEHICLES && levelGetRaceType(level) == 0; vehicle++) {
            at = timesAt(data, level, vehicle);
            if (at != NULL) {
                timesPut(at, game, level, vehicle, halves);
            }
        }
    }
    savedPut32(data, TIMES_MARK);
    savedPut16(data + 4, savedSum(data + TIMES_HEAD, TIMES_FILE_BYTES - TIMES_HEAD));
    MachineSaveWrite(MACHINE_SAVE_TIMES, TIMES_FILE_BYTES, data);
    memFree(data);
    return 0;
}

/* @implements 0x8007480C us settingsChecksum
   WHAT IT DOES: the checksum of the settings as the cartridge has them
   HOW: 5 and the sum of the 14 groups of four bits below the checksum's own byte
   WAITS: no
   entry: the settings; exit: the sum */
s32 settingsChecksum(u64 settings) {
    s32 i;
    s32 sum;

    sum = CHECKSUM_START;
    for (i = 0; i < 14; i++) {
        sum += (s32) ((settings >> (i << 2)) & 0xF);
    }
    return sum;
}

/* @implements 0x80074874 us settingsLoad
   WHAT IT DOES: loads the settings
   HOW: from their file; without one from the cartridge's bytes, whose highest byte is a checksum; without those
        subtitles and bit 24 on, all else off
   WAITS: no
   entry: the settings; exit: the same; 1 */
s32 settingsLoad(u64 *settings) {
    u8 data[SETTINGS_BYTES];
    u8 *from;

    from = data + SETTINGS_HEAD;
    MachineSaveRead(MACHINE_SAVE_SETTINGS, 0, SETTINGS_BYTES, data);
    if (savedGet32(data) == SETTINGS_MARK && savedGet16(data + 4) == savedSum(from, 8)) {
        *settings = (u64) savedGet32(from) << 32 | savedGet32(from + 4);
        return 1;
    }
    MachineSaveRead(MACHINE_SAVE_OLD_EEPROM, EEPROM_OFFSET(SETTINGS_BLOCK), 8, from);
    *settings = (u64) savedGet32(from) << 32 | savedGet32(from + 4);
    if (settingsChecksum(*settings) == (s32) (*settings >> 56)) {
        *settings = *settings << 8 >> 8;
    } else {
        *settings = SETTINGS_FIRST;
    }
    return 1;
}

/* @implements 0x8007497C us settingsSave
   WHAT IT DOES: saves the settings
   HOW: in their file, with a sum
   WAITS: no
   entry: the settings; exit: 1 */
s32 settingsSave(u64 *settings) {
    u8 data[SETTINGS_BYTES];

    memset(data, 0, SETTINGS_BYTES);
    savedPut32(data, SETTINGS_MARK);
    savedPut32(data + SETTINGS_HEAD, *settings >> 32);
    savedPut32(data + SETTINGS_HEAD + 4, *settings);
    savedPut16(data + 4, savedSum(data + SETTINGS_HEAD, 8));
    MachineSaveWrite(MACHINE_SAVE_SETTINGS, SETTINGS_BYTES, data);
    return 1;
}
