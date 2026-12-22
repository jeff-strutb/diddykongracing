/* wavesetup.c: gets the moving water ready when a level is loaded, and gives its memory back. */
#include "waves.h"

#define POOL_COLOUR 0xFFFFFF
#define WAVE_PARTS 25
#define RANDOM_SEED 0x57415646          /* "WAVF" */
#define TRI_DRAW_BOTH 0x40

extern f32 gWaveHeightMin;
extern f32 gWaveHeightMax;
extern s16 gWaveViewPieces3[];
extern s16 gWaveViewEdges3[];
extern s16 gWaveViewPieces5[];
extern s16 gWaveViewEdges5[];

void textureFree(Texture *texture);
Texture *textureLoad(s32 id);
void randomSaveSeed(void);
void randomSetSeed(s32 seed);
void randomRestoreSeed(void);
s32 randomRange(s32 min, s32 max);
void wavesReadModel(LevelModel *model, LevelHeader *header);
void wavesMakeEdges(void);
void wavesMeasureDepths(LevelModel *model);

/* @implements 0x800B7D20 us wavesFree
   WHAT IT DOES: gives back all memory of the waves
   HOW: each piece there is; the swells lie behind the patches, so their pointers are only cleared
   WAITS: no
   entry: nothing; exit: all pointers NULL */
void wavesFree(void) {
    if (gWaveHeights != NULL) {
        memFree(gWaveHeights);
        gWaveHeights = NULL;
    }
    if (gWavePhases != NULL) {
        memFree(gWavePhases);
        gWavePhases = NULL;
    }
    if (gWaveTexCoords != NULL) {
        memFree(gWaveTexCoords);
        gWaveTexCoords = NULL;
    }
    if (gWaveEdges[0] != NULL) {
        memFree(gWaveEdges[0]);
        gWaveEdges[0] = NULL;
    }
    if (gWaveVertices[0] != NULL) {
        memFree(gWaveVertices[0]);
        gWaveVertices[0] = NULL;
    }
    if (gWaveTriangles[0] != NULL) {
        memFree(gWaveTriangles[0]);
        gWaveTriangles[0] = NULL;
    }
    if (gWaveTexture != NULL) {
        textureFree(gWaveTexture);
        gWaveTexture = NULL;
    }
    if (gWaveCells != NULL) {
        memFree(gWaveCells);
        gWaveCells = NULL;
    }
    if (gWavePatches != NULL) {
        memFree(gWavePatches);
        gWavePatches = NULL;
    }
    if (gWaveDepths != NULL) {
        memFree(gWaveDepths);
        gWaveDepths = NULL;
    }
    gSwells = NULL;
    gSwellOwners = NULL;
    gSwellLists = NULL;
    gSwellCount = 0;
}

/* @implements 0x800B7EB4 us wavesAlloc
   WHAT IT DOES: allocates what the settings of the waves call for
   HOW: vertices and triangles have two buffers for one view and four for two
   WAITS: no
   entry: gWaves, gWaveViewports; exit: the pointers, the texture loaded */
void wavesAlloc(void) {
    s32 i;
    s32 size;

    wavesFree();
    gWaveHeights = memAllocSafe(gWaves.steps * sizeof(f32), POOL_COLOUR);
    gWavePhases = memAllocSafe(gWaves.gridSize * sizeof(WavePhase) * gWaves.gridSize, POOL_COLOUR);
    gWaveTexCoords = memAllocSafe((gWaves.tiles + 1) * sizeof(WaveTexCoord) * (gWaves.tiles + 1), POOL_COLOUR);
    size = (gWaves.tiles + 1) * sizeof(f32) * (gWaves.tiles + 1);
    gWaveEdges[0] = memAllocSafe(size * 9, POOL_COLOUR);
    for (i = 1; i < 9; i++) {
        gWaveEdges[i] = (f32 *) ((s32) gWaveEdges[0] + i * size);
    }
    size = (gWaves.tiles + 1) * (WAVE_PARTS * sizeof(Vertex)) * (gWaves.tiles + 1);
    if (gWaveViewports != 2) {
        gWaveVertices[0] = memAllocSafe(size * 2, POOL_COLOUR);
        gWaveVertices[1] = (Vertex *) ((s32) gWaveVertices[0] + size);
    } else {
        gWaveVertices[0] = memAllocSafe(size * 4, POOL_COLOUR);
        gWaveVertices[1] = (Vertex *) ((s32) gWaveVertices[0] + size);
        gWaveVertices[2] = (Vertex *) ((s32) gWaveVertices[1] + size);
        gWaveVertices[3] = (Vertex *) ((s32) gWaveVertices[2] + size);
    }
    size = gWaves.tiles * (2 * sizeof(Triangle)) * gWaves.tiles;
    if (gWaveViewports != 2) {
        gWaveTriangles[0] = memAllocSafe(size * 2, POOL_COLOUR);
        gWaveTriangles[1] = (Triangle *) ((s32) gWaveTriangles[0] + size);
    } else {
        gWaveTriangles[0] = memAllocSafe(size * 4, POOL_COLOUR);
        gWaveTriangles[1] = (Triangle *) ((s32) gWaveTriangles[0] + size);
        gWaveTriangles[2] = (Triangle *) ((s32) gWaveTriangles[1] + size);
        gWaveTriangles[3] = (Triangle *) ((s32) gWaveTriangles[2] + size);
    }
    gWaveTexture = textureLoad(gWaves.textureId);
}

