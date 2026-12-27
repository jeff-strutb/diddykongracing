/* objectcollision.c: objects against objects. Most are balls or upright cylinders that push each
 * other away; a kind with a model can be solid by its balls or by its faces.
 */
#include "objectparts.h"
#include "objectmap.h"
#include "tick.h"

/* ObjectInteraction.flags */
#define HIT_SOLID (HIT_PUSHED | HIT_NEAR)
#define HIT_LOOKS 0x4                   /* it is tested against all others */

#define MAX_CORNERS 4                   /* a contact has room for the places of so many */
extern s8 gRacersJustSpawned;
extern f32 gLastTicks;
extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern s32 gFirstTickedObject;                  /* the first that is not a particle or the like */
extern Object **gSolidObjects;             /* the objects with solid faces */
extern s32 gSolidObjectCount;
extern Object **gRacers;             /* the racers' objects */
extern s32 gRacerCount;

/* @implements 0x800155B8 us objectsCollide
   WHAT IT DOES: tests every object that looks for others against all of them, and lists the models
   with solid faces for the racers
   HOW: gathers all objects with an interaction, forgets what they touched last, then takes each pair
   nearer than 512 (2048 for a large one) in x and z
   WAITS: no
   entry: the object list; exit: positions, speeds and interactions, gSolidObjects */
void objectsCollide(void) {
    s32 i;
    s32 j;
    s32 count;
    f32 dx;
    f32 dz;
    f32 range;
    f32 dist;
    ObjectInteraction *hit;
    ObjectInteraction *otherHit;
    Object *obj;
    Object *other;
    static Object *list[OBJECT_LIST_ROOM];

    count = 0;
    for (i = gFirstTickedObject; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & 0x8000)) {
            hit = obj->interaction;
            if (hit != NULL) {
                list[count] = obj;
                count++;
                if (hit->type != HIT_FACES) {
                    hit->obj = NULL;
                    hit->flags &= ~(HIT_TOUCHED | HIT_BUMPED);
                    hit->distance = 255;
                }
            }
        }
    }
    gSolidObjectCount = 0;
    for (i = 0; i < count; i++) {
        obj = list[i];
        hit = obj->interaction;
        if (hit->type == HIT_FACES && gSolidObjectCount < SOLID_OBJECTS) {
            gSolidObjects[gSolidObjectCount] = obj;
            gSolidObjectCount++;
        }
        if (hit->flags & HIT_LOOKS) {
            for (j = 0; j < count; j++) {
                if (i != j) {
                    other = list[j];
                    otherHit = other->interaction;
                    if (otherHit->flags & HIT_SOLID) {
                        if (otherHit->type == HIT_MODEL_BALLS) {
                            objectCollideModelBalls(obj, other);
                        } else if (otherHit->type != HIT_FACES) {
                            dx = obj->trans.x - other->trans.x;
                            dz = obj->trans.z - other->trans.z;
                            if (otherHit->flags & HIT_FAR) {
                                range = 4194304.0f;
                            } else {
                                range = 262144.0f;
                            }
                            dist = dx * dx + dz * dz;
                            if (dist < range) {
                                objectCollidePair(obj, other);
                            }
                        }
                    }
                }
            }
        }
        if (hit->flags & HIT_LOOKS_AT_MODELS) {
            for (j = 0; j < count; j++) {
                if (i != j) {
                    other = list[j];
                    otherHit = other->interaction;
                    if (otherHit->type == HIT_MODEL_BALLS) {
                        objectCollideModelBalls(obj, other);
                    }
                }
            }
        }
    }
    for (i = 0; i < count; i++) {
        obj = list[i];
        hit = obj->interaction;
        hit->x = obj->trans.x;
        hit->y = obj->trans.y;
        hit->z = obj->trans.z;
    }
}

/* @implements 0x800159C8 us objectCollidePair
   WHAT IT DOES: notes how near two objects are and, when they overlap, moves them apart and gives
   racers a push
   HOW: a cylinder counts only between its two heights and then flat; something that moved far in one
   tick is tested at the nearest point of its way. The push goes along the line between the places
   they had before. A light racer gets more of it than a heavy one. An overlap is the way of one tick,
   so divided by the ticks it is a speed
   WAITS: no
   entry: the two objects; exit: their places, interactions and speeds */
