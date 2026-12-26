/* areaTree.cpp: which areas of a course lie at a place, seen from above.
   A course is cut into boxes, and a tree of dividing lines finds the boxes near a point or inside a rectangle quickly.
   The tree is a run of half words. A knot is: axis (0 x, else z), the line's place in two halves, and the length
   of its first branch, which follows at once; the second branch lies behind it. A leaf is minus the number of its areas and
   then their numbers. */
#include "ds.h"

extern "C" {
#include "nitro.h"

typedef struct { u8 pad00[0x3C]; Vec min; Vec size; } Area;     /* min 3C, size 48 */

typedef struct { u8 pad00[0x20]; s32 tree; } AreaFile;

typedef struct { AreaFile *file; } AreaTree;

typedef struct { Area *area; s32 number; } AreaHit;
typedef struct { s32 max, count; AreaHit hit[1]; } AreaHits;    /* max of them have room */

extern Area *trackFileGetBlock(AreaFile *file, s32 number);
extern void areaHitsAdd(AreaHits *hits, Area *area, s32 number);

#pragma thumb off

s32 areaTreeFindPoint(AreaTree *self, fx32 x, fx32 z, AreaHits *hits);
void areaTreeFindIn(s16 *p, AreaTree *self, Vec *a, Vec *b, AreaHits *hits);

/* @implements itcm:01FF9E18 ds areaTouches
   does the area share a place with the rectangle from x1, z1 to x2, z2? */
BOOL areaTouches(Area *self, fx32 x1, fx32 x2, fx32 z1, fx32 z2) {
    if (x2 >= self->min.x && x1 <= self->min.x + self->size.x) {
        if (z2 >= self->min.z && z1 <= self->min.z + self->size.z)
            return TRUE;
    }
    return FALSE;
}

/* @implements itcm:01FF9E60 ds areaCorners
   which corners of the rectangle lie in the area: 1 is x1 z1, 2 is x1 z2, 4 is x2 z1, 8 is x2 z2 */
s32 areaCorners(Area *self, fx32 x1, fx32 x2, fx32 z1, fx32 z2) {
    fx32 left = self->min.x;
    fx32 right = left + self->size.x;
    fx32 back = self->min.z;
    fx32 front = back + self->size.z;
    s32 corners = 0;
    s32 side;
    if (x2 < left)
        return corners;
    if (x1 > right)
        return corners;
    if (z2 < back)
        return corners;
    if (z1 > front)
        return corners;
    side = 0;
    if (z1 >= back)
        side |= 1;
    if (z2 <= front)
        side |= 2;
    if (x1 >= left)
        corners |= side;
    if (x2 <= right)
        corners |= side << 2;
    return corners;
}

/* @implements itcm:01FF9ED0 ds areaTreeFindCorners
   the area under each corner of a box (place, then size), -1 where there is none */
void areaTreeFindCorners(AreaTree *self, Vec *box, s16 *out) {
    fx32 x[4], z[4];
    AreaHits hits;
    s32 found;
    fx32 x1, z1, z2, x2;
    s32 i, k, corners;
    hits.max = 1;
    x1 = box[0].x;
    z1 = box[0].z;
    x2 = x1 + box[1].x;
    z2 = z1 + box[1].z;
    out[0] = -1;
    out[1] = -1;
    out[2] = -1;
    found = 0;
    x[0] = x1;
    z[0] = z1;
    x[1] = x1;
    z[1] = z2;
    x[2] = x2;
    z[2] = z1;
    x[3] = x2;
    z[3] = z2;
    out[3] = -1;
    for (i = 0; i < 4; i++) {
        if (!(found & 1 << i)) {
            if (areaTreeFindPoint(self, x[i], z[i], &hits)) {
                out[i] = hits.hit[0].number;
                if (i < 3) {
                    corners = areaCorners(hits.hit[0].area, x1, x2, z1, z2);
                    for (k = i + 1; k < 4; k++) {
                        if (corners & 1 << k)
                            out[k] = out[i];
                    }
                    found |= corners;
                }
            }
        }
    }
}

/* @implements itcm:01FF9FDC ds areaTreeFindPoint
   all areas at one place; returns how many */
s32 areaTreeFindPoint(AreaTree *self, fx32 x, fx32 z, AreaHits *hits) {
    AreaFile *file = self->file;
    s16 *p;
    s16 axis, count, skip;
    s32 line, i;
    p = (s16 *) ((u8 *) file + file->tree);
    hits->count = 0;
    for (;;) {
        axis = *p++;
        if (axis < 0)
            break;
        line = *p++ << 16;
        line |= *(u16 *) p++;
        skip = *p++;
        if (line <= (axis == 0 ? x : z))
            p += skip;
    }
    count = -axis;
    for (i = 0; i < count; i++) {
        s32 number = *p++;
        Area *area = trackFileGetBlock(self->file, number);
        if (areaTouches(area, x, x, z, z))
            areaHitsAdd(hits, area, number);
    }
    return hits->count;
}

/* @implements itcm:01FFA0B8 ds areaTreeFind
   all areas in the rectangle between two corners; returns how many */
s32 areaTreeFind(AreaTree *self, Vec *a, Vec *b, AreaHits *hits) {
    s16 *p;
    if (a->x == b->x && a->z == b->z)
        return areaTreeFindPoint(self, a->x, a->z, hits);
    p = (s16 *) ((u8 *) self->file + self->file->tree);
    hits->count = 0;
    areaTreeFindIn(p, self, a, b, hits);
    return hits->count;
}

/* @implements itcm:01FFA128 ds areaTreeFindIn
   goes down one branch, or both where the line cuts the rectangle */
void areaTreeFindIn(s16 *p, AreaTree *self, Vec *a, Vec *b, AreaHits *hits) {
    s16 axis, count, skip;
    s32 line, i;
    fx32 x1, x2, z1, z2;
    for (;;) {
        axis = *p++;
        if (axis < 0)
            break;
        line = *p++ << 16;
        line |= *(u16 *) p++;
        skip = *p++;
        if (((fx32 *) a)[axis] < line && ((fx32 *) b)[axis] < line)
            continue;
        if (((fx32 *) a)[axis] >= line && ((fx32 *) b)[axis] >= line) {
            p += skip;
            continue;
        }
        if (((fx32 *) a)[axis] < line && ((fx32 *) b)[axis] >= line) {
            areaTreeFindIn(p, self, a, b, hits);
            areaTreeFindIn(p + skip, self, a, b, hits);
        } else {
            p += skip;
            areaTreeFindIn(p, self, a, b, hits);
            areaTreeFindIn(p - skip, self, a, b, hits);
        }
        return;
    }
    count = -axis;
    x1 = a->x < b->x ? a->x : b->x;
    x2 = a->x > b->x ? a->x : b->x;
    z1 = a->z < b->z ? a->z : b->z;
    z2 = a->z > b->z ? a->z : b->z;
    for (i = 0; i < count; i++) {
        s32 number = *p++;
        Area *area = trackFileGetBlock(self->file, number);
        if (areaTouches(area, x1, x2, z1, z2))
            areaHitsAdd(hits, area, number);
    }
}

#pragma thumb on

}
