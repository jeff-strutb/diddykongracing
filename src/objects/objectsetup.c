/* objectsetup.c: the memory the objects need, the kinds' headers, and the making of all objects of a
 * level's map.
 */
#include "objectparts.h"
#include "testprint.h"

#define OBJECT_POOL_SIZE 0x15800
#define OBJECT_POOL_SLOTS 512
#define OBJECT_SCRATCH_SIZE 0x800
#define MAP_SIZE 0x3000
#define DOORS 16

/* files of the ROM */
#define FILE_ASSETS 15
#define FILE_ASSET_OFFSETS 16
#define FILE_MAP_OFFSETS 20
#define FILE_MAPS 21
#define FILE_HEADER_OFFSETS 33
#define FILE_HEADERS 34
#define FILE_KINDS 35

#define ASSET_SCRAMBLED 65

typedef struct {
    s32 used;                   /* 0x00 */
    u8 e64_4[60];               /* 0x04 */
} Entry64;

/* The start of a map: 16 bytes, its entries after it */
typedef struct {
    s32 size;                   /* 0x00  of the entries */
    s32 zeros[3];               /* 0x04 */
} ObjectMap;

extern s32 osTvType;                  /* the television's kind: 0 is PAL */
extern s8 gRaceIsScene;
extern s8 gRacersSwapDue;
extern s8 gSharedSecondView;
extern s8 gActorSignalSlot;
extern s8 gActorSignals[2];
extern s8 gActorsRestart;
extern s8 gActorCameraCount;
extern s8 gVehicleChangeDelay;
extern s8 gActorsHold;
extern s32 *gObjectScratch;
extern s32 gObjectsUnreadA;
extern s32 gObjectsUnreadB;
extern s32 *gObjectHeaderOffsets;
extern s32 gObjectKindCount;
extern s32 *gObjectAssets;
extern s32 *gObjectAssetOffsets;
extern s32 gObjectAssetCount;
extern f32 gLastTicks;
extern s32 gObjectListsMade;
extern s32 gNextFinishPlace;
extern s8 gRaceWon;
extern s8 *gCountdowns;
extern s8 gActorListId;
extern s8 gDoorsHeldOpen;
extern s8 gSwapCount;
extern s8 gSwapKeep;
extern s8 gSilverCoinsOut;
extern Object *gDoors[DOORS];
extern ObjectHeader **gObjectHeaders;
extern u8 *gObjectHeaderUses;
extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern s32 gObjectParticleCount;
extern void *gObjectPool;
extern Object **gSolidObjects;
extern s32 gSolidObjectCount;
extern void *gActorKeys;
extern s16 gActorKeyCount;
extern s16 gCutscene;
extern s16 gObjectListSplit;
extern s8 gCutsceneChanged;
extern s32 gFlushMark;
extern ObjectEntry *gObjectMapEntries[2];
extern s32 gObjectMapSizes[2];
extern s32 gObjectMapIds[2];
extern ObjectMap *gObjectMaps[2];
extern s16 *gObjectIdToKind;
extern s32 gLastObjectId;
extern s32 gCurrentObjectMap;
extern Object **gObjectsToFree;
extern s32 gObjectsToFreeCount;
extern void *gCheckpoints;
extern s32 gCheckpointCount;
extern s32 gCheckpointTotal;
extern void *gKind10Objects;
extern Object **gRacers;
extern Object **gRacersByPlace;
extern Object **gRacersByIndex;
extern s32 gRacerCount;
extern s8 gTimeTrialChosen;
extern s8 gTimeTrial;
extern s8 gChallenge;
extern s8 gChallengeDelay;
extern s32 *gNodes;
extern s32 gNodesTouched[2];
extern s32 gMusicGate;
extern Entry64 *gModelContacts;

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void *memNewSubPool(s32 bytes, s32 slots);
void *memSubPoolAlloc(void *pool, s32 size);
void *romLoadFile(s32 file);
s32 romFileSize(s32 file);
s32 romLoadPart(s32 file, void *to, s32 offset, s32 size);
s32 inflateSizeInFile(s32 file, s32 offset);
void *inflate(void *from, void *to);
void shadingSetLevel(f32 a, f32 b, s32 c, s32 d, s32 e);
void ghostFreeStaff(void);
void rumbleEnable(s32 on);
s32 menuIsTwoPlayerAdventure(void);
void racersSwap(void);
GameState *gameStateGet(void);
s32 menuIsTracksMode(void);
u8 levelGetType(void);
void checkpointsInit(void);
void kind10Init(void);
void cutsceneInit(void);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectsFlushFreed(void);
void objectDestroy(Object *obj, s32 all);
void assetUnscramble(u8 *data, s32 size);
void objectsReset(void);

