/* model.h: a model file and a model made from it. */
#ifndef DS_MODEL_H
#define DS_MODEL_H
#include "ds.h"
#include "nitro.h"
#include "texture.h"

/* Offsets are from the start of the structure they stand in. */
typedef struct ModelFile {
    u16 flags;                      /* 0: bit 0 the joints' matrices need no scale */
    u16 joints;                     /* 2: 0 a model that does not move */
    u16 parts;                      /* 4 */
    u16 nodes;                      /* 6: groups of parts that can be hidden */
    u16 textures;                   /* 8 */
    u8 padA[0x2];
    u16 flips;                      /* C: textures that move */
    u8 padE[0xE];
    s32 partsAt;                    /* 1C */
    s32 textureSetAt;               /* 20 */
    s32 textureNamesAt;             /* 24 */
    s32 pointsAt;                   /* 28 */
    s32 flipsAt;                    /* 2C */
} ModelFile;

typedef struct ModelPart {
    u16 vertices, faces;            /* 0, 2 */
    s32 verticesAt, facesAt;        /* 4, 8 */
    u16 node;                       /* C: 0xFFFF always shown */
    u16 flags;                      /* E */
} ModelPart;                        /* 0x10 */
#define PART_CLEAR 0x2              /* no polygon number of its own, fogged */
#define PART_LAST 0x4               /* not drawn, nor any part after it */
#define PART_NO_FOG 0x20
#define PART_OTHER_LIGHT 0x40

typedef struct { s16 x, y, z; } ModelVertex;                    /* of a model without joints */
typedef struct { s16 x, y, z; u16 joint; } ModelJointVertex;
typedef struct ModelFace {
    s16 texture;                    /* 0: -1 none */
    u16 vertex[3];                  /* 2 */
    u16 colour[3];                  /* 8 */
    struct { s16 s, t; } at[3];     /* E: 4096 is the whole texture */
} ModelFace;                        /* 0x1A */

typedef struct { u32 name; Texture *texture; } ModelTexture;

typedef struct Model {
    ModelFile *file;                /* 0 */
    s16 alpha;                      /* 4 */
    s16 brightness;                 /* 6 */
    s16 red, green, blue;           /* 8, A, C */
    u16 light;                      /* E: made of the four above */
    s32 listBytes;                  /* 10: the longest display list it can give */
    u32 *shown;                     /* 14: a bit for each node */
    ModelTexture *textures;         /* 18: 0 is no texture */
    Mtx43 *joints;                  /* 1C: only while it is posed */
    TexFlip *flips;                 /* 20 */
} Model;                            /* 0x24 */

extern "C" {
void modelDestroy(Model *self);
u32 modelPartIsShown(Model *self, s32 node);
ModelPart *modelFileParts(ModelFile *self);
ModelFace *modelPartFaces(ModelPart *self);
ModelJointVertex *modelPartJointVertices(ModelPart *self);
ModelVertex *modelPartVertices(ModelPart *self);
TextureSet *modelFileTextureSet(ModelFile *self);
u32 *modelFileTextureNames(ModelFile *self);
s16 *modelFilePoint(ModelFile *self, s32 index);
void modelFileFlip(ModelFile *self, s32 index, TextureSet **set, u32 *name);
}
#endif
