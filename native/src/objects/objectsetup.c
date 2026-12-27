/* objectsetup.c: the memory the objects need, the kinds' headers, and the making of all objects of a
 * level's map.
 */
#include "objectparts.h"
#include "objectmap.h"
#include "testprint.h"

#define HEADERS_COLOUR 0xFFFFFFFF
#define DOORS 16
#define NOT_TOUCHED 255
/* room behind a map's entries for those mapAddEntry puts there */
#define MAP_ROOM 0x3000

extern s8 gRaceIsScene;
extern s8 gRacersSwapDue;
extern s8 gSharedSecondView;
extern s8 gActorSignalSlot;
extern s8 gActorSignals[2];
extern s8 gActorsRestart;
extern s8 gActorCameraCount;
extern s8 gVehicleChangeDelay;
extern s8 gActorsHold;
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
extern s32 *gObjectHeaderUses;          /* how many objects have each header */
extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern s32 gObjectParticleCount;
extern Object **gSolidObjects;
extern s32 gSolidObjectCount;
extern Object **gActorKeys;
extern s16 gActorKeyCount;
extern s16 gCutscene;
extern s16 gObjectListSplit;
extern s8 gCutsceneChanged;
extern ObjectEntry *gObjectMapEntries[2];
extern s32 gObjectMapSizes[2];
extern ObjectMap *gObjectMaps[2];
extern s32 gCurrentObjectMap;
extern Object **gObjectsToFree;
extern s32 gObjectsToFreeCount;
extern Checkpoint *gCheckpoints;
extern s32 gCheckpointCount;
extern s32 gCheckpointTotal;
extern Object **gKind10Objects;
extern Object **gRacers;
extern Object **gRacersByPlace;
extern Object **gRacersByIndex;
extern s32 gRacerCount;
extern s8 gTimeTrialChosen;
extern s8 gTimeTrial;
extern s8 gChallenge;
extern s8 gChallengeDelay;
extern Object **gNodes;
extern s32 gNodesTouched[2];
extern struct MusicGate *gMusicGate;

/* @implements 0x8000BF8C us objectsInit
   WHAT IT DOES: gets the memory of all object lists and the table of object kinds
   HOW: the last object number is the last one that has a kind but 0
   WAITS: no
   entry: nothing; exit: the lists, empty */
