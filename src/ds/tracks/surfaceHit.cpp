/* surfaceHit.cpp: what a line, a ball or a point meets on the track.
   The track is cut into areas; areaTreeFind and its like say which of them lie near. An area keeps its triangles in
   groups, and with each group and each triangle a word of cells: the area's box is cut into 16 slices along x and 8 along
   z and y, and a bit stands for each slice the triangle touches. Three tests, each dearer than the one before, throw out
   what cannot be hit: the cells, the box round the triangle, the triangle itself. A list of hits (SurfaceHits) keeps the
   nearest ones in order. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "surface.h"

#define WHEN_NEVER 0x7FFFFFFFFFFFFFFFLL
#define FX32_LEAST ((fx32) 0x80000000)

/* the lists as they lie on the stack */
typedef struct { s32 max, count; AreaHit hit[32]; } AreaHits32;
typedef struct { s32 max, count; AreaHit hit[8]; } AreaHits8;

s32 areaTreeFind(AreaTree *self, const Vec *a, const Vec *b, AreaHits *hits);
s32 areaTreeFindNearLine(AreaTree *self, const Vec *a, const Vec *b, fx32 radius, AreaHits *hits);
s32 areaTreeFindNear(AreaTree *self, const Vec *at, fx32 radius, AreaHits *hits);
u16 *trackFileGetTextureFlags(void *file, s32 texture);
fx32 triangleGetNearest(const Vec *corners, const Vec *at, Vec *nearest);    /* squared, from a triangle's sides */
void hitMeshesRay(const Ray *ray, SurfaceHits *hits);                  /* adds what stands on the track */
void hitMeshesBall(const Ball *ball, SurfaceHits *hits);
u32 spanGetCells16(fx32 from, fx32 to, fx32 start, fx32 size);           /* the slices from one place to another, of 16 */
u32 spanGetCells8(fx32 from, fx32 to, fx32 start, fx32 size);           /* the same of 8 */
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
void vecScale(fx32 s, const Vec *v, Vec *out);
fx32 vecDotFx16(const Vec *a, const Vec16 *b);
void vecMinMax(const Vec *a, const Vec *b, Vec *min, Vec *max);
void vecZero(Vec *v);
BOOL surfaceTestGround(u32 flags);

void areaRayToLocal(const Area *self, const Ray *ray, Ray *out);
void areaBallToLocal(const Area *self, const Ball *ball, Ball *out);
u32 areaRayCells(const Area *self, const Ray *ray, Box *out);
u32 areaBallCells(const Area *self, const Ball *ball, Box *out);
s32 areaTreeHitBall(AreaTree *self, const Ball *ball, SurfaceHits *hits);
BOOL areaTreeIsClearOf(AreaTree *self, const Vec *from, const Vec *to, SurfaceTest wanted);
u32 surfaceHitsFlags(const SurfaceHits *self);
SurfaceHit *surfaceHitsAdd(SurfaceHits *self, const Triangle *triangle, s64 when, Area *area, u32 flags, u32 cells);
void surfaceHitsInit(SurfaceHits *self, s32 max, SurfaceTest wanted);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void vecSet64(Vec *v, fx16 x, fx16 y, fx16 z) {
    v->x = x << 6;
    v->y = y << 6;
    v->z = z << 6;
}

static inline void vecTimes64(Vec *v) {
    v->x <<= 6;
    v->y <<= 6;
    v->z <<= 6;
}

static inline const Vec16 *triangleCorner(const Triangle *self, const Vec16 *corners, s32 which) {
    return &corners[self->corners >> which * 10 & 0x3FF];
}

#pragma thumb off

/* Do two words of cells, put together by and, share one along each axis? These few instructions were written in assembly. */
#ifndef DS_NO_ASM

static inline BOOL cellsMeet(register u32 both) {
    register BOOL meet;
    asm {
        tst both, #0xFF
        tstne both, #0xFF00
        movnes both, both, lsr #16
        moveqs both, #0
        movne meet, #1
        moveq meet, #0
    }
    return meet;
}

static inline BOOL groupCellsMeet(register u32 cells, register u32 others) {
    register BOOL meet;
    asm {
        mov meet, #1
        and cells, cells, others
        tst cells, #0xFF
        tstne cells, #0xFF00
        movnes cells, cells, lsr #16
        moveqs cells, #0
        moveq meet, #0
    }
    return meet;
}

