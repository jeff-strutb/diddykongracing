/* dsground.c: the ground and the walls as the Nintendo DS game's racers meet them: lines let down and balls that
 * move, tried against the triangles of a track. After ../src/ds/tracks/surfaceHit.cpp and
 * ../src/ds/math/areaTree.cpp, with the same results. */
#include <math.h>
#include "dsdrive.h"

#define WHEN_NEVER 0x7FFFFFFFFFFFFFFFLL
#define FREE_NONE ((fx32) 0x80000000)
#define NEAR_RAY 32                     /* areas looked through */
#define NEAR_BALL 8

const DsGround *gDsGround;              /* of the level that is loaded */

typedef struct DsNear {
    s32 max;
    s32 count;
    const DsArea *area[NEAR_RAY];
} DsNear;

/* ---- what is wanted of the ground, by its flags ---- */

s32 dsWantAny(u32 flags) {
    return TRUE;
}

/* what a vehicle runs into: not the ground its wheels feel for, and not water */
s32 dsWantCar(u32 flags) {
    return !(flags & 0x20500);
}

s32 dsWantPlane(u32 flags) {
    return !(flags & 0xE0500);
}

s32 dsWantHover(u32 flags) {
    return !(flags & 0xA0500);
}

s32 dsWantWheel(u32 flags) {
    return (flags & DS_SURFACE_DRIVE) != 0;
}

s32 dsWantWater(u32 flags) {
    return (flags & DS_SURFACE_WATER) != 0;
}

s32 dsWantCeiling(u32 flags) {
    return (flags & DS_SURFACE_CEILING) != 0;
}

/* ---- the areas at a place ---- */

static void NearAdd(DsNear *near, const DsArea *area) {
    s32 i;

    for (i = 0; i < near->count; i++) {
        if (near->area[i] == area) {
            return;
        }
    }
    if (near->count < near->max) {
        near->area[near->count++] = area;
    }
}

static s32 AreaTouches(const DsArea *area, fx32 x1, fx32 x2, fx32 z1, fx32 z2) {
    return x2 >= area->min.x && x1 <= area->min.x + area->size.x && z2 >= area->min.z && z1 <= area->min.z + area->size.z;
}

/* goes down one branch of the tree, or both where the line cuts the rectangle, the one that has a first */
static void AreasFindIn(const s16 *p, const DsVec *a, const DsVec *b, DsNear *near) {
    const DsArea *area;
    s32 axis;
    s32 line;
    s32 skip;
    fx32 from;
    fx32 to;
    s32 i;

    for (;;) {
        axis = *p++;
        if (axis < 0) {
            break;
        }
        line = (s32) ((u32) (u16) p[0] << 16 | (u16) p[1]);
        skip = p[2];
        p += 3;
        from = axis == 0 ? a->x : a->z;
        to = axis == 0 ? b->x : b->z;
        if (from < line && to < line) {
            continue;
        }
        if (from >= line && to >= line) {
            p += skip;
        } else {
            AreasFindIn(from < line ? p : p + skip, a, b, near);
            AreasFindIn(from < line ? p + skip : p, a, b, near);
            return;
        }
    }
    for (i = 0; i < -axis; i++) {
        area = &gDsGround->areas[p[i]];
        if (AreaTouches(area, MIN(a->x, b->x), MAX(a->x, b->x), MIN(a->z, b->z), MAX(a->z, b->z))) {
            NearAdd(near, area);
        }
    }
}

static void AreasFind(const DsVec *a, const DsVec *b, DsNear *near) {
    const DsArea *area;
    s32 i;

    near->count = 0;
    if (gDsGround->tree != NULL) {
        AreasFindIn(gDsGround->tree, a, b, near);
        return;
    }
    for (i = 0; i < gDsGround->areaCount; i++) {
        area = &gDsGround->areas[i];
        if (AreaTouches(area, MIN(a->x, b->x), MAX(a->x, b->x), MIN(a->z, b->z), MAX(a->z, b->z))) {
            NearAdd(near, area);
        }
    }
}

