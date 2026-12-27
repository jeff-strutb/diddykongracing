/* game.h: the structures more than one source uses. Offsets are the ROM's, read from the code
 * that uses each field; a field no code has explained yet is a pad or named by its offset.
 */
#ifndef GAME_H
#define GAME_H

#include "types.h"
#include "gbi.h"
#include "files.h"
#include "machine.h"
#include "tick.h"

typedef struct Vec3f { f32 x, y, z; } Vec3f;
typedef struct Vec3s { s16 x, y, z; } Vec3s;

/* Where a thing is and which way it faces. Angles: 0x10000 is a full turn. */
typedef struct Transform {
    s16 yaw;                    /* 0x00 */
    s16 pitch;                  /* 0x02 */
    s16 roll;                   /* 0x04 */
    s16 flags;                  /* 0x06 */
    f32 scale;                  /* 0x08 */
    f32 x;                      /* 0x0C */
    f32 y;                      /* 0x10 */
    f32 z;                      /* 0x14 */
} Transform;

/* A camera, four for the players and four for cutscenes */
typedef struct Camera {
    Transform trans;            /* 0x00 */
    f32 cam_18;                  /* 0x18 */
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
    u8 cam_3C;                   /* 0x3C */
    u8 cam_3D;                   /* 0x3D */
    u8 cam_3E;                   /* 0x3E */
    u8 cam_3F;                   /* 0x3F */
    f32 cam_40;                  /* 0x40 */
    f32 clearX;                 /* how far a wall keeps it from its place, on the DS cartridge's tracks */
    f32 clearY;
    f32 clearZ;
} Camera;

/* A texture. One that moves is an array of its frames, each a Texture (textureFrame picks one).
 * In the pack it is as the converter made it; textureLoad makes the copy the game draws with */
typedef struct Texture {
    u16 width;
    u16 height;
    u8 format;                  /* format in the low 4 bits (TEX_...) */
    s8 spriteX;
    s8 spriteY;
    s16 flags;
    s32 refCount;
    s16 cmdCount;
    u16 frames;                 /* number of frames << 8 */
    u16 frameStep;
    const DkrImage *image;      /* its texels */
    Gfx *cmd;                   /* display list that binds it: cmdCount commands, no end */
} Texture;

/* A sprite as loaded */
typedef struct Sprite {
    s16 frameCount;
    s16 textureCount;
    s16 refCount;
    s16 drawFlags;
    Texture **textures;
    Gfx **lists;                /* for each frame the list that draws it */
} Sprite;

