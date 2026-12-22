/* checkpoints.c: the checkpoints of a track. Each is a plane across the road with the way to the
 * next; between two of them a side road can have one of its own. They tell who has gone how far.
 */
#include "game.h"
#include "racepath.h"

#define BEHAVIOR_CHECKPOINT 13
#define MAX_CHECKPOINTS 60
#define BRANCH_ID 255
#define NO_CHECKPOINT -1
#define PATHS 4

/* A checkpoint as the level's map places it */
typedef struct CheckpointEntry {
    ObjectEntry base;           /* 0x00 */
    u8 cpe_8;                   /* 0x08 */
    u8 number;                  /* 0x09 */
    u8 cpe_A;                   /* 0x0A */
    s8 offsetX[PATHS];          /* 0x0B */
    s8 offsetY[PATHS];          /* 0x0F */
    s8 kind[PATHS];             /* 0x13 */
    u8 isBranch;                /* 0x17 */
    u8 cpe_18;                  /* 0x18 */
    u8 turnSign;                  /* 0x19 */
    s8 path;                    /* 0x1A  which of the level's courses it belongs to */
} CheckpointEntry;

extern s32 gObjectListsMade;
extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern Checkpoint *gCheckpoints;          /* the main road's in order, then the branches */
extern s32 gCheckpointCount;                  /* how many on the main road */
extern s32 gCheckpointTotal;            /* with the branches */
extern s16 gCheckpointPath;

f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);
void mtxFromTransform(MtxF mtx, Transform *trans);
void textureSet(Gfx **dlist, Texture *texture, u32 flags);
int printText(const char *format, ...);
void printSetPosition(s32 x, s32 y);
f32 sqrtf(f32 x);
void guMtxXFMF(MtxF mtx, f32 x, f32 y, f32 z, f32 *outX, f32 *outY, f32 *outZ);

Checkpoint *checkpointGet(s32 index, s32 branch);
void checkpointDebugDraw(s32 index, s32 branch, Gfx **dlist, void **mtx, Vertex **vertices);

/* @implements 0x80017E74 us checkpointSetPath
   WHAT IT DOES: says which of the level's courses the checkpoints are taken from
   HOW: checkpointsInit compares it with each one's own number
   WAITS: no
   entry: the course; exit: gCheckpointPath, gObjectListsMade */
void checkpointSetPath(s32 path) {
    gCheckpointPath = path;
    gObjectListsMade = 0;
}

/* @implements 0x80017E88 us checkpointGetPath
   WHAT IT DOES: which of the level's courses is in use (unreached)
   HOW: as checkpointSetPath stored it
   WAITS: no
   entry: nothing; exit: the course */
s16 checkpointGetPath(void) {
    return gCheckpointPath;
}

/* @draft 0x80017E98 us checkpointsInit
   WHAT IT DOES: makes the table of checkpoints from the objects of the level
   HOW: gathers those of the course in use, sorts them by number (a branch counts 255 more, so they
   all come last), joins each branch to the one it stands beside, then works out the plane of each
   and how far it is to the next
   WAITS: no
   entry: the object list; exit: the table and both counts */