/* for a ball: those that come within its radius of the rectangle over its way */
static void AreasFindNearIn(const s16 *p, const DsVec *a, const DsVec *b, fx32 radius, DsNear *near) {
    const DsArea *area;
    fx32 line;
    fx32 low;
    fx32 high;
    fx32 from;
    fx32 to;
    s32 axis;
    s32 skip;
    s32 i;

    for (;;) {
        axis = *p++;
        if (axis < 0) {
            break;
        }
        line = (s32) ((u32) (u16) p[0] << 16 | (u16) p[1]);
        skip = p[2];
        p += 3;
        from = axis == 0 ? a->x : a->z;
        to = axis == 0 ? b->x : b->z;
        low = MIN(from, to);
        high = MAX(from, to);
        if (line > high + radius) {
            continue;
        }
        if (line <= low - radius) {
            p += skip;
            continue;
        }
        AreasFindNearIn(low == from ? p : p + skip, a, b, radius, near);
        AreasFindNearIn(low == from ? p + skip : p, a, b, radius, near);
        return;
    }
    for (i = 0; i < -axis; i++) {
        area = &gDsGround->areas[p[i]];
        if (AreaTouches(area, MIN(a->x, b->x) - radius, MAX(a->x, b->x) + radius, MIN(a->z, b->z) - radius,
                        MAX(a->z, b->z) + radius)) {
            NearAdd(near, area);
        }
    }
}

static void AreasFindNear(const DsVec *a, const DsVec *b, fx32 radius, DsNear *near) {
    const DsArea *area;
    s32 i;

    near->count = 0;
    if (gDsGround->tree != NULL) {
        AreasFindNearIn(gDsGround->tree, a, b, radius, near);
        return;
    }
    for (i = 0; i < gDsGround->areaCount; i++) {
        area = &gDsGround->areas[i];
        if (AreaTouches(area, MIN(a->x, b->x) - radius, MAX(a->x, b->x) + radius, MIN(a->z, b->z) - radius,
                        MAX(a->z, b->z) + radius)) {
            NearAdd(near, area);
        }
    }
}

/* ---- the cells of an area: a bit for each part of its box that is touched ---- */

static u32 SpanCells(fx32 low, fx32 high, fx32 start, fx32 length, s32 shift) {
    u32 bits;
    fx32 cell;

    high -= start;
    if (high < 0) {
        return 0;
    }
    low = MAX(low - start, 0);
    if (low > length) {
        return 0;
    }
    high = MIN(high, length) - low;
    bits = 1;
    cell = 1 + (fx32) ((u32) length >> shift);
    while (low > cell) {
        low -= cell;
        bits <<= 1;
    }
    for (high -= cell - low; high >= 0; high -= cell) {
        bits |= bits << 1;
    }
    return bits;
}

u32 dsAreaCells(const DsArea *area, const DsBox *box) {
    u32 x;
    u32 y;
    u32 z;

    x = SpanCells(box->min.x, box->max.x, area->gridMin.x, area->gridSize.x, 4);
    y = SpanCells(box->min.y, box->max.y, area->gridMin.y, area->gridSize.y, 3);
    z = SpanCells(box->min.z, box->max.z, area->gridMin.z, area->gridSize.z, 3);
    return y | z << 8 | x << 16;
}

/* do two words of cells share one along each axis? */
static s32 CellsMeet(u32 both) {
    return (both & 0xFF) != 0 && (both & 0xFF00) != 0 && both >> 16 != 0;
}

static void WayBox(const DsVec *from, const DsVec *to, fx32 radius, DsBox *box) {
    dsVecSet(&box->min, MIN(from->x, to->x) - radius, MIN(from->y, to->y) - radius, MIN(from->z, to->z) - radius);
    dsVecSet(&box->max, MAX(from->x, to->x) + radius, MAX(from->y, to->y) + radius, MAX(from->z, to->z) + radius);
}

/* ---- one triangle ---- */

static void Corner(const DsArea *area, const DsTriangle *triangle, s32 which, DsVec *out) {
    const DsVec16 *c;

    c = &area->corners[triangle->corners[which]];
    dsVecSet(out, c->x * 64, c->y * 64, c->z * 64);
}

