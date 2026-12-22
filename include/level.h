/* level.h: a level as loaded. The header says what kind of race it is and how it looks; the model
 * is cut into blocks, each block into batches of triangles with one texture. Offsets are the ROM's,
 * read from the code; a field named by its offset is not explained yet.
 */
#ifndef LEVEL_H
#define LEVEL_H

#include "game.h"

/* A level's header, from the ROM (levelGetHeader returns the running level's) */
typedef struct LevelHeader {
    s8 world;                   /* 0x00  -1: none */
    s8 lvl_1;                   /* 0x01 */
    s8 waterThrowsCars;                   /* 0x02 */
    s8 drawn;                   /* 0x03  set to 1 each time a view is drawn */
    u8 maxFrameStep[4];                /* 0x04  by the number of players */
    f32 maxHeight;                  /* 0x08 */
    f32 lvl_C;                  /* 0x0C */
    f32 lvl_10;                 /* 0x10 */
    s32 lvl_14;                 /* 0x14 */
    u8 lvl_18[8];               /* 0x18 */
    s8 aiFiles[20];              /* 0x20  file numbers, by the kind of game */
    s16 modelId;                /* 0x34  the level model's number */
    s16 objectMapId;            /* 0x36 */
    s16 skyId;                  /* 0x38  the sky dome's object, -1: none */
    s16 fogNear;                /* 0x3A */
    s16 fogFar;                 /* 0x3C */
    s16 fogR;                   /* 0x3E  the colour is the low byte */
    s16 fogG;                   /* 0x40 */
    s16 fogB;                   /* 0x42 */
    u8 lvl_44[5];               /* 0x44 */
    s8 skyDome;                 /* 0x49  -1: a textured plane, 0: the dome follows the camera */
    s8 speedLimit;                  /* 0x4A */
    s8 laps;                  /* 0x4B */
    s8 raceType;                /* 0x4C  bit 6: a challenge; read as u8 in places */
    s8 usualVehicle;            /* 0x4D */
    s8 vehicleChoices;                  /* 0x4E */
    s8 checkpointPaths[3];               /* 0x4F  by the vehicle */
    u8 music;                   /* 0x52 */
    u8 lvl_53;                  /* 0x53 */
    u16 instruments;            /* 0x54 */
    u8 waveTiles;                 /* 0x56  0x56 to 0x71: how the waves move */
    u8 waveGridSize;                 /* 0x57 */
    u8 waveCyclesA;                 /* 0x58 */
    u8 wavePhaseA;                 /* 0x59 */
    s16 waveHeightA;                /* 0x5A  8.8 fixed */
    u8 waveCyclesB;                 /* 0x5C */
    u8 wavePhaseB;                 /* 0x5D */
    s16 waveHeightB;                /* 0x5E  8.8 fixed */
    s16 waveSteps;                /* 0x60 */
    s16 wavePower;                /* 0x62  8.8 fixed */
    s16 waveShorePower;                /* 0x64  8.8 fixed */
    s16 waveDepthScale;                /* 0x66  8.8 fixed */
    s16 waveTextureId;                /* 0x68 */
    u8 waveRepeatU;                 /* 0x6A */
    u8 waveRepeatV;                 /* 0x6B */
    s8 waveScrollU;                 /* 0x6C */
    s8 waveScrollV;                 /* 0x6D */
    s16 waveViewSize;                /* 0x6E */
    u8 waveShaded;                 /* 0x70 */
    u8 waveHalved;                 /* 0x71 */
    u8 lvl_72[2];               /* 0x72 */
    struct ColourCycle *colourCycles[7]; /* 0x74  (void *) -1: none; numbers until loaded */
    s16 weatherOn;              /* 0x90 */
    s16 weatherKind;            /* 0x92 */
    u8 weatherIntensity;        /* 0x94 */
    u8 weatherOpacity;          /* 0x95 */
    s16 weatherVelX;            /* 0x96 */
    s16 weatherVelY;            /* 0x98 */
    s16 weatherVelZ;            /* 0x9A */
    s8 cameraFov;               /* 0x9C */
    u8 backgroundR;             /* 0x9D */
    u8 backgroundG;             /* 0x9E */
    u8 backgroundB;             /* 0x9F */
    u8 skyRepeatU;              /* 0xA0  the sky plane's texture: how often it repeats */
    u8 skyRepeatV;              /* 0xA1 */
    s8 skyScrollU;              /* 0xA2  how far it moves in a frame */
    s8 skyScrollV;              /* 0xA3 */
    Texture *skyTexture;        /* 0xA4 */
    s16 skyU;                   /* 0xA8  where it is now */
    s16 skyV;                   /* 0xAA */
    struct LightCycle *lightCycle; /* 0xAC  (void *) -1: none; a number until loaded */
    s16 infoNumber;                 /* 0xB0 */
    u8 lvl_B2;                  /* 0xB2 */
    u8 voiceLimit;              /* 0xB3 */
    u8 voidR;                   /* 0xB4  the colour of the walls that hide the level's edges */
    u8 voidG;                   /* 0xB5 */
    u8 voidB;                   /* 0xB6 */
    u8 hasVoid;                 /* 0xB7 */
    u8 bossIndex[2];               /* 0xB8 */
    s16 secondObjectMapId;                 /* 0xBA */
    u8 hudOff;                  /* 0xBC */
    s8 smoothEdges;             /* 0xBD  sets bit 0 of the batches' flags, as race types 6 and 7 do */
    u8 skyTopR;                 /* 0xBE  the sky of two colours, for many players */
    u8 skyTopG;                 /* 0xBF */
    u8 skyTopB;                 /* 0xC0 */
    u8 skyBottomR;              /* 0xC1 */
    u8 skyBottomG;              /* 0xC2 */
    u8 skyBottomB;              /* 0xC3 */
} LevelHeader;