#else

static inline BOOL cellsMeet(u32 both) {
    return (both & 0xFF) && (both & 0xFF00) && (both >> 16);
}

static inline BOOL groupCellsMeet(u32 a, u32 b) {
    return cellsMeet(a & b);
}

#endif

#ifndef DS_NO_ASM

/* @implements itcm:01FF84FC ds triangleHolds
   does the point lie in the triangle, seen along the axis the triangle faces? */
asm BOOL triangleHolds(const Triangle *self, const Vec16 *corners, const Vec *point) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    ldr r6, [r0, #8]
    mov r8, #0
    mov r3, r6, lsr #30
    cmp r3, #1
    mov r9, #4
    movlt r8, #2
    movgt r9, #2
    ldr r3, =0x3FF
    ldrh r0, [r0]
    mov r5, #6
    tst r0, #1
    and r4, r3, r6
    smlabbeq r10, r4, r5, r1
    smlabbne r12, r4, r5, r1
    and r4, r3, r6, lsr #10
    smlabb r11, r4, r5, r1
    and r4, r3, r6, lsr #20
    smlabbeq r12, r4, r5, r1
    smlabbne r10, r4, r5, r1
    ldr r0, [r2, r8, lsl #1]
    ldr r1, [r2, r9, lsl #1]
    ldrsh r4, [r11, r9]
    ldrsh r5, [r10, r9]
    ldrsh r2, [r11, r8]
    ldrsh r3, [r10, r8]
    mov r2, r2, lsl #6
    mov r4, r4, lsl #6
    sub r3, r2, r3, lsl #6
    sub r5, r4, r5, lsl #6
    rsb r2, r0, r2
    sub r4, r1, r4
    smull r6, r7, r4, r3
    smlals r6, r7, r2, r5
    bmi done
    ldrsh r4, [r12, r9]
    ldrsh r5, [r11, r9]
    ldrsh r2, [r12, r8]
    ldrsh r3, [r11, r8]
    mov r2, r2, lsl #6
    mov r4, r4, lsl #6
    sub r3, r2, r3, lsl #6
    sub r5, r4, r5, lsl #6
    rsb r2, r0, r2
    sub r4, r1, r4
    smull r6, r7, r4, r3
    smlals r6, r7, r2, r5
    bmi done
    ldrsh r4, [r10, r9]
    ldrsh r5, [r12, r9]
    ldrsh r2, [r10, r8]
    ldrsh r3, [r12, r8]
    mov r2, r2, lsl #6
    mov r4, r4, lsl #6
    sub r3, r2, r3, lsl #6
    sub r5, r4, r5, lsl #6
    rsb r2, r0, r2
    sub r4, r1, r4
    smull r6, r7, r4, r3
    smlals r6, r7, r2, r5
    mov r0, #1
done:
    movmi r0, #0
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    bx lr
}

/* @implements itcm:01FF8600 ds triangleTouchesBox
   does the box round the triangle share a place with the box? */
asm BOOL triangleTouchesBox(const Triangle *self, const Vec16 *corners, const Box *box) {
    stmdb sp!, {r4, r5, r6, r7, r8}
    ldr r0, [r0, #8]
    mov r3, #1024
    sub r3, r3, #1
    mov r4, #6
    and r5, r3, r0
    smlabb r6, r4, r5, r1
    and r5, r3, r0, lsr #10
    smlabb r7, r4, r5, r1
    and r5, r3, r0, lsr #20
    smlabb r8, r4, r5, r1
    mov r1, #2
axis:
    ldrsh r3, [r6], #2
    ldrsh r4, [r7], #2
    ldrsh r5, [r8], #2
    cmp r3, r4
    eorgt r3, r3, r4
    eorgt r4, r4, r3
    eorgt r3, r3, r4
    cmp r3, r5
    movgt r3, r5
    cmp r4, r5
    movlt r4, r5
    ldr r0, [r2, #12]
    ldr r5, [r2]
    add r2, r2, #4
    mov r4, r4, lsl #6
    cmp r0, r3, lsl #6
    cmpge r4, r5
    subges r1, r1, #1
    bge axis
    rsbs r0, r1, #0
    movmi r0, #0
    ldmia sp!, {r4, r5, r6, r7, r8}
    bx lr
}

#else

BOOL triangleHolds(const Triangle *self, const Vec16 *corners, const Vec *point) {
    s32 axis = self->corners >> 30;
    s32 u = axis == 0 ? 1 : 0;
    s32 v = axis > 1 ? 1 : 2;
    const fx16 *corner[4];
    fx32 pu = ((const fx32 *) point)[u], pv = ((const fx32 *) point)[v];
    s32 i;
    corner[self->texture & 1 ? 2 : 0] = &triangleCorner(self, corners, 0)->x;
    corner[1] = &triangleCorner(self, corners, 1)->x;
    corner[self->texture & 1 ? 0 : 2] = &triangleCorner(self, corners, 2)->x;
    corner[3] = corner[0];
    for (i = 0; i < 3; i++) {
        fx32 bu = corner[i + 1][u] << 6, bv = corner[i + 1][v] << 6;
        if ((s64) (pv - bv) * (bu - (corner[i][u] << 6)) + (s64) (bu - pu) * (bv - (corner[i][v] << 6)) < 0)
            return FALSE;
    }
    return TRUE;
}

BOOL triangleTouchesBox(const Triangle *self, const Vec16 *corners, const Box *box) {
    const fx16 *a = &triangleCorner(self, corners, 0)->x;
    const fx16 *b = &triangleCorner(self, corners, 1)->x;
    const fx16 *c = &triangleCorner(self, corners, 2)->x;
    s32 i;
    for (i = 0; i < 3; i++) {
        s32 low = a[i] < b[i] ? a[i] : b[i], high = a[i] > b[i] ? a[i] : b[i];
        if (c[i] < low)
            low = c[i];
        if (c[i] > high)
            high = c[i];
        if ((&box->max.x)[i] < low << 6 || high << 6 < (&box->min.x)[i])
            return FALSE;
    }
    return TRUE;
}

#endif

/* @implements itcm:01FF868C ds triangleIsNear
   is the triangle within the radius of the point, or the point deep behind it? A mistake of the game: the second and
   third corner are multiplied by 64 before they are fetched and not after, so the distance from the sides is wrong */
BOOL triangleIsNear(const Triangle *self, const Vec16 *corners, const Vec *at, fx32 radius) {
    Vec normal, on;
    Vec corner[3];
    const Vec16 *c;
    fx32 away;

    normal.x = self->normal.x;
    normal.y = self->normal.y;
    normal.z = self->normal.z;
    c = &corners[self->corners & 0x3FF];
    vecSet64(&corner[0], c->x, c->y, c->z);
    away = VEC_DotProduct(at, &normal) - VEC_DotProduct(&corner[0], &normal);
    if (away > radius)
        return FALSE;
    VEC_MultAdd(-away, &normal, at, &on);
    if (triangleHolds(self, corners, &on))
        return TRUE;
    vecTimes64(&corner[1]);
    vecTimes64(&corner[2]);
    c = &corners[self->corners >> 10 & 0x3FF];
    vecSet(&corner[1], c->x, c->y, c->z);
    c = &corners[self->corners >> 20 & 0x3FF];
    vecSet(&corner[2], c->x, c->y, c->z);
    return triangleGetNearest(corner, at, NULL) <= FX_MUL(radius, radius);
}

/* @implements itcm:01FF8838 ds triangleHitByBall
   when does the ball first touch the triangle on its way? The way is halved until the place is found; the answer is the last
   part known to be free, and the search gives up when half of the whole way touches nothing */
BOOL triangleHitByBall(const Triangle *self, const Vec16 *corners, const Ball *ball, s64 *when) {
    Vec normal;
    Vec corner[3];
    Vec at;
    const Vec16 *c;
    fx32 plane, reach;
    fx32 low, high, free;
    fx32 middle;
    s32 steps;

    normal.x = self->normal.x;
    normal.y = self->normal.y;
    normal.z = self->normal.z;
    if (VEC_DotProduct(&ball->way, &normal) >= 0)
        return FALSE;
    c = &corners[self->corners & 0x3FF];
    vecSet64(&corner[0], c->x, c->y, c->z);
    plane = VEC_DotProduct(&corner[0], &normal);
    if (VEC_DotProduct(&ball->from, &normal) - plane < 0)
        return FALSE;
    if (VEC_DotProduct(&ball->to, &normal) - plane > ball->radius)
        return FALSE;
    c = &corners[self->corners >> 10 & 0x3FF];
    vecSet(&corner[1], c->x, c->y, c->z);
    c = &corners[self->corners >> 20 & 0x3FF];
    vecSet(&corner[2], c->x, c->y, c->z);
    vecTimes64(&corner[1]);
    vecTimes64(&corner[2]);
    reach = FX_MUL(ball->radius, ball->radius);
    low = 0;
    high = 0x2000;
    free = FX32_LEAST;
    steps = 0;
    for (;;) {
        BOOL touches = FALSE;
        middle = low + high >> 1;
        if (middle == low || steps > 16)
            break;
        VEC_MultAdd(middle, &ball->way, &ball->from, &at);
        if (VEC_DotProduct(&at, &normal) - plane <= ball->radius) {
            if (triangleHolds(self, corners, &at) || triangleGetNearest(corner, &at, NULL) <= reach)
                touches = TRUE;
        }
        if (touches) {
            high = middle;
            free = low;
        } else if (free == FX32_LEAST) {
            if (middle == 0x800)
                break;
            high = middle;
        } else {
            low = middle;
        }
        steps++;
    }
    if (free <= FX32_LEAST)
        return FALSE;
    *when = (s64) free << 20;
    return TRUE;
}

/* @implements itcm:01FF8ACC ds triangleHitByRay
   only from its front; when is the part of the ray before it */
BOOL triangleHitByRay(const Triangle *self, const Vec16 *corners, const Ray *ray, s64 *when) {
    Vec corner, at;
    const Vec16 *c;
    fx32 along, plane;
    s64 part;

    along = vecDotFx16(&ray->way, &self->normal);
    if (along >= 0)
        return FALSE;
    c = &corners[self->corners & 0x3FF];
    corner.x = c->x << 6;
    corner.y = c->y << 6;
    corner.z = c->z << 6;
    plane = vecDotFx16(&corner, &self->normal);
    fx32 away = plane - vecDotFx16(&ray->from, &self->normal);
    if (away > 0)
        return FALSE;
    FX_DivAsync(away, along);
    if (vecDotFx16(&ray->to, &self->normal) - plane > 0)
        return FALSE;
    part = FX_GetDivResultFx64c();
    vecMultAdd64(part, &ray->way, &ray->from, &at);
    if (triangleHolds(self, corners, &at)) {
        *when = part;
        return TRUE;
    }
    return FALSE;
}

/* @draft itcm:01FF8BE0 ds areaHitRay
   adds the area's triangles that the ray meets; returns how many hits the list holds then */
s32 areaHitRay(Area *self, const Ray *ray, SurfaceHits *hits) {
    Ray local;
    Box box;
    s64 when;
    s32 corners;
    const TriangleGroup *group, *lastGroup;
    const Triangle *triangles;
    const u32 *cells;
    u32 near;

    areaRayToLocal(self, ray, &local);
    near = areaRayCells(self, &local, &box);
    group = self->group;
    lastGroup = group + self->groupCount;
    triangles = (const Triangle *) ((u8 *) self + self->triangles);
    cells = (const u32 *) ((u8 *) self + self->cells);
    corners = self->corners;
    while (group < lastGroup) {
        const Triangle *triangle, *last;
        const u32 *cell;
        if (!hits->wanted(group->flags)) {
            group++;
            continue;
        }
        if (!groupCellsMeet(group->cells, near)) {
            group++;
            continue;
        }
        triangle = triangles + group->first;
        last = triangle + group->count;
        cell = cells + group->first;
        for (; triangle < last; triangle++, cell++) {
            SurfaceHit *hit;
            if (!cellsMeet(*cell & near))
                continue;
            if (!triangleTouchesBox(triangle, (const Vec16 *) ((u8 *) self + corners), &box))
                continue;
            if (!triangleHitByRay(triangle, (const Vec16 *) ((u8 *) self + corners), &local, &when))
                continue;
            hit = surfaceHitsAdd(hits, triangle, when, self, group->flags, *cell);
            if (hit) {
                hit->line[0] = ray->from;
                hit->line[1] = ray->to;
            }
        }
        group++;
    }
    return hits->count;
}

/* @implements itcm:01FF8D9C ds areaHitBall */
s32 areaHitBall(Area *self, const Ball *ball, SurfaceHits *hits) {
    Ball local;
    Box box;
    s64 when;
    s32 corners;
    const TriangleGroup *group;
    const Triangle *triangles;
    const TriangleGroup *lastGroup;
    const u32 *cells;
    u32 near;

    areaBallToLocal(self, ball, &local);
    near = areaBallCells(self, &local, &box);
    group = self->group;
    triangles = (const Triangle *) ((u8 *) self + self->triangles);
    lastGroup = group + self->groupCount;
    cells = (const u32 *) ((u8 *) self + self->cells);
    corners = self->corners;
    for (; group < lastGroup; group++) {
        const Triangle *triangle, *last;
        const u32 *cell;
        if (!hits->wanted(group->flags))
            continue;
        if (!groupCellsMeet(group->cells, near))
            continue;
        triangle = triangles + group->first;
        last = triangle + group->count;
        cell = cells + group->first;
        for (; triangle < last; triangle++, cell++) {
            SurfaceHit *hit;
            if (!cellsMeet(*cell & near))
                continue;
            if (!triangleTouchesBox(triangle, (const Vec16 *) ((u8 *) self + corners), &box))
                continue;
            if (!triangleHitByBall(triangle, (const Vec16 *) ((u8 *) self + corners), &local, &when))
                continue;
            hit = surfaceHitsAdd(hits, triangle, when, self, group->flags, *cell);
            if (hit) {
                hit->line[0] = ball->from;
                hit->line[1] = ball->to;
            }
        }
    }
    return hits->count;
}

/* @draft itcm:01FF8F50 ds surfaceHitsRepeat
   does the new ray meet the same triangles as the old one, in the same order? Then their times are made new and the
   search of the tree is spared. The area seen last is compared before it was ever set, a mistake without harm */
BOOL surfaceHitsRepeat(const Ray *ray, SurfaceHits *self) {
    Ray local;
    Area *area;
    const Vec16 *corners;
    SurfaceHit *hit;
    s32 i;

    self->nearest = WHEN_NEVER;
    for (i = 0; i < self->count; i++) {
        hit = &self->hit[i];
        if (hit->area == NULL)
            break;
        if (hit->area != area) {
            area = hit->area;
            corners = (const Vec16 *) ((u8 *) area + area->corners);
            areaRayToLocal(area, ray, &local);
        }
        if (!cellsMeet(hit->cells & areaRayCells(area, &local, NULL)))
            break;
        if (!triangleHitByRay(hit->triangle, corners, &local, &hit->when))
            break;
        if (hit->when < self->nearest)
            self->nearest = hit->when;
        if (i != 0 && hit->when < self->hit[i - 1].when)
            break;
    }
    if (i != 0 && i == self->count)
        return TRUE;
    return FALSE;
}

/* the smaller functions stay calls in these */
#pragma dont_inline on

/* @implements itcm:01FF9098 ds areaTreeHitRay
   everything wanted that the ray meets, track and what stands on it; returns how many */
s32 areaTreeHitRay(AreaTree *self, const Ray *ray, SurfaceHits *hits) {
    AreaHits32 near;
    s32 i;

    if (!surfaceHitsRepeat(ray, hits)) {
        near.max = 32;
        hits->count = 0;
        hits->nearest = WHEN_NEVER;
        areaTreeFind(self, &ray->from, &ray->to, (AreaHits *) &near);
        for (i = 0; i < near.count; i++)
            areaHitRay(near.hit[i].area, ray, hits);
    }
    hitMeshesRay(ray, hits);
    return hits->count;
}

/* @implements itcm:01FF9144 ds areaTreeHitRayTwice
   one ray and two lists that want different things, for the price of one search of the tree; flagsA and flagsB leave
   out the areas that have nothing of the kind */
void areaTreeHitRayTwice(AreaTree *self, const Ray *ray, SurfaceHits *hitsA, SurfaceHits *hitsB, u32 flagsA, u32 flagsB) {
    AreaHits32 near;
    BOOL sameA = surfaceHitsRepeat(ray, hitsA);
    BOOL sameB = surfaceHitsRepeat(ray, hitsB);

    if (!sameA || !sameB) {
        near.max = 32;
        areaTreeFind(self, &ray->from, &ray->to, (AreaHits *) &near);
        if (!sameA) {
            hitsA->count = 0;
            hitsA->nearest = WHEN_NEVER;
            for (s32 i = 0; i < near.count; i++) {
                Area *area = near.hit[i].area;
                if (flagsA & area->flags)
                    areaHitRay(area, ray, hitsA);
            }
        }
        if (!sameB) {
            hitsB->count = 0;
            hitsB->nearest = WHEN_NEVER;
            for (s32 i = 0; i < near.count; i++) {
                Area *area = near.hit[i].area;
                if (flagsB & area->flags)
                    areaHitRay(area, ray, hitsB);
            }
        }
    }
    hitMeshesRay(ray, hitsA);
    hitMeshesRay(ray, hitsB);
}

#pragma dont_inline off

/* @implements itcm:01FF928C ds surfaceTestAny */
BOOL surfaceTestAny(u32 flags) {
    return TRUE;
}

/* @implements itcm:01FF9294 ds areaTreeHitLine */
s32 areaTreeHitLine(AreaTree *self, const Vec *from, const Vec *to, SurfaceHits *hits) {
    Ray ray;

    ray.from = *from;
    ray.to = *to;
    VEC_Subtract(&ray.to, &ray.from, &ray.way);
    return areaTreeHitRay(self, &ray, hits);
}

/* @implements itcm:01FF92FC ds areaTreeFindGround
   the ground below a point, up to 10 down. on gets the place on it and a little above, normal and flags what it is
   like; each may be NULL, and hits too, which can be kept for the next search */
BOOL areaTreeFindGround(AreaTree *self, const Vec *at, Vec *on, Vec *normal, u32 *flags, SurfaceHits *hits) {
    SurfaceHits own;
    Ray ray;
    Vec up;

    if (hits == NULL) {
        hits = &own;
        surfaceHitsInit(hits, 1, surfaceTestGround);
    }
    ray.from = *at;
    ray.to = ray.from;
    ray.to.y -= 0xA000;
    VEC_Subtract(&ray.to, &ray.from, &ray.way);
    areaTreeHitRay(self, &ray, hits);
    if (hits->count > 0) {
        vecSet(&up, hits->hit[0].normal.x, hits->hit[0].normal.y, hits->hit[0].normal.z);
        if (on) {
            vecMultAdd64(hits->nearest, &ray.way, &ray.from, on);
            VEC_MultAdd(8, &up, on, on);
        }
        if (normal)
            *normal = up;
        if (flags)
            *flags = surfaceHitsFlags(hits);
        return TRUE;
    }
    hits->count = 0;
    return FALSE;
}

/* @implements itcm:01FF9430 ds areaTreeIsClear */
BOOL areaTreeIsClear(AreaTree *self, const Vec *from, const Vec *to) {
    return areaTreeIsClearOf(self, from, to, NULL);
}

/* @implements itcm:01FF9440 ds areaTreeIsClearOf
   is there nothing of the wanted kind between two places? */
BOOL areaTreeIsClearOf(AreaTree *self, const Vec *from, const Vec *to, SurfaceTest wanted) {
    SurfaceHits hits;
    Ray ray;

    surfaceHitsInit(&hits, 1, wanted);
    ray.from = *from;
    ray.to = *to;
    VEC_Subtract(&ray.to, &ray.from, &ray.way);
    areaTreeHitRay(self, &ray, &hits);
    return hits.count == 0;
}

/* @implements itcm:01FF94CC ds areaTreeCollectNear
   collects the triangles near a point, in no order and without their times: only triangle, area and count are set.
   With rough their boxes alone are tried. A mistake of the game: the exact test gets the point as it lies on the track
   and the corners as they lie in the area */
s32 areaTreeCollectNear(AreaTree *self, const Vec *at, fx32 radius, SurfaceHits *hits, u8 rough) {
    AreaHits8 near;
    Ball ball, local;
    Box box;
    s32 i;

    near.max = 8;
    ball.from = *at;
    ball.to = ball.from;
    ball.radius = radius;
    vecZero(&ball.way);
    hits->count = 0;
    areaTreeFindNear(self, at, radius, (AreaHits *) &near);
    for (i = 0; i < near.count; i++) {
        s32 corners;
        u32 touched;
        Area *area = near.hit[i].area;
        const TriangleGroup *group, *lastGroup;
        const Triangle *triangles;
        const u32 *cells;

        areaBallToLocal(area, &ball, &local);
        touched = areaBallCells(area, &local, &box);
        group = area->group;
        lastGroup = group + area->groupCount;
        triangles = (const Triangle *) ((u8 *) area + area->triangles);
        cells = (const u32 *) ((u8 *) area + area->cells);
        corners = area->corners;
        for (; group < lastGroup; group++) {
            const Triangle *triangle, *last;
            const u32 *cell;
            if (!hits->wanted(group->flags))
                continue;
            if (!cellsMeet(group->cells & touched))
                continue;
            triangle = triangles + group->first;
            last = triangle + group->count;
            cell = cells + group->first;
            for (; triangle < last; triangle++, cell++) {
                if (!cellsMeet(*cell & touched))
                    continue;
                if (!triangleTouchesBox(triangle, (const Vec16 *) ((u8 *) area + corners), &box))
                    continue;
                if (!rough && !triangleIsNear(triangle, (const Vec16 *) ((u8 *) area + corners), &ball.from, ball.radius))
                    continue;
                hits->hit[hits->count].triangle = triangle;
                hits->hit[hits->count].area = area;
                hits->count++;
                if (hits->count >= hits->max)
                    goto full;
            }
        }
    }
full:
    return hits->count;
}

#pragma dont_inline on

/* @implements itcm:01FF9718 ds areaTreeHitBall */
s32 areaTreeHitBall(AreaTree *self, const Ball *ball, SurfaceHits *hits) {
    AreaHits8 near;
    s32 i;

    near.max = 8;
    hits->count = 0;
    hits->nearest = WHEN_NEVER;
    areaTreeFindNearLine(self, &ball->from, &ball->to, ball->radius, (AreaHits *) &near);
    for (i = 0; i < near.count; i++)
        areaHitBall(near.hit[i].area, ball, hits);
    hitMeshesBall(ball, hits);
    return hits->count;
}


#pragma dont_inline off

/* @implements itcm:01FF97AC ds areaTreeHitBallLine */
s32 areaTreeHitBallLine(AreaTree *self, const Vec *from, const Vec *to, fx32 radius, SurfaceHits *hits) {
    Ball ball;

    ball.from = *from;
    ball.to = *to;
    ball.radius = radius;
    VEC_Subtract(to, from, &ball.way);
    return areaTreeHitBall(self, &ball, hits);
}

/* @implements itcm:01FF9810 ds areaRayToLocal */
void areaRayToLocal(const Area *self, const Ray *ray, Ray *out) {
    out->from.x = ray->from.x - self->origin.x;
    out->from.y = ray->from.y - self->origin.y;
    out->from.z = ray->from.z - self->origin.z;
    out->to.x = ray->to.x - self->origin.x;
    out->to.y = ray->to.y - self->origin.y;
    out->to.z = ray->to.z - self->origin.z;
    out->way = ray->way;
}

/* @implements itcm:01FF988C ds areaBallToLocal */
void areaBallToLocal(const Area *self, const Ball *ball, Ball *out) {
    out->from.x = ball->from.x - self->origin.x;
    out->from.y = ball->from.y - self->origin.y;
    out->from.z = ball->from.z - self->origin.z;
    out->to.x = ball->to.x - self->origin.x;
    out->to.y = ball->to.y - self->origin.y;
    out->to.z = ball->to.z - self->origin.z;
    out->way = ball->way;
    out->radius = ball->radius;
}

/* @implements itcm:01FF9910 ds areaRayCells
   the cells the ray's box touches, y in the low byte, z in the next, x above; out gets the box and may be NULL */
u32 areaRayCells(const Area *self, const Ray *ray, Box *out) {
    Box own;
    u32 x, y, z;

    if (out == NULL)
        out = &own;
    vecMinMax(&ray->from, &ray->to, &out->min, &out->max);
    x = spanGetCells16(out->min.x, out->max.x, self->gridMin.x, self->gridSize.x);
    y = spanGetCells8(out->min.y, out->max.y, self->gridMin.y, self->gridSize.y);
    z = spanGetCells8(out->min.z, out->max.z, self->gridMin.z, self->gridSize.z);
    return y | z << 8 | x << 16;
}

/* @implements itcm:01FF998C ds areaBallCells */
u32 areaBallCells(const Area *self, const Ball *ball, Box *out) {
    Box own;
    u32 x, y, z;

    if (out == NULL)
        out = &own;
    vecMinMax(&ball->from, &ball->to, &out->min, &out->max);
    out->min.x -= ball->radius;
    out->min.y -= ball->radius;
    out->min.z -= ball->radius;
    out->max.x += ball->radius;
    out->max.y += ball->radius;
    out->max.z += ball->radius;
    x = spanGetCells16(out->min.x, out->max.x, self->gridMin.x, self->gridSize.x);
    y = spanGetCells8(out->min.y, out->max.y, self->gridMin.y, self->gridSize.y);
    z = spanGetCells8(out->min.z, out->max.z, self->gridMin.z, self->gridSize.z);
    return y | z << 8 | x << 16;
}

/* @implements itcm:01FF9A6C ds areaTriangleCells
   the cells a triangle touches */
u32 areaTriangleCells(const Area *self, const Triangle *triangle, const Vec16 *corners) {
    Vec min, max, other;
    Vec corner[3];
    const Vec16 *c;
    u32 x, y, z;

    c = &corners[triangle->corners & 0x3FF];
    corner[0].x = c->x;
    corner[0].y = c->y;
    corner[0].z = c->z;
    c = &corners[triangle->corners >> 10 & 0x3FF];
    corner[1].x = c->x;
    corner[1].y = c->y;
    corner[1].z = c->z;
    c = &corners[triangle->corners >> 20 & 0x3FF];
    corner[2].x = c->x;
    corner[2].y = c->y;
    corner[2].z = c->z;
    vecMinMax(&corner[0], &corner[1], &min, &max);
    vecMinMax(&min, &corner[2], &min, &other);
    vecMinMax(&max, &corner[2], &other, &max);
    vecScale(64 * FX_ONE, &min, &min);
    vecScale(64 * FX_ONE, &max, &max);
    x = spanGetCells16(min.x, max.x, self->gridMin.x, self->gridSize.x);
    y = spanGetCells8(min.y, max.y, self->gridMin.y, self->gridSize.y);
    z = spanGetCells8(min.z, max.z, self->gridMin.z, self->gridSize.z);
    return y | z << 8 | x << 16;
}

/* @implements itcm:01FF9BAC ds surfaceHitsFlags
   the flags of all hits together */
u32 surfaceHitsFlags(const SurfaceHits *self) {
    u32 flags = 0;
    s32 i;

    for (i = 0; i < self->count; i++)
        flags |= self->hit[i].flags;
    return flags;
}

/* @implements itcm:01FF9BEC ds areaTreeTextureFlags
   the flags that go with the textures of all hits */
u32 areaTreeTextureFlags(AreaTree *self, const SurfaceHits *hits) {
    u32 flags = 0;
    s32 i;

    for (i = 0; i < hits->count; i++) {
        s32 texture = hits->hit[i].triangle->texture >> 1;
        if (texture != -1)
            flags |= *trackFileGetTextureFlags(self->file, texture);
    }
    return flags;
}

/* @implements itcm:01FF9C54 ds surfaceHitsAdd
   puts a hit in its place by its time; the last one falls out of a full list. Returns NULL when there was no place */
SurfaceHit *surfaceHitsAdd(SurfaceHits *self, const Triangle *triangle, s64 when, Area *area, u32 flags, u32 cells) {
    s32 i, j;

    for (i = 0; i < self->count; i++) {
        if (when < self->hit[i].when)
            break;
    }
    j = self->count;
    if (j >= self->max - 1)
        j = self->max - 1;
    for (; j > i; j--)
        self->hit[j] = self->hit[j - 1];
    if (when < self->nearest)
        self->nearest = when;
    if (i < self->max) {
        SurfaceHit *hit;
        self->hit[i].when = when;
        if (self->count < self->max)
            self->count++;
        self->hit[i].triangle = triangle;
        hit = &self->hit[i];
        hit->normal = triangle->normal;
        hit->area = area;
        hit->flags = flags;
        hit->cells = cells;
        return hit;
    }
    return NULL;
}

/* @implements itcm:01FF9DC0 ds surfaceHitsInit
   wanted chooses by the flags of a group; NULL takes all */
void surfaceHitsInit(SurfaceHits *self, s32 max, SurfaceTest wanted) {
    self->max = max;
    self->wanted = wanted ? wanted : surfaceTestAny;
    self->count = 0;
}

#pragma thumb on

/* @implements itcm:01FF9DE0 ds areaHitsAdd
   each area once */
void areaHitsAdd(AreaHits *self, Area *area, s32 number) {
    s32 i;

    for (i = 0; i < self->count; i++) {
        if (self->hit[i].area == area)
            return;
    }
    if (self->count < self->max) {
        self->hit[self->count].area = area;
        self->hit[self->count].number = number;
        self->count++;
    }
}

}
