/* saveGame.cpp: the game's own files on the save chip. Kind 7 is a saved game, three at most, numbered by place: options
   and progress. Kind 8, only one, is shared by all: language, records and the friends of the wireless service. Kind 2
   are recorded voices. A file is written in steps while the game goes on, the new one first and then the old one deleted; what is asked
   for meanwhile waits. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"
#include "savechip.h"

#define KIND_VOICE 2
#define KIND_GAME 7
#define KIND_COMMON 8
#define GAME_SIZE 0x328
#define COMMON_SIZE 0xDC8
#define FILE_VERSION 0x30000                    /* the first word of a file: this and its size */
#define FIRST_PART 0x28                         /* the progress of the adventure, then the rest up to the records */
#define SECOND_PART 0xF0
#define LAST_ID 0xFFE0
#define NO_ID 0xFFFF

/* what waits to be done */
#define WAIT_GAME 1
#define WAIT_COMMON 2
#define WAIT_DELETE 4

typedef struct {
    u8 busy;                                    /* 00 */
    u8 loadedOk;                                /* 01: the last saved game was good */
    u8 hasOld;                                  /* 02: a file is to be deleted */
    u8 begins;                                  /* 03: the next step starts to write or delete */
    u8 writesFirst;                             /* 04 */
    u8 deletes;                                 /* 05 */
    u8 commonOk;                                /* 06 */
    u8 pad07;
    u16 percent;                                /* 08 */
    u8 pad0A[2];
    void *data;                                 /* 0C */
    s32 size;                                   /* 10 */
    SaveJob *job;                               /* 14 */
    u32 waiting;                                /* 18 */
    s32 waitingSlot;                            /* 1C */
    s32 index;                                  /* 20: of the old file, -1 none */
    u32 later;                                  /* 24: the same, for the next change of scene */
    s32 laterSlot;                              /* 28 */
    void *file;                                 /* 2C */
    SaveDir *dir;                               /* 30 */
    SaveHeader header;                          /* 34 */
} SaveState;                                    /* 4C */

typedef struct { u32 version; s32 language; Records records; u8 friends[0x9C0]; } CommonFile;
typedef struct { u32 version; GameOptions options; u8 first[FIRST_PART]; u8 second[SECOND_PART]; } GameFile;

extern SaveState saveState;

s32 saveChipGetState(void);
void *saveDataGetFile(void *data);
s32 saveJobGetProgress(SaveJob *job);
void saveDirFree(SaveDir *dir);
u16 saveSum(void *data, s32 size);
void *saveFileRead(s32 kind, s32 id, s32 *size);
s32 saveDirFind(SaveDir *dir, s32 id);
u32 saveDirGetFreeId(SaveDir *dir);
s32 lowestFree(s32 *numbers, s32 count);
void textCopy(const u16 *from, u16 *to);
s32 textLength(const u16 *text);
void rumbleSwitchOn(void);
void rumbleSwitchOff(void);
void musicSetVolume(s32 volume, s32 frames);
void soundSetEffectsVolume(fx32 volume, s32 frames);
void *heapAllocAligned(u32 size, s32 align, s32 heap);
void heapFree(void *p);
void *arrayNewTagged(u32 size, s32 align);
void arrayFree(void *p);
BOOL savesAreOpen(void);
SaveJob *savesWrite(s32 kind, void *file, s32 size, s32 serial);
s32 savesStepWrite(SaveJob **job);               /* 0 over, 1 goes on */
SaveJob *savesDelete(SaveEntry *entry);
void *savesMakeFile(SaveHeader *header, void *data, s32 size);
SaveDir *savesGetDir(s32 kind);
void *savesReadFile(SaveDir *dir, s32 index, s32 *size);
void savesFailed(void);                       /* shows that the chip failed; never comes back */

