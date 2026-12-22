/* racerghost.c: the ghost of a time trial. A racer's place is written down every 30 of 60 a second;
 * two recordings of 360 places take turns, one for this race and one of the last; a third comes from
 * the cartridge.
 */
#include "game.h"
#include "racepath.h"

#define GHOST_NODES 360
#define GHOST_FRAMES 30
#define GHOST_STAFF 2
#define GHOST_FILE 49
#define TV_PAL 0

/* One place of a recording: 12 bytes */
typedef struct GhostNode {
    s16 x;                      /* 0x00 */
    s16 y;                      /* 0x02 */
    s16 z;                      /* 0x04 */
    s16 roll;                   /* 0x06 */
    s16 pitch;                  /* 0x08 */
    s16 yaw;                    /* 0x0A */
} GhostNode;

/* A recording as the cartridge holds it, its places after this */
typedef struct GhostHeader {
    s32 gho_0;                  /* 0x00 */
    s16 time;                   /* 0x04 */
    s16 nodeCount;              /* 0x06 */
} GhostHeader;

extern s32 osTvType;                  /* the television's kind, 0: PAL */
extern GhostNode *gGhostNodes[3];
extern s8 gGhostRecording;              /* which of the first two is written */
extern s8 gGhostNextRecording;
extern s16 gGhostFrames;                /* frames until the next place */
extern s16 gGhostNodeCounts[3];
extern s16 gGhostFull[2];
extern s16 gGhostLevel;                 /* the level of the last recording, -1: none */

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
s32 pakLoadGhost(s32 pad, s16 level, s16 vehicle, s16 *character, s16 *time, s16 *count, GhostNode *nodes);
s32 pakSaveGhost(s32 pad, s16 level, s16 vehicle, s16 character, s16 time, s16 count, GhostNode *nodes);
void romLoadPart(s32 file, void *to, s32 offset, s32 size);
s32 courseGhostIsBeaten(void);
f32 curveAt(f32 *points, s32 index, f32 t);
s32 blockAt(f32 x, f32 y, f32 z);
s32 levelGetId(void);
s32 gameIsAfterRace(void);
f32 mathCosf(s16 angle);

/* @implements 0x800598D0 us ghostRecordInit
   WHAT IT DOES: makes room for the two recordings
   HOW: in one piece of memory
   WAITS: no
   entry: nothing; exit: all of the ghost's variables empty */
void ghostRecordInit(void) {
    gGhostNodes[0] = memAllocSafe(2 * GHOST_NODES * sizeof(GhostNode), 0xFF0000FF);
    gGhostNodes[1] = gGhostNodes[0] + GHOST_NODES;
    gGhostNodes[GHOST_STAFF] = NULL;
    gGhostNodeCounts[0] = 0;
    gGhostNodeCounts[1] = 0;
    gGhostNodeCounts[GHOST_STAFF] = 0;
    gGhostFull[0] = 0;
    gGhostFull[1] = 0;
    gGhostNextRecording = 0;
    gGhostLevel = -1;
}

/* @implements 0x80059944 us ghostStart
   WHAT IT DOES: starts a recording at the start of a level
   HOW: empties the one whose turn it is
   WAITS: no
   entry: the next recording's number; exit: the recording */
void ghostStart(void) {
    gGhostRecording = gGhostNextRecording;
    gGhostNodeCounts[gGhostRecording] = 0;
    gGhostFull[gGhostRecording] = 0;
    gGhostFrames = 0;
}

/* @implements 0x80059984 us ghostKeep
   WHAT IT DOES: keeps the recording just made as the ghost to race against
   HOW: the next one goes over the other
   WAITS: no
   entry: the level; exit: the next recording's number */
void ghostKeep(s32 level) {
    gGhostNextRecording = (gGhostRecording + 1) & 1;
    gGhostLevel = level;
}

/* @implements 0x800599A8 us ghostLevel
   WHAT IT DOES: the level the kept ghost belongs to
   HOW: from its variable
   WAITS: no
   entry: nothing; exit: the level, -1: none */