void checkpointsInit(void) {
    s32 i;
    s32 j;
    s32 sorted;
    s32 hasDuplicate;
    s32 duplicate;
    s32 branches;
    s32 found;
    s32 id;
    s32 next;
    Object *obj;
    CheckpointEntry *entry;
    f32 dirX;
    f32 dirY;
    f32 dirZ;
    f32 dx;
    f32 dy;
    f32 dz;
    MtxF mtx;
    Transform trans;
    Checkpoint *node;

    branches = 0;
    gCheckpointCount = 0;
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_CHECKPOINT
            && gCheckpointCount < MAX_CHECKPOINTS) {
            entry = (CheckpointEntry *) obj->entry;
            if (gCheckpointPath == entry->path) {
                gCheckpoints[gCheckpointCount].obj = obj;
                id = entry->number;
                if (entry->isBranch) {
                    id += BRANCH_ID;
                    branches++;
                }
                gCheckpoints[gCheckpointCount].radius = id;
                gCheckpoints[gCheckpointCount].branch = NO_CHECKPOINT;
                gCheckpointCount++;
            }
        }
    }
    hasDuplicate = FALSE;
    do {
        sorted = TRUE;
        for (i = 0; i < gCheckpointCount - 1; i++) {
            if (gCheckpoints[i].radius == gCheckpoints[i + 1].radius) {
                hasDuplicate = TRUE;
                duplicate = gCheckpoints[i].radius;
            }
            if (gCheckpoints[i + 1].radius < gCheckpoints[i].radius) {
                id = gCheckpoints[i].radius;
                gCheckpoints[i].radius = gCheckpoints[i + 1].radius;
                obj = gCheckpoints[i].obj;
                gCheckpoints[i].obj = gCheckpoints[i + 1].obj;
                gCheckpoints[i + 1].radius = id;
                gCheckpoints[i + 1].obj = obj;
                sorted = FALSE;
            }
        }
    } while (!sorted);
    gCheckpointTotal = gCheckpointCount;
    gCheckpointCount -= branches;
    if (hasDuplicate) {
        printSetPosition(20, 220);
        printText("Error: Multiple checkpoint no: %d !!\n", duplicate);
    }
    for (i = gCheckpointCount; i < gCheckpointTotal; i++) {
        id = gCheckpoints[i].radius - BRANCH_ID;
        found = FALSE;
        for (j = 0; j < gCheckpointCount && !found; j++) {
            if (id == gCheckpoints[j].radius) {
                gCheckpoints[j].branch = i;
                gCheckpoints[i].branch = j;
                found = TRUE;
            }
        }
    }
    for (i = 0; i < gCheckpointTotal; i++) {
        node = &gCheckpoints[i];
        obj = node->obj;
        entry = (CheckpointEntry *) obj->entry;
        trans.yaw = obj->trans.yaw;
        trans.pitch = obj->trans.pitch;
        trans.roll = obj->trans.roll;
        trans.scale = 1.0f;
        trans.x = 0.0f;
        trans.y = 0.0f;
        trans.z = 0.0f;
        mtxFromTransform(mtx, &trans);
        guMtxXFMF(mtx, 0.0f, 0.0f, 1.0f, &dirX, &dirY, &dirZ);
        node->dirX = dirX;
        node->dirY = dirY;
        node->dirZ = dirZ;
        node->planeOffset = -(obj->trans.x * dirX + obj->trans.y * dirY + obj->trans.z * dirZ);
        node->x = obj->trans.x;
        node->y = obj->trans.y;
        node->z = obj->trans.z;
        node->scale = obj->trans.scale * 2;
        node->radius = obj->trans.scale * 128.0f;
        node->branchDistance = 0.0f;
        node->distance = 0.0f;
        if (i < gCheckpointCount) {
            next = i + 1;
            if (next == gCheckpointCount) {
                next = 0;
            }
            dx = obj->trans.x - gCheckpoints[next].obj->trans.x;
            dy = obj->trans.y - gCheckpoints[next].obj->trans.y;
            dz = obj->trans.z - gCheckpoints[next].obj->trans.z;
            node->distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (gCheckpoints[next].branch != NO_CHECKPOINT) {
                dx = obj->trans.x - gCheckpoints[gCheckpoints[next].branch].obj->trans.x;
                dy = obj->trans.y - gCheckpoints[gCheckpoints[next].branch].obj->trans.y;
                dz = obj->trans.z - gCheckpoints[gCheckpoints[next].branch].obj->trans.z;
                node->branchDistance = sqrtf(dx * dx + dy * dy + dz * dz);
            } else {
                node->branchDistance = node->distance;
            }
        } else {
            next = gCheckpoints[i].branch + 1;
            if (next == gCheckpointCount) {
                next = 0;
            }
            dx = obj->trans.x - gCheckpoints[next].obj->trans.x;
            dy = obj->trans.y - gCheckpoints[next].obj->trans.y;
            dz = obj->trans.z - gCheckpoints[next].obj->trans.z;
            node->distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (gCheckpoints[next].branch != NO_CHECKPOINT) {
                dx = obj->trans.x - gCheckpoints[gCheckpoints[next].branch].obj->trans.x;
                dy = obj->trans.y - gCheckpoints[gCheckpoints[next].branch].obj->trans.y;
                dz = obj->trans.z - gCheckpoints[gCheckpoints[next].branch].obj->trans.z;
                node->branchDistance = sqrtf(dx * dx + dy * dy + dz * dz);
            } else {
                node->branchDistance = node->distance;
            }
        }
        for (j = 0; j < PATHS; j++) {
            node->offsetX[j] = entry->offsetX[j];
            node->offsetY[j] = entry->offsetY[j];
            node->kind[j] = entry->kind[j];
        }
        node->turnSign = entry->turnSign;
    }
}

