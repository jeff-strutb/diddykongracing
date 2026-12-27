/* wavegrid.c: the moving water of a level whose blocks lie on no grid, as the tracks of the DS cartridge.
 * There a patch is a cell of a grid the level's header gives, and not a block: the water of the blocks is
 * cut at the grid's lines when the pack is made, and a cell has water of one height at most. Of a cell only
 * the tiles with water are drawn. In every other level a patch is a block and has its number.
 */
#include "waves.h"

#define WAVE_BATCH_MASK 0x01002100
#define WAVE_BATCH 0x01002000           /* as in waveblocks.c */
#define SAMPLES 8                       /* places along a tile's side looked at for water */
#define NO_DEPTH 255
#define MAX_HEIGHTS 32

s32 gWaveGrid;                          /* 1: this level is one of those */

/* the cell a place is in, -1: outside */
static s32 waveCellAt(f32 x, f32 z) {
    s32 column;
    s32 row;

    if (x < gWaveOriginX || z < gWaveOriginZ) {
        return -1;
    }
    column = (x - gWaveOriginX) / gWaveBlockWidth;
    row = (z - gWaveOriginZ) / gWaveBlockDepth;
    if (column >= gWaveColumns || row >= gWaveRows) {
        return -1;
    }
    return column + row * gWaveColumns;
}

static s32 wavePatchOfCell(s32 cell) {
    s32 i;

    for (i = 0; i < gWavePatchCount; i++) {
        if (gWavePatches[i].cell == cell) {
            return i;
        }
    }
    return -1;
}

/* the cell of a batch: all its triangles are in one */
static s32 waveCellOfBatch(const LevelBlock *block, const TriangleBatch *batch) {
    const Triangle *triangle;
    const Vertex *vertices;
    s32 a;
    s32 b;
    s32 c;

    triangle = &block->triangles[batch->triangleStart];
    vertices = &block->vertices[batch->vertexStart];
    a = triangle->vi.s.vi0;
    b = triangle->vi.s.vi1;
    c = triangle->vi.s.vi2;
    return waveCellAt((vertices[a].x + vertices[b].x + vertices[c].x) / 3.0f,
                      (vertices[a].z + vertices[b].z + vertices[c].z) / 3.0f);
}

/* waveGridTiles: marks the tiles of a patch that a triangle of water covers
   Entry: the patch, the corners; exit: its wet */
static void waveGridTiles(WavePatch *patch, const Vertex *a, const Vertex *b, const Vertex *c) {
    s32 row;
    s32 column;
    s32 i;
    f32 x;
    f32 z;
    f32 whole;
    f32 partA;
    f32 partB;

    whole = (f32) (b->z - c->z) * (a->x - c->x) + (f32) (c->x - b->x) * (a->z - c->z);
    if (whole == 0.0f) {
        return;
    }
    for (row = 0; row < gWaves.tiles; row++) {
        for (column = 0; column < gWaves.tiles; column++) {
            for (i = 0; i < SAMPLES * SAMPLES && !(patch->wet[row] >> column & 1); i++) {
                x = patch->x + (column + (i % SAMPLES + 0.5f) / SAMPLES) * gWaveBlockWidth / gWaves.tiles - c->x;
                z = patch->z + (row + (i / SAMPLES + 0.5f) / SAMPLES) * gWaveBlockDepth / gWaves.tiles - c->z;
                partA = ((b->z - c->z) * x + (c->x - b->x) * z) / whole;
                partB = ((c->z - a->z) * x + (a->x - c->x) * z) / whole;
                if (partA >= 0.0f && partB >= 0.0f && partA + partB <= 1.0f) {
                    patch->wet[row] |= 1 << column;
                }
            }
        }
    }
}

/* the tiles along a side of a cell */
static s32 waveGridTilesAcross(void) {
    return gWaves.halved ? gWaves.tiles * 2 : gWaves.tiles;
}