/* @implements 0x8000BF8C us objectsInit
   WHAT IT DOES: gets the memory of all object lists and loads the tables of object kinds
   HOW: the counts come from the tables' end marks; one asset is unscrambled at once
   WAITS: no
   entry: nothing; exit: the lists, empty */
void objectsInit(void) {
    s32 i;

    shadingSetLevel(0.67f, 0.33f, 0, -0x2000, 0);
    gObjectPool = memNewSubPool(OBJECT_POOL_SIZE, OBJECT_POOL_SLOTS);
    gObjectsToFree = memAllocSafe(800, COLOUR_OBJECTS);
    gSolidObjects = memAllocSafe(80, COLOUR_OBJECTS);
    gActorKeys = memAllocSafe(512, COLOUR_OBJECTS);
    gCheckpoints = memAllocSafe(3600, COLOUR_OBJECTS);
    gKind10Objects = memAllocSafe(80, COLOUR_OBJECTS);
    gRacers = memAllocSafe(40, COLOUR_OBJECTS);
    gRacersByIndex = memAllocSafe(40, COLOUR_OBJECTS);
    gRacersByPlace = memAllocSafe(40, COLOUR_OBJECTS);
    gNodes = memAllocSafe(512, COLOUR_OBJECTS);
    gCountdowns = memAllocSafe(8, COLOUR_OBJECTS);
    gModelContacts = memAllocSafe(1024, COLOUR_OBJECTS);
    gObjectIdToKind = romLoadFile(FILE_KINDS);
    gLastObjectId = (romFileSize(FILE_KINDS) >> 1) - 1;
    while (gObjectIdToKind[gLastObjectId] == 0) {
        gLastObjectId--;
    }
    gObjectScratch = memAllocSafe(OBJECT_SCRATCH_SIZE, COLOUR_OBJECTS);
    gObjectHeaderOffsets = romLoadFile(FILE_HEADER_OFFSETS);
    gObjectKindCount = 0;
    while (gObjectHeaderOffsets[gObjectKindCount] != -1) {
        gObjectKindCount++;
    }
    gObjectKindCount--;
    gObjectHeaders = memAllocSafe(gObjectKindCount * 4, 0xFFFFFFFF);
    gObjectHeaderUses = memAllocSafe(gObjectKindCount, 0xFFFFFFFF);
    for (i = 0; i < gObjectKindCount; i++) {
        gObjectHeaderUses[i] = 0;
    }
    gObjectAssets = romLoadFile(FILE_ASSETS);
    gObjectAssetOffsets = romLoadFile(FILE_ASSET_OFFSETS);
    gObjectAssetCount = 0;
    while (gObjectAssetOffsets[gObjectAssetCount] != -1) {
        gObjectAssetCount++;
    }
    assetUnscramble((u8 *) &gObjectAssets[gObjectAssetOffsets[ASSET_SCRAMBLED]],
                    (gObjectAssetOffsets[ASSET_SCRAMBLED + 1] - gObjectAssetOffsets[ASSET_SCRAMBLED]) * 4);
    gObjects = memAllocSafe(2048, COLOUR_OBJECTS);
    gRaceWon = 0;
    gTimeTrialChosen = 0;
    gTimeTrial = 0;
    gLastTicks = 2.0f;
    objectsReset();
}

/* @implements 0x8000C2D8 us assetUnscramble
   WHAT IT DOES: undoes the scrambling of an asset, in place
   HOW: in each four bytes, the pairs of bits are dealt out again; then the two bits of a pair
   change places
   WAITS: no
   entry: the data, its size in bytes; exit: the data */
void assetUnscramble(u8 *data, s32 size) {
    s32 i;
    s32 j;
    u8 *at;
    u8 bits[4];

    at = data;
    for (i = 0; i < size >> 2; i++) {
        bits[0] = (at[0] & 0xC0) | ((at[1] & 0xC0) >> 2) | ((at[2] & 0xC0) >> 4) | ((at[3] & 0xC0) >> 6);
        bits[1] = ((at[0] & 0x30) << 2) | (at[1] & 0x30) | ((at[2] & 0x30) >> 2) | ((at[3] & 0x30) >> 4);
        bits[2] = ((at[0] & 0x0C) << 4) | ((at[1] & 0x0C) << 2) | (at[2] & 0x0C) | ((at[3] & 0x0C) >> 2);
        bits[3] = ((at[0] & 0x03) << 6) | ((at[1] & 0x03) << 4) | ((at[2] & 0x03) << 2) | (at[3] & 0x03);
        for (j = 0; j < 4; j++) {
            *at = ((bits[j] & 0xAA) >> 1) | ((bits[j] & 0x55) << 1);
            at++;
        }
    }
}

