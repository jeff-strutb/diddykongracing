/* spawner.cpp: makes the things of a level as the player comes near them and takes them away again behind him. Each
   record of the object file is an entry in one of three lists: awake, its object is there; asleep; grouped, waiting for
   its group to be called. A record with range 1 is not for the spawner: the code of its kind looks for it itself. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

#define FIRST_ID 0x100
#define NOT_SPAWNED 1

extern void arrayFree(void *p);
extern s32 objectRecordSize(s32 kind);             /* how long a record of that kind is */
extern BOOL objectPlaceTest(s32 range, fx32 x, fx32 y, fx32 z);

SpawnEntry *spawnEntryInit(SpawnEntry *self);
Placement *spawnerGetNext(Spawner *self, Placement *place);
s32 spawnerMeasure(Spawner *self);
BOOL spawnerIsLast(Spawner *self, Placement *place);
void spawnListAdd(SpawnList *self, SpawnEntry *entry);
void spawnListRemove(SpawnList *self, SpawnEntry *entry);
void spawnListEmpty(SpawnList *self);

static inline void spawnListInit(SpawnList *self) {
    self->head = NULL;
    self->tail = NULL;
    self->count = 0;
}

/* @implements main:0200E800 ds spawnEntryWake */
void spawnEntryWake(SpawnEntry *self, ObjectList *objects) {
    self->object = objectListMakeFrom(objects, self->place, self->id);
}

/* @implements main:0200E814 ds spawnEntrySleep */
void spawnEntrySleep(SpawnEntry *self) {
    objectKill(self->object);
    self->object = NULL;
}

/* @implements main:0200E824 ds spawnEntryIsNear
   near where it is now, or near the place it comes from */
BOOL spawnEntryIsNear(SpawnEntry *self) {
    if (self->object && objectIsNear(self->object))
        return TRUE;
    return objectPlaceTest(self->place->range, self->place->x << 12, self->place->y << 12, self->place->z << 12);
}

/* @implements main:0200E854 ds spawnerInit */
Spawner *spawnerInit(Spawner *self) {
    spawnListInit(&self->awake);
    spawnListInit(&self->asleep);
    spawnListInit(&self->grouped);
    self->count = 0;
    self->spawnable = 0;
    self->places = NULL;
    self->entries = NULL;
    return self;
}

/* @implements main:0200E874 ds spawnerDestroy */
Spawner *spawnerDestroy(Spawner *self) {
    if (self->entries)
        arrayFree(self->entries);
    spawnListEmpty(&self->grouped);
    spawnListEmpty(&self->asleep);
    spawnListEmpty(&self->awake);
    return self;
}

/* @implements main:0200E8A0 ds spawnerSetFile
   the file is a count and so many records */
void spawnerSetFile(Spawner *self, s32 *file) {
    self->count = file[0];
    self->places = (Placement *) &file[1];
    self->size = spawnerMeasure(self);
    self->spawnable = 0;
    Placement *place = self->places;
    for (s32 i = 0; i < self->count; i++) {
        if (place->range != NOT_SPAWNED)
            self->spawnable++;
        place = spawnerGetNext(self, place);
    }
    self->entries = (SpawnEntry *) __cxa_vec_new(self->spawnable, sizeof(SpawnEntry), 0, (NitroCtor) spawnEntryInit, NULL);
    s32 n = 0;
    place = self->places;
    for (s32 i = 0; i < self->count; i++) {
        if (place->range != NOT_SPAWNED) {
            self->entries[n].place = place;
            self->entries[n].id = n + FIRST_ID;
            if (place->group == 0)
                spawnListAdd(&self->asleep, &self->entries[n]);
            else
                spawnListAdd(&self->grouped, &self->entries[n]);
            n++;
        }
        place = spawnerGetNext(self, place);
    }
}

/* @implements main:0200E968 ds spawnEntryInit */
SpawnEntry *spawnEntryInit(SpawnEntry *self) {
    self->next = NULL;
    self->prev = NULL;
    return self;
}

/* @implements main:0200E970 ds spawnerWakeNear */
void spawnerWakeNear(Spawner *self, ObjectList *objects) {
    SpawnEntry *entry, *next;
    for (entry = self->asleep.head; entry; entry = next) {
        next = entry->next;
        if (spawnEntryIsNear(entry)) {
            spawnEntryWake(entry, objects);
            spawnListRemove(&self->asleep, entry);
            spawnListAdd(&self->awake, entry);
        }
    }
}

