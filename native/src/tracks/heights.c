/* heights.c: the heights of the ground and of the water over a place. */
#include "level.h"
#include "waves.h"

#define MAX_HEIGHTS 20
#define MAX_CELLS 8                     /* under more blocks no height is looked for */
#define MAX_BLOCKS 128                  /* of a level */
#define MAX_WATERS 4                    /* over one place */
#define MOVING_WATER (BATCH_WATER | BATCH_MOVING_WATER)
#define NO_WATER -10000.0f
#define WATER_ABOVE 96.0f               /* SEARCH_UP and SINK_MOST of ../src/ds/racing/racerMove.cpp, 64 to one there */
#define GROUND_ABOVE 32.0f

extern SurfaceHeight gSurfaceHeights[MAX_HEIGHTS + 1];  /* and the block's water */
extern SurfaceHeight *gSurfaceHeightOrder[MAX_HEIGHTS + 1];
extern s8 gSurfaceHeightCount;

/* in a shape of the DS cartridge: the highest water that is not too far above the thing, unless it stands on
 * ground that is higher (racerMove in ../src/ds/racing/racerMove.cpp) */
static s32 waterFindOver(f32 y, SurfaceHeight **order, s32 count) {
    s32 found;
    s32 i;

    found = -1;
    for (i = 0; i < count && found < 0; i++) {
        if (order[i]->surface == SURFACE_WATER || order[i]->surface == SURFACE_WATER_BLOCK) {
            if (order[i]->y <= y + WATER_ABOVE) {
                found = i;
            }
        } else if (order[i]->surface != SURFACE_15 && order[i]->normalY > 0.0f && order[i]->y < y + GROUND_ABOVE) {
            return -1;
        }
    }
    return found;
}

/* surfaceFindWater
   WHAT IT DOES: finds the water a thing at a height is in, among the heights found last
   HOW: the lowest water less than 25 above it that is level or the only one; ground more than 20
        above it takes the water back when there are two or more. In a shape of the DS cartridge as that
        game does (waterFindOver)
   entry: the height, where to put the water's height and its normal or NULL; exit: its surface or 0 */
s32 surfaceFindWater(f32 y, f32 *height, f32 *normal) {
    s32 waters;
    s32 i;
    SurfaceHeight **order;
    s32 found;
    s32 count;
    f32 level;

    count = gSurfaceHeightCount;
    order = gSurfaceHeightOrder;
    if (normal != NULL) {
        normal[0] = 0.0f;
        normal[1] = 1.0f;
        normal[2] = 0.0f;
    }
    for (i = 0, waters = 0; i < count; i++) {
        if (order[i]->surface == SURFACE_WATER || order[i]->surface == SURFACE_WATER_BLOCK) {
            waters++;
        }
    }
    if (waters == 0) {
        return 0;
    }
    found = gLevelModel->ownWater ? waterFindOver(y, order, count) : -1;
    for (i = 0; i < count && !gLevelModel->ownWater; i++) {
        level = order[i]->y;
        if (order[i]->surface == SURFACE_WATER || order[i]->surface == SURFACE_WATER_BLOCK) {
            if (y < level + 25.0) {
                if (order[i]->normalY > 0.5 || waters == 1) {
                    found = i;
                }
            }
        } else if (found >= 0 && waters >= 2) {
            if (y < level - 20.0) {
                found = -1;
            }
        }
    }
    if (found < 0) {
        return 0;
    }
    *height = order[found]->y;
    if (normal != NULL) {
        normal[0] = order[found]->normalX;
        normal[1] = order[found]->normalY;
        normal[2] = order[found]->normalZ;
    }
    return order[found]->surface;
}

/* waterOver
   WHAT IT DOES: finds the water over a place in a shape of the DS cartridge
   HOW: there water is where its triangles are and nowhere else. A block here is not full of it as in the
        N64 game's own shapes, whose blocks are cut to that
   entry: x, z, the list, how many it has room for; exit: how many */