/* does the point lie in the triangle, seen along the axis the triangle faces? */
static s32 TriangleHolds(const DsTriangle *triangle, const DsVec *corner, const DsVec *point) {
    fx32 u[4];
    fx32 v[4];
    fx32 pointU;
    fx32 pointV;
    s32 at;
    s32 i;

    for (i = 0; i < 3; i++) {
        at = (triangle->texture & 1) && i != 1 ? 2 - i : i;
        u[at] = triangle->axis == 0 ? corner[i].y : corner[i].x;
        v[at] = triangle->axis > 1 ? corner[i].y : corner[i].z;
    }
    u[3] = u[0];
    v[3] = v[0];
    pointU = triangle->axis == 0 ? point->y : point->x;
    pointV = triangle->axis > 1 ? point->y : point->z;
    for (i = 0; i < 3; i++) {
        if ((s64) (pointV - v[i + 1]) * (u[i + 1] - u[i]) + (s64) (u[i + 1] - pointU) * (v[i + 1] - v[i]) < 0) {
            return FALSE;
        }
    }
    return TRUE;
}

static s32 TriangleTouchesBox(const DsArea *area, const DsTriangle *triangle, const DsBox *box) {
    const DsVec16 *a;
    const DsVec16 *b;
    const DsVec16 *c;

    a = &area->corners[triangle->corners[0]];
    b = &area->corners[triangle->corners[1]];
    c = &area->corners[triangle->corners[2]];
    return box->max.x >= MIN(MIN(a->x, b->x), c->x) * 64 && MAX(MAX(a->x, b->x), c->x) * 64 >= box->min.x
           && box->max.y >= MIN(MIN(a->y, b->y), c->y) * 64 && MAX(MAX(a->y, b->y), c->y) * 64 >= box->min.y
           && box->max.z >= MIN(MIN(a->z, b->z), c->z) * 64 && MAX(MAX(a->z, b->z), c->z) * 64 >= box->min.z;
}

/* the point of a line, from its start on along its way, that is nearest to another */
static void SegmentNearest(const DsVec *start, const DsVec *way, const DsVec *point, DsVec *out) {
    DsVec apart;
    fx32 length;
    fx32 part;

    part = 0;
    length = dsVecDot(way, way);
    if (length != 0) {
        dsVecSub(point, start, &apart);
        part = dsClamp(dsMulPart(dsVecDot(&apart, way), dsDivide64(FX_ONE, length)), 0, FX_ONE);
    }
    dsVecMulAdd(part, way, start, out);
}

/* how far the nearest point of the three sides is, squared */
static fx32 TriangleDistance(const DsVec *corner, const DsVec *point) {
    DsVec nearest;
    DsVec way;
    fx32 least;
    fx32 distance;
    s32 i;

    least = FX_MOST;
    for (i = 0; i < 3; i++) {
        dsVecSub(&corner[i == 0 ? 2 : i - 1], &corner[i], &way);
        SegmentNearest(&corner[i], &way, point, &nearest);
        distance = dsVecDistanceSquared(&nearest, point);
        if (distance < least) {
            least = distance;
        }
    }
    return least;
}

/* When does the ball first touch the triangle on its way? The way is halved until the place is found; the answer is
 * the last part known to be free, and the search gives up when half of the whole way touches nothing */
static s32 TriangleHitByBall(const DsArea *area, const DsTriangle *triangle, const DsBall *ball, s64 *when) {
    DsVec normal;
    DsVec corner[3];
    DsVec at;
    fx32 plane;
    fx32 reach;
    fx32 low;
    fx32 high;
    fx32 clear;
    fx32 middle;
    s32 steps;

    dsVecSet(&normal, triangle->normal.x, triangle->normal.y, triangle->normal.z);
    if (dsVecDot(&ball->way, &normal) >= 0) {
        return FALSE;
    }
    Corner(area, triangle, 0, &corner[0]);
    plane = dsVecDot(&corner[0], &normal);
    if (dsVecDot(&ball->from, &normal) - plane < 0 || dsVecDot(&ball->to, &normal) - plane > ball->radius) {
        return FALSE;
    }
    Corner(area, triangle, 1, &corner[1]);
    Corner(area, triangle, 2, &corner[2]);
    reach = dsMul(ball->radius, ball->radius);
    low = 0;
    high = 0x2000;
    clear = FREE_NONE;
    for (steps = 0; steps <= 16; steps++) {
        middle = (low + high) >> 1;
        if (middle == low) {
            break;
        }
        dsVecMulAdd(middle, &ball->way, &ball->from, &at);
        if (dsVecDot(&at, &normal) - plane <= ball->radius
            && (TriangleHolds(triangle, corner, &at) || TriangleDistance(corner, &at) <= reach)) {
            high = middle;
            clear = low;
        } else if (clear == FREE_NONE) {
            if (middle == 0x800) {
                break;
            }
            high = middle;
        } else {
            low = middle;
        }
    }
    if (clear == FREE_NONE) {
        return FALSE;
    }
    *when = (s64) clear << 20;
    return TRUE;
}