/* @draft 0x800185E4 us checkpointPassed
   WHAT IT DOES: says whether something went through its next checkpoint and how far it is along the
   way to the one after
   HOW: the way is the share of the distances to the planes behind and before it, taken along the line
   between the two. It passed when it is behind the plane now and was before it. Beside a branch the
   nearer one is taken as soon as it is in reach
   WAITS: no
   entry: the next checkpoint, the object, where it was, whether it is on the branch; exit: 0 when
   passed, -100 for a computer racer far off its way, else the way left in hundredths; the way left
   and whether it is on the branch
   bug: after a pass dy still holds the old place's distance from the plane, so the new way is wrong */
s32 checkpointPassed(s32 index, Object *obj, f32 oldX, f32 oldY, f32 oldZ, f32 *way, u8 *onBranch) {
    s32 percent;
    s32 tookBranch;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 ratio;
    f32 toNext;
    f32 nextDist;
    f32 fromLast;
    f32 lastDist;
    Checkpoint *next;
    Checkpoint *last;
    Checkpoint *node;
    Racer *racer;

    if (gCheckpointCount == 0) {
        return 1;
    }
    tookBranch = FALSE;
    next = &gCheckpoints[index];
    if (index != 0) {
        last = &gCheckpoints[index - 1];
    } else {
        last = &gCheckpoints[gCheckpointCount - 1];
    }
    if (*onBranch) {
        if (next->branch != NO_CHECKPOINT) {
            next = &gCheckpoints[next->branch];
        }
        if (last->branch != NO_CHECKPOINT) {
            last = &gCheckpoints[last->branch];
        }
    }
    if (*onBranch == 0 && last->branch == NO_CHECKPOINT && next->branch != NO_CHECKPOINT) {
        node = &gCheckpoints[next->branch];
        dx = node->x - obj->trans.x;
        dy = node->y - obj->trans.y;
        dz = node->z - obj->trans.z;
        if (sqrtf(dx * dx + dy * dy + dz * dz) < node->radius) {
            next = node;
            tookBranch = TRUE;
        }
    }
    dx = next->x - last->x;
    dy = next->y - last->y;
    dz = next->z - last->z;
    ratio = sqrtf(dx * dx + dy * dy + dz * dz);
    if (ratio > 0.0) {
        ratio = 1.0f / ratio;
        dx *= ratio;
        dy *= ratio;
        dz *= ratio;
    }
    nextDist = next->dirX * obj->trans.x + next->dirY * obj->trans.y + next->dirZ * obj->trans.z + next->planeOffset;
    toNext = next->dirX * dx + next->dirY * dy + next->dirZ * dz;
    toNext = -nextDist / toNext;
    lastDist = last->dirX * obj->trans.x + last->dirY * obj->trans.y + last->dirZ * obj->trans.z + last->planeOffset;
    fromLast = last->dirX * dx + last->dirY * dy + last->dirZ * dz;
    fromLast = lastDist / fromLast;
    ratio = toNext + fromLast;
    if (ratio != 0.0) {
        ratio = toNext / ratio;
    } else {
        ratio = 0.0f;
    }
    *way = ratio;
    if (obj->behaviorId == 1) {
        racer = obj->data.racer;
        if (racer->playerIndex == -1) {
            if (ratio < -0.3) {
                return -100;
            }
            if (ratio > 1.3) {
                return -100;
            }
        }
    }
    if (toNext <= 0.0f) {
        if (tookBranch) {
            *onBranch = TRUE;
        } else if (next->branch == NO_CHECKPOINT) {
            *onBranch = FALSE;
        }
        dy = next->dirX * oldX + next->dirY * oldY + next->dirZ * oldZ + next->planeOffset;
        if (dy > 0.0f) {
            if (obj->behaviorId == 1) {
                racer = obj->data.racer;
                if (next->turnSign != 0) {
                    racer->turnSign = next->turnSign;
                    racer->turnSignTime = 120;
                }
            }
            last = next;
            index++;
            if (index == gCheckpointCount) {
                index = 0;
            }
            next = &gCheckpoints[index];
            nextDist = next->dirX * obj->trans.x + next->dirY * obj->trans.y + next->dirZ * obj->trans.z
                       + next->planeOffset;
            toNext = next->dirX * dx + next->dirY * dy + next->dirZ * dz;
            toNext = -nextDist / toNext;
            lastDist = last->dirX * obj->trans.x + last->dirY * obj->trans.y + last->dirZ * obj->trans.z
                       + last->planeOffset;
            fromLast = last->dirX * dx + last->dirY * dy + last->dirZ * dz;
            fromLast = lastDist / fromLast;
            ratio = toNext + fromLast;
            if (ratio != 0.0) {
                ratio = toNext / ratio;
            } else {
                ratio = 0.0f;
            }
            *way = ratio;
        } else {
            *way = 0.0f;
        }
        return 0;
    }
    percent = ratio * 100.0f;
    if (percent == 0) {
        percent++;
    }
    return percent;
}

