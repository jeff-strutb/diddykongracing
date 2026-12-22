/* wavetriangles.c: the moving water for others: its triangles for what is drawn on it, and the heights
 * at one place for what floats there.
 */
#include "waves.h"

#define POOL_COLOUR 0xFFFFFF
#define HEIGHTS_MAX 298
#define TRACK_LIMIT 128                 /* what fits in 8 bits */

f32 swellHeightAt(s32 patch, s32 column, s32 row);

/* @implements 0x800BDC80 us waveTrianglesIn
   WHAT IT DOES: gives the triangles of a patch's water that lie in a rectangle, and their planes
   HOW: makes the heights of the corners again, then two triangles for each tile. For the last row it
        divides by the tile's width and not its depth, and a row of depths counts one short
   WAITS: no
   entry: the patch, room for triangles and planes, the rectangle; exit: how many */
s32 waveTrianglesIn(s32 patch, WaveTriangle *triangles, Plane *planes, f32 x1, f32 z1, f32 x2, f32 z2) {
    s32 tiles;
    s32 left;
    s32 near;
    s32 i;
    s32 j;
    s32 right;
    s32 far;
    s32 gridX;
    s32 gridZ;
    s32 firstDepth;
    s32 depth;                          /* not used, the frame has room for it */
    s32 phase;
    s32 column;
    s32 n;
    s32 d;
    s16 fromZ;
    s16 toZ;
    s16 fromX;
    s16 toX;
    s16 heights[HEIGHTS_MAX];
    f32 depthStep;
    f32 share;
    f32 tileX;
    f32 tileZ;
    f32 height;
    f32 normalX;
    f32 normalY;
    f32 normalZ;
    f32 squareY;

    firstDepth = patch * gWaveDepthsPerPatch;
    tileX = gWaveTileX;
    tileZ = gWaveTileZ;
    depthStep = (1.0f - gWaves.shorePower) / 127.0f;
    if (gWaves.halved) {
        tileX *= 0.5;
        tileZ *= 0.5;
        tiles = gWaves.tiles * 2;
        share = 0.5f;
    } else {
        tiles = gWaves.tiles;
        share = 1.0f;
    }
    x1 -= gWavePatches[patch].x;
    z1 -= gWavePatches[patch].z;
    x2 -= gWavePatches[patch].x;
    z2 -= gWavePatches[patch].z;
    if (x1 < 0.0f) {
        left = 0;
    } else {
        left = x1 / tileX;
    }
    if (z1 < 0.0f) {
        near = 0;
    } else {
        near = z1 / tileZ;
    }
    if (x2 >= gWaveBlockSizeX) {
        right = tiles;
    } else {
        right = (s32) (x2 / tileX) + 1;
    }
    if (z2 >= gWaveBlockSizeZ) {
        far = tiles;
    } else {
        far = (s32) (z2 / tileX) + 1;
    }
    gridX = gWavePatches[patch].gridX + left;
    while (gridX >= gWaves.gridSize) {
        gridX -= gWaves.gridSize;
    }
    gridZ = gWavePatches[patch].gridZ + near;
    while (gridZ >= gWaves.gridSize) {
        gridZ -= gWaves.gridSize;
    }
    for (i = near, n = 0; i <= far; i++) {
        column = gridX;
        phase = gridZ * gWaves.gridSize + gridX;
        d = firstDepth + left + i * tiles;
        for (j = left; j <= right; j++) {
            height = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
            if (gSwellCount > 0) {
                height += swellHeightAt(patch, j, i);
            }
            if (gWaveDepths[d] < 127) {
                height *= gWaves.shorePower + (s32) gWaveDepths[d] * depthStep;
            }
            heights[n] = gWavePatches[patch].y + (s16) (height * share);
            n++;
            d++;
            column++;
            phase++;
            if (column >= gWaves.gridSize) {
                column -= gWaves.gridSize;
                phase -= gWaves.gridSize;
            }
        }
        gridZ++;
        if (gridZ >= gWaves.gridSize) {
            gridZ -= gWaves.gridSize;
        }
    }
    normalY = tileX * tileZ;
    squareY = normalY * normalY;
    n = 0;
    tiles = right - left + 1;
    fromZ = gWavePatches[patch].z + (s16) (near * tileZ);
    for (i = near; i < far; i++) {
        toZ = gWavePatches[patch].z + (s16) ((i + 1) * tileZ);
        fromX = gWavePatches[patch].x + (s16) (left * tileX);
        for (j = left; j < right; j++) {
            toX = gWavePatches[patch].x + (s16) ((j + 1) * tileX);
            triangles[n].corners[0].x = fromX;
            triangles[n].corners[1].x = fromX;
            triangles[n].corners[2].x = toX;
            triangles[n].corners[0].y = heights[(j - left) + (i - near) * tiles];
            triangles[n].corners[1].y = heights[(j - left) + (i - near + 1) * tiles];
            triangles[n].corners[2].y = heights[(j + 1 - left) + (i - near) * tiles];
            triangles[n].corners[0].z = fromZ;
            triangles[n].corners[1].z = toZ;
            triangles[n].corners[2].z = fromZ;
            normalX = (triangles[n].corners[0].y - triangles[n].corners[2].y) * tileZ;
            normalZ = (triangles[n].corners[0].y - triangles[n].corners[1].y) * tileX;
            depthStep = sqrtf(normalX * normalX + squareY + normalZ * normalZ);
            if (depthStep > 0.0f) {
                depthStep = 1 / depthStep;
                planes[n].a = normalX * depthStep;
                planes[n].b = normalY * depthStep;
                planes[n].c = normalZ * depthStep;
                planes[n].d = -(triangles[n].corners[0].x * planes[n].a + triangles[n].corners[0].y * planes[n].b +
                                triangles[n].corners[0].z * planes[n].c);
                n++;
            }
            triangles[n].corners[0].x = toX;
            triangles[n].corners[1].x = fromX;
            triangles[n].corners[2].x = toX;
            triangles[n].corners[0].y = heights[(j - left) + (i - near) * tiles + 1];
            triangles[n].corners[1].y = heights[(j - left) + (i - near + 1) * tiles];
            triangles[n].corners[2].y = heights[(j + 1 - left) + (i - near + 1) * tiles];
            triangles[n].corners[0].z = fromZ;
            triangles[n].corners[1].z = toZ;
            triangles[n].corners[2].z = toZ;
            normalX = (triangles[n].corners[1].y - triangles[n].corners[2].y) * tileZ;
            normalZ = (triangles[n].corners[0].y - triangles[n].corners[2].y) * tileX;
            depthStep = sqrtf(normalX * normalX + squareY + normalZ * normalZ);
            if (depthStep > 0.0f) {
                depthStep = 1 / depthStep;
                planes[n].a = normalX * depthStep;
                planes[n].b = normalY * depthStep;
                planes[n].c = normalZ * depthStep;
                planes[n].d = -(triangles[n].corners[0].x * planes[n].a + triangles[n].corners[0].y * planes[n].b +
                                triangles[n].corners[0].z * planes[n].c);
                n++;
            }
            fromX = toX;
        }
        fromZ = toZ;
    }
    return n;
}

