/* waves.c: moves the waves, makes the vertices of the water near a camera, and draws it. */
#include "waves.h"

#define PIECE_MASK 0xFF
#define HALF_COLUMNS 9
#define G_ZBUFFER 0x00000001
#define G_FOG 0x00010000
#define PLAIN_DARKEST 255               /* the plain water has one shade */
#define PLAIN_BRIGHTEST 255
#define FRAME_SHIFT 14                  /* a batch keeps its frame in quarters of a step */
#define COMBINE_TWO_0 0xFC2266AC        /* the still texture shows through the moving one */
#define COMBINE_TWO_1 0x1010923F
#define COMBINE_ONE_0 0xFC567E04
#define COMBINE_ONE_1 0x1FFCF7F8
#define OTHER_MODE 0x182C0F
#define RENDER_TWO_SOLID 0x001045D8
#define RENDER_TWO 0x00112078
#define RENDER_ONE 0xC8112078

extern f32 gWaveHeightMin;
extern f32 gWaveHeightMax;
extern Gfx *gWaveDL;
extern Mtx *gWaveMtx;

/* wavesClearView
   WHAT IT DOES: forgets which parts of the water were seen by the last view
   HOW: no patches to draw, all cells 0
   entry: nothing; exit: nothing */
void wavesClearView(void) {
    s32 i;

    gWaveVisibleCount = 0;
    for (i = 0; i < gWaveColumns * gWaveRows; i++) {
        gWaveCells[i] = 0;
    }
}

/* waveViewOf: which view's waves a camera has
   In a level with one view the second of two adventurers' camera can stand in the first one's place
   Entry: the camera; exit: the view */
static s32 waveViewOf(s32 camera) {
    return camera < gWaveViewports ? camera : 0;
}

/* wavesFindView
   WHAT IT DOES: finds the parts of the water around the camera, which get waves
   HOW: 3 by 3 or 5 by 5 parts; each cell in there gets the part's number, and each part a place in
        gWaveView. When patches are halved the parts are quarters, and a cell has a byte for each
   entry: where the camera is, the view, retraces passed; exit: gWaveView, gWaveCells */
void wavesFindView(s32 x, s32 y, s32 z, s32 view, s32 updateRate) {
    s32 column;
    s32 row;
    s32 c;
    s32 startX;
    s32 halfX;
    s32 halfZ;
    s32 across;
    s32 down;
    s32 cell;
    s32 count;
    s32 i;

    column = (x - gWaveOriginX) / gWaveBlockWidth;
    row = (z - gWaveOriginZ) / gWaveBlockDepth;
    for (i = 0; i < WAVE_VIEW_MAX; i++) { gWaveView[i].patch = -1; }
    if (gWaves.halved) {
        x = x - column * gWaveBlockWidth - gWaveOriginX;
        z = z - row * gWaveBlockDepth - gWaveOriginZ;
        if (x > gWaveBlockWidth >> 1) {
            startX = 8;
        } else {
            startX = 0;
        }
        if (z > gWaveBlockDepth >> 1) {
            halfZ = 16;
        } else {
            halfZ = 0;
        }
        startX -= (gWaves.viewSize >> 1) << 3;
        while (startX < 0) {
            startX += 16;
            column--;
        }
        halfZ -= (gWaves.viewSize >> 1) << 4;
        while (halfZ < 0) {
            halfZ += 32;
            row--;
        }
        for (count = 0, down = 0; down < gWaves.viewSize; down++) {
            if (row >= 0 && row < gWaveRows) {
                c = column;
                halfX = startX;
                cell = row * gWaveColumns + c;
                for (across = 0; across < gWaves.viewSize; across++) {
                    if (c >= 0 && c < gWaveColumns && (gWaveRowMasks[row] & (1 << (c & 31)))) {
                        gWaveCells[cell] |= (gWaveViewPieces + down * gWaves.viewSize)[across] << (halfX + halfZ);
                        for (i = 0; i < gWavePatchCount; i++) {
                            if (gWavePatches[i].cell == cell) {
                                gWaveView[count].patch = i;
                                gWaveView[count].quarter = (halfX + halfZ) >> 3;
                                gWaveView[count].depth = i * gWaveDepthsPerPatch;
                                gWaveView[count].gridX = gWavePatches[i].gridX;
                                if (halfX) {
                                    gWaveView[count].depth += gWaves.tiles;
                                    gWaveView[count].gridX += gWaves.tiles;
                                    while (gWaveView[count].gridX >= gWaves.gridSize) {
                                        gWaveView[count].gridX -= gWaves.gridSize;
                                    }
                                }
                                gWaveView[count].gridZ = gWavePatches[i].gridZ;
                                if (halfZ) {
                                    gWaveView[count].depth += (gWaves.tiles * 2 + 1) * gWaves.tiles;
                                    gWaveView[count].gridZ += gWaves.tiles;
                                    while (gWaveView[count].gridZ >= gWaves.gridSize) {
                                        gWaveView[count].gridZ -= gWaves.gridSize;
                                    }
                                }
                                count++;
                                i = 0x7FFF;
                            }
                        }
                    }
                    halfX += 8;
                    if (halfX > 8) {
                        halfX -= 16;
                        c++;
                        cell++;
                    }
                }
            }
            halfZ += 16;
            if (halfZ > 16) {
                halfZ -= 32;
                row++;
            }
        }
    } else {
        column -= gWaves.viewSize >> 1;
        row -= gWaves.viewSize >> 1;
        for (down = 0, count = 0; down < gWaves.viewSize; down++) {
            if (row >= 0 && row < gWaveRows) {
                c = column;
                cell = row * gWaveColumns + c;
                for (across = 0; across < gWaves.viewSize; across++) {
                    if (c >= 0 && c < gWaveColumns && (gWaveRowMasks[row] & (1 << (c & 31)))) {
                        gWaveCells[cell] = (gWaveViewPieces + down * gWaves.viewSize)[across];
                        for (i = 0; i < gWavePatchCount; i++) {
                            if (gWavePatches[i].cell == cell) {
                                gWaveView[count].patch = i;
                                gWaveView[count].quarter = 0;
                                gWaveView[count].gridX = gWavePatches[i].gridX;
                                gWaveView[count].gridZ = gWavePatches[i].gridZ;
                                gWaveView[count].depth = i * gWaveDepthsPerPatch;
                                count++;
                                i = 0x7FFF;
                            }
                        }
                    }
                    c++;
                    cell++;
                }
            }
            row++;
        }
    }
    wavesFade(waveViewOf(view), updateRate);
}

