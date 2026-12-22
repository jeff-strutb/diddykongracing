/* boosteffects.c: what is drawn over a racer: the boost's flames, the shield and the magnet. A flame
 * is a sprite and, when it burns, a cone of eight triangles that is built anew each frame.
 */
#include "objectparts.h"

#define BOOSTS 10
#define CONE_SIDES 8
#define CONE_VERTICES (CONE_SIDES + 1)

#define ENTRY_BOOST 126
#define ENTRY_SHIELD 141
#define ENTRY_MAGNET 27                 /* with the ninth bit: 283 */
#define NINTH_BIT 0x80

#define ASSET_BOOSTS 20

#define BOOST_OFF 0
#define BOOST_OVERSHOOT 1
#define BOOST_BURNING 2

/* A vertex whose colour is written as two halves */
typedef struct {
    s16 x, y, z;
    s16 redGreen;
    s16 blueAlpha;
} ConeVertex;

/* A triangle written as words */
typedef struct {
    u32 vertices;
    u32 uv0;
    u32 uv1;
    u32 uv2;
} ConeTriangle;

typedef struct {
    u8 unread;                  /* cleared, never read */
    u8 phase;
    u8 turn;
    u8 opacity;                 /* 0 to 32 */
} MagnetState;

typedef struct {
    f32 x, y;
} ConePoint;

extern s32 osTvType;                  /* the television's kind: 0 is PAL */
extern Object **gRacers;
extern s32 gRacerCount;
extern ConeVertex *gBoostVertices[2];
extern ConeTriangle *gBoostTriangles[2];
extern Object *gShieldObject;
extern s32 gBoostNextFree;
extern Object *gMagnetObject;
extern ConePoint gBoostCircle[CONE_SIDES];
extern s32 gBoostMaxVertices;
extern s32 gBoostVertexCount;
extern s32 gBoostMaxTriangles;
extern s32 gBoostTriangleCount;
extern s32 gBoostBuffer;                /* which of the two is written this frame */
extern u8 gShieldPhases[BOOSTS];
extern Object *gBoostObjects[BOOSTS];
extern u8 gBoostShapes[BOOSTS];
extern u8 gBoostLooks[BOOSTS];
extern u8 gBoostUnclaimed[BOOSTS];
extern MagnetState gMagnetStates[BOOSTS];

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void vecRotate(Transform *trans, Vec3f *point);
void vecRotateForward(Transform *trans, Vec3f *point);
f32 mathCosf(s16 angle);
s32 mathCos(s16 angle);
s32 mathSin(s16 angle);
s32 randomRange(s32 low, s32 high);
void *assetGet(s32 asset);
Sprite *spriteLoad(s32 id, s32 flags);
Texture *textureLoad(s32 id);
void spriteFree(Sprite *sprite);
void textureFree(Texture *texture);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
void objectsFlushFreed(void);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
void objectAnimateTextures(Object *obj, s32 ticks);

/* @implements 0x8000B020 us boostsInit
   WHAT IT DOES: makes the ten boost flames, the shield and the magnet, and room for the cones
   HOW: two buffers in one piece of memory, used in turn; phases start at random
   WAITS: no
   entry: how many vertices and triangles a frame may use; exit: the effects' objects */
