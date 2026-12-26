/* wavesetup.c: gets the moving water ready when a level is loaded, and gives its memory back. */
#include "waves.h"

#define POOL_COLOUR 0xFFFFFF
#define WAVE_PARTS 25
#define RANDOM_SEED 0x57415646          /* "WAVF" */
#define TRI_DRAW_BOTH 0x40

extern f32 gWaveHeightMin;
extern f32 gWaveHeightMax;
extern s16 gWaveViewPieces3[10];
extern s16 gWaveViewEdges3[10];
extern s16 gWaveViewPieces5[26];
extern s16 gWaveViewEdges5[26];

Vertex *gWaveViewVertices[2 * WAVE_VIEWS]; /* the cartridge's gWaveVertices has room for two views */

/* wavesFree
   WHAT IT DOES: gives back all memory of the waves
   HOW: each piece there is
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
    if (gWaveViewVertices[0] != NULL) {
        memFree(gWaveViewVertices[0]);
        gWaveViewVertices[0] = NULL;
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
    if (gSwells != NULL) {
        memFree(gSwells);
        gSwells = NULL;
    }
    if (gSwellOwners != NULL) {
        memFree(gSwellOwners);
        gSwellOwners = NULL;
    }
    if (gSwellLists != NULL) {
        memFree(gSwellLists);
        gSwellLists = NULL;
    }
    gSwellCount = 0;
}

/* wavesAlloc
   WHAT IT DOES: allocates what the settings of the waves call for
   HOW: the vertices have two buffers for each view, for each has waves of its own about its racer
   entry: gWaves, gWaveViewports; exit: the pointers, the texture loaded */
void wavesAlloc(void) {
    s32 i;
    s32 corners;
    s32 count;
    s32 buffers;

    wavesFree();
    corners = (gWaves.tiles + 1) * (gWaves.tiles + 1);
    buffers = gWaveViewports * 2;
    gWaveHeights = memAllocSafe(gWaves.steps * sizeof(f32), POOL_COLOUR);
    gWavePhases = memAllocSafe(gWaves.gridSize * gWaves.gridSize * sizeof(WavePhase), POOL_COLOUR);
    gWaveTexCoords = memAllocSafe(corners * sizeof(WaveTexCoord), POOL_COLOUR);
    gWaveEdges[0] = memAllocSafe(corners * 9 * sizeof(f32), POOL_COLOUR);
    for (i = 1; i < 9; i++) {
        gWaveEdges[i] = gWaveEdges[0] + i * corners;
    }
    count = corners * WAVE_PARTS;
    gWaveViewVertices[0] = memAllocSafe(count * buffers * sizeof(Vertex), POOL_COLOUR);
    for (i = 1; i < buffers; i++) {
        gWaveViewVertices[i] = gWaveViewVertices[0] + i * count;
    }
    count = gWaves.tiles * gWaves.tiles * 2;
    gWaveTriangles[0] = memAllocSafe(count * 2 * sizeof(Triangle), POOL_COLOUR);
    gWaveTriangles[1] = gWaveTriangles[0] + count;
    gWaveTexture = textureLoad(gWaves.textureId);
}

/* wavesReadHeader
   WHAT IT DOES: takes the settings of the waves out of the level's header
   HOW: heights are 8.8 fixed
   entry: the header; exit: gWaves */
