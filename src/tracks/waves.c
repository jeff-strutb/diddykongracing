/* waves.c: moves the waves, makes the vertices of the water near a camera, and draws it. */
#include "waves.h"


#define PIECE_MASK 0xFF
#define HALF_COLUMNS 9
#define TEXEL_SYNC_TILE 7
#define G_ZBUFFER 0x00000001
#define G_FOG 0x00010000
#define PLAIN_DARKEST 255               /* the plain water has one shade */
#define PLAIN_BRIGHTEST 255
#define FRAME_SHIFT 14                  /* a batch keeps its frame in quarters of a step */
#define COMBINE_TWO_0 0xFC2266AC        /* the still texture shows through the moving one */
#define COMBINE_TWO_1 0x1010923F
#define COMBINE_ONE_0 0xFC567E04
#define COMBINE_ONE_1 0x1FFCF7F8
#define OTHER_MODE 0xEF182C0F
#define RENDER_TWO_SOLID 0x001045D8
#define RENDER_TWO 0x00112078
#define RENDER_ONE 0xC8112078
#define DXT(width, bytes) \
    (((1 << 11) + MAX(1, (width) * (bytes) / 8) - 1) / MAX(1, (width) * (bytes) / 8))

extern f32 gWaveHeightMin;
extern f32 gWaveHeightMax;
extern Gfx *gWaveDL;
extern Mtx *gWaveMtx;

void wavesFade(s32 view, s32 updateRate);
f32 swellHeightAt(s32 patch, s32 column, s32 row);
void swellsUpdate(s32 updateRate);
void drawReset(Gfx **dList);
void matrixPush(Gfx **dList, Mtx **mtx, Transform *trans, f32 stretch, f32 lift);
void matrixPop(Gfx **dList);

/* @implements 0x800B8B8C us wavesClearView
   WHAT IT DOES: forgets which parts of the water were seen by the last view
   HOW: no patches to draw, all cells 0
   WAITS: no
   entry: nothing; exit: nothing */
void wavesClearView(void) {
    s32 i;

    gWaveVisibleCount = 0;
    for (i = 0; i < gWaveColumns * gWaveRows; i++) {
        gWaveCells[i] = 0;
    }
}

