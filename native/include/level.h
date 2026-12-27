/* level.h: a level as loaded. The header says what kind of race it is and how it looks; the model
 * is cut into blocks, each block into batches of triangles with one texture. Offsets in comments are
 * the cartridge's; a field named by its offset is not explained yet.
 */
#ifndef LEVEL_H
#define LEVEL_H

#include "game.h"

/* A level's header (levelGetHeader returns the running level's): the pack's PACK_LEVEL_HEADER n.
 * The running level's is a copy of its own (packCopy), for play writes to it */
typedef struct LevelHeader {
    s8 world;                   /* -1: none */
    s8 lvl_1;
    s8 waterThrowsCars;
    s8 drawn;                   /* set to 1 each time a view is drawn */
    u8 maxFrameStep[4];                /* by the number of players */
    f32 maxHeight;
    u8 skill[10];               /* the computer's racers, by the character */
    u8 skillAdventure[10];
    s8 aiFiles[10];             /* numbers of an AiTuning, by the kind of game */
    s8 chances[7];              /* of each choice in a challenge, in percent */
    u8 lvl_31[3];
    s16 modelId;                /* the level model's number */
    s16 objectMapId;
    s16 skyId;                  /* the sky dome's object, -1: none */
    s16 fogNear;
    s16 fogFar;
    s16 fogR;                   /* the colour is the low byte */
    s16 fogG;
    s16 fogB;
    u8 lvl_44[5];
    s8 skyDome;                 /* -1: a textured plane, 0: the dome follows the camera, 1, 2: it stands still */
    s8 speedLimit;
    s8 laps;
    s8 raceType;                /* bit 6: a challenge; read as u8 in places */
    s8 usualVehicle;
    s8 vehicleChoices;
    s8 checkpointPaths[3];               /* by the vehicle */
    u8 music;
    u8 lvl_53;
    u16 instruments;
    u8 waveTiles;                 /* and the next 21: how the waves move */
    u8 waveGridSize;
    u8 waveCyclesA;
    u8 wavePhaseA;
    s16 waveHeightA;                /* 8.8 fixed */
    u8 waveCyclesB;
    u8 wavePhaseB;
    s16 waveHeightB;                /* 8.8 fixed */
    s16 waveSteps;
    s16 wavePower;                /* 8.8 fixed */
    s16 waveShorePower;                /* 8.8 fixed */
    s16 waveDepthScale;                /* 8.8 fixed */
    s16 waveTextureId;
    u8 waveRepeatU;
    u8 waveRepeatV;
    s8 waveScrollU;
    s8 waveScrollV;
    s16 waveViewSize;
    u8 waveShaded;
    u8 waveHalved;
    u8 lvl_72[2];
    s32 colourCycleIds[7];      /* their numbers as assets (assetOwn), -1: none */
    struct ColourCycle *colourCycles[7]; /* set when the level is loaded; NULL: none */
    s16 weatherOn;
    s16 weatherKind;
    u8 weatherIntensity;
    u8 weatherOpacity;
    s16 weatherVelX;
    s16 weatherVelY;
    s16 weatherVelZ;
    s8 cameraFov;
    u8 backgroundR;
    u8 backgroundG;
    u8 backgroundB;
    u8 skyRepeatU;              /* the sky plane's texture: how often it repeats */
    u8 skyRepeatV;
    s8 skyScrollU;              /* how far it moves in a frame */
    s8 skyScrollV;
    s32 skyTextureId;           /* for a skyDome of -1 */
    Texture *skyTexture;        /* set when the level is loaded */
    s16 skyU;                   /* where it is now */
    s16 skyV;
    s32 lightCycleId;           /* its number as an asset (assetOwn), -1: none */
    struct LightCycle *lightCycle; /* set when the level is loaded; NULL: none */
    s16 infoNumber;
    u8 lvl_B2;
    u8 voiceLimit;              /* the most voices the console gave its music; not used: there is no limit */
    u8 voidR;                   /* the colour of the walls that hide the level's edges */
    u8 voidG;
    u8 voidB;
    u8 hasVoid;
    u8 bossIndex[2];
    s16 secondObjectMapId;
    u8 hudOff;
    s8 smoothEdges;             /* sets bit 0 of the batches' flags, as race types 6 and 7 do */
    u8 skyTopR;                 /* the sky of two colours, for many players */
    u8 skyTopG;
    u8 skyTopB;
    u8 skyBottomR;
    u8 skyBottomG;
    u8 skyBottomB;
    u8 bonus;                   /* 0, or a track of the DS cartridge, from 1: it has no world, and is not in the
                                   cartridge's save. These come after all others */
    u16 firstRace[3];           /* such a track's records of a new game, by vehicle */
    u16 firstLap[3];
    s16 waveCell;               /* 0, or the side of a cell of the moving water's grid (wavegrid.c) */
    s16 waveCellZ;              /* its other side */
    s16 waveX;                  /* and a corner of one */
    s16 waveZ;
    s16 waveWhole;              /* 1: a cell with water has it on all of its tiles */
    s8 fogByTable;              /* 1: how much fog there is goes by fogTable and not by near and far */
    f32 skyScale;               /* 0, or for a sky of the DS cartridge how large it is (skyDrawObject) */
    FogTable fogTable;
    s16 hasPits;                /* 1: a shape of the DS cartridge, where one can fall off the road */
} LevelHeader;

