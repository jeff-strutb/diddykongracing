/* hitMeshBuild.cpp: the list of the moving things a ray or a ball can hit in this frame, and how such a thing is made from
   a model file. hitMesh.cpp has the rest. */
#include "ds.h"
#include "nitro.h"
#include "model.h"

extern "C" {

typedef struct { Vec low, high; } HitBox;
typedef struct HitRay HitRay;
typedef struct HitBall HitBall;
typedef struct HitQuery HitQuery;

typedef struct {
    s16 normal[4];                  /* 0: filled in by trackTriangleSetNormal */
    u32 vertices;                   /* 8: three numbers of ten bits */
    u8 padC[8];
} HitFace;                          /* 14 bytes */

typedef struct HitGroup {
    u16 first, count;               /* 0, 2: faces */
    u32 surface;                    /* 4 */
    s32 unused;                     /* 8: -1 always */
    s16 node;                       /* C: of the model; -1 always there */
} HitGroup;                         /* 10 bytes */

struct HitMesh : Model {
    u8 fresh : 1;                   /* 24: not placed yet */
    u8 whole : 1;                   /* the file names no parts to hit: all of it counts */
    u8 pad28[0xC0];
    HitBox own;                     /* E8: in its own space */
    u8 pad100[0x2C];
    s16 faceCount, vertexCount;     /* 12C, 12E */
    HitFace *faces;                 /* 130 */
    Vec16 *vertices;                /* 134 */
    HitGroup *groups;               /* 138 */
    s16 groupCount;                 /* 13C */
};

#define PART_TO_HIT 4               /* in ModelPart.flags: not drawn, only hit */
#define HEAP_TAG 10

/* the meshes placed in this frame, and who asks at the moment */
extern struct { s16 count; s32 rider; Vec at; } gHitMeshes;
extern HitMesh *gHitMeshList[];

extern void trackTriangleSetNormal(HitFace *face, const Vec16 *positions);       /* its normal */
extern void areaPathGetWideBox(HitBall *ball, HitBox *out);                  /* round the whole way */
extern void areaPathGetBox(HitRay *ray, HitBox *out);
extern void pointsGetBox(const Vec *points, s32 count, HitBox *out);
extern u32 hitMeshSurface(HitMesh *self, u32 flags);
extern void hitMeshRay(HitMesh *self, HitRay *ray, const HitBox *box, HitQuery *query);
extern void hitMeshBall(HitMesh *self, HitBall *ball, const HitBox *box, HitQuery *query);
extern void modelLoad(Model *self, s32 file);
extern void *arrayNew(u32 size);           /* memory for a moment */
extern void *arrayNewTagged(u32 size, s32 tag);
extern void objectFree(void *p);

void hitMeshesClear2(void);

/* @implements main:02011304 ds hitMeshesClear */
void hitMeshesClear(void) {
    hitMeshesClear2();
}

/* @implements main:0201130C ds hitMeshesClear2 */
void hitMeshesClear2(void) {
    gHitMeshes.count = 0;
}

/* @implements main:02011318 ds hitMeshesSetRider
   who will ask next, and where he is: a mesh he hits remembers him */
void hitMeshesSetRider(s32 rider, const Vec *at) {
    gHitMeshes.rider = rider;
    if (at) {
        gHitMeshes.at.x = at->x;
        gHitMeshes.at.y = at->y;
        gHitMeshes.at.z = at->z;
    }
}

/* @implements main:02011334 ds hitMeshesAdd */
void hitMeshesAdd(HitMesh *mesh) {
    gHitMeshList[gHitMeshes.count++] = mesh;
}

/* @implements main:02011350 ds hitMeshesRay */
void hitMeshesRay(HitRay *ray, HitQuery *query) {
    HitBox box;
    areaPathGetBox(ray, &box);
    for (s32 i = 0; i < gHitMeshes.count; i++)
        hitMeshRay(gHitMeshList[i], ray, &box, query);
}

/* @implements main:02011390 ds hitMeshesBall */
void hitMeshesBall(HitBall *ball, HitQuery *query) {
    HitBox box;
    areaPathGetWideBox(ball, &box);
    for (s32 i = 0; i < gHitMeshes.count; i++)
        hitMeshBall(gHitMeshList[i], ball, &box, query);
}


/* @implements main:020113D0 ds hitMeshSetFresh
   put somewhere new: it did not move there */
HitMesh *hitMeshSetFresh(HitMesh *self) {
    self->fresh = 1;
    return self;
}


/* @implements main:020113E8 ds hitMeshLoad
   takes the faces of the parts meant for it; if the file names none, all */
void hitMeshLoad(HitMesh *self, s32 file) {
    Vec *points;
    Vec16 *fine;
    s32 pass, i;
    ModelFace *face;
    s32 f;
    ModelPart *part;

    modelLoad(self, file);
    self->faceCount = 0;
    self->vertexCount = 0;
    self->groupCount = 0;
    self->whole = 0;
    for (pass = 0; pass < 2; pass++) {
        if (pass > 0) {
            self->whole = 1;
            self->groupCount = 1;
        }
        ModelPart *p = modelFileParts(self->file);
        for (s32 n = 0; n < self->file->parts; n++) {
            if (self->whole || p->flags & PART_TO_HIT) {
                self->faceCount += p->faces;
                self->vertexCount += p->vertices;
                self->groupCount++;
            }
            p++;
        }
        if (self->faceCount > 0)
            break;
    }
    if (self->whole)
        self->groupCount = 1;
    self->faces = (HitFace *) arrayNewTagged(self->faceCount * sizeof(HitFace), HEAP_TAG);
    self->vertices = (Vec16 *) arrayNewTagged(self->vertexCount * sizeof(Vec16), HEAP_TAG);
    self->groups = (HitGroup *) arrayNewTagged(self->groupCount * sizeof(HitGroup), HEAP_TAG);
    points = (Vec *) arrayNew(self->vertexCount * sizeof(Vec));
    fine = (Vec16 *) arrayNew(self->vertexCount * sizeof(Vec16));
    self->faceCount = 0;
    self->vertexCount = 0;
    self->groupCount = 0;
    part = modelFileParts(self->file);
    for (i = 0; i < self->file->parts; i++) {
        if (self->whole || part->flags & PART_TO_HIT) {
            ModelVertex *vertex = modelPartVertices(part);
            if (!self->whole || i == 0) {
                self->groups[self->groupCount].node = part->node;
                self->groups[self->groupCount].first = self->whole ? 0 : self->faceCount;
                self->groups[self->groupCount].surface = hitMeshSurface(self, part->flags);
                self->groups[self->groupCount].count += part->faces;
                self->groups[self->groupCount].unused = -1;
                self->groupCount++;
            }
            s32 first = self->vertexCount;
            for (s32 j = 0; j < part->vertices; j++) {
                points[self->vertexCount].x = vertex->x;
                self->vertices[self->vertexCount].x = points[self->vertexCount].x;
                points[self->vertexCount].y = vertex->y;
                self->vertices[self->vertexCount].y = points[self->vertexCount].y;
                points[self->vertexCount].z = vertex->z;
                self->vertices[self->vertexCount].z = points[self->vertexCount].z;
                fine[self->vertexCount].x = vertex->x << 4;
                fine[self->vertexCount].y = vertex->y << 4;
                fine[self->vertexCount].z = vertex->z << 4;
                self->vertexCount++;
                vertex++;
            }
            face = modelPartFaces(part);
            for (f = 0; f < part->faces; f++) {
                self->faces[self->faceCount].vertices = 0;
                for (s32 k = 0; k < 3; k++)
                    self->faces[self->faceCount].vertices |= (first + face->vertex[k]) << (k * 10);
                trackTriangleSetNormal(&self->faces[self->faceCount], fine);
                self->faceCount++;
                face++;
            }
        }
        part++;
    }
    pointsGetBox(points, self->vertexCount, &self->own);
    objectFree(points);
    objectFree(fine);
}

}