/* @draft 0x8001955C us checkpointCurve
   WHAT IT DOES: finds a point before an object on the smooth curve through the checkpoints
   HOW: takes four checkpoints from two before the given one, each moved sideways and up in its own
   scale, and goes 500 on from the curve's point in the curve's direction
   WAITS: no
   entry: the object, the next checkpoint, whether it is on the branch, how far sideways and up, the
   way left; exit: 0 when there are none, else 1 and the way from the object to the point */
s32 checkpointCurve(Object *obj, s32 index, u8 branch, s32 sideways, s32 up, f32 way, f32 *outX, f32 *outY,
                    f32 *outZ) {
    s32 i;
    s32 place;
    s32 count;
    f32 pointsX[4];
    f32 pointsY[4];
    f32 pointsZ[4];
    f32 x;
    f32 y;
    f32 z;
    f32 length;
    f32 slopeX;
    f32 slopeY;
    f32 slopeZ;
    f32 t;
    f32 across;
    f32 height;
    Checkpoint *node;

    count = gCheckpointCount;
    if (count == 0) {
        return 0;
    }
    place = index - 2;
    if (place < 0) {
        place += count;
    }
    across = sideways;
    height = up;
    for (i = 0; i < 4; i++) {
        node = checkpointGet(place, branch);
        pointsX[i] = node->x + node->scale * node->dirZ * across;
        pointsY[i] = node->y + node->scale * height;
        pointsZ[i] = node->z + node->scale * -node->dirX * across;
        place++;
        if (place == count) {
            place = 0;
        }
    }
    t = 1.0 - way;
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0) {
        t = 1.0f;
    }
    x = curveAtWithSlope(pointsX, 0, t, &slopeX);
    y = curveAtWithSlope(pointsY, 0, t, &slopeY);
    z = curveAtWithSlope(pointsZ, 0, t, &slopeZ);
    length = sqrtf(slopeX * slopeX + slopeY * slopeY + slopeZ * slopeZ);
    if (length != 0.0f) {
        t = 500.0 / length;
        slopeX *= t;
        slopeY *= t;
        slopeZ *= t;
    }
    *outX = x + slopeX - obj->trans.x;
    *outY = y + slopeY - obj->trans.y;
    *outZ = z + slopeZ - obj->trans.z;
    return 1;
}

/* @implements 0x8001B834 us racerDistanceTo
   WHAT IT DOES: how far one racer is before another, along the track
   HOW: adds the ways between the checkpoints the one behind has still to pass, and for both the part
   up to their next one
   WAITS: no
   entry: the two racers; exit: the distance, below 0 when the second one is behind */
