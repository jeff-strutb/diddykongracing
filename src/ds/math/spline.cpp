/* spline.cpp: a smooth path through nodes, for whatever follows one. Between two nodes the path is a curve of the third
   degree that also looks at the node before and the one after; it is cut into straight steps, of which only those of
   the present segment are kept. A place on it is found by its distance from the start. */
#include "ds.h"
#include "nitro.h"
#include "spline.h"

extern "C" {

s32 divideS32(s32 a, s32 b);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
PathNode *spawnerFindFirst(void *list, s32 kind);
PathNode *spawnerFindNext(void *list);
const u8 *spawnerGetFirst(void *list);
void mtx43SetRow(Mtx43 *m, const Vec *v, s32 row);
void heapNameNext(s32 tag);
void *arrayNew(u32 size);
void arrayFree(void *memory);

void splineFree(Spline *self);
void splinePrepare(Spline *self);
void splineGoOn(Spline *self, s32 sample, fx32 rest, Vec *pos);
fx32 splineCurve(Spline *self, fx32 t, fx32 t2, fx32 t3, fx32 a, fx32 b, fx32 c, fx32 d);
fx32 splineCurveWay(Spline *self, fx32 t, fx32 t2, fx32 a, fx32 b, fx32 c, fx32 d);
void splineMakeSamples(Spline *self, s32 unused, bool onlyPlaces);
s32 splineFindSegment(Spline *self, fx32 distance);
s32 splineFindSample(Spline *self, fx32 distance, fx32 *rest);
s32 splineSeek(Spline *self, fx32 *distance, fx32 *rest, bool onlyPlaces);
void splineRewind(Spline *self);
BOOL splineStepForward(Spline *self);
BOOL splineStepBack(Spline *self);
void splineStep(Spline *self, s32 count);
s32 splineCountNodes(Spline *self);
const PathNode *splineGetListPrev(Spline *self, const PathNode *node);
const PathNode *splineGetListNext(Spline *self, const PathNode *node);
void splineMeasure(Spline *self);
fx32 splineMeasureSegment(Spline *self, fx32 length);

static inline void vecCopy(Vec *to, const Vec *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:0201E2CC ds splineInit */
Spline *splineInit(Spline *self)
{
    self->lengths = NULL;
    self->samples = NULL;
    return self;
}

/* @implements main:0201E2D4 ds splineDestroy */
Spline *splineDestroy(Spline *self)
{
    splineFree(self);
    return self;
}

/* @implements main:0201E2E0 ds splineFree */
void splineFree(Spline *self)
{
    if (self->lengths != NULL) {
        arrayFree(self->lengths);
        self->lengths = NULL;
    }
    if (self->samples != NULL) {
        arrayFree(self->samples);
        self->samples = NULL;
    }
}

/* @implements main:0201E304 ds splineStartAt
   along the links of a node */
void splineStartAt(Spline *self, const PathNode *node, const u8 *base, s32 steps)
{
    self->first = node;
    self->nodes = NULL;
    self->base = base;
    self->steps = steps;
    self->closed = FALSE;
    self->segment = 0;
    self->count = splineCountNodes(self);
    splinePrepare(self);
}

/* @implements main:0201E324 ds splineStartAtId
   the node of kind 12 with this number */
void splineStartAtId(Spline *self, s32 id, void *places, s32 steps)
{
    const PathNode *node = spawnerFindFirst(places, 12);

    while (node != NULL) {
        if (node->id == id) {
            break;
        }
        node = spawnerFindNext(places);
    }
    splineStartAt(self, node, spawnerGetFirst(places), steps);
}

/* @implements main:0201E360 ds splineStartList */
void splineStartList(Spline *self, const PathNode **nodes, s32 count, s32 steps)
{
    self->nodes = nodes;
    self->first = NULL;
    self->base = NULL;
    self->steps = steps;
    self->closed = FALSE;
    self->segment = 0;
    self->count = count;
    splinePrepare(self);
}

/* @implements main:0201E378 ds splinePrepare */
void splinePrepare(Spline *self)
{
    heapNameNext(0x1A);
    self->samples = (SplineSample *) arrayNew((self->steps + 1) * sizeof(SplineSample));
    heapNameNext(0x1A);
    self->lengths = (fx32 *) arrayNew(self->count * sizeof(fx32));
    splineMeasure(self);
    splineRewind(self);
    splineMakeSamples(self, 0, FALSE);
}

/* @implements main:0201E3B8 ds splineGetPos
   the distance is brought back into the path */
s32 splineGetPos(Spline *self, fx32 *distance, Vec *pos)
{
    fx32 rest = 0;
    s32 sample = splineSeek(self, distance, &rest, TRUE);

    vecCopy(pos, &self->samples[sample].pos);
    if (rest != 0) {
        splineGoOn(self, sample, rest, pos);
    }
    return sample;
}

/* @implements main:0201E3FC ds splineGetMatrix
   the place and how something of this size stands there */
s32 splineGetMatrix(Spline *self, fx32 *distance, Vec *pos, const Vec *scale, Mtx43 *matrix)
{
    Vec axis;
    fx32 rest = 0;
    s32 sample = splineSeek(self, distance, &rest, FALSE);
    fx32 t;
    const SplineSample *a;
    const SplineSample *b;

    vecCopy(pos, &self->samples[sample].pos);
    if (sample + 1 < self->steps + 1) {
        if (rest != 0) {
            splineGoOn(self, sample, rest, pos);
        }
        t = FX_Div(rest, self->samples[sample + 1].length - self->samples[sample].length);
        a = &self->samples[sample];
        b = &self->samples[sample + 1];
    } else {
        t = 0;
        a = &self->samples[sample];
        b = a;
    }
    vecLerp(&a->side, &b->side, &axis, t);
    mtx43SetRow(matrix, &axis, 0);
    vecLerp(&a->up, &b->up, &axis, t);
    mtx43SetRow(matrix, &axis, 1);
    vecLerp(&a->back, &b->back, &axis, t);
    mtx43SetRow(matrix, &axis, 2);
    mtx43SetRow(matrix, pos, 3);
    if (scale != NULL && (scale->x != FX_ONE || scale->y != FX_ONE || scale->z != FX_ONE)) {
        MTX_ScaleApply43(matrix, matrix, scale->x, scale->y, scale->z);
    }
    return sample;
}


/* @implements main:0201E500 ds splineGoOn
   from a sample toward the next. After the last one it goes toward the start of the segment and not its end, a
   mistake of the game */
void splineGoOn(Spline *self, s32 sample, fx32 rest, Vec *pos)
{
    Vec way;

    if (sample < self->steps) {
        VEC_Subtract(&self->samples[sample + 1].pos, &self->samples[sample].pos, &way);
    } else {
        const PathNode *node = self->around[1];
        Vec end;

        vecSet(&end, node->pos.x, node->pos.y, node->pos.z);
        VEC_Subtract(&end, &self->samples[sample].pos, &way);
    }
    VEC_Normalize(&way, &way);
    pos->x += FX_MulFunc(way.x, rest);
    pos->y += FX_MulFunc(way.y, rest);
    pos->z += FX_MulFunc(way.z, rest);
}

/* @implements main:0201E57C ds splineGetSegment
   the node it begins at */
const PathNode *splineGetSegment(Spline *self, s32 *segment, fx32 *length)
{
    if (segment != NULL) {
        *segment = self->segment;
    }
    if (length != NULL) {
        *length = self->lengths[self->segment];
    }
    return self->around[1];
}

/* @implements main:0201E598 ds splineGetBetween
   the two nodes a distance is between, and the share of the way from one to the other */
void splineGetBetween(Spline *self, fx32 distance, const PathNode **from, const PathNode **to, s32 *fromIndex,
    s32 *toIndex, fx32 *share)
{
    if (fromIndex != NULL) {
        *fromIndex = self->segment;
    }
    if (toIndex != NULL) {
        *toIndex = self->segment + 1;
    }
    if (share != NULL) {
        fx32 end = self->lengths[self->segment + 2];

        if (distance > end) {
            *share = FX_ONE;
        } else {
            fx32 start = self->lengths[self->segment + 1];
            fx32 length = end - start;
            fx32 done = distance - start;

            if (length == 0) {
                *share = 0;
            } else {
                *share = FX_Div(done, length);
            }
        }
    }
    if (from != NULL) {
        *from = self->around[1];
    }
    if (to != NULL) {
        *to = self->around[2];
    }
}

/* @implements main:0201E600 ds splineGetLengthTo */
fx32 splineGetLengthTo(Spline *self, s32 node)
{
    return self->lengths[node + 1];
}

/* @implements main:0201E60C ds splineCurve
   the curve at t, with t's square and cube, for one axis of the four nodes */
fx32 splineCurve(Spline *self, fx32 t, fx32 t2, fx32 t3, fx32 a, fx32 b, fx32 c, fx32 d)
{
    fx32 ofA = FX_MulFunc(-FX_ONE, t) + (FX_MulFunc(-FX_ONE, t3) + FX_MulFunc(2 * FX_ONE, t2));
    fx32 ofB = 2 * FX_ONE + (FX_MulFunc(3 * FX_ONE, t3) + FX_MulFunc(-5 * FX_ONE, t2));
    fx32 ofC = FX_MulFunc(FX_ONE, t) + (FX_MulFunc(-3 * FX_ONE, t3) + FX_MulFunc(4 * FX_ONE, t2));
    fx32 ofD = FX_MulFunc(FX_ONE, t3) + FX_MulFunc(-FX_ONE, t2);

    fx32 partA = FX_MulFunc(ofA, a);
    fx32 partB = FX_MulFunc(ofB, b);
    fx32 partC = FX_MulFunc(ofC, c);
    fx32 partD = FX_MulFunc(ofD, d);

    return (partA + partB + partC + partD) >> 1;
}

/* @implements main:0201E6D4 ds splineCurveWay
   the same for the way it takes there */
fx32 splineCurveWay(Spline *self, fx32 t, fx32 t2, fx32 a, fx32 b, fx32 c, fx32 d)
{
    fx32 ofA = FX_MulFunc(-3 * FX_ONE, t2) + FX_MulFunc(4 * FX_ONE, t) - FX_ONE;
    fx32 ofB = FX_MulFunc(9 * FX_ONE, t2) + FX_MulFunc(-10 * FX_ONE, t);
    fx32 ofC = FX_MulFunc(-9 * FX_ONE, t2) + FX_MulFunc(8 * FX_ONE, t) + FX_ONE;
    fx32 ofD = FX_MulFunc(3 * FX_ONE, t2) + FX_MulFunc(-2 * FX_ONE, t);

    fx32 partA = FX_MulFunc(ofA, a);
    fx32 partB = FX_MulFunc(ofB, b);
    fx32 partC = FX_MulFunc(ofC, c);
    fx32 partD = FX_MulFunc(ofD, d);

    return (partA + partB + partC + partD) >> 1;
}

#define SPLINE_CURVE(axis) \
    splineCurve(self, t, t2, t3, self->around[0]->pos.axis, self->around[1]->pos.axis, self->around[2]->pos.axis, \
        self->around[3]->pos.axis)
#define SPLINE_CURVE_WAY(axis) \
    splineCurveWay(self, t, t2, self->around[0]->pos.axis, self->around[1]->pos.axis, self->around[2]->pos.axis, \
        self->around[3]->pos.axis)

/* @implements main:0201E78C ds splineMakeSamples */
void splineMakeSamples(Spline *self, s32 unused, bool onlyPlaces)
{
    Vec way;
    Vec up;
    fx32 t2;
    fx32 t3;
    fx32 t = 0;
    fx32 step = FX_Div(1, self->steps);

    up.x = 0;
    up.y = FX_ONE;
    up.z = 0;
    for (s32 i = 0; i <= self->steps; i++) {
        t2 = t * t >> 12;
        t3 = t2 * t >> 12;

        self->samples[i].pos.x = SPLINE_CURVE(x);
        self->samples[i].pos.y = SPLINE_CURVE(y);
        self->samples[i].pos.z = SPLINE_CURVE(z);
        if (!onlyPlaces) {
            self->samples[i].back.x = SPLINE_CURVE_WAY(x);
            self->samples[i].back.y = SPLINE_CURVE_WAY(y);
            self->samples[i].back.z = SPLINE_CURVE_WAY(z);
            VEC_Normalize(&self->samples[i].back, &self->samples[i].back);
            self->samples[i].back.x = -self->samples[i].back.x;
            self->samples[i].back.y = -self->samples[i].back.y;
            self->samples[i].back.z = -self->samples[i].back.z;
            VEC_CrossProduct(&up, &self->samples[i].back, &self->samples[i].side);
            VEC_Normalize(&self->samples[i].side, &self->samples[i].side);
            VEC_CrossProduct(&self->samples[i].side, &self->samples[i].back, &self->samples[i].up);
            VEC_Normalize(&self->samples[i].up, &self->samples[i].up);
            self->samples[i].up.x = -self->samples[i].up.x;
            self->samples[i].up.y = -self->samples[i].up.y;
            self->samples[i].up.z = -self->samples[i].up.z;
        }
        if (i == 0) {
            self->samples[i].length = self->lengths[self->segment + 1];
        } else {
            way.x = self->samples[i].pos.x - self->samples[i - 1].pos.x;
            way.y = self->samples[i].pos.y - self->samples[i - 1].pos.y;
            way.z = self->samples[i].pos.z - self->samples[i - 1].pos.z;
            self->samples[i].length = self->samples[i - 1].length + VEC_Mag(&way);
        }
        t += step;
    }
}

/* @implements main:0201E9AC ds splineFindSegment
   goes to the segment of a distance: 1 past the end, 2 before the start */
s32 splineFindSegment(Spline *self, fx32 distance)
{
    while (self->lengths[self->segment + 2] < distance) {
        self->segment++;
        if (self->segment >= self->count - 3) {
            if (self->closed) {
                self->segment = 0;
            } else {
                self->segment--;
            }
            return 1;
        }
    }
    while (distance < self->lengths[self->segment + 1]) {
        self->segment--;
        if (self->segment < 0) {
            self->segment = 0;
            return 2;
        }
    }
    return 0;
}

/* @implements main:0201EA2C ds splineFindSample */
s32 splineFindSample(Spline *self, fx32 distance, fx32 *rest)
{
    s32 i = 0;

    while (i < self->steps && distance > self->samples[i].length) {
        i++;
    }
    if (distance < self->samples[i].length) {
        i--;
        *rest = distance - self->samples[i].length;
    }
    return i;
}

/* @implements main:0201EA6C ds splineSeek
   returns the sample before the distance, and how far it is from there */
s32 splineSeek(Spline *self, fx32 *distance, fx32 *rest, bool onlyPlaces)
{
    s32 last;

    if (*distance < 0) {
        return 0;
    }
    last = self->segment;
    if (splineFindSegment(self, *distance)) {
        if (self->closed) {
            *distance -= self->lengths[self->count - 2];
        } else {
            *distance = self->lengths[self->count - 2];
        }
    }
    if (self->segment == last + 1) {
        splineStepForward(self);
        splineMakeSamples(self, 0, onlyPlaces);
    } else if (self->segment != last) {
        splineStep(self, self->segment - last);
        splineMakeSamples(self, 0, onlyPlaces);
    }
    return splineFindSample(self, *distance, rest);
}

/* @implements main:0201EAEC ds splineRewind */
void splineRewind(Spline *self)
{
    if (self->first != NULL) {
        self->around[0] = self->first;
        self->around[1] = pathNodeGetNext(self->around[0], 0, self->base);
        self->around[2] = pathNodeGetNext(self->around[1], 0, self->base);
        self->around[3] = pathNodeGetNext(self->around[2], 0, self->base);
    } else {
        self->around[0] = self->nodes[0];
        self->around[1] = self->nodes[1];
        self->around[2] = self->nodes[2];
        self->around[3] = self->nodes[3];
    }
}

/* @implements main:0201EB34 ds splineStepForward */
BOOL splineStepForward(Spline *self)
{
    const PathNode *node;

    if (self->first != NULL) {
        node = pathNodeGetNext(self->around[3], 0, self->base);
    } else {
        node = splineGetListNext(self, self->around[3]);
    }
    if (node == NULL) {
        return FALSE;
    }
    self->around[0] = self->around[1];
    self->around[1] = self->around[2];
    self->around[2] = self->around[3];
    self->around[3] = node;
    return TRUE;
}

/* @implements main:0201EB6C ds splineStepBack */
BOOL splineStepBack(Spline *self)
{
    const PathNode *node;

    if (self->first != NULL) {
        node = pathNodeGetPrev(self->around[0], 0, self->base);
    } else {
        node = splineGetListPrev(self, self->around[0]);
    }
    if (node == NULL) {
        return FALSE;
    }
    self->around[3] = self->around[2];
    self->around[2] = self->around[1];
    self->around[1] = self->around[0];
    self->around[0] = node;
    return TRUE;
}

/* @implements main:0201EBA4 ds splineStep */
void splineStep(Spline *self, s32 count)
{
    if (count > 0) {
        while (count-- != 0) {
            if (!splineStepForward(self)) {
                break;
            }
        }
    } else if (count < 0) {
        while (count++ != 0) {
            if (!splineStepBack(self)) {
                break;
            }
        }
    }
}

/* @implements main:0201EBE8 ds splineCountNodes
   a closed path has its first three once more */
s32 splineCountNodes(Spline *self)
{
    const PathNode *node = pathNodeGetNext(self->first, 0, self->base);
    s32 count = 1;

    while (node != NULL && node != self->first) {
        count++;
        node = pathNodeGetNext(node, 0, self->base);
    }
    if (node == self->first) {
        count += 3;
        self->closed = TRUE;
    }
    return count;
}

/* @implements main:0201EC20 ds splineGetListPrev */
const PathNode *splineGetListPrev(Spline *self, const PathNode *node)
{
    const PathNode **at = self->nodes;

    if (node == *at) {
        return NULL;
    }
    while (*at != node) {
        at++;
    }
    return at[-1];
}

/* @implements main:0201EC40 ds splineGetListNext */
const PathNode *splineGetListNext(Spline *self, const PathNode *node)
{
    const PathNode **at = self->nodes;

    if (node == at[self->count - 1]) {
        return NULL;
    }
    while (*at != node) {
        at++;
    }
    return at[1];
}

/* @implements main:0201EC64 ds splineMeasure */
void splineMeasure(Spline *self)
{
    s32 i = 0;
    fx32 length = 0;
    fx32 *at = self->lengths;

    splineRewind(self);
    self->lengths[0] = 0;
    self->lengths[1] = 0;
    self->lengths[self->count - 1] = 0;
    for (; i < self->count - 3; i++) {
        length = splineMeasureSegment(self, length);
        at[2] = length;
        splineStepForward(self);
        at++;
    }
}

/* @implements main:0201ECB0 ds splineMeasureSegment
   returns the length with this segment added */
fx32 splineMeasureSegment(Spline *self, fx32 length)
{
    Vec way;
    SplineSample last;
    SplineSample now;
    fx32 t = 0;
    fx32 step = FX_Div(1, self->steps);

    for (s32 i = 0; i <= self->steps; i++) {
        fx32 t2 = t * t >> 12;
        fx32 t3 = t2 * t >> 12;

        now.pos.x = SPLINE_CURVE(x);
        now.pos.y = SPLINE_CURVE(y);
        now.pos.z = SPLINE_CURVE(z);
        if (i != 0) {
            VEC_Subtract(&now.pos, &last.pos, &way);
            length += VEC_Mag(&way);
        }
        t += step;
        last = now;
    }
    return length;
}

static inline const PathLinks *pathNodeGetLinks(const PathNode *self, const u8 *base)
{
    return self->links == 0 ? NULL : (const PathLinks *) (base + self->links);
}

/* @implements main:0201EDB4 ds pathNodeCountPrev */
s32 pathNodeCountPrev(const PathNode *self, const u8 *base)
{
    const PathLinks *links = pathNodeGetLinks(self, base);

    if (links != NULL) {
        return links->prevCount;
    }
    return 0;
}

/* @implements main:0201EDD0 ds pathNodeCountNext */
s32 pathNodeCountNext(const PathNode *self, const u8 *base)
{
    const PathLinks *links = pathNodeGetLinks(self, base);

    if (links != NULL) {
        return links->nextCount;
    }
    return 0;
}

/* @implements main:0201EDEC ds pathNodeGetPrev */
const PathNode *pathNodeGetPrev(const PathNode *self, s32 index, const u8 *base)
{
    const PathLinks *links = pathNodeGetLinks(self, base);

    if (links != NULL && links->prevCount > 0) {
        return (const PathNode *) (base + links->nodes[index]);
    }
    return NULL;
}

/* @implements main:0201EE14 ds pathNodeGetNext */
const PathNode *pathNodeGetNext(const PathNode *self, s32 index, const u8 *base)
{
    const PathLinks *links = pathNodeGetLinks(self, base);

    if (links != NULL && links->nextCount != 0) {
        return (const PathNode *) (base + links->nodes[links->prevCount + index]);
    }
    return NULL;
}

}