/* wavesAddBlock
   WHAT IT DOES: puts the water of a block on the list to draw if it has waves near the camera
   HOW: finds the block's patch
   entry: the block; exit: 1 when it was put there, else 0 */
s32 wavesAddBlock(LevelBlock *block) {
    s32 i;
    s32 result;

    if (gWaveGrid) {
        waveGridAddBlock(block);
        return 0;
    }
    i = 0;
    result = 0;
    while (i < gWavePatchCount && gWavePatches[i].block != block) {
        i++;
    }
    if (i < gWavePatchCount && gWaveCells[gWavePatches[i].cell] != 0) {
        gWaveVisible[gWaveVisibleCount] = i;
        gWaveVisibleCount++;
        result = 1;
    }
    return result;
}

/* wavePatchShade
   WHAT IT DOES: makes the vertices of one patch's parts, shaded by height and depth
   HOW: two heights of the table and the swells, less at the edge of the view and near the shore.
        The shade grows with depth and height; its top quarter darkens the colour and its lowest
        fades the alpha
   entry: the patch, the view; exit: gWaveViewVertices */
void wavePatchShade(s32 patch, s32 view) {
    s32 i;
    s32 j;
    s32 n;
    s32 gridX;
    s32 phase;
    s32 piece;
    s32 part;
    s32 perPart;
    s32 tileX;
    s32 tileZ;
    s32 gridZ;
    f32 height;
    f32 depthStep;
    s32 shade;
    s32 grey;
    Vertex *vertices;
    WavePatch *water;

    depthStep = (1.0f - gWaves.shorePower) / 255.0f;
    water = &gWavePatches[patch];
    perPart = (gWaves.tiles + 1) * (gWaves.tiles + 1);
    for (part = 0; gWaveView[part].patch != -1; part++) {
        if (gWaveView[part].patch == patch) {
            if (gWaves.halved) {
                piece = ((gWaveCells[water->cell] >> (gWaveView[part].quarter << 3)) & PIECE_MASK) - 1;
                tileX = (gWaveView[part].quarter & 1) * gWaves.tiles;
                tileZ = ((gWaveView[part].quarter & 2) >> 1) * gWaves.tiles;
            } else {
                piece = (gWaveCells[water->cell] & PIECE_MASK) - 1;
                tileX = 0;
                tileZ = 0;
            }
            vertices = &gWaveViewVertices[WAVE_BUFFER(view)][perPart * piece];
            piece = gWaveViewEdges[piece];
            gridZ = gWaveView[part].gridZ;
            for (i = 0, n = 0; i <= gWaves.tiles; i++) {
                gridX = gWaveView[part].gridX;
                phase = gridZ * gWaves.gridSize + gridX;
                for (j = 0; j <= gWaves.tiles; j++) {
                    height = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
                    if (gSwellCount > 0) {
                        height += swellHeightAt(patch, j + tileX, i + tileZ);
                    }
                    height *= gWaveEdges[piece][n];
                    shade = gWaveDepths[gWaveView[part].depth++] * 2;
                    if (shade < 255) {
                        height *= gWaves.shorePower + shade * depthStep;
                    }
                    shade += (s32) (height * gWaves.depthScale);
                    if (shade > 255) {
                        shade = 255;
                    } else if (shade < 0) {
                        shade = 0;
                    }
                    shade += ((255 - shade) * water->fade[view][gWaveView[part].quarter]) >> 7;
                    vertices[n].y = height;
                    if (shade < 192) {
                        grey = 255;
                    } else {
                        grey = ((255 - shade) << 2) & 0xFF;
                    }
                    vertices[n].r = grey;
                    vertices[n].g = grey;
                    vertices[n].b = grey;
                    if (shade < 64) {
                        grey = (shade << 2) & 0xFF;
                    } else {
                        grey = 255;
                    }
                    vertices[n].a = grey;
                    n++;
                    gridX++;
                    phase++;
                    if (gridX >= gWaves.gridSize) {
                        gridX -= gWaves.gridSize;
                        phase -= gWaves.gridSize;
                    }
                }
                gridZ++;
                if (gridZ >= gWaves.gridSize) {
                    gridZ -= gWaves.gridSize;
                }
                if (gWaves.halved) {
                    gWaveView[part].depth += gWaves.tiles;
                }
            }
        }
    }
}