/* A colour that runs through a list; the header is followed by the list */
typedef struct ColourCycle {
    s32 count;                  /* 0x00 */
    s32 index;                  /* 0x04 */
    s32 time;                   /* 0x08 */
    s32 length;                 /* 0x0C */
    u8 r, g, b, a;              /* 0x10  the colour now */
    struct {
        u8 r, g, b, a;
        s32 time;
    } steps[1];                 /* 0x14 */
} ColourCycle;

/* A brightness that runs through a list */
typedef struct LightCycle {
    u16 count;                  /* 0x00 */
    u16 index;                  /* 0x02 */
    u16 time;                   /* 0x04 */
    u16 length;                 /* 0x06 */
    s32 brightness;             /* 0x08  the brightness now */
    struct {
        u16 brightness;
        u16 time;
    } steps[1];                 /* 0x0C */
} LightCycle;

/* A texture of the level: 8 bytes */
typedef struct LevelTexture {
    Texture *texture;           /* 0x00  its number until loaded */
    u8 ltx_4[3];                /* 0x04 */
    s8 surface;                 /* 0x07  what one drives on: 11 and 14 are water */
} LevelTexture;

#define SURFACE_WATER 11
#define SURFACE_WATER_BLOCK 14
#define SURFACE_15 15

#define BATCH_NO_TEXTURE 0xFF

/* flags of a batch */
#define BATCH_BIT_4        0x00000010
#define BATCH_HIDDEN       0x00000100
#define BATCH_NOT_SOLID    0x00000300
#define BATCH_BIT_11       0x00000800
#define BATCH_WATER        0x00002000
#define BATCH_ANIMATED     0x00010000
#define BATCH_LIGHT_CYCLE  0x00040000
#define BATCH_BIT_27       0x08000000   /* one of its vertices had the colour 1 1 1 */
#define BATCH_COLOUR_SHIFT 28           /* three bits: which of the colour cycles, 1 to 7 */
#define BATCH_COLOUR(flags) (((flags) >> BATCH_COLOUR_SHIFT) & 7)

/* Triangles with one texture: 12 bytes. The next batch's starts are this one's ends. */
typedef struct TriangleBatch {
    u8 textureIndex;            /* 0x00  into LevelModel.textures */
    s8 bodyVertexCount;                   /* 0x01 */
    s16 vertexStart;            /* 0x02 */
    s16 triangleStart;          /* 0x04 */
    u8 frameFraction;           /* 0x06  the animation's position below frame */
    u8 frame;                   /* 0x07 */
    u32 flags;                  /* 0x08 */
} TriangleBatch;

/* A triangle's planes: numbers into LevelBlock.planes, its own first; bit 15 turns one over */
typedef struct CollisionFacet {
    u16 plane;                  /* 0x00 */
    u16 edges[3];               /* 0x02 */
} CollisionFacet;

typedef struct Plane {
    f32 a, b, c, d;             /* a x + b y + c z + d = 0 */
} Plane;

