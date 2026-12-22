/* game.h: the structures more than one source uses. Offsets are the ROM's, read from the code
 * that uses each field; a field no code has explained yet is a pad or named by its offset.
 */
#ifndef GAME_H
#define GAME_H

#include "ultra.h"
#include "gbi.h"

typedef f32 MtxF[4][4];
typedef struct { f32 x, y, z; } Vec3f;
typedef struct { s16 x, y, z; } Vec3s;

/* Where a thing is and which way it faces. Angles: 0x10000 is a full turn. */
typedef struct {
    s16 yaw;                    /* 0x00 */
    s16 pitch;                  /* 0x02 */
    s16 roll;                   /* 0x04 */
    s16 flags;                  /* 0x06 */
    f32 scale;                  /* 0x08 */
    f32 x;                      /* 0x0C */
    f32 y;                      /* 0x10 */
    f32 z;                      /* 0x14 */
} Transform;

/* A camera: 0x44 bytes, four for the players and four for cutscenes */
typedef struct {
    Transform trans;            /* 0x00 */
    f32 unread;                 /* 0x18  cleared, never read */
    f32 distance;                  /* 0x1C */
    f32 height;                 /* 0x20  above what it follows */
    f32 glideX;                 /* 0x24  what is left of the way after a change of mode */
    f32 glideY;                 /* 0x28 */
    f32 glideZ;                  /* 0x2C */
    f32 shake;                  /* 0x30 */
    s16 cell;                   /* 0x34  the level block it is in */
    s16 mode;                   /* 0x36 */
    s16 pitch;                  /* 0x38 */
    s8 shakeTime;                   /* 0x3A */
    u8 zoom;                    /* 0x3B */
    u8 unreadA;                 /* 0x3C  set to 255 with the three after it, never read */
    u8 unreadB;                 /* 0x3D  as unreadA */
    u8 unreadC;                 /* 0x3E  as unreadA */
    u8 unreadD;                 /* 0x3F  as unreadA */
    f32 cam_40;                  /* 0x40 */
} Camera;

/* A model vertex as the game's microcode reads it: 10 bytes */
typedef struct {
    s16 x, y, z;
    u8 r, g, b, a;
} Vertex;

/* A textured triangle: 16 bytes */
typedef struct {
    union {
        struct { u8 flags, vi0, vi1, vi2; } s;
        u8 v[4];
        u32 word;
    } vi;
    s16 u0, v0;
    s16 u1, v1;
    s16 u2, v2;
} Triangle;

/* A texture as loaded: 0x20 bytes, the texels after it */
typedef struct Texture {
    u8 width;                   /* 0x00 */
    u8 height;                  /* 0x01 */
    u8 format;                  /* 0x02  format in the low 4 bits */
    s8 spriteX;                 /* 0x03 */
    s8 spriteY;                 /* 0x04 */
    u8 refCount;                /* 0x05 */
    s16 flags;                  /* 0x06 */
    s16 tlutOffset;             /* 0x08 */
    s16 cmdCount;               /* 0x0A */
    Gfx *cmd;                   /* 0x0C  display list that loads it */
    u8 widthHi;                 /* 0x10 */
    u8 heightHi;                /* 0x11 */
    u16 frames;                 /* 0x12  number of frames << 8 */
    u16 frameStep;              /* 0x14 */
    s16 textureSize;            /* 0x16  bytes from one frame to the next */
    u8 tex_18[5];                /* 0x18 */
    u8 isCompressed;            /* 0x1D */
    u8 tex_1E[2];                /* 0x1E */
} Texture;

/* A sprite as loaded */
typedef struct Sprite {
    s16 frameCount;             /* 0x00 */
    s16 textureCount;           /* 0x02 */
    s16 refCount;               /* 0x04 */
    s16 drawFlags;                   /* 0x06 */
    Texture **textures;         /* 0x08 */
    union {
        Gfx *lists[1];
        u8 frameTexture[1];
    } u;                        /* 0x0C */
} Sprite;

typedef struct {
    s16 x1, y1, z1, x2, y2, z2;
} BoundingBox;

struct Object;

/* A level's object as its map file places it; each kind has its own fields after these */
typedef struct ObjectEntry {
    u8 objectId;                /* 0x00 */
    u8 size;                    /* 0x01  bytes in the low 6 bits, the id's ninth bit on top */
    s16 x;                      /* 0x02 */
    s16 y;                      /* 0x04 */
    s16 z;                      /* 0x06 */
} ObjectEntry;

