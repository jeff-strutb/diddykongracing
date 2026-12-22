/* waveblocks.c: looks at the level for the moving water: which blocks have it, where they lie on a
 * grid, and how deep the water is at each corner of its tiles.
 */
#include "waves.h"
#include "testprint.h"

#define POOL_COLOUR 0xFFFFFF
#define WAVE_BATCH_MASK 0x01002100
#define WAVE_BATCH 0x01002000           /* water that moves and is not hidden */
#define BATCH_WAVE_LEVEL 0x00400000     /* its first vertex is the level of the water */
#define COLOUR_CYCLE_MASK 0x70000000
#define PLACE_ROUNDING 8
#define CURVE_POINTS 128
#define NO_DEPTH 255
#define NO_PATCH -1
#define MAX_HEIGHTS 32

/* A cell of the grid the blocks lie on */
typedef struct WaveCell {
    s32 patch;                  /* 0x00  -1: none */
    u32 depth;                  /* 0x04  where its corners start in gWaveDepths */
} WaveCell;

typedef struct WaveCorners {
    u8 depth[4];
} WaveCorners;

extern s32 gWaveMinX;
extern s32 gWaveMinZ;
extern s32 gWaveMaxX;
extern s32 gWaveMaxZ;

s32 blockHeightsAt(s32 cell, f32 x, f32 z, f32 *heights);
void wavesFindTexture(LevelModel *model, LevelHeader *header);
void wavesPlacePatches(LevelModel *model);

/* @implements 0x800BBDDC us wavesReadModel
   WHAT IT DOES: finds the moving water in the level's model
   HOW: first the size of a block and the texture, then all blocks
   WAITS: no
   entry: the model and the header; exit: nothing */
void wavesReadModel(LevelModel *model, LevelHeader *header) {
    wavesFindTexture(model, header);
    wavesPlacePatches(model);
}

/* @implements 0x800BBE08 us wavesFindTexture
   WHAT IT DOES: finds the water's texture and how large the blocks are
   HOW: takes the first batch of moving water, and the box of its block for all
   WAITS: no
   entry: the model and the header; exit: gWaterBatch, gWaterTexture, gWaveColour and the size */
void wavesFindTexture(LevelModel *model, LevelHeader *header) {
    s32 i;
    s32 j;
    TriangleBatch *batch;
    LevelBlock *block;
    BoundingBox *bounds;
    s32 colour;

    batch = NULL;
    for (i = 0; batch == NULL && i < model->blockCount; i++) {
        block = &model->blocks[i];
        for (j = 0; batch == NULL && j < block->batchCount; j++) {
            if ((block->batches[j].flags & WAVE_BATCH_MASK) == WAVE_BATCH) {
                batch = &block->batches[j];
            }
        }
    }
    if (batch == NULL) {
        testPrint("\nCouldn't find a block to pick wave details from.\nUsing block 0 as default.");
        testPrint("\n\nBlock may be specified using 'P' on water group node.");
        i = 0;
    } else {
        i--;
    }
    bounds = &model->bounds[i];
    gWaveBlockWidth = bounds->x2 - bounds->x1;
    gWaveBlockDepth = bounds->z2 - bounds->z1;
    gWaveBlockX = bounds->x1;
    gWaveBlockZ = bounds->z1;
    gWaterBatch = batch;
    gWaterTexture = model->textures[batch->textureIndex].texture;
    colour = (batch->flags & COLOUR_CYCLE_MASK) >> BATCH_COLOUR_SHIFT;
    if (colour > 0) {
        gWaveColour = header->colourCycles[colour - 1];
    } else {
        gWaveColour = NULL;
    }
}

/* @implements 0x800BBF78 us wavesPlacePatches
   WHAT IT DOES: makes a patch for every block, on a grid that covers the level
   HOW: the grid is laid so that the first block with water fits; the patches and all that belongs to
        the swells are one piece of memory
   WAITS: no
   entry: the model; exit: the grid, gWavePatches, no swells */