void objectCollidePair(Object *obj, Object *other) {
    f32 dist;
    f32 radius;     /* of both together; later the length of the way between them */
    f32 along;      /* how far along the way the nearest point is; later the side */
    f32 force;
    f32 px;
    f32 py;
    f32 pz;
    f32 bounce;
    f32 moveX;
    f32 moveY;
    f32 moveZ;
    s32 near;
    s32 far;
    f32 dx;
    f32 dy;
    f32 dz;
    f64 keep;
    s32 hurt;
    Vec3f speed;    /* before the push: a racer of the DS cartridge is pushed by its own rule */
    Vec3f otherSpeed;
    ObjectInteraction *hit;
    ObjectInteraction *otherHit;
    Racer *racer;
    Racer *otherRacer;
    Vec3f sphere;   /* where it is that runs into the other, from the object's place */
    f32 room;       /* a plant of the DS cartridge: how near it lets that come, 0: it is none */

    dx = other->trans.x - obj->trans.x;
    dy = other->trans.y - obj->trans.y;
    dz = other->trans.z - obj->trans.z;
    otherHit = other->interaction;
    hit = obj->interaction;
    bounce = 1.0f / gLastTicks;
    sphere = (Vec3f) { 0.0f, 0.0f, 0.0f };
    room = 0.0f;
    if (obj->behaviorId == KIND_RACER && dsIsPlant(other)) {
        room = dsPlantRoom(other, obj, &sphere);
        if (dsPlantIsUnder(-dy, room)) {
            return;
        }
        dx -= sphere.x;
        dy = 0.0f;
        dz -= sphere.z;
    } else if (otherHit->type == HIT_CYLINDER) {
        dy = -dy;
        if (dy < otherHit->cylinderBottom * 10.0f) {
            return;
        }
        if (otherHit->cylinderTop * 10.0f < dy) {
            return;
        }
        dy = 0.0f;
    }
    if (otherHit->type == HIT_FLAT_BALL && dy < 0.0f) {
        dy = dy * 0.3;
    }
    dist = sqrtf(dx * dx + dy * dy + dz * dz);
    far = (f32) (s32) dist;
    near = far;
    if (hit->flags & HIT_FAR) {
        near = far >> 3;
    }
    if (near > 255) {
        near = 255;
    }
    if (near <= hit->distance) {
        hit->obj = other;
        hit->distance = near;
    }
    near = far;
    if (otherHit->flags & HIT_FAR) {
        near = far >> 3;
    }
    if (near > 255) {
        near = 255;
    }
    if (near <= otherHit->distance) {
        otherHit->obj = obj;
        otherHit->distance = near;
    }
    if (otherHit->flags & HIT_PUSHED) {
        radius = room > 0.0f ? room : otherHit->hitboxRadius + hit->hitboxRadius;
        moveX = obj->trans.x - hit->x;
        moveY = obj->trans.y - hit->y;
        pz = obj->trans.z - hit->z;
        moveZ = pz;
        if (otherHit->type == HIT_CYLINDER) {
            moveY = 0.0f;
        }
        force = moveX * moveX + moveY * moveY + moveZ * moveZ;
        if (force > 1.0) {
            along = ((other->trans.x - sphere.x - hit->x) * moveX + (other->trans.y - hit->y) * moveY +
                 (other->trans.z - sphere.z - hit->z) * moveZ) / force;
            if (along >= 0.0f && along <= 1.0) {
                px = hit->x + along * moveX;
                py = hit->y + along * moveY;
                pz = hit->z + along * moveZ;
                dist = sqrtf((px + sphere.x - other->trans.x) * (px + sphere.x - other->trans.x)
                                     + (py - other->trans.y) * (py - other->trans.y)
                                     + (pz + sphere.z - other->trans.z) * (pz + sphere.z - other->trans.z));
            }
        }
        if (dist < radius && dist > 0.0f) {
            px = otherHit->x - sphere.x - hit->x;
            py = otherHit->y - hit->y;
            pz = otherHit->z - sphere.z - hit->z;
            if (otherHit->type == HIT_CYLINDER) {
                py = 0.0f;
            }
            radius = sqrtf(px * px + py * py + pz * pz);
            if (radius > 0.0f) {
                dx = px / radius;
                dy = py / radius;
                dz = pz / radius;
            } else {
                dx = dx / dist;
                dy = dy / dist;
                dz = dz / dist;
            }
            dist = radius - dist;
            if (dist < 0.0f) {
                dist = -dist;
            }
            dx *= dist;
            dy *= dist;
            dz *= dist;
            dist *= bounce;
            hit->flags |= HIT_TOUCHED;
            otherHit->flags |= HIT_TOUCHED;
            if (room > 0.0f) {
                speed = (Vec3f) { obj->velX, obj->velY, obj->velZ };
                dsPlantHit(other, &speed);
            }
            if (otherHit->weight == 0) {
                obj->trans.x -= dx;
                obj->trans.y -= dy;
                obj->trans.z -= dz;
                dx *= bounce;
                dz *= bounce;
                if (obj->behaviorId == 1) {
                    racer = obj->data.racer;
                    hurt = FALSE;
                    if (dsDriverPush(obj, other, otherHit->type == HIT_CYLINDER, NULL)) {
                        if (dist > 1.0) {
                            hurt = TRUE;
                            otherHit->flags |= HIT_BUMPED;
                        }
                    } else if (racer->vehicle == 1) {
                        if (dist > 0.3) {
                            if (dist > 1.0) {
                                hurt = TRUE;
                            }
                            if (hurt) {
                                keep = gLastTicks == 1.0f ? sqrt(0.8) : 0.8;
                                obj->velX *= keep;
                                obj->velZ *= keep;
                            }
                            if (hurt) {
                                otherHit->flags |= HIT_BUMPED;
                                along = obj->trans.x * obj->velZ - obj->trans.z * obj->velX;
                                along = (other->trans.x * obj->velZ - other->trans.z * obj->velX) - along;
                                racer->bounceTime = 7;
                                if (along >= 0.0f) {
                                    racer->bouncePushZ = obj->velX * 0.1;
                                    racer->bouncePushX = -obj->velZ * 0.1;
                                } else {
                                    racer->bouncePushZ = -obj->velX * 0.1;
                                    racer->bouncePushX = obj->velZ * 0.1;
                                }
                            }
                        }
                    } else {
                        if (dist > 0.3) {
                            if (dist > 1.0) {
                                hurt = TRUE;
                            }
                            obj->velX -= dx;
                            obj->velZ -= dz;
                            racer->sideSpeed = 0.0f;
                            racer->forwardSpeed = dist * 0.25;
                        }
                        if (hurt) {
                            otherHit->flags |= HIT_BUMPED;
                            along = obj->trans.x * obj->velZ - obj->trans.z * obj->velX;
                            along = (other->trans.x * obj->velZ - other->trans.z * obj->velX) - along;
                            if (along >= 0.0f) {
                                along = 2.0f;
                            } else {
                                along = -2.0f;
                            }
                            racer->bounceTime = 7;
                            racer->bouncePushX = racer->sideX * along * racer->forwardSpeed;
                            racer->bouncePushZ = racer->sideZ * along * racer->forwardSpeed;
                        }
                    }
                    if (hurt && racer->playerIndex != -1) {
                        racerBump(obj, racer);
                    }
                }
            } else {
                dx = dx * 0.5;
                dy = dy * 0.5;
                dz = dz * 0.5;
                if (hit->weight != 0) {
                    obj->trans.x -= dx;
                    obj->trans.y -= dy;
                    obj->trans.z -= dz;
                }
                other->trans.x += dx;
                other->trans.y += dy;
                other->trans.z += dz;
                dx *= bounce;
                dz *= bounce;
                if (obj->behaviorId == 1 && other->behaviorId == 1) {
                    force = 1.0f;
                    force += (f32) (hit->weight - otherHit->weight) * 0.3;
                    racer = obj->data.racer;
                    otherRacer = other->data.racer;
                    if (racer->shieldKind != 0 && otherRacer->shieldKind == 0) {
                        otherRacer->spins = racer->shieldKind;
                    }
                    if (otherRacer->shieldKind != 0 && racer->shieldKind == 0) {
                        racer->spins = otherRacer->shieldKind;
                    }
                    hurt = FALSE;
                    if (racer->vehicle == 1) {
                        hurt = TRUE;
                    } else if (dist > 0.1) {
                        hurt = TRUE;
                        dx = dx * 0.5;
                        dz = dz * 0.5;
                    }
                    if (hurt) {
                        speed = (Vec3f) { obj->velX, obj->velY, obj->velZ };
                        otherSpeed = (Vec3f) { other->velX, other->velY, other->velZ };
                        if (hit->weight != 0) {
                            if (!dsDriverPush(obj, other, FALSE, &otherSpeed)) {
                                radius = 2.0 - force;
                                obj->velX -= dx * radius;
                                obj->velZ -= dz * radius;
                            }
                            racerBump(obj, racer);
                        }
                        if (!dsDriverPush(other, obj, FALSE, &speed)) {
                            other->velX += dx * force;
                            other->velZ += dz * force;
                        }
                        racerBump(other, otherRacer);
                    }
                }
            }
        }
    }
}