/* wavePatchPlain
   WHAT IT DOES: makes the vertices of one patch's parts for the plain water
   HOW: heights as the shaded water has them, but depth does not matter. The colour would follow the
        height, but its darkest and brightest are both white
   entry: the patch, the view; exit: gWaveViewVertices */
void wavePatchPlain(s32 patch, s32 view) {
    s32 i;
    s32 j;
    s32 n;
    s32 piece;
    s32 part;
    s32 perPart;
    s32 tileX;
    s32 tileZ;
    s32 gridZ;
    f32 height;
    f32 least;                          /* first the range, then the lowest height */
    f32 scale;
    s32 gridX;
    s32 phase;
    Vertex *vertices;
    WavePatch *water;

    part = 0;
    perPart = (gWaves.tiles + 1) * (gWaves.tiles + 1);
    water = &gWavePatches[patch];
    least = gWaveHeightMax * 2.0f - gWaveHeightMin * 2.0f;
    if (least <= 0) {
        scale = 0;
    } else {
        scale = 1.0f / least;
    }
    least = gWaveHeightMin * 2.0f;
    while (gWaveView[part].patch != -1) {
        if (gWaveView[part].patch == patch) {
            if (gWaves.halved) {
                piece = ((gWaveCells[water->cell] >> (gWaveView[part].quarter << 3)) & PIECE_MASK) - 1;
                tileX = (gWaveView[part].quarter & 1) * gWaves.tiles;
                tileZ = ((gWaveView[part].quarter & 2) >> 1) * gWaves.tiles;
            } else {
                piece = (gWaveCells[water->cell] & PIECE_MASK) - 1;
                tileX = 0;
                tileZ = 0;
            }
            vertices = &gWaveViewVertices[WAVE_BUFFER(view)][perPart * piece];
            piece = gWaveViewEdges[piece];
            gridZ = gWaveView[part].gridZ;
            for (i = 0, n = 0; i <= gWaves.tiles; i++) {
                gridX = gWaveView[part].gridX;
                phase = gridZ * gWaves.gridSize + gridX;
                for (j = 0; j <= gWaves.tiles; j++) {
                    height = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
                    if (gSwellCount > 0) {
                        height += swellHeightAt(patch, j + tileX, i + tileZ);
                    }
                    height *= gWaveEdges[piece][n];
                    vertices[n].y = height;
                    height = (height - least) * scale;
                    if (height > 1.0f) {
                        height = 1.0f;
                    } else if (height < 0) {
                        height = 0;
                    }
                    vertices[n].r = (s32) ((PLAIN_BRIGHTEST - PLAIN_DARKEST) * height) + PLAIN_DARKEST;
                    vertices[n].g = (s32) ((PLAIN_BRIGHTEST - PLAIN_DARKEST) * height) + PLAIN_DARKEST;
                    vertices[n].b = (s32) ((PLAIN_BRIGHTEST - PLAIN_DARKEST) * height) + PLAIN_DARKEST;
                    vertices[n].a = 255;
                    n++;
                    gridX++;
                    phase++;
                    if (gridX >= gWaves.gridSize) {
                        gridX -= gWaves.gridSize;
                        phase -= gWaves.gridSize;
                    }
                }
                gridZ++;
                if (gridZ >= gWaves.gridSize) {
                    gridZ -= gWaves.gridSize;
                }
                if (gWaves.halved) {
                    gWaveView[part].depth += gWaves.tiles;
                }
            }
        }
        part++;
    }
}