static s32 waterOver(f32 x, f32 z, SurfaceHeight *list, s32 room) {
    s32 cells[MAX_BLOCKS];
    const TriangleBatch *batch;
    const LevelBlock *block;
    const Vertex *corners[3];
    const Plane *plane;
    f32 side[3];
    s32 blocks;
    s32 count;
    s32 patch;
    s32 tri;
    s32 i;
    s32 j;
    s32 k;

    count = 0;
    if (room > 0 && dsWaterAt(x, z, &list[0].y)) {      /* that cartridge's own waves: they hardly lean */
        list[0].surface = SURFACE_WATER_BLOCK;
        list[0].normalX = 0.0f;
        list[0].normalY = 1.0f;
        list[0].normalZ = 0.0f;
        count++;
    }
    patch = waveGridPatchAt(x, z);
    if (patch >= 0 && gWavePatches[patch].whole && room > 0) {
        list[count].surface = SURFACE_WATER_BLOCK;
        list[count].y = waveHeightAt(patch, x, z, &list[count].normalX);
        count++;
    }
    blocks = blocksOverPoint(x, z, cells);
    for (i = 0; i < blocks; i++) {
        block = &gLevelModel->blocks[cells[i]];
        for (j = 0; j < block->waterBatchCount; j++) {
            batch = &block->batches[block->waterBatches[j]];
            if ((batch->flags & BATCH_HIDDEN)
                || ((batch->flags & MOVING_WATER) == MOVING_WATER && patch >= 0 && gWavePatches[patch].whole)) {
                continue;
            }
            for (tri = batch->triangleStart; tri < batch[1].triangleStart && count < room; tri++) {
                plane = &block->planes[block->facets[tri].plane];
                if (plane->b == 0.0f) {
                    continue;
                }
                corners[0] = &block->vertices[batch->vertexStart + block->triangles[tri].vi.s.vi0];
                corners[1] = &block->vertices[batch->vertexStart + block->triangles[tri].vi.s.vi1];
                corners[2] = &block->vertices[batch->vertexStart + block->triangles[tri].vi.s.vi2];
                for (k = 0; k < 3; k++) {
                    side[k] = (x - corners[k]->x) * (corners[(k + 1) % 3]->z - corners[k]->z)
                              - (z - corners[k]->z) * (corners[(k + 1) % 3]->x - corners[k]->x);
                }
                if ((side[0] < 0.0f || side[1] < 0.0f || side[2] < 0.0f) && (side[0] > 0.0f || side[1] > 0.0f || side[2] > 0.0f)) {
                    continue;
                }
                if ((batch->flags & MOVING_WATER) == MOVING_WATER) {
                    list[count].surface = SURFACE_WATER_BLOCK;
                } else {
                    list[count].surface = SURFACE_WATER;
                }
                if ((batch->flags & MOVING_WATER) == MOVING_WATER && patch >= 0) {
                    list[count].y = waveHeightAt(patch, x, z, &list[count].normalX);
                } else {
                    list[count].normalX = plane->a;
                    list[count].normalY = plane->b;
                    list[count].normalZ = plane->c;
                    list[count].y = -((plane->a * x + plane->c * z + plane->d) / plane->b);
                }
                count++;
            }
        }
    }
    return count;
}

/* surfaceHeightsAt
   WHAT IT DOES: finds all heights of ground and water over a place, the highest first
   HOW: in each block over the place looks at the triangles whose cells hold it; then adds the water
        of the block given
   entry: the block or -1, x, z, where to put the list; exit: how many, 0 also when 8 blocks or more
        lie over the place */
