/* model.h: an object model as it lies in memory: its textures, its batches of triangles, the planes
 * worked out for collision, and its animations. ObjectModel and ModelInstance are in game.h, the
 * batches, facets and planes are the level's own (level.h).
 *
 * The pack's PACK_OBJECT_MODEL n is an ObjectModel. The animations' data is shared: a copy of the
 * record points at the same.
 */
#ifndef MODEL_H
#define MODEL_H

#include "game.h"
#include "level.h"

/* An entry of ObjectModel.textures */
typedef struct ModelSkin {
    Texture *texture;           /* NULL in the pack */
    s32 number;                 /* of the texture, as textureLoad wants it */
    u16 width;
    u16 height;
    u8 format;
    s8 surface;
} ModelSkin;

#define MODEL_NO_TEXTURE 255

/* ModelBatch.group: vertices at one place share a normal inside a group */
#define GROUP_NOT_LIT 255
#define GROUP_NOT_SHARED 254            /* each vertex has a normal of its own */

/* ModelBatch.flags */
#define MODEL_BATCH_NOT_SOLID 0x0200
#define MODEL_BATCH_MIRROR 0x8000       /* mirrors its surroundings and needs normals for it */
#define MODEL_BATCH_COLOURED 0x00100000 /* lit, and its vertices have colours of their own beneath the light */
/* of a vehicle: drawn or not as the player has the karts (gxKarts). No model of the N64 cartridge has these bits */
#define MODEL_BATCH_RESTORED 0x00200000 /* the DS cartridge's bodywork */
#define MODEL_BATCH_ORIGINAL 0x00080000 /* what that cartridge's vehicles have in its place without it */

/* Triangles with one texture. One more than there are: a batch ends where the next starts */
typedef struct TriangleBatch ModelBatch;

/* A solid triangle's planes (ObjectModel.facets), numbers into ObjectModel.planes. Until the planes
 * over the edges are made, edges holds the triangles on the other side of each. */
typedef struct CollisionFacet ModelFacet;

/* A frame of an animation, beside its places: what the character's head does in it */
typedef struct MotionHead {
    s16 x, y, z;                /* the point it turns about */
    s16 unused[2];              /* always 0 */
    s16 tilt;
} MotionHead;

/* the way of one place from a frame to the next */
typedef struct MotionStep {
    s16 x, y, z;
} MotionStep;

/* An animation: the places of its first frame, as ways from the model's own vertices, then for each
 * further frame the ways from the frame before */
typedef struct MotionData {
    const MotionHead *heads;    /* one for each frame */
    const Vec3s *first;         /* animatedVertexCount */
    const MotionStep *steps;    /* (frames - 1) times animatedVertexCount */
    s32 finer;                  /* frames where the cartridge's animations have one: 1 for those */
    s32 loops;                  /* 0: played there and back; else it goes round, once in so many times that */
} MotionData;

/* One of ObjectModel.animations. The pointer first: racepath.h has it so too */
typedef struct ModelMotion {
    const MotionData *data;
    s32 frames;
} ModelMotion;

/* what modelNew is asked for */
#define MODEL_WANT_LIGHT 1              /* vertices of its own if the model has normals */
#define MODEL_WANT_ANIMATION 8          /* and two sets of them if it is animated */

/* ModelInstance.animUpdateTimer as modelNewInstance leaves it: what vertices it has */
#define VERTICES_SHARED 0
#define VERTICES_LIT 1
#define VERTICES_ANIMATED 2

extern Vec3s *gAnimationDeltas;         /* objectAnimate's: room for the places of any animation */

#endif