/* wavesUpdate
   WHAT IT DOES: moves the waves on
   HOW: takes the other buffer; all phases step through the table of heights, the textures move and
        their places are written into the triangles, the swells turn, and the power goes to its end
   entry: retraces passed; exit: nothing */
void wavesUpdate(s32 updateRate) {
    s32 i;
    s32 j;
    s32 n;
    s32 near;
    s32 far;
    s32 u;
    s32 v;
    s32 row;
    s32 column;
    s32 phase;

    gWaveBuffer = 1 - gWaveBuffer;
    for (row = 0, phase = 0; row < gWaves.gridSize; row++) {
        for (column = 0; column < gWaves.gridSize; column++) {
            gWavePhases[phase].a += updateRate;
            while (gWavePhases[phase].a >= gWaves.steps) {
                gWavePhases[phase].a -= gWaves.steps;
            }
            gWavePhases[phase].b += updateRate;
            while (gWavePhases[phase].b >= gWaves.steps) {
                gWavePhases[phase].b -= gWaves.steps;
            }
            phase++;
        }
    }
    gWaveTextureTime += gWaveTexture->frameStep * updateRate;
    if (gWaveTextureTime < 0) {
        gWaveTextureTime = 0;
    } else {
        while (gWaveTextureTime >= gWaveTexture->frames) {
            gWaveTextureTime -= gWaveTexture->frames;
        }
    }
    gWaveScrollU = (gWaveScrollU + gWaves.scrollU * updateRate) & gWaveMaskU;
    gWaveScrollV = (gWaveScrollV + gWaves.scrollV * updateRate) & gWaveMaskV;
    v = gWaveScrollV;
    for (i = 0, n = 0; i <= gWaves.tiles; i++) {
        u = gWaveScrollU;
        for (j = 0; j <= gWaves.tiles; j++) {
            gWaveTexCoords[n].u = u;
            gWaveTexCoords[n].v = v;
            n++;
            u += gWaveTileU;
        }
        v += gWaveTileV;
    }
    near = 0;
    far = gWaves.tiles + 1;
    for (i = 0, n = 0; i < gWaves.tiles; i++) {
        for (j = 0; j < gWaves.tiles; j++) {
            gWaveTriangles[gWaveBuffer][n].u0 = gWaveTexCoords[near].u;
            gWaveTriangles[gWaveBuffer][n].v0 = gWaveTexCoords[near + 1].v;
            gWaveTriangles[gWaveBuffer][n].u1 = gWaveTexCoords[far].u;
            gWaveTriangles[gWaveBuffer][n].v1 = gWaveTexCoords[far].v;
            gWaveTriangles[gWaveBuffer][n].u2 = gWaveTexCoords[near + 1].u;
            gWaveTriangles[gWaveBuffer][n].v2 = gWaveTexCoords[near + 1].v;
            gWaveTriangles[gWaveBuffer][n + 1].u0 = gWaveTexCoords[near + 1].u;
            gWaveTriangles[gWaveBuffer][n + 1].v0 = gWaveTexCoords[near + 1].v;
            gWaveTriangles[gWaveBuffer][n + 1].u1 = gWaveTexCoords[far].u;
            gWaveTriangles[gWaveBuffer][n + 1].v1 = gWaveTexCoords[far + 1].v;
            gWaveTriangles[gWaveBuffer][n + 1].u2 = gWaveTexCoords[far + 1].u;
            gWaveTriangles[gWaveBuffer][n + 1].v2 = gWaveTexCoords[far + 1].v;
            near++;
            far++;
            n += 2;
        }
        near++;
        far++;
    }
    gWaveFlatTriangles[gWaveBuffer * 2].u0 = gWaveTexCoords[0].u;
    gWaveFlatTriangles[gWaveBuffer * 2].v0 = gWaveTexCoords[0].v;
    gWaveFlatTriangles[gWaveBuffer * 2].u1 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles].u;
    gWaveFlatTriangles[gWaveBuffer * 2].v1 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles].v;
    gWaveFlatTriangles[gWaveBuffer * 2].u2 = gWaveTexCoords[gWaves.tiles].u;
    gWaveFlatTriangles[gWaveBuffer * 2].v2 = gWaveTexCoords[gWaves.tiles].v;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].u0 = gWaveTexCoords[gWaves.tiles].u;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].v0 = gWaveTexCoords[gWaves.tiles].v;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].u1 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles].u;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].v1 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles].v;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].u2 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles + gWaves.tiles].u;
    gWaveFlatTriangles[gWaveBuffer * 2 + 1].v2 = gWaveTexCoords[(gWaves.tiles + 1) * gWaves.tiles + gWaves.tiles].v;
    if (gSwellCount > 0) {
        swellsUpdate(updateRate);
    }
    if (gWavePowerTime > 0) {
        if (updateRate < gWavePowerTime) {
            gWaves.power += updateRate * gWavePowerStep;
            gWavePowerTime -= updateRate;
        } else {
            gWaves.power = gWavePowerEnd;
            gWavePowerTime = 0;
        }
    }
}