void wavesReadHeader(LevelHeader *header) {
    gWaves.tiles = header->waveTiles;
    gWaves.gridSize = header->waveGridSize;
    gWaves.cyclesA = header->waveCyclesA;
    gWaves.heightA = header->waveHeightA / 256.0f;
    gWaves.phaseA = header->wavePhaseA << 8;
    gWaves.cyclesB = header->waveCyclesB;
    gWaves.heightB = header->waveHeightB / 256.0f;
    gWaves.phaseB = header->wavePhaseB << 8;
    gWaves.steps = header->waveSteps & ~1;
    gWaves.viewSize = header->waveViewSize;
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

/* wavesInit
   WHAT IT DOES: makes the moving water of a level
   HOW: the table of heights is the sum of two sines; the phases are random but the same each time;
        25 parts of vertices and their triangles are laid out, and four corners for flat parts
   entry: the level's model and header, how many views, WAVE_VIEWS at most; exit: everything the waves use */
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
    n = 0;
    for (part = 0; part < WAVE_PARTS; part++) {
        for (i = 0; i <= gWaves.tiles; i++) {
            for (j = 0; j <= gWaves.tiles; j++) {
                for (k = 0; k < viewports * 2; k++) {
                    gWaveViewVertices[k][n].x = j * gWaveTileX + 0.5;
                    gWaveViewVertices[k][n].z = i * gWaveTileZ + 0.5;
                    if (!gWaves.shaded) {
                        gWaveViewVertices[k][n].r = 255;
                        gWaveViewVertices[k][n].g = 255;
                        gWaveViewVertices[k][n].b = 255;
                    } else {
                        gWaveViewVertices[k][n].r = 0;
                        gWaveViewVertices[k][n].g = 0;
                        gWaveViewVertices[k][n].b = 0;
                    }
                    gWaveViewVertices[k][n].a = 255;
                }
                n++;
            }
        }
    }
    n = 0;
    for (i = 0; i < gWaves.tiles; i++) {
        for (j = 0; j < gWaves.tiles; j++) {
            for (k = 0; k < 2; k++) {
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
        gWaveFlatVertices[i][0].x = gWaveViewVertices[i][0].x;
        gWaveFlatVertices[i][0].y = 0;
        gWaveFlatVertices[i][0].z = gWaveViewVertices[i][0].z;
        gWaveFlatVertices[i][0].r = gWaveViewVertices[i][0].r;
        gWaveFlatVertices[i][0].g = gWaveViewVertices[i][0].g;
        gWaveFlatVertices[i][0].b = gWaveViewVertices[i][0].b;
        gWaveFlatVertices[i][0].a = gWaveViewVertices[i][0].a;
        gWaveFlatVertices[i][1].x = gWaveViewVertices[i][gWaves.tiles].x;
        gWaveFlatVertices[i][1].y = 0;
        gWaveFlatVertices[i][1].z = gWaveViewVertices[i][gWaves.tiles].z;
        gWaveFlatVertices[i][1].r = gWaveViewVertices[i][gWaves.tiles].r;
        gWaveFlatVertices[i][1].g = gWaveViewVertices[i][gWaves.tiles].g;
        gWaveFlatVertices[i][1].b = gWaveViewVertices[i][gWaves.tiles].b;
        gWaveFlatVertices[i][1].a = gWaveViewVertices[i][gWaves.tiles].a;
        gWaveFlatVertices[i][2].x = gWaveViewVertices[i][n].x;
        gWaveFlatVertices[i][2].y = 0;
        gWaveFlatVertices[i][2].z = gWaveViewVertices[i][n].z;
        gWaveFlatVertices[i][2].r = gWaveViewVertices[i][n].r;
        gWaveFlatVertices[i][2].g = gWaveViewVertices[i][n].g;
        gWaveFlatVertices[i][2].b = gWaveViewVertices[i][n].b;
        gWaveFlatVertices[i][2].a = gWaveViewVertices[i][n].a;
        gWaveFlatVertices[i][3].x = gWaveViewVertices[i][n + gWaves.tiles].x;
        gWaveFlatVertices[i][3].y = 0;
        gWaveFlatVertices[i][3].z = gWaveViewVertices[i][n + gWaves.tiles].z;
        gWaveFlatVertices[i][3].r = gWaveViewVertices[i][n + gWaves.tiles].r;
        gWaveFlatVertices[i][3].g = gWaveViewVertices[i][n + gWaves.tiles].g;
        gWaveFlatVertices[i][3].b = gWaveViewVertices[i][n + gWaves.tiles].b;
        gWaveFlatVertices[i][3].a = gWaveViewVertices[i][n + gWaves.tiles].a;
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