/* @implements 0x80016500 us racerBump
   WHAT IT DOES: after a push, works out a racer's own speeds again and, for a player, makes the knock
   heard, felt and seen
   HOW: turns the world's speed into the racer's; the change of the forward speed gives the loudness,
   the rumble, a cry and how much the camera shakes
   WAITS: no
   entry: the object and its racer; exit: forwardSpeed and sideSpeed, sounds, the camera */
void racerBump(Object *obj, Racer *racer) {
    s32 shake;
    s32 volume;
    s16 angle;
    f32 oldSpeed;
    f32 c;
    f32 s;
    Camera *camera;

    oldSpeed = racer->forwardSpeed;
    angle = racer->heading;
    if (racer->vehicle == 0 && racer->slideSide != 0) {
        angle += racer->slideYaw;
    }
    c = mathCosf(-angle);
    s = mathSinf(-angle);
    racer->sideSpeed = obj->velX * c + obj->velZ * s;
    racer->forwardSpeed = -obj->velX * s + obj->velZ * c;
    if (racer->playerIndex != -1) {
        volume = (oldSpeed - racer->forwardSpeed) * 14.0f;
        if (volume < 0) {
            volume = -volume;
        }
        volume += 35;
        if (volume > 127) {
            volume = 127;
        }
        if (racer->bumpPause == 0) {
            soundPlay(13, &racer->bumpSound);
            soundSetVolumeOf(13, racer->bumpSound, volume);
        }
        if (racer->bumpPause == 0 && volume > 55) {
            if (racer->finished == 0) {
                rumbleStart(racer->playerIndex, 18);
            }
            racer->animationFlags |= 8;
        }
        if (volume > 55) {
            racerPlayVoice(obj, 450, 8, 1);
        }
        shake = oldSpeed - racer->forwardSpeed;
        if (shake < 0) {
            shake = -shake;
        }
        if (shake > 3) {
            shake = 3;
        }
        racer->bumpPause = 30;
        cameraSetActive(racer->playerIndex);
        camera = cameraGet();
        camera->shake = shake;
    }
}