/* wavesFade
   WHAT IT DOES: lets the shading of the water come and go as its parts come near the camera
   HOW: 8 for each retrace, to 0 for the parts in view and to 128 for the others
   entry: the view, retraces passed; exit: the patches' fade */
void wavesFade(s32 view, s32 updateRate) {
    s32 i;
    s32 j;
    s32 fade;

    updateRate <<= 3;
    for (i = 0; i < gWavePatchCount; i++) {
        if (gWaveRowMasks[gWavePatches[i].row] & (1 << (gWavePatches[i].column & 31))) {
            if (gWaves.halved) {
                for (j = 0; j < 4; j++) {
                    if (gWaveCells[gWavePatches[i].cell] & (PIECE_MASK << (j << 3))) {
                        if (gWavePatches[i].fade[view][j] > updateRate) {
                            gWavePatches[i].fade[view][j] -= updateRate;
                        } else {
                            gWavePatches[i].fade[view][j] = 0;
                        }
                    } else {
                        fade = gWavePatches[i].fade[view][j] + updateRate;
                        if (fade < WAVE_FADE_MAX) {
                            gWavePatches[i].fade[view][j] = fade;
                        } else {
                            gWavePatches[i].fade[view][j] = WAVE_FADE_MAX;
                        }
                    }
                }
            } else {
                if (gWaveCells[gWavePatches[i].cell] != 0) {
                    if (gWavePatches[i].fade[view][0] > updateRate) {
                        gWavePatches[i].fade[view][0] -= updateRate;
                    } else {
                        gWavePatches[i].fade[view][0] = 0;
                    }
                } else {
                    fade = gWavePatches[i].fade[view][0] + updateRate;
                    if (fade < WAVE_FADE_MAX) {
                        gWavePatches[i].fade[view][0] = fade;
                    } else {
                        gWavePatches[i].fade[view][0] = WAVE_FADE_MAX;
                    }
                }
            }
        }
    }
}

/* waveTextureLoad
   WHAT IT DOES: binds one of the two textures of the shaded water
   HOW: whole, repeated both ways; its sides are powers of two
   entry: the texture, slot 0 or 1; exit: gWaveDL moved on */