BOOL saveLoadCommonFile(void);
BOOL saveLoadGameFile(s32 slot, GameOptions *options, void *first, void *second);
void saveLoadGameInto(s32 slot, GameOptions *options, void *first, void *second);
BOOL saveStep(s32 *percent);
BOOL saveGameIn(s32 slot);
BOOL saveDeleteGame(s32 slot);
BOOL saveCommon(void);
BOOL saveUnpackCommon(void *file);
void *savePackCommon(s32 *size);
BOOL saveUnpackGame(void *file, GameOptions *options, void *first, void *second);
void *savePackGame(s32 *size);
void saveReadLetters1(u16 *letters, s32 *count);
void saveReadLetters(s32 which, u16 *letters, s32 *count);
BOOL saveReadLetterFiles(s32 which, u16 *letters, s32 *count);
BOOL saveReadNameFile(s32 slot, u16 *name);
u16 saveFindFreeId(SaveDir *dir);

/* @implements main:02040444 ds saveLoadCommon */
void saveLoadCommon(void) {
    if (!saveLoadCommonFile())
        savesFailed();
}

/* @implements main:02040454 ds saveLoadCommonFile */
BOOL saveLoadCommonFile(void) {
    s32 size;
    SaveDir *dir;

    OS_EnableIrq();
    dir = savesGetDir(KIND_COMMON);
    if (dir->count == 0) {
        saveState.commonOk = FALSE;
    } else if (dir->count != 1) {
        saveState.commonOk = FALSE;
    } else {
        void *data = savesReadFile(dir, 0, &size);
        saveState.commonOk = saveUnpackCommon(data);
        heapFree(saveDataGetFile(data));
    }
    saveDirFree(dir);
    return TRUE;
}

/* @implements main:020404B0 ds saveCommonIsOk */
u8 saveCommonIsOk(void) {
    return saveState.commonOk;
}

/* @implements main:020404BC ds saveBeginCommon */
BOOL saveBeginCommon(void) {
    SaveDir *dir;

    if (saveState.busy == TRUE)
        return FALSE;
    saveState.busy = TRUE;
    saveState.data = savePackCommon(&saveState.size);
    saveState.header.info.what = KIND_COMMON;
    saveState.header.info.id = 0;
    saveState.header.sum = saveSum(saveState.data, saveState.size);
    OS_EnableIrq();
    dir = savesGetDir(KIND_COMMON);
    saveState.dir = dir;
    saveState.deletes = FALSE;
    saveState.begins = TRUE;
    if (dir->count == 0) {
        saveState.hasOld = FALSE;
        saveState.writesFirst = FALSE;
    } else {
        saveState.index = 0;
        saveState.hasOld = TRUE;
        saveState.writesFirst = TRUE;
    }
    if (!saveState.hasOld) {
        saveDirFree(dir);
        saveState.dir = NULL;
    }
    saveStep(NULL);
    return TRUE;
}

/* @implements main:02040540 ds saveLoadGame
   and lets the options take effect */
void saveLoadGame(s32 slot) {
    saveLoadGameInto(slot, &gameOptions, &gameProgress, &gameProgress.coins);
    musicSetVolume(gameOptions.music, 0);
    soundSetEffectsVolume(FX_Div(gameOptions.effects, 0x7F), 0);
    if (gameOptions.rumble)
        rumbleSwitchOn();
    else
        rumbleSwitchOff();
}

/* @implements main:02040588 ds saveLoadGameInto */
void saveLoadGameInto(s32 slot, GameOptions *options, void *first, void *second) {
    if (!saveLoadGameFile(slot, options, first, second))
        savesFailed();
}

/* @implements main:02040598 ds saveLoadGameFile */
BOOL saveLoadGameFile(s32 slot, GameOptions *options, void *first, void *second) {
    s32 size;
    SaveDir *dir;
    void *data;

    OS_EnableIrq();
    dir = savesGetDir(KIND_GAME);
    saveState.index = saveDirFind(dir, slot);
    data = savesReadFile(dir, saveState.index, &size);
    saveState.loadedOk = saveUnpackGame(data, options, first, second);
    heapFree(saveDataGetFile(data));
    saveDirFree(dir);
    return TRUE;
}

