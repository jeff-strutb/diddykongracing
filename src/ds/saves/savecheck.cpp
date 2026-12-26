/* savecheck.cpp: what the game knows of the kinds of files on the save chip, and the calls of the save chip as the game
   makes them: when one fails, the player is told and the damaged file is deleted, or everything ends. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "savechip.h"

/* the kinds of files */
enum { FILE_DRAWING = 1, FILE_VOICE, FILE_LAP, FILE_RACE, FILE_FRIEND, FILE_PICTURE, FILE_GAME, FILE_COMMON };
#define ICONS_MOST 6
#define GHOSTS_MOST 30

#define WHITE 0x7FFF

extern SaveChip saveChip;
extern s32 gameLanguage;                          /* the language; the texts here are English only */

s32 saveChipInit(void);
s32 saveChipGetState(void);
BOOL saveChipIsOpen(void);
SaveJob *saveFileWrite(s32 kind, void *file, s32 size, s32 serial);
BOOL saveJobUpdate(SaveJob **job);
SaveJob *saveFileDelete(SaveEntry *entry);
BOOL saveJobUpdate2(SaveJob **job);
void *saveDataGetFile(void *data);
void *saveChipReadAt(u32 address, s32 size, void *to);
void *saveFileMake(SaveHeader *header, void *data, s32 size);
SaveDir *saveDirLoad(s32 kind);
u32 saveKindFindFree(s32 kind);
void saveDirFree(SaveDir *dir);
s32 saveChipErase(void);
void *saveDirReadFile(SaveDir *dir, s32 index, s32 *size);
void errorPrint(const char *text, s32 x, s32 y, u16 colour);
void errorClear(u16 colour);
void errorOpenScreen(void);
void *imageMakeTextureFile(void *pixels, s32 width, s32 height, void **out, s32 *size);
s32 soundRecordingGetSize(void *file);
void *soundRecordingUnpack(void *file);
void heapFree(void *p);
BOOL saveStep(BOOL now);
void saveDeleteGame(s32 slot);

SaveDir *savesGetDir(s32 kind);
void savesFailed(void);
void savesCannotRead(void);
void savesDeleted(void);

/* @implements main:0205DB80 ds saveKindSize
   the size of a file's data by its kind */
s32 saveKindSize(s32 kind)
{
    switch (kind) {
    case FILE_FRIEND:
        return 0x24;
    case FILE_LAP:
    case FILE_RACE:
        return 0x4FC;
    case FILE_VOICE:
        return 0x2EE0;
    case FILE_PICTURE:
        return 0x800;
    case FILE_DRAWING:
        return 0x220;
    case FILE_GAME:
        return 0x328;
    case FILE_COMMON:
        return 0xDC8;
    }
    return 0;
}

/* @implements main:0205DBD4 ds saveKindHasRoom */
BOOL saveKindHasRoom(s32 kind)
{
    BOOL room = TRUE;
    SaveDir *dir;

    switch (kind) {
    case FILE_DRAWING:
        dir = savesGetDir(FILE_DRAWING);
        if (dir->count >= ICONS_MOST)
            room = FALSE;
        saveDirFree(dir);
        break;
    case FILE_PICTURE:
        dir = savesGetDir(FILE_PICTURE);
        if (dir->count >= ICONS_MOST)
            room = FALSE;
        saveDirFree(dir);
        break;
    case FILE_RACE:
        dir = savesGetDir(FILE_RACE);
        if (dir->count >= GHOSTS_MOST)
            room = FALSE;
        saveDirFree(dir);
        break;
    case FILE_FRIEND:
        dir = savesGetDir(FILE_FRIEND);
        if (dir->count >= GHOSTS_MOST)
            room = FALSE;
        saveDirFree(dir);
        break;
    }
    return room;
}

/* @implements main:0205DC48 ds saveFileUnpack
   a file as the game uses it: a voice becomes sound, a drawing a texture; gives the size, which for a voice is read from
   memory that was just given back */
s32 saveFileUnpack(s32 kind, void *data, void *to, s32 size)
{
    void *made;
    s32 madeSize;

    switch (kind) {
    case FILE_VOICE: {
        void *sound = soundRecordingUnpack(data);
        MIi_CpuCopyFast(sound, to, soundRecordingGetSize(sound));
        heapFree(sound);
        heapFree(saveDataGetFile(data));
        return soundRecordingGetSize(sound);
    }
    case FILE_PICTURE:
        imageMakeTextureFile(data, 64, 64, &made, &madeSize);
        MIi_CpuCopyFast(made, to, madeSize);
        heapFree(made);
        return madeSize;
    }
    MIi_CpuCopyFast(data, to, size);
    return size;
}

/* @implements main:0205DCC4 ds racerPictureFile
   the file that stands for the picture drawn by each player */
s32 racerPictureFile(s32 player)
{
    switch (player) {
    case 0:
        return 0x1100;
    case 1:
        return 0x1173;
    case 2:
        return 0x1174;
    case 3:
        return 0x1175;
    case 4:
        return 0x1176;
    case 5:
        return 0x1177;
    case 6:
        return 0x1178;
    case 7:
        return 0x1179;
    }
    return 0;
}

/* @implements main:0205DD28 ds recordPictureFile
   the same for the five best times */
s32 recordPictureFile(s32 place)
{
    switch (place) {
    case 0:
        return 0x111B;
    case 1:
        return 0x111C;
    case 2:
        return 0x111D;
    case 3:
        return 0x111E;
    case 4:
        return 0x111F;
    }
    return 0;
}

