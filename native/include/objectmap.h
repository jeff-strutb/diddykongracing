/* objectmap.h: which objects a level has and which kind each object number is.
 */
#ifndef OBJECTMAP_H
#define OBJECTMAP_H

#include "game.h"

/* An object map: the pack's PACK_OBJECT_MAP n, which objectMapLoad takes a copy of. The entries lie
 * one behind the other, each as long as its own size says (mapEntrySize); each begins as ObjectEntry
 * and goes on as the entry type of its object's kind (kinds.h) */
typedef struct ObjectMap {
    s32 size;                   /* of the entries, in bytes */
    s32 adventure;              /* the map to take in its place when Player Select is an adventure's; 0: this one */
    s32 zeros[2];
    ObjectEntry entries[1];
} ObjectMap;

#define MAP_ENTRY_SIZE 0x3F             /* in ObjectEntry.size; bit 7 is the object number's bit 8 */
#define mapEntrySize(entry) ((entry)->size & MAP_ENTRY_SIZE)
#define mapEntryNext(entry) ((ObjectEntry *) ((u8 *) (entry) + mapEntrySize(entry)))
#define mapEntryObject(entry) ((entry)->objectId | ((entry)->size & 0x80) << 1)

/* The kind of each object number: the pack's PACK_OBJECT_KINDS 0 */
typedef struct ObjectKinds {
    s32 count;
    s16 kinds[1];               /* [count] */
} ObjectKinds;

/* What stands on an object whose model has solid faces (objectcollision.c) */
typedef struct ModelContact {
    s32 time;                   /* frames it stays valid, 0: free */
    Object *obj;
    Object *model;
    f32 pos[12];
    s32 con_3C;
} ModelContact;

/* Made by objectsInit (objectsetup.c), kept for the run. The room is what each of their files counts to,
 * or more */
#define OBJECT_LIST_ROOM 2048           /* of gObjects and gObjectsToFree; the cartridge has 512 and 200 */
#define SOLID_OBJECTS 20
#define ACTOR_KEYS 512
#define CHECKPOINTS 64                  /* the cartridge has 60 */
#define KIND_10_OBJECTS 20
#define RACERS_ROOM 10
#define NODES_ROOM 128
#define COUNTDOWNS 8
#define MODEL_CONTACTS 16

extern const s16 *gObjectIdToKind;
extern s32 gObjectKindCount;            /* the kinds there are headers of */
extern s32 gLastObjectId;
extern ModelContact *gModelContacts;    /* [MODEL_CONTACTS] */

#endif