/* @implements main:020405F8 ds saveBeginGame */
BOOL saveBeginGame(s32 slot) {
    if (saveState.busy == TRUE)
        return FALSE;
    saveState.busy = TRUE;
    saveState.data = savePackGame(&saveState.size);
    saveState.header.info.what = KIND_GAME;
    saveState.header.info.id = slot;
    saveState.header.sum = saveSum(saveState.data, saveState.size);
    OS_EnableIrq();
    saveState.dir = savesGetDir(KIND_GAME);
    saveState.index = saveDirFind(saveState.dir, slot);
    saveState.deletes = FALSE;
    saveState.begins = TRUE;
    if (saveState.index == -1) {
        saveState.hasOld = FALSE;
        saveState.writesFirst = FALSE;
    } else {
        saveState.hasOld = TRUE;
        saveState.writesFirst = TRUE;
    }
    if (!saveState.hasOld) {
        saveDirFree(saveState.dir);
        saveState.dir = NULL;
    }
    saveStep(NULL);
    return TRUE;
}

/* @implements main:02040684 ds saveBeginDelete
   without such a file it stays busy */
BOOL saveBeginDelete(s32 slot) {
    if (saveState.busy == TRUE)
        return FALSE;
    saveState.busy = TRUE;
    OS_EnableIrq();
    saveState.dir = savesGetDir(KIND_GAME);
    saveState.index = saveDirFind(saveState.dir, slot);
    if (saveState.index == -1) {
        saveDirFree(saveState.dir);
        saveState.dir = NULL;
        return FALSE;
    }
    saveState.hasOld = TRUE;
    saveState.begins = TRUE;
    saveState.deletes = TRUE;
    saveState.writesFirst = FALSE;
    saveStep(NULL);
    return TRUE;
}

/* @implements main:020406E4 ds saveStep
   a little of the work, on each frame; TRUE when nothing is left to do */
BOOL saveStep(s32 *percent) {
    BOOL done = FALSE;

    OS_EnableIrq();
    if (saveState.begins) {
        saveState.begins = FALSE;
        saveState.percent = 0;
        if (saveState.hasOld && !saveState.writesFirst) {
            saveState.job = savesDelete(&saveState.dir->entries[saveState.index]);
            if (!saveState.job) {
                saveState.busy = FALSE;
                done = TRUE;
            }
        } else {
            saveState.file = savesMakeFile(&saveState.header, saveState.data, saveState.size);
            heapFree(saveState.data);
            saveState.data = NULL;
            if (!saveState.file) {
                saveState.busy = FALSE;
                done = TRUE;
            }
            if (!done) {
                s32 serial, size;
                savesAreOpen();
                serial = 0;
                size = saveState.size + sizeof(SaveHeader);
                if (saveState.dir)
                    serial = saveState.dir->entries[saveState.index].header->info.serial + 1;
                saveState.job = savesWrite(saveState.header.info.what, saveState.file, size, serial);
                if (!saveState.job) {
                    saveState.busy = FALSE;
                    done = TRUE;
                }
            }
        }
    }
    if (!done) {
        switch (savesStepWrite(&saveState.job)) {
        case 0:
            saveState.busy = FALSE;
            done = TRUE;
            break;
        case 1:
            if (saveChipGetState() == SAVE_OK) {
                if (saveState.hasOld && !saveState.writesFirst) {
                    saveDirFree(saveState.dir);
                    saveState.dir = NULL;
                    if (saveState.deletes) {
                        saveState.busy = FALSE;
                        done = TRUE;
                    } else {
                        saveState.hasOld = FALSE;
                        saveState.begins = TRUE;
                        saveState.busy = TRUE;
                    }
                } else {
                    heapFree(saveState.file);
                    if (!saveState.hasOld) {
                        saveState.busy = FALSE;
                        done = TRUE;
                    } else {
                        saveState.begins = TRUE;
                        saveState.deletes = TRUE;
                        saveState.writesFirst = FALSE;
                    }
                }
            } else {
                saveState.percent = saveJobGetProgress(saveState.job);
                if (percent)
                    *percent = saveState.percent;
                saveState.busy = TRUE;
            }
            break;
        default:
            saveState.busy = FALSE;
            done = TRUE;
            break;
        }
    }
    if (done == TRUE) {
        if (saveState.waiting & WAIT_GAME) {
            saveGameIn(saveState.waitingSlot);
            done = FALSE;
        } else if (saveState.waiting & WAIT_COMMON) {
            saveCommon();
            done = FALSE;
        } else if (saveState.waiting & WAIT_DELETE) {
            saveDeleteGame(saveState.waitingSlot);
            done = FALSE;
        }
    }
    return done;
}