f32 racerDistanceTo(Racer *racer, Racer *other) {
    s32 passed;
    s32 index;
    s32 swapped;
    f32 distance;
    Racer *temp;

    if (gCheckpointCount <= 0) {
        return 0.0f;
    }
    distance = 0.0f;
    swapped = FALSE;
    if (other->checkpointsPassed < racer->checkpointsPassed) {
        temp = racer;
        racer = other;
        other = temp;
        swapped = TRUE;
    }
    index = racer->nextCheckpoint;
    for (passed = racer->checkpointsPassed; passed < other->checkpointsPassed; passed++) {
        distance += gCheckpoints[index].distance;
        index++;
        if (index == gCheckpointCount) {
            index = 0;
        }
    }
    index = racer->nextCheckpoint - 1;
    if (index < 0) {
        index = gCheckpointCount - 1;
    }
    distance += gCheckpoints[index].distance * racer->wayLeft;
    index = other->nextCheckpoint - 1;
    if (index < 0) {
        index = gCheckpointCount - 1;
    }
    distance -= gCheckpoints[index].distance * other->wayLeft;
    if (swapped) {
        distance = -distance;
    }
    return distance;
}

/* @implements 0x8001B954 us racerDistanceLeftInLap
   WHAT IT DOES: how far a racer still has to the end of its lap (unreached)
   HOW: adds the ways from its next checkpoint on, and the part up to that one
   WAITS: no
   entry: the racer; exit: the distance */
f32 racerDistanceLeftInLap(Racer *racer) {
    s32 i;
    f32 distance;

    if (gCheckpointCount <= 0) {
        return 0.0f;
    }
    distance = 0.0f;
    for (i = racer->nextCheckpoint; i < gCheckpointCount; i++) {
        distance += gCheckpoints[i].distance;
    }
    i = racer->nextCheckpoint - 1;
    if (i < 0) {
        i = gCheckpointCount - 1;
    }
    distance += gCheckpoints[i].distance * racer->wayLeft;
    return distance;
}

/* @implements 0x8001BA00 us checkpointAt
   WHAT IT DOES: gives a checkpoint of the table
   HOW: does not test the number
   WAITS: no
   entry: its place; exit: the checkpoint */
Checkpoint *checkpointAt(s32 index) {
    return &gCheckpoints[index];
}

/* @implements 0x8001BA1C us checkpointGet
   WHAT IT DOES: gives a checkpoint, or the one beside it on the branch
   HOW: stays on the main road when there is no branch
   WAITS: no
   entry: its place, whether the branch is wanted; exit: the checkpoint */
Checkpoint *checkpointGet(s32 index, s32 branch) {
    Checkpoint *node;

    node = &gCheckpoints[index];
    if (branch && node->branch != NO_CHECKPOINT) {
        node = &gCheckpoints[node->branch];
    }
    return node;
}

/* @implements 0x8001BA64 us checkpointCount
   WHAT IT DOES: how many checkpoints the main road has
   HOW: as checkpointsInit counted them
   WAITS: no
   entry: nothing; exit: the number */
s32 checkpointCount(void) {
    return gCheckpointCount;
}

/* @implements 0x8001BB68 us checkpointsDebugDraw
   WHAT IT DOES: went through all checkpoints to draw them (unreached)
   HOW: sets the state without a texture, then calls checkpointDebugDraw for each, first the main road
   and then the branches; that function is empty
   WAITS: no
   entry: the display list, matrices and vertices; exit: the display list */
void checkpointsDebugDraw(Gfx **dlist, void **mtx, Vertex **vertices) {
    s32 i;

    textureSet(dlist, NULL, 2);
    if (gCheckpointCount > 3) {
        for (i = 0; i < gCheckpointCount; i++) {
            checkpointDebugDraw(i, 0, dlist, mtx, vertices);
        }
        for (i = 0; i < gCheckpointCount; i++) {
            checkpointDebugDraw(i, 1, dlist, mtx, vertices);
        }
    }
}

/* @implements 0x8001BC40 us checkpointDebugDraw
   WHAT IT DOES: nothing: what drew a checkpoint is gone
   HOW: empty
   WAITS: no
   entry: the checkpoint, whether the branch, display list, matrices, vertices; exit: nothing */
void checkpointDebugDraw(s32 index, s32 branch, Gfx **dlist, void **mtx, Vertex **vertices) {
}