/* WHAT IT DOES: whether a ball of a walking animal's model is one of its feet
   HOW: by its number. The model with these balls is on every level with such an animal; the whale, which
   has none, makes no steps
   WAITS: no
   entry: the animal, the ball's place in the list; exit: TRUE or FALSE */
static s32 ballIsFoot(const Object *animal, s32 place) {
    static const u8 feet[] = { 7, 9, 11, 13 };
    s32 i;

    if (animal->header->stepListCount == 0) {
        return FALSE;
    }
    for (i = 0; i < (s32) sizeof(feet); i++) {
        if (place == feet[i] * 2) {
            return TRUE;
        }
    }
    return FALSE;
}

/* WHAT IT DOES: a foot of a great animal comes down on a racer, which is flattened
   HOW: as in the DS game (beastInit in ../src/ds/objects/beast.cpp, racerHandleHit): it is not pushed, a shield keeps
   it whole, and a plane is only pushed. A hovercraft of this game cannot be flattened (carTakeHit alone counts
   squashTime), so it is pushed too. While the foot stays on it, it stays flat, as under a snowball
   WAITS: no
   entry: the racer's object; exit: hitKind or squashTime. FALSE: it is to be pushed */
static s32 racerTrodden(Object *obj) {
    Racer *racer;

    racer = obj->data.racer;
    if (racer->vehicle != 0 && !(racer->vehicle == 1 && dsDrives(racer))) {
        return FALSE;
    }
    if (racer->shieldTime > 0) {
        return TRUE;
    }
    if (racer->playerIndex != -1 && racer->squashTime == 0 && racer->squashSound == NULL) {
        soundPlay(319, &racer->squashSound);
    }
    if (racer->squashTime == 0) {
        racer->hitKind = 4;
    } else {
        racer->squashTime = 60;
    }
    return TRUE;
}

/* @implements 0x80016748 us objectCollideModelBalls
   WHAT IT DOES: pushes an object out of the balls round some of a model's vertices
   HOW: puts each vertex into the world with the model object's own matrix; half of the overlap is
   taken off the object's place in two ticks, and all that moved it so far off a racer's speed. The
   feet of a walking animal flatten a racer instead
   WAITS: no
   entry: the object, the model's object; exit: the place, the speed, both interactions */
