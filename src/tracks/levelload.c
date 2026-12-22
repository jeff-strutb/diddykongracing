/* levelload.c: loads a level's model, unpacks it and works out what its blocks need; frees it. */
#include "level.h"

#define LEVEL_MEMORY 0x82A00
#define POOL_COLOUR 0xFFFF00FF
#define FILE_MODEL_OFFSETS 26
#define FILE_MODELS 27
#define NO_WATER -10000
#define SHADOW_BUFFERS 4
#define RELOCATE(pointer) *(s32 *) &(pointer) += offset

extern Object *gSkyObject;
extern LevelModel *gLevelModelMemory;
extern s32 *gLevelModelOffsets;
extern s32 *gHitList;
extern s8 *gHitSurfaces;
extern s32 gHitCount;
extern s32 gWaveBlockCount;
extern void *gShadowTriangleBuffers[SHADOW_BUFFERS];
extern void *gShadowVertexBuffers[SHADOW_BUFFERS];
extern void *gShadowBatchBuffers[SHADOW_BUFFERS];

void textureSetColour(u32 colour);
void *memAllocSafe(s32 size, u32 colour);
void *romLoadFile(s32 file);
s32 romLoadPart(s32 file, s32 address, s32 offset, s32 size);
void *inflate(s32 from, void *to);
void memFree(void *data);
void memSetFreeDelay(s32 frames);
void *memAllocAt(s32 size, void *address, u32 colour);
Texture *textureLoad(s32 id);
s32 align16(s32 address);
s32 blockBuildPlanes(LevelBlock *block);
int debugPrintf(const char *format, ...);
void hudLoadMap(LevelModel *model);
void boostsFree(void);
void wavesFree(void);
void textureFree(Texture *texture);
void spriteFree(Sprite *sprite);
void objectFree(Object *obj);
void objectsFlushFreed(void);
void objectsFreeAll(void);

void voidFree(void);
void blockFindWater(LevelBlock *block);
void blockFindCells(LevelBlock *block, BoundingBox *box, s32 blockId);

/* @implements 0x8002C0C4 us trackLoadLevel
   WHAT IT DOES: loads a level's model
   HOW: reads it packed to the end of the memory and unpacks it to the start; offsets become
        addresses, texture numbers textures; the cells, planes and water lists are put behind it, and
        what is left over is given back
   WAITS: for the cartridge
   entry: the model's number, 0 is taken when there is none such; exit: gLevelModel */
void trackLoadLevel(s32 modelId) {
    s32 i;
    s32 unused;
    s32 k;
    s32 size;
    s32 offset;
    s32 packed;
    s32 address;
    s32 unused2;
    Vertex *vertex;

    textureSetColour(0xFF00FF);
    gLevelModel = gLevelModelMemory = memAllocSafe(LEVEL_MEMORY, POOL_COLOUR);
    gHitList = memAllocSafe(2000, POOL_COLOUR);
    gHitSurfaces = memAllocSafe(500, POOL_COLOUR);
    gHitCount = 0;
    gLevelModelOffsets = romLoadFile(FILE_MODEL_OFFSETS);
    for (i = 0; gLevelModelOffsets[i] != -1; i++) {
    }
    i--;
    if (modelId >= i) {
        modelId = 0;
    }
    offset = gLevelModelOffsets[modelId];
    size = gLevelModelOffsets[modelId + 1] - offset;
    packed = (s32) gLevelModel;
    packed += LEVEL_MEMORY - size;
    packed -= packed % 16;
    romLoadPart(FILE_MODELS, packed, offset, size);
    inflate(packed, gLevelModel);
    memFree(gLevelModelOffsets);
    offset = (s32) gLevelModel;         /* from here on: what the file's offsets count from */
    RELOCATE(gLevelModel->textures);
    RELOCATE(gLevelModel->blocks);
    RELOCATE(gLevelModel->bounds);
    RELOCATE(gLevelModel->unreadPart);
    RELOCATE(gLevelModel->visible);
    RELOCATE(gLevelModel->tree);
    for (k = 0; k < gLevelModel->blockCount; k++) {
        RELOCATE(gLevelModel->blocks[k].vertices);
        RELOCATE(gLevelModel->blocks[k].triangles);
        RELOCATE(gLevelModel->blocks[k].batches);
        RELOCATE(gLevelModel->blocks[k].facets);
    }
    for (k = 0; k < gLevelModel->textureCount; k++) {
        gLevelModel->textures[k].texture = textureLoad((s32) gLevelModel->textures[k].texture | 0x8000);
    }
    address = (s32) gLevelModel + gLevelModel->size;
    for (k = 0; k < gLevelModel->blockCount; k++) {
        gLevelModel->blocks[k].cells = (s16 *) address;
        address = align16(gLevelModel->blocks[k].triangleCount * 2 + address);
        gLevelModel->blocks[k].planes = (Plane *) address;
        address = blockBuildPlanes(&gLevelModel->blocks[k]) + address;
        blockFindCells(&gLevelModel->blocks[k], &gLevelModel->bounds[k], k);
        gLevelModel->blocks[k].unread = 0;
        gLevelModel->blocks[k].waterBatches = (s16 *) address;
        blockFindWater(&gLevelModel->blocks[k]);
        address = align16(gLevelModel->blocks[k].waterBatchCount * 2 + address);
    }
    size = address - (s32) gLevelModel;
    if (size > LEVEL_MEMORY) {
        debugPrintf("ERROR!! TrackMem overflow .. %d\n", size);
    }
    memSetFreeDelay(0);
    memFree(gLevelModelMemory);
    memAllocAt(size, gLevelModelMemory, POOL_COLOUR);
    memSetFreeDelay(2);
    hudLoadMap(gLevelModel);
    for (i = 0; i < gLevelModel->blockCount; i++) {
        for (size = 0; size < gLevelModel->blocks[i].batchCount; size++) {  /* the batch's number */
            for (k = gLevelModel->blocks[i].batches[size].vertexStart;
                    k < gLevelModel->blocks[i].batches[size + 1].vertexStart; k++) {
                vertex = &gLevelModel->blocks[i].vertices[k];
                if (vertex->r == 1 && vertex->g == 1) {
                    vertex->a = vertex->b;
                    gLevelModel->blocks[i].vertices[k].r = 128;
                    gLevelModel->blocks[i].vertices[k].g = 128;
                    gLevelModel->blocks[i].vertices[k].b = 128;
                    gLevelModel->blocks[i].batches[size].flags |= BATCH_BIT_27;
                }
            }
        }
    }
    textureSetColour(0xFF00FFFF);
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
   HOW: waves, textures, the model, the shadows' buffers, the void, the sky and the objects
   WAITS: no
   entry: nothing; exit: gLevelModel is NULL */
void trackFree(void) {
    s32 i;

    boostsFree();
    if (gWaveBlockCount) {
        wavesFree();
    }
    for (i = 0; i < gLevelModel->textureCount; i++) {
        textureFree(gLevelModel->textures[i].texture);
    }
    memFree(gLevelModelMemory);
    memFree(gHitList);
    memFree(gHitSurfaces);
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
    gLevelModel = NULL;
}

/* @implements 0x8002C954 us blockFindCells
   WHAT IT DOES: marks for each triangle of a block which of its eighths in x and in z it touches
   HOW: from the triangle's own bounds; bits 0 to 7 for x, 8 to 15 for z
   WAITS: no
   entry: the block, its box, its number, which is not used; exit: LevelBlock.cells */
void blockFindCells(LevelBlock *block, BoundingBox *box, s32 blockId) {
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