/* only from its front; when is the part of the ray before it */
static s32 TriangleHitByRay(const DsArea *area, const DsTriangle *triangle, const DsRay *ray, s64 *when) {
    DsVec corner[3];
    DsVec at;
    fx32 along;
    fx32 plane;
    fx32 away;
    s64 part;

    along = dsVecDot16(&ray->way, &triangle->normal);
    if (along >= 0) {
        return FALSE;
    }
    Corner(area, triangle, 0, &corner[0]);
    plane = dsVecDot16(&corner[0], &triangle->normal);
    away = plane - dsVecDot16(&ray->from, &triangle->normal);
    if (away > 0 || dsVecDot16(&ray->to, &triangle->normal) - plane > 0) {
        return FALSE;
    }
    part = dsDivide64(away, along);
    dsVecMulAddPart(part, &ray->way, &ray->from, &at);
    Corner(area, triangle, 1, &corner[1]);
    Corner(area, triangle, 2, &corner[2]);
    if (TriangleHolds(triangle, corner, &at)) {
        *when = part;
        return TRUE;
    }
    return FALSE;
}

/* ---- the list of what was hit ---- */

void dsHitsInit(DsHits *self, s32 max, DsSurfaceTest wanted) {
    self->max = max;
    self->wanted = wanted;
    self->count = 0;
}

/* puts a hit in its place by its time; the last one falls out of a full list. NULL: it is not in it */
static DsHit *HitsAdd(DsHits *self, const DsTriangle *triangle, s64 when, const DsArea *area, u32 flags, u32 cells, const DsVec *from,
                    const DsVec *to) {
    DsHit *hit;
    s32 i;
    s32 j;

    for (i = 0; i < self->count && when >= self->hit[i].when; i++) {
    }
    for (j = MIN(self->count, self->max - 1); j > i; j--) {
        self->hit[j] = self->hit[j - 1];
    }
    if (when < self->nearest) {
        self->nearest = when;
    }
    if (i >= self->max) {
        return NULL;
    }
    if (self->count < self->max) {
        self->count++;
    }
    hit = &self->hit[i];
    hit->when = when;
    hit->triangle = triangle;
    hit->normal = triangle->normal;
    hit->area = area;
    hit->flags = flags;
    hit->cells = cells;
    hit->line[0] = *from;
    hit->line[1] = *to;
    return hit;
}

/* the flags of all hits together */
u32 dsHitsFlags(const DsHits *self) {
    u32 flags;
    s32 i;

    flags = 0;
    for (i = 0; i < self->count; i++) {
        flags |= self->hit[i].flags;
    }
    return flags;
}

/* the flags that go with the textures of all hits */
u32 dsHitsTextureFlags(const DsHits *self) {
    u32 flags;
    s32 texture;
    s32 i;

    flags = 0;
    for (i = 0; i < self->count; i++) {
        texture = self->hit[i].triangle->texture >> 1;
        if (texture != -1) {
            flags |= gDsGround->textureFlags[texture];
        }
    }
    return flags;
}

/* ---- the searches ---- */

static void RayToLocal(const DsArea *area, const DsRay *ray, DsRay *out) {
    dsVecSub(&ray->from, &area->origin, &out->from);
    dsVecSub(&ray->to, &area->origin, &out->to);
    out->way = ray->way;
}

static void AreaHitRay(const DsArea *area, const DsRay *ray, DsHits *hits) {
    const DsTriangle *triangle;
    const DsGroup *group;
    DsRay local;
    DsBox box;
    s64 when;
    u32 near;
    s32 i;
    s32 j;

    RayToLocal(area, ray, &local);
    WayBox(&local.from, &local.to, 0, &box);
    near = dsAreaCells(area, &box);
    for (i = 0; i < area->groupCount; i++) {
        group = &area->groups[i];
        if (!hits->wanted(group->flags) || !CellsMeet(group->cells & near)) {
            continue;
        }
        for (j = group->first; j < group->first + group->count; j++) {
            triangle = &area->triangles[j];
            if (CellsMeet(area->cells[j] & near) && TriangleTouchesBox(area, triangle, &box)
                && TriangleHitByRay(area, triangle, &local, &when)) {
                HitsAdd(hits, triangle, when, area, group->flags, area->cells[j], &ray->from, &ray->to);
            }
        }
    }
}

