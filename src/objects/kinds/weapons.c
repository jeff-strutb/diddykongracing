/* weapons.c: the rockets, the traps a racer drops and what bursts.
 */
#include "racepath.h"
#include "kinds.h"

#define SOUND_EXPLOSION 17
#define SOUND_ROCKET_HOMING 310
#define SOUND_ROCKET 311
#define SOUND_BUBBLE 338
#define SOUND_BUBBLE_BURSTS 341

#define RUMBLE_ROCKET 9
#define RUMBLE_TRAP 13
#define ROCKET_SOUNDS 8                 /* no more at one time */
#define NO_WATER -10000.0f
#define QUARTER_TURN 0x4000
#define SHARP_TURN 0x6000               /* it has passed what it flew at */

extern s32 osTvType;                  /* the television's kind: 0 is PAL */
extern s32 gRocketSounds;

void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
void mtxFromTransform(MtxF m, Transform *trans);
void hitListGather(s32 count, f32 *from, f32 *to, s32 vehicle);
s32 hitListMovePoints(f32 *from, f32 *to, f32 *radii, s8 *surfaces, s32 count, s32 *hits);
s32 hitGetNormal(f32 *x, f32 *y, f32 *z);
s32 blockWaterHeight(Object *obj, f32 *height, Vec3f *normal, s32 kind);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
s32 checkpointCount(void);
Object **racersGetByPlayer(s32 *count);
s32 checkpointPassed(s32 checkpoint, Object *obj, f32 x, f32 y, f32 z, f32 *across, u8 *path);
s32 checkpointCurve(Object *obj, s32 checkpoint, u8 path, s32 offsetX, s32 offsetY, f32 across, f32 *x, f32 *y,
                  f32 *z);
Object *objectSpawn(void *entry, s32 flags);
void objectFree(Object *obj);
s32 ticksForTv(s32 frames);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 sqrtf(f32 x);
u16 soundGetRange(u16 soundId);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void soundPointMove(void *handle, f32 x, f32 y, f32 z);
void soundPointStop(void *handle);
void rumbleStart(s16 player, u8 effect);
void emittersUpdate(Object *obj, s32 updateRate);
s32 menuPlayerCount(void);

void rocketUpdate(Object *obj, s32 updateRate);
void rocketFlyStraight(Object *obj, s32 updateRate, WeaponState *weapon);
void rocketFlyHoming(Object *obj, s32 updateRate, WeaponState *weapon);
void rocketUpdateSound(Object *obj, WeaponState *weapon, u16 soundId);
void trapUpdate(Object *obj, s32 updateRate);

/* @implements 0x8003E5C8 us weaponInit
   WHAT IT DOES: sets up a weapon
   HOW: it lasts 480 frames; who fires it fills in the rest
   WAITS: no
   entry: the object, its entry; exit: prop0 is the time left */
void weaponInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 24;
    obj->interaction->weight = 0;
    obj->prop0.i = ticksForTv(480);
    obj->prop1.i = 0;
}

/* @implements 0x8003E630 us weaponUpdate
   WHAT IT DOES: a weapon's frame
   HOW: by its type: rockets fly, traps lie
   WAITS: no
   entry: the object, the frame's ticks; exit: the object */
void weaponUpdate(Object *obj, s32 updateRate) {
    WeaponState *weapon;

    weapon = obj->data.any;
    switch (weapon->type) {
        case WEAPON_ROCKET_HOMING:
        case WEAPON_ROCKET:
            rocketUpdate(obj, updateRate);
            break;
        case WEAPON_TRIPMINE:
        case WEAPON_OIL_SLICK:
        case WEAPON_BUBBLE:
        case 11:
            trapUpdate(obj, updateRate);
            break;
    }
}

