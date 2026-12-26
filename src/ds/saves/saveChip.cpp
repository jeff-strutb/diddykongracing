/* saveChip.cpp: reads, writes and deletes the files on the save chip. The first page holds the title "DKR07" and the magic
   number of all files; giving it a new number deletes everything at once. A file is written behind the game's back: a
   SaveJob holds a list of commands and saveJobUpdate, called on every frame, copies through one page of memory, reading and
   writing the chip as the page changes. The new header goes in last, so an interrupted write leaves the file bad and not
   wrong; saveChipRepair deletes such files, and the older one of two with the same number, when the game starts. */
#include "ds.h"
#include "nitro.h"
#include "savechip.h"

extern "C" {

SaveChip saveChip;
extern s32 saveDeletedSerial;                          /* -1: written over the serial of a deleted file */

s32 lowestFree(s32 *numbers, u32 count);
bool bytesAreSame(void *a, s32 sizeA, void *b, s32 sizeB);
void *heapAlloc(u32 size, u32 align);
void heapFree(void *p);
void *arrayNewTagged(u32 size, u32 align);
void arrayFree(void *p);
s32 saveKindSize(s32 what);
void *savesReadAt(u32 address, s32 size, void *to);
SaveDir *savesGetDir(s32 kind);
u32 savesFindFree(s32 kind);
void *savesReadFile(SaveDir *dir, s32 index, s32 *size);
void savesDeleted(void);

void saveDirFree(SaveDir *dir);
void saveChipFreeWork(void);
void saveJobDelete(SaveJob *job);
SaveJob *saveJobNew(void);
BOOL saveJobAddFile(u32 address, SaveHeader *header, s32 size, SaveJob *job);
BOOL saveJobAddDelete(SaveEntry *entry, SaveJob *job);
BOOL saveJobAddCopy(u32 to, void *from, s32 size, SaveJob *job);
BOOL saveJobAddWrite(SaveJob *job);
BOOL saveJobAddEnd(SaveJob *job);
BOOL saveJobMakeRoom(SaveJob *job);
BOOL saveJobStartCopy(void *from, u32 to, s32 size, SaveJob *job);
void saveJobWritePage(u32 page, void *buffer, u32 size, SaveJob *job);
s32 saveChipGetError(void);
BOOL saveChipRead(u32 address, void *to, u32 size);
BOOL saveChipWrite(u32 address, void *from, u32 size);
s32 saveTitleCompare(const s8 *a, const s8 *b);
s8 *saveTitleCopy(s8 *to, const s8 *from);
BOOL saveSumIsRight(void *data, s32 size, u32 sum);
u16 saveSum(void *data, s32 size);
BOOL saveKindGetPlace(s32 kind, u32 *address, u32 *step, u32 *count);
SaveDir *saveDirLoad(s32 kind);
void *saveDirReadFile(SaveDir *dir, s32 index, s32 *size);
s32 saveDirFind(SaveDir *dir, s32 id);
s32 saveDirFindOther(SaveDir *dir, s32 id, SaveEntry *not_);

static inline void *saveFileOf(void *data) { return (u8 *) data - sizeof(SaveHeader); }

/* memory nobody has set yet is filled with DD */
static inline void saveFill(s32 value, s8 *to, u32 size) {
    for (u32 i = 0; i < size; to++, i++)
        *to = value;
}

#pragma optimize_for_size on

/* @implements main:02003008 ds saveChipInit
   finds the chip and its first page; a chip without the title is given one, which deletes all files */
BOOL saveChipInit(void) {
    s32 lock;
    u8 *page;
    s32 used = 0x3F004;                         /* what all files need */
    if (used >= 0x40000) {
        asm {
            nop
            nop
            bkpt 0
        }
    }
    page = NULL;
    saveChip.error = SAVE_OK;
    lock = OS_GetLockID();
    CARD_LockBackup(lock);
    do {
        if (!CARD_IdentifyBackup(0x1202)) {
            saveChip.error = SAVE_NO_CHIP;
            break;
        }
        saveFill(-0x23, (s8 *) &saveChip, sizeof(saveChip));
        saveChip.pageSize = CARD_GetBackupPageSize();
        saveChip.totalSize = CARD_GetBackupTotalSize();
        saveChip.unused = 0;
        saveChip.error = 0;
        saveChip.spareB = NULL;
        saveChip.spareBCounts[0] = 0;
        saveChip.spareBCounts[1] = 0;
        saveChip.spareA = NULL;
        saveChip.spareACounts[0] = 0;
        saveChip.spareACounts[1] = 0;
        page = (u8 *) heapAlloc(saveChip.pageSize, 8);
        if (!page) {
            saveChip.error = SAVE_NO_MEMORY;
            break;
        }
        if (!saveChipRead(0, page, saveChip.pageSize)) {
            saveChip.error = saveChipGetError();
            break;
        }
        if (saveTitleCompare((s8 *) page, (const s8 *) "DKR07")) {
            for (u32 i = 0; i < saveChip.pageSize; i++)
                page[i] = 0;
            saveTitleCopy((s8 *) page, (const s8 *) "DKR07");
            *(s32 *) (page + 8) = SAVE_MAGIC;
            if (!saveChipWrite(0, page, saveChip.pageSize)) {
                saveChip.error = saveChipGetError();
                break;
            }
            saveChip.magic = SAVE_MAGIC;
        } else {
            saveChip.magic = *(s32 *) (page + 8);
        }
        saveChip.error = SAVE_OK;
    } while (0);
    CARD_UnlockBackup(lock);
    OS_ReleaseLockID(lock);
    if (page)
        heapFree(page);
    if (saveChip.error == SAVE_OK)
        return TRUE;
    return FALSE;
}

#pragma optimize_for_size off

/* @implements main:02003140 ds saveChipRepair
   deletes damaged files, and of two with one number the older. The lock asked for at the start is never given back. */
BOOL saveChipRepair(void) {
    BOOL changed;
    saveChip.error = SAVE_OK;
    changed = FALSE;
    OS_GetLockID();
    for (s32 kind = 1; kind < 9; kind++) {
        SaveDir *dir = saveDirLoad(kind);
        for (u32 i = 0; i < dir->count; i++) {
            SaveEntry *entry = &dir->entries[i];
            SaveEntry *bad = NULL;
            BOOL damaged = FALSE;
            if (!saveSumIsRight(&entry->copy.info, sizeof(SaveInfo), entry->copy.infoSum))
                damaged = TRUE;
            if (!damaged) {
                s32 size;
                void *data = saveDirReadFile(dir, i, &size);
                if (!data)
                    damaged = TRUE;
                else
                    heapFree(saveFileOf(data));
            }
            if (damaged) {
                bad = entry;
                changed = TRUE;
            } else {
                s32 other = saveDirFindOther(dir, entry->copy.info.id, entry);
                if (other != -1) {
                    void *data = saveDirReadFile(dir, other, NULL);
                    if (data) {
                        SaveHeader *file = (SaveHeader *) saveFileOf(data);
                        if ((u32) entry->header->info.serial < (u32) file->info.serial
                            && file->info.serial != SAVE_DELETED)
                            bad = entry;
                        heapFree(file);
                    }
                }
            }
            if (bad) {
                s32 deleted = SAVE_DELETED;
                s32 lock = OS_GetLockID();
                BOOL ok;
                CARD_LockBackup(lock);
                ok = saveChipWrite(bad->address + 0x10, &deleted, sizeof(deleted));
                CARD_UnlockBackup(lock);
                OS_ReleaseLockID(lock);
                if (!ok) {
                    saveChip.error = saveChipGetError();
                    goto end;
                }
            }
        }
        saveDirFree(dir);
    }
end:
    if (changed)
        savesDeleted();
    saveChip.error = SAVE_OK;
    return TRUE;
}

/* @implements main:0200326C ds saveChipGetState */
s32 saveChipGetState(void) {
    return saveChip.error;
}

/* @implements main:02003278 ds saveChipIsOpen */
BOOL saveChipIsOpen(void) {
    return TRUE;
}

/* @implements main:0200327C ds saveFileWrite
   starts to write a file of so many bytes, the header first among them; NULL when it cannot */
SaveJob *saveFileWrite(s32 kind, SaveHeader *header, s32 size, s32 serial) {
    SaveJob *job;
    saveChip.error = SAVE_OK;
    job = saveJobNew();
    if (size == 0) {
        saveChip.error = SAVE_BAD_SIZE;
    } else {
        saveChip.error = SAVE_OK;
        OS_GetLockID();
        header->info.serial = serial;
        header->info.magic = saveChip.magic;
        header->infoSum = saveSum(&header->info, sizeof(SaveInfo));
        job->size = 0;
        job->done = 0;
        if (saveJobAddFile(savesFindFree(kind), header, size, job)) {
            job->current = job->commands;
            return job;
        }
    }
    saveJobDelete(job);
    return NULL;
}

/* @implements main:020032EC ds saveJobNew */
SaveJob *saveJobNew(void) {
    SaveJob *job = (SaveJob *) heapAlloc(sizeof(SaveJob), 8);
    if (!job) {
        saveChip.error = SAVE_NO_MEMORY;
    } else {
        saveFill(-0x23, (s8 *) job, sizeof(SaveJob));
        job->buffer = (s8 *) heapAlloc(saveChip.pageSize, 8);
        if (!job->buffer) {
            saveChip.error = SAVE_NO_MEMORY;
        } else {
            job->commands = NULL;
            job->loaded = -1;
            job->lock = -1;
            job->copying = FALSE;
            job->writing = FALSE;
            return job;
        }
    }
    saveJobDelete(job);
    return NULL;
}

/* @implements main:0200334C ds saveJobAddFile
   the whole file, and then its header once more */
BOOL saveJobAddFile(u32 address, SaveHeader *header, s32 size, SaveJob *job) {
    if (size <= 0) {
        saveChip.error = SAVE_BAD_SIZE;
        return FALSE;
    }
    if (!saveJobAddCopy(address, header, size, job))
        return FALSE;
    if (!saveJobAddWrite(job))
        return FALSE;
    if (!saveJobAddCopy(address, header, sizeof(SaveHeader), job))
        return FALSE;
    if (saveJobAddEnd(job))
        return TRUE;
    return FALSE;
}

/* @implements main:020033A8 ds saveJobCopy
   goes on with the copy under way until the chip has to be waited for; TRUE when it is through, or waits */
BOOL saveJobCopy(SaveJob *job) {
    if (job->writing) {
        s32 result;
        if (!CARD_TryWaitBackupAsync()) {
            saveChip.error = SAVE_BUSY;
            return TRUE;
        }
        result = saveChipGetError();
        if (result != SAVE_OK) {
            saveChip.error = result;
            return FALSE;
        }
        job->writing = FALSE;
        if (job->page == -1) {
            saveChip.error = SAVE_OK;
            return TRUE;
        }
        job->loaded = job->page;
        if (!saveChipRead(job->loaded, job->buffer, saveChip.pageSize)) {
            saveChip.error = saveChipGetError();
            return FALSE;
        }
    }
    while (job->left) {
        if (job->page != job->loaded) {
            if (job->loaded == -1) {
                job->loaded = job->page;
                if (!saveChipRead(job->loaded, job->buffer, saveChip.pageSize)) {
                    saveChip.error = saveChipGetError();
                    return FALSE;
                }
            } else {
                saveJobWritePage(job->loaded, job->buffer, saveChip.pageSize, job);
                saveChip.error = SAVE_BUSY;
                return TRUE;
            }
        }
        job->buffer[job->offset] = *job->from;
        job->offset++;
        job->from++;
        job->left--;
        job->done++;
        if (job->offset == saveChip.pageSize) {
            job->offset = 0;
            job->page += saveChip.pageSize;
        }
    }
    job->copying = FALSE;
    job->current++;
    saveChip.error = SAVE_BUSY;
    return TRUE;
}

/* @implements main:020034D8 ds saveJobUpdate
   TRUE while all is well; the job is gone and *handle empty when the file is written. FALSE: it failed and is gone */
BOOL saveJobUpdate(SaveJob **handle) {
    SaveJob *job = *handle;
    if (job->lock == -1) {
        job->lock = OS_GetLockID();
        CARD_LockBackup(job->lock);
    }
    if (job->copying || job->writing) {
        if (!saveJobCopy(job)) {
            switch (saveChip.error) {
            case 0:
            case SAVE_OK:
                break;
            case SAVE_NO_CHIP:
            case SAVE_FAILED:
                saveJobDelete(job);
                return FALSE;
            case SAVE_BUSY:
                return TRUE;
            }
        }
        if (job->writing)
            return TRUE;
        if (job->page == -1) {
            saveJobDelete(job);
            *handle = NULL;
            return TRUE;
        }
    }
    do {
        switch (job->current->what) {
        case SAVE_COPY:
            saveJobStartCopy(job->current->step.from, job->current->step.to, job->current->step.size, job);
            break;
        case SAVE_WRITE:
            saveJobWritePage(job->loaded, job->buffer, saveChip.pageSize, job);
            break;
        case SAVE_STAMP:
            *(s32 *) ((u8 *) job->current->step.from + 0x10) = job->serial;
            job->current++;
            job->loaded = -1;
            break;
        case SAVE_END:
            job->page = -1;
            saveJobWritePage(job->loaded, job->buffer, saveChip.pageSize, job);
            break;
        }
    } while (!job->copying && !job->writing);
    return TRUE;
}

/* @implements main:020035D4 ds saveFileDelete */
SaveJob *saveFileDelete(SaveEntry *entry) {
    SaveJob *job;
    saveChip.error = SAVE_OK;
    job = saveJobNew();
    job->size = 0;
    job->done = 0;
    if (saveJobAddDelete(entry, job)) {
        job->current = job->commands;
        return job;
    }
    saveJobDelete(job);
    return NULL;
}

/* @implements main:0200360C ds saveJobAddDelete */
BOOL saveJobAddDelete(SaveEntry *entry, SaveJob *job) {
    if (!saveJobAddCopy(entry->address + 0x10, &saveDeletedSerial, 4, job))
        return FALSE;
    if (!saveJobAddWrite(job))
        return FALSE;
    if (!saveJobAddEnd(job)) {
        saveChip.error = SAVE_NO_MEMORY;
        return FALSE;
    }
    return TRUE;
}

/* @implements main:02003654 ds saveJobUpdate2 */
BOOL saveJobUpdate2(SaveJob **handle) {
    return saveJobUpdate(handle);
}

/* @implements main:0200365C ds saveDataGetFile
   the file with its header, which stands before the data: what has to be freed */
void *saveDataGetFile(void *data) {
    return (u8 *) data - sizeof(SaveHeader);
}

/* @implements main:02003660 ds saveChipReadAt
   returns `to`, or NULL when it failed */
void *saveChipReadAt(u32 address, s32 size, void *to) {
    s32 lock;
    saveChip.error = SAVE_OK;
    lock = OS_GetLockID();
    CARD_LockBackup(lock);
    if (!saveChipRead(address, to, size))
        saveChip.error = saveChipGetError();
    CARD_UnlockBackup(lock);
    OS_ReleaseLockID(lock);
    if (saveChip.error != SAVE_OK)
        to = NULL;
    return to;
}

/* @implements main:020036B4 ds saveJobGetProgress */
s32 saveJobGetProgress(SaveJob *job) {
    s32 shift = 31 - MATH_CountLeadingZerosFunc(saveChip.pageSize);
    return FX_Div(job->done << shift, job->size) >> 12;
}

/* @implements main:020036D8 ds saveFileMake
   a header and its data in one piece of memory */
void *saveFileMake(SaveHeader *header, void *data, s32 size) {
    u8 *file = (u8 *) heapAlloc(size + sizeof(SaveHeader), 8);
    if (!file) {
        saveChip.error = SAVE_NO_MEMORY;
        return NULL;
    }
    MI_CpuCopy8(header, file, sizeof(SaveHeader));
    MI_CpuCopy8(data, file + sizeof(SaveHeader), size);
    return file;
}

/* @implements main:02003718 ds saveKindGetPlace
   where the files of a kind lie on the chip, how far apart, and how many fit */
BOOL saveKindGetPlace(s32 kind, u32 *address, u32 *step, u32 *count) {
    switch (kind) {
    case 1:
        *address = 0x2D00;
        *step = 0x238;
        *count = 39;
        break;
    case 2:
        *address = 0x2D600;
        *step = 0x2EF8;
        *count = 6;
        break;
    case 3:
        *address = 0xBD00;
        *step = 0x514;
        *count = 73;
        break;
    case 4:
        *address = 0x23000;
        *step = 0x514;
        *count = 31;
        break;
    case 5:
        *address = 0x2CE00;
        *step = 0x3C;
        *count = 31;
        break;
    case 6:
        *address = 0x8400;
        *step = 0x818;
        *count = 7;
        break;
    case 7:
        *address = 0x1D00;
        *step = 0x400;
        *count = 4;
        break;
    case 8:
        *address = 0x100;
        *step = 0xE00;
        *count = 2;
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* @implements main:020037D8 ds saveDirLoad
   the headers of all files of a kind */
SaveDir *saveDirLoad(s32 kind) {
    SaveHeader header;
    u32 address;
    u32 step;
    u32 count;
    SaveDir *dir = (SaveDir *) heapAlloc(sizeof(SaveDir), 8);
    if (!dir) {
        saveChip.error = SAVE_NO_MEMORY;
        return NULL;
    }
    saveKindGetPlace(kind, &address, &step, &count);
    dir->kind = kind;
    dir->unused = 0;
    dir->count = 0;
    dir->entries = (SaveEntry *) arrayNewTagged(count * sizeof(SaveEntry), 8);
    for (u32 i = 0; i < count; i++) {
        SaveHeader *read = (SaveHeader *) savesReadAt(address, sizeof(SaveHeader), &header);
        if (read->info.magic == saveChip.magic && read->info.serial != SAVE_DELETED) {
            dir->entries[dir->count].address = address;
            dir->entries[dir->count].copy = *read;
            dir->entries[dir->count].header = &dir->entries[dir->count].copy;
            dir->count++;
        }
        address += step;
    }
    return dir;
}

/* @implements main:020038A0 ds saveKindFindFree
   the address of the first free place, 0 when there is none */
u32 saveKindFindFree(s32 kind) {
    SaveHeader header;
    u32 address;
    u32 step;
    u32 count;
    saveKindGetPlace(kind, &address, &step, &count);
    for (u32 i = 0; i < count; i++) {
        SaveHeader *read = (SaveHeader *) savesReadAt(address, sizeof(SaveHeader), &header);
        if (read->info.magic != saveChip.magic || read->info.serial == SAVE_DELETED)
            return address;
        address += step;
    }
    saveChip.error = SAVE_NO_MEMORY;
    return 0;
}

/* @implements main:020038FC ds saveChipReset */
void saveChipReset(void) {
    saveChipFreeWork();
    saveChip.unused = 0;
}

/* @implements main:02003910 ds saveDirFree */
void saveDirFree(SaveDir *dir) {
    if (dir->entries) {
        heapFree(dir->entries);
        dir->entries = NULL;
    }
    heapFree(dir);
}

/* @implements main:0200392C ds saveSumIsRight */
BOOL saveSumIsRight(void *data, s32 size, u32 sum) {
    if (sum == saveSum(data, size))
        return TRUE;
    return FALSE;
}

/* @implements main:02003940 ds saveSum */
u16 saveSum(void *data, s32 size) {
    u8 *p = (u8 *) data;
    u16 sum = 0;
    while (size) {
        sum += *p++;
        size--;
    }
    return sum;
}

/* @implements main:02003958 ds saveChipFreeWork */
void saveChipFreeWork(void) {
    if (saveChip.spareB) {
        heapFree(saveChip.spareB);
        saveChip.spareB = NULL;
        saveChip.spareBCounts[0] = 0;
        saveChip.spareBCounts[1] = 0;
    }
    if (saveChip.spareA) {
        heapFree(saveChip.spareA);
        saveChip.spareA = NULL;
        saveChip.spareACounts[0] = 0;
        saveChip.spareACounts[1] = 0;
    }
}

/* @implements main:0200398C ds saveJobDelete */
void saveJobDelete(SaveJob *job) {
    if (job) {
        if (job->lock != -1) {
            CARD_UnlockBackup(job->lock);
            OS_ReleaseLockID(job->lock);
        }
        if (job->commands)
            heapFree(job->commands);
        if (job->buffer)
            heapFree(job->buffer);
        heapFree(job);
    }
}

/* @implements main:020039CC ds saveJobAddCopy */
BOOL saveJobAddCopy(u32 to, void *from, s32 size, SaveJob *job) {
    SaveCommand *command;
    if (!saveJobMakeRoom(job))
        return FALSE;
    command = &job->commands[job->count];
    command->what = SAVE_COPY;
    command->step.to = to;
    command->step.from = from;
    command->step.size = size;
    job->count++;
    job->room--;
    job->size += size;
    return TRUE;
}

/* @implements main:02003A10 ds saveJobAddEnd */
BOOL saveJobAddEnd(SaveJob *job) {
    if (!saveJobMakeRoom(job))
        return FALSE;
    job->commands[job->count].what = SAVE_END;
    job->count++;
    job->room--;
    return TRUE;
}

/* @implements main:02003A3C ds saveJobAddWrite */
BOOL saveJobAddWrite(SaveJob *job) {
    if (!saveJobMakeRoom(job))
        return FALSE;
    job->commands[job->count].what = SAVE_WRITE;
    job->count++;
    job->room--;
    return TRUE;
}

/* @implements main:02003A68 ds saveJobMakeRoom
   the list of commands grows by five */
BOOL saveJobMakeRoom(SaveJob *job) {
    if (!job->commands) {
        job->commands = (SaveCommand *) heapAlloc(5 * sizeof(SaveCommand), 8);
        if (!job->commands) {
            saveChip.error = SAVE_NO_MEMORY;
            return FALSE;
        }
        job->room = 5;
        job->count = 0;
    }
    if (job->room == 0) {
        SaveCommand *old;
        SaveCommand *commands = (SaveCommand *) heapAlloc((job->count + 5) * sizeof(SaveCommand), 8);
        if (!commands) {
            saveChip.error = SAVE_NO_MEMORY;
            return FALSE;
        }
        old = job->commands;
        for (u32 i = 0; i < job->count; i++)
            commands[i] = old[i];
        heapFree(old);
        job->commands = commands;
        job->room += 5;
    }
    return TRUE;
}

/* @implements main:02003AFC ds saveJobStartCopy */
BOOL saveJobStartCopy(void *from, u32 to, s32 size, SaveJob *job) {
    job->from = (s8 *) from;
    job->left = size;
    job->offset = to & (saveChip.pageSize - 1);
    job->page = to & ~(saveChip.pageSize - 1);
    job->copying = TRUE;
    return saveJobCopy(job);
}

/* @implements main:02003B28 ds saveJobWritePage */
void saveJobWritePage(u32 page, void *buffer, u32 size, SaveJob *job) {
    CARD_WriteAndVerifyBackupAsync(page, buffer, size, NULL, NULL);
    job->writing = TRUE;
}

/* @implements main:02003B54 ds saveChipGetError */
s32 saveChipGetError(void) {
    switch (CARD_GetResultCode()) {
    case 0:
        return SAVE_OK;
    case 4:
        return SAVE_NO_CHIP;
    case 1:
    case 2:
    case 3:
    case 5:
    default:
        return SAVE_FAILED;
    }
}

/* @implements main:02003B84 ds saveChipRead */
BOOL saveChipRead(u32 address, void *to, u32 size) {
    return CARD_ReadBackup(address, to, size);
}

/* @implements main:02003BA0 ds saveChipWrite */
BOOL saveChipWrite(u32 address, void *from, u32 size) {
    return CARD_WriteAndVerifyBackup(address, from, size);
}

/* @implements main:02003BC4 ds saveChipErase
   gives the chip a new magic number: no file is one any more */
BOOL saveChipErase(void) {
    u8 page[0x100];
    s32 lock;
    saveChip.error = SAVE_OK;
    lock = OS_GetLockID();
    CARD_LockBackup(lock);
    if (!CARD_IdentifyBackup(0x1202)) {
        saveChip.error = SAVE_NO_CHIP;
    } else if (!saveChipRead(0, page, saveChip.pageSize)) {
        saveChip.error = saveChipGetError();
    } else {
        *(s32 *) (page + 8) = ++saveChip.magic;
        if (!saveChipWrite(0, page, saveChip.pageSize))
            saveChip.error = saveChipGetError();
        else
            saveChip.error = SAVE_OK;
    }
    CARD_UnlockBackup(lock);
    OS_ReleaseLockID(lock);
    if (saveChip.error == SAVE_OK)
        return TRUE;
    return FALSE;
}

/* @implements main:02003C5C ds saveTitleCompare */
s32 saveTitleCompare(const s8 *a, const s8 *b) {
    s32 i;
    s32 d;
    s32 c;
    for (i = 0; (c = a[i]) != 0 && (d = b[i]) != 0; i++) {
        if (c != d)
            break;
    }
    if (c == 0 && b[i] == 0)
        return 0;
    if (c == 0 || c < b[i])
        return -1;
    if (b[i] == 0 || c > b[i])
        return 1;
    return 0;
}

/* @implements main:02003CAC ds saveTitleCopy */
s8 *saveTitleCopy(s8 *to, const s8 *from) {
    s8 *p = to;
    while (*from)
        *p++ = *from++;
    *p = 0;
    return to;
}

/* @implements main:02003CD4 ds saveFileReadIndex
   the data of the file at a place of its kind's list */
void *saveFileReadIndex(s32 kind, s32 index, s32 *size) {
    SaveDir *dir = savesGetDir(kind);
    void *data = savesReadFile(dir, index, size);
    saveDirFree(dir);
    return data;
}

/* @implements main:02003CF4 ds saveDirReadFile
   the data of a file, with its header before it; NULL when its sum is wrong */
void *saveDirReadFile(SaveDir *dir, s32 index, s32 *size) {
    SaveEntry *entries = dir->entries;
    SaveEntry *entry = &entries[index];
    s32 dataSize = saveKindSize(entry->copy.info.what);
    void *file = heapAlloc(dataSize + sizeof(SaveHeader), 8);
    void *data = (u8 *) savesReadAt(entries[index].address, dataSize + sizeof(SaveHeader), file) + sizeof(SaveHeader);
    if (!saveSumIsRight(data, dataSize, entry->header->sum)) {
        saveChip.error = SAVE_DAMAGED;
        saveChip.badKind = dir->kind;
        saveChip.badIndex = index;
        return NULL;
    }
    if (size)
        *size = dataSize;
    return data;
}

/* @implements main:02003D64 ds saveFileRead
   the data of a file by its number, NULL when it is not there */
void *saveFileRead(s32 kind, s32 id, s32 *size) {
    void *data;
    SaveDir *dir = savesGetDir(kind);
    s32 index = saveDirFind(dir, id);
    data = NULL;
    if (index != -1)
        data = savesReadFile(dir, index, size);
    saveDirFree(dir);
    return data;
}

/* @implements main:02003D94 ds saveDirFind */
s32 saveDirFind(SaveDir *dir, s32 id) {
    for (u32 i = 0; i < dir->count; i++) {
        if (id == dir->entries[i].header->info.id)
            return i;
    }
    return -1;
}

/* @implements main:02003DC0 ds saveDirFindOther
   another file with this number than the one given */
s32 saveDirFindOther(SaveDir *dir, s32 id, SaveEntry *not_) {
    for (u32 i = 0; i < dir->count; i++) {
        if (&dir->entries[i] != not_ && id == dir->entries[i].header->info.id)
            return i;
    }
    return -1;
}

/* @implements main:02003DF8 ds saveDirGetFreeId
   the smallest number no file has */
s32 saveDirGetFreeId(SaveDir *dir) {
    s32 *ids;
    s32 id;
    if (dir->count == 0)
        return 0;
    ids = (s32 *) arrayNewTagged(dir->count * sizeof(s32), 0x10);
    for (u32 i = 0; i < dir->count; i++)
        ids[i] = dir->entries[i].header->info.id;
    id = lowestFree(ids, dir->count);
    arrayFree(ids);
    return id;
}

/* @implements main:02003E44 ds saveKindIsNew
   FALSE when a file of this kind already holds the very same data */
BOOL saveKindIsNew(s32 kind, void *data, s32 size) {
    bool same;
    u32 i;
    s32 sum = saveSum(data, size);
    SaveDir *dir = savesGetDir(kind);
    same = FALSE;
    for (i = 0; i < dir->count; i++) {
        if (sum == dir->entries[i].header->sum) {
            s32 otherSize;
            void *other = saveFileReadIndex(kind, i, &otherSize);
            same = bytesAreSame(data, size, other, otherSize);
            heapFree(saveFileOf(other));
            if (same)
                break;
        }
    }
    saveDirFree(dir);
    if (!same)
        return TRUE;
    return FALSE;
}

}