/* @implements main:0200E9B0 ds spawnerSleepFar */
void spawnerSleepFar(Spawner *self) {
    SpawnEntry *entry, *next;
    for (entry = self->awake.head; entry; entry = next) {
        next = entry->next;
        if (!spawnEntryIsNear(entry)) {
            spawnEntrySleep(entry);
            spawnListRemove(&self->awake, entry);
            spawnListAdd(&self->asleep, entry);
        }
    }
}

/* @implements main:0200E9EC ds spawnerWakeGroup */
void spawnerWakeGroup(Spawner *self, ObjectList *objects, s32 group) {
    SpawnEntry *entry, *next;
    for (entry = self->grouped.head; entry; entry = next) {
        next = entry->next;
        if (group == entry->place->group && spawnEntryIsNear(entry)) {
            spawnEntryWake(entry, objects);
            spawnListRemove(&self->grouped, entry);
            spawnListAdd(&self->awake, entry);
        }
    }
}

/* @implements main:0200EA3C ds spawnerFindFirst
   the first record of a kind */
Placement *spawnerFindFirst(Spawner *self, s32 kind) {
    self->cursor = self->places;
    self->soughtKind = kind;
    while (self->cursor) {
        if (self->soughtKind == self->cursor->kind)
            return self->cursor;
        self->cursor = spawnerGetNext(self, self->cursor);
    }
    return NULL;
}

/* @implements main:0200EA6C ds spawnerFindNext
   the next, if it stands right behind the last one found: records of one kind lie together */
Placement *spawnerFindNext(Spawner *self) {
    self->cursor = spawnerGetNext(self, self->cursor);
    if (self->cursor && self->soughtKind == self->cursor->kind)
        return self->cursor;
    return NULL;
}

/* @implements main:0200EA8C ds spawnerGetFirst */
Placement *spawnerGetFirst(Spawner *self) {
    return self->places;
}

/* @implements main:0200EA90 ds spawnerGetNext */
Placement *spawnerGetNext(Spawner *self, Placement *place) {
    if (spawnerIsLast(self, place))
        return NULL;
    return (Placement *) ((u8 *) place + objectRecordSize(place->kind));
}

/* @implements main:0200EAAC ds spawnerGetNextOf
   the record behind this one if it is of that kind */
Placement *spawnerGetNextOf(Spawner *self, Placement *place, s32 kind) {
    if (spawnerIsLast(self, place))
        return NULL;
    Placement *next = (Placement *) ((u8 *) place + objectRecordSize(place->kind));
    if (next->kind != kind)
        next = NULL;
    return next;
}

/* @implements main:0200EAD4 ds spawnerMeasure
   the length of all records */
s32 spawnerMeasure(Spawner *self) {
    s32 i, size;
    self->cursor = self->places;
    size = 0;
    i = 0;
    while (i < self->count) {
        s32 length = objectRecordSize(self->cursor->kind);
        i++;
        size += length;
        self->cursor = (Placement *) ((u8 *) self->cursor + length);
    }
    return size;
}

/* @implements main:0200EB04 ds spawnerForget
   an object of the spawner's is gone; it does not come back */
void spawnerForget(Spawner *self, Object *object) {
    if (object->id >= FIRST_ID) {
        s32 i = object->id - FIRST_ID;
        self->entries[i].object = NULL;
        spawnListRemove(&self->awake, &self->entries[i]);
    }
}

/* @implements main:0200EB30 ds spawnerIsLast */
BOOL spawnerIsLast(Spawner *self, Placement *place) {
    if ((u8 *) place + objectRecordSize(place->kind) == (u8 *) self->places + self->size)
        return TRUE;
    return FALSE;
}

/* @implements main:0200EB54 ds spawnListAdd */
void spawnListAdd(SpawnList *self, SpawnEntry *entry) {
    if (self->tail) {
        entry->prev = self->tail;
        self->tail->next = entry;
    } else {
        self->head = entry;
    }
    self->tail = entry;
    self->count++;
}

/* @implements main:0200EB70 ds spawnListRemove */
void spawnListRemove(SpawnList *self, SpawnEntry *entry) {
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == entry) {
        SpawnEntry *next = entry->next;
        self->head = next;
        next->prev = NULL;
    } else if (self->tail == entry) {
        SpawnEntry *prev = entry->prev;
        self->tail = prev;
        prev->next = NULL;
    } else {
        SpawnEntry *prev = entry->prev;
        SpawnEntry *next = entry->next;
        prev->next = next;
        next->prev = prev;
    }
    entry->next = NULL;
    entry->prev = NULL;
    self->count--;
}

/* @implements main:0200EBB4 ds spawnListEmpty */
void spawnListEmpty(SpawnList *self) {
    while (self->head)
        spawnListRemove(self, self->head);
}

}