/* An object kind's header, from the ROM */
typedef struct ObjectHeader {
    s32 waterEffectFrameStep;                   /* 0x00 */
    f32 shadeAmbient;           /* 0x04 */
    f32 waterEffectScale;                   /* 0x08 */
    f32 scale;                  /* 0x0C */
    s32 *modelIds;              /* 0x10 */
    s32 *vehiclePartIds;        /* 0x14 */
    s8 *vehiclePartIndices;     /* 0x18 */
    s32 *particleEntries;       /* 0x1C */
    s8 *hdr_pad20;                  /* 0x20 */
    s32 *lightEntries;                 /* 0x24 */
    f32 ambientLight;                  /* 0x28 */
    f32 directLight;                  /* 0x2C */
    u16 flags;                  /* 0x30 */
    s16 shadowGroup;            /* 0x32 */
    s16 shadowTextureId;                  /* 0x34 */
    s16 waterEffectGroup;       /* 0x36 */
    s16 waterTextureId;                  /* 0x38 */
    u8 ownLightR;                   /* 0x3A */
    u8 ownLightG;                   /* 0x3B */
    u8 ownLightB;                   /* 0x3C */
    u8 neverLit;                   /* 0x3D */
    s16 directPitch;                  /* 0x3E */
    s16 directYaw;                  /* 0x40 */
    s16 shadowLowest;                  /* 0x42 */
    s16 shadowHighest;                  /* 0x44 */
    s16 waterEffectLowest;                  /* 0x46 */
    s16 waterEffectHighest;     /* 0x48 */
    s16 shadowFadeEnd;                  /* 0x4A */
    s16 shadowFadeStart;                  /* 0x4C */
    s16 hideDistance;                  /* 0x4E */
    s16 radius;                  /* 0x50 */
    s8 spawnCount;                   /* 0x52 */
    s8 modelType;               /* 0x53  0: 3D model, 1: sprite billboard, 4: other */
    s8 behaviorId;              /* 0x54 */
    s8 numberOfModelIds;        /* 0x55 */
    s8 attachPointCount;        /* 0x56 */
    s8 particleCount;           /* 0x57 */
    s8 heldAttachPoint;                   /* 0x58 */
    s8 hdr_59;                   /* 0x59 */
    s8 lightSourceCount;        /* 0x5A */
    u8 stepListCount;                   /* 0x5B */
    u8 stepLists;                   /* 0x5C */
    u8 wheelPoints;                   /* 0x5D */
    u8 hdr_5E;                   /* 0x5E */
    u8 hdr_5F;                   /* 0x5F */
    char internalName[16];      /* 0x60 */
    u8 hdr_70;                   /* 0x70 */
    u8 litFromSides;                   /* 0x71 */
    u8 scrollTexture;                   /* 0x72 */
    u8 scrollModel;                   /* 0x73 */
    s8 scrollStepU;                   /* 0x74 */
    s8 scrollStepV;                   /* 0x75 */
    s8 hdr_76[2];                /* 0x76 */
} ObjectHeader;

/* What an object last touched */
typedef struct ObjectInteraction {
    struct Object *obj;         /* 0x00 */
    f32 x;                      /* 0x04 */
    f32 y;                      /* 0x08 */
    f32 z;                      /* 0x0C */
    s8 hitboxRadius;            /* 0x10 */
    u8 type;                    /* 0x11 */
    u8 weight;                   /* 0x12 */
    u8 distance;                /* 0x13 */
    s16 flags;                  /* 0x14 */
    s8 cylinderBottom;                   /* 0x16 */
    s8 cylinderTop;                   /* 0x17 */
} ObjectInteraction;

/* How an object's model is lit */
typedef struct ObjectShading {
    f32 ambient;                /* 0x00 */
    u8 r, g, b, a;              /* 0x04 */
    s16 lightX, lightY, lightZ; /* 0x08 */
    u8 secondR;                 /* 0x0E */
    u8 secondG;                 /* 0x0F */
    u8 secondB;                   /* 0x10 */
    s8 brightness;              /* 0x11 */
    s16 shadowX, shadowY, shadowZ; /* 0x12 */
    u8 primaryR;                /* 0x18 */
    u8 primaryG;                /* 0x19 */
    u8 primaryB;                /* 0x1A */
    u8 shade_1B;                /* 0x1B */
    s16 directX;                  /* 0x1C */
    s16 directY;                  /* 0x1E */
    s16 directZ;                  /* 0x20 */
    s16 directRoll;                  /* 0x22 */
    s16 directPitch;               /* 0x24 */
    s16 directYaw;               /* 0x26 */
    f32 ambientLight;                  /* 0x28 */
    f32 directLight;                  /* 0x2C */
} ObjectShading;

typedef struct ShadowData {
    f32 scale;                  /* 0x00 */
    Texture *texture;           /* 0x04 */
    s16 meshStart;              /* 0x08 */
    s16 meshEnd;                /* 0x0A */
    s16 frame;                   /* 0x0C */
    s16 frameStep;                   /* 0x0E */
} ShadowData;

