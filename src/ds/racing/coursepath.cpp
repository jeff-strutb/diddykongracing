/* coursepath.cpp: the line of points down the middle of a course: made from the objects of the level file, asked for
   the stretch somebody is on and how far he has come. */
#include "ds.h"
#include "nitro.h"
#include "coursepath.h"

/* An object of the level file. */
struct LevelObject {
    s16 kind;                                   /* 00 */
    u8 pad02[6];
    Vec pos;                                    /* 08 */
    union { s32 heading; s32 id; };             /* 14: of a path point, of an item */
    union { s32 end; s32 size; };               /* 18: of a path point 1 the first, 2 the last one; of an item */
    s32 choice;                                 /* 1C */
    union { s32 plane; u8 ground[4]; } speed;   /* 20: for the plane, or for car and hovercraft */
};
enum { OBJECT_PATH_POINT = 0x37, OBJECT_6A = 0x6A, OBJECT_6D = 0x6D, OBJECT_70 = 0x70 };
enum { PATH_FIRST = 1, PATH_LAST = 2 };

struct Level;
struct LevelObjects;
typedef struct { fx32 x, z; } Vec2;

extern "C" {
s32 vecDistanceSquared(const Vec *a, const Vec *b);
fx32 vec2Cross(const Vec2 *a, const Vec2 *b);
fx32 fxSin(s32 angle);
fx32 fxCos(s32 angle);
LevelObject *spawnerFindFirst(struct Level *self, s32 kind);
LevelObject *spawnerFindNext(struct Level *self);
struct LevelObjects *spawnerGetFirst(struct Level *self);
s32 fxClamp(s32 value, s32 low, s32 high);
void planeSet(Plane *self, const Vec *point, const Vec *normal);
s32 planeGetSide(const Plane *self, const Vec *point);
s32 pathNodeCountNext(LevelObject *object, struct LevelObjects *objects);
LevelObject *pathNodeGetNext(LevelObject *object, s32 i, struct LevelObjects *objects);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void *arrayNew(u32 size);
void objectFree(void *p);
void arrayFree(void *p);

void *pathNodeInit(void *self);
void *pathNodeDestroy(void *self);
void coursePathFindBends(CoursePath *self);
void coursePathFree(CoursePath *self);
s32 coursePathNext(CoursePath *self, s32 i);
void pathItemListAdd(PathItemList *self, PathItem *item);
void pathItemListClear(PathItemList *self);
void pathItemListRemove(PathItemList *self, PathItem *item);

static inline s32 magnitude(s32 x)
{
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline void vecSet(Vec *self, fx32 x, fx32 y, fx32 z)
{
    self->x = x;
    self->y = y;
    self->z = z;
}

/* @implements main:02054ACC ds linesCross
   where the line a0 a1 meets the line b0 b1, seen from above; false when they are parallel */
s32 linesCross(const Vec *a0, const Vec *a1, const Vec *b0, const Vec *b1, fx32 *x, fx32 *z)
{
    Vec2 a, b, way;
    a.x = a1->x - a0->x;
    a.z = a1->z - a0->z;
    b.x = b1->x - b0->x;
    b.z = b1->z - b0->z;
    fx32 cross = vec2Cross(&a, &b);
    if (magnitude(cross) < 0x333)
        return 0;
    FX_DivAsync(FX_ONE, cross);
    way.x = a0->x - b0->x;
    way.z = a0->z - b0->z;
    fx32 t = vec2Cross(&b, &way);
    fx32 u = vec2Cross(&a, &way);
    fx64c inverse = FX_GetDivResultFx64c();
    t = FX_Mul32x64c(t, inverse);
    u = FX_Mul32x64c(u, inverse);
    *x = a0->x + FX_MulFunc(t, a.x);
    *z = a0->z + FX_MulFunc(t, a.z);
    return 1;
}

/* @implements main:02054B84 ds coursePathInit */
void coursePathInit(CoursePath *self)
{
    self->count = 0;
    self->nodes = NULL;
    self->length = 0;
}

/* @implements main:02054B90 ds coursePathDestroy */
CoursePath *coursePathDestroy(CoursePath *self)
{
    coursePathFree(self);
    return self;
}

static inline PathItem *pathItemNew(void)
{
    PathItem *item = (PathItem *) objectNew(sizeof(PathItem));
    if (item != NULL)
        item->next = NULL;
    return item;
}

/* @implements main:02054B9C ds coursePathMake
   goes from point to point along their links and takes up what is linked to each; returns the number of points */
s32 coursePathMake(CoursePath *self, struct Level *level)
{
    LevelObject *next;
    s32 i;
    u32 linkCount;
    struct LevelObjects *objects = spawnerGetFirst(level);
    LevelObject *point = NULL;
    LevelObject *object = spawnerFindFirst(level, OBJECT_PATH_POINT);
    self->count = 0;
    while (object != NULL) {
        self->count++;
        if (object->end == PATH_FIRST)
            point = object;
        object = spawnerFindNext(level);
    }
    if (self->count == 0)
        return 0;
    heapNameNext(0x1B);
    self->nodes = (PathNode *) __cxa_vec_new(self->count, sizeof(PathNode), 8, pathNodeInit, pathNodeDestroy);
    i = 0;
    while (point != NULL) {
        Vec normal;
        normal.x = fxSin(-point->heading);
        normal.y = 0;
        normal.z = -fxCos(-point->heading);
        self->nodes[i].pos.x = point->pos.x;
        self->nodes[i].pos.y = 0;
        self->nodes[i].pos.z = point->pos.z;
        self->nodes[i].object = point;
        planeSet(&self->nodes[i].plane, &self->nodes[i].pos, &normal);

        linkCount = pathNodeCountNext(point, objects);
        next = NULL;
        self->nodes[i].itemCount = 0;
        for (u32 k = 0; k < linkCount; k++) {
            LevelObject *link = pathNodeGetNext(point, k, objects);
            switch (link->kind) {
            case OBJECT_70: {
                PathItem *item = pathItemNew();
                item->pos.x = link->pos.x;
                item->pos.y = link->pos.y;
                item->pos.z = link->pos.z;
                item->size = link->size;
                item->id = link->id;
                item->carSpeed = 0;
                item->hovercraftSpeed = 0;
                item->planeSpeed = link->speed.plane;
                item->choice = link->choice;
                pathItemListAdd(&self->nodes[i].items, item);
                self->nodes[i].itemCount++;
                break;
            }
            case OBJECT_6D: {
                PathItem *item = pathItemNew();
                item->pos.x = link->pos.x;
                item->pos.y = link->pos.y;
                item->pos.z = link->pos.z;
                item->size = link->size;
                item->id = link->id;
                item->carSpeed = link->speed.ground[0];
                item->hovercraftSpeed = link->speed.ground[1];
                item->planeSpeed = 0;
                item->choice = link->choice;
                pathItemListAdd(&self->nodes[i].items, item);
                self->nodes[i].itemCount++;
                break;
            }
            case OBJECT_PATH_POINT:
                next = link;
                break;
            case OBJECT_6A:
                break;
            }
        }

        Vec from, to;
        vecSet(&from, point->pos.x, 0, point->pos.z);
        vecSet(&to, next->pos.x, 0, next->pos.z);
        self->nodes[i].length = vecDistanceSquared(&from, &to);
        self->nodes[i].length = FX_Sqrt(self->nodes[i].length);
        self->nodes[i].start = self->length;
        self->length += self->nodes[i].length;
        if (next->end == PATH_FIRST)
            point = NULL;
        else
            point = next;
        self->nodes[i].index = i;
        i++;
    }
    coursePathFindBends(self);
    return self->count;
}

/* @implements main:02054DCC ds pathNodeInit */
void *pathNodeInit(void *self)
{
    ((PathNode *) self)->items.head = NULL;
    ((PathNode *) self)->items.tail = NULL;
    return self;
}

/* @implements main:02054DD4 ds pathNodeDestroy */
void *pathNodeDestroy(void *self)
{
    pathItemListClear(&((PathNode *) self)->items);
    return self;
}

/* @implements main:02054DE4 ds coursePathFindBends
   the lines across the course at two points meet at the pivot of the bend between them; where they do not meet the
   course is straight */
void coursePathFindBends(CoursePath *self)
{
    Vec *beside = (Vec *) arrayNew(self->count * sizeof(Vec));
    for (s32 i = 0; i < self->count; i++) {
        Vec side;
        vecSet(&side, self->nodes[i].plane.normal.z, 0, -self->nodes[i].plane.normal.x);
        VEC_Add(&self->nodes[i].pos, &side, &beside[i]);
    }
    for (s32 i = 0; i < self->count; i++) {
        Vec way;
        fx32 x, z;
        s32 next = coursePathNext(self, i);
        if (linesCross(&self->nodes[i].pos, &beside[i], &self->nodes[next].pos, &beside[next], &x, &z)) {
            self->nodes[i].isStraight = 0;
            vecSet(&self->nodes[i].pivot, x, 0, z);
            VEC_Subtract(&self->nodes[i].pos, &self->nodes[i].pivot, &self->nodes[i].along);
            VEC_Normalize(&self->nodes[i].along, &self->nodes[i].along);
            VEC_Subtract(&self->nodes[next].pos, &self->nodes[i].pivot, &way);
            VEC_Normalize(&way, &way);
            self->nodes[i].cosine = VEC_DotProduct(&self->nodes[i].along, &way);
            self->nodes[i].cosineRest = FX_ONE - self->nodes[i].cosine;
        } else {
            self->nodes[i].isStraight = 1;
        }
    }
    arrayFree(beside);
}

/* @implements main:02054F08 ds coursePathFree */
void coursePathFree(CoursePath *self)
{
    for (s32 i = 0; i < self->count; i++) {
        PathItem *item = self->nodes[i].items.head;
        while (item != NULL) {
            PathItem *old = item;
            item = item->next;
            objectFree(old);
        }
        pathItemListClear(&self->nodes[i].items);
    }
    if (self->nodes != NULL)
        __cxa_vec_delete(self->nodes, sizeof(PathNode), 8, pathNodeDestroy);
    self->nodes = NULL;
    self->count = 0;
    self->length = 0;
}

/* @implements main:02054F60 ds coursePathFind
   the point behind somebody: he is past it and before the next one; the nearest of several */
s32 coursePathFind(CoursePath *self, const Vec *pos)
{
    if (self->count == 1)
        return 0;
    s32 side = planeGetSide(&self->nodes[0].plane, pos);
    fx32 bestDistance;
    s32 best;
    best = 0;
    bestDistance = 0x7FFFFFFF;
    for (s32 i = 0; i < self->count; i++) {
        s32 nextSide = planeGetSide(&self->nodes[coursePathNext(self, i)].plane, pos);
        if (side != 1 && nextSide == 1) {
            fx32 distance = vecDistanceSquared(pos, &self->nodes[i].pos);
            if (distance < bestDistance) {
                best = i;
                bestDistance = distance;
            }
        }
        side = nextSide;
    }
    return best;
}

/* @implements main:02054FDC ds coursePathSide
   on which side of a point somebody is */
s32 coursePathSide(CoursePath *self, s32 i, const Vec *pos)
{
    return planeGetSide(&self->nodes[i].plane, pos);
}

/* @implements main:02054FF0 ds coursePathGetNode */
PathNode *coursePathGetNode(CoursePath *self, s32 i)
{
    return &self->nodes[i];
}

/* @implements main:02054FFC ds coursePathGetNodes */
PathNode *coursePathGetNodes(CoursePath *self)
{
    return self->nodes;
}

/* @implements main:02055000 ds coursePathGetCount */
s32 coursePathGetCount(CoursePath *self)
{
    return self->count;
}

/* @implements main:02055004 ds coursePathNext */
s32 coursePathNext(CoursePath *self, s32 i)
{
    i++;
    if (i == self->count)
        i = 0;
    return i;
}

/* @implements main:02055014 ds coursePathPrevious */
s32 coursePathPrevious(CoursePath *self, s32 i)
{
    if (i == 0)
        return self->count - 1;
    return i - 1;
}

/* @implements main:02055024 ds coursePathWithin
   how far somebody has come from a point towards the next one */
fx32 coursePathWithin(CoursePath *self, const Vec *pos, s32 i)
{
    fx32 part;
    coursePathNext(self, i);
    Vec flat;
    fx32 z = pos->z;
    flat.x = pos->x;
    flat.y = 0;
    flat.z = z;
    if (!self->nodes[i].isStraight) {
        Vec way;
        VEC_Subtract(&flat, &self->nodes[i].pivot, &way);
        VEC_Normalize(&way, &way);
        fx32 cosine = VEC_DotProduct(&self->nodes[i].along, &way);
        part = FX_ONE - FX_Div(cosine - self->nodes[i].cosine, self->nodes[i].cosineRest);
    } else {
        Vec whole, way;
        VEC_Subtract(&self->nodes[coursePathNext(self, i)].pos, &self->nodes[i].pos, &whole);
        FX_DivAsync(FX_ONE, VEC_DotProduct(&whole, &whole));
        VEC_Subtract(&flat, &self->nodes[i].pos, &way);
        fx32 come = VEC_DotProduct(&way, &whole);
        part = FX_Mul32x64c(come, FX_GetDivResultFx64c());
    }
    fxClamp(part, 0, FX_ONE);             /* the limited value is thrown away */
    return FX_MulFunc(self->nodes[(u32) i].length, part);
}

/* @implements main:020550FC ds coursePathDistance
   from the start of the round */
fx32 coursePathDistance(CoursePath *self, const Vec *pos, s32 i)
{
    return self->nodes[i].start + coursePathWithin(self, pos, i);
}

/* @implements main:02055114 ds coursePathPart
   the same as a part of the whole round */
fx32 coursePathPart(CoursePath *self, const Vec *pos, s32 i)
{
    return FX_Div(self->nodes[i].start + coursePathWithin(self, pos, i), self->length);
}

/* @implements main:02055134 ds coursePathFindItem */
PathItem *coursePathFindItem(CoursePath *self, s32 i, s32 id)
{
    for (PathItem *item = self->nodes[i].items.head; item != NULL; item = item->next) {
        if (item->id == id)
            return item;
    }
    return NULL;
}

/* @implements main:02055154 ds coursePathCountToLast
   how many points it is from the first to the one marked as the last; 0 when none is */
s32 coursePathCountToLast(CoursePath *self, struct Level *level)
{
    struct LevelObjects *objects = spawnerGetFirst(level);
    LevelObject *point = spawnerFindFirst(level, OBJECT_PATH_POINT);
    if (point == NULL)
        return 0;
    while (point != NULL) {
        if (point->end == PATH_FIRST)
            break;
        point = spawnerFindNext(level);
    }
    s32 count = 0;
    while (point != NULL) {
        u32 linkCount = pathNodeCountNext(point, objects);
        count++;
        for (u32 i = 0; i < linkCount; i++) {
            LevelObject *link = pathNodeGetNext(point, i, objects);
            if (link->kind == OBJECT_PATH_POINT) {
                point = link;
                if (link->end == PATH_LAST)
                    return count;
                break;
            }
        }
        if (point->end == PATH_FIRST)
            return 0;
    }
    return 0;
}

/* @implements main:020551D8 ds coursePathBetween
   the length of the way from one point on to another */
fx32 coursePathBetween(CoursePath *self, s32 from, s32 to)
{
    fx32 length = 0;
    while (from != to) {
        length += self->nodes[from].length;
        from++;
        if (from == self->count)
            from = 0;
    }
    return length;
}

/* @implements main:02055204 ds coursePathPlaneAlong
   the upright plane that holds two points */
void coursePathPlaneAlong(CoursePath *self, s32 from, s32 to, Plane *plane)
{
    Vec side, way;
    VEC_Subtract(&self->nodes[to].pos, &self->nodes[from].pos, &way);
    VEC_Normalize(&way, &way);
    side.x = way.z;
    side.y = 0;
    side.z = -way.x;
    planeSet(plane, &self->nodes[from].pos, &side);
}

/* @implements main:0205524C ds pathItemListAdd */
void pathItemListAdd(PathItemList *self, PathItem *item)
{
    if (self->tail != NULL)
        self->tail->next = item;
    else
        self->head = item;
    self->tail = item;
}

/* @implements main:0205525C ds pathItemListClear */
void pathItemListClear(PathItemList *self)
{
    while (self->head != NULL)
        pathItemListRemove(self, self->head);
}

/* @implements main:02055274 ds pathItemListRemove */
void pathItemListRemove(PathItemList *self, PathItem *item)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == item) {
        self->head = item->next;
    } else if (self->tail == item) {
        self->tail = self->head;
        while (self->tail->next != item)
            self->tail = self->tail->next;
        self->tail->next = NULL;
    } else {
        PathItem *before = self->head;
        while (before->next != item)
            before = before->next;
        before->next = item->next;
    }
    item->next = NULL;
}
}