/* @implements main:02040870 ds saveIsBusy */
BOOL saveIsBusy(void) {
    if (saveState.busy == TRUE)
        return TRUE;
    return FALSE;
}

/* @implements main:02040884 ds saveGame */
BOOL saveGame(void) {
    return saveGameIn(gameSlot);
}

/* @implements main:02040894 ds saveGameIn */
BOOL saveGameIn(s32 slot) {
    BOOL ok;
    if (saveState.busy != TRUE) {
        ok = saveBeginGame(slot);
        saveState.waiting &= ~WAIT_GAME;
    } else {
        saveState.waiting |= WAIT_GAME;
        saveState.waitingSlot = slot;
        ok = TRUE;
    }
    return ok;
}

/* @implements main:020408C0 ds saveGameLater
   at the next change of scene */
void saveGameLater(void) {
    saveState.later |= WAIT_GAME;
    saveState.laterSlot = gameSlot;
}

/* @implements main:020408DC ds saveDeleteGame */
BOOL saveDeleteGame(s32 slot) {
    if (saveState.busy != TRUE) {
        BOOL begun = saveBeginDelete(slot);
        saveState.waiting &= ~WAIT_DELETE;
        return begun;
    }
    saveState.waiting |= WAIT_DELETE;
    saveState.waitingSlot = slot;
    return TRUE;
}

/* @implements main:02040908 ds saveCommon */
BOOL saveCommon(void) {
    if (saveState.busy != TRUE) {
        BOOL begun = saveBeginCommon();
        saveState.waiting &= ~WAIT_COMMON;
        return begun;
    }
    saveState.waiting |= WAIT_COMMON;
    return TRUE;
}

/* @implements main:02040934 ds saveDoLater
   what was put off */
BOOL saveDoLater(void) {
    BOOL ok = TRUE;

    if (saveState.later & WAIT_GAME)
        ok = saveGameIn(saveState.laterSlot);
    if (saveState.later & WAIT_DELETE)
        ok = saveDeleteGame(saveState.laterSlot);
    if (saveState.later & WAIT_COMMON)
        ok = saveCommon();
    saveState.later = 0;
    return ok;
}

/* @implements main:02040970 ds saveCommonNow
   the game stands still meanwhile */
void saveCommonNow(void) {
    saveBeginCommon();
    while (!saveStep(NULL)) {
    }
}

/* @implements main:02040984 ds saveReadFile */
void *saveReadFile(s32 kind, s32 id) {
    OS_EnableIrq();
    return saveFileRead(kind, id, NULL);
}

/* @implements main:0204099C ds saveBeginFile
   any file; without a number it gets a free one, which is given back */
u16 saveBeginFile(s32 kind, void *data, s32 size, u16 id, s32 *extra) {
    saveState.busy = TRUE;
    saveState.data = data;
    saveState.size = size;
    OS_EnableIrq();
    saveState.busy = TRUE;
    saveState.dir = savesGetDir(kind);
    saveState.index = -1;
    saveState.index = saveDirFind(saveState.dir, id);
    if (saveState.index == -1) {
        saveState.begins = TRUE;
        saveState.hasOld = FALSE;
        saveState.writesFirst = FALSE;
        if (id == NO_ID) {
            if (kind == 1)
                id = saveFindFreeId(saveState.dir);
            else
                id = saveDirGetFreeId(saveState.dir);
        }
    } else {
        saveState.begins = TRUE;
        saveState.hasOld = TRUE;
        saveState.writesFirst = TRUE;
    }
    saveState.header.info.what = kind;
    saveState.header.info.id = id;
    if (extra)
        saveState.header.info.extra = *extra;
    saveState.header.sum = saveSum(saveState.data, saveState.size);
    if (!saveState.hasOld) {
        saveDirFree(saveState.dir);
        saveState.dir = NULL;
    }
    saveStep(NULL);
    return id;
}