/* @implements 0x800BE654 us waveTrackMake
   WHAT IT DOES: writes down how high the water will be at one place over a whole turn of the waves
   HOW: as waveHeightAt, for every second step, without swells and power. The heights are kept in 8
        bits; when one does not fit, all are shifted right
   WAITS: no
   entry: the patch, x, z; exit: the track in memory of its own, NULL when there are no waves */
WaveTrack *waveTrackMake(s32 patch, f32 x, f32 z) {
    f32 planeX;
    f32 height0;
    f32 height1;
    f32 height2;
    f32 tileX;
    f32 tileZ;
    f32 depthStep;
    f32 length;
    s32 column;
    s32 row;
    s32 gridX;
    s32 gridZ;
    s32 perRow;
    s32 firstDepth;
    s32 nearCorner;
    s32 depth;
    s16 limit;
    s16 shift;
    s16 i;
    s16 j;
    f32 normalX;
    f32 normalY;
    f32 normalZ;
    f32 upright;
    s32 value;
    s32 points[3];
    s32 phases[6];
    s32 depths[3];
    f32 scales[3];
    WaveTrack *track;

    limit = TRACK_LIMIT;
    track = NULL;
    if (gWaveHeights != NULL && patch >= 0 && patch < gWavePatchCount) {
        track = memAllocSafe((gWaves.steps >> 1) + 14, POOL_COLOUR);
        track->y = gWavePatches[patch].y;
        track->shift = 0;
        track->unread = 1;
        track->time = 0;
        track->steps = gWaves.steps;
        firstDepth = patch * gWaveDepthsPerPatch;
        tileZ = gWaveTileZ;
        tileX = gWaveTileX;
        depthStep = (1.0f - gWaves.shorePower) / 127.0f;
        if (gWaves.halved) {
            tileZ *= 0.5f;
            tileX *= 0.5f;
            perRow = gWaves.tiles * 2 + 1;
        } else {
            perRow = gWaves.tiles + 1;
        }
        x -= gWavePatches[patch].x;
        if (x < 0.0f) { x = 0.0f; } else if (x >= gWaveBlockSizeX) { x = gWaveBlockSizeX - 1; }
        z -= gWavePatches[patch].z;
        if (z < 0.0f) { z = 0.0f; } else if (z >= gWaveBlockSizeZ) { z = gWaveBlockSizeZ - 1; }
        column = x / tileX;
        row = z / tileZ;
        track->patch = patch;
        track->column = column;
        track->row = row;
        x -= column * tileX;
        z -= row * tileZ;
        gridX = gWavePatches[patch].gridX + column;
        while (gridX >= gWaves.gridSize) {
            gridX -= gWaves.gridSize;
        }
        gridZ = gWavePatches[patch].gridZ + row;
        while (gridZ >= gWaves.gridSize) {
            gridZ -= gWaves.gridSize;
        }
        nearCorner = 0;
        if (z != tileZ && x < ((tileZ - z) / tileZ) * tileX) {
            nearCorner = 1;
        }
        if (nearCorner) {
            points[0] = gridZ * gWaves.gridSize + gridX;
            if (gridZ + 1 >= gWaves.gridSize) {
                points[1] = gridX;
            } else {
                points[1] = (gridZ + 1) * gWaves.gridSize + gridX;
            }
            if (gridX + 1 >= gWaves.gridSize) {
                points[2] = gridZ * gWaves.gridSize;
            } else {
                points[2] = gridZ * gWaves.gridSize + gridX + 1;
            }
            depths[0] = firstDepth + column + row * perRow;
            depths[1] = firstDepth + column + (row + 1) * perRow;
            depths[2] = firstDepth + column + row * perRow + 1;
            planeX = 0.0f;
        } else {
            if (gridX + 1 >= gWaves.gridSize) {
                points[0] = gridZ * gWaves.gridSize;
            } else {
                points[0] = gridX + 1 + gridZ * gWaves.gridSize;
            }
            if (gridZ + 1 >= gWaves.gridSize) {
                points[1] = gridX;
            } else {
                points[1] = (gridZ + 1) * gWaves.gridSize + gridX;
            }
            if (gridX + 1 >= gWaves.gridSize) {
                points[2] = 0;
            } else {
                points[2] = gridX + 1;
            }
            if (gridZ + 1 < gWaves.gridSize) {
                points[2] += (gridZ + 1) * gWaves.gridSize;
            }
            depths[0] = column + firstDepth + row * perRow + 1;
            depths[1] = column + firstDepth + (row + 1) * perRow;
            depths[2] = column + firstDepth + (row + 1) * perRow + 1;
            planeX = tileX;
        }
        for (i = 0; i < 3; i++) {
            phases[i * 2] = gWavePhases[points[i]].a;
            phases[i * 2 + 1] = gWavePhases[points[i]].b;
            scales[i] = 1.0f;
            depth = gWaveDepths[depths[i]];
            if (depth < 127) {
                scales[i] *= gWaves.shorePower + depth * depthStep;
            }
        }
        if (gWaves.halved) {
            scales[0] *= 0.5;
            scales[1] *= 0.5;
            scales[2] *= 0.5;
        }
        for (i = 0; i < gWaves.steps >> 1; i++) {
            height0 = (gWaveHeights[phases[0]] + gWaveHeights[phases[1]]) * scales[0];
            height1 = (gWaveHeights[phases[2]] + gWaveHeights[phases[3]]) * scales[1];
            height2 = (gWaveHeights[phases[4]] + gWaveHeights[phases[5]]) * scales[2];
            if (nearCorner) {
                normalX = (height0 - height2) * tileZ;
                normalZ = (height0 - height1) * tileX;
            } else {
                normalX = (height1 - height2) * tileZ;
                normalZ = (height0 - height2) * tileX;
            }
            length = sqrtf(normalX * normalX + (tileZ * tileX) * (tileZ * tileX) + normalZ * normalZ);
            normalX /= length;
            upright = tileZ * tileX / length;
            normalZ /= length;
            value = (((normalX * x + normalZ * z) - (planeX * normalX + height0 * upright)) * 16.0f) / upright;
            value = -value;
            if (value >= limit || value < -limit) {
                shift = 0;
                do {
                    limit += limit;
                    shift++;
                } while (value >= limit || value < -limit);
                for (j = 0; j < i; j++) {
                    track->heights[j] >>= shift;
                }
                track->shift += shift;
            }
            track->heights[i] = value >> track->shift;
            for (j = 0; j < 6; j++) {
                phases[j] += 2;
                while (phases[j] >= gWaves.steps) {
                    phases[j] -= gWaves.steps;
                }
            }
        }
    }
    return track;
}

/* @implements 0x800BEEB4 us waveTrackNext
   WHAT IT DOES: moves a track on and gives the height of the water at its place
   HOW: between two heights the mean; then the power of the waves and the swells
   WAITS: no
   entry: the track, frames passed; exit: the height */
f32 waveTrackNext(WaveTrack *track, s32 updateRate) {
    s32 value;
    f32 y;

    track->time += updateRate;
    while (track->time >= track->steps) {
        track->time -= track->steps;
    }
    value = track->heights[track->time >> 1];
    if (track->time & 1) {
        if (track->time + 1 >= track->steps) {
            value += track->heights[0];
        } else {
            value += track->heights[(track->time >> 1) + 1];
        }
        if (track->shift > 0) {
            value <<= track->shift - 1;
        } else {
            value >>= 1;
        }
    } else {
        value <<= track->shift;
    }
    y = (f32) value * 0.0625 + (f32) track->y;
    y *= gWaves.power;
    y += swellHeightAt(track->patch, track->column, track->row);
    return y;
}