typedef struct {
    s32 count;                  /* 0x00 */
    struct Object *objects[10]; /* 0x04 */
    s8 *partIndices;            /* 0x2C  for each: which of the model's attachment vertices */
} AttachPoints;

/* An object model as loaded */
typedef struct ObjectModel {
    Texture **textures;         /* 0x00 */
    Vertex *vertices;           /* 0x04 */
    Triangle *triangles;        /* 0x08 */
    void *facets;                 /* 0x0C */
    void *planes;                /* 0x10 */
    s16 *attachPoints;                 /* 0x14 */
    s16 attachPointCount;                  /* 0x18 */
    s16 mdl_1A;                  /* 0x1A */
    s16 *balls;                 /* 0x1C */
    s16 ballsLength;                  /* 0x20 */
    s16 numberOfTextures;       /* 0x22 */
    s16 numberOfVertices;       /* 0x24 */
    s16 numberOfTriangles;      /* 0x26 */
    s16 numberOfBatches;        /* 0x28 */
    s16 mdl_2A;                  /* 0x2A */
    s32 mdl_2C;                  /* 0x2C */
    s16 refCount;               /* 0x30 */
    s16 numberOfFacets;                  /* 0x32 */
    s32 mdl_34;                  /* 0x34 */
    void *batches;              /* 0x38 */
    f32 radius;                  /* 0x3C */
    void *normals;              /* 0x40 */
    void *animations;           /* 0x44 */
    s16 numberOfAnimations;     /* 0x48 */
    s16 animatedVertexCount;    /* 0x4A */
    s32 *movingPlaces;                 /* 0x4C */
    s16 animatedBatches;                  /* 0x50 */
    s16 animationTicks;                  /* 0x52 */
} ObjectModel;

/* One object's use of a model: its own vertices when it moves or is lit */
typedef struct ModelInstance {
    ObjectModel *model;         /* 0x00 */
    Vertex *vertices[3];        /* 0x04 */
    s16 animationId;            /* 0x10 */
    s16 animationFrame;         /* 0x12 */
    s16 lastAnimFrame;                  /* 0x14 */
    s16 headX;                  /* 0x16  the point the head turns about */
    s16 headY;                  /* 0x18 */
    s16 headZ;                  /* 0x1A */
    s16 headTilt;               /* 0x1C */
    s8 animUpdateTimer;         /* 0x1E */
    s8 vertexBuffer;            /* 0x1F */
    s8 modelType;               /* 0x20 */
    s8 inst_21[3];                /* 0x21 */
} ModelInstance;

struct Racer;

/* Anything placed in the world: 0x80 bytes, its attachments allocated after it */
typedef struct Object {
    Transform trans;            /* 0x00 */
    s16 animFrame;              /* 0x18 */
    s16 emittersOn;                  /* 0x1A */
    f32 velX;                   /* 0x1C */
    f32 velY;                   /* 0x20 */
    f32 velZ;                   /* 0x24 */
    f32 obj_28;                  /* 0x28 */
    s16 kind;                  /* 0x2C  some kinds keep a float here: cast there */
    s16 cell;                   /* 0x2E  the level block it is in */
    f32 cameraDistance;         /* 0x30 */
    f32 radius;                  /* 0x34 */
    u8 cutMark;                   /* 0x38 */
    u8 opacity;                 /* 0x39 */
    s8 modelIndex;              /* 0x3A */
    s8 animationId;             /* 0x3B */
    ObjectEntry *entry;         /* 0x3C */
    ObjectHeader *header;       /* 0x40 */
    Vertex *vertices;              /* 0x44  its vertices this frame */
    s16 behaviorId;             /* 0x48 */
    s16 objectId;               /* 0x4A */
    ObjectInteraction *interaction; /* 0x4C */
    ShadowData *shadow;         /* 0x50 */
    ObjectShading *shading;     /* 0x54 */
    ShadowData *waterEffect;    /* 0x58 */
    void *collision;            /* 0x5C */
    AttachPoints *attach;       /* 0x60 */
    union {
        struct Racer *racer;
        struct Object *obj;
        void *any;
        f32 f;
        s32 i;
    } data;                     /* 0x64  what the kind keeps for itself */
    ModelInstance **models;     /* 0x68 */
    void *particleEmitters;     /* 0x6C */
    void **lights;              /* 0x70 */
    u32 particleFlags;          /* 0x74 */
    union {
        s32 i;
        f32 f;
        void *p;
        s16 h[2];
        s8 b[4];
    } prop0;                    /* 0x78 */
    union {
        s32 i;
        f32 f;
        void *p;
        s16 h[2];
        s8 b[4];
    } prop1;                    /* 0x7C */
} Object;

#include "racer.h"

#endif