/* @implements 0x800B8C04 us wavesFindView
   WHAT IT DOES: finds the parts of the water around the camera, which get waves
   HOW: 3 by 3 or 5 by 5 parts; each cell in there gets the part's number, and each part a place in
        gWaveView. When patches are halved the parts are quarters, and a cell has a byte for each
   WAITS: no
   entry: where the camera is, the view, frames passed; exit: gWaveView, gWaveCells */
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
                    if (c >= 0 && c < gWaveColumns && (gWaveRowMasks[row] & (1 << c))) {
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
                    if (c >= 0 && c < gWaveColumns && (gWaveRowMasks[row] & (1 << c))) {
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
    wavesFade(view, updateRate);
}

/* @implements 0x800B9228 us wavesAddBlock
   WHAT IT DOES: puts the water of a block on the list to draw if it has waves near the camera
   HOW: finds the block's patch; a block that has none reads one patch past the end
   WAITS: no
   entry: the block; exit: 1 when it was put there, else 0 */
s32 wavesAddBlock(LevelBlock *block) {
    s32 i;
    s32 result;

    i = 0;
    result = 0;
    while (i < gWavePatchCount && gWavePatches[i].block != block) {
        i++;
    }
    if (gWaveCells[gWavePatches[i].cell] != 0) {
        gWaveVisible[gWaveVisibleCount] = i;
        gWaveVisibleCount++;
        result = 1;
    }
    return result;
}

/* @implements 0x800B92F4 us wavePatchShade
   WHAT IT DOES: makes the vertices of one patch's parts, shaded by height and depth
   HOW: two heights of the table and the swells, less at the edge of the view and near the shore.
        The shade grows with depth and height; its top quarter darkens the colour and its lowest
        fades the alpha
   WAITS: no
   entry: the patch, the first buffer of the view: 0 or 2; exit: gWaveVertices */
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
            vertices = &gWaveVertices[gWaveBuffer + view][perPart * piece];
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
                    shade += ((255 - shade) * water->fade[view >> 1][gWaveView[part].quarter]) >> 7;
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

/* @implements 0x800B97A8 us wavePatchPlain
   WHAT IT DOES: makes the vertices of one patch's parts for the plain water
   HOW: heights as the shaded water has them, but depth does not matter. The colour would follow the
        height, but its darkest and brightest are both white
   WAITS: no
   entry: the patch, the first buffer of the view: 0 or 2; exit: gWaveVertices */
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
            vertices = &gWaveVertices[gWaveBuffer + view][perPart * piece];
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

/* @implements 0x800B9C18 us wavesUpdate
   WHAT IT DOES: moves the waves on
   HOW: takes the other buffer; all phases step through the table of heights, the textures move and
        their places are written into the triangles, the swells turn, and the power goes to its end
   WAITS: no
   entry: frames passed; exit: nothing */
void wavesUpdate(s32 updateRate) {
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 near;
    s32 far;
    s32 u;
    s32 v;
    s32 views;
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
    if (gWaveViewports != 2) {
        views = 1;
    } else {
        views = 2;
    }
    near = 0;
    far = gWaves.tiles + 1;
    for (i = 0, n = 0; i < gWaves.tiles; i++) {
        for (j = 0; j < gWaves.tiles; j++) {
            for (k = 0; k < views; k++) {
                gWaveTriangles[gWaveBuffer + (k << 1)][n].u0 = gWaveTexCoords[near].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n].v0 = gWaveTexCoords[near + 1].v;
                gWaveTriangles[gWaveBuffer + (k << 1)][n].u1 = gWaveTexCoords[far].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n].v1 = gWaveTexCoords[far].v;
                gWaveTriangles[gWaveBuffer + (k << 1)][n].u2 = gWaveTexCoords[near + 1].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n].v2 = gWaveTexCoords[near + 1].v;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].u0 = gWaveTexCoords[near + 1].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].v0 = gWaveTexCoords[near + 1].v;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].u1 = gWaveTexCoords[far].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].v1 = gWaveTexCoords[far + 1].v;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].u2 = gWaveTexCoords[far + 1].u;
                gWaveTriangles[gWaveBuffer + (k << 1)][n + 1].v2 = gWaveTexCoords[far + 1].v;
            }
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

/* @implements 0x800BA288 us wavesFade
   WHAT IT DOES: lets the shading of the water come and go as its parts come near the camera
   HOW: 8 for each frame, to 0 for the parts in view and to 128 for the others
   WAITS: no
   entry: the view, frames passed; exit: the patches' fade */