s16 ghostLevel(void) {
    return gGhostLevel;
}

/* @implements 0x800599B8 us ghostLoadPak
   WHAT IT DOES: reads a ghost from a controller pak
   HOW: over the recording not in use; without a place for the character it only looks for one
   WAITS: for the pak
   entry: the pad, level, vehicle; exit: the character, the time; 0 when it was there */
s32 ghostLoadPak(s32 pad, s32 level, s16 vehicle, s16 *character, s16 *time) {
    s32 result;
    s32 recording;
    s16 count;

    recording = (gGhostRecording + 1) & 1;
    result = pakLoadGhost(pad, level, vehicle, character, time, &count, gGhostNodes[recording]);
    if (character != NULL) {
        if (result == 0) {
            gGhostNodeCounts[recording] = count;
            gGhostLevel = level;
        } else {
            gGhostLevel = -1;
        }
    }
    return result;
}

/* @implements 0x80059A68 us ghostLoadStaff
   WHAT IT DOES: reads a ghost from the cartridge
   HOW: the whole of it first, then its places into memory of their own
   WAITS: for the cartridge
   entry: where in the file, its size; exit: its time; 0 when it is there, 1 when memory is short */
s32 ghostLoadStaff(s32 offset, s32 size, s16 *time) {
    GhostHeader *header;

    header = memAllocSafe(size, 0xFF0000FF);
    if (header != NULL) {
        romLoadPart(GHOST_FILE, header, offset, size);
        if (gGhostNodes[GHOST_STAFF] != NULL) {
            memFree(gGhostNodes[GHOST_STAFF]);
        }
        gGhostNodes[GHOST_STAFF] = memAllocSafe(size - sizeof(GhostHeader), 0xFFFFFFFF);
        if (gGhostNodes[GHOST_STAFF] != NULL) {
            *time = header->time;
            gGhostNodeCounts[GHOST_STAFF] = header->nodeCount;
            bcopy(header + 1, gGhostNodes[GHOST_STAFF], size - sizeof(GhostHeader));
            memFree(header);
            return 0;
        }
        memFree(header);
    }
    return 1;
}

/* @implements 0x80059B4C us ghostFreeStaff
   WHAT IT DOES: gives back the memory of the ghost from the cartridge
   HOW: if there is one
   WAITS: no
   entry: nothing; exit: nothing */
void ghostFreeStaff(void) {
    if (gGhostNodes[GHOST_STAFF] != NULL) {
        memFree(gGhostNodes[GHOST_STAFF]);
    }
    gGhostNodes[GHOST_STAFF] = NULL;
}

/* @implements 0x80059B7C us ghostSavePak
   WHAT IT DOES: writes the recording just made to a controller pak
   HOW: with its count of places
   WAITS: for the pak
   entry: the pad, level, vehicle, character, time; exit: how it went */
s32 ghostSavePak(s32 pad, s32 level, s16 vehicle, s16 character, s16 time) {
    return pakSaveGhost(pad, level, vehicle, character, time, gGhostNodeCounts[gGhostRecording],
                         gGhostNodes[gGhostRecording]);
}

/* @implements 0x80059BF0 us ghostRecord
   WHAT IT DOES: writes down where the player's racer is
   HOW: every 30 frames; a racer that lies over is put higher so that its ghost does not sink in
   WAITS: no
   entry: the racer, frames; exit: the recording; a full one is marked unless the game is paused */
