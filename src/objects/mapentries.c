/* mapentries.c: work on the entries of the two object maps while the game runs: adding, changing
 * and removing one. Nothing in the game calls it; it is left from the making of the levels. After
 * it the calls that give out the list of objects.
 */
#include "objectparts.h"
#include "testprint.h"

#define ENTRY_BYTES 0x3F
#define MOST_OBJECTS 512

typedef struct {
    s32 size;                   /* 0x00 */
    s32 zeros[3];               /* 0x04 */
} ObjectMap;

extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern s32 gObjectParticleCount;
extern ObjectEntry *gObjectMapEntries[2];
extern s32 gObjectMapSizes[2];
extern ObjectMap *gObjectMaps[2];
extern s32 gCurrentObjectMap;

s32 objectLogAdd(s16 id);

/* @implements 0x8000E4E8 us mapFinish
   WHAT IT DOES: makes a map ready to be saved
   HOW: writes its size at its start and 16 zero bytes behind its last entry
   WAITS: no
   entry: which map; exit: the map (unreached) */
void mapFinish(s32 slot) {
    s32 i;
    ObjectMap *map;
    u8 *end;

    map = gObjectMaps[slot];
    map->size = gObjectMapSizes[slot];
    map->zeros[2] = 0;
    map->zeros[1] = 0;
    map->zeros[0] = 0;
    end = (u8 *) gObjectMapEntries[slot] + gObjectMapSizes[slot];
    for (i = 0; i < 16; i++) { end[i] = 0; }
}

/* @implements 0x8000E558 us mapOfObject
   WHAT IT DOES: which of the two maps an object is from
   HOW: by where its entry lies. The sizes are bytes but are used as entries of 8, so the first
   map's range is too long; an object from neither counts as the second's
   WAITS: no
   entry: the object; exit: 0 or 1 (unreached) */
s32 mapOfObject(Object *obj) {
    s32 entry;

    if (obj->entry == NULL) {
        return 1;
    }
    entry = (s32) obj->entry;
    if (entry >= (s32) gObjectMapEntries[0] && entry <= (s32) (gObjectMapEntries[0] + gObjectMapSizes[0])) {
        return 0;
    }
    if (entry >= (s32) gObjectMapEntries[1] && entry <= (s32) (gObjectMapEntries[1] + gObjectMapSizes[1])) {
        return 1;
    }
    testPrint("objGetScope: Unknown scope for object %d\n", obj->objectId);
    return 1;
}

/* @implements 0x8000E5EC us mapRemoveEntry
   WHAT IT DOES: takes an entry out of its map
   HOW: moves all behind it down, and the entries the objects point to with them. An entry in
   neither map leaves the map's number unset
   WAITS: no
   entry: the entry; exit: the map and the objects (unreached) */
void mapRemoveEntry(ObjectEntry *entry) {
    s32 size;
    s32 i;
    Object *obj;
    s32 ends[2];
    u8 *from;
    u8 *to;
    u8 *end;
    s32 slot;
    s32 unused;

    size = entry->size & ENTRY_BYTES;
    ends[0] = (s32) gObjectMapEntries[0] + gObjectMapSizes[0];
    ends[1] = (s32) gObjectMapEntries[1] + gObjectMapSizes[1];
    if ((s32) entry >= (s32) gObjectMapEntries[0] && (s32) entry < ends[0]) {
        slot = 0;
    } else if ((s32) entry >= (s32) gObjectMapEntries[1] && (s32) entry < ends[1]) {
        slot = 1;
    }
    to = (u8 *) entry;
    from = (u8 *) entry + size;
    end = (u8 *) ends[slot];
    while (from < end) {
        *to++ = *from++;
    }
    gObjectMapSizes[slot] -= size;
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && obj->entry != NULL) {
            if ((s32) entry < (s32) obj->entry && (s32) obj->entry < (s32) end) {
                obj->entry = (ObjectEntry *) ((s32) obj->entry - size);
            } else if ((s32) entry == (s32) obj->entry) {
                obj->entry = NULL;
            }
        }
    }
}