static void AreaHitBall(const DsArea *area, const DsBall *ball, DsHits *hits) {
    const DsTriangle *triangle;
    const DsGroup *group;
    DsBall local;
    DsBox box;
    s64 when;
    u32 near;
    s32 i;
    s32 j;

    dsVecSub(&ball->from, &area->origin, &local.from);
    dsVecSub(&ball->to, &area->origin, &local.to);
    local.way = ball->way;
    local.radius = ball->radius;
    WayBox(&local.from, &local.to, local.radius, &box);
    near = dsAreaCells(area, &box);
    for (i = 0; i < area->groupCount; i++) {
        group = &area->groups[i];
        if (!hits->wanted(group->flags) || !CellsMeet(group->cells & near)) {
            continue;
        }
        for (j = group->first; j < group->first + group->count; j++) {
            triangle = &area->triangles[j];
            if (CellsMeet(area->cells[j] & near) && TriangleTouchesBox(area, triangle, &box)
                && TriangleHitByBall(area, triangle, &local, &when)) {
                HitsAdd(hits, triangle, when, area, group->flags, area->cells[j], &ball->from, &ball->to);
            }
        }
    }
}

/* Does the new ray meet the same triangles as the old one, in the same order? Then their times are made new and the
 * search of the tree is spared; what else lies there now is not seen, which counts where triangles lie on another */
static s32 HitsRepeat(const DsRay *ray, DsHits *self) {
    DsRay local;
    DsBox box;
    DsHit *hit;
    s32 i;

    self->nearest = WHEN_NEVER;
    for (i = 0; i < self->count; i++) {
        hit = &self->hit[i];
        if (hit->area == NULL) {
            break;
        }
        RayToLocal(hit->area, ray, &local);
        WayBox(&local.from, &local.to, 0, &box);
        if (!CellsMeet(hit->cells & dsAreaCells(hit->area, &box)) || !TriangleHitByRay(hit->area, hit->triangle, &local, &hit->when)) {
            break;
        }
        if (hit->when < self->nearest) {
            self->nearest = hit->when;
        }
        if (i != 0 && hit->when < self->hit[i - 1].when) {
            break;
        }
    }
    return i != 0 && i == self->count;
}

/* ---- what moves and can be hit (../src/ds/tracks/hitMesh.cpp): the line is brought into the thing's own space, its
 * start with the thing's old place and its end with the new one ---- */

static void SolidPlace(const DsMove *move, const DsVec *at, DsVec *out) {
    f32 x;
    f32 y;
    f32 z;

    x = at->x;
    y = at->y;
    z = at->z;
    dsVecSet(out, floorf(x * move->m[0][0] + y * move->m[1][0] + z * move->m[2][0] + move->m[3][0]),
             floorf(x * move->m[0][1] + y * move->m[1][1] + z * move->m[2][1] + move->m[3][1]),
             floorf(x * move->m[0][2] + y * move->m[1][2] + z * move->m[2][2] + move->m[3][2]));
}

/* the hit as the world sees it */
static void SolidHitOut(const DsSolid *solid, DsHit *hit, const DsVec *from, const DsVec *to) {
    DsMove turn;
    DsVec normal;

    SolidPlace(&solid->out, from, &hit->line[0]);
    SolidPlace(&solid->out, to, &hit->line[1]);
    turn = solid->out;
    turn.m[3][0] = turn.m[3][1] = turn.m[3][2] = 0.0f;
    dsVecSet(&normal, hit->normal.x, hit->normal.y, hit->normal.z);
    SolidPlace(&turn, &normal, &normal);
    dsVecNormalize(&normal, &normal);
    hit->normal = (DsVec16) { normal.x, normal.y, normal.z };
}

static s32 SolidIsNear(const DsSolid *solid, const DsVec *from, const DsVec *to, fx32 radius) {
    DsBox box;

    WayBox(from, to, radius, &box);
    return box.max.x >= solid->box.min.x && box.min.x <= solid->box.max.x && box.max.y >= solid->box.min.y
           && box.min.y <= solid->box.max.y && box.max.z >= solid->box.min.z && box.min.z <= solid->box.max.z;
}