void boostsInit(s32 maxVertices, s32 maxTriangles) {
    EffectEntry entry;
    s32 i;
    BoostEffect *boosts;

    gBoostTriangles[0] =
        memAllocSafe((maxTriangles * sizeof(ConeTriangle) + maxVertices * sizeof(ConeVertex)) * 2, COLOUR_OBJECTS);
    gBoostTriangles[1] = (ConeTriangle *) ((s32) gBoostTriangles[0] + maxTriangles * sizeof(ConeTriangle));
    gBoostVertices[0] = (ConeVertex *) ((s32) gBoostTriangles[1] + maxTriangles * sizeof(ConeTriangle));
    gBoostVertices[1] = (ConeVertex *) ((s32) gBoostVertices[0] + maxVertices * sizeof(ConeVertex));
    gBoostMaxVertices = maxVertices;
    gBoostVertexCount = 0;
    gBoostMaxTriangles = maxTriangles;
    gBoostTriangleCount = 0;
    gBoostBuffer = 0;
    boosts = assetGet(ASSET_BOOSTS);
    for (i = 0; i < BOOSTS; i++) {
        entry.common.objectId = ENTRY_BOOST;
        entry.common.size = 10;
        entry.common.x = 0;
        entry.common.y = 0;
        entry.common.z = 0;
        entry.index = i;
        gBoostObjects[i] = objectSpawn(&entry.common, SPAWN_LISTED);
        if (gBoostObjects[i] != NULL) {
            gBoostObjects[i]->prop0.i = 0;
            gBoostObjects[i]->prop1.i = 0;
            boosts[i].state = BOOST_OFF;
            boosts[i].size = 0.0f;
            boosts[i].sprite = spriteLoad(boosts[i].spriteId, 0);
            boosts[i].texture = textureLoad(boosts[i].textureId);
            boosts[i].phase = randomRange(0, 255);
            boosts[i].hold = 0;
            gShieldPhases[i] = randomRange(0, 255);
        }
        gBoostUnclaimed[i] = TRUE;
    }
    gBoostNextFree = BOOSTS - 1;
    entry.common.objectId = ENTRY_SHIELD;
    entry.common.size = 10;
    entry.common.x = 0;
    entry.common.y = 0;
    entry.common.z = 0;
    gShieldObject = objectSpawn(&entry.common, 0);
    for (i = 0; i < BOOSTS; i++) {
        gMagnetStates[i].unread = 0;
        gMagnetStates[i].phase = randomRange(0, 255);
        gMagnetStates[i].turn = randomRange(0, 255);
        gMagnetStates[i].opacity = 0;
    }
    entry.common.objectId = ENTRY_MAGNET;
    entry.common.size = NINTH_BIT | 10;
    entry.common.x = 0;
    entry.common.y = 0;
    entry.common.z = 0;
    gMagnetObject = objectSpawn(&entry.common, 0);
}

/* @implements 0x8000B290 us boostsFree
   WHAT IT DOES: frees all that boostsInit made
   HOW: the boosts' own objects are in the list of objects and go with it
   WAITS: no
   entry: the effects; exit: their pointers cleared */
void boostsFree(void) {
    BoostEffect *boosts;
    s32 i;

    if (gBoostTriangles[0] != NULL) {
        memFree(gBoostTriangles[0]);
        gBoostTriangles[0] = NULL;
        gBoostTriangles[1] = NULL;
        gBoostVertices[0] = NULL;
        gBoostVertices[1] = NULL;
    }
    boosts = assetGet(ASSET_BOOSTS);
    for (i = 0; i < BOOSTS; i++) {
        if (boosts[i].sprite != NULL) {
            spriteFree(boosts[i].sprite);
            boosts[i].sprite = NULL;
        }
        if (boosts[i].texture != NULL) {
            textureFree(boosts[i].texture);
            boosts[i].texture = NULL;
        }
    }
    if (gShieldObject != NULL) {
        objectFree(gShieldObject);
    }
    gShieldObject = NULL;
    if (gMagnetObject != NULL) {
        objectFree(gMagnetObject);
    }
    gMagnetObject = NULL;
    objectsFlushFreed();
}

/* @implements 0x8000B38C us boostBuildCone
   WHAT IT DOES: writes the flame's cone: its point behind the exhaust and eight corners around it
   HOW: turns each point with the exhaust; the texture turns about its middle by the angle
   WAITS: no
   entry: room for 9 vertices and 8 triangles, the exhaust's place, radius, length, angle, texture;
   exit: the vertices and triangles */