/* @implements 0x8003E694 us rocketUpdate
   WHAT IT DOES: flies a rocket, and bursts it on a wall, a racer or when its time is up
   HOW: turns its speed into its own direction; the time is set to 0 when it was stopped short
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's hit */
void rocketUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;
    Racer *owner;
    WeaponState *weapon;
    Object *flame;
    f32 place[3];
    f32 radius;
    f32 updateRateF;
    f32 oldX;
    f32 oldY;
    f32 oldZ;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 hit;
    s32 reach;
    s32 checkpoints;
    s32 age;
    s8 surface;
    MtxF mtx;
    Transform trans;

    obj->interaction->flags |= 0x100;
    weapon = obj->data.any;
    oldX = obj->trans.x;
    oldY = obj->trans.y;
    oldZ = obj->trans.z;
    trans.yaw = obj->trans.yaw;
    trans.pitch = obj->trans.pitch;
    trans.roll = 0;
    trans.x = 0.0f;
    trans.y = 0.0f;
    trans.z = 0.0f;
    trans.scale = 1.0f;
    mtxFromTransform(mtx, &trans);
    guMtxXFMF(mtx, 0.0f, 0.0f, weapon->speed, &obj->velX, &obj->velY, &obj->velZ);
    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    place[0] = obj->trans.x + obj->velX * updateRateF;
    place[1] = obj->trans.y + obj->velY * updateRateF;
    place[2] = obj->trans.z + obj->velZ * updateRateF;
    if (weapon->type != WEAPON_ROCKET_THROUGH) {
        radius = 16.0f;
        hitListGather(1, &obj->trans.x, place, -1);
        hit = 0;
        surface = -1;
        hitListMovePoints(&obj->trans.x, place, &radius, &surface, 1, &hit);
        if (hit > 0 && hitGetNormal(&dx, &dy, &dz)) {
            obj->prop0.i = 0;
        }
    }
    dx = place[0] - oldX;
    dy = place[1] - oldY;
    dz = place[2] - oldZ;
    if (objectMove(obj, dx, dy, dz)) {
        obj->prop0.i = 0;
    }
    dx = (dx * dx + dz * dz) / updateRateF;
    dz = weapon->speed * weapon->speed / 2;
    if (dx < dz) {
        obj->prop0.i = 0;
    }
    if (weapon->type == WEAPON_ROCKET_HOMING) {
        checkpoints = checkpointCount();
        if (checkpoints > 0) {
            if (checkpointPassed(weapon->checkpoint, obj, oldX, oldY, oldZ, &weapon->across, (u8 *) &surface) == 0) {
                weapon->checkpoint++;
                if (weapon->checkpoint >= checkpoints) {
                    weapon->checkpoint = 0;
                }
            }
        } else {
            weapon->checkpoint = -1;
        }
    }
    if (weapon->type == WEAPON_ROCKET_HOMING) {
        rocketFlyHoming(obj, updateRate, weapon);
    } else {
        rocketFlyStraight(obj, updateRate, weapon);
    }
    if (obj->interaction->obj != NULL) {
        racerObj = obj->interaction->obj;
        if (racerObj != weapon->owner || (obj->prop0.i < ticksForTv(450) && obj->prop0.i != 0)) {
            switch (weapon->type) {
                case WEAPON_ROCKET_HOMING:
                    if (racerObj == weapon->target) {
                        reach = 75;
                    } else {
                        reach = 20;
                    }
                    break;
                default:
                    reach = 60;
                    break;
            }
            if (obj->interaction->distance < reach) {
                if (racerObj->header->behaviorId == KIND_RACER) {
                    racer = racerObj->data.racer;
                    racer->hitKind = 1;
                    owner = weapon->owner->data.racer;
                    if (racer->playerIndex != -1 || owner->playerIndex != -1) {
                        owner->eventFlags |= 2;
                    }
                    if (racer->finished == 0) {
                        rumbleStart(racer->playerIndex, RUMBLE_ROCKET);
                    }
                }
                explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION, 1.0f, 1);
                objectFree(obj);
                return;
            }
        }
    }
    obj->prop1.i += updateRate;
    if (obj->attach != NULL) {
        flame = obj->attach->objects[0];
        age = obj->prop1.i;
        if (age < 8) {
            flame->trans.scale = age * 0.5f;
        } else if (age < 16) {
            flame->trans.scale = 4.0f - (age - 8) * 0.25f;
        } else {
            flame->trans.scale = mathSinf(age << 12) * 0.25f + 2.0f;
        }
    }
    obj->prop0.i -= updateRate;
    if (obj->prop0.i < 0) {
        explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION, 1.0f, 1);
        objectFree(obj);
    }
}

/* @implements 0x8003EC14 us rocketFlyStraight
   WHAT IT DOES: a rocket without a target flies on, and turns to the first racer that is near
   HOW: it points at him anew each frame; a turn too sharp means that it has passed him, and counts
   as a hit
   WAITS: no
   entry: the object, the frame's ticks, the weapon; exit: the object's angles */