/* @implements 0x800B8134 us wavesReadHeader
   WHAT IT DOES: takes the settings of the waves out of the level's header
   HOW: heights are 8.8 fixed; with two views the parts have 4 tiles and 3 by 3 parts are drawn
   WAITS: no
   entry: the header; exit: gWaves */
void wavesReadHeader(LevelHeader *header) {
    if (gWaveViewports != 2) {
        gWaves.tiles = header->waveTiles;
    } else {
        gWaves.tiles = 4;
    }
    gWaves.gridSize = header->waveGridSize;
    gWaves.cyclesA = header->waveCyclesA;
    gWaves.heightA = header->waveHeightA / 256.0f;
    gWaves.phaseA = header->wavePhaseA << 8;
    gWaves.cyclesB = header->waveCyclesB;
    gWaves.heightB = header->waveHeightB / 256.0f;
    gWaves.phaseB = header->wavePhaseB << 8;
    gWaves.steps = header->waveSteps & ~1;
    if (gWaveViewports != 2) {
        gWaves.viewSize = header->waveViewSize;
    } else {
        gWaves.viewSize = 3;
    }
    gWaves.halved = header->waveHalved;
    gWaves.textureId = header->waveTextureId & 0xFFFF;
    gWaves.repeatU = header->waveRepeatU;
    gWaves.repeatV = header->waveRepeatV;
    gWaves.scrollU = header->waveScrollU;
    gWaves.scrollV = header->waveScrollV;
    gWaves.power = header->wavePower / 256.0f;
    gWaves.shorePower = header->waveShorePower / 256.0f;
    gWaves.depthScale = header->waveDepthScale / 256.0f;
    gWaves.shaded = header->waveShaded;
}

/* @implements 0x800B82B4 us wavesInit
   WHAT IT DOES: makes the moving water of a level
   HOW: the table of heights is the sum of two sines; the phases are random but the same each time;
        25 parts of vertices and their triangles are laid out, and four corners for flat parts
   WAITS: no
   entry: the level's model and header, how many views; exit: everything the waves use */
