/* waves.h: the moving water. Every block of the level with water of this kind is a patch; the water
 * around the camera is drawn as a grid of tiles whose heights come from one table of waves and a
 * grid of random phases. Swells are round waves that objects make on top of that.
 */
#ifndef WAVES_H
#define WAVES_H

#include "level.h"

#define WAVE_VIEWS 4
#define WAVE_BUFFER(view) ((view) * 2 + gWaveBuffer)
#define WAVE_VIEW_MAX 26                /* parts of the water near a camera, and the end */
#define WAVE_ROWS_MAX 64                /* rows of blocks: a bit for each column with water */
#define WAVE_VISIBLE_MAX 512            /* blocks seen in one viewport */
#define SWELLS_MAX 32
#define SWELL_LIST 8                    /* swells over one column of tiles */
#define NO_SWELL 255
#define BATCH_WAVE_LEVEL 0x00400000     /* its first vertex is the level of the water */
#define WAVE_FADE_MAX 128
#define WAVE_TILES_MAX 15               /* of a patch of wavegrid.c, along a side */

/* How the waves of the level move, worked out from its header */
typedef struct WaveSettings {
    s32 tiles;                  /* along one side of a part */
    s32 gridSize;               /* the phases repeat after so many tiles */
    s32 cyclesA;                /* two sines make the table of heights */
    f32 heightA;
    s32 phaseA;
    s32 cyclesB;
    f32 heightB;
    s32 phaseB;
    s32 steps;                  /* entries of the table of heights */
    s32 viewSize;               /* parts along one side of what is drawn: 3 or 5 */
    s32 halved;                 /* 1: a patch is cut into 2 by 2 parts */
    s32 textureId;
    s32 repeatU;
    s32 repeatV;
    s32 scrollU;
    s32 scrollV;
    f32 power;                  /* all heights are multiplied by it */
    f32 shorePower;             /* what is left of it where the water has no depth */
    f32 depthScale;             /* makes depths 0 to 511 */
    s32 shaded;                 /* 1: a second texture shows by height and depth */
} WaveSettings;

/* Two places in the table of heights */
typedef struct WavePhase {
    s16 a;
    s16 b;
} WavePhase;

typedef struct WaveTexCoord {
    s16 u;
    s16 v;
} WaveTexCoord;

/* The water of one block, or of one cell (wavegrid.c) */
typedef struct WavePatch {
    LevelBlock *block;          /* NULL: a cell's */
    u64 blocks;                 /* of a cell: a bit for each block that has water in it */
    u16 wet[WAVE_TILES_MAX];    /* of a cell: for each row a bit for each tile with water */
    s16 whole;                  /* of a cell: 1: all its tiles have water, and wet is not used */
    s16 x;
    s16 y;
    s16 z;
    u8 column;
    u8 row;
    s32 cell;                   /* into gWaveCells */
    s16 gridZ;                  /* where it starts in the grid of phases */
    s16 gridX;
    u8 fade[WAVE_VIEWS][4];     /* for each view and quarter: 0 seen, 128 hidden */
} WavePatch;

/* A part of the water that is seen */
typedef struct WaveView {
    s16 patch;                  /* -1: the end */
    s16 quarter;                /* bit 0: the right half, bit 1: the far half */
    s16 gridX;
    s16 gridZ;
    s32 depth;                  /* into gWaveDepths; counted up while the part is made */
} WaveView;

/* A round wave */
typedef struct Swell {
    f32 zMin;
    f32 zMax;
    f32 x;
    f32 z;
    f32 radius;
    f32 radiusSquared;
    u16 index;
    u16 angle;
    u32 step;                   /* sixteenths of an angle for each retrace */
    f32 turn;                   /* angle for each unit of way */
    f32 height;
    f32 speed;
    f32 length;
    u8 alongX;                  /* the wave runs along x from the middle, not round it */
    u8 alongZ;
} Swell;

/* The heights of the water at one place over a whole turn of the waves */
typedef struct WaveTrack {
    s16 y;
    u8 shift;                   /* the heights are in sixteenths, shifted right by this */
    u16 time;
    u16 steps;
    u16 column;
    u16 row;
    u16 patch;
    s8 heights[1];              /* one for every second step */
} WaveTrack;

/* A triangle of the waves, for the shadows and the rings on water */
typedef struct WaveTriangle {
    Vec3s corners[3];
} WaveTriangle;

extern f32 *gWaveHeights;
extern WavePhase *gWavePhases;
extern WaveTexCoord *gWaveTexCoords;
extern f32 *gWaveEdges[9];              /* how much of the waves is left at each corner */
extern Vertex *gWaveViewVertices[2 * WAVE_VIEWS]; /* two buffers for each view: WAVE_BUFFER */
extern Triangle *gWaveTriangles[4];     /* two buffers, the same for all views; the last two are not used */
extern Triangle gWaveFlatTriangles[4];
extern Vertex gWaveFlatVertices[2][4];
extern Texture *gWaveTexture;
extern u32 *gWaveCells;                 /* a byte for each quarter: the part's number, 0: flat */
extern WavePatch *gWavePatches;
extern s32 gWaveVisibleCount;
extern s16 *gWaveViewPieces;
extern s16 *gWaveViewEdges;
extern u8 *gWaveDepths;
extern s32 gWaveDepthsPerPatch;
extern ColourCycle *gWaveColour;
extern u8 *gSwellLists;
extern s32 gSwellCount;
extern s32 gSwellColumns;
extern Swell *gSwells;
extern Object **gSwellOwners;
extern Object *gWavePowerObject;
extern WaveSettings gWaves;
extern s32 gWaveBuffer;
extern s32 gWaveViewports;
extern TriangleBatch *gWaterBatch;
extern Texture *gWaterTexture;
extern s32 gWaveScrollU;
extern s32 gWaveScrollV;
extern s32 gWaveTileU;
extern s32 gWaveTileV;
extern s32 gWaveMaskU;
extern s32 gWaveMaskV;
extern s32 gWaveTextureTime;
extern f32 gWaveBlockSizeX;
extern f32 gWaveBlockSizeZ;
extern s32 gWaveBlockWidth;
extern s32 gWaveBlockDepth;
extern s32 gWaveBlockX;
extern s32 gWaveBlockZ;
extern f32 gWaveTileX;
extern f32 gWaveTileZ;
extern s32 gWaveOriginX;
extern s32 gWaveOriginZ;
extern s32 gWaveColumns;
extern s32 gWaveRows;
extern s32 gWavePatchCount;
extern s32 gWaveBlockCount;
extern s32 gWaveGrid;
extern s32 gWaveRowMasks[WAVE_ROWS_MAX];
extern s16 gWaveVisible[WAVE_VISIBLE_MAX];
extern WaveView gWaveView[WAVE_VIEW_MAX];
extern f32 gWavePowerEnd;
extern f32 gWavePowerStep;
extern s32 gWavePowerTime;

#endif