void objectCollideModelBalls(Object *obj, Object *other) {
    s32 i;
    MtxF mtx;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;                           /* later the overlap as a part of the way between them, and half of it */
    f32 share;
    f32 radius;
    ModelInstance *instance;
    ObjectModel *model;
    ObjectInteraction *hit;
    ObjectInteraction *otherHit;
    Racer *racer;

    if (other->vertices == NULL) {
        return;
    }
    instance = other->models[0];
    model = instance->model;
    dx = obj->trans.x - other->trans.x;
    dy = obj->trans.y - other->trans.y;
    dz = obj->trans.z - other->trans.z;
    dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist > model->radius + 50.0) {
        return;
    }
    hit = obj->interaction;
    otherHit = other->interaction;
    mtxFromTransform(mtx, &other->trans);
    for (i = 0; i < model->ballsLength; i += 2) {
        dx = other->vertices[model->balls[i]].x;
        dy = other->vertices[model->balls[i]].y;
        dz = other->vertices[model->balls[i]].z;
        guMtxXFMF(mtx, dx, dy, dz, &dx, &dy, &dz);
        radius = (f32) model->balls[i + 1] / 64 * other->trans.scale * 50.0;
        dx -= obj->trans.x;
        dy -= obj->trans.y;
        dz -= obj->trans.z;
        dist = sqrtf(dx * dx + dy * dy + dz * dz);
        radius += otherHit->hitboxRadius;
        if (dist < radius && dist > 0.0f) {
            dist = (radius - dist) / dist;
            hit->flags |= HIT_TOUCHED;
            otherHit->flags |= HIT_TOUCHED;
            hit->obj = other;
            otherHit->obj = obj;
            hit->distance = 0;
            otherHit->distance = 0;
            if (obj->behaviorId == KIND_RACER && ballIsFoot(other, i) && racerTrodden(obj)) {
                continue;
            }
            share = dist * tickShare(0.5f, gLastTicks);
            dist /= 2;
            dx *= share;
            dy *= share;
            dz *= share;
            obj->trans.x -= dx;
            obj->trans.y -= dy;
            obj->trans.z -= dz;
            if (obj->behaviorId == 1) {
                racer = obj->data.racer;
                if (racer->finished == 0) {
                    rumbleStart(racer->playerIndex, 18);
                }
                if (racer->vehicle == 1) {
                    if (dist > 0.1) {
                        obj->velX -= dx;
                        obj->velZ -= dz;
                    }
                } else if (dist > 0.3) {
                    obj->velX -= dx;
                    obj->velZ -= dz;
                    racer->forwardSpeed = dist * 4.0f;
                    racer->sideSpeed = 0.0f;
                }
            }
        }
    }
}

/* @implements 0x80016BC4 us collisionInit
   WHAT IT DOES: makes a kind with solid faces ready: both sets of matrices and each model's planes
   HOW: works the matrices out twice, so that the last tick's are the same as this one's
   WAITS: no
   entry: the object; exit: its collision data and models */
void collisionInit(Object *obj) {
    s32 i;

    obj->collision->index = 0;
    collisionUpdateMatrices(obj);
    collisionUpdateMatrices(obj);
    for (i = 0; i < obj->header->numberOfModelIds; i++) {
        if (obj->models[i] != NULL) {
            modelMakePlanes(obj->models[i]->model);
        }
    }
}

/* @implements 0x80016C68 us objectFindKind85
   WHAT IT DOES: finds an object of behaviour 85 near a place
   HOW: the first in the list that is nearer than the distance
   WAITS: no
   entry: the place, the distance, whether the height is left out; exit: the object or NULL */
Object *objectFindKind85(f32 x, f32 y, f32 z, f32 range, s32 flat) {
    s32 i;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;
    Object *obj;

    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & 0x8000) && obj->behaviorId == 85) {
            dx = obj->trans.x - x;
            dz = obj->trans.z - z;
            if (!flat) {
                dy = obj->trans.y - y;
                dist = sqrtf(dx * dx + dy * dy + dz * dz);
            } else {
                dist = sqrtf(dx * dx + dz * dz);
            }
            if (dist < range) {
                return obj;
            }
        }
    }
    return NULL;
}