/* How well the computer drives a level: the pack's PACK_AI n. The pairs are the chances for the
 * last and for the first of the computer's racers; each is followed by what is added to it as the
 * race goes on, so the level's is a copy of its own (packCopy) */
typedef struct AiTuning {
    f32 speedLast;
    f32 speedFirst;
    s8 trick[2];
    s8 trickStep[2];
    s8 balloon[2];
    s8 balloonStep[2];
    s8 weapon[2];
    s8 weaponStep[2];
    s8 other[2];
    s8 otherStep[2];
} AiTuning;

/* The levels' names: the pack's PACK_LEVEL_NAMES 0 */
typedef struct LevelNames {
    s32 count;
    const char *names[][4];     /* [count]: by the language as menuLanguage gives it */
} LevelNames;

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

/* A texture of the level */
typedef struct LevelTexture {
    Texture *texture;           /* NULL in the pack */
    s32 number;                 /* of the texture, as textureLoad wants it */
    u16 width;
    u16 height;
    u8 format;
    s8 surface;                 /* what one drives on: 11 and 14 are water */
} LevelTexture;

#define SURFACE_WATER 11
#define SURFACE_WATER_BLOCK 14
#define SURFACE_15 15
/* the ground of the DS tracks: there grass and sand throw dust but slow no car. Such a kind drives as
 * the road does and looks like the kind it is named after */
#define BONUS_LEVELS 8                  /* the most there may be: the room of their saved times */
#define SURFACE_GRASS_ROAD 19
#define SURFACE_SAND_ROAD 20
#define SURFACE_DRIVES(surface) ((surface) == SURFACE_GRASS_ROAD || (surface) == SURFACE_SAND_ROAD ? 0 : (surface))
#define SURFACE_LOOKS(surface) ((surface) == SURFACE_GRASS_ROAD ? 1 : (surface) == SURFACE_SAND_ROAD ? 2 : (surface))

#define BATCH_NO_TEXTURE 0xFF

/* flags of a batch */
#define BATCH_BIT_4        0x00000010
#define BATCH_HIDDEN       0x00000100
#define BATCH_NOT_SOLID    0x00000300
#define BATCH_BIT_11       0x00000800
#define BATCH_CLIFF        0x00800000   /* a wall though it leans: pushes level (tracks/collision.c) */
#define BATCH_MOVING_WATER 0x01000000   /* with BATCH_WATER: it has waves (tracks/waveblocks.c) */
#define BATCH_WATER        0x00002000
#define BATCH_ANIMATED     0x00010000
#define BATCH_LIGHT_CYCLE  0x00040000
#define BATCH_BIT_27       0x08000000   /* one of its vertices had the colour 1 1 1 */
#define BATCH_COLOUR_SHIFT 28           /* three bits: which of the colour cycles, 1 to 7 */

/* Triangles with one texture. The next batch's starts are this one's ends. */
typedef struct TriangleBatch {
    u8 textureIndex;            /* into LevelModel.textures or ObjectModel.textures */
    s8 bodyVertexCount;
    s16 vertexStart;
    s16 triangleStart;
    union {
        u8 frameFraction;       /* the animation's position below frame */
        u8 group;               /* in an object's model: GROUP_ of model.h */
    };
    u8 frame;
    u32 flags;
} TriangleBatch;

/* A triangle's planes: numbers into LevelBlock.planes, its own first; bit 15 turns one over */
typedef struct CollisionFacet {
    u16 plane;                  /* 0x00 */
    u16 edges[3];               /* 0x02 */
} CollisionFacet;