void wavesPlacePatches(LevelModel *model) {
    s32 i;
    s32 j;
    s32 y;
    s32 x;
    s32 z;
    s32 grid;
    s32 tiles;
    LevelBlock *blocks;
    BoundingBox *bounds;
    WavePatch *patch;

    blocks = model->blocks;
    bounds = model->bounds;
    tiles = gWaves.tiles;
    if (gWaves.halved) {
        tiles *= 2;
    }
    gWaveMinX = bounds[0].x1;
    gWaveMaxX = bounds[0].x2;
    gWaveMinZ = bounds[0].z1;
    gWaveMaxZ = bounds[0].z2;
    for (i = 1; i < model->blockCount; i++) {
        if (bounds[i].x1 < gWaveMinX) {
            gWaveMinX = bounds[i].x1;
        }
        if (bounds[i].x2 > gWaveMaxX) {
            gWaveMaxX = bounds[i].x2;
        }
        if (bounds[i].z1 < gWaveMinZ) {
            gWaveMinZ = bounds[i].z1;
        }
        if (bounds[i].z2 > gWaveMaxZ) {
            gWaveMaxZ = bounds[i].z2;
        }
    }
    gWaveOriginX = gWaveBlockX;
    while (gWaveMinX < gWaveOriginX) {
        gWaveOriginX -= gWaveBlockWidth;
    }
    gWaveOriginZ = gWaveBlockZ;
    while (gWaveMinZ < gWaveOriginZ) {
        gWaveOriginZ -= gWaveBlockDepth;
    }
    gWaveColumns = (gWaveMaxX - gWaveOriginX) / gWaveBlockWidth + 1;
    gWaveRows = (gWaveMaxZ - gWaveOriginZ) / gWaveBlockDepth + 1;
    gSwellColumns = tiles * gWaveColumns + 1;
    if (gWaveCells != NULL) {
        memFree(gWaveCells);
    }
    gWaveCells = memAllocSafe(gWaveColumns * gWaveRows * sizeof(s32), POOL_COLOUR);
    if (gWavePatches != NULL) {
        memFree(gWavePatches);
    }
    gWavePatches = memAllocSafe(model->blockCount * sizeof(WavePatch) + gSwellColumns * SWELL_LIST +
                                     SWELLS_MAX * (sizeof(Swell) + sizeof(Object *)),
                                 POOL_COLOUR);
    gSwells = (Swell *) ((u8 *) gWavePatches + model->blockCount * sizeof(WavePatch));
    gSwellOwners = (Object **) &gSwells[SWELLS_MAX];
    gSwellLists = (u8 *) &gSwellOwners[SWELLS_MAX];
    for (i = 0; i < gSwellColumns * SWELL_LIST; i++) {
        gSwellLists[i] = NO_SWELL;
    }
    for (i = 0; i < SWELLS_MAX; i++) {
        gSwellOwners[i] = NULL;
    }
    gSwellCount = 0;
    for (i = 0; i < gWaveColumns * gWaveRows; i++) {
        gWaveCells[i] = 0;
    }
    for (i = 0; i < 64; i++) {
        gWaveRowMasks[i] = 0;
    }
    gWavePatchCount = model->blockCount;
    for (i = 0; i < gWavePatchCount; i++) {
        x = bounds[i].x1 - gWaveOriginX + PLACE_ROUNDING;
        z = bounds[i].z1 - gWaveOriginZ + PLACE_ROUNDING;
        x = (x / gWaveBlockWidth) * gWaveBlockWidth + gWaveOriginX;
        z = (z / gWaveBlockDepth) * gWaveBlockDepth + gWaveOriginZ;
        y = 0;
        for (j = 0; j < blocks[i].batchCount; j++) {
            if ((blocks[i].batches[j].flags & BATCH_WATER) && (blocks[i].batches[j].flags & BATCH_WAVE_LEVEL)) {
                y = blocks[i].vertices[blocks[i].batches[j].vertexStart].y;
            }
        }
        patch = &gWavePatches[i];
        patch->block = &blocks[i];
        patch->x = x;
        patch->y = y;
        patch->z = z;
        patch->column = (x - gWaveOriginX) / gWaveBlockWidth;
        patch->row = (z - gWaveOriginZ) / gWaveBlockDepth;
        patch->cell = patch->column + patch->row * gWaveColumns;
        patch->gridX = 0;
        patch->gridZ = 0;
        if (blocks[i].hasWaves) {
            grid = patch->column * tiles;
            while (grid >= gWaves.gridSize) {
                grid -= gWaves.gridSize;
            }
            patch->gridX = grid;
            grid = patch->row * tiles;
            while (grid >= gWaves.gridSize) {
                grid -= gWaves.gridSize;
            }
            patch->gridZ = grid;
            gWaveRowMasks[patch->row] |= 1 << patch->column;
        }
        for (j = 0; j < 4; j++) {
            patch->fade[0][j] = WAVE_FADE_MAX;
            patch->fade[1][j] = WAVE_FADE_MAX;
        }
    }
}