/* One block of the level: 0x44 bytes */
typedef struct LevelBlock {
    Vertex *vertices;           /* 0x00 */
    Triangle *triangles;        /* 0x04 */
    s32 blk_8;                  /* 0x08 */
    TriangleBatch *batches;     /* 0x0C  one more than there are */
    s16 *cells;                 /* 0x10  for each triangle: which eighths of the block it touches,
                                         in x the low 8 bits, in z the high */
    CollisionFacet *facets;     /* 0x14  for each triangle */
    Plane *planes;              /* 0x18 */
    s16 vertexCount;            /* 0x1C */
    s16 triangleCount;          /* 0x1E */
    s16 batchCount;             /* 0x20 */
    s16 blk_22;                 /* 0x22 */
    s32 blk_24;                 /* 0x24 */
    s16 visibleOffset;          /* 0x28  into LevelModel.visible: what is seen from here */
    s8 blk_2A;                  /* 0x2A */
    s8 hasWaves;                /* 0x2B  1 when any but 0 */
    s32 normalVertices;                 /* 0x2C */
    s16 unread;                 /* 0x30  cleared, never read */
    s16 waterBatchCount;        /* 0x32 */
    s16 *waterBatches;          /* 0x34 */
    s16 waterHeight;            /* 0x38  -10000: no water */
    s16 blk_3A;                 /* 0x3A */
    s32 flags;                  /* 0x3C  bit 1: draws the void behind its box */
    u8 opaqueBatchCount;        /* 0x40  the batches before it are drawn first */
    s8 blk_41[3];               /* 0x41 */
} LevelBlock;

/* The tree that sorts the blocks: each node cuts the level at a value of x, y or z */
typedef struct BlockTreeNode {
    s16 below;                  /* 0x00  the node for less than value, -1: none */
    s16 above;                  /* 0x02 */
    u8 axis;                    /* 0x04  0: x, 1: y, else z */
    u8 split;                   /* 0x05  the first block of the upper half */
    s16 value;                  /* 0x06 */
} BlockTreeNode;

typedef struct LevelModel {
    LevelTexture *textures;     /* 0x00 */
    LevelBlock *blocks;         /* 0x04 */
    BoundingBox *bounds;        /* 0x08  one for each block */
    void *unreadPart;           /* 0x0C  made an address, never read */
    u8 *visible;                /* 0x10  a bit for each block */
    BlockTreeNode *tree;        /* 0x14 */
    s16 textureCount;           /* 0x18 */
    s16 blockCount;             /* 0x1A */
    s16 model_1C;               /* 0x1C */
    s16 animatedTextureCount;   /* 0x1E */
    Sprite *minimap;            /* 0x20 */
    u16 minimapAngle;               /* 0x24  the map's angle in degrees */
    s16 model_26;               /* 0x26 */
    f32 minimapScaleX;          /* 0x28 */
    f32 minimapScaleZ;          /* 0x2C */
    s16 minimapOriginX;               /* 0x30  the map's origin; minimapX and Y are the mirrored one */
    s16 minimapOriginY;               /* 0x32 */
    s16 minimapX;               /* 0x34 */
    s16 minimapY;               /* 0x36 */
    s32 minimapColour;               /* 0x38 */
    s16 xMin;                   /* 0x3C */
    s16 xMax;                   /* 0x3E */
    s16 yMin;                   /* 0x40 */
    s16 yMax;                   /* 0x42 */
    s16 zMin;                   /* 0x44 */
    s16 zMax;                   /* 0x46 */
    s32 size;                   /* 0x48  the file's bytes; what is worked out comes after */
} LevelModel;

/* One height of the ground or of water over a place: 20 bytes */
typedef struct SurfaceHeight {
    f32 y;                      /* 0x00 */
    f32 normalX;                /* 0x04 */
    f32 normalY;                /* 0x08 */
    f32 normalZ;                /* 0x0C */
    s8 surface;                 /* 0x10 */
} SurfaceHeight;

/* A corner of the void, sorted by its place across the view: 8 bytes */
typedef struct VoidPoint {
    s16 across;                 /* 0x00 */
    s16 y;                      /* 0x02 */
    s16 unread;                 /* 0x04  cleared, never read */
    s8 flags;                   /* 0x06 */
    s8 edge;                    /* 0x07  its edge's number */
} VoidPoint;

/* The buffers of one viewport for the void, two of each, used in turn */
typedef struct VoidBuffers {
    Triangle *triangles[2];     /* 0x00 */
    Vertex *vertices[2];        /* 0x08 */
} VoidBuffers;

/* vertices and triangles for the game's microcode; v and t are physical addresses */
#define gSPVertices(pkt, v, n) \
    gDma1p(pkt, G_DMAVTX, v, ((((n) << 3) + (n)) << 1) + 8, (((n) - 1) << 3) | ((u32) (v) & 6))
#define gSPTriangles(pkt, t, n, textured) \
    gDma1p(pkt, G_DMATRI, t, (n) * 16, (((n) - 1) << 4) | (textured))
#define G_DMAVTX 0x04

extern LevelModel *gLevelModel;         /* 0x800DC918 */
extern LevelHeader *gTrackHeader;       /* 0x800DC91C */

#endif