s32 surfaceHeightsAt(s32 cell, f32 x, f32 z, SurfaceHeight ***list) {
    s32 xi;
    s32 zi;
    s32 i;
    s32 j;
    s32 batch;
    s32 first;
    s32 tri;
    s32 blockCount;
    s32 end;
    s32 vertexStart;
    s32 count;
    s32 x1;
    s32 z1;
    s32 x2;
    s32 z2;
    s32 x3;
    s32 z3;
    s32 side;
    s32 sorted;
    LevelBlock *block;
    BoundingBox *box;
    TriangleBatch *batches;
    s32 patch;
    s32 cells[MAX_BLOCKS];
    s16 step;
    s16 low;
    s16 high;
    s16 bit;
    s16 mask;
    s8 surface;
    Vertex *vertex;
    SurfaceHeight *height;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    Plane *plane;
    SurfaceHeight *heights;
    SurfaceHeight **order;

    gSurfaceHeightCount = 0;
    xi = x;
    zi = z;
    *list = NULL;
    blockCount = blocksOverPoint(xi, zi, cells);
    if (blockCount == 0 || blockCount >= MAX_CELLS) {
        return 0;
    }
    count = 0;
    heights = gSurfaceHeights;
    order = gSurfaceHeightOrder;
    for (i = 0; i < blockCount; i++) {
        block = &gLevelModel->blocks[cells[i]];
        box = &gLevelModel->bounds[cells[i]];
        bit = 1;
        mask = 0;
        step = ((box->x2 - box->x1) >> 3) + 1;
        high = step + box->x1;
        low = box->x1;
        for (j = 0; j < 8; j++) {
            if (high >= xi && xi >= low) {
                mask |= bit;
            }
            high += step;
            low += step;
            bit <<= 1;
        }
        step = ((box->z2 - box->z1) >> 3) + 1;
        high = step + box->z1;
        low = box->z1;
        for (j = 0; j < 8; j++) {
            if (high >= zi && zi >= low) {
                mask |= bit;
            }
            high += step;
            low += step;
            bit <<= 1;
        }
        for (batch = 0; batch < block->batchCount; batch++) {
            batches = &block->batches[batch];
            surface = 0;                /* without a texture it is no kind anyone asks for */
            if (batches->textureIndex != BATCH_NO_TEXTURE) {
                surface = gLevelModel->textures[batches->textureIndex].surface;
            }
            first = batches->triangleStart;
            vertexStart = batches->vertexStart;
            end = batches[1].triangleStart;
            if (gLevelModel->ownWater && (batches->flags & BATCH_WATER)) {
                continue;               /* waterOver */
            }
            if (surface != SURFACE_WATER && surface != SURFACE_15 && (batches->flags & BATCH_NOT_SOLID)) {
                first = end;
            }
            for (tri = first; tri < end; tri++) {
                if (mask == (block->cells[tri] & mask)) {
                    vertex = &block->vertices[block->triangles[tri].vi.s.vi0 + vertexStart];
                    x1 = vertex->x;
                    z1 = vertex->z;
                    vertex = &block->vertices[block->triangles[tri].vi.s.vi1 + vertexStart];
                    x2 = vertex->x;
                    z2 = vertex->z;
                    vertex = &block->vertices[block->triangles[tri].vi.s.vi2 + vertexStart];
                    x3 = vertex->x;
                    z3 = vertex->z;
                    side = ((xi - x1) * (z2 - z1) - (x2 - x1) * (zi - z1)) >= 0;
                    if ((((xi - x1) * (z2 - z1) - (x2 - x1) * (zi - z1)) >= 0) == (((xi - x2) * (z3 - z2) - (x3 - x2) * (zi - z2)) >= 0)) {
                        if (side != (((xi - x1) * (z3 - z1) - (x3 - x1) * (zi - z1)) >= 0)) {
                            plane = &block->planes[block->facets[tri].plane];
                            a = plane->a;
                            b = plane->b;
                            c = plane->c;
                            d = plane->d;
                            if (b != 0.0) {
                                height = &heights[count];
                                height->surface = surface;
                                height->normalX = a;
                                height->normalY = b;
                                height->normalZ = c;
                                height->y = -((a * x + c * z + d) / b);
                                count++;
                                if (count >= MAX_HEIGHTS) {
                                    batch = block->batchCount;
                                    tri = end;
                                    i = blockCount;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (gLevelModel->ownWater) {
        count += waterOver(x, z, &heights[count], MIN(MAX_WATERS, MAX_HEIGHTS + 1 - count));
    } else if (cell >= 0 && cell < gLevelModel->blockCount) {
        block = &gLevelModel->blocks[cell];
        height = &heights[count];
        height->surface = SURFACE_WATER_BLOCK;
        patch = wavePatchAt(cell, x, z);
        if (patch >= 0) {
            height->y = waveHeightAt(patch, x, z, &height->normalX);
        } else {
            height->y = block->waterHeight;
            height->normalX = 0.0f;
            height->normalY = 1.0f;
            height->normalZ = 0.0f;
        }
        count++;
    }
    for (j = 0; j < count; j++) { order[j] = &heights[j]; }
    do {
        sorted = 1;
        for (j = 0; j < count - 1; j++) {
            if (order[j]->y < order[j + 1]->y) {
                sorted = 0;
                height = order[j];
                order[j] = order[j + 1];
                order[j + 1] = height;
            }
        }
    } while (!sorted);
    *list = order;
    gSurfaceHeightCount = count;
    return count;
}

/* blockWaterHeight
   WHAT IT DOES: gives the height of the water in an object's block at the object's place
   HOW: from the waves when the block has them and the caller wants them
   entry: the object, where to put the height and the normal or NULL, 1 for the waves; exit: 1, or 0
        when the object is in no block */
s32 blockWaterHeight(Object *obj, f32 *height, f32 *normal, s32 useWaves) {
    s32 cell;
    s32 patch;
    s32 i;
    SurfaceHeight heights[MAX_WATERS];
    LevelBlock *block;

    if (normal != NULL) {
        normal[0] = 0.0f;
        normal[1] = 1.0f;
        normal[2] = 0.0f;
    }
    cell = obj->cell;
    if (cell < 0 || cell >= gLevelModel->blockCount) {
        return 0;
    }
    block = &gLevelModel->blocks[cell];
    if (gLevelModel->ownWater) {
        *height = NO_WATER;
        for (i = waterOver(obj->trans.x, obj->trans.z, heights, MAX_WATERS) - 1; i >= 0; i--) {
            if (heights[i].y > *height) {
                *height = heights[i].y;
                if (normal != NULL && useWaves == 1) {
                    normal[0] = heights[i].normalX;
                    normal[1] = heights[i].normalY;
                    normal[2] = heights[i].normalZ;
                }
            }
        }
        return 1;
    }
    patch = wavePatchAt(cell, obj->trans.x, obj->trans.z);
    if (patch >= 0 && useWaves == 1) {
        *height = waveHeightAt(patch, obj->trans.x, obj->trans.z, normal);
        return 1;
    }
    *height = block->waterHeight;
    return 1;
}

/* blockHeightsAt
   WHAT IT DOES: finds all heights of one block over a place, the lowest first
   HOW: as surfaceHeightsAt, but every batch counts
   entry: the block, x, z, the list, with room for BLOCK_HEIGHTS; exit: how many */
s32 blockHeightsAt(s32 cell, f32 x, f32 z, f32 *heights) {
    s32 i;
    s32 j;
    s32 first;
    s32 tri;
    s32 end;
    s32 vertexStart;
    s32 count;
    s32 xi;
    s32 zi;
    s32 x1;
    s32 z1;
    s32 x2;
    s32 z2;
    s32 x3;
    s32 z3;
    s32 side;
    s32 sorted;
    s16 step;
    s16 low;
    s16 high;
    s16 bit;
    s16 mask;
    f32 temp;
    LevelBlock *block;
    BoundingBox *box;
    Vertex *vertex;
    Plane *plane;
    s32 k;
    f32 a;
    f32 b;
    f32 c;
    f32 d;

    if (cell < 0 || cell >= gLevelModel->blockCount) {
        return 0;
    }
    block = &gLevelModel->blocks[cell];
    box = &gLevelModel->bounds[cell];
    bit = 1;
    mask = 0;
    xi = x;
    step = ((box->x2 - box->x1) >> 3) + 1;
    high = step + box->x1;
    low = box->x1;
    for (j = 0; j < 8; j++) {
        if (high >= xi && xi >= low) {
            mask |= bit;
        }
        high += step;
        low += step;
        bit <<= 1;
    }
    zi = z;
    step = ((box->z2 - box->z1) >> 3) + 1;
    high = step + box->z1;
    low = box->z1;
    for (j = 0; j < 8; j++) {
        if (high >= zi && zi >= low) {
            mask |= bit;
        }
        high += step;
        low += step;
        bit <<= 1;
    }
    count = 0;
    for (i = 0; i < block->batchCount; i++) {
        first = block->batches[i].triangleStart;
        end = block->batches[i + 1].triangleStart;
        vertexStart = block->batches[i].vertexStart;
        for (tri = first; tri < end; tri++) {
            if (mask == (block->cells[tri] & mask)) {
                vertex = &block->vertices[block->triangles[tri].vi.s.vi0 + vertexStart];
                x1 = vertex->x;
                z1 = vertex->z;
                vertex = &block->vertices[block->triangles[tri].vi.s.vi1 + vertexStart];
                x2 = vertex->x;
                z2 = vertex->z;
                vertex = &block->vertices[block->triangles[tri].vi.s.vi2 + vertexStart];
                x3 = vertex->x;
                z3 = vertex->z;
                side = ((xi - x1) * (z2 - z1) - (x2 - x1) * (zi - z1)) >= 0;
                if ((((xi - x1) * (z2 - z1) - (x2 - x1) * (zi - z1)) >= 0) == (((xi - x2) * (z3 - z2) - (x3 - x2) * (zi - z2)) >= 0)) {
                    if (side != (((xi - x1) * (z3 - z1) - (x3 - x1) * (zi - z1)) >= 0)) {
                        plane = &block->planes[block->facets[tri].plane];
                        a = plane->a;
                        b = plane->b;
                        c = plane->c;
                        d = plane->d;
                        if (b != 0.0 && count < BLOCK_HEIGHTS) {
                            heights[count] = -((a * x + c * z + d) / b);
                            count++;
                        }
                    }
                }
            }
        }
    }
    do {
        sorted = 1;
        for (k = 0; k < count - 1; k++) {
            if (heights[k + 1] < heights[k]) {
                sorted = 0;
                temp = heights[k];
                heights[k] = heights[k + 1];
                heights[k + 1] = temp;
            }
        }
    } while (!sorted);
    return count;
}