void waveTextureLoad(Texture *texture, s32 slot) {
    s32 maskS;
    s32 maskT;

    maskS = 0;
    while ((1 << maskS) < texture->width) {
        maskS++;
    }
    maskT = 0;
    while ((1 << maskT) < texture->height) {
        maskT++;
    }
    gxBindTexture(gWaveDL++, slot, texture->image, 0, 0, GX_TX_WRAP, GX_TX_WRAP, maskS, maskT, 0, 0, 0, 0,
                  texture->width, texture->height);
}

/* waveRowDraw: draws those tiles of a row that have water, the ones side by side at once
   Entry: a bit for each tile, the row's triangles; exit: gWaveDL moved on */
static void waveRowDraw(u32 wet, Triangle *triangles) {
    s32 i;
    s32 first;

    for (i = 0; i < gWaves.tiles; i++) {
        if (wet >> i & 1) {
            first = i;
            while (wet >> (i + 1) & 1) {
                i++;
            }
            gSPTriangles(gWaveDL++, &triangles[first * 2], (i + 1 - first) * 2, 1);
        }
    }
}

/* wavesDraw
   WHAT IT DOES: draws the water of the blocks the view sees
   HOW: sets the textures and the blending up once; each patch gets its vertices made and is drawn
        row by row. Of a halved patch the quarters far from the camera are one flat square. Each quarter
        has a key of its own, so that a picture between two ticks has the waves between them
   entry: the display list, the matrices, the view; exit: both moved on, the list empty again */