void ghostRecord(Object *obj, s32 updateRate) {
    GhostNode *node;
    Racer *racer;
    f32 height;
    f32 tilt;

    racer = obj->data.racer;
    tilt = mathCosf(racer->drawRoll);
    height = mathCosf(racer->drawPitch - racer->drawPitchWanted) * tilt;
    if (height < 0.0f) {
        height = height * 0.5;
    }
    height = 17.0f - height * 17.0f;
    gGhostFrames -= updateRate;
    if (gGhostFrames > 0) {
        return;
    }
    while (gGhostFrames <= 0) {
        gGhostFrames += GHOST_FRAMES;
        if (gGhostNodeCounts[gGhostRecording] >= GHOST_NODES) {
            if (gameIsAfterRace() == 0) {
                gGhostFull[gGhostRecording] = 1;
            }
            return;
        }
        node = &gGhostNodes[gGhostRecording][gGhostNodeCounts[gGhostRecording]];
        node->x = obj->trans.x;
        node->y = obj->trans.y + height;
        node->z = obj->trans.z;
        node->yaw = obj->trans.yaw + racer->drawYaw;
        node->pitch = obj->trans.pitch + racer->drawPitch;
        node->roll = obj->trans.roll + racer->drawRoll;
        gGhostNodeCounts[gGhostRecording]++;
    }
}

/* @implements 0x80059E20 us ghostIsFull
   WHAT IT DOES: says whether the race was too long for the recording
   HOW: by the mark ghostRecord sets
   WAITS: no
   entry: nothing; exit: 1 when it was */
s16 ghostIsFull(void) {
    return gGhostFull[gGhostRecording];
}

/* @implements 0x80059E40 us ghostPlay
   WHAT IT DOES: puts a ghost where it was at this time of the race
   HOW: a curve through four places, one kept going straight on past the ends; the angles go in a
   line; it fades out over its last places
   WAITS: no
   entry: the ghost's object with its time; exit: its place; 0 when there is none or it has ended */
s32 ghostPlay(Object *obj) {
    f32 t;
    f32 x[4];
    f32 y[4];
    f32 z[4];
    s32 first;
    s32 recording;
    s32 i;
    s32 index;
    s32 angle;
    s32 count;
    GhostNode *node;
    GhostNode *next;
    Racer *racer;

    recording = (gGhostRecording + 1) & 1;
    if (courseGhostIsBeaten() != 0) {
        recording = GHOST_STAFF;
    }
    t = (f32) obj->prop0.i / 30.0f;
    if (osTvType == TV_PAL && recording == GHOST_STAFF) {
        t = ((f32) obj->prop0.i * 1.2) / 30.0;
    }
    first = t;
    count = gGhostNodeCounts[recording];
    if (first >= count - 2) {
        return 0;
    }
    if (recording != GHOST_STAFF && levelGetId() != gGhostLevel) {
        return 0;
    }
    index = first - 1;
    for (i = 0; i < 4; i++) {
        node = &gGhostNodes[recording][index];
        if (index == -1) {
            node++;
            x[i] = node->x + node->x - (node + 1)->x;
            y[i] = node->y + node->y - (node + 1)->y;
            z[i] = node->z + node->z - (node + 1)->z;
        } else if (index >= count) {
            x[i] = node->x + node->x - (node - 1)->x;
            y[i] = node->y + node->y - (node - 1)->y;
            z[i] = node->z + node->z - (node - 1)->z;
        } else {
            x[i] = node->x;
            y[i] = node->y;
            z[i] = node->z;
        }
        index++;
    }
    node = &gGhostNodes[recording][first];
    t -= first;
    next = node + 1;
    obj->trans.x = curveAt(x, 0, t);
    obj->trans.y = curveAt(y, 0, t);
    obj->trans.z = curveAt(z, 0, t);
    angle = next->yaw - (u16) node->yaw;
    WRAP_ANGLE(angle)
    obj->trans.yaw = node->yaw + (s16) (angle * t);
    angle = next->pitch - (u16) node->pitch;
    WRAP_ANGLE(angle)
    obj->trans.pitch = node->pitch + (s16) (angle * t);
    angle = next->roll - (u16) node->roll;
    WRAP_ANGLE(angle)
    obj->trans.roll = node->roll + (s16) (angle * t);
    obj->particleFlags = 0;
    obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    index = first + 3;
    if (count == index) {
        racer = obj->data.racer;
        if (t >= 0.8) {
            racer->opacity = 0;
        } else {
            racer->opacity = (0.8 - t) * 96.0;
        }
    }
    return 1;
}