void wavesInit(LevelModel *model, LevelHeader *header, s32 viewports) {
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 angleA;
    s32 angleB;
    s32 angleStepA;
    s32 part;
    s32 angleStepB;
    Vertex *vertices;

    gWaveViewports = viewports;
    wavesReadHeader(header);
    wavesAlloc();
    wavesReadModel(model, header);
    gWaveBlockSizeX = gWaveBlockWidth;
    gWaveBlockSizeZ = gWaveBlockDepth;
    gWaveTileX = gWaveBlockSizeX / gWaves.tiles;
    gWaveTileZ = gWaveBlockSizeZ / gWaves.tiles;
    gWaveScrollU = 0;
    gWaveScrollV = 0;
    gWaveTileU = ((gWaterTexture->width * gWaves.repeatU) << 5) / gWaves.tiles;
    gWaveTileV = ((gWaterTexture->height * gWaves.repeatV) << 5) / gWaves.tiles;
    gWaveMaskU = (gWaterTexture->width << 5) - 1;
    gWaveMaskV = (gWaterTexture->height << 5) - 1;
    gWaveTextureTime = 0;
    angleA = gWaves.phaseA;
    angleStepA = (gWaves.cyclesA << 16) / gWaves.steps;
    angleB = gWaves.phaseB;
    angleStepB = (gWaves.cyclesB << 16) / gWaves.steps;
    gWaveHeightMin = 10000.0f;
    gWaveHeightMax = -10000.0f;
    for (i = 0; i < gWaves.steps; i++) {
        gWaveHeights[i] = mathSinf(angleA) * gWaves.heightA + mathSinf(angleB) * gWaves.heightB;
        if (gWaves.halved) {
            gWaveHeights[i] *= 2.0f;
        }
        if (gWaveHeights[i] < gWaveHeightMin) {
            gWaveHeightMin = gWaveHeights[i];
        }
        if (gWaveHeightMax < gWaveHeights[i]) {
            gWaveHeightMax = gWaveHeights[i];
        }
        angleA += angleStepA;
        angleB += angleStepB;
    }
    randomSaveSeed();
    randomSetSeed(RANDOM_SEED);
    n = 0;
    for (i = 0; i < gWaves.gridSize; i++) {
        for (j = 0; j < gWaves.gridSize; j++) {
            gWavePhases[n].a = randomRange(0, gWaves.steps - 1);
            gWavePhases[n].b = randomRange(0, gWaves.steps - 1);
            n++;
        }
    }
    randomRestoreSeed();
    if (viewports != 2) {
        viewports = 2;
    } else {
        viewports = 4;
    }
    n = 0;
    for (part = 0; part < WAVE_PARTS; part++) {
        for (i = 0; i <= gWaves.tiles; i++) {
            for (j = 0; j <= gWaves.tiles; j++) {
                for (k = 0; k < viewports; k++) {
                    gWaveVertices[k][n].x = j * gWaveTileX + 0.5;
                    gWaveVertices[k][n].z = i * gWaveTileZ + 0.5;
                    if (!gWaves.shaded) {
                        gWaveVertices[k][n].r = 255;
                        gWaveVertices[k][n].g = 255;
                        gWaveVertices[k][n].b = 255;
                    } else {
                        gWaveVertices[k][n].r = 0;
                        gWaveVertices[k][n].g = 0;
                        gWaveVertices[k][n].b = 0;
                    }
                    gWaveVertices[k][n].a = 255;
                }
                n++;
            }
        }
    }
    n = 0;
    for (i = 0; i < gWaves.tiles; i++) {
        for (j = 0; j < gWaves.tiles; j++) {
            for (k = 0; k < viewports; k++) {
                gWaveTriangles[k][n].vi.s.flags = TRI_DRAW_BOTH;
                gWaveTriangles[k][n].vi.s.vi0 = j;
                gWaveTriangles[k][n].vi.s.vi1 = j + gWaves.tiles + 1;
                gWaveTriangles[k][n].vi.s.vi2 = j + 1;
                n++;
                gWaveTriangles[k][n].vi.s.flags = TRI_DRAW_BOTH;
                gWaveTriangles[k][n].vi.s.vi0 = j + 1;
                gWaveTriangles[k][n].vi.s.vi1 = j + gWaves.tiles + 1;
                gWaveTriangles[k][n].vi.s.vi2 = j + gWaves.tiles + 2;
                n--;
            }
            n += 2;
        }
    }
    wavesMakeEdges();
    n = (gWaves.tiles + 1) * gWaves.tiles;
    for (i = 0; i < 2; i++) {
        gWaveFlatVertices[i][0].x = gWaveVertices[i][0].x;
        gWaveFlatVertices[i][0].y = 0;
        gWaveFlatVertices[i][0].z = gWaveVertices[i][0].z;
        gWaveFlatVertices[i][0].r = gWaveVertices[i][0].r;
        gWaveFlatVertices[i][0].g = gWaveVertices[i][0].g;
        gWaveFlatVertices[i][0].b = gWaveVertices[i][0].b;
        gWaveFlatVertices[i][0].a = gWaveVertices[i][0].a;
        gWaveFlatVertices[i][1].x = gWaveVertices[i][gWaves.tiles].x;
        gWaveFlatVertices[i][1].y = 0;
        gWaveFlatVertices[i][1].z = gWaveVertices[i][gWaves.tiles].z;
        gWaveFlatVertices[i][1].r = gWaveVertices[i][gWaves.tiles].r;
        gWaveFlatVertices[i][1].g = gWaveVertices[i][gWaves.tiles].g;
        gWaveFlatVertices[i][1].b = gWaveVertices[i][gWaves.tiles].b;
        gWaveFlatVertices[i][1].a = gWaveVertices[i][gWaves.tiles].a;
        gWaveFlatVertices[i][2].x = gWaveVertices[i][n].x;
        gWaveFlatVertices[i][2].y = 0;
        gWaveFlatVertices[i][2].z = gWaveVertices[i][n].z;
        gWaveFlatVertices[i][2].r = gWaveVertices[i][n].r;
        gWaveFlatVertices[i][2].g = gWaveVertices[i][n].g;
        gWaveFlatVertices[i][2].b = gWaveVertices[i][n].b;
        gWaveFlatVertices[i][2].a = gWaveVertices[i][n].a;
        gWaveFlatVertices[i][3].x = gWaveVertices[i][n + gWaves.tiles].x;
        gWaveFlatVertices[i][3].y = 0;
        gWaveFlatVertices[i][3].z = gWaveVertices[i][n + gWaves.tiles].z;
        gWaveFlatVertices[i][3].r = gWaveVertices[i][n + gWaves.tiles].r;
        gWaveFlatVertices[i][3].g = gWaveVertices[i][n + gWaves.tiles].g;
        gWaveFlatVertices[i][3].b = gWaveVertices[i][n + gWaves.tiles].b;
        gWaveFlatVertices[i][3].a = gWaveVertices[i][n + gWaves.tiles].a;
    }
    wavesMeasureDepths(model);
    if (gWaves.viewSize == 3) {
        gWaveViewPieces = gWaveViewPieces3;
        gWaveViewEdges = gWaveViewEdges3;
    } else {
        gWaves.viewSize = 5;
        gWaveViewPieces = gWaveViewPieces5;
        gWaveViewEdges = gWaveViewEdges5;
    }
    gSwellCount = 0;
    gWavePowerTime = 0;
    gWavePowerObject = NULL;
    gWaveBuffer = 0;
}
