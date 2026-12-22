/* lasers.c: what shoots at the racers: a boss's own shots, the laser guns beside the track and the
 * bolts they fire.
 */
#include "kinds.h"

#define SOUND_LASER 307
#define SOUND_SHOT_GONE 341
#define SOUND_SHOT_HIT 586
#define SOUND_EXPLOSION 17

extern s32 osTvType;                  /* the console's television: 0 is PAL */

void soundStop(void *sound);
void soundPlay(u16 soundId, void **handle);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
s32 surfaceFindWater(f32 y, f32 *height, Vec3f *normal);
void hitListGather(s32 count, f32 *from, f32 *to, s32 flags);
s32 hitListMovePoints(f32 *from, f32 *to, f32 *radius, s8 *surface, s32 count, s32 *hit);
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 flag);
void mtxFromTransform(MtxF mtx, Transform *trans);
s32 mathAtan2f(f32 x, f32 z);
void emittersUpdate(Object *obj, s32 updateRate);
f32 sqrtf(f32 x);
void guMtxXFMF(MtxF mtx, f32 x, f32 y, f32 z, f32 *outX, f32 *outY, f32 *outZ);

/* @implements 0x80033F44 us shotInit
   WHAT IT DOES: sets up how a boss's shot is touched
   HOW: only the distance to it is wanted
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void shotInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
}

/* @implements 0x80033F60 us shotLoop
   WHAT IT DOES: flies a boss's shot at its target and hits the racers near it
   HOW: a tenth of the way on each axis, 10 at most, and an eighth of the change each frame. The
   first kind blows up on the player it meets or shrinks away when its time is up; the second slows
   the player down, takes it for its next target and waits a second. With a negative time the
   second kind stays at its target
   WAITS: no
   entry: the object (prop0: the target, prop1: time), frames; exit: moved, or freed */
void shotLoop(Object *obj, s32 updateRate) {
    Object *target;
    Racer *racer;
    f32 rate;
    s32 unused;                         /* the frame has room for this and the eight below */
    ShotData *shot;
    f32 speed;
    s32 unused2[8];
    f32 height;

    target = obj->prop0.p;
    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    if (obj->behaviorId == KIND_SHOT_SEEKING && obj->prop1.i < 0) {
        obj->trans.x = 0.0f;
        obj->trans.y = 0.0f;
        obj->trans.z = 0.0f;
        objectMoveAnywhere();
        objectMove(obj, target->trans.x, target->trans.y, target->trans.z);
    } else {
        speed = (target->trans.x - obj->trans.x) * 0.1;
        if (speed > 10.0) {
            speed = 10.0f;
        }
        if (speed < -10.0) {
            speed = -10.0f;
        }
        obj->velX += (speed - obj->velX) * 0.125 * rate;
        speed = (target->trans.y - obj->trans.y) * 0.1;
        if (speed > 10.0) {
            speed = 10.0f;
        }
        if (speed < -10.0) {
            speed = -10.0f;
        }
        obj->velY += (speed - obj->velY) * 0.125 * rate;
        speed = (target->trans.z - obj->trans.z) * 0.1;
        if (speed > 10.0) {
            speed = 10.0f;
        }
        if (speed < -10.0) {
            speed = -10.0f;
        }
        obj->velZ += (speed - obj->velZ) * 0.125 * rate;
        if (sqrtf(obj->velX * obj->velX + obj->velZ * obj->velZ) > 0.5) {
            obj->trans.yaw = mathAtan2f(obj->velX, obj->velZ);
            obj->trans.pitch -= updateRate << 9;
        }
        objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
        if (obj->objectId == OBJECT_SHOT_ON_GROUND) {
            if (surfaceFindWater(obj->trans.y, &height, NULL)) {
                obj->trans.y = height;
            }
        }
    }
    obj->animFrame += updateRate * 10;
    shot = obj->data.any;
    if (obj->interaction->obj != NULL && obj->interaction->distance < 60) {
        target = obj->interaction->obj;
        if (target->header->behaviorId == KIND_RACER) {
            racer = target->data.racer;
            if (racer->playerIndex != -1) {
                if (obj->behaviorId == KIND_SHOT_ONCE) {
                    racer->hitKind = 1;
                    obj->prop1.i = 20;
                    explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION,
                                  1.0f, 1);
                    objectFree(obj);
                } else if (obj->prop1.i > 0) {
                    racer->slowTime = 60;
                    obj->prop1.i = -60;
                    obj->prop0.p = target;
                    soundPlay(SOUND_SHOT_HIT, &shot->sound);
                }
            }
        }
    }
    if (obj->behaviorId == KIND_SHOT_ONCE) {
        obj->particleFlags = 1;
        emittersUpdate(obj, updateRate);
        obj->prop1.i -= updateRate;
        if (obj->prop1.i < 0) {
            if (obj->objectId == OBJECT_SHOT_ON_GROUND) {
                objectFree(obj);
                explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION, 1.0f,
                              1);
            }
            obj->trans.scale *= 0.9;
            if (obj->trans.scale < 0.5) {
                objectFree(obj);
            }
        }
    } else {
        if (obj->prop1.i < 0) {
            obj->prop1.i += updateRate;
            if (obj->prop1.i >= 0) {
                obj->prop1.i = 0;
            }
        } else {
            obj->prop1.i -= updateRate;
            if (obj->prop1.i <= 0) {
                obj->prop1.i = 0;
            }
        }
        if (obj->prop1.i == 0) {
            if (shot->sound != NULL) {
                soundStop(shot->sound);
            }
            soundPointPlay(SOUND_SHOT_GONE, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            objectFree(obj);
        }
    }
}