void wavesDraw(Gfx **dList, Mtx **mtx, s32 view) {
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 vertexCount;
    s32 triangleCount;
    s32 pieces;
    s32 key;
    Vertex *vertices;
    Triangle *triangles;
    Transform trans;
    WavePatch *water;
    s32 count;
    Texture *still;
    Texture *moving;

    key = view << 8;
    view = waveViewOf(view);
    if (gWaveVisibleCount > 0) {
        gWaveDL = *dList;
        gWaveMtx = *mtx;
        count = 0;
        gxKey(gWaveDL++, &gWaves, 0, key);
        drawReset(&gWaveDL);
        gSPSetGeometryMode(gWaveDL++, G_ZBUFFER);
        if (gWaves.shaded) {
            gSPClearGeometryMode(gWaveDL++, G_FOG);
            moving = textureFrame(gWaveTexture, gWaveTextureTime << 8);
            still = textureFrame(gWaterTexture, gWaterBatch->frame << FRAME_SHIFT);
            waveTextureLoad(moving, 1);
            waveTextureLoad(still, 0);
            gDPSetCombine(gWaveDL++, COMBINE_TWO_0, COMBINE_TWO_1);
            if ((moving->format & 0xF) == 0) {
                GX_CMD(gWaveDL++, GX_SETOTHERMODE, 0, 0, 0, OTHER_MODE, RENDER_TWO_SOLID, NULL);
            } else {
                GX_CMD(gWaveDL++, GX_SETOTHERMODE, 0, 0, 0, OTHER_MODE, RENDER_TWO, NULL);
            }
            gDPSetPrimColor(gWaveDL++, 0, 0, 255, 255, 255, 0);
            if (gWaveColour != NULL) {
                gDPSetEnvColor(gWaveDL++, gWaveColour->r, gWaveColour->g, gWaveColour->b, gWaveColour->a);
            } else {
                gDPSetEnvColor(gWaveDL++, 255, 255, 255, 0);
            }
        } else {
            gSPSetGeometryMode(gWaveDL++, G_FOG);
            still = textureFrame(gWaterTexture, gWaterBatch->frame << FRAME_SHIFT);
            gSPShortList(gWaveDL++, still->cmd, still->cmdCount);
            gDPSetCombine(gWaveDL++, COMBINE_ONE_0, COMBINE_ONE_1);
            GX_CMD(gWaveDL++, GX_SETOTHERMODE, 0, 0, 0, OTHER_MODE, RENDER_ONE, NULL);
            gDPSetPrimColor(gWaveDL++, 0, 0, 255, 255, 255, 255);
            if (gWaveColour != NULL) {
                gDPSetEnvColor(gWaveDL++, gWaveColour->r, gWaveColour->g, gWaveColour->b, gWaveColour->a);
            } else {
                gDPSetEnvColor(gWaveDL++, 255, 255, 255, 0);
            }
        }
        if (gWaves.halved) {
            trans.scale = 0.5f;
        } else {
            trans.scale = 1.0f;
        }
        trans.roll = 0;
        trans.pitch = 0;
        trans.yaw = 0;
        while (count < gWaveVisibleCount) {
            if (gWaves.shaded) {
                wavePatchShade(gWaveVisible[count], view);
            } else {
                wavePatchPlain(gWaveVisible[count], view);
            }
            water = &gWavePatches[gWaveVisible[count]];
            trans.x = water->x;
            trans.y = water->y;
            trans.z = water->z;
            pieces = gWaveCells[water->cell];
            if (gWaves.halved) {
                for (i = 0; i < 2; i++) {
                    trans.x = water->x;
                    for (j = 0; j < 2; j++) {
                        gxKey(gWaveDL++, water, 0, key | (i * 2 + j));
                        matrixPush(&gWaveDL, &gWaveMtx, &trans, 1.0f, 0.0f);
                        if (pieces & PIECE_MASK) {
                            vertexCount = (gWaves.tiles + 1) << 1;
                            n = ((pieces & PIECE_MASK) - 1) * (gWaves.tiles + 1) * (gWaves.tiles + 1);
                            triangleCount = gWaves.tiles << 1;
                            for (k = 0; k < gWaves.tiles; k++) {
                                vertices = &gWaveViewVertices[WAVE_BUFFER(view)][n];
                                triangles = &gWaveTriangles[gWaveBuffer][k * (gWaves.tiles << 1)];
                                gSPVertices(gWaveDL++, vertices, vertexCount);
                                gSPTriangles(gWaveDL++, triangles, triangleCount, 1);
                                n += gWaves.tiles + 1;
                            }
                        } else {
                            gSPVertices(gWaveDL++, gWaveFlatVertices[gWaveBuffer], 4);
                            gSPTriangles(gWaveDL++, &gWaveFlatTriangles[gWaveBuffer * 2], 2, 1);
                        }
                        matrixPop(&gWaveDL);
                        pieces >>= 8;
                        trans.x += gWaveBlockSizeX * 0.5f;
                    }
                    trans.z += gWaveBlockSizeZ * 0.5f;
                }
            } else {
                gxKey(gWaveDL++, water, 0, key);
                matrixPush(&gWaveDL, &gWaveMtx, &trans, 1.0f, 0.0f);
                vertexCount = (gWaves.tiles + 1) << 1;
                n = ((pieces & PIECE_MASK) - 1) * (gWaves.tiles + 1) * (gWaves.tiles + 1);
                triangleCount = gWaves.tiles << 1;
                for (k = 0; k < gWaves.tiles; k++) {
                    vertices = &gWaveViewVertices[WAVE_BUFFER(view)][n];
                    triangles = &gWaveTriangles[gWaveBuffer][k * (gWaves.tiles << 1)];
                    gSPVertices(gWaveDL++, vertices, vertexCount);
                    if (gWaveGrid && !water->whole) {
                        waveRowDraw(water->wet[k], triangles);
                    } else {
                        gSPTriangles(gWaveDL++, triangles, triangleCount, 1);
                    }
                    n += gWaves.tiles + 1;
                }
                matrixPop(&gWaveDL);
            }
            count++;
        }
        if (gWaves.shaded) {
            gSPSetGeometryMode(gWaveDL++, G_FOG);
            gDPSetPrimColor(gWaveDL++, 0, 0, 255, 255, 255, 255);
        }
        *dList = gWaveDL;
        *mtx = gWaveMtx;
    }
    gWaveVisibleCount = 0;
}

/* waveHeightAt
   WHAT IT DOES: finds how high the water is at a point, and which way it leans
   HOW: the heights of the three corners of the triangle under it, as the drawn ones are made but
        without the edge of the view, then the plane through them
   entry: the patch, x, z, where to put the normal or NULL; exit: the height */
