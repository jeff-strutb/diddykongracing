/* dsworld.c: this game's world as the racers of the Nintendo DS game ask for it: the things that move and can be
 * hit, the height of the water and of the ceiling. */
#include <math.h>
#include "dsdrive.h"
#include "level.h"
#include "model.h"
#include "objectmap.h"

#define STEEP_Y 0.45f                   /* as steep as a wheel stands: tracks/collision.c */
#define FACES 512                       /* of one thing */
#define FLAGS_DRIVE 0x10400             /* what a thing's faces have there, hitMeshSurface in ../src/ds/tracks/hitMesh.cpp */
#define FLAGS_WALL 0x10004
#define NEAR_ENOUGH 160.0f              /* beyond the thing's own radius: more than a step and a wheel's line */
#define WATER_REACH 25.0f               /* surfaceFindWater takes water so far above a place */
#define UNIT 64                         /* to one of this game */

extern s32 gSolidObjectCount;
extern Object **gSolidObjects;

/* worked out anew before each step */
OUTSIDE_RACE DsSolid gDsSolids[SOLID_OBJECTS];
OUTSIDE_RACE s32 gDsSolidCount;
OUTSIDE_RACE static DsTriangle sFaces[SOLID_OBJECTS][FACES];
OUTSIDE_RACE static u32 sFlags[SOLID_OBJECTS][FACES];
OUTSIDE_RACE static DsVec16 sCorners[SOLID_OBJECTS][FACES * 3];
OUTSIDE_RACE fx32 gDsCeiling;
OUTSIDE_RACE s32 gDsBlock;

/* A face as that game has it (FaceMake of ../../convert/dsdrive.c does it for the ground) */
static void FaceSet(DsTriangle *face, const DsVec16 *c, const Plane *plane) {
    f32 x;
    f32 y;
    f32 z;
    s32 turned;

    x = fabsf(plane->a);
    y = fabsf(plane->b);
    z = fabsf(plane->c);
    face->axis = x >= y && x >= z ? 0 : y >= z ? 1 : 2;
    turned = face->axis == 0 ? plane->a < 0.0f : face->axis == 1 ? plane->b > 0.0f : plane->c < 0.0f;
    face->texture = DS_NO_TEXTURE * 2 + turned;
    face->normal = (DsVec16) { floorf(plane->a * FX_ONE + 0.5f), floorf(plane->b * FX_ONE + 0.5f),
                               floorf(plane->c * FX_ONE + 0.5f) };
}

/* this game's matrices, for places that are 64 to one */
static void MoveOf(MtxF from, DsMove *to) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 3; j++) {
            to->m[i][j] = i == 3 ? from[i][j] * UNIT : from[i][j];
        }
    }
}

static void SolidMake(DsSolid *solid, Object *obj, const ObjectModel *model, s32 number) {
    const TriangleBatch *batch;
    const Vertex *vertex;
    ObjectCollision *collision;
    DsVec16 *corners;
    DsTriangle *face;
    f32 (*out)[4];
    f32 (*before)[4];
    f32 radius;
    s32 isLog;
    s32 i;
    s32 j;
    s32 k;

    solid->count = 0;
    solid->thing = obj;
    solid->isHit = FALSE;
    isLog = dsThingOf(obj) != NULL;     /* its file names no parts to hit: hitMeshSurface */
    for (i = 0; i < model->numberOfBatches; i++) {
        batch = &model->batches[i];
        if (batch->flags & MODEL_BATCH_NOT_SOLID) {
            continue;
        }
        for (j = batch->triangleStart; j < batch[1].triangleStart && solid->count < FACES; j++) {
            face = &sFaces[number][solid->count];
            corners = &sCorners[number][solid->count * 3];
            for (k = 0; k < 3; k++) {
                vertex = &model->vertices[batch->vertexStart + model->triangles[j].vi.v[k + 1]];
                corners[k] = (DsVec16) { vertex->x, vertex->y, vertex->z };
                face->corners[k] = solid->count * 3 + k;
            }
            FaceSet(face, corners, &model->planes[model->facets[solid->count].plane]);
            solid->count++;
        }
    }
    solid->area = (DsArea) { 0 };
    solid->area.triangles = sFaces[number];
    solid->area.corners = sCorners[number];
    solid->flags = sFlags[number];
    collision = obj->collision;
    out = collision->matrices[collision->index + 2];
    before = collision->matrices[(collision->index + 1) & 1];
    MoveOf(collision->matrices[collision->index], &solid->in);
    MoveOf(before, &solid->inBefore);
    MoveOf(out, &solid->out);
    for (i = 0; i < solid->count; i++) {    /* how steep each is as the thing lies now */
        face = &sFaces[number][i];
        sFlags[number][i] = isLog || (out[0][1] * face->normal.x + out[1][1] * face->normal.y + out[2][1] * face->normal.z)
                                    / (obj->trans.scale * FX_ONE) < STEEP_Y ? FLAGS_WALL : FLAGS_DRIVE;
    }
    solid->shrink = FX_ONE / obj->trans.scale;
    radius = model->radius * obj->trans.scale + NEAR_ENOUGH;
    dsVecSet(&solid->box.min, (obj->trans.x - radius) * UNIT, (obj->trans.y - radius) * UNIT, (obj->trans.z - radius) * UNIT);
    dsVecSet(&solid->box.max, (obj->trans.x + radius) * UNIT, (obj->trans.y + radius) * UNIT, (obj->trans.z + radius) * UNIT);
}