typedef struct BoundingBox {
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

/* An object kind's header: the pack's PACK_OBJECT_HEADER n; objectHeaderLoad gives a copy play may
 * write to */
typedef struct ObjectHeader {
    s32 waterEffectFrameStep;
    f32 shadeAmbient;
    f32 waterEffectScale;
    f32 scale;
    s32 *modelIds;
    s32 *vehiclePartIds;
    s8 *vehiclePartIndices;
    s32 *particleEntries;       /* two numbers for each emitter (objectInitEmitters) */
    struct ObjectLight *lightEntries;  /* light.h */
    f32 ambientLight;
    f32 directLight;
    u16 flags;
    s16 shadowGroup;
    s16 shadowTextureId;
    s16 waterEffectGroup;
    s16 waterTextureId;
    u8 ownLightR;
    u8 ownLightG;
    u8 ownLightB;
    u8 neverLit;
    s16 directPitch;
    s16 directYaw;
    s16 shadowLowest;
    s16 shadowHighest;
    s16 waterEffectLowest;
    s16 waterEffectHighest;
    s16 shadowFadeEnd;
    s16 shadowFadeStart;
    s16 hideDistance;
    s16 radius;
    s8 spawnCount;
    s8 modelType;               /* 0: 3D model, 1: sprite billboard, 4: other */
    s8 behaviorId;
    s8 numberOfModelIds;
    s8 attachPointCount;
    s8 particleCount;
    s8 heldAttachPoint;
    s8 hdr_59;
    s8 lightSourceCount;
    u8 stepListCount;
    union {
        u8 stepList[4];         /* assets: the frames that make a noise (objectStepNoise) */
        struct {                /*       of a racer: assets with its numbers */
            u8 stepLists;
            u8 wheelPoints;
            u8 hdr_5E;
            u8 hdr_5F;
        };
    };
    char internalName[16];
    u8 hdr_70;
    u8 litFromSides;
    u8 scrollTexture;
    u8 scrollModel;
    s8 scrollStepU;
    s8 scrollStepV;
    s8 hdr_76[2];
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

typedef struct AttachPoints {
    s32 count;                  /* 0x00 */
    struct Object *objects[10]; /* 0x04 */
    s8 *partIndices;            /* 0x2C  for each: which of the model's attachment vertices */
} AttachPoints;

/* An object model. The pack holds it whole but for what is worked out when it is loaded (modelNew
 * makes a copy of its own: play moves its texture coordinates and changes its batches). Its records
 * are in model.h */
typedef struct ObjectModel {
    struct ModelSkin *textures; /* the pointer first: textures[i].texture */
    Vertex *vertices;
    Triangle *triangles;
    struct CollisionFacet *facets;  /* of the solid triangles alone; NULL until modelMakePlanes */
    struct Plane *planes;       /* the same */
    s16 *attachPoints;          /* vertices other objects are held at */
    s16 *balls;                 /* pairs: a vertex, a radius in 64ths of 50 */
    struct TriangleBatch *batches;  /* one more than there are */
    Vec3s *normals;             /* of the vertices of the batches that are lit or mirror; NULL: none are */
    struct ModelMotion *animations; /* NULL: none */
    s16 *movingPlaces;          /* for each vertex: which of an animation's places it takes, -1: none */
    f32 radius;
    s16 attachPointCount;
    s16 ballsLength;            /* numbers, two for each ball */
    s16 numberOfTextures;
    s16 numberOfVertices;
    s16 numberOfTriangles;
    s16 numberOfBatches;
    s16 refCount;
    s16 numberOfFacets;
    s16 numberOfAnimations;
    s16 animatedVertexCount;    /* the places of an animation's frame */
    s16 animatedBatches;        /* those whose texture moves */
    s16 animationTicks;
} ObjectModel;

/* One object's use of a model: its own vertices when it moves or is lit (modelNewInstance puts them
 * behind it) */
typedef struct ModelInstance {
    ObjectModel *model;
    Vertex *vertices[2];        /* used in turn when it is animated */
    Vec3s *places;              /* the animation's places at animationFrame, animatedVertexCount of them */
    s16 animationId;
    s16 animationFrame;
    s16 lastAnimFrame;
    s16 headX;                  /* the point the head turns about */
    s16 headY;
    s16 headZ;
    s16 headTilt;
    s8 animUpdateTimer;
    s8 vertexBuffer;
    s8 modelType;
} ModelInstance;

struct Racer;

/* What a kind keeps in Object.prop0 and prop1: one of these. Setting i or h leaves half of a pointer
 * as it was: what is read as a pointer is cleared as one (prop0.obj = NULL) */
typedef union ObjectProp {
    s32 i;
    f32 f;
    s16 h[2];
    void *p;
    struct Object *obj;
    struct {
        u8 state;               /* 0: falls, 1: lies, 2: caught somebody, 3: bursts */
        u8 count;               /* a bubble's time around a racer; 1 for a slick on water */
        s16 size;
    } trap;                     /* prop1 of a weapon that lies on the track (kind 5) */
} ObjectProp;

/* What a kind with solid faces has: its matrices of this frame and the last */
typedef struct ObjectCollision {
    MtxF matrices[4];           /* 0 and 1: world to model, 2 and 3: model to world */
    struct Object *obj;         /* who touched it */
    u8 index;                   /* which of the two is this frame's */
} ObjectCollision;

/* Anything placed in the world. Its models' pointers and all it has besides (interaction, collision,
 * shading, shadow, what its kind keeps) lie behind it in one piece of memory: objectSpawn. A Particle
 * (particle.h) is kept in the same lists and has the same fields as far as behaviorId */
typedef struct Object {
    Transform trans;
    s16 animFrame;
    s16 emittersOn;
    u32 serial;                 /* no other thing of the run has it (objectNewSerial): for gxKey */
    f32 velX;
    f32 velY;
    f32 velZ;
    f32 obj_28;
    s16 kind;                   /* the number of its header */
    s16 cell;                   /* the level block it is in */
    f32 cameraDistance;
    f32 radius;
    u8 cutMark;
    u8 opacity;
    s8 modelIndex;
    s8 animationId;
    union {
        ObjectEntry *entry;
        struct Object *owner;   /* of a particle */
    };
    ObjectHeader *header;
    Vertex *vertices;           /* its vertices this frame */
    s16 behaviorId;
    s16 objectId;
    ObjectInteraction *interaction;
    ShadowData *shadow;
    ObjectShading *shading;
    ShadowData *waterEffect;
    ObjectCollision *collision;
    AttachPoints *attach;
    union {
        struct Racer *racer;
        struct Object *obj;     /* of a key (kind 49): the actor it made */
        void *any;
    } data;                     /* what the kind keeps for itself: kinds.h, actor.h */
    union {                     /* header->numberOfModelIds of them, by header->modelType */
        ModelInstance **models;
        Sprite **sprites;
        Texture **textures;
    };
    struct ParticleEmitter *particleEmitters;   /* header->particleCount of them */
    struct Light **lights;      /* header->lightSourceCount of them */
    u32 particleFlags;          /* a bit for each emitter that is to work */
    ObjectProp prop0;
    ObjectProp prop1;
} Object;

/* A change of the screen, as it is asked for (drawing/transition.c): 8 bytes */
typedef struct Transition {
    u8 type;                    /* the kind and two flags */
    u8 r, g, b;
    u16 duration;               /* in ticks */
    u16 hold;                   /* how long it stays when it has ended */
} Transition;

#include "racer.h"
#include "functions.h"

#endif
