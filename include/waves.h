/* waves.h: the moving water. Every block of the level with water of this kind is a patch; the water
 * around the camera is drawn as a grid of tiles whose heights come from one table of waves and a
 * grid of random phases. Swells are round waves that objects make on top of that.
 */
#ifndef WAVES_H
#define WAVES_H

#include "level.h"

#define WAVE_VIEW_MAX 26                /* parts of the water near a camera, and the end */
#define SWELLS_MAX 32
#define SWELL_LIST 8                    /* swells over one column of tiles */
#define NO_SWELL 255
#define WAVE_FADE_MAX 128

/* How the waves of the level move, worked out from its header: 80 bytes */
typedef struct WaveSettings {
    s32 tiles;                  /* 0x00  along one side of a part */
    s32 gridSize;               /* 0x04  the phases repeat after so many tiles */
    s32 cyclesA;                /* 0x08  two sines make the table of heights */
    f32 heightA;                /* 0x0C */
    s32 phaseA;                 /* 0x10 */
    s32 cyclesB;                /* 0x14 */
    f32 heightB;                /* 0x18 */
    s32 phaseB;                 /* 0x1C */
    s32 steps;                  /* 0x20  entries of the table of heights */
    s32 viewSize;               /* 0x24  parts along one side of what is drawn: 3 or 5 */
    s32 halved;                 /* 0x28  1: a patch is cut into 2 by 2 parts */
    s32 textureId;              /* 0x2C */
    s32 repeatU;                /* 0x30 */
    s32 repeatV;                /* 0x34 */
    s32 scrollU;                /* 0x38 */
    s32 scrollV;                /* 0x3C */
    f32 power;                  /* 0x40  all heights are multiplied by it */
    f32 shorePower;             /* 0x44  what is left of it where the water has no depth */
    f32 depthScale;             /* 0x48  makes depths 0 to 511 */
    s32 shaded;                 /* 0x4C  1: a second texture shows by height and depth */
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

/* The water of one block: 28 bytes */
typedef struct WavePatch {
    LevelBlock *block;          /* 0x00 */
    s16 x;                      /* 0x04 */
    s16 y;                      /* 0x06 */
    s16 z;                      /* 0x08 */
    u8 column;                  /* 0x0A */
    u8 row;                     /* 0x0B */
    s32 cell;                   /* 0x0C  into gWaveCells */
    s16 gridZ;                  /* 0x10  where it starts in the grid of phases */
    s16 gridX;                  /* 0x12 */
    u8 fade[2][4];              /* 0x14  for each view and quarter: 0 seen, 128 hidden */
} WavePatch;

/* A part of the water that is seen: 12 bytes */
typedef struct WaveView {
    s16 patch;                  /* 0x00  -1: the end */
    s16 quarter;                /* 0x02  bit 0: the right half, bit 1: the far half */
    s16 gridX;                  /* 0x04 */
    s16 gridZ;                  /* 0x06 */
    s32 depth;                  /* 0x08  into gWaveDepths; counted up while the part is made */
} WaveView;

/* A round wave: 64 bytes */
typedef struct Swell {
    f32 zMin;                   /* 0x00 */
    f32 zMax;                   /* 0x04 */
    f32 x;                      /* 0x08 */
    f32 z;                      /* 0x0C */
    f32 radius;                 /* 0x10 */
    f32 radiusSquared;          /* 0x14 */
    u16 index;                  /* 0x18 */
    u16 angle;                  /* 0x1A */
    u32 step;                   /* 0x1C  sixteenths of an angle for each frame */
    f32 turn;                   /* 0x20  angle for each unit of way */
    f32 height;                 /* 0x24 */
    f32 speed;                  /* 0x28 */
    f32 length;                 /* 0x2C */
    u8 alongX;                  /* 0x30  the wave runs along x from the middle, not round it */
    u8 alongZ;                  /* 0x31 */
    u8 swl_32[14];              /* 0x32 */
} Swell;

/* The heights of the water at one place over a whole turn of the waves */
typedef struct WaveTrack {
    s16 y;                      /* 0x00 */
    u8 shift;                   /* 0x02  the heights are in sixteenths, shifted right by this */
    u8 unread;                  /* 0x03  set to 1, never read */
    u16 time;                   /* 0x04 */
    u16 steps;                  /* 0x06 */
    u16 column;                 /* 0x08 */
    u16 row;                    /* 0x0A */
    u16 patch;                  /* 0x0C */
    s8 heights[1];              /* 0x0E  one for every second step */
} WaveTrack;

/* A triangle of the waves for the rings on water: 20 bytes */
typedef struct WaveTriangle {
    Vec3s corners[3];           /* 0x00 */
    s16 wtr_12;                 /* 0x12 */
} WaveTriangle;

extern f32 *gWaveHeights;
extern WavePhase *gWavePhases;
extern WaveTexCoord *gWaveTexCoords;
extern f32 *gWaveEdges[9];              /* how much of the waves is left at each corner */
extern Vertex *gWaveVertices[4];        /* two buffers, for each of two views */
extern Triangle *gWaveTriangles[4];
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
extern s32 gWaveRowMasks[64];
extern s16 gWaveVisible[];
extern WaveView gWaveView[WAVE_VIEW_MAX];
extern f32 gWavePowerEnd;
extern f32 gWavePowerStep;
extern s32 gWavePowerTime;

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
s32 cameraGetLayout(void);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
f32 sqrtf(f32 x);
Texture *textureFrame(Texture *texture, s32 frame);

#endif