static void SolidsHitRay(const DsRay *ray, DsHits *hits) {
    const DsSolid *solid;
    DsRay own;
    DsHit *hit;
    s64 when;
    s32 i;
    s32 j;

    for (i = 0; i < gDsSolidCount; i++) {
        solid = &gDsSolids[i];
        if (!SolidIsNear(solid, &ray->from, &ray->to, 0)) {
            continue;
        }
        SolidPlace(&solid->inBefore, &ray->from, &own.from);
        SolidPlace(&solid->in, &ray->to, &own.to);
        dsVecSub(&own.to, &own.from, &own.way);
        for (j = 0; j < solid->count; j++) {
            if (hits->wanted(solid->flags[j]) && TriangleHitByRay(&solid->area, &solid->area.triangles[j], &own, &when)) {
                hit = HitsAdd(hits, &solid->area.triangles[j], when, NULL, solid->flags[j], 0, &own.from, &own.to);
                if (hit != NULL) {
                    SolidHitOut(solid, hit, &own.from, &own.to);
                }
            }
        }
    }
}

static void SolidsHitBall(const DsBall *ball, DsHits *hits) {
    DsSolid *solid;
    DsBall own;
    DsHit *hit;
    s64 when;
    s32 i;
    s32 j;

    for (i = 0; i < gDsSolidCount; i++) {
        solid = &gDsSolids[i];
        if (!SolidIsNear(solid, &ball->from, &ball->to, ball->radius)) {
            continue;
        }
        SolidPlace(&solid->inBefore, &ball->from, &own.from);
        SolidPlace(&solid->in, &ball->to, &own.to);
        dsVecSub(&own.to, &own.from, &own.way);
        own.radius = dsMul(ball->radius, solid->shrink);
        for (j = 0; j < solid->count; j++) {
            if (hits->wanted(solid->flags[j]) && TriangleHitByBall(&solid->area, &solid->area.triangles[j], &own, &when)) {
                hit = HitsAdd(hits, &solid->area.triangles[j], when, NULL, solid->flags[j], 0, &own.from, &own.to);
                if (hit != NULL) {
                    SolidHitOut(solid, hit, &own.from, &own.to);
                    solid->isHit = TRUE;
                    dsVecSet(&solid->hitNormal, hit->normal.x, hit->normal.y, hit->normal.z);
                }
            }
        }
    }
}

/* everything wanted that the ray meets; returns how many */
s32 dsGroundHitRay(const DsRay *ray, DsHits *hits) {
    DsNear near;
    s32 i;

    if (!HitsRepeat(ray, hits)) {
        near.max = NEAR_RAY;
        hits->count = 0;
        hits->nearest = WHEN_NEVER;
        AreasFind(&ray->from, &ray->to, &near);
        for (i = 0; i < near.count; i++) {
            AreaHitRay(near.area[i], ray, hits);
        }
    }
    SolidsHitRay(ray, hits);
    return hits->count;
}

/* one ray for a list of its own; flags leaves out the areas that have nothing of the kind */
void dsGroundHitRayOf(const DsRay *ray, DsHits *hits, u32 flags) {
    DsNear near;
    s32 i;

    if (!HitsRepeat(ray, hits)) {
        near.max = NEAR_RAY;
        AreasFind(&ray->from, &ray->to, &near);
        hits->count = 0;
        hits->nearest = WHEN_NEVER;
        for (i = 0; i < near.count; i++) {
            if (flags & near.area[i]->flags) {
                AreaHitRay(near.area[i], ray, hits);
            }
        }
    }
    SolidsHitRay(ray, hits);
}

s32 dsGroundHitLine(const DsVec *from, const DsVec *to, DsHits *hits) {
    DsRay ray;

    ray.from = *from;
    ray.to = *to;
    dsVecSub(to, from, &ray.way);
    return dsGroundHitRay(&ray, hits);
}

s32 dsGroundHitBall(const DsVec *from, const DsVec *to, fx32 radius, DsHits *hits) {
    DsNear near;
    DsBall ball;
    s32 i;

    ball.from = *from;
    ball.to = *to;
    ball.radius = radius;
    dsVecSub(to, from, &ball.way);
    near.max = NEAR_BALL;
    hits->count = 0;
    hits->nearest = WHEN_NEVER;
    AreasFindNear(from, to, radius, &near);
    for (i = 0; i < near.count; i++) {
        AreaHitBall(near.area[i], &ball, hits);
    }
    SolidsHitBall(&ball, hits);
    return hits->count;
}
