/* savefile.c: the adventures, the record times and the settings: packed bit by bit, in the
 * cartridge's EEPROM and as files on a controller pak.
 */
#include "save.h"
#include "level.h"

#define COLOUR_LOAD 0xFF
#define COLOUR_SAVE 0xFFFFFFFF
#define SETTINGS_BYTES 8
#define TIMES_ROOM 512                  /* for timesPack, whose races have no end but the levels' */
#define CHECKSUM_START 5
#define BONUS_TIMES_BYTES (2 + BONUS_LEVELS * VEHICLES * 8)
#define LETTER_FIRST 'A'
#define LETTER_LAST 'Z'

/* the levels whose flags are saved with two bits each: races, bosses and kind 8 */
#define LEVEL_HAS_FLAGS(kind) ((kind) == 0 || ((kind) & 0x40) || (kind) == 8)
#define LEVEL_FLAG_BITS 68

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

/* @implements 0x80072E28 us packWrite
   WHAT IT DOES: appends bits to packed data
   HOW: the highest bit first; the byte in hand is stored after each call too
   WAITS: no
   entry: how many bits, their value; exit: gPackData */
void packWrite(s32 bits, u32 value) {
    u32 bit;

    if (bits > 0) {
        bit = 1 << (bits - 1);
        while (bits != 0) {
            if (gPackBit == 0) {
                *gPackData = gPackByte;
                gPackData++;
                gPackByte = 0;
                gPackBit = 128;
            }
            if (value & bit) {
                gPackByte |= gPackBit;
            }
            bit >>= 1;
            gPackBit >>= 1;
            bits--;
        }
        *gPackData = gPackByte;
    }
}

/* @implements 0x8007306C us gameUnpack
   WHAT IT DOES: reads an adventure out of its 40 bytes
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
    for (i = 2; i < GAME_BYTES; i++) { sum -= data[i]; }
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

/* @implements 0x800732E8 us gamePack
   WHAT IT DOES: packs an adventure into 40 bytes
   HOW: the checksum goes in last, over the place left for it
   WAITS: no
   entry: the game, room for the bytes; exit: the bytes */
void gamePack(GameState *game, u8 *data) {
    s32 levels;
    s32 worlds;
    s32 i;
    s32 used;
    s32 kind;
    s16 sum;
    u8 flags;

    levelGetCounts(&levels, &worlds);
    levels = levelCountOwn();
    gPackData = data;
    gPackByte = 0;
    gPackBit = 128;
    packWrite(16, 0);
    for (i = 0, used = 0; i < levels; i++) {
        kind = levelGetRaceType(i);
        if (LEVEL_HAS_FLAGS(kind)) {
            flags = 0;
            if (game->courseFlags[i] & 1) {
                flags++;
            }
            if (game->courseFlags[i] & 2) {
                flags++;
            }
            if (game->courseFlags[i] & 4) {
                flags++;
            }
            packWrite(2, flags);
            used += 2;
        }
    }
    packWrite(LEVEL_FLAG_BITS - used, 0);
    packWrite(6, game->challengeFlags);
    packWrite(10, game->trophies);
    packWrite(12, game->bosses);
    for (i = 0; i < worlds; i++) {
        packWrite(7, game->balloons[i]);
    }
    packWrite(3, game->ttAmuletPieces);
    packWrite(3, game->bossAmuletPieces);
    for (i = 0; i < worlds; i++) {
        packWrite(16, (game->courseFlags[levelGetHub(i)] >> 16) & 0xFFFF);
    }
    packWrite(8, game->keys);
    packWrite(32, game->cutsceneFlags);
    packWrite(16, game->playerName);
    packWrite(8, 0);
    sum = CHECKSUM_START;
    for (i = 2; i < GAME_BYTES; i++) {
        sum += data[i];
    }
    gPackData = data;
    gPackByte = 0;
    gPackBit = 128;
    packWrite(16, sum);
}

/* the sum of the bonus tracks' saved times, over all but its own two bytes */
static s32 bonusTimesSum(const u8 *data) {
    s32 i;
    s32 sum;

    sum = CHECKSUM_START;
    for (i = 2; i < BONUS_TIMES_BYTES; i++) {
        sum += data[i];
    }
    return sum & 0xFFFF;
}

