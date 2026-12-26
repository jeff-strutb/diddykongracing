/* areaSearch.cpp: which blocks of a course lie near a line or a ball, seen from above. The tree that is walked is described
   in areaTree.cpp. */
#include "ds.h"
#include "nitro.h"
#include "trackfile.h"

extern "C" {

typedef struct { TrackBlock *block; s32 number; } AreaHit;
typedef struct { s32 max, count; AreaHit hit[1]; } AreaHits;
typedef struct { TrackFile *file; } AreaTree;

/* something that moves from one place to another */
typedef struct { Vec point[2]; u8 pad18[0xC]; fx32 radius; } AreaPath;

void areaHitsAdd(AreaHits *hits, TrackBlock *block, s32 number);
void vecFill(Vec *v, fx32 all);
BOOL areaTouches(TrackBlock *block, fx32 x1, fx32 x2, fx32 z1, fx32 z2);
TrackBlock *trackFileGetBlock(TrackFile *file, s32 number);
void pointsGetBox(Vec *points, s32 count, Vec *box);

void areaTreeFindNearLineIn(s16 *p, AreaTree *self, Vec *a, Vec *b, fx32 radius, AreaHits *hits);
void areaTreeFindNearIn(s16 *p, AreaTree *self, Vec *at, fx32 radius, AreaHits *hits);

/* @implements main:020069F0 ds areaPathGetWideBox
   the box round the path with its radius: lowest and highest corner */
void areaPathGetWideBox(AreaPath *self, Vec *box) {
    Vec point[2];
    Vec wide;
    point[0] = self->point[0];
    point[1] = self->point[1];
    pointsGetBox(point, 2, box);
    vecFill(&wide, self->radius);
    VEC_Subtract(&box[0], &wide, &box[0]);
    VEC_Add(&box[1], &wide, &box[1]);
}

/* @implements main:02006A3C ds areaPathGetBox */
void areaPathGetBox(AreaPath *self, Vec *box) {
    Vec point[2];
    point[0] = self->point[0];
    point[1] = self->point[1];
    pointsGetBox(point, 2, box);
}

#pragma thumb off

/* @implements main:02006A68 ds areaTreeFindNearLine
   the blocks that come within the radius of the rectangle over a line; returns how many */
s32 areaTreeFindNearLine(AreaTree *self, Vec *a, Vec *b, fx32 radius, AreaHits *hits) {
    s16 *p = (s16 *) ((u8 *) self->file + self->file->tree);
    hits->count = 0;
    areaTreeFindNearLineIn(p, self, a, b, radius, hits);
    return hits->count;
}

/* @implements main:02006AB4 ds areaTreeFindNearLineIn
   the side on which the line begins is searched first */
void areaTreeFindNearLineIn(s16 *p, AreaTree *self, Vec *a, Vec *b, fx32 radius, AreaHits *hits) {
    s16 axis, count, skip;
    fx32 line, low, high;
    fx32 left;
    fx32 right;
    fx32 back;
    fx32 front;
    for (;;) {
        axis = *p++;
        if (axis < 0)
            break;
        high = ((fx32 *) a)[axis] > ((fx32 *) b)[axis] ? ((fx32 *) a)[axis] : ((fx32 *) b)[axis];
        low = ((fx32 *) a)[axis] < ((fx32 *) b)[axis] ? ((fx32 *) a)[axis] : ((fx32 *) b)[axis];
        line = *p++ << 16;
        line |= *(u16 *) p++;
        skip = *p++;
        if (line > high + radius)
            continue;
        if (line <= low - radius) {
            p += skip;
            continue;
        }
        if (low == ((fx32 *) a)[axis]) {
            areaTreeFindNearLineIn(p, self, a, b, radius, hits);
            areaTreeFindNearLineIn(p + skip, self, a, b, radius, hits);
        } else {
            p += skip;
            areaTreeFindNearLineIn(p, self, a, b, radius, hits);
            areaTreeFindNearLineIn(p - skip, self, a, b, radius, hits);
        }
        return;
    }
    count = -axis;
    left = (a->x < b->x ? a->x : b->x) - radius;
    right = a->x > b->x ? a->x : b->x;
    back = (a->z < b->z ? a->z : b->z) - radius;
    front = radius + (a->z > b->z ? a->z : b->z);
    for (s32 i = 0; i < count; i++) {
        s32 number = *p++;
        TrackBlock *block = trackFileGetBlock(self->file, number);
        if (areaTouches(block, left, radius + right, back, front))
            areaHitsAdd(hits, block, number);
    }
}

/* @implements main:02006C8C ds areaTreeFindNear
   the blocks that come within the radius of a point; returns how many */
s32 areaTreeFindNear(AreaTree *self, Vec *at, fx32 radius, AreaHits *hits) {
    s16 *p = (s16 *) ((u8 *) self->file + self->file->tree);
    hits->count = 0;
    areaTreeFindNearIn(p, self, at, radius, hits);
    return hits->count;
}

/* @implements main:02006CD4 ds areaTreeFindNearIn */
void areaTreeFindNearIn(s16 *p, AreaTree *self, Vec *at, fx32 radius, AreaHits *hits) {
    s16 axis, count, skip;
    fx32 line;
    fx32 x;
    fx32 left;
    fx32 back;
    fx32 front;
    for (;;) {
        axis = *p++;
        if (axis < 0)
            break;
        line = *p++ << 16;
        line |= *(u16 *) p++;
        skip = *p++;
        if (line - ((fx32 *) at)[axis] > radius)
            continue;
        if (((fx32 *) at)[axis] - line >= radius) {
            p += skip;
            continue;
        }
        areaTreeFindNearIn(p, self, at, radius, hits);
        areaTreeFindNearIn(p + skip, self, at, radius, hits);
        return;
    }
    count = -axis;
    x = at->x;
    left = x - radius;
    back = at->z - radius;
    front = at->z + radius;
    for (s32 i = 0; i < count; i++) {
        s32 number = *p++;
        TrackBlock *block = trackFileGetBlock(self->file, number);
        if (areaTouches(block, left, x + radius, back, front))
            areaHitsAdd(hits, block, number);
    }
}

#pragma thumb on

}