void wavesFade(s32 view, s32 updateRate) {
    s32 i;
    s32 j;
    s32 fade;

    updateRate <<= 3;
    for (i = 0; i < gWavePatchCount; i++) {
        if (gWaveRowMasks[gWavePatches[i].row] & (1 << gWavePatches[i].column)) {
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

/* @implements 0x800BA4B8 us waveTextureLoad
   WHAT IT DOES: writes the commands that load one of the two textures of the shaded water
   HOW: square textures of 16 or 32 texels, tile 0 at the start of texture memory and tile 1 behind
        it. Any other width is taken for 3 and its mask is never set
   WAITS: no
   entry: the texture, tile 0 or 1; exit: gWaveDL moved on */
void waveTextureLoad(Texture *texture, s32 tile) {
    s32 mask;
    u32 width;
    s32 tmem;

    width = texture->width;
    tmem = 0;
    if (width == 16) {
        mask = 4;
        if (tile) {
            tmem = 384;
        }
    } else if (width == 32) {
        mask = 5;
        if (tile) {
            tmem = 256;
        }
    } else {
        width = 3;
        if (tile) {
            tmem = 384;
        }
    }
    if ((texture->format & 0xF) == 0) {
        gDPSetTextureImage(gWaveDL++, 0, 3, 1, OS_K0_TO_PHYSICAL(texture + 1));
        gDPSetTile(gWaveDL++, 0, 3, 0, tmem, TEXEL_SYNC_TILE, 0, 0, mask, 0, 0, mask, 0);
        gDPLoadSync(gWaveDL++);
        gDPLoadBlock(gWaveDL++, TEXEL_SYNC_TILE, 0, 0, width * width - 1, DXT(width, 4));
        gDPPipeSync(gWaveDL++);
        gDPSetTile(gWaveDL++, 0, 3, (width * 2 + 7) >> 3, tmem, tile, 0, 0, mask, 0, 0, mask, 0);
        gDPSetTileSize(gWaveDL++, tile, 0, 0, (width - 1) << 2, (width - 1) << 2);
    } else {
        gDPSetTextureImage(gWaveDL++, 0, 2, 1, OS_K0_TO_PHYSICAL(texture + 1));
        gDPSetTile(gWaveDL++, 0, 2, 0, tmem, TEXEL_SYNC_TILE, 0, 0, mask, 0, 0, mask, 0);
        gDPLoadSync(gWaveDL++);
        gDPLoadBlock(gWaveDL++, TEXEL_SYNC_TILE, 0, 0, width * width - 1, DXT(width, 2));
        gDPPipeSync(gWaveDL++);
        gDPSetTile(gWaveDL++, 0, 2, (width * 2 + 7) >> 3, tmem, tile, 0, 0, mask, 0, 0, mask, 0);
        gDPSetTileSize(gWaveDL++, tile, 0, 0, (width - 1) << 2, (width - 1) << 2);
    }
}

/* @implements 0x800BA8E4 us wavesDraw
   WHAT IT DOES: draws the water of the blocks the view sees
   HOW: sets the textures and the blending up once; each patch gets its vertices made and is drawn
        row by row. Of a halved patch the quarters far from the camera are one flat square
   WAITS: no
   entry: the display list, the matrices, the view; exit: both moved on, the list empty again */
void wavesDraw(Gfx **dList, Mtx **mtx, s32 view) {
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 vertexCount;
    s32 triangleCount;
    s32 pieces;
    Vertex *vertices;
    Triangle *triangles;
    Transform trans;
    WavePatch *water;
    s32 count;
    Texture *still;
    Texture *moving;

    if (view != 1 || gWaveViewports != 2) {
        view = 0;
    } else {
        view = 2;
    }
    if (gWaveVisibleCount > 0) {
        gWaveDL = *dList;
        gWaveMtx = *mtx;
        count = 0;
        drawReset(&gWaveDL);
        gSPSetGeometryMode(gWaveDL++, G_ZBUFFER);
        if (gWaves.shaded) {
            gSPClearGeometryMode(gWaveDL++, G_FOG);
            moving = textureFrame(gWaveTexture, gWaveTextureTime << 8);
            still = textureFrame(gWaterTexture, gWaterBatch->frame << FRAME_SHIFT);
            waveTextureLoad(moving, 1);
            waveTextureLoad(still, 0);
            gRaw(gWaveDL++, COMBINE_TWO_0, COMBINE_TWO_1);
            if ((moving->format & 0xF) == 0 && cameraGetLayout() <= 0) {
                gRaw(gWaveDL++, OTHER_MODE, RENDER_TWO_SOLID);
            } else {
                gRaw(gWaveDL++, OTHER_MODE, RENDER_TWO);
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
            gDma1p(gWaveDL++, G_DMADL, OS_K0_TO_PHYSICAL(still->cmd), still->cmdCount * sizeof(Gfx), still->cmdCount);
            gRaw(gWaveDL++, COMBINE_ONE_0, COMBINE_ONE_1);
            gRaw(gWaveDL++, OTHER_MODE, RENDER_ONE);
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
                        matrixPush(&gWaveDL, &gWaveMtx, &trans, 1.0f, 0.0f);
                        if (pieces & PIECE_MASK) {
                            vertexCount = (gWaves.tiles + 1) << 1;
                            n = ((pieces & PIECE_MASK) - 1) * (gWaves.tiles + 1) * (gWaves.tiles + 1);
                            triangleCount = gWaves.tiles << 1;
                            for (k = 0; k < gWaves.tiles; k++) {
                                vertices = &gWaveVertices[gWaveBuffer + view][n];
                                triangles = &gWaveTriangles[gWaveBuffer + view][k * (gWaves.tiles << 1)];
                                gSPVertices(gWaveDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                                gSPTriangles(gWaveDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, 1);
                                n += gWaves.tiles + 1;
                            }
                        } else {
                            gSPVertices(gWaveDL++, OS_K0_TO_PHYSICAL(gWaveFlatVertices[gWaveBuffer]), 4);
                            gSPTriangles(gWaveDL++, OS_K0_TO_PHYSICAL(gWaveFlatTriangles + gWaveBuffer * 2), 2, 1);
                        }
                        matrixPop(&gWaveDL);
                        pieces >>= 8;
                        trans.x += gWaveBlockSizeX * 0.5f;
                    }
                    trans.z += gWaveBlockSizeZ * 0.5f;
                }
            } else {
                matrixPush(&gWaveDL, &gWaveMtx, &trans, 1.0f, 0.0f);
                vertexCount = (gWaves.tiles + 1) << 1;
                n = ((pieces & PIECE_MASK) - 1) * (gWaves.tiles + 1) * (gWaves.tiles + 1);
                triangleCount = gWaves.tiles << 1;
                for (k = 0; k < gWaves.tiles; k++) {
                    vertices = &gWaveVertices[gWaveBuffer + view][n];
                    triangles = &gWaveTriangles[gWaveBuffer + view][k * (gWaves.tiles << 1)];
                    gSPVertices(gWaveDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                    gSPTriangles(gWaveDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, 1);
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

/* @implements 0x800BB2F4 us waveHeightAt
   WHAT IT DOES: finds how high the water is at a point, and which way it leans
   HOW: the heights of the three corners of the triangle under it, as the drawn ones are made but
        without the edge of the view, then the plane through them
   WAITS: no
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
        phase = firstDepth + column + row * perRow;
        if (gSwellCount > 0) {
            height0 += swellHeightAt(patch, column, row);
        }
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
        phase = firstDepth + column + (row + 1) * perRow;
        if (gSwellCount > 0) {
            height1 += swellHeightAt(patch, column, row + 1);
        }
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
        phase = firstDepth + column + row * perRow + 1;
        if (gSwellCount > 0) {
            height2 += swellHeightAt(patch, column + 1, row);
        }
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
        phase = firstDepth + column + row * perRow + 1;
        if (gSwellCount > 0) {
            height0 += swellHeightAt(patch, column + 1, row);
        }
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
        phase = firstDepth + column + (row + 1) * perRow;
        if (gSwellCount > 0) {
            height1 += swellHeightAt(patch, column, row + 1);
        }
        depth = gWaveDepths[phase];
        if (depth < 127) {
            height1 *= gWaves.shorePower + depth * depthStep;
        }
        if (gridX + 1 >= gWaves.gridSize) {
            phase = 0;
        } else {
            phase = gridX + 1;
            if (phase != 0); /* a test that left no code */
        }
        if (gridZ + 1 < gWaves.gridSize) {
            phase += (gridZ + 1) * gWaves.gridSize;
        }
        height2 = (gWaveHeights[gWavePhases[phase].a] + gWaveHeights[gWavePhases[phase].b]) * gWaves.power;
        phase = firstDepth + column + (row + 1) * perRow + 1;
        if (gSwellCount > 0) {
            height2 += swellHeightAt(patch, column + 1, row + 1);
        }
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