/* @implements main:02040A48 ds saveHasGame */
BOOL saveHasGame(s32 slot) {
    SaveDir *dir = savesGetDir(KIND_GAME);
    BOOL found = FALSE;

    for (u32 i = 0; i < dir->count; i++) {
        if (slot == dir->entries[i].header->info.id) {
            found = TRUE;
            break;
        }
    }
    saveDirFree(dir);
    return found;
}

/* @implements main:02040A7C ds saveGetGames
   one bit for each saved game there is */
u8 saveGetGames(void) {
    SaveDir *dir = savesGetDir(KIND_GAME);
    u8 games = 0;

    for (u32 i = 0; i < dir->count; i++)
        games |= 1 << dir->entries[i].header->info.id;
    saveDirFree(dir);
    return games;
}

/* @implements main:02040AB8 ds voiceGetSound
   the sound heard where nothing has been recorded */
s32 voiceGetSound(s32 which) {
    switch (which) {
    case 0:
        return 7;
    case 1:
        return 8;
    case 2:
        return 0xCD;
    case 3:
        return 0xA;
    case 4:
        return 0xB;
    }
    return 0;
}

/* @implements main:02040AEC ds saveCountVoices
   forgets the numbers of recordings that are no longer on the chip; how many of the five are left */
s32 saveCountVoices(void) {
    SaveDir *dir = savesGetDir(KIND_VOICE);
    s32 count = 5;

    for (s32 i = 0; i < 5; i++) {
        if (gameProgress.records.numbers[i] != NO_ID && saveDirFind(dir, gameProgress.records.numbers[i]) == -1) {
            gameProgress.records.numbers[i] = NO_ID;
            count--;
        }
    }
    saveDirFree(dir);
    return count;
}

