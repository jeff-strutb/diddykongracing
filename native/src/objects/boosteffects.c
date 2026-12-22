/* boosteffects.c: what is drawn over a racer: the boost's flames, the shield and the magnet. A flame
 * is a sprite and, when it burns, a cone of eight triangles that is built anew each tick.
 */
#include "objectparts.h"

#define BOOSTS 10
#define CONE_SIDES 8

#define ENTRY_BOOST 126
#define ENTRY_SHIELD 141
#define ENTRY_MAGNET 27                 /* with the ninth bit: 283 */
#define NINTH_BIT 0x80

#define BOOST_OFF 0
#define BOOST_OVERSHOOT 1
#define BOOST_BURNING 2

typedef struct MagnetState {
    u8 mag_0;
    u8 phase;
    u8 turn;
    u8 opacity;                 /* 0 to 32 */
} MagnetState;

typedef struct ConePoint {
    f32 x, y;
} ConePoint;

extern Object **gRacers;
extern s32 gRacerCount;
extern Object *gShieldObject;
extern s32 gBoostNextFree;
extern Object *gMagnetObject;
extern ConePoint gBoostCircle[CONE_SIDES];
extern u8 gShieldPhases[BOOSTS];
extern Object *gBoostObjects[BOOSTS];
extern u8 gBoostShapes[BOOSTS];
extern u8 gBoostLooks[BOOSTS];
extern u8 gBoostUnclaimed[BOOSTS];
extern MagnetState gMagnetStates[BOOSTS];

BoostCone gBoostCones[BOOSTS];

/* @implements 0x8000B020 us boostsInit
   WHAT IT DOES: makes the ten boost flames, the shield and the magnet
   HOW: their pictures come with them; phases start at random
   WAITS: no
   entry: nothing; exit: the effects' objects */
void boostsInit(void) {
    EffectEntry entry;
    s32 i;
    BoostEffect *boosts;

    boosts = assetOwn(ASSET_BOOSTS);
    for (i = 0; i < BOOSTS; i++) {
        entry.common.objectId = ENTRY_BOOST;
        entry.common.size = 10;
        entry.common.x = 0;
        entry.common.y = 0;
        entry.common.z = 0;
        entry.index = i;
        gBoostObjects[i] = objectSpawn(&entry.common, SPAWN_LISTED);
        if (gBoostObjects[i] != NULL) {
            gBoostObjects[i]->prop0.obj = NULL;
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
        gMagnetStates[i].mag_0 = 0;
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

    boosts = assetOwn(ASSET_BOOSTS);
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
   entry: the cone, the exhaust's place, radius, length, angle, texture; exit: the vertices and
   triangles */
void boostBuildCone(BoostCone *cone, Transform *trans, f32 radius, f32 length, s16 angle, Texture *texture) {
    s16 u[CONE_SIDES];
    s16 v[CONE_SIDES];
    s32 i;
    s32 next;
    s32 width;
    s32 height;
    Vec3f point;
    Vertex *vertex;
    Triangle *triangle;

    point.x = 0.0f;
    point.y = 0.0f;
    point.z = -length;
    vecRotateForward(trans, &point);
    vertex = cone->vertices;
    for (i = 0; ; i++) {
        vertex->x = point.x + trans->x;
        vertex->y = point.y + trans->y;
        vertex->z = point.z + trans->z;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        vertex++;
        if (i == CONE_SIDES) {
            break;
        }
        point.x = gBoostCircle[i].x * radius;
        point.y = gBoostCircle[i].y * radius;
        point.z = 0.0f;
        vecRotate(trans, &point);
    }
    width = 0;
    height = 0;
    if (texture != NULL) {
        width = (texture->width - 1) << 4;
        height = (texture->height - 1) << 4;
    }
    for (i = 0; i < CONE_SIDES; i++) {
        u[i] = ((height << 16) + height * mathCos(angle)) >> 16;
        v[i] = ((mathSin(angle) * width) >> 16) + width;
        angle += 0x10000 / CONE_SIDES;
    }
    triangle = cone->triangles;
    for (i = 0; i < CONE_SIDES; i++) {
        next = (i + 1) & (CONE_SIDES - 1);
        triangle->vi.s.flags = 0;
        triangle->vi.s.vi0 = 0;
        triangle->vi.s.vi1 = i + 1;
        triangle->vi.s.vi2 = next + 1;
        triangle->u0 = width;
        triangle->v0 = height;
        triangle->u1 = u[i];
        triangle->v1 = v[i];
        triangle->u2 = u[next];
        triangle->v2 = v[next];
        triangle++;
    }
}

/* @implements 0x8000B750 us boostShow
   WHAT IT DOES: puts a flame at a racer's exhaust for this tick
   HOW: moves the flame's object there and, when it burns, builds its cone
   WAITS: no
   entry: the racer's object, which boost (-1: the next free one), whose shape, whose pictures,
   whether it stays claimed; exit: the boost's object */
void boostShow(Object *owner, s32 index, s32 vehicle, s32 look, s32 claim) {
    Vec3f point;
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
        boost = assetOwn(ASSET_BOOSTS);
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
                    boostBuildCone(&gBoostCones[index], &trans, radius, length, boost->phase << 12, looks->texture);
                    gBoostObjects[index]->prop1.i = index;
                }
                gBoostObjects[index]->prop0.obj = owner;
                gBoostObjects[index]->trans.x = 0.0f;
                gBoostObjects[index]->trans.y = 0.0f;
                gBoostObjects[index]->trans.z = 0.0f;
                point.x = shape->x;
                point.y = shape->y;
                point.z = shape->z;
                vecRotate(&owner->trans, &point);
                objectMoveAnywhere();
                objectMove(gBoostObjects[index], point.x + owner->trans.x, point.y + owner->trans.y,
                           point.z + owner->trans.z);
            }
            if (claim) {
                gBoostUnclaimed[index] = FALSE;
            }
        }
    }
}

/* @implements 0x8000BADC us boostsUpdate
   WHAT IT DOES: once a tick, moves every racer's flame, shield and magnet on and shows the flames
   HOW: a boost grows past its size, shrinks to it, burns while the racer boosts and 20 ticks more,
   then goes out
   WAITS: no
   entry: the ticks it is long; exit: the states, the cones */
void boostsUpdate(s32 ticks) {
    s32 i;
    Racer *racer;
    BoostEffect *boost;
    BoostEffect *boosts;
    f32 delta;
    s32 index;

    boosts = assetOwn(ASSET_BOOSTS);
    gBoostNextFree = BOOSTS - 1;
    for (i = 0; i < BOOSTS; i++) {
        if (gBoostUnclaimed[i] && gBoostObjects[i] != NULL) {
            gBoostObjects[i]->prop0.obj = NULL;
        }
        gBoostUnclaimed[i] = TRUE;
    }
    for (i = 0; i < gRacerCount; i++) {
        delta = ticks;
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