/* @implements 0x8000E79C us mapReplaceEntry
   WHAT IT DOES: puts another entry in an entry's place
   HOW: moves all behind it when the sizes differ
   WAITS: no
   entry: the entry in the current map, the new one; exit: the map (unreached) */
void mapReplaceEntry(u8 *entry, u8 *other) {
    s32 oldSize;
    s32 newSize;
    s32 i;
    u8 *end;
    u8 *from;
    u8 *to;
    u8 *stop;
    s32 slot;

    oldSize = entry[1] & ENTRY_BYTES;
    newSize = other[1] & ENTRY_BYTES;
    slot = gCurrentObjectMap;
    end = (u8 *) gObjectMaps[slot] + gObjectMapSizes[slot] + sizeof(ObjectMap);
    if (newSize < oldSize) {
        to = entry + newSize;
        from = entry;
        if (from != NULL); /* a test that left no code */
        stop = end;
        from += oldSize;
        while (from < stop) {
            *to++ = *from++;
        }
    } else if (oldSize < newSize) {
        to = end + newSize - oldSize;
        from = end;
        stop = entry;
        stop += newSize;
        while (to > stop) {
            *--to = *--from;
        }
    }
    i = 0;
    do {
        entry[i] = other[i];
        i++;
    } while (i < newSize);
    gObjectMapSizes[slot] = gObjectMapSizes[slot] + newSize - oldSize;
}

/* @implements 0x8000E898 us mapAddEntry
   WHAT IT DOES: puts a copy of an entry behind a map's last
   HOW: byte by byte; does not look whether there is room
   WAITS: no
   entry: the entry, which map; exit: the copy (unreached) */
ObjectEntry *mapAddEntry(ObjectEntry *entry, s32 slot) {
    ObjectEntry *to;
    s32 i;
    s32 size;
    u8 *from;
    u8 *dest;

    size = entry->size & ENTRY_BYTES;
    to = (ObjectEntry *) ((s32) gObjectMapEntries[slot] + gObjectMapSizes[slot]);
    gObjectMapSizes[slot] += size;
    from = (u8 *) entry;
    dest = (u8 *) to;
    for (i = 0; i < size; i++) {
        dest[i] = from[i];
    }
    return to;
}

/* @implements 0x8000E948 us objectAt
   WHAT IT DOES: an object by its place in the list
   HOW: gObjects
   WAITS: no
   entry: the place; exit: the object or NULL */
Object *objectAt(s32 index) {
    if (index < 0 || index >= gObjectCount) {
        return NULL;
    }
    return gObjects[index];
}

/* @implements 0x8000E988 us objectList
   WHAT IT DOES: gives out the list of objects
   HOW: with the first that has to be moved each frame and the number of all
   WAITS: no
   entry: where to put the two; exit: the list */
Object **objectList(s32 *first, s32 *count) {
    *first = gFirstTickedObject;
    *count = gObjectCount;
    return gObjects;
}

/* @implements 0x8000E9B0 us objectListCount
   WHAT IT DOES: how many objects there are
   HOW: gObjectCount
   WAITS: no
   entry: nothing; exit: the count (unreached) */
s32 objectListCount(void) {
    return gObjectCount;
}

/* @implements 0x8000E9C0 us objectParticleCount
   WHAT IT DOES: how many particles are in the list of objects
   HOW: gObjectParticleCount
   WAITS: no
   entry: nothing; exit: the count (unreached) */
s32 objectParticleCount(void) {
    return gObjectParticleCount;
}

/* @implements 0x8000E9D0 us objectListAddParticle
   WHAT IT DOES: puts a particle into the list of objects
   HOW: marks it, so that all who walk the list know
   WAITS: no
   entry: the particle; exit: the list */
void objectListAddParticle(Object *particle) {
    particle->trans.flags |= OBJECT_IS_PARTICLE;
    objectLogAdd(particle->kind | 0xC000);
    gObjects[gObjectCount] = particle;
    gObjectCount++;
    if (gObjectCount >= MOST_OBJECTS) {
        testPrint("ObjList (Part) Overflow %d!!!\n", gObjectCount);
    }
    gObjectParticleCount++;
}
