/* hitMesh.cpp: a model that can be hit and that moves. Its faces stay as they were made; a ray or a ball is brought into the
   model's own space, with the old place of the model for the start and the new one for the end, and what it hits is brought back. */
#include "ds.h"
#include "nitro.h"
#include "model.h"

extern "C" {

typedef struct { Vec from, to; } HitWay;
typedef struct { Vec low, high; } HitBox;
typedef struct { Vec from, to, way; } HitRay;
typedef struct { Vec from, to, way; fx32 radius; } HitBall;
typedef struct { u8 f0[0x14]; } HitFace;

typedef struct Hit {
    HitFace *face;                  /* 0 */
    s32 f4;
    Vec16 normal;                   /* 8 */
    HitWay way;                     /* 10 */
    s64 time;                       /* 28: 32.32 */
    u32 surface;                    /* 30 */
    s32 f34;
} Hit;                              /* 0x38 */

typedef struct HitQuery {
    BOOL (*wanted)(u32 surface);    /* 0: which surfaces count; may be 0 */
} HitQuery;                         /* the hits lie behind it */

typedef struct HitGroup {
    u16 first, count;               /* 0, 2: faces */
    u32 surface;                    /* 4 */
    s32 f8;
    s16 node;                       /* C: of the model; -1 always there */
} HitGroup;                         /* 0x10 */

struct HitMesh : Model {
    u8 fresh : 1;                   /* 24: not placed yet */
    u8 whole : 1;                   /* the file names no parts to hit: all of it counts */
    Mtx43 matrix;                   /* 28 */
    Mtx43 inverse;                  /* 58 */
    Mtx43 oldMatrix;                /* 88 */
    Mtx43 oldInverse;               /* B8 */
    HitBox own;                     /* E8: in its own space */
    HitBox box;                     /* 100: round both its places */
    u8 pad118[0x10];
    fx32 inverseScale;              /* 128 */
    s16 faceCount, vertexCount;     /* 12C, 12E */
    HitFace *faces;                 /* 130 */
    Vec16 *vertices;                /* 134 */
    HitGroup *groups;               /* 138 */
    s16 groupCount;                 /* 13C */
    u8 hit;                         /* 13E */
    Hit last;                       /* 140 */
    s32 rider[4];                   /* 178: who hit it */
};

extern struct { s16 count; s32 rider[4]; } gHitMeshes;          /* the meshes placed, and who asks at the moment */

BOOL triangleHitByBall(HitFace *face, Vec16 *vertices, HitBall *ball, s64 *time);
BOOL triangleHitByRay(HitFace *face, Vec16 *vertices, HitRay *ray, s64 *time);
Hit *surfaceHitsAdd(HitQuery *query, HitFace *face, s64 time, s32 a, u32 surface, s32 b);
BOOL boxesMeet(HitBox *a, const HitBox *b);
void boxMove(HitBox *box, HitBox *out, Mtx43 *m);
void boxJoin(HitBox *a, HitBox *b, HitBox *out);
void hitMeshesAdd(HitMesh *self);
void objectFree(void *p);
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order);

static inline void surfaceChange(u32 *surface, u32 off, u32 on)
{
    *surface &= ~off;
    *surface |= on;
}

/* @implements main:020117A8 ds hitMeshSurface
   the surface a part of the file with these flags has */
u32 hitMeshSurface(HitMesh *self, u32 flags)
{
    u32 surface;

    if (self->whole)
        return 0x10004;
    surface = 0x10400;
    if (flags & 0x10)
        surfaceChange(&surface, 0x400, 4);
    return surface;
}

/* @implements main:020117D4 ds hitMeshDestroy */
void hitMeshDestroy(HitMesh *self)
{
    modelDestroy(self);
    if (self->faces != NULL)
        objectFree(self->faces);
    if (self->vertices != NULL)
        objectFree(self->vertices);
    if (self->groups != NULL)
        objectFree(self->groups);
}

/* @implements main:02011808 ds hitMeshPlace
   puts it at a new place, keeps the one before, and makes the box round the way between them */