void objectsInit(void) {
    const ObjectKinds *kinds;

    shadingSetLevel(0.67f, 0.33f, 0, -0x2000, 0);
    gObjectsToFree = memAllocSafe(OBJECT_LIST_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gSolidObjects = memAllocSafe(SOLID_OBJECTS * sizeof(Object *), COLOUR_OBJECTS);
    gActorKeys = memAllocSafe(ACTOR_KEYS * sizeof(Object *), COLOUR_OBJECTS);
    gCheckpoints = memAllocSafe(CHECKPOINTS * sizeof(Checkpoint), COLOUR_OBJECTS);
    gKind10Objects = memAllocSafe(KIND_10_OBJECTS * sizeof(Object *), COLOUR_OBJECTS);
    gRacers = memAllocSafe(RACERS_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gRacersByIndex = memAllocSafe(RACERS_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gRacersByPlace = memAllocSafe(RACERS_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gNodes = memAllocSafe(NODES_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gCountdowns = memAllocSafe(COUNTDOWNS * sizeof(s8), COLOUR_OBJECTS);
    gModelContacts = memAllocSafe(MODEL_CONTACTS * sizeof(ModelContact), COLOUR_OBJECTS);
    kinds = packFile(PACK_OBJECT_KINDS, 0);
    gObjectIdToKind = kinds->kinds;
    gLastObjectId = kinds->count - 1;
    while (gObjectIdToKind[gLastObjectId] == 0) {
        gLastObjectId--;
    }
    gObjectKindCount = packCount(PACK_OBJECT_HEADER);
    gObjectHeaders = memAllocSafe(gObjectKindCount * sizeof(ObjectHeader *), HEADERS_COLOUR);
    gObjectHeaderUses = memAllocSafe(gObjectKindCount * sizeof(s32), HEADERS_COLOUR);
    gObjects = memAllocSafe(OBJECT_LIST_ROOM * sizeof(Object *), COLOUR_OBJECTS);
    gRaceWon = 0;
    gTimeTrialChosen = 0;
    gTimeTrial = 0;
    gLastTicks = gTickRate;
    objectsReset();
}

/* @implements 0x8000C460 us objectsReset
   WHAT IT DOES: empties every list and clears the state of the race
   HOW: one variable after the other
   WAITS: no
   entry: nothing; exit: the variables */
void objectsReset(void) {
    s32 i;

    gActorsRestart = 1;
    gObjectsToFreeCount = 0;
    gSolidObjectCount = 0;
    gCheckpointCount = 0;
    gCheckpointTotal = 0;
    gRacerCount = 0;
    gActorKeyCount = 0;
    gActorSignalSlot = 0;
    gActorSignals[0] = 0;
    gActorSignals[1] = 0;
    for (i = 0; i < NODES_ROOM; i++) {
        gNodes[i] = NULL;
    }
    for (i = 0; i < COUNTDOWNS; i++) {
        gCountdowns[i] = 0;
    }
    for (i = 0; i < MODEL_CONTACTS; i++) {
        gModelContacts[i].time = 0;
    }
    gNodesTouched[0] = NOT_TOUCHED;
    gNodesTouched[1] = NOT_TOUCHED;
    gObjectCount = 0;
    gFirstTickedObject = 0;
    gObjectParticleCount = 0;
    gActorListId = 0;
    gCutscene = 0;
    gCutsceneChanged = 1;
    gObjectListSplit = 0;
    gVehicleChangeDelay = 0;
    gChallenge = 0;
    gChallengeDelay = 0;
    gMusicGate = NULL;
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
   WHAT IT DOES: an object kind's header, a copy made when nobody has it yet
   HOW: counts its users. Play writes to it: which models it has, how many were made of it
   WAITS: no
   entry: the kind; exit: the header or NULL */
ObjectHeader *objectHeaderLoad(s32 kind) {
    ObjectHeader *header;

    if (gObjectHeaderUses[kind] != 0) {
        gObjectHeaderUses[kind]++;
        return gObjectHeaders[kind];
    }
    header = packCopy(PACK_OBJECT_HEADER, kind, COLOUR_OBJECTS, 0, NULL);
    if (header == NULL) {
        testPrint("Objects out of ram(1) !!\n");
        return NULL;
    }
    gObjectHeaders[kind] = header;
    gObjectHeaderUses[kind] = 1;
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

/* @implements 0x8000C8F8 us objectMapLoad
   WHAT IT DOES: takes one of a level's object maps and makes its objects
   HOW: a copy, for the objects keep their entries. An empty map makes nothing
   WAITS: no
   entry: the map's number, which of the two; exit: the objects, the map's entries */
void objectMapLoad(s32 mapId, s32 slot) {
    s32 bosses;
    GameState *state;
    ObjectMap *map;
    ObjectEntry *entry;
    u8 *end;

    state = gameStateGet();
    bosses = state->bosses;
    bosses |= 0x820;
    gSilverCoinsOut = !(state->courseFlags[state->level] & 4) && ((1 << (state->world & 31)) & bosses);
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
    if (mapId >= packCount(PACK_OBJECT_MAP)) {
        mapId = 0;
    }
    if (selectIsAdventure() && ((const ObjectMap *) packFile(PACK_OBJECT_MAP, mapId))->adventure != 0) {
        mapId = ((const ObjectMap *) packFile(PACK_OBJECT_MAP, mapId))->adventure;
    }
    map = packCopy(PACK_OBJECT_MAP, mapId, COLOUR_OBJECTS, MAP_ROOM, NULL);
    gObjectMaps[slot] = map;
    gObjectMapEntries[slot] = map->entries;
    gObjectMapSizes[slot] = map->size;
    if (map->size == 0) {
        return;
    }
    gCurrentObjectMap = slot;
    end = (u8 *) map->entries + map->size;
    for (entry = map->entries; (u8 *) entry < end; entry = mapEntryNext(entry)) {
        objectSpawn(entry, SPAWN_LISTED);
    }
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
