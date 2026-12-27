/* objectparts.h: what the object code (src/objects) keeps beside an object: the entries the
 * program makes itself, the pictures put over a racer, and the state of the drawing.
 */
#ifndef OBJECTPARTS_H
#define OBJECTPARTS_H

#include "game.h"
#include "gamestate.h"
#include "level.h"
#include "racer.h"
#include "racepath.h"
#include "assets.h"
#include "model.h"
#include "actor.h"
#include "kinds.h"

#define COLOUR_OBJECTS 0x0000FFFF       /* who asked for the memory */
#define COLOUR_ENTRY 0xFFFF00FF

/* flags for objectSpawn */
#define SPAWN_LISTED 0x01               /* put it in the list of objects */
#define SPAWN_KIND 0x02                 /* the entry's number is the kind itself */
#define SPAWN_NO_MODEL_0 0x04
#define SPAWN_ONE_MODEL 0x10

/* what a kind asks for besides its models (kindParts); modelNew is given the same bits */
#define PART_SHADING 0x01
#define PART_SHADOW 0x02
#define PART_WATER_EFFECT 0x04
#define PART_ANIMATION 0x08             /* the models get vertices of their own to move */
#define PART_INTERACTION 0x10
#define PART_COLLISION 0x20

/* the numbers an object's drawings go under (gxKey): the object itself, what hangs on it, and what is
 * put over it. The view goes above them; the high bit keeps them apart from its shadow's */
#define DRAWN_ITSELF 0
#define DRAWN_PART 1                    /* and the 9 behind it: AttachPoints.objects */
#define DRAWN_HELD 11
#define DRAWN_SEE_THROUGH 12            /* the model's batches that come after the parts */
#define DRAWN_SHIELD 13
#define DRAWN_MAGNET 14
#define DRAWN_BELOW 15                  /* a sky's lower half: objectDrawBelow */
#define DRAWN_CARPET 16                 /* Taj's, when he races */
#define DRAWN_IN_VIEW(part) (0x40000000 | cameraGetActive() << 8 | (part))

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

#define NO_PLAYER 4                     /* RacerEntry.player for the computer's racers */
#define TENTH_FRAME 0x900               /* a texture past it has the ten digits, not the tens */

/* The fields the ROM reads as signed bytes where the headers have them unsigned */
#define SIGNED(field) (*(s8 *) &(field))

/* The place in a map where a racer starts */
typedef struct StartEntry {
    ObjectEntry common;
    s8 sent_8[3];
    s8 vehicle;                 /* -1: the player's own */
} StartEntry;

typedef struct EffectEntry {
    ObjectEntry common;
    u8 index;
    u8 eent_9[7];
} EffectEntry;

/* Where a sprite is drawn: a transform with the frame, and how far it is moved to the camera */
typedef struct SpritePlace {
    Transform trans;
    s16 frame;
    s16 nearer;
} SpritePlace;

typedef struct ModelSkin ModelTexture;

/* (83) Where an object was before it was put at the place of a SwapEntry */
typedef struct SwapData {
    f32 x, y, z;
    Object *obj;                /* NULL: nothing is moved */
} SwapData;

/* The cone of a boost that burns, one for each boost (boosteffects.c) */
typedef struct BoostCone {
    Vertex vertices[9];
    Triangle triangles[8];
} BoostCone;

extern BoostCone gBoostCones[10];

/* goes on with another list and does not come back to this one */
#define gSPBranchList(pkt, dl) GX_CMD(pkt, GX_JUMP, 0, 0, 0, 0, 0, GX_LIST(dl))

#endif