f32 waveHeightAt(s32 patch, f32 x, f32 z, f32 *normal) {
    f32 planeX;
    f32 height0;
    f32 height1;
    f32 height2;
    f32 tileX;
    f32 tileZ;
    f32 depthStep;
    f32 normalX;
    f32 normalY;
    f32 normalZ;
    f32 length;
    f32 y;
    s32 nearCorner;
    s32 column;
    s32 row;
    s32 gridX;
    s32 gridZ;
    s32 perRow;
    s32 phase;                          /* the place in a table, of waves or depths */
    s32 firstDepth;
    s32 depth;

    if (patch < 0 || patch >= gWavePatchCount) {
        patch = 0;
    }
    y = gWavePatches[patch].y;
    firstDepth = patch * gWaveDepthsPerPatch;
    tileZ = gWaveTileZ;
    tileX = gWaveTileX;
    depthStep = (1 - gWaves.shorePower) / 127.0f;
    if (gWaves.halved) {
        tileZ *= 0.5f;
        tileX *= 0.5f;
        perRow = gWaves.tiles * 2 + 1;
    } else {
        perRow = gWaves.tiles + 1;
    }
    x -= gWavePatches[patch].x;
    if (x < 0.0f) {
        x = 0.0f;
    } else if (x >= gWaveBlockSizeX) {
        x = gWaveBlockSizeX - 1.0f;
    }
    z -= gWavePatches[patch].z;
    if (z < 0.0f) {
        z = 0.0f;
    } else if (z >= gWaveBlockSizeZ) {
        z = gWaveBlockSizeZ - 1.0f;
    }
    column = x / tileX;
    row = z / tileZ;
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
        phase = gridZ * gWaves.gridSize + gridX;
        height0 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height0 += swellHeightAt(patch, column, row);
        }
        phase = firstDepth + column + row * perRow;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height0 *= gWaves.shorePower + depth * depthStep;
        }
        if (gridZ + 1 >= gWaves.gridSize) {
            phase = gridX;
        } else {
            phase = (gridZ + 1) * gWaves.gridSize + gridX;
        }
        height1 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height1 += swellHeightAt(patch, column, row + 1);
        }
        phase = firstDepth + column + (row + 1) * perRow;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height1 *= gWaves.shorePower + depth * depthStep;
        }
        if (gridX + 1 >= gWaves.gridSize) {
            phase = gridZ * gWaves.gridSize;
        } else {
            phase = gridX + 1 + gridZ * gWaves.gridSize;
        }
        height2 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height2 += swellHeightAt(patch, column + 1, row);
        }
        phase = firstDepth + column + row * perRow + 1;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height2 *= gWaves.shorePower + depth * depthStep;
        }
        if (gWaves.halved) {
            height0 *= 0.5f;
            height1 *= 0.5f;
            height2 *= 0.5f;
        }
        planeX = 0.0f;
        normalX = (height0 - height2) * tileZ;
        normalY = tileZ * tileX;
        normalZ = (height0 - height1) * tileX;
    } else {
        if (gridX + 1 >= gWaves.gridSize) {
            phase = gridZ * gWaves.gridSize;
        } else {
            phase = gridX + 1 + gridZ * gWaves.gridSize;
        }
        height0 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height0 += swellHeightAt(patch, column + 1, row);
        }
        phase = firstDepth + column + row * perRow + 1;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height0 *= gWaves.shorePower + depth * depthStep;
        }
        if (gridZ + 1 >= gWaves.gridSize) {
            phase = gridX;
        } else {
            phase = (gridZ + 1) * gWaves.gridSize + gridX;
        }
        height1 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height1 += swellHeightAt(patch, column, row + 1);
        }
        phase = firstDepth + column + (row + 1) * perRow;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height1 *= gWaves.shorePower + depth * depthStep;
        }
        if (gridX + 1 >= gWaves.gridSize) {
            phase = 0;
        } else {
            phase = gridX + 1;
        }
        if (gridZ + 1 < gWaves.gridSize) {
            phase += (gridZ + 1) * gWaves.gridSize;
        }
        height2 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        if (gSwellCount > 0) {
            height2 += swellHeightAt(patch, column + 1, row + 1);
        }
        phase = firstDepth + column + (row + 1) * perRow + 1;
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height2 *= gWaves.shorePower + depth * depthStep;
        }
        if (gWaves.halved) {
            height0 *= 0.5f;
            height1 *= 0.5f;
            height2 *= 0.5f;
        }
        planeX = tileX;
        normalX = (height1 - height2) * tileZ;
        normalY = tileZ * tileX;
        normalZ = (height0 - height2) * tileX;
    }
    length = sqrtf(normalX * normalX + normalY * normalY + normalZ * normalZ);
    if (length != 0.0 && normalY != 0.0) {
        normalX /= length;
        normalY /= length;
        normalZ /= length;
        y -= ((normalX * x + normalZ * z) - (planeX * normalX + height0 * normalY)) / normalY;
    }
    if (normal != NULL) {
        normal[0] = normalX;
        normal[1] = normalY;
        normal[2] = normalZ;
    }
    return y;
}
