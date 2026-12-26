/* box.cpp: boxes along the axes, in three forms: two corners, a corner and a size, and all eight corners. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct { Vec low, high; } Box;
typedef struct { Vec at, size; } BoxSize;

extern void vecMinMax(const Vec *a, const Vec *b, Vec *min, Vec *max);              /* each of the three for itself */
extern void vecFill(Vec *v, fx32 x);      /* all three the same */

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:0200FC7C ds boxToSize */
void boxToSize(const Box *self, BoxSize *out) {
    out->at.x = self->low.x;
    out->at.y = self->low.y;
    out->at.z = self->low.z;
    VEC_Subtract(&self->high, &self->low, &out->size);
}

/* @implements main:0200FC9C ds boxFromCorners */
void boxFromCorners(const Vec *corners, Box *out) {
    out->low.x = corners[0].x;
    out->low.y = corners[0].y;
    out->low.z = corners[0].z;
    out->high.x = corners[6].x;
    out->high.y = corners[6].y;
    out->high.z = corners[6].z;
}

/* @implements main:0200FCB8 ds boxSizeGetCorners
   the lower four in a ring, then the upper four */
void boxSizeGetCorners(const BoxSize *self, Vec *corners) {
    vecSet(&corners[0], self->at.x, self->at.y, self->at.z);
    vecSet(&corners[1], self->at.x, self->at.y, self->at.z + self->size.z);
    vecSet(&corners[2], self->at.x + self->size.x, self->at.y, self->at.z + self->size.z);
    vecSet(&corners[3], self->at.x + self->size.x, self->at.y, self->at.z);
    vecSet(&corners[4], self->at.x, self->at.y + self->size.y, self->at.z);
    vecSet(&corners[5], self->at.x, self->at.y + self->size.y, self->at.z + self->size.z);
    vecSet(&corners[6], self->at.x + self->size.x, self->at.y + self->size.y, self->at.z + self->size.z);
    vecSet(&corners[7], self->at.x + self->size.x, self->at.y + self->size.y, self->at.z);
}

/* @implements main:0200FD50 ds boxGetCorners */
void boxGetCorners(const Box *self, Vec *corners) {
    BoxSize size;
    boxToSize(self, &size);
    boxSizeGetCorners(&size, corners);
}

/* @implements main:0200FD68 ds pointsGetBox */
void pointsGetBox(const Vec *points, s32 count, Box *out) {
    Vec other;
    vecFill(&out->high, FX32_MIN);
    vecFill(&out->low, FX32_MAX);
    for (s32 i = 0; i < count; i++) {
        vecMinMax(points, &out->low, &out->low, &other);
        vecMinMax(points, &out->high, &other, &out->high);
        points++;
    }
}

/* @implements main:0200FDBC ds pointsGetBoxCorners */
void pointsGetBoxCorners(const Vec *points, s32 count, Vec *corners) {
    Box box;
    pointsGetBox(points, count, &box);
    boxGetCorners(&box, corners);
}

/* @implements main:0200FDD4 ds boxesMeet */
BOOL boxesMeet(const Box *a, const Box *b) {
    if (a->high.x < b->low.x || a->low.x > b->high.x)
        return FALSE;
    if (a->high.y < b->low.y || a->low.y > b->high.y)
        return FALSE;
    if (a->high.z < b->low.z || a->low.z > b->high.z)
        return FALSE;
    return TRUE;
}

/* @implements main:0200FE14 ds boxIsOver
   seen from above; the height does not count */
BOOL boxIsOver(const Box *self, const Vec *point) {
    if (point->x < self->low.x || point->x > self->high.x)
        return FALSE;
    if (point->z < self->low.z || point->z > self->high.z)
        return FALSE;
    return TRUE;
}

/* @implements main:0200FE3C ds cornersMove */
void cornersMove(const Vec *corners, Vec *out, const Mtx43 *m) {
    for (s32 i = 0; i < 8; i++)
        MTX_MultVec43(corners++, m, out++);
}

/* @implements main:0200FE5C ds cornersMoveBox
   the corners of the box round the moved ones */
void cornersMoveBox(const Vec *corners, Vec *out, const Mtx43 *m) {
    Vec moved[8];
    cornersMove(corners, moved, m);
    pointsGetBoxCorners(moved, 8, out);
}

/* @implements main:0200FE78 ds boxMove */
void boxMove(const Box *self, Box *out, const Mtx43 *m) {
    Vec corners[8];
    boxGetCorners(self, corners);
    cornersMoveBox(corners, corners, m);
    boxFromCorners(corners, out);
}

/* @implements main:0200FE9C ds boxJoin
   round both */
void boxJoin(const Box *a, const Box *b, Box *out) {
    Vec other;
    vecMinMax(&a->low, &b->low, &out->low, &other);
    vecMinMax(&a->high, &b->high, &other, &out->high);
}

}