/* @implements 0x800BC6C8 us wavesMakeEdges
   WHAT IT DOES: makes the nine tables by which waves flatten towards the edge of what is drawn
   HOW: a quarter of a sine from 0 at the edge to 1; the middle part is all 1, the sides take it along
        one way and the corners the smaller of both ways. 0 1 2 are the far row, 3 4 5, 6 7 8
   WAITS: no
   entry: gWaves; exit: gWaveEdges */
void wavesMakeEdges(void) {
    s32 i;
    s32 j;
    s32 n;
    s32 angle;
    s32 step;
    f32 curve[CURVE_POINTS];

    step = 0x4000 / gWaves.tiles;
    angle = 0;
    for (i = 0; i < gWaves.tiles; i++) { curve[i] = mathSinf(angle); angle += step; }
    curve[0] = 0.0f;
    curve[gWaves.tiles] = 1.0f;
    n = 0;
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = 0; j <= gWaves.tiles; j++) { gWaveEdges[4][n++] = 1.0f; }
    }
    n = 0;
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = 0; j <= gWaves.tiles; j++) { gWaveEdges[1][n++] = curve[i]; }
    }
    n = 0;
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = 0; j <= gWaves.tiles; j++) { gWaveEdges[3][n++] = curve[j]; }
    }
    n = 0;
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = 0; j <= gWaves.tiles; j++) { gWaveEdges[5][n++] = curve[gWaves.tiles - j]; }
    }
    n = 0;
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = 0; j <= gWaves.tiles; j++) { gWaveEdges[7][n++] = curve[gWaves.tiles - i]; }
    }
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = i; j <= gWaves.tiles; j++) {
            gWaveEdges[0][i * (gWaves.tiles + 1) + j] = curve[i];
            gWaveEdges[0][j * (gWaves.tiles + 1) + i] = curve[i];
        }
    }
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = i; j <= gWaves.tiles; j++) {
            gWaveEdges[2][i * (gWaves.tiles + 1) + gWaves.tiles - j] = curve[i];
            gWaveEdges[2][j * (gWaves.tiles + 1) + gWaves.tiles - i] = curve[i];
        }
    }
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = i; j <= gWaves.tiles; j++) {
            gWaveEdges[6][gWaves.tiles * (gWaves.tiles + 1) - i * (gWaves.tiles + 1) + j] = curve[i];
            gWaveEdges[6][gWaves.tiles * (gWaves.tiles + 1) - j * (gWaves.tiles + 1) + i] = curve[i];
        }
    }
    for (i = 0; i <= gWaves.tiles; i++) {
        for (j = i; j <= gWaves.tiles; j++) {
            gWaveEdges[8][gWaves.tiles * (gWaves.tiles + 1) - i * (gWaves.tiles + 1) + gWaves.tiles - j] = curve[i];
            gWaveEdges[8][gWaves.tiles * (gWaves.tiles + 1) - j * (gWaves.tiles + 1) + gWaves.tiles - i] = curve[i];
        }
    }
}

/* @implements 0x800BCC70 us wavesMeasureDepths
   WHAT IT DOES: finds how deep the water is under each corner of its tiles
   HOW: the heights of the block there: 0 where ground is above the water, 255 where nothing is or
        the ground is as high. Then patches that touch share the mean along their sides, and at their
        corners the mean of up to four
   WAITS: no
   entry: the model; exit: gWaveDepths */