/* @implements 0x80016DE8 us racersNear
   WHAT IT DOES: lists the players' racers near a place, the nearest first
   HOW: gathers them with their distances, then exchanges neighbours until they are in order
   WAITS: no
   entry: the place, the distance, whether the height is left out, room for the objects; exit: how
   many there are */
s32 racersNear(f32 x, f32 y, f32 z, f32 range, s32 flat, Object **found) {
    f32 dists[8];
    s32 i;
    s32 j;
    s32 count;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 tempDist;
    Racer *racer;
    Object *obj;
    Object *tempObj;

    count = 0;
    if (gRacerCount > 0) {
        for (i = 0; i < gRacerCount; i++) {
            obj = gRacers[i];
            racer = obj->data.racer;
            if (racer->playerIndex >= 0 && racer->playerIndex < 4) {
                if (flat) {
                    dx = obj->trans.x - x;
                    dz = obj->trans.z - z;
                    dx = sqrtf(dx * dx + dz * dz);
                } else {
                    dx = obj->trans.x - x;
                    dy = obj->trans.y - y;
                    dz = obj->trans.z - z;
                    dx = sqrtf(dx * dx + dy * dy + dz * dz);
                }
                if (dx < range) {
                    dists[count] = dx;
                    found[count] = gRacers[i];
                    count++;
                }
            }
        }
        if (count >= 2) {
            for (i = count - 1; i > 0; i--) {
                for (j = 0; j < i; j++) {
                    if (dists[j + 1] < dists[j]) {
                        tempDist = dists[j];
                        tempObj = found[j];
                        dists[j] = dists[j + 1];
                        found[j] = found[j + 1];
                        dists[j + 1] = tempDist;
                        found[j + 1] = tempObj;
                    }
                }
            }
        }
    }
    return count;
}

/* @implements 0x8001709C us collisionUpdateMatrices
   WHAT IT DOES: works out this tick's matrices of an object with solid faces
   HOW: turns to the other set; the way into the model is the object's place and turn taken back, then
   divided by its scale
   WAITS: no
   entry: the object; exit: two of its collision matrices, nobody touches it */
void collisionUpdateMatrices(Object *obj) {
    Transform trans;
    s32 i;
    s32 j;
    f32 scale;
    f32 (*toModel)[4];
    MtxF scaleMtx;
    ObjectCollision *collision;

    collision = obj->collision;
    collision->index = (collision->index + 1) & 1;
    toModel = collision->matrices[collision->index];
    trans.yaw = -obj->trans.yaw;
    trans.pitch = -obj->trans.pitch;
    trans.roll = -obj->trans.roll;
    trans.scale = 1.0f;
    trans.x = -obj->trans.x;
    trans.y = -obj->trans.y;
    trans.z = -obj->trans.z;
    mtxFromInverse(toModel, &trans);
    scale = 1.0 / obj->trans.scale;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            scaleMtx[i][j] = 0.0f;
        }
    }
    scaleMtx[0][0] = scale;
    scaleMtx[1][1] = scale;
    scaleMtx[2][2] = scale;
    scaleMtx[3][3] = 1.0f;
    mtxMultiply(toModel, scaleMtx, toModel);
    trans.yaw = obj->trans.yaw;
    trans.pitch = obj->trans.pitch;
    trans.roll = obj->trans.roll;
    trans.scale = 1.0 / scale;
    trans.x = obj->trans.x;
    trans.y = obj->trans.y;
    trans.z = obj->trans.z;
    mtxFromTransform(collision->matrices[collision->index + 2], &trans);
    collision->obj = NULL;
}

/* @implements 0x80017248 us objectHitModels
   WHAT IT DOES: keeps the corners of an object (a racer's wheels) out of the models with solid faces
   HOW: lists the near models, the farthest first. For each it takes the corners into the space the
   model had last tick, pushes them out there and brings back those that hit by the model's place of
   this tick. A corner that stood on the model last tick starts from where it stood, so the model
   carries it
   WAITS: no
   entry: the object, how many corners, the old places, the new places, radii and surfaces of each;
   exit: a bit for each corner that hit, their number, the new places */
