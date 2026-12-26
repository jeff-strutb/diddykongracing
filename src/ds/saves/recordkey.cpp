/* recordkey.cpp: the drives kept on the card to race against: the number each is filed under, with the course, the
   vehicle and a place from 0 to 4, and the choice of the place for a new one. */
#include "ds.h"
#include "nitro.h"

#define DRIVES_PER_COURSE 5
#define NO_KEY 0xFFFF

typedef struct {
    s32 course;                                 /* 00 */
    s32 f04;
    s32 vehicle;                                /* 08 */
    s32 f0C;
    u32 time;                                   /* 10 */
    u8 pad14[0x1C];
    s32 isKept;                                 /* 30 */
} Drive;
typedef struct { u8 pad00[8]; u16 key; u8 pad0A[0xA]; u32 time; } DriveHead;
typedef struct { s32 f00; DriveHead *head; u8 pad08[0x18]; } DriveEntry;
typedef struct { u8 pad00[8]; u32 count; DriveEntry *entries; } DriveFile;

extern "C" {
void saveDirFree(DriveFile *file);
void saveBeginFile(s32 kind, void *data, s32 size, u16 key, void *head);
DriveFile *savesGetDir(s32 kind);

/* @implements main:020552C4 ds driveKeyMake */
u16 driveKeyMake(s32 place, s32 course, s32 vehicle)
{
    u32 key = 0;
    key |= place;
    key |= course << 8;
    key |= vehicle << 14;
    return key;
}

/* @implements main:020552D8 ds driveKeyWithoutPlace */
u16 driveKeyWithoutPlace(s32 key)
{
    return key & ~0xF;
}

/* @implements main:020552E4 ds driveKeyWithPlace */
u16 driveKeyWithPlace(s32 key, s32 place)
{
    return key | place;
}

/* @implements main:020552EC ds driveSave */
void driveSave(Drive *self)
{
    s32 key = driveKeyMake(0, self->course, self->vehicle);
    self->isKept = 0;
    u32 time = self->time;
    saveBeginFile(3, self, 0x4FC, key, &time);
}

/* @implements main:02055320 ds driveChooseKey
   the next free place of the course, or that of the slowest drive when the new one is faster; else NO_KEY */
void driveChooseKey(s32 course, s32 vehicle, u32 time, u16 *key)
{
    DriveFile *file = savesGetDir(4);
    u32 slowest = 0;
    s32 slowestPlace = -1;
    s32 count = 0;
    s32 wanted = driveKeyWithoutPlace(driveKeyMake(count, course, vehicle));
    for (u32 i = 0; i < file->count; i++) {
        if (wanted == driveKeyWithoutPlace(file->entries[i].head->key)) {
            if (file->entries[i].head->time > slowest) {
                slowest = file->entries[i].head->time;
                slowestPlace = i;
            }
            count++;
        }
    }
    if (count < DRIVES_PER_COURSE)
        *key = driveKeyWithPlace(wanted, count);
    else if (time < slowest)
        *key = driveKeyWithPlace(wanted, slowestPlace);
    else
        *key = NO_KEY;
    saveDirFree(file);
}

/* @implements main:020553C4 ds driveIsToBeKept */
s32 driveIsToBeKept(Drive *self)
{
    return self->isKept == 0 ? 1 : 0;
}
}