void wavesMeasureDepths(LevelModel *model) {
    s32 i;                              /* the patch */
    s32 column;
    s32 row;
    s32 count;
    s32 m;
    s32 n;
    s32 cell;
    s32 a;
    s32 nextCell;
    s32 k;
    s32 depth;
    s32 tiles;
    s32 near[8];                        /* the patches around it, -1: none */
    f32 x;
    f32 y;
    f32 z;
    f32 tileX;
    f32 tileZ;
    f32 heights[MAX_HEIGHTS];
    f32 *offsets;
    WaveCell *cells;
    WaveCorners *corners;

    tiles = gWaves.tiles;
    if (gWaves.halved) {
        tiles *= 2;
    }
    gWaveDepthsPerPatch = (tiles + 1) * (tiles + 1);
    if (gWaveDepths != NULL) {
        memFree(gWaveDepths);
    }
    gWaveDepths = memAllocSafe(model->blockCount * gWaveDepthsPerPatch, POOL_COLOUR);
    corners = memAllocSafe(model->blockCount * sizeof(WaveCorners), POOL_COLOUR);
    cells = memAllocSafe(gWaveColumns * gWaveRows * sizeof(WaveCell), POOL_COLOUR);
    offsets = memAllocSafe(tiles * sizeof(f32) + sizeof(f32), POOL_COLOUR);
    for (count = 0; count < gWaveColumns * gWaveRows; count++) {
        cells[count].patch = NO_PATCH;
        cells[count].depth = NO_PATCH;
    }
    for (column = 0; column <= tiles; column++) {
        offsets[column] = ((f32) (tiles - (column << 1)) / tiles) * 8.0f;
    }
    tileX = gWaveBlockSizeX / tiles;
    tileZ = gWaveBlockSizeZ / tiles;
    cell = 0;
    for (i = 0; i < model->blockCount; i++) {
        if (gWaveRowMasks[gWavePatches[i].row] & (1 << gWavePatches[i].column)) {
            cells[gWavePatches[i].row * gWaveColumns + gWavePatches[i].column].patch = i;
            cells[gWavePatches[i].row * gWaveColumns + gWavePatches[i].column].depth = cell;
            y = gWavePatches[i].y;
            z = gWavePatches[i].z;
            for (row = 0; row <= tiles; row++) {
                x = gWavePatches[i].x;
                for (column = 0; column <= tiles; column++) {
                    count = blockHeightsAt(i, offsets[column] + x, offsets[row] + z, heights);
                    if (count == 0) {
                        depth = NO_DEPTH;
                    } else {
                        m = 0;
                        while (m < count - 1 && heights[m] >= y) {
                            m++;
                        }
                        if (y < heights[m]) {
                            depth = 0;
                        } else if (y == heights[m]) {
                            depth = NO_DEPTH;
                        } else {
                            depth = (y - heights[m]) * gWaves.depthScale;
                            if (depth >= 512) {
                                depth = 511;
                            }
                            depth >>= 1;
                        }
                    }
                    gWaveDepths[cell] = depth;
                    cell++;
                    x += tileX;
                }
                z += tileZ;
            }
        } else {
            for (column = 0; column < gWaveDepthsPerPatch; column++, cell++) { gWaveDepths[cell] = NO_DEPTH; }
        }
    }
    for (row = 0; row < gWaveRows; row++) {
        for (column = 0; column < gWaveColumns; column++) {
            n = cells[row * gWaveColumns + column].depth;
            if (n != NO_PATCH) {
                if (row < gWaveRows - 1) {
                    k = cells[(row + 1) * gWaveColumns + column].depth;
                    if (k != NO_PATCH) {
                        a = (tiles + 1) * tiles + n + 1;
                        nextCell = k + 1;
                        for (count = 0; count < tiles - 1; count++) {
                            depth = (gWaveDepths[a] + gWaveDepths[nextCell]) >> 1;
                            gWaveDepths[a] = depth;
                            gWaveDepths[nextCell] = depth;
                            a++;
                            nextCell++;
                        }
                    }
                }
                if (column < gWaveColumns - 1) {
                    k = cells[row * gWaveColumns + column + 1].depth;
                    if (k != NO_PATCH) {
                        a = tiles * 2 + n + 1;
                        nextCell = k + tiles + 1;
                        for (count = 0; count < tiles - 1; count++) {
                            depth = (gWaveDepths[a] + gWaveDepths[nextCell]) >> 1;
                            gWaveDepths[a] = depth;
                            gWaveDepths[nextCell] = depth;
                            a += tiles + 1;
                            nextCell += tiles + 1;
                        }
                    }
                }
            }
        }
    }
    n = 0;
    for (i = 0; i < model->blockCount; i++, n += gWaveDepthsPerPatch) {
        corners[i].depth[0] = gWaveDepths[n];
        corners[i].depth[1] = gWaveDepths[n + tiles];
        corners[i].depth[2] = gWaveDepths[n + (tiles + 1) * tiles];
        corners[i].depth[3] = gWaveDepths[n + (tiles + 1) * (tiles + 1) - 1];
    }
    n = 0;
    for (i = 0; i < model->blockCount; i++, n += gWaveDepthsPerPatch) {
        cell = gWavePatches[i].row * gWaveColumns + gWavePatches[i].column;
        if (cells[cell].patch != NO_PATCH) {
            for (count = 0; count < 8; count++) {
                near[count] = NO_PATCH;
            }
            if (gWavePatches[i].row > 0) {
                if (gWavePatches[i].column > 0) {
                    near[0] = cells[cell - gWaveColumns - 1].patch;
                }
                near[1] = cells[cell - gWaveColumns].patch;
                if (gWavePatches[i].column < gWaveColumns - 1) {
                    near[2] = cells[cell - gWaveColumns + 1].patch;
                }
            }
            if (gWavePatches[i].column > 0) {
                near[3] = cells[cell - 1].patch;
            }
            if (gWavePatches[i].column < gWaveColumns - 1) {
                near[4] = cells[cell + 1].patch;
            }
            if (gWavePatches[i].row < gWaveRows - 1) {
                if (gWavePatches[i].column > 0) {
                    near[5] = cells[cell + gWaveColumns - 1].patch;
                }
                near[6] = cells[cell + gWaveColumns].patch;
                if (gWavePatches[i].column < gWaveColumns - 1) {
                    near[7] = cells[cell + gWaveColumns + 1].patch;
                }
            }
            depth = corners[i].depth[0];
            count = 1;
            if (near[0] != NO_PATCH) {
                depth += corners[near[0]].depth[3];
                count++;
            }
            if (near[1] != NO_PATCH) {
                depth += corners[near[1]].depth[2];
                count++;
            }
            if (near[3] != NO_PATCH) {
                depth += corners[near[3]].depth[1];
                count++;
            }
            gWaveDepths[n] = depth / count;
            depth = corners[i].depth[1];
            count = 1;
            if (near[1] != NO_PATCH) {
                depth += corners[near[1]].depth[3];
                count++;
            }
            if (near[2] != NO_PATCH) {
                depth += corners[near[2]].depth[2];
                count++;
            }
            if (near[4] != NO_PATCH) {
                depth += corners[near[4]].depth[0];
                count++;
            }
            gWaveDepths[n + tiles] = depth / count;
            depth = corners[i].depth[2];
            count = 1;
            if (near[3] != NO_PATCH) {
                depth += corners[near[3]].depth[3];
                count++;
            }
            if (near[5] != NO_PATCH) {
                depth += corners[near[5]].depth[1];
                count++;
            }
            if (near[6] != NO_PATCH) {
                depth += corners[near[6]].depth[0];
                count++;
            }
            gWaveDepths[n + (tiles + 1) * tiles] = depth / count;
            depth = corners[i].depth[3];
            count = 1;
            if (near[4] != NO_PATCH) {
                depth += corners[near[4]].depth[2];
                count++;
            }
            if (near[6] != NO_PATCH) {
                depth += corners[near[6]].depth[1];
                count++;
            }
            if (near[7] != NO_PATCH) {
                depth += corners[near[7]].depth[0];
                count++;
            }
            gWaveDepths[n + (tiles + 1) * (tiles + 1) - 1] = depth / count;
        }
    }
    memFree(offsets);
    memFree(cells);
    memFree(corners);
}