void boostBuildCone(ConeVertex *vertices, ConeTriangle *triangles, Transform *trans, f32 radius, f32 length,
                    s16 angle, Texture *texture) {
    s32 corners[CONE_SIDES];
    s32 i;
    s32 width;
    s32 height;
    s32 middle;
    f32 point[3];
    s16 *vertex;
    f32 *circle;
    u32 *word;

    vertex = (s16 *) vertices;
    point[2] = -length;
    vecRotateForward(trans, (Vec3f *) point);
    *vertex++ = point[0] + trans->x;
    *vertex++ = point[1] + trans->y;
    *vertex++ = point[2] + trans->z;
    *vertex++ = -1;                     /* red and green */
    *vertex++ = -1;                     /* blue and alpha */
    circle = (f32 *) gBoostCircle;
    for (i = 0; i < CONE_SIDES; i++) {
        point[0] = *circle++ * radius;
        point[1] = *circle++ * radius;
        point[2] = 0.0f;
        vecRotate(trans, (Vec3f *) point);
        *vertex++ = point[0] + trans->x;
        *vertex++ = point[1] + trans->y;
        *vertex++ = point[2] + trans->z;
        *vertex++ = -1;
        *vertex++ = -1;
    }
    width = (texture->width - 1) << 4;
    height = (texture->height - 1) << 4;
    for (i = 0; i < CONE_SIDES; i++) {
        corners[i] = ((mathSin(angle) * width) >> 16) + width;
        corners[i] |= ((height << 16) + height * mathCos(angle)) & 0xFFFF0000;
        angle += 0x10000 / CONE_SIDES;
    }
    middle = ((u16) width << 16) | (u16) height;
    word = (u32 *) triangles;
    for (i = 0; i < CONE_SIDES; i++) {
        *word++ = ((i + 1) << 8) | (((i + 1) & (CONE_SIDES - 1)) + 1);
        *word++ = middle;
        *word++ = corners[i];
        *word++ = corners[(i + 1) & (CONE_SIDES - 1)];
    }
}

/* @implements 0x8000B750 us boostShow
   WHAT IT DOES: puts a flame at a racer's exhaust for this frame
   HOW: moves the flame's object there and, when it burns, builds its cone
   WAITS: no
   entry: the racer's object, which boost (-1: the next free one), whose shape, whose pictures,
   whether it stays claimed; exit: the boost's object */
void boostShow(Object *owner, s32 index, s32 vehicle, s32 look, s32 claim) {
    f32 point[3];
    f32 wave;
    f32 radius;
    f32 length;
    Transform trans;
    BoostEffect *boost;
    BoostEffect *looks;
    BoostShape *shape;

    if (index == -1) {
        index = gBoostNextFree;
        gBoostNextFree--;
    }
    if (gBoostNextFree < 0) {
        gBoostNextFree = 0;
    }
    if (index >= 0 && index < BOOSTS) {
        boost = assetGet(ASSET_BOOSTS);
        looks = &boost[look];
        boost = &boost[index];
        if (gBoostObjects[index] != NULL) {
            switch (vehicle) {
                default:
                    shape = NULL;
                    break;
                case 0:
                    shape = &boost->shapes[0];
                    break;
                case 1:
                    shape = &boost->shapes[1];
                    break;
                case 2:
                    shape = &boost->shapes[2];
                    break;
                case 13:
                    shape = &boost->shapes[2];
                    break;
            }
            if (shape != NULL) {
                gBoostShapes[index] = vehicle;
                gBoostLooks[index] = look;
                if (boost->state == BOOST_BURNING) {
                    wave = mathCosf(boost->phase << 12);
                    radius = (shape->radius + wave * shape->radiusWave) * boost->size;
                    length = (shape->length + wave * shape->lengthWave) * boost->size;
                    if ((look & 3) == 1) {
                        radius *= 1.09f;
                        length *= 1.09f;
                    }
                    if ((look & 3) >= 2) {
                        radius *= 1.18f;
                        length *= 1.18f;
                    }
                    trans.x = shape->x;
                    trans.y = shape->y;
                    trans.z = shape->z;
                    trans.yaw = -0x8000;
                    trans.pitch = 0;
                    trans.roll = 0;
                    trans.scale = 1.0f;
                    boostBuildCone(&gBoostVertices[gBoostBuffer][gBoostVertexCount],
                                   &gBoostTriangles[gBoostBuffer][gBoostTriangleCount], &trans, radius, length,
                                   boost->phase << 12, looks->texture);
                    gBoostObjects[index]->prop1.i = (index << 28) | (gBoostVertexCount << 14) | gBoostTriangleCount;
                    gBoostVertexCount += CONE_VERTICES;
                    gBoostTriangleCount += CONE_SIDES;
                }
                gBoostObjects[index]->prop0.p = owner;
                gBoostObjects[index]->trans.x = 0.0f;
                gBoostObjects[index]->trans.y = 0.0f;
                gBoostObjects[index]->trans.z = 0.0f;
                point[0] = shape->x;
                point[1] = shape->y;
                point[2] = shape->z;
                vecRotate(&owner->trans, (Vec3f *) point);
                objectMoveAnywhere();
                objectMove(gBoostObjects[index], point[0] + owner->trans.x, point[1] + owner->trans.y,
                           point[2] + owner->trans.z);
            }
            if (claim) {
                gBoostUnclaimed[index] = FALSE;
            }
        }
    }
}

