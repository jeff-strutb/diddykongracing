/* heights.c: the heights of the ground and of the water over a place. */
#include "level.h"
#include "testprint.h"

#define MAX_HEIGHTS 20
#define MAX_CELLS 8

extern SurfaceHeight gSurfaceHeights[MAX_HEIGHTS];
extern SurfaceHeight *gSurfaceHeightOrder[MAX_HEIGHTS];
extern s8 gSurfaceHeightCount;
extern s32 gWaveBlockCount;

f32 waveHeightAt(s32 block, f32 x, f32 z, f32 *normal);

s32 blocksOverPoint(s32 x, s32 z, s32 *list);

/* @implements 0x8002AD08 us surfaceFindWater
   WHAT IT DOES: finds the water a thing at a height is in, among the heights found last
   HOW: the lowest water less than 25 above it that is level or the only one; ground more than 20
        above it takes the water back when there are two or more
   WAITS: no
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
    found = -1;
    for (i = 0; i < count; i++) {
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

/* @implements 0x8002B0F4 us surfaceHeightsAt
   WHAT IT DOES: finds all heights of ground and water over a place, the highest first
   HOW: in each block over the place looks at the triangles whose cells hold it; then adds the water
        of the block given
   WAITS: no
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
    s32 cells[MAX_CELLS];               /* as in the original nothing stops more from being written */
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
    s32 plane;
    s32 unused;
    f32 *normal;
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
            surface = gLevelModel->textures[batches->textureIndex].surface;
            first = batches->triangleStart;
            vertexStart = batches->vertexStart;
            end = batches[1].triangleStart;
            if (surface != SURFACE_WATER && surface != SURFACE_15 && (batches->flags & BATCH_NOT_SOLID)) {
                first = end;
            }
            for (tri = first; tri < end; tri++) {
                if (mask != (block->cells[tri] & mask)) {
                    continue;
                }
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
                        plane = block->facets[tri].plane;
                        a = ((f32 *) block->planes)[(plane << 2) + 0];
                        b = ((f32 *) block->planes)[(plane << 2) + 1];
                        c = ((f32 *) block->planes)[(plane << 2) + 2];
                        d = ((f32 *) block->planes)[(plane << 2) + 3];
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
    if (cell >= 0 && cell < gLevelModel->blockCount) {
        block = &gLevelModel->blocks[cell];
        (gSurfaceHeights + count)->surface = SURFACE_WATER_BLOCK;
        if (block->hasWaves && gWaveBlockCount) {
            /* the place in the list worked out as a number, and the normal one word behind it */
            normal = (f32 *) (count * sizeof(SurfaceHeight) + (s32) gSurfaceHeights) + 1;
            (gSurfaceHeights + count)->y = waveHeightAt(cell, x, z, normal);
        } else {
            (gSurfaceHeights + count)->y = block->waterHeight;
            (gSurfaceHeights + count)->normalX = 0.0f;
            (gSurfaceHeights + count)->normalY = 1.0f;
            (gSurfaceHeights + count)->normalZ = 0.0f;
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

/* @implements 0x8002B9BC us blockWaterHeight
   WHAT IT DOES: gives the height of the water in an object's block at the object's place
   HOW: from the waves when the block has them and the caller wants them
   WAITS: no
   entry: the object, where to put the height and the normal or NULL, 1 for the waves; exit: 1, or 0
        when the object is in no block */
s32 blockWaterHeight(Object *obj, f32 *height, f32 *normal, s32 useWaves) {
    s32 cell;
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
    if (block->hasWaves && gWaveBlockCount && useWaves == 1) {
        *height = waveHeightAt(cell, obj->trans.x, obj->trans.z, normal);
        return 1;
    }
    *height = block->waterHeight;
    return 1;
}

/* @implements 0x8002BAB0 us blockHeightsAt
   WHAT IT DOES: finds all heights of one block over a place, the lowest first
   HOW: as surfaceHeightsAt, but every batch counts; the list has no end check
   WAITS: no
   entry: the block, x, z, the list; exit: how many */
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
                        k = block->facets[tri].plane;   /* k: first the plane, in the sort below the place */
                        a = ((f32 *) block->planes)[(k << 2) + 0];
                        b = ((f32 *) block->planes)[(k << 2) + 1];
                        c = ((f32 *) block->planes)[(k << 2) + 2];
                        d = ((f32 *) block->planes)[(k << 2) + 3];
                        if (b != 0.0) {
                            heights[count] = -((a * x + c * z + d) / b);
                            count++;
                        }
                    }
                }
            }
        }
    }
    if (count > MAX_HEIGHTS) {
        testPrint("TrackGetHeight() - Overflow!!!\n");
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