/* @implements main:02040B3C ds saveUnpackCommon */
BOOL saveUnpackCommon(void *file) {
    if (*(u32 *) file == FILE_VERSION + COMMON_SIZE) {
        s32 *language = (s32 *) file + 1;
        Records *records;
        MI_CpuCopy8(language, &gameLanguage, sizeof(gameLanguage));
        records = (Records *) (language + 1);
        MI_CpuCopy8(records, &gameProgress.records, sizeof(Records));
        MI_CpuCopy8(records + 1, gameFriends, sizeof(gameFriends));
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02040B88 ds savePackCommon */
void *savePackCommon(s32 *size) {
    u32 *file;
    s32 *language;
    Records *records;

    *size = COMMON_SIZE;
    file = (u32 *) heapAllocAligned(COMMON_SIZE, 0x20, 0x10);
    *file = *size + FILE_VERSION;
    language = (s32 *) file + 1;
    MI_CpuCopy8(&gameLanguage, language, sizeof(gameLanguage));
    records = (Records *) (language + 1);
    MI_CpuCopy8(&gameProgress.records, records, sizeof(Records));
    DWC_ClearDirtyFlag((DWCUserData *) gameFriends);
    MI_CpuCopy8(gameFriends, records + 1, sizeof(gameFriends));
    return file;
}

/* @implements main:02040BE8 ds saveUnpackGame */
BOOL saveUnpackGame(void *file, GameOptions *options, void *first, void *second) {
    if (*(u32 *) file == FILE_VERSION + GAME_SIZE) {
        GameOptions *savedOptions = (GameOptions *) ((u32 *) file + 1);
        u8 *progress;
        MI_CpuCopy8(savedOptions, options, sizeof(GameOptions));
        progress = (u8 *) (savedOptions + 1);
        MI_CpuCopy8(progress, first, FIRST_PART);
        MI_CpuCopy8(progress + FIRST_PART, second, SECOND_PART);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02040C28 ds savePackGame */
void *savePackGame(s32 *size) {
    u32 *file;
    GameOptions *options;
    u8 *progress;

    *size = GAME_SIZE;
    file = (u32 *) heapAllocAligned(GAME_SIZE, 0x20, 0x10);
    *file = *size + FILE_VERSION;
    options = (GameOptions *) (file + 1);
    MI_CpuCopy8(&gameOptions, options, sizeof(GameOptions));
    progress = (u8 *) (options + 1);
    MI_CpuCopy8(&gameProgress, progress, FIRST_PART);
    MI_CpuCopy8(&gameProgress.coins, progress + FIRST_PART, SECOND_PART);
    return file;
}

/* @implements main:02040C80 ds saveReadInitials
   the letters of the saved games other than the one that is played */
void saveReadInitials(u16 *letters) {
    s32 count;
    saveReadLetters1(letters, &count);
}

/* @implements main:02040C8C ds saveReadLetters1 */
void saveReadLetters1(u16 *letters, s32 *count) {
    saveReadLetters(1, letters, count);
}

/* @implements main:02040C9C ds saveReadLetters6
   the other letter or picture of the options */
void saveReadLetters6(u16 *letters, s32 *count) {
    saveReadLetters(6, letters, count);
}

/* @implements main:02040CAC ds saveReadLetters */
void saveReadLetters(s32 which, u16 *letters, s32 *count) {
    if (!saveReadLetterFiles(which, letters, count))
        savesFailed();
}

/* @implements main:02040CBC ds saveReadLetterFiles */
BOOL saveReadLetterFiles(s32 which, u16 *letters, s32 *count) {
    s32 size;
    SaveDir *dir = savesGetDir(KIND_GAME);
    s32 files = dir->count;
    s32 found = 0;

    for (s32 i = 0; i < files; i++) {
        if (gameSlot != dir->entries[i].header->info.id) {
            u32 *data = (u32 *) savesReadFile(dir, i, &size);
            GameOptions *options = (GameOptions *) (data + 1);
            switch (which) {
            case 1:
                *letters = options->initial;
                break;
            case 6:
                *letters = options->billboard;
                break;
            }
            letters++;
            found++;
            heapFree(saveDataGetFile(data));
        }
    }
    saveDirFree(dir);
    *count = found;
    return TRUE;
}

/* @implements main:02040D48 ds gameFindRegion
   this card is the American one */
void gameFindRegion(void) {
    gameRegion = 1;
}

/* @implements main:02040D54 ds saveReadName */
void saveReadName(s32 slot, u16 *name) {
    if (!saveReadNameFile(slot, name))
        savesFailed();
}

/* @implements main:02040D64 ds saveReadNameFile
   the player's name of a saved game, empty when there is none */
BOOL saveReadNameFile(s32 slot, u16 *name) {
    s32 size;
    SaveDir *dir = savesGetDir(KIND_GAME);

    name[0] = 0;
    for (u32 i = 0; i < dir->count; i++) {
        if (slot == dir->entries[i].header->info.id) {
            u32 *data = (u32 *) savesReadFile(dir, i, &size);
            GameOptions *options = (GameOptions *) (data + 1);
            textLength(options->name);
            textCopy(options->name, name);
            heapFree(saveDataGetFile(data));
            break;
        }
    }
    saveDirFree(dir);
    return TRUE;
}

/* @implements main:02040DC8 ds saveFindFreeId
   the lowest number no file has, among those below FFE0 */
u16 saveFindFreeId(SaveDir *dir) {
    s32 *ids;
    s32 count;
    s32 id;

    if (dir->count == 0)
        return 0;
    ids = (s32 *) arrayNewTagged(dir->count * sizeof(s32), 0x10);
    count = 0;
    for (u32 i = 0; i < dir->count; i++) {
        u32 used = dir->entries[i].header->info.id;
        if (used < LAST_ID)
        {
            ids[count] = used;
            count++;
        }
    }
    id = lowestFree(ids, count);
    arrayFree(ids);
    return id;
}

}