/* waveGridPlace
   WHAT IT DOES: makes the patches, one for each cell with water
   HOW: from the batches of moving water, which each lie in one cell
   entry: the model, the grid; exit: gWavePatches, gWavePatchCount, gWaveRowMasks */
void waveGridPlace(LevelModel *model) {
    LevelBlock *block;
    TriangleBatch *batch;
    WavePatch *patch;
    Vertex *vertices;
    s32 cell;
    s32 found;
    s32 tiles;
    s32 i;
    s32 j;
    s32 k;

    tiles = waveGridTilesAcross();
    gWavePatchCount = 0;
    for (i = 0; i < model->blockCount; i++) {
        block = &model->blocks[i];
        for (j = 0; j < block->batchCount; j++) {
            batch = &block->batches[j];
            cell = (batch->flags & WAVE_BATCH_MASK) == WAVE_BATCH ? waveCellOfBatch(block, batch) : -1;
            if (cell < 0) {
                continue;
            }
            vertices = &block->vertices[batch->vertexStart];
            found = wavePatchOfCell(cell);
            if (found < 0) {
                found = gWavePatchCount++;
                patch = &gWavePatches[found];
                memset(patch, 0, sizeof(WavePatch));
                patch->cell = cell;
                patch->column = cell % gWaveColumns;
                patch->row = cell / gWaveColumns;
                patch->x = gWaveOriginX + patch->column * gWaveBlockWidth;
                patch->y = vertices[0].y;
                patch->z = gWaveOriginZ + patch->row * gWaveBlockDepth;
                patch->gridX = patch->column * tiles % gWaves.gridSize;
                patch->gridZ = patch->row * tiles % gWaves.gridSize;
                patch->whole = gTrackHeader->waveWhole;
                memset(patch->fade, WAVE_FADE_MAX, sizeof(patch->fade));
                gWaveRowMasks[patch->row] |= 1 << (patch->column & 31);
            }
            patch = &gWavePatches[found];
            patch->blocks |= 1ull << i;
            if (batch->flags & BATCH_WAVE_LEVEL) {
                patch->y = vertices[0].y;
            }
            for (k = batch->triangleStart; k < batch[1].triangleStart && !patch->whole; k++) {
                waveGridTiles(patch, &vertices[block->triangles[k].vi.s.vi0], &vertices[block->triangles[k].vi.s.vi1],
                              &vertices[block->triangles[k].vi.s.vi2]);
            }
        }
    }
}

/* waveGridDepths
   WHAT IT DOES: finds how deep the water is under each corner of its tiles
   HOW: down to the highest ground below it, of any block; 255 where there is none, 0 where only higher
        ground is. Cells that touch find the same at their common corners
   entry: the model; exit: gWaveDepths */
void waveGridDepths(LevelModel *model) {
    WavePatch *patch;
    f32 heights[MAX_HEIGHTS];
    f32 x;
    f32 z;
    f32 y;
    f32 below;
    s32 above;
    s32 tiles;
    s32 depth;
    s32 at;
    s32 count;
    s32 row;
    s32 column;
    s32 i;
    s32 j;
    s32 k;

    tiles = waveGridTilesAcross();
    gWaveDepthsPerPatch = (tiles + 1) * (tiles + 1);
    if (gWaveDepths != NULL) {
        memFree(gWaveDepths);
    }
    gWaveDepths = memAllocSafe(gWavePatchCount * gWaveDepthsPerPatch, 0xFFFFFF);
    at = 0;
    for (i = 0; i < gWavePatchCount; i++) {
        patch = &gWavePatches[i];
        y = patch->y;
        for (row = 0; row <= tiles; row++) {
            for (column = 0; column <= tiles; column++) {
                x = patch->x + (f32) column * gWaveBlockWidth / tiles;
                z = patch->z + (f32) row * gWaveBlockDepth / tiles;
                above = FALSE;
                below = -100000.0f;
                for (j = 0; j < model->blockCount; j++) {
                    count = blockHeightsAt(j, x, z, heights);
                    for (k = 0; k < count; k++) {
                        if (heights[k] > y) {
                            above = TRUE;
                        } else if (heights[k] < y - 0.5f && heights[k] > below) {
                            below = heights[k];
                        }
                    }
                }
                if (below > -100000.0f) {
                    depth = (y - below) * gWaves.depthScale;
                    depth = MIN(depth, 511) >> 1;
                } else {
                    depth = above ? 0 : NO_DEPTH;
                }
                gWaveDepths[at++] = depth;
            }
        }
    }
}