/* @implements 0x8000C460 us objectsReset
   WHAT IT DOES: empties every list and clears the state of the race
   HOW: one variable after the other
   WAITS: no
   entry: nothing; exit: the variables */
void objectsReset(void) {
    s32 i;

    gActorsRestart = 1;
    gObjectsUnreadA = 0;
    gObjectsUnreadB = 0;
    gObjectsToFreeCount = 0;
    gSolidObjectCount = 0;
    gCheckpointCount = 0;
    gCheckpointTotal = 0;
    gRacerCount = 0;
    gActorKeyCount = 0;
    gActorSignalSlot = 0;
    gActorSignals[0] = 0;
    gActorSignals[1] = 0;
    for (i = 0; i < 128; i++) {
        gNodes[i] = 0;
    }
    for (i = 0; i < 8; i++) {
        gCountdowns[i] = 0;
    }
    for (i = 0; i < 16; i++) {
        gModelContacts[i].used = 0;
    }
    gNodesTouched[0] = 255;
    gNodesTouched[1] = 255;
    gObjectCount = 0;
    gFirstTickedObject = 0;
    gObjectParticleCount = 0;
    gFlushMark = 0;
    gActorListId = 0;
    gCutscene = 0;
    gCutsceneChanged = 1;
    gObjectListSplit = 0;
    gVehicleChangeDelay = 0;
    gChallenge = 0;
    gChallengeDelay = 0;
    gMusicGate = 0;
    gSwapCount = 0;
    gSwapKeep = 1;
    gActorsHold = 0;
    gDoorsHeldOpen = 0;
}

/* @implements 0x8000C604 us objectsFreeAll
   WHAT IT DOES: ends a level's objects: destroys all of them and frees the two maps
   HOW: first those already marked, then the whole list
   WAITS: no
   entry: the lists; exit: the lists, empty */
void objectsFreeAll(void) {
    s32 i;
    s32 count;

    ghostFreeStaff();
    gSharedSecondView = 0;
    if (gRaceIsScene != 0) {
        rumbleEnable(1);
    }
    gRaceIsScene = 0;
    if (gRacersSwapDue != 0 && menuIsTwoPlayerAdventure() != 0) {
        gRacersSwapDue = 0;
        racersSwap();
    }
    objectsFlushFreed();
    count = gObjectCount;
    for (i = 0; i < count; i++) {
        objectDestroy(gObjects[i], TRUE);
    }
    gObjectsToFreeCount = 0;
    gObjectCount = 0;
    gFirstTickedObject = 0;
    objectsReset();
    memFree(gObjectMaps[0]);
    memFree(gObjectMaps[1]);
}

/* @implements 0x8000C718 us objectHeaderLoad
   WHAT IT DOES: an object kind's header, loaded when nobody has it yet
   HOW: counts its users; the offsets inside it become addresses
   WAITS: for the ROM
   entry: the kind; exit: the header or NULL */
ObjectHeader *objectHeaderLoad(s32 kind) {
    s32 offset;
    s32 size;
    ObjectHeader *header;

    if (gObjectHeaderUses[kind] != 0) {
        gObjectHeaderUses[kind]++;
        return gObjectHeaders[kind];
    }
    offset = gObjectHeaderOffsets[kind];
    size = gObjectHeaderOffsets[kind + 1] - offset;
    header = memSubPoolAlloc(gObjectPool, size);
    if (header != NULL) {
        romLoadPart(FILE_HEADERS, header, offset, size);
        header->lightEntries = (s32 *) ((u8 *) header + (s32) header->lightEntries);
        header->particleEntries = (s32 *) ((u8 *) header + (s32) header->particleEntries);
        header->vehiclePartIds = (s32 *) ((u8 *) header + (s32) header->vehiclePartIds);
        header->vehiclePartIndices = (s8 *) ((u8 *) header + (s32) header->vehiclePartIndices);
        header->modelIds = (s32 *) ((u8 *) header + (s32) header->modelIds);
        gObjectHeaders[kind] = header;
        gObjectHeaderUses[kind] = 1;
    } else {
        testPrint("Objects out of ram(1) !!\n");
        return NULL;
    }
    return header;
}

/* @implements 0x8000C844 us objectHeaderRelease
   WHAT IT DOES: gives one use of a header back and frees it after the last
   HOW: by its count
   WAITS: no
   entry: the kind; exit: nothing */
void objectHeaderRelease(s32 kind) {
    if (gObjectHeaderUses[kind] != 0) {
        gObjectHeaderUses[kind]--;
        if (gObjectHeaderUses[kind] == 0) {
            memFree(gObjectHeaders[kind]);
        }
    }
}