void hitMeshPlace(HitMesh *self, const Vec *scale, const Vec *angle, const Vec *pos)
{
    HitBox before, now;
    Mtx43 m;

    self->oldMatrix = self->matrix;
    self->oldInverse = self->inverse;
    mtx43FromParts(&self->matrix, scale, angle, pos, 3);
    MTX_Inverse43(&self->matrix, &self->inverse);
    if (self->fresh) {
        self->oldMatrix = self->matrix;
        self->oldInverse = self->inverse;
        self->fresh = 0;
    }
    self->inverseScale = FX_ONE;
    if (scale->x != FX_ONE)
        self->inverseScale = FX_Inv(scale->x);
    MTX_ScaleApply43(&self->oldMatrix, &m, 0x40000, 0x40000, 0x40000);
    boxMove(&self->own, &before, &m);
    MTX_ScaleApply43(&self->matrix, &m, 0x40000, 0x40000, 0x40000);
    boxMove(&self->own, &now, &m);
    boxJoin(&before, &now, &self->box);
    hitMeshesAdd(self);
}

/* @implements main:02011904 ds hitMeshRay
   adds all that a ray hits to the query */
void hitMeshRay(HitMesh *self, HitRay *ray, const HitBox *box, HitQuery *query)
{
    HitRay own;
    Vec normal;
    s64 time;

    if (boxesMeet(&self->box, box)) {
        MTX_MultVec43(&ray->from, &self->oldInverse, &own.from);
        MTX_MultVec43(&ray->to, &self->inverse, &own.to);
        VEC_Subtract(&own.to, &own.from, &own.way);
        for (s32 i = 0; i < self->groupCount; i++) {
            s32 face, end;

            if (self->groups[i].node != -1 && !modelPartIsShown(self, self->groups[i].node))
                continue;
            if (query->wanted != NULL && !query->wanted(self->groups[i].surface))
                continue;
            face = self->groups[i].first;
            end = face + self->groups[i].count;
            for (; face < end; face++) {
                Hit *hit;

                if (!triangleHitByRay(&self->faces[face], self->vertices, &own, &time))
                    continue;
                hit = surfaceHitsAdd(query, &self->faces[face], time, 0, self->groups[i].surface, -1);
                if (hit != NULL) {
                    MTX_MultVec43(&own.from, &self->matrix, &hit->way.from);
                    MTX_MultVec43(&own.to, &self->matrix, &hit->way.to);
                    normal.x = hit->normal.x;
                    normal.y = hit->normal.y;
                    normal.z = hit->normal.z;
                    MTX_MultVec33(&normal, (Mtx33 *) &self->matrix, &normal);
                    VEC_Normalize(&normal, &normal);
                    hit->normal.x = normal.x;
                    hit->normal.y = normal.y;
                    hit->normal.z = normal.z;
                }
            }
        }
    }
}

/* @implements main:02011A70 ds hitMeshBall
   the same for a ball; it also remembers its last hit and who made it */
void hitMeshBall(HitMesh *self, HitBall *ball, const HitBox *box, HitQuery *query)
{
    HitBall own;
    Vec normal;
    s64 time;

    if (boxesMeet(&self->box, box)) {
        MTX_MultVec43(&ball->from, &self->oldInverse, &own.from);
        MTX_MultVec43(&ball->to, &self->inverse, &own.to);
        VEC_Subtract(&own.to, &own.from, &own.way);
        own.radius = FX_MulFunc(ball->radius, self->inverseScale);
        for (s32 i = 0; i < self->groupCount; i++) {
            s32 face, end;

            if (self->groups[i].node != -1 && !modelPartIsShown(self, self->groups[i].node))
                continue;
            if (query->wanted != NULL && !query->wanted(self->groups[i].surface))
                continue;
            face = self->groups[i].first;
            end = face + self->groups[i].count;
            for (; face < end; face++) {
                Hit *hit;

                if (!triangleHitByBall(&self->faces[face], self->vertices, &own, &time))
                    continue;
                hit = surfaceHitsAdd(query, &self->faces[face], time, 0, self->groups[i].surface, -1);
                if (hit != NULL) {
                    MTX_MultVec43(&own.from, &self->matrix, &hit->way.from);
                    MTX_MultVec43(&own.to, &self->matrix, &hit->way.to);
                    normal.x = hit->normal.x;
                    normal.y = hit->normal.y;
                    normal.z = hit->normal.z;
                    MTX_MultVec33(&normal, (Mtx33 *) &self->matrix, &normal);
                    VEC_Normalize(&normal, &normal);
                    hit->normal.x = normal.x;
                    hit->normal.y = normal.y;
                    hit->normal.z = normal.z;
                    if (gHitMeshes.rider[0] != 0) {
                        self->hit = 1;
                        self->last = *hit;
                        self->rider[0] = gHitMeshes.rider[0];
                        self->rider[1] = gHitMeshes.rider[1];
                        self->rider[2] = gHitMeshes.rider[2];
                        self->rider[3] = gHitMeshes.rider[3];
                    }
                }
            }
        }
    }
}

}