/* the things near a racer, for its next step */
void dsSolidsFind(Object *racer) {
    const ObjectModel *model;
    Object *obj;
    f32 x;
    f32 y;
    f32 z;
    f32 reach;
    s32 i;

    gDsSolidCount = 0;
    for (i = 0; i < gSolidObjectCount; i++) {
        obj = gSolidObjects[i];
        model = obj->models[obj->modelIndex]->model;
        if (obj->collision == NULL || model->facets == NULL) {
            continue;
        }
        x = obj->trans.x - racer->trans.x;
        y = obj->trans.y - racer->trans.y;
        z = obj->trans.z - racer->trans.z;
        reach = model->radius * obj->trans.scale + NEAR_ENOUGH;
        if (x * x + y * y + z * z < reach * reach) {
            SolidMake(&gDsSolids[gDsSolidCount], obj, model, gDsSolidCount);
            gDsSolidCount++;
        }
    }
}

/* The highest water over a place that is not above the limit. On a shape of that cartridge it is where its triangles
 * and its waves are; on one of this cartridge where this game's own racers find it */
fx32 dsGroundWater(fx32 x, fx32 z, fx32 none, fx32 limit) {
    SurfaceHeight **list;
    f32 height;
    f32 most;
    s32 count;
    s32 i;

    if (gDsGround->tree != NULL) {      /* a track of that cartridge: what lies still there is ground */
        return dsWaterHeight(x, z, none, limit);
    }
    count = surfaceHeightsAt(gDsBlock, (f32) x / UNIT, (f32) z / UNIT, &list);
    most = limit == FX_MOST ? 1.0e6f : (f32) limit / UNIT;
    if (!gLevelModel->ownWater && limit != FX_MOST) {
        return surfaceFindWater(most - WATER_REACH, &height, NULL) != 0 ? (fx32) floorf(height * UNIT) : none;
    }
    for (i = 0; i < count; i++) {
        if ((list[i]->surface == SURFACE_WATER || list[i]->surface == SURFACE_WATER_BLOCK) && list[i]->y <= most) {
            return floorf(list[i]->y * UNIT);
        }
    }
    return none;
}

static s32 IsBeside(const DsVec *pos, const DsLid *lid, fx32 *top, fx32 *bottom) {
    fx32 x;
    fx32 y;
    fx32 z;

    x = dsMul(lid->size.x, 0x800);
    y = dsMul(lid->size.y, 0x800);
    z = dsMul(lid->size.z, 0x800);
    *top = lid->middle.y + y;
    *bottom = lid->middle.y - y;
    return pos->x >= lid->middle.x - x && pos->x <= lid->middle.x + x && pos->z >= lid->middle.z - z
           && pos->z <= lid->middle.z + z;
}

/* dsLidHeight: how high something may rise in a track of that game: to the highest top of the boxes it is in, or else of
 * the first it is under or over (racerFindWater in ../src/ds/racing/racerWorld.cpp)
 * Entry: its place; exit: whether there is such a height, the height */
s32 dsLidHeight(const DsVec *pos, fx32 *height) {
    fx32 top;
    fx32 bottom;
    s32 found;
    s32 i;

    *height = 0;
    found = FALSE;
    for (i = 0; i < gDsGround->lidCount; i++) {
        if (IsBeside(pos, &gDsGround->lids[i], &top, &bottom) && pos->y >= bottom && pos->y <= top
            && (!found || top > *height)) {
            found = TRUE;
            *height = top;
        }
    }
    for (i = 0; i < gDsGround->lidCount && !found; i++) {
        if (IsBeside(pos, &gDsGround->lids[i], &top, &bottom)) {
            found = TRUE;
            *height = top;
        }
    }
    return found;
}

/* how high a racer may rise. There is no such height while a wheel stands on something */
s32 dsRacerCeiling(DsRacer *self, fx32 *height) {
    if (self->wheelsOnGround || self->wheelsOnWater) {
        *height = 0;
        return FALSE;
    }
    if (gDsGround->lidCount == 0) {
        *height = gDsCeiling;
        return gDsCeiling != FX_MOST;
    }
    return dsLidHeight(&self->pos, height);
}