/* waveGridAddBlock: puts the patches near the camera that a visible block has water in on the list to draw
   Entry: the block; exit: gWaveVisible */
void waveGridAddBlock(LevelBlock *block) {
    s32 i;
    s32 j;

    for (i = 0; i < gWavePatchCount; i++) {
        if (!(gWavePatches[i].blocks >> (block - gLevelModel->blocks) & 1) || gWaveCells[gWavePatches[i].cell] == 0) {
            continue;
        }
        for (j = 0; j < gWaveVisibleCount && gWaveVisible[j] != i; j++) {
        }
        if (j == gWaveVisibleCount) {
            gWaveVisible[gWaveVisibleCount++] = i;
        }
    }
}

/* waveBatchHidden: whether waves are drawn in place of a batch of water
   Entry: its block, the batch, what wavesAddBlock said of the block; exit: 1 or 0 */
s32 waveBatchHidden(LevelBlock *block, TriangleBatch *batch, s32 hasWaves) {
    s32 cell;

    if (!gWaveGrid || !gWaveBlockCount) {
        return hasWaves;
    }
    if ((batch->flags & WAVE_BATCH_MASK) != WAVE_BATCH) {
        return FALSE;
    }
    cell = waveCellOfBatch(block, batch);
    return cell >= 0 && gWaveCells[cell] != 0;
}

/* waveGridPatchAt: the patch whose cell a place is in, -1: it has no waves */
s32 waveGridPatchAt(f32 x, f32 z) {
    s32 cell;

    cell = gWaveGrid && gWaveBlockCount ? waveCellAt(x, z) : -1;
    return cell < 0 ? -1 : wavePatchOfCell(cell);
}

/* wavePatchAt: the patch whose waves a place in a block has
   Entry: the block's number, which there must be, the place; exit: the patch, -1: still water or none */
s32 wavePatchAt(s32 block, f32 x, f32 z) {
    WavePatch *patch;
    s32 found;
    s32 row;
    s32 column;

    if (!gWaveBlockCount) {
        return -1;
    }
    if (!gWaveGrid) {
        return gLevelModel->blocks[block].hasWaves ? block : -1;
    }
    found = waveGridPatchAt(x, z);
    if (found >= 0 && !gWavePatches[found].whole) {
        patch = &gWavePatches[found];
        column = (x - patch->x) * gWaves.tiles / gWaveBlockWidth;
        row = (z - patch->z) * gWaves.tiles / gWaveBlockDepth;
        column = MIN(column, gWaves.tiles - 1);
        row = MIN(row, gWaves.tiles - 1);
        if (!(patch->wet[row] >> column & 1)) {
            found = -1;
        }
    }
    return found;
}

/* waveGridPatchIn: the patches a rectangle touches, one after the other
   Entry: the last one or -1, the rectangle; exit: the next, -1: no more */
s32 waveGridPatchIn(s32 patch, f32 x1, f32 z1, f32 x2, f32 z2) {
    for (patch++; patch < gWavePatchCount; patch++) {
        if (x2 > gWavePatches[patch].x && x1 < gWavePatches[patch].x + gWaveBlockWidth && z2 > gWavePatches[patch].z
            && z1 < gWavePatches[patch].z + gWaveBlockDepth) {
            return patch;
        }
    }
    return -1;
}