void rocketFlyStraight(Object *obj, s32 updateRate, WeaponState *weapon) {
    Object *racerObj;
    f32 distance;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 yaw;
    s32 turn;

    if (obj->interaction->distance < 80 || weapon->homingOn != NULL) {
        racerObj = obj->interaction->obj;
        if (racerObj != NULL && racerObj != weapon->owner && racerObj->behaviorId == KIND_RACER) {
            weapon->homingOn = racerObj;
        }
    }
    if (weapon->homingOn != NULL) {
        racerObj = weapon->homingOn;
        dx = racerObj->trans.x - obj->trans.x;
        dy = racerObj->trans.y - obj->trans.y;
        dz = racerObj->trans.z - obj->trans.z;
        distance = sqrtf(dx * dx + dy * dy + dz * dz);
        if (distance > 0.0f) {
            weapon->speed = -25.0f;
            yaw = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
            turn = yaw - (obj->trans.yaw & 0xFFFF);
            WRAP_ANGLE(turn);
            if (turn > SHARP_TURN || turn < -SHARP_TURN) {
                obj->interaction->obj = racerObj;
                obj->interaction->distance = 1;
            }
            obj->trans.pitch = mathAtan2f(dy, distance);
            obj->trans.yaw = yaw;
        }
    }
    rocketUpdateSound(obj, weapon, SOUND_ROCKET);
}

/* @implements 0x8003EDD8 us rocketFlyHoming
   WHAT IT DOES: steers a rocket along the track to its target
   HOW: far away it turns a little to the way between the checkpoints, near by it points at him; a
   target far above or below is given up
   WAITS: no
   entry: the object, the frame's ticks, the weapon; exit: the object's angles */
void rocketFlyHoming(Object *obj, s32 updateRate, WeaponState *weapon) {
    Object *target;
    Racer *racer;
    f32 distance;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 high;
    s32 onTrack;
    s32 yaw;
    s32 pitch;
    s32 turn;
    s32 shift;

    if (weapon->target != NULL) {
        target = weapon->target;
        racer = target->data.racer;
        weapon->offsetX = racer->pathSide >> 1;
        weapon->offsetY = racer->pathHeight >> 1;
        dx = target->trans.x - obj->trans.x;
        dy = target->trans.y - obj->trans.y;
        dz = target->trans.z - obj->trans.z;
        distance = dx * dx + dz * dz;
        high = dy * dy;
        if (distance < 10000.0 && high > 10000.0) {
            weapon->target = NULL;
            return;
        }
        distance = sqrtf(distance + high);
        if (distance > 300.0f && weapon->checkpoint != -1 && weapon->homingOn == NULL) {
            onTrack = checkpointCurve(obj, weapon->checkpoint, racer->onBranch, weapon->offsetX, weapon->offsetY,
                                    weapon->across, &dx, &dy, &dz);
            pitch = mathAtan2f(dy, 500.0f) & 0xFFFF;
            shift = 3;
        } else {
            weapon->homingOn = target;
            weapon->speed = -25.0f;
            onTrack = FALSE;
        }
        yaw = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
        turn = yaw - (obj->trans.yaw & 0xFFFF);
        WRAP_ANGLE(turn);
        if (onTrack) {
            obj->trans.yaw += (turn * updateRate) >> shift;
            turn = pitch - (obj->trans.pitch & 0xFFFF);
            WRAP_ANGLE(turn);
            obj->trans.pitch += (turn * updateRate) >> shift;
        } else {
            if (turn > SHARP_TURN || turn < -SHARP_TURN) {
                obj->interaction->obj = target;
                obj->interaction->distance = 1;
            }
            obj->trans.pitch = mathAtan2f(dy, distance) & 0xFFFF;
            obj->trans.yaw = yaw;
        }
    }
    rocketUpdateSound(obj, weapon, SOUND_ROCKET_HOMING);
    if (menuPlayerCount() < 3) {
        obj->particleFlags |= 1;
        emittersUpdate(obj, updateRate);
    }
}

/* @implements 0x8003F0D0 us rocketSoundsReset
   WHAT IT DOES: forgets the rockets that sound
   HOW: clears their number
   WAITS: no
   entry: nothing; exit: gRocketSounds */
void rocketSoundsReset(void) {
    gRocketSounds = 0;
}

/* @implements 0x8003F0DC us rocketSoundsRemove
   WHAT IT DOES: counts one sounding rocket less
   HOW: called when a rocket is taken away with its sound
   WAITS: no
   entry: nothing; exit: gRocketSounds */
void rocketSoundsRemove(void) {
    gRocketSounds--;
}

/* @implements 0x8003F0F8 us rocketUpdateSound
   WHAT IT DOES: a rocket's sound while a player other than its owner can hear it
   HOW: starts it, moves it along or stops it; eight sound at one time
   WAITS: no
   entry: the object, the weapon, the sound; exit: the weapon's sound */