s32 objectHitModels(Object *obj, s32 count, s32 *hits, f32 *oldPos, f32 *newPos, f32 *radii, s8 *surfaces) {
    s32 k;
    s32 i;
    s32 bit;
    s32 result;
    s32 mask;
    s32 nearCount;
    s32 j;
    Object *other;
    ObjectModel *model;
    ModelInstance *instance;
    ModelContact *contact;
    f32 oldX[MAX_CORNERS];
    f32 oldY[MAX_CORNERS];
    f32 oldZ[MAX_CORNERS];
    f32 dist; /* first the difference in x, then the distance */
    f32 dy;
    f32 dz;
    f32 newX[MAX_CORNERS];
    f32 newY[MAX_CORNERS];
    f32 newZ[MAX_CORNERS];
    f32 (*mtx)[4];
    s32 order[SOLID_OBJECTS];
    f32 dists[SOLID_OBJECTS];

    nearCount = 0;
    for (i = 0; i < gSolidObjectCount; i++) {
        other = gSolidObjects[i];
        instance = other->models[other->modelIndex];
        model = instance->model;
        dist = other->trans.x - obj->trans.x;
        dy = other->trans.y - obj->trans.y;
        dz = other->trans.z - obj->trans.z;
        dist = sqrtf(dist * dist + dy * dy + dz * dz);
        j = dist;
        if (other->interaction->flags & HIT_FAR) {
            j >>= 3;
        }
        if (j > 255) {
            j = 255;
        }
        if (j < other->interaction->distance) {
            other->interaction->distance = j;
            other->interaction->obj = obj;
        }
        if (dist - 25.0f < model->radius * other->trans.scale) {
            order[nearCount] = i;
            dists[nearCount] = dist;
            k = nearCount;
            while (k > 0 && dists[k - 1] < dists[k]) {
                dist = dists[k];
                dists[k] = dists[k - 1];
                dists[k - 1] = dist;
                bit = order[k];
                order[k] = order[k - 1];
                order[k - 1] = bit;
                k--;
            }
            nearCount++;
        }
    }
    result = 0;
    i = 0;
    while (i < nearCount) {
        other = gSolidObjects[order[i]];
        model = other->models[other->modelIndex]->model;
        bit = 1;
        mtx = other->collision->matrices[(other->collision->index + 1) & 1];
        contact = contactTake(obj, other);
        if (contact != NULL) {
            for (k = 0, j = 0; j < count; j++, k += 3) {
                oldX[j] = contact->pos[k];
                oldY[j] = contact->pos[k + 1];
                oldZ[j] = contact->pos[k + 2];
            }
        } else {
            for (k = 0, j = 0; j < count; j++, k += 3) {
                guMtxXFMF(mtx, oldPos[k], oldPos[k + 1], oldPos[k + 2], &oldX[j], &oldY[j], &oldZ[j]);
            }
        }
        for (k = 0, j = 0; j < count; j++, k += 3) {
            guMtxXFMF(mtx, newPos[k], newPos[k + 1], newPos[k + 2], &newX[j], &newY[j], &newZ[j]);
        }
        k = 0;
        *hits = 0;
        j = modelPushCorners(model, count, hits, oldX, oldY, oldZ, newX, newY, newZ, radii, surfaces,
                             1.0 / other->trans.scale);
        mask = j;
        if (j != 0) {
            other->collision->obj = obj;
        }
        if (gRacersJustSpawned == 0) {
            contact = contactNew(obj, other);
        }
        mtx = other->collision->matrices[other->collision->index + 2];
        for (j = 0; j < count; j++) {
            if (contact != NULL) {
                contact->pos[k] = newX[j];
                contact->pos[k + 1] = newY[j];
                contact->pos[k + 2] = newZ[j];
            }
            if (mask & bit) {
                guMtxXFMF(mtx, newX[j], newY[j], newZ[j], &newPos[k], &newPos[k + 1], &newPos[k + 2]);
            }
            bit <<= 1;
            k += 3;
        }
        result |= mask;
        i++;
    }
    *hits = 0;
    if (result & 1) {
        (*hits)++;
    }
    if (result & 2) {
        (*hits)++;
    }
    if (result & 4) {
        (*hits)++;
    }
    if (result & 8) {
        (*hits)++;
    }
    return result;
}

/* @implements 0x8001790C us contactTake
   WHAT IT DOES: looks up where an object stood on a model last tick and frees the entry
   HOW: by both objects
   WAITS: no
   entry: the two; exit: the entry or NULL */
ModelContact *contactTake(Object *obj, Object *model) {
    s16 i;
    ModelContact *contact;

    for (i = 0; i < MODEL_CONTACTS; i++) {
        contact = &gModelContacts[i];
        if (contact->time != 0 && obj == contact->obj && model == contact->model) {
            contact->time = 0;
            return contact;
        }
    }
    return NULL;
}

