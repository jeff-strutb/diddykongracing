/* levelload.c: a level's model: a copy of its record, and what its blocks need worked out; frees it. */
#include "level.h"

#define POOL_COLOUR 0xFFFF00FF
#define NO_WATER -10000

/* what lies behind a record begins at a whole 16 bytes */
#define ALIGNED(size) (((size) + 15) & ~(size_t) 15)

extern Object *gSkyObject;
extern s32 gWaveBlockCount;

/* the bytes of what is worked out for a block: a mask for each triangle, a plane for it and at most
 * one for each of its edges, the numbers of its water batches */
static size_t BlockRoom(const LevelBlock *block) {
    return ALIGNED(block->triangleCount * sizeof(s16)) + ALIGNED(block->triangleCount * 4 * sizeof(Plane))
           + ALIGNED(block->batchCount * sizeof(s16));
}

/* @implements 0x8002C0C4 us trackLoadLevel
   WHAT IT DOES: loads a level's model
   HOW: copies the record with room behind it for each block's cells, planes and water list, which are
        worked out there; loads the textures. A vertex whose red and green are 1 marks its batch and
        has its opacity in the blue
   WAITS: no
   entry: the model's number, 0 is taken when there is none such; exit: gLevelModel */
void trackLoadLevel(s32 modelId) {
    s32 i;
    s32 j;
    s32 k;
    size_t room;
    void *behind;
    u8 *at;
    const LevelModel *record;
    LevelBlock *block;
    Vertex *vertex;

    textureSetColour(0xFF00FF);
    if (modelId >= packCount(PACK_LEVEL_MODEL)) {
        modelId = 0;
    }
    record = packFile(PACK_LEVEL_MODEL, modelId);
    room = 0;
    for (i = 0; i < record->blockCount; i++) {
        room += BlockRoom(&record->blocks[i]);
    }
    gLevelModel = packCopy(PACK_LEVEL_MODEL, modelId, POOL_COLOUR, room, &behind);
    gHitCount = 0;
    dsDriversLoad(modelId);
    dsFlightsLoad();
    for (i = 0; i < gLevelModel->textureCount; i++) {
        gLevelModel->textures[i].texture = textureLoad(gLevelModel->textures[i].number | 0x8000);
    }
    at = behind;
    for (i = 0; i < gLevelModel->blockCount; i++) {
        block = &gLevelModel->blocks[i];
        block->cells = (s16 *) at;
        block->planes = (Plane *) (at + ALIGNED(block->triangleCount * sizeof(s16)));
        block->waterBatches = (s16 *) ((u8 *) block->planes + ALIGNED(block->triangleCount * 4 * sizeof(Plane)));
        at += BlockRoom(block);
        blockBuildPlanes(block);
        blockFindCells(block, &gLevelModel->bounds[i]);
        blockFindWater(block);
    }
    hudLoadMap(gLevelModel);
    for (i = 0; i < gLevelModel->blockCount; i++) {
        block = &gLevelModel->blocks[i];
        for (j = 0; j < block->batchCount; j++) {
            for (k = block->batches[j].vertexStart; k < block->batches[j + 1].vertexStart; k++) {
                vertex = &block->vertices[k];
                if (vertex->r == 1 && vertex->g == 1) {
                    vertex->a = vertex->b;
                    vertex->r = 128;
                    vertex->g = 128;
                    vertex->b = 128;
                    block->batches[j].flags |= BATCH_BIT_27;
                }
            }
        }
    }
    textureSetColour(0xFF00FFFF);
    dsWaterLoad();
}

/* @implements 0x8002C71C us blockFindWater
   WHAT IT DOES: lists a block's water batches and finds the water's height
   HOW: the highest of their first vertices
   WAITS: no
   entry: the block; exit: its list, count and height, -10000 without water */
void blockFindWater(LevelBlock *block) {
    s32 count;
    s32 i;
    s16 y;

    block->waterHeight = NO_WATER;
    count = 0;
    for (i = 0; i < block->batchCount; i++) {
        if (block->batches[i].flags & BATCH_WATER) {
            block->waterBatches[count] = i;
            count++;
            y = block->vertices[block->batches[i].vertexStart].y;
            if (block->waterHeight == NO_WATER || block->waterHeight < y) {
                block->waterHeight = y;
            }
        }
    }
    block->waterBatchCount = count;
}

