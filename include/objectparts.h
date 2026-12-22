/* objectparts.h: what the object code (src/objects) keeps beside an object: the entries the
 * program makes itself, the pictures put over a racer, and the state of the drawing.
 */
#ifndef OBJECTPARTS_H
#define OBJECTPARTS_H

#include "game.h"
#include "gamestate.h"
#include "level.h"

#define COLOUR_OBJECTS 0x0000FFFF       /* who asked for the memory */
#define COLOUR_ENTRY 0xFFFF00FF

/* flags for objectSpawn */
#define SPAWN_LISTED 0x01               /* put it in the list of objects */
#define SPAWN_KIND 0x02                 /* the entry's number is the kind itself */
#define SPAWN_NO_MODEL_0 0x04
#define SPAWN_NO_MODEL_1 0x08
#define SPAWN_ONE_MODEL 0x10

/* Object.trans.flags */
#define OBJECT_FLAG_1 0x0002
#define OBJECT_FLAG_80 0x0080
#define OBJECT_HIDDEN 0x4000
#define OBJECT_IS_PARTICLE 0x8000       /* not an Object at all: a particle with the same start */

/* Object.behaviorId */
#define KIND_RACER 1

/* ObjectHeader.modelType */
#define MODEL_3D 0
#define MODEL_SPRITE 1
#define MODEL_TEXTURE 4

#define NO_PLAYER 4                     /* RacerEntry.playerIndex for the computer's racers */
#define TENTH_FRAME 0x900               /* a texture past it has the ten digits, not the tens */

/* The fields the ROM reads as signed bytes where the headers have them unsigned */
#define SIGNED(field) (*(s8 *) &(field))

/* The entry a racer is made from: 16 bytes */
typedef struct RacerEntry {
    ObjectEntry common;         /* 0x00 */
    s16 roll;                 /* 0x08 */
    s16 pitch;                 /* 0x0A */
    s16 angle;                  /* 0x0C */
    s16 playerIndex;            /* 0x0E  NO_PLAYER for the computer */
} RacerEntry;

/* The place in a map where a racer starts */
typedef struct StartEntry {
    ObjectEntry common;         /* 0x00 */
    s8 sent_8[3];               /* 0x08 */
    s8 vehicle;                 /* 0x0B  -1: the player's own */
} StartEntry;

typedef struct EffectEntry {
    ObjectEntry common;         /* 0x00 */
    u8 index;                   /* 0x08 */
    u8 eent_9[7];               /* 0x09 */
} EffectEntry;

/* A flame at one of a vehicle's exhausts, moving between two sizes */
typedef struct BoostShape {
    f32 x, y, z;                /* 0x00 */
    f32 spriteScale;            /* 0x0C */
    f32 spriteWave;             /* 0x10 */
    f32 radius;                 /* 0x14 */
    f32 radiusWave;             /* 0x18 */
    f32 length;                 /* 0x1C */
    f32 lengthWave;             /* 0x20 */
} BoostShape;

/* A racer's boost: asset 20 has ten, 0x80 bytes each. A vehicle's shape and a racer's state and
 * pictures are read from the same table */
typedef struct BoostEffect {
    BoostShape shapes[3];       /* 0x00  by the vehicle */
    s16 spriteId;               /* 0x6C */
    s16 textureId;              /* 0x6E */
    u8 state;                   /* 0x70  0: off or starting, 1: shrinking from full, 2: burning */
    u8 bst_71;                  /* 0x71 */
    u8 phase;                   /* 0x72 */
    s8 hold;                    /* 0x73  ticks it burns on */
    f32 size;                   /* 0x74 */
    Sprite *sprite;             /* 0x78 */
    Texture *texture;           /* 0x7C */
} BoostEffect;

/* Where a sprite is drawn: a transform with the frame, and how far it is moved to the camera */
typedef struct SpritePlace {
    Transform trans;            /* 0x00 */
    s16 frame;                  /* 0x18 */
    s16 nearer;                 /* 0x1A */
} SpritePlace;

/* An object model's texture: 8 bytes */
typedef struct ModelTexture {
    Texture *texture;           /* 0x00 */
    s32 mtx_4;                  /* 0x04 */
} ModelTexture;

/* A little mesh a kind moves by itself, with two sets of vertices used in turn */
typedef struct SixPointMesh {
    Triangle triangles[8];      /* 0x00 */
    Vertex vertices[12];        /* 0x80  six and six */
    Texture *texture;           /* 0xF8 */
    u8 buffer;                  /* 0xFC  which vertices are drawn */
    u8 ownerGone;               /* 0xFD */
    s16 smp_FE;                 /* 0xFE */
    struct Object *owner;       /* 0x100 */
} SixPointMesh;

/* The commands of the game's microcode that select a matrix of three */
#define gSelectMatrix(pkt, slot) gMoveWd(pkt, G_MW_MVPMATRIX, 0, (slot) << 6)
/* n commands of a display list read by DMA; dl is a physical address */
#define gSPShortDisplayList(pkt, dl, n) gDma1p(pkt, G_DMADL, dl, (n) * 8, n)
/* vertices that go behind those already loaded */
#define gSPMoreVertices(pkt, v, n) \
    gDma1p(pkt, G_DMAVTX, v, ((((n) << 3) + (n)) << 1) + 8, (((n) - 1) << 3) | ((u32) (v) & 6) | 1)
#define gSPBranchList(pkt, dl) gDma1p(pkt, G_DL, dl, 0, G_DL_NOPUSH)
#define gSPEndDisplayList(pkt) gImmp1(pkt, 0xB8, 0)
#define gSPNoOp(pkt) gImmp1(pkt, 0, 0)

#endif