void rocketUpdateSound(Object *obj, WeaponState *weapon, u16 soundId) {
    Object **racers;
    Object *racerObj;
    s32 i;
    s32 count;
    s32 isHeard;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;

    isHeard = FALSE;
    racers = racersGetByPlayer(&count);
    for (i = 0; i < count; i++) {
        racerObj = racers[i];
        if (weapon->owner != racers[i] && racerObj->data.racer->playerIndex != -1) {
            dx = racerObj->trans.x - obj->trans.x;
            dy = racerObj->trans.y - obj->trans.y;
            dz = racerObj->trans.z - obj->trans.z;
            distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (distance <= soundGetRange(soundId)) {
                isHeard = TRUE;
            }
        }
    }
    if (isHeard) {
        if (weapon->sound == NULL) {
            if (gRocketSounds < ROCKET_SOUNDS) {
                soundPointPlay(soundId, obj->trans.x, obj->trans.y, obj->trans.z, 1, &weapon->sound);
                gRocketSounds++;
            }
        } else {
            soundPointMove(weapon->sound, obj->trans.x, obj->trans.y, obj->trans.z);
        }
    } else if (weapon->sound != NULL) {
        soundPointStop(weapon->sound);
        weapon->sound = NULL;
        gRocketSounds--;
    }
}