static s32 bonusTimeGet(const u8 *at) {
    return at[0] << 8 | at[1];
}

static void bonusTimePut(u8 *at, s32 value) {
    at[0] = value >> 8;
    at[1] = value;
}

/* where a bonus track's times for a vehicle are: the lap, who made it, the race, who made it */
#define BONUS_TIMES_AT(bonus, vehicle) (2 + (((bonus) - 1) * VEHICLES + (vehicle)) * 8)

/* bonusTimesLoad: the record times of the DS cartridge's tracks. The cartridge's save has no room for them:
   they are in a file of their own. What was never saved stays as it is
   Entry: the game, which halves; exit: its records */
void bonusTimesLoad(GameState *game, u8 halves) {
    u8 data[BONUS_TIMES_BYTES];
    u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 vehicle;
    s32 bonus;

    MachineBonusTimesRead(BONUS_TIMES_BYTES, data);
    if (bonusTimeGet(data) != bonusTimesSum(data)) {
        return;
    }
    levelGetCounts(&levels, &worlds);
    for (level = levelCountOwn(); level < levels; level++) {
        bonus = levelIsBonus(level);
        for (vehicle = 0; vehicle < VEHICLES && bonus <= BONUS_LEVELS; vehicle++) {
            at = &data[BONUS_TIMES_AT(bonus, vehicle)];
            if ((halves & TIMES_LAPS) && bonusTimeGet(at) != 0) {
                game->recordsB[vehicle][level] = bonusTimeGet(at);
                game->recordsA[vehicle][level] = bonusTimeGet(at + 2);
            }
            if ((halves & TIMES_RACES) && bonusTimeGet(at + 4) != 0) {
                game->recordsD[vehicle][level] = bonusTimeGet(at + 4);
                game->recordsC[vehicle][level] = bonusTimeGet(at + 6);
            }
        }
    }
}

/* bonusTimesSave: saves them; those of a track this game was built without stay as they are
   Entry: the game, which halves; exit: nothing */
void bonusTimesSave(GameState *game, u8 halves) {
    u8 data[BONUS_TIMES_BYTES];
    u8 *at;
    s32 levels;
    s32 worlds;
    s32 level;
    s32 vehicle;
    s32 bonus;

    levelGetCounts(&levels, &worlds);
    level = levelCountOwn();
    if (level == levels) {
        return;
    }
    MachineBonusTimesRead(BONUS_TIMES_BYTES, data);
    if (bonusTimeGet(data) != bonusTimesSum(data)) {
        memset(data, 0, BONUS_TIMES_BYTES);
    }
    for (; level < levels; level++) {
        bonus = levelIsBonus(level);
        for (vehicle = 0; vehicle < VEHICLES && bonus <= BONUS_LEVELS; vehicle++) {
            at = &data[BONUS_TIMES_AT(bonus, vehicle)];
            if (halves & TIMES_LAPS) {
                bonusTimePut(at, game->recordsB[vehicle][level]);
                bonusTimePut(at + 2, game->recordsA[vehicle][level]);
            }
            if (halves & TIMES_RACES) {
                bonusTimePut(at + 4, game->recordsD[vehicle][level]);
                bonusTimePut(at + 6, game->recordsC[vehicle][level]);
            }
        }
    }
    bonusTimePut(data, bonusTimesSum(data));
    MachineBonusTimesWrite(BONUS_TIMES_BYTES, data);
}

/* @implements 0x80073588 us timesUnpack
   WHAT IT DOES: reads the record times out of their bytes, laps, whole races or both
   HOW: sets them to the game's own first; a half with a wrong checksum keeps those
   WAITS: no
   entry: the game, 384 bytes, which halves; exit: the game's records */
