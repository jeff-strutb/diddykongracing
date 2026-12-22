/* model.h: an object model as it lies in memory: its batches of triangles, the planes worked out for
 * collision, and its animations. ObjectModel itself is in game.h.
 */
#ifndef MODEL_H
#define MODEL_H

#include "game.h"

/* An entry of ObjectModel.textures: 8 bytes */
typedef struct ModelSkin {
    Texture *texture;           /* 0x00  its number until loaded */
    s32 skin_4;                 /* 0x04 */
} ModelSkin;

#define MODEL_NO_TEXTURE 255

/* ModelBatch.group: vertices at one place share a normal inside a group */
#define GROUP_NOT_LIT 255
#define GROUP_NOT_SHARED 254            /* each vertex has a normal of its own */

/* ModelBatch.flags */
#define MODEL_BATCH_NOT_SOLID 0x0200
#define MODEL_BATCH_MIRROR 0x8000       /* mirrors its surroundings and needs normals for it */

/* Triangles with one texture: 12 bytes. One more than there are: a batch ends where the next starts */
typedef struct ModelBatch {
    u8 textureIndex;            /* 0x00 */
    s8 mbt_1;                   /* 0x01 */
    s16 vertexStart;            /* 0x02 */
    s16 triangleStart;          /* 0x04 */
    u8 group;                   /* 0x06 */
    u8 mbt_7;                   /* 0x07 */
    s32 flags;                  /* 0x08 */
} ModelBatch;

/* A solid triangle's planes (ObjectModel.facets), numbers into ObjectModel.planes. Until the planes
 * over the edges are made, edges holds the triangles on the other side of each. */
typedef struct ModelFacet {
    u16 plane;                  /* 0x00 */
    u16 edges[3];               /* 0x02 */
} ModelFacet;

/* One of ObjectModel.animations */
typedef struct ModelMotion {
    u8 *data;                   /* 0x00  the memory starts 4 bytes before it, with the frames */
    s32 frames;                 /* 0x04 */
} ModelMotion;

/* what modelNew is asked for */
#define MODEL_WANT_LIGHT 1              /* vertices of its own if the model has normals */
#define MODEL_WANT_ANIMATION 8          /* and two sets of them if it is animated */

/* ModelInstance.animUpdateTimer as modelNewInstance leaves it: what vertices it has */
#define VERTICES_SHARED 0
#define VERTICES_LIT 1
#define VERTICES_ANIMATED 2

#endif