/* @implements 0x80034530 us laserGunInit
   WHAT IT DOES: sets a laser gun up
   HOW: copies the entry; the first bolt comes after one delay
   WAITS: no
   entry: the object, its entry; exit: the gun's data, yaw and pitch */
void laserGunInit(Object *obj, LaserGunEntry *entry) {
    LaserGun *gun;

    obj->interaction->flags = HIT_FAR | HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    gun = obj->data.any;
    gun->aims = entry->aims;
    gun->delay = entry->delay;
    gun->boltTime = entry->boltTime;
    gun->range = entry->range;
    gun->timer = gun->delay;
    obj->trans.yaw = (entry->yaw & 0xFF) << 8;
    obj->trans.pitch = (entry->pitch & 0xFF) << 8;
}

/* @implements 0x800345A0 us laserGunLoop
   WHAT IT DOES: fires a bolt each time the delay is over and somebody is in range
   HOW: an aiming gun turns to the racer first; its bolts are slower (30 against 45)
   WAITS: no
   entry: the object, frames; exit: the gun's timer and turn, a new bolt with its speed */
void laserGunLoop(Object *obj, s32 updateRate) {
    LaserGun *gun;
    Object *bolt;
    Object *hit;
    Transform trans;
    MtxF mtx;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 unused;                         /* the frame has room for it */
    ObjectEntry entry;

    gun = obj->data.any;
    if (gun->timer > 0) {
        gun->timer -= updateRate;
    } else if (gun->range >= obj->interaction->distance) {
        if (gun->aims != 0) {
            hit = obj->interaction->obj;
            if (hit != NULL && hit->behaviorId == KIND_RACER) {
                dx = obj->trans.x - hit->trans.x;
                dy = obj->trans.y - hit->trans.y;
                dz = obj->trans.z - hit->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (distance > 10.0f) {
                    dx /= distance;
                    dy /= distance;
                    dz /= distance;
                    obj->trans.yaw = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
                    obj->trans.pitch = mathAtan2f(dy, 1.0f) & 0xFFFF;
                }
            }
        }
        gun->timer = gun->delay;
        entry.x = obj->trans.x;
        entry.y = obj->trans.y;
        entry.z = obj->trans.z;
        entry.size = sizeof(ObjectEntry);
        entry.objectId = OBJECT_LASER_BOLT;
        soundPointPlay(SOUND_LASER, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
        bolt = objectSpawn(&entry, 1);
        if (bolt != NULL) {
            bolt->entry = NULL;
            bolt->trans.yaw = obj->trans.yaw;
            bolt->trans.pitch = obj->trans.pitch;
            bolt->prop0.i = gun->boltTime;
            bolt->prop1.p = gun;
            trans.x = 0.0f;
            trans.y = 0.0f;
            trans.z = 0.0f;
            trans.scale = 1.0f;
            trans.yaw = obj->trans.yaw;
            trans.pitch = obj->trans.pitch;
            trans.roll = 0;
            mtxFromTransform(mtx, &trans);
            dx = 30.0f;
            if (gun->aims == 0) {
                dx = 45.0f;
            }
            guMtxXFMF(mtx, 0.0f, 0.0f, dx, &bolt->velX, &bolt->velY, &bolt->velZ);
        }
    }
}

/* @implements 0x80034844 us laserBoltInit
   WHAT IT DOES: sets up how a bolt is touched
   HOW: only the distance to it is wanted
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void laserBoltInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
}

/* @implements 0x80034860 us laserBoltLoop
   WHAT IT DOES: flies a bolt until it meets the ground, a racer or the end of its time
   HOW: the way is tested against the level first and cut where it meets a face; a player that is
   hit spins, and the gun waits three seconds
   WAITS: no
   entry: the object (prop0: time, prop1: its gun or NULL), frames; exit: moved, or freed */
void laserBoltLoop(Object *obj, s32 updateRate) {
    f32 rate;
    ObjectInteraction *interaction;
    Racer *racer;
    LaserGun *gun;
    s8 gone;
    s8 surface;
    f32 pos[3];
    f32 radius;
    s32 hit;

    gone = FALSE;
    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    pos[0] = obj->trans.x + obj->velX * rate;
    pos[1] = obj->trans.y + obj->velY * rate;
    pos[2] = obj->trans.z + obj->velZ * rate;
    radius = 9.0f;
    hitListGather(1, &obj->trans.x, pos, -1);
    hit = 0;
    hitListMovePoints(&obj->trans.x, pos, &radius, &surface, 1, &hit);
    if (hit != 0) {
        obj->velX = (pos[0] - obj->trans.x) / rate;
        obj->velY = (pos[1] - obj->trans.y) / rate;
        obj->velZ = (pos[2] - obj->trans.z) / rate;
    }
    objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
    if (hit != 0) {
        explosionMake(obj->trans.x, obj->trans.y - 36.0f, obj->trans.z, OBJECT_EXPLOSION, 0, 0.2f, 0);
        gone = TRUE;
    }
    if (obj->prop0.i > 0) {
        obj->prop0.i -= updateRate;
    } else {
        gone = TRUE;
    }
    interaction = obj->interaction;
    if (interaction->distance < 80) {
        if (interaction->obj != NULL && interaction->obj->behaviorId == KIND_RACER) {
            racer = interaction->obj->data.racer;
            if (racer->playerIndex != -1) {
                racer->hitKind = 1;
            }
            gun = obj->prop1.p;
            if (gun != NULL) {
                gun->timer = 180;
            }
            gone = TRUE;
            explosionMake(obj->trans.x, obj->trans.y - 36.0f, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION,
                          0.5f, 0);
        }
    }
    if (gone) {
        objectFree(obj);
    }
}