void timesUnpack(GameState *game, u8 *data, u8 halves) {
    s32 levels;
    s32 worlds;
    s32 i;
    s16 sum;
    s16 vehicles;

    gameStateLoadTimes(game, halves);
    levelGetCounts(&levels, &worlds);
    levels = levelCountOwn();
    bonusTimesLoad(game, halves);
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
   WHAT IT DOES: packs all record times into 384 bytes
   HOW: laps first, then whole races, 192 bytes and a checksum each; only the laps stop at 48 times
   WAITS: no
   entry: the game, room for the bytes; exit: the bytes */
void timesPack(GameState *game, u8 *data) {
    s32 levels;
    s32 worlds;
    s32 i;
    s32 count;
    s16 sum;
    s16 vehicles;

    levelGetCounts(&levels, &worlds);
    levels = levelCountOwn();
    gPackData = data;
    gPackByte = 0;
    gPackBit = 128;
    packWrite(16, 0);
    count = 0;
    for (i = 0; i < levels; i++) {
        if (levelGetRaceType(i) == 0) {
            vehicles = levelGetVehicles(i);
            if (vehicles & 1) {
                packWrite(16, game->recordsB[0][i]);
                packWrite(16, game->recordsA[0][i]);
                count++;
            }
            if (vehicles & 2) {
                packWrite(16, game->recordsB[1][i]);
                packWrite(16, game->recordsA[1][i]);
                count++;
            }
            if (vehicles & 4) {
                packWrite(16, game->recordsB[2][i]);
                packWrite(16, game->recordsA[2][i]);
                count++;
            }
            if (count >= 48) {
                break;
            }
        }
    }
    gPackData = data;
    gPackByte = 0;
    gPackBit = 128;
    for (i = 2, sum = CHECKSUM_START; i < TIMES_BYTES; i++) {
        sum += gPackData[i];
    }
    packWrite(16, sum);
    gPackData = data + TIMES_BYTES;
    gPackByte = 0;
    gPackBit = 128;
    packWrite(16, 0);
    for (i = 0; i < levels; i++) {
        if (levelGetRaceType(i) == 0) {
            vehicles = levelGetVehicles(i);
            if (vehicles & 1) {
                packWrite(16, game->recordsD[0][i]);
                packWrite(16, game->recordsC[0][i]);
            }
            if (vehicles & 2) {
                packWrite(16, game->recordsD[1][i]);
                packWrite(16, game->recordsC[1][i]);
            }
            if (vehicles & 4) {
                packWrite(16, game->recordsD[2][i]);
                packWrite(16, game->recordsC[2][i]);
            }
        }
    }
    gPackData = data + TIMES_BYTES;
    gPackByte = 0;
    gPackBit = 128;
    for (i = 2, sum = CHECKSUM_START; i < TIMES_BYTES; i++) {
        sum += gPackData[i];
    }
    packWrite(16, sum);
}

/* @implements 0x80073C4C us pakGameBytes
   WHAT IT DOES: the size of an adventure's file on a controller pak
   HOW: one page
   WAITS: no
   entry: nothing; exit: bytes */
s32 pakGameBytes(void) {
    return 256;
}

/* @implements 0x80073C54 us pakTimesBytes
   WHAT IT DOES: the size of the record times' file on a controller pak
   HOW: two pages
   WAITS: no
   entry: nothing; exit: bytes */
s32 pakTimesBytes(void) {
    return 512;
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
            data = memAllocSafe(size + TIMES_ROOM, COLOUR_LOAD);
            result = pakReadFile(controller, file, data, size);
            if (result == PAK_OK) {
                if (savedGet32(data) == FILE_GAME) {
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
    savedPut32(data, FILE_GAME);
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
            data = memAllocSafe(size + TIMES_ROOM, COLOUR_LOAD);
            result = pakReadFile(controller, file, data, size);
            if (result == PAK_OK) {
                if (savedGet32(data) == FILE_TIMES) {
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
    savedPut32(data, FILE_TIMES);
    timesPack(game, data + 4);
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

/* where an adventure is in the EEPROM */
static s32 gameOffset(s32 slot) {
    return EEPROM_OFFSET(slot == 0 || slot == 1 ? slot * GAME_BLOCKS : 2 * GAME_BLOCKS);
}

/* @implements 0x80074204 us gameLoad
   WHAT IT DOES: loads one of the three adventures from the EEPROM
   HOW: one that is empty or spoiled is erased there too
   WAITS: no
   entry: slot, the game; exit: 1 for a new game, 0 for one that was saved */
s32 gameLoad(s32 slot, GameState *game) {
    u8 data[GAME_BYTES];

    MachineEepromRead(gameOffset(slot), GAME_BYTES, data);
    gameUnpack(game, data);
    if (game->newGame) {
        gameErase(slot, game);
    }
    return game->newGame;
}

/* @implements 0x8007431C us gameErase
   WHAT IT DOES: makes an adventure new, in memory and in the EEPROM
   HOW: writes 255 over its five blocks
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
    memset(data, 255, GAME_BYTES);
    MachineEepromWrite(gameOffset(slot), GAME_BYTES, data);
}

/* @implements 0x800744DC us gameSave
   WHAT IT DOES: saves an adventure in the EEPROM
   HOW: packed into five blocks
   WAITS: no
   entry: slot, the game; exit: 0 */
s32 gameSave(s32 slot, GameState *game) {
    u8 data[GAME_BYTES];

    gamePack(game, data);
    MachineEepromWrite(gameOffset(slot), GAME_BYTES, data);
    return 0;
}

/* @implements 0x800745D0 us timesLoad
   WHAT IT DOES: loads the record times from the EEPROM, laps, whole races or both
   HOW: 24 blocks each
   WAITS: no
   entry: the game, which halves; exit: its records; 0 */
s32 timesLoad(GameState *game, u8 halves) {
    u8 data[2 * TIMES_BYTES];

    if (halves & TIMES_LAPS) {
        MachineEepromRead(EEPROM_OFFSET(LAPS_FIRST_BLOCK), TIMES_BYTES, data);
        timesUnpack(game, data, TIMES_LAPS);
    }
    if (halves & TIMES_RACES) {
        MachineEepromRead(EEPROM_OFFSET(RACES_FIRST_BLOCK), TIMES_BYTES, data + TIMES_BYTES);
        timesUnpack(game, data, TIMES_RACES);
    }
    return 0;
}

/* @implements 0x800746F0 us timesSave
   WHAT IT DOES: saves the record times in the EEPROM, laps, whole races or both
   HOW: 24 blocks each
   WAITS: no
   entry: the game, which halves; exit: 0 */
s32 timesSave(GameState *game, u8 halves) {
    u8 *data;

    data = memAllocSafe(TIMES_ROOM, COLOUR_SAVE);
    timesPack(game, data);
    bonusTimesSave(game, halves);
    if (halves & TIMES_LAPS) {
        MachineEepromWrite(EEPROM_OFFSET(LAPS_FIRST_BLOCK), TIMES_BYTES, data);
    }
    if (halves & TIMES_RACES) {
        MachineEepromWrite(EEPROM_OFFSET(RACES_FIRST_BLOCK), TIMES_BYTES, data + TIMES_BYTES);
    }
    memFree(data);
    return 0;
}

/* @implements 0x8007480C us settingsChecksum
   WHAT IT DOES: the checksum of the settings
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
   WHAT IT DOES: loads the settings from the EEPROM
   HOW: with a wrong checksum: subtitles and bit 24 on, all else off, and a new checksum
   WAITS: no
   entry: the settings; exit: the same; 1 */
s32 settingsLoad(u64 *settings) {
    u8 data[SETTINGS_BYTES];

    MachineEepromRead(EEPROM_OFFSET(SETTINGS_BLOCK), SETTINGS_BYTES, data);
    *settings = (u64) savedGet32(data) << 32 | savedGet32(data + 4);
    if (settingsChecksum(*settings) != (s32) (*settings >> 56)) {
        *settings = 0x3000000;
        *settings |= (u64) settingsChecksum(*settings) << 56;
    }
    return 1;
}

/* @implements 0x8007497C us settingsSave
   WHAT IT DOES: saves the settings in the EEPROM
   HOW: puts the checksum into the highest byte first
   WAITS: no
   entry: the settings; exit: the same with the checksum; 1 */
s32 settingsSave(u64 *settings) {
    u8 data[SETTINGS_BYTES];

    *settings <<= 8;
    *settings >>= 8;
    *settings |= (u64) settingsChecksum(*settings) << 56;
    savedPut32(data, *settings >> 32);
    savedPut32(data + 4, *settings);
    MachineEepromWrite(EEPROM_OFFSET(SETTINGS_BLOCK), SETTINGS_BYTES, data);
    return 1;
}