/* @implements 0x80017978 us contactNew
   WHAT IT DOES: takes a free entry for an object on a model; it lasts to the end of the next tick
   HOW: the first free one
   WAITS: no
   entry: the two; exit: the entry or NULL */
ModelContact *contactNew(Object *obj, Object *model) {
    s16 i;
    ModelContact *contact;

    for (i = 0; i < MODEL_CONTACTS; i++) {
        contact = &gModelContacts[i];
        if (contact->time == 0) {
            contact->obj = obj;
            contact->model = model;
            contact->time = 2;
            return contact;
        }
    }
    return NULL;
}

/* @implements 0x800179D0 us contactsTick
   WHAT IT DOES: once a tick, counts down how long each entry is still valid
   HOW: an entry at 0 is free
   WAITS: no
   entry: the entries; exit: the same */
void contactsTick(void) {
    s16 i;
    ModelContact *contact;

    i = 0;
    while (i < MODEL_CONTACTS) {
        contact = &gModelContacts[i];
        if (contact->time != 0) {
            contact->time--;
        }
        i++;
    }
}

/* @implements 0x80017A18 us modelPushCorners
   WHAT IT DOES: pushes balls that went through a model's faces back to the near side
   HOW: a ball hits a face when it was before the plane and is behind it now and the way crosses the
   plane inside all three edges. On a flat face only its height is changed. After each push it starts
   again with the first face; after ten it goes back to where it was
   WAITS: no
   entry: the model, how many balls, old and new places in the model's space, radii, the scale into it;
   exit: a bit for each that hit, their number added to hits, new places, surface 0 */
s32 modelPushCorners(ObjectModel *model, s32 count, s32 *hits, f32 *oldX, f32 *oldY, f32 *oldZ, f32 *newX,
                     f32 *newY, f32 *newZ, f32 *radii, s8 *surfaces, f32 scale) {
    Plane *plane;
    CollisionFacet *facet;
    s32 i;
    s32 j;
    s32 k;
    u32 again;
    s32 tries;
    s32 inside;
    s32 bit;
    s32 result;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    f32 oldDist;
    f32 newDist;
    f32 t;
    f32 radius;
    f32 x;
    f32 y;
    f32 z;
    f32 px;
    f32 py;
    f32 pz;
    f32 startX;
    f32 startY;
    f32 startZ;

    result = 0;
    bit = 1;
    for (i = 0; i < count; i++) {
        x = newX[i];
        y = newY[i];
        z = newZ[i];
        radius = radii[i] * scale;
        startX = oldX[i];
        startY = oldY[i];
        startZ = oldZ[i];
        tries = 0;
        do {
            again = FALSE;
            for (j = 0; j < model->numberOfFacets; j++) {
                facet = &model->facets[j];
                plane = &model->planes[facet->plane];
                a = plane->a;
                b = plane->b;
                c = plane->c;
                d = plane->d;
                oldDist = a * startX + b * startY + c * startZ + d - radius;
                newDist = a * x + b * y + c * z + d;
                newDist -= radius;
                if (oldDist >= -0.1 && newDist < -0.1) {
                    px = x - startX;
                    py = y - startY;
                    pz = z - startZ;
                    if (oldDist != newDist) {
                        t = oldDist / (oldDist - newDist);
                    } else {
                        t = 0.0f;
                    }
                    px = px * t + startX;
                    py = py * t + startY;
                    pz = pz * t + startZ;
                    inside = TRUE;
                    for (k = 0; k < 3 && inside == TRUE; k++) {
                        plane = &model->planes[facet->edges[k]];
                        if (plane->a * px + plane->b * py + plane->c * pz + plane->d > 4.0f) {
                            inside = FALSE;
                        }
                    }
                    if (inside) {
                        again = TRUE;
                        if (b > 0.707) {
                            y = (radius - (a * x + c * z + d)) / b;
                        } else {
                            x -= newDist * a;
                            y -= newDist * b;
                            z -= newDist * c;
                        }
                        tries++;
                        if (tries > 10) {
                            x = startX;
                            y = startY;
                            z = startZ;
                            again = FALSE;
                        }
                        surfaces[i] = 0;
                        newX[i] = x;
                        newY[i] = y;
                        newZ[i] = z;
                        j = model->numberOfFacets;
                    }
                }
            }
        } while (again);
        if (tries > 0) {
            (*hits)++;
            result |= bit;
        }
        bit <<= 1;
    }
    return result;
}