/* @implements 0x8002C7C4 us trackGetLevelModel
   WHAT IT DOES: gives the level's model
   HOW: one load
   WAITS: no
   entry: nothing; exit: the model or NULL */
LevelModel *trackGetLevelModel(void) {
    return gLevelModel;
}

/* @implements 0x8002C7D4 us trackFree
   WHAT IT DOES: gives back all the level's memory
   HOW: waves, textures, the shadows' buffers, the void, the sky, the objects and the model
   WAITS: no
   entry: nothing; exit: gLevelModel is NULL */
void trackFree(void) {
    s32 i;

    boostsFree();
    dsWaterFree();
    if (gWaveBlockCount) {
        wavesFree();
    }
    for (i = 0; i < gLevelModel->textureCount; i++) {
        textureFree(gLevelModel->textures[i].texture);
    }
    spriteFree(gLevelModel->minimap);
    for (i = 0; i < SHADOW_BUFFERS; i++) {
        memFree(gShadowBatchBuffers[i]);
        memFree(gShadowTriangleBuffers[i]);
        memFree(gShadowVertexBuffers[i]);
    }
    voidFree();
    if (gSkyObject != NULL) {
        objectFree(gSkyObject);
        objectsFlushFreed();
    }
    objectsFreeAll();
    memFree(gLevelModel);               /* the last: what is freed before may still look at it */
    gLevelModel = NULL;
}

/* @implements 0x8002C954 us blockFindCells
   WHAT IT DOES: marks for each triangle of a block which of its eighths in x and in z it touches
   HOW: from the triangle's own bounds; bits 0 to 7 for x, 8 to 15 for z
   WAITS: no
   entry: the block, its box; exit: LevelBlock.cells */
void blockFindCells(LevelBlock *block, BoundingBox *box) {
    s32 batch;
    s32 first;
    s32 tri;
    s32 end;
    s32 vertexStart;
    s32 z;
    s32 corner;
    s16 i;
    s16 xMax;
    s16 xMin;
    s16 zMax;
    s16 zMin;
    s16 mask;
    s16 bit;
    s16 step;
    s16 low;
    s16 high;
    Vertex *vertex;

    for (batch = 0; batch < block->batchCount; batch++) {
        first = block->batches[batch].triangleStart;
        end = block->batches[batch + 1].triangleStart;
        vertexStart = block->batches[batch].vertexStart;
        for (tri = first; tri < end; tri++) {
            if (block->triangles[tri].vi.s.flags & 0x80) {
                block->cells[tri] = 0;
            } else {
                xMax = -32000;
                zMax = -32000;
                zMin = 32000;
                xMin = 32000;
                for (corner = 0, mask = 0; corner < 3; corner++) {
                    vertex = &block->vertices[block->triangles[tri].vi.v[corner + 1] + vertexStart];
                    i = vertex->x;
                    z = vertex->z;
                    if (xMax < i) {
                        xMax = i;
                    }
                    if (i < xMin) {
                        xMin = i;
                    }
                    if (zMax < z) {
                        zMax = z;
                    }
                    if (z < zMin) {
                        zMin = z;
                    }
                }
                bit = 1;
                step = ((box->x2 - box->x1) >> 3) + 1;
                high = step + box->x1;
                low = box->x1;
                for (i = 0; i < 8; i++) {
                    if (high >= xMin && xMax >= low) {
                        mask |= bit;
                    }
                    high += step;
                    low += step;
                    bit <<= 1;
                }
                step = ((box->z2 - box->z1) >> 3) + 1;
                high = step + box->z1;
                low = box->z1;
                for (i = 0; i < 8; i++) {
                    if (high >= zMin && zMax >= low) {
                        mask |= bit;
                    }
                    high += step;
                    low += step;
                    bit <<= 1;
                }
                block->cells[tri] = mask;
            }
        }
    }
}