/* @implements 0x8003F2E8 us trapUpdate
   WHAT IT DOES: a mine, a slick or a bubble: falls to the ground, lies and catches who comes near
   HOW: a slick grows, a bubble goes with the racer it caught for 120 ticks; the time runs out at
   -1320 frames
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's hit */
void trapUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;
    Racer *owner;
    f32 place[3];
    f32 radius;
    f32 updateRateF;
    s32 hit;
    s32 reach;
    s8 surface;
    WeaponState *weapon;
    TrapProps *props;

    props = (TrapProps *) &obj->prop0;
    weapon = obj->data.any;
    owner = weapon->owner->data.racer;
    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    if (props->state == 0) {
        place[0] = obj->trans.x + obj->velX * updateRateF;
        place[1] = obj->trans.y + obj->velY * updateRateF;
        place[2] = obj->trans.z + obj->velZ * updateRateF;
        radius = 9.0f;
        hitListGather(1, &obj->trans.x, place, -1);
        hit = 0;
        surface = -1;
        hitListMovePoints(&obj->trans.x, place, &radius, &surface, 1, &hit);
        obj->velX = (place[0] - obj->trans.x) / updateRateF;
        obj->velY = (place[1] - obj->trans.y) / updateRateF;
        obj->velZ = (place[2] - obj->trans.z) / updateRateF;
        obj->trans.x = place[0];
        obj->trans.y = place[1];
        obj->trans.z = place[2];
        if (hit != 0 || owner->vehicle == 2) {
            obj->velX = 0.0f;
            obj->velZ = 0.0f;
            props->state = 1;
            props->count = 0;
            props->size = 0;
            if (weapon->type == WEAPON_BUBBLE) {
                obj->trans.y += 16.0f;
            }
        }
        radius = NO_WATER;
        if (blockWaterHeight(obj, &radius, NULL, 1) && obj->trans.y < radius) {
            props->state = 1;
            *(s8 *) &props->count = 1;
            props->size = 0;
            if (weapon->type == WEAPON_BUBBLE) {
                obj->trans.y += 16.0f;
            }
        }
    }
    if (weapon->type == WEAPON_OIL_SLICK && props->state != 0) {
        if (props->state == 1) {
            props->size += updateRate;
            if (props->size > 12) {
                props->size = 12;
            }
        } else {
            props->size -= updateRate;
            if (props->size <= 0) {
                props->size = 1;
                objectFree(obj);
            }
        }
        if (owner->vehicle != 2) {
            if (props->count != 0) {
                obj->waterEffect->scale = props->size * 0.6f;
            } else {
                obj->shadow->scale = props->size * 0.6f;
            }
            obj->trans.flags |= 0x1000;
        }
    }
    if (weapon->type == WEAPON_BUBBLE) {
        if (weapon->target != NULL) {
            obj->trans.x = 0.0f;
            obj->trans.y = 0.0f;
            obj->trans.z = 0.0f;
            objectMoveAnywhere();
            objectMove(obj, weapon->target->trans.x, weapon->target->trans.y, weapon->target->trans.z);
        }
        if (props->state == 1 || props->state == 2) {
            props->size += updateRate;
            if (props->size > 20) {
                props->size = 20;
            }
        }
        if (props->state == 2) {
            props->count += updateRate;
            if (props->count > 120) {
                props->state = 3;
                if (weapon->sound != NULL) {
                    soundPointStop(weapon->sound);
                    weapon->sound = NULL;
                }
                soundPointPlay(SOUND_BUBBLE_BURSTS, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            }
        }
        if (props->state == 3) {
            obj->particleFlags = 1;
            emittersUpdate(obj, updateRate);
            obj->trans.flags |= OBJECT_HIDDEN;
            props->size -= updateRate;
            if (props->size <= 0) {
                props->size = 1;
                objectFree(obj);
            }
        }
        if (props->state != 0) {
            obj->trans.scale = props->size * 0.075f;
        }
        obj->animFrame += updateRate * 16;
    }
    if (props->state < 2) {
        reach = 60;
        if (owner->vehicle != 2) {
            reach = 34;
            obj->velY -= 2.0;
            obj->velX -= obj->velX / 8;
            obj->velZ -= obj->velZ / 8;
        } else {
            obj->velY = 0.0f;
            obj->animFrame += updateRate * 8;
        }
        if (weapon->type == WEAPON_BUBBLE || weapon->type == WEAPON_OIL_SLICK) {
            reach += reach >> 1;
        }
        if ((racerObj = obj->interaction->obj) != NULL) {
            if (weapon->owner != obj->interaction->obj || props->time < ticksForTv(450)) {
                if (obj->interaction->distance < reach) {
                    racerObj = obj->interaction->obj;
                    if (racerObj->header->behaviorId == KIND_RACER) {
                        racer = racerObj->data.racer;
                        racer->hitKind = 1;
                        if (weapon->type == WEAPON_TRIPMINE) {
                            explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION,
                                          1.0f, 1);
                        } else if (weapon->type == WEAPON_BUBBLE) {
                            if (racer->shieldTime > 0 && racer->shieldKind >= 3) {
                                props->state = 3;
                                soundPointPlay(SOUND_BUBBLE_BURSTS, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                            } else {
                                weapon->target = racerObj;
                                soundPointPlay(SOUND_BUBBLE, racerObj->trans.x, racerObj->trans.y, racerObj->trans.z, 4,
                                              &weapon->sound);
                                racer->hitKind = 6;
                                props->state = 2;
                                props->count = 0;
                            }
                        } else if (weapon->type == WEAPON_OIL_SLICK) {
                            racer->hitKind = 2;
                            props->state = 2;
                        }
                        if (racer->finished == 0) {
                            rumbleStart(racer->playerIndex, RUMBLE_TRAP);
                        }
                        owner = weapon->owner->data.racer;
                        if (racer->playerIndex != -1 || owner->playerIndex != -1) {
                            owner->eventFlags |= 2;
                        }
                        if (weapon->type != WEAPON_OIL_SLICK && weapon->type != WEAPON_BUBBLE) {
                            objectFree(obj);
                            return;
                        }
                    }
                }
            }
        }
        props->time -= updateRate;
        if (props->state < 2) {
            if (props->time < ticksForTv(-1320)) {
                if (weapon->type == WEAPON_OIL_SLICK) {
                    props->state = 2;
                } else if (weapon->type == WEAPON_BUBBLE) {
                    props->state = 3;
                    soundPointPlay(SOUND_BUBBLE_BURSTS, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                } else {
                    explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, SOUND_EXPLOSION, 1.0f, 1);
                    objectFree(obj);
                }
            }
        }
    }
}

/* @implements 0x8003FC44 us explosionMake
   WHAT IT DOES: makes an explosion or a puff of smoke
   HOW: an object of its own, 36 over the place
   WAITS: no
   entry: the place, the object's number, the sound or 0, the size, its setting; exit: a new object */
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 setting) {
    ExplosionEntry entry;
    Object *obj;

    entry.common.x = x;
    entry.common.y = (s16) y + 36;
    entry.common.z = z;
    entry.common.size = sizeof(ExplosionEntry);
    entry.common.objectId = objectId;
    entry.setting = setting;
    obj = objectSpawn(&entry, 1);
    if (obj != NULL) {
        obj->entry = NULL;
        obj->velX = 0.0f;
        obj->velY = 0.0f;
        obj->velZ = 0.0f;
        obj->trans.scale = obj->trans.scale * 3.5 * scale;
    }
    if (soundId != 0) {
        soundPointPlay(soundId, x, y, z, 4, NULL);
    }
}