/* @implements 0x8000C8B4 us ticksForTv
   WHAT IT DOES: turns a time in sixtieths of a second into the ticks of the television
   HOW: five sixths of it on PAL; a negative time stays
   WAITS: no
   entry: the time; exit: ticks */
s32 ticksForTv(s32 time) {
    if (osTvType != 0 || time < 0) {
        return time;
    }
    return time * 5 / 6;
}

/* @implements 0x8000C8F8 us objectMapLoad
   WHAT IT DOES: loads one of a level's object maps and makes its objects
   HOW: reads the packed map to the end of its memory and unpacks it to the start. An empty map
   leaves the table of offsets allocated: the ROM forgets it
   WAITS: for the ROM
   entry: the map's number, which of the two; exit: the objects, the map's entries */
void objectMapLoad(s32 mapId, s32 slot) {
    s32 size;
    s32 offset;
    s32 value;                  /* the bosses beaten, then the place in the map */
    u8 *map;
    s32 count;
    GameState *state;
    s32 *offsets;
    ObjectEntry *entry;
    u8 *packed;
    s32 inflated;

    state = gameStateGet();
    value = state->bosses;
    value |= 0x820;
    gSilverCoinsOut = !(state->courseFlags[state->level] & 4) && ((1 << state->world) & value);
    if (!(state->courseFlags[state->level] & 2)) {
        gSilverCoinsOut = FALSE;
    }
    if (menuIsTracksMode()) {
        gSilverCoinsOut = FALSE;
    }
    if (levelGetType()) {
        gSilverCoinsOut = FALSE;
    }
    gActorCameraCount = 0;
    map = memAllocSafe(MAP_SIZE, COLOUR_OBJECTS);
    gObjectMaps[slot] = (ObjectMap *) map;
    gObjectMapEntries[slot] = (ObjectEntry *) (map + sizeof(ObjectMap));
    gObjectMapSizes[slot] = 0;
    gObjectMapIds[slot] = mapId;
    offsets = romLoadFile(FILE_MAP_OFFSETS);
    for (count = 0; offsets[count] != -1; count++) {}
    count--;
    if (mapId >= count) {
        mapId = 0;
    }
    offset = offsets[mapId];
    size = offsets[mapId + 1] - offset;
    if (size != 0) {
        inflated = inflateSizeInFile(FILE_MAPS, offset);
        packed = map + inflated - size + 32;
        romLoadPart(FILE_MAPS, packed, offset, size);
        inflate(packed, map);
        memFree(offsets);
        gObjectMapEntries[slot] = (ObjectEntry *) (gObjectMaps[slot] + 1);
        gObjectMapSizes[slot] = ((ObjectMap *) map)->size;
        gCurrentObjectMap = slot;
        for (value = 0; value < gObjectMapSizes[slot];) {
            objectSpawn(gObjectMapEntries[slot], SPAWN_LISTED);
            entry = gObjectMapEntries[slot];
            value += entry->size & 0x3F;
            gObjectMapEntries[slot] = (ObjectEntry *) ((entry->size & 0x3F) + (u8 *) entry);
        }
        gObjectMapEntries[slot] = (ObjectEntry *) (gObjectMaps[slot] + 1);
        gSolidObjectCount = 0;
        gNextFinishPlace = 1;
        if (gObjectListsMade == 0) {
            objectsFlushFreed();
            checkpointsInit();
            kind10Init();
            cutsceneInit();
        }
        gObjectListsMade = 1;
    }
}

/* @implements 0x8000CBC0 us doorsClear
   WHAT IT DOES: empties the table of doors
   HOW: 16 of them
   WAITS: no
   entry: nothing; exit: gDoors */
void doorsClear(void) {
    s32 i;

    for (i = 0; i < DOORS; i++) { gDoors[i] = NULL; }
}

/* @implements 0x8000CBF0 us doorSet
   WHAT IT DOES: puts a door into its place in the table when it is free
   HOW: the first door there stays
   WAITS: no
   entry: the door, its number; exit: gDoors */
void doorSet(Object *door, s32 index) {
    Object **place;
    Object *there;

    place = &gDoors[index];
    there = *place;
    if (there == NULL) {
        *place = door;
        return;
    }
    if (there != door) {
        testPrint("Door numbering error %d!!\n", index);
    }
}

/* @implements 0x8000CC20 us doorAdd
   WHAT IT DOES: puts a door that has no number into the first free place
   HOW: looks through the table
   WAITS: no
   entry: the door; exit: its number, -1 when the table is full */
s32 doorAdd(Object *door) {
    s32 i;
    s32 index;

    index = -1;
    for (i = 0; i < DOORS; i++) {
        if (gDoors[i] == NULL) {
            index = i;
            i = DOORS;
        }
    }
    if (index != -1) {
        gDoors[index] = door;
    }
    return index;
}
