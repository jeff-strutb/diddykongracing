/* racerpath.c: where a racer is on the way from checkpoint to checkpoint, and the race clock's parts.
 */
#include "game.h"
#include "racepath.h"
#include "testprint.h"

#define PATH_POINTS 5

extern s32 gVideoRefreshRate;                  /* pictures a second: 50 or 60 */

Checkpoint *checkpointAt(s32 index);
Checkpoint *checkpointGet(s32 index, s32 otherWay);
s32 checkpointCount(void);
f32 curveAt(f32 *points, s32 index, f32 t);
f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);
s32 levelGetId(void);
s32 mathAtan2f(f32 x, f32 z);
f32 sqrtf(f32 x);

/* @implements 0x80059080 us racerPathPoint
   WHAT IT DOES: the point of the track's middle line beside a racer
   HOW: a curve through five checkpoints from two before the racer's next one
   WAITS: no
   entry: the racer (its object unused); exit: x, y and z; nothing in a level without checkpoints */
void racerPathPoint(Object *obj, Racer *racer, f32 *outX, f32 *outY, f32 *outZ) {
    Checkpoint *point;
    s32 count;
    s32 i;
    f32 t;
    f32 x[PATH_POINTS];
    f32 y[PATH_POINTS];
    f32 z[PATH_POINTS];
    s32 index;
    s32 segment;

    count = checkpointCount();
    if (count != 0) {
        t = 1.0 - racer->wayLeft;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (racer->nextCheckpoint >= count) {
            /* a test that left no code */
        }
        index = racer->nextCheckpoint - 2;
        if (index < 0) {
            index += count;
        }
        for (i = 0; i < PATH_POINTS; i++) {
            point = checkpointGet(index, racer->onBranch);
            x[i] = point->x;
            y[i] = point->y;
            z[i] = point->z;
            index++;
            if (index == count) {
                index = 0;
            }
        }
        segment = 0;
        if (t >= 1.0) {
            segment = 1;
            t = t - 1.0;
        }
        *outX = curveAt(x, segment, t);
        *outY = curveAt(y, segment, t);
        *outZ = curveAt(z, segment, t);
    }
}

/* @implements 0x80059208 us racerFollowPath
   WHAT IT DOES: finds how far a racer is to the side of and above the track's middle line
   HOW: a curve through five checkpoints, each moved by the racer's own offset; the distance to it is
   added to the offset; a racer that went back past a checkpoint gets it as its next one again
   WAITS: no
   entry: the racer, frames; exit: its offsets, its checkpoint and lap, how long it drives the wrong way */
void racerFollowPath(Object *obj, Racer *racer, s32 updateRate) {
    s32 index;
    s32 i;                      /* a checkpoint, a counter, then the angle to the path */
    s32 count;
    Checkpoint *point;
    f32 x[PATH_POINTS];
    f32 y[PATH_POINTS];
    f32 z[PATH_POINTS];
    f32 pathX[2];
    f32 pathY[2];
    f32 pathZ[2];
    f32 t;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 toLine;
    f32 scale;
    f32 nextScale;
    f32 lastScale;
    f32 length;

    count = checkpointCount();
    if (count == 0) {
        return;
    }
    if (levelGetId() == 0 && racer->nextCheckpoint >= count) {
        racer->lap = 0;
        racer->nextCheckpoint = 0;
        racer->checkpointsPassed = 0;
    }
    t = 1.0 - racer->wayLeft;
    if (t < -0.2) {
        racer->nextCheckpoint--;
        if (racer->nextCheckpoint < 0) {
            racer->nextCheckpoint += count;
            if (racer->lap > 0) {
                racer->lap--;
            }
        }
        if (racer->checkpointsPassed > -32000) {
            racer->checkpointsPassed--;
        }
        if (racer->onBranch != 0) {
            if (checkpointAt(racer->nextCheckpoint)->branch == -1) {
                racer->onBranch = 0;
            }
            i = racer->nextCheckpoint - 1;
            if (i < 0) {
                i += count;
            }
            if (checkpointAt(i)->branch == -1) {
                racer->onBranch = 0;
            }
        }
        return;
    }
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (racer->nextCheckpoint >= count) {
        testPrint("Chk ovflow!!\n");
    }
    nextScale = checkpointGet(racer->nextCheckpoint, racer->onBranch)->scale;
    index = racer->nextCheckpoint - 1;
    if (index < 0) {
        index = count - 1;
    }
    lastScale = checkpointAt(index)->scale;
    scale = (nextScale - lastScale) * t + lastScale;
    index = racer->nextCheckpoint - 2;
    if (index < 0) {
        index += count;
    }
    for (i = 0; i < PATH_POINTS; i++) {
        point = checkpointGet(index, racer->onBranch);
        x[i] = point->x + point->scale * point->dirZ * racer->pathSide;
        y[i] = point->y + point->scale * racer->pathHeight;
        z[i] = point->z + point->scale * -point->dirX * racer->pathSide;
        index++;
        if (index == count) {
            index = 0;
        }
    }
    index = 0;
    if (t >= 1.0) {
        index = 1;
        t = t - 1.0;
    }
    pathX[0] = curveAtWithSlope(x, index, t, &dx);
    pathY[0] = curveAtWithSlope(y, index, t, &dy);
    pathZ[0] = curveAtWithSlope(z, index, t, &dz);
    length = sqrtf(dx * dx + dz * dz);
    if (length != 0.0f) {
        length = 1.0f / length;
        dx = dx * length;
        dz = dz * length;
    }
    i = mathAtan2f(dx, dz) - (racer->heading & 0xFFFF) - 0x8000;
    WRAP_ANGLE(i)
    if (i > 0x4000 || i < -0x4000) {
        if (racer->wrongWayTime < 200 && racer->forwardSpeed <= -1.0) {
            racer->wrongWayTime += updateRate;
        }
    } else {
        racer->wrongWayTime = 0;
    }
    dy = dx;
    dx = dz;
    dz = -dy;
    toLine = -(dx * pathX[0] + pathZ[0] * dz);
    dx = -((obj->trans.x * dx + dz * obj->trans.z + toLine) / scale);
    if (dx > 5.0f) {
        dx = 5.0f;
    }
    if (dx < -5.0f) {
        dx = -5.0f;
    }
    racer->pathSide += (s32) dx;
    dy = (obj->trans.y - pathY[0]) / scale;
    if (dy > 100.0f) {
        dy = 100.0f;
    }
    if (dy < -100.0f) {
        dy = -100.0f;
    }
    racer->pathHeight += (s32) dy;
}

/* @implements 0x80059790 us raceTimeSplit
   WHAT IT DOES: splits a time in frames into minutes, seconds and hundredths
   HOW: at 60 a second; a time counted at 50 is made longer first
   WAITS: no
   entry: the time; exit: its three parts */
void raceTimeSplit(s32 time, s32 *minutes, s32 *seconds, s32 *hundredths) {
    if (gVideoRefreshRate == 50) {
        time = (f32) time * 1.2;
    }
    *minutes = time / 3600;
    *seconds = (time - *minutes * 3600) / 60;
    *hundredths = ((time - *minutes * 3600 - *seconds * 60) * 100) / 60;
}