typedef struct Plane {
    f32 a, b, c, d;             /* a x + b y + c z + d = 0 */
} Plane;

/* One block of the level. What is worked out when the level is loaded is not in the pack */
typedef struct LevelBlock {
    Vertex *vertices;
    Triangle *triangles;
    TriangleBatch *batches;     /* one more than there are */
    CollisionFacet *facets;     /* for each triangle */
    s16 *cells;                 /* worked out: for each triangle: which eighths of the block it
                                   touches, in x the low 8 bits, in z the high */
    Plane *planes;              /* worked out */
    s16 *waterBatches;          /* worked out: the numbers of the batches of water */
    Vertex *normalVertices;     /* always NULL: no level has them (blockLight) */
    s16 vertexCount;
    s16 triangleCount;
    s16 batchCount;
    s16 waterBatchCount;        /* worked out */
    s16 waterHeight;            /* worked out; -10000: no water */
    s16 visibleOffset;          /* into LevelModel.visible: what is seen from here */
    s8 hasWaves;                /* 1 when any but 0 */
    u8 opaqueBatchCount;        /* the batches before it are drawn first */
    s32 flags;                  /* bit 1: draws the void behind its box */
} LevelBlock;

/* The tree that sorts the blocks: each node cuts the level at a value of x, y or z */
typedef struct BlockTreeNode {
    s16 below;                  /* 0x00  the node for less than value, -1: none */
    s16 above;                  /* 0x02 */
    u8 axis;                    /* 0x04  0: x, 1: y, else z */
    u8 split;                   /* 0x05  the first block of the upper half */
    s16 value;                  /* 0x06 */
} BlockTreeNode;

/* The pack's PACK_LEVEL_MODEL n; play has a copy of its own, for it writes to most of it */
typedef struct LevelModel {
    LevelTexture *textures;
    LevelBlock *blocks;
    BoundingBox *bounds;        /* one for each block */
    u8 *visible;                /* a bit for each block, (blockCount + 7) / 8 bytes from each place */
    BlockTreeNode *tree;        /* blockCount - 1 nodes */
    Sprite *minimap;            /* NULL until hudLoadMap */
    s32 minimapId;              /* its sprite's number */
    s16 textureCount;
    s16 blockCount;
    s16 animatedTextureCount;
    u16 minimapAngle;           /* the map's angle in degrees */
    f32 minimapScaleX;
    f32 minimapScaleZ;
    s16 minimapOriginX;         /* the map's origin; minimapX and Y are the mirrored one */
    s16 minimapOriginY;
    s16 minimapX;
    s16 minimapY;
    s32 minimapColour;
    s16 xMin;
    s16 xMax;
    s16 yMin;
    s16 yMax;
    s16 zMin;
    s16 zMax;
    s32 ownWater;               /* 1: a shape of the DS cartridge, with water only where its triangles are
                                   (waterOver in tracks/heights.c) */
} LevelModel;

#define BLOCK_HEIGHTS 20                /* the room blockHeightsAt wants in the list it is given */

/* One height of the ground or of water over a place: 20 bytes */
typedef struct SurfaceHeight {
    f32 y;                      /* 0x00 */
    f32 normalX;                /* 0x04 */
    f32 normalY;                /* 0x08 */
    f32 normalZ;                /* 0x0C */
    s8 surface;                 /* 0x10 */
} SurfaceHeight;

/* A triangle the collision code found near a way (hitListGather) */
typedef struct Hit {
    const CollisionFacet *facet;
    const Plane *planes;        /* its block's */
    s8 surface;
    s8 cliff;                   /* it pushes level and nothing stands on it */
} Hit;

#define MAX_HITS 8192           /* no level has more triangles */
extern Hit gHits[MAX_HITS];     /* tracks/collision.c; in place of gHitList and gHitSurfaces: nothing to allocate */
extern s32 gHitCount;

/* the shadows' and the water effects' pieces, two sets for each, used in turn (tracks/shadows.c) */
#define SHADOW_BUFFERS 4
extern Triangle *gShadowTriangleBuffers[SHADOW_BUFFERS];
extern Vertex *gShadowVertexBuffers[SHADOW_BUFFERS];
extern struct ShadowBatch *gShadowBatchBuffers[SHADOW_BUFFERS];

extern LevelModel *gLevelModel;         /* 0x800DC918 */
extern LevelHeader *gTrackHeader;       /* 0x800DC91C */

#endif