/* @implements 0x8000BADC us boostsUpdate
   WHAT IT DOES: once a frame, moves every racer's flame, shield and magnet on and shows the flames
   HOW: a boost grows past its size, shrinks to it, burns while the racer boosts and 20 ticks more,
   then goes out
   WAITS: no
   entry: ticks since the last frame; exit: the states, the frame's cones */
void boostsUpdate(s32 ticks) {
    s32 i;
    Racer *racer;
    BoostEffect *boost;
    BoostEffect *boosts;
    f32 delta;
    s32 index;

    gBoostBuffer = 1 - gBoostBuffer;
    gBoostVertexCount = 0;
    gBoostTriangleCount = 0;
    boosts = assetGet(ASSET_BOOSTS);
    gBoostNextFree = BOOSTS - 1;
    for (i = 0; i < BOOSTS; i++) {
        if (gBoostUnclaimed[i] && gBoostObjects[i] != NULL) {
            gBoostObjects[i]->prop0.i = 0;
        }
        gBoostUnclaimed[i] = TRUE;
    }
    for (i = 0; i < gRacerCount; i++) {
        delta = ticks;
        if (osTvType == 0) {
            delta *= 1.2f;
        }
        racer = gRacers[i]->data.racer;
        boost = &boosts[racer->racerIndex];
        if (racer->shieldTime != 0) {
            gShieldPhases[racer->racerIndex] += ticks;
        }
        boost->phase += ticks;
        if (racer->boostTime != 0) {
            boost->hold = 20;
            if (boost->state == BOOST_OFF) {
                boost->size += delta * 0.25f;
                delta = 0.0f;
                if (boost->size > 2.4f) {
                    boost->size = 4.8f - boost->size;
                    boost->state = BOOST_OVERSHOOT;
                }
            }
            if (boost->state == BOOST_OVERSHOOT) {
                boost->size -= delta * 0.25f;
                delta = 0.0f;
                if (boost->size < 1.0f) {
                    boost->state = BOOST_BURNING;
                    boost->size = 1.0f - boost->size;
                }
            }
            if (boost->state == BOOST_BURNING) {
                if (boost->size < 1.0f) {
                    boost->size += delta * 0.125f;
                    if (boost->size > 1.0f) {
                        boost->size = 1.0f;
                    }
                }
            }
        } else if (boost->hold > 0) {
            boost->hold -= ticks;
        } else {
            if (boost->state == BOOST_BURNING) {
                boost->size -= delta * 0.05f;
                delta = 0.0f;
                if (boost->size < 0.0f) {
                    boost->state = BOOST_OFF;
                    boost->size += 1.0f;
                }
            }
            if (boost->state < BOOST_BURNING) {
                boost->size -= delta * 0.1f;
                if (boost->size < 0.0f) {
                    boost->size = 0.0f;
                }
                boost->state = BOOST_OFF;
            }
        }
        if (boost->state > BOOST_OFF || boost->size > 0.0f) {
            boostShow(gRacers[i], racer->racerIndex, racer->vehicleBefore, racer->boostKind, FALSE);
        }
        index = racer->racerIndex;
        gMagnetStates[index].phase += ticks;
        gMagnetStates[index].turn += ticks;
        if (racer->magnetTime != 0) {
            if (gMagnetStates[index].opacity + ticks * 4 < 32) {
                gMagnetStates[index].opacity += ticks * 4;
            } else {
                gMagnetStates[index].opacity = 32;
            }
        } else {
            if (gMagnetStates[index].opacity - ticks > 0) {
                gMagnetStates[index].opacity -= ticks;
            } else {
                gMagnetStates[index].opacity = 0;
            }
        }
    }
    if (gMagnetObject != NULL) {
        objectAnimateTextures(gMagnetObject, ticks);
    }
}

/* @implements 0x8000BF44 us boostObject
   WHAT IT DOES: a boost's object
   HOW: from gBoostObjects
   WAITS: no
   entry: which boost, -1 for the next free one; exit: its object or NULL */
Object *boostObject(s32 index) {
    if (index == -1) {
        index = gBoostNextFree;
    }
    if (index < 0 || index >= BOOSTS) {
        return NULL;
    }
    return gBoostObjects[index];
}