/* @implements main:0205DD70 ds savesOpen */
void savesOpen(void)
{
    if (!saveChipInit())
        savesFailed();
}

/* @implements main:0205DD80 ds savesErase */
void savesErase(void)
{
    if (!saveChipErase())
        savesFailed();
}

/* @implements main:0205DD90 ds savesEraseAnyway */
s32 savesEraseAnyway(void)
{
    return saveChipErase();
}

/* @implements main:0205DD98 ds savesAreOpen */
BOOL savesAreOpen(void)
{
    if (!saveChipIsOpen())
        savesFailed();
    return TRUE;
}

/* @implements main:0205DDAC ds savesWrite */
SaveJob *savesWrite(s32 kind, void *file, s32 size, s32 serial)
{
    SaveJob *job = saveFileWrite(kind, file, size, serial);
    if (job == NULL)
        savesFailed();
    return job;
}

/* @implements main:0205DDC0 ds savesStepWrite */
BOOL savesStepWrite(SaveJob **job)
{
    if (!saveJobUpdate(job))
        savesFailed();
    return TRUE;
}

/* @implements main:0205DDD4 ds savesDelete */
SaveJob *savesDelete(SaveEntry *entry)
{
    SaveJob *job = saveFileDelete(entry);
    if (job == NULL)
        savesFailed();
    return job;
}

/* @implements main:0205DDE8 ds savesStepDelete */
BOOL savesStepDelete(SaveJob **job)
{
    if (!saveJobUpdate2(job))
        savesFailed();
    return TRUE;
}

/* @implements main:0205DDFC ds savesReadAt */
void *savesReadAt(u32 address, s32 size, void *to)
{
    void *data = saveChipReadAt(address, size, to);
    if (data == NULL)
        savesFailed();
    return data;
}

/* @implements main:0205DE10 ds savesMakeFile */
void *savesMakeFile(SaveHeader *header, void *data, s32 size)
{
    void *file = saveFileMake(header, data, size);
    if (file == NULL)
        savesFailed();
    return file;
}

/* @implements main:0205DE24 ds savesGetDir */
SaveDir *savesGetDir(s32 kind)
{
    SaveDir *dir = saveDirLoad(kind);
    if (dir == NULL)
        savesFailed();
    return dir;
}

/* @implements main:0205DE38 ds savesFindFree */
u32 savesFindFree(s32 kind)
{
    u32 address = saveKindFindFree(kind);
    if (address == 0)
        savesFailed();
    return address;
}

/* @implements main:0205DE4C ds savesReadFile */
void *savesReadFile(SaveDir *dir, s32 index, s32 *size)
{
    void *data = saveDirReadFile(dir, index, size);
    if (data == NULL)
        savesFailed();
    return data;
}

/* @implements main:0205DE60 ds savesFailed
   by the state of the chip: it cannot be read; one file is damaged and deleted; one of the three games is; or all is
   lost and the chip is made new */
void savesFailed(void)
{
    s32 state = saveChipGetState();

    switch (state) {
    case 0:
    case SAVE_BUSY:
    case SAVE_OK:
        break;
    case SAVE_NO_CHIP:
    case SAVE_FAILED:
    case 5:
    case SAVE_NO_MEMORY:
    case 7:
    case SAVE_BAD_SIZE:
        savesCannotRead();
        break;
    case SAVE_DAMAGED: {
        SaveJob *job = savesDelete(&savesGetDir(saveChip.badKind)->entries[saveChip.badIndex]);
        for (;;) {
            if (!savesStepDelete(&job))
                break;
            if (saveChip.error == SAVE_OK) {
                savesDeleted();
                return;
            }
        }
    }
    case 9:
        savesEraseAnyway();
        savesDeleted();
        break;
    case 10:
    case 11:
    case 12:
        saveDeleteGame(state - 10);
        while (!saveStep(FALSE))
            ;
        savesDeleted();
        break;
    }
}

/* @implements main:0205DEF0 ds savesCannotRead
   "Cannot read data.", "Turn off power and", "reinsert Game Card." */
void savesCannotRead(void)
{
    errorOpenScreen();
    errorClear(0);
    if (gameLanguage == 0) {
        errorPrint("Cannot read data.", 15, 85, WHITE);
        errorPrint("Turn off power and", 15, 95, WHITE);
        errorPrint("reinsert Game Card.", 15, 105, WHITE);
    }
    CTRDG_TerminateForPulledOut();
}

/* @implements main:0205DF44 ds savesDeleted
   "Some Diddy Kong Racing", "data is corrupt and will", "be deleted.", after 200 frames "Press A Button to continue":
   then A or START begins the program anew */
void savesDeleted(void)
{
    s32 frames;

    errorOpenScreen();
    errorClear(0);
    if (gameLanguage == 0) {
        errorPrint("Some Diddy Kong Racing", 15, 75, WHITE);
        errorPrint("data is corrupt and will", 15, 85, WHITE);
        errorPrint("be deleted.", 15, 95, WHITE);
    }
    frames = 0;
    for (;;) {
        u32 now = *(volatile u32 *) 0x027FFC3C;         /* the count of the frames */
        while (now == *(volatile u32 *) 0x027FFC3C)
            ;
        frames++;
        if (frames == 200 && gameLanguage == 0)
            errorPrint("Press A Button to continue", 15, 115, WHITE);
        if (frames > 200 && (PAD_Read() & (PAD_BUTTON_A | PAD_BUTTON_START))) {
            GX_DispOff();
            GXS_DispOff();
            OS_EnableInterrupts();
            OS_InitReset();
            OS_ResetSystem(0);
        }
    }
}

}
