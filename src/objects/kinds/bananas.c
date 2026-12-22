/* bananas.c: the banana, the point that makes a new one, and the box of a challenge that sucks a
 * racer's bananas in one by one.
 */
#include "kinds.h"

#define SOUND_BANANA 34
#define VOICE_ALL_BANANAS 123           /* and the character's number */
#define OBJECT_BANANA 83
#define OBJECT_FLYING_BANANA 97

#define BANANA_TAKEN -1
#define BANANA_LIES 0
#define BANANA_FALLS 1

#define MAX_BANANAS 10
#define CHEAT_NO_BANANAS 0x1000
#define COLLECT_BANANAS 65              /* the level's race type: bring ten home */
#define NO_WATER -10000.0f
#define SPAWN_TIME 1200

extern s32 osTvType;                  /* the television's kind: 0 is PAL */

Object *racerGet(s32 index);
Object *objectSpawn(void *entry, s32 flags);
void objectFree(Object *obj);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
void soundPlay(u16 soundId, void **handle);
void soundPlayAt(u16 soundId, f32 x, f32 y, f32 z, void **handle);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void soundPointStop(void *handle);
void emittersUpdate(Object *obj, s32 updateRate);
void hitListGather(s32 count, f32 *from, f32 *to, s32 vehicle);
s32 hitListMovePoints(f32 *from, f32 *to, f32 *radii, s8 *surfaces, s32 count, s32 *hits);
s32 blockWaterHeight(Object *obj, f32 *height, Vec3f *normal, s32 kind);
s32 levelGetType(void);
s32 menuActiveCodes(void);
s32 menuPlayerCount(void);

/* @implements 0x8003D038 us bananaThiefInit
   WHAT IT DOES: sets up the box that takes a player's bananas
   HOW: prop0 is the player, from 0
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void bananaThiefInit(Object *obj, BananaThiefEntry *entry) {
    obj->animFrame = 120;
    obj->prop0.i = (entry->player - 1) & 3;
}

/* @draft 0x8003D058 us bananaThiefUpdate
   WHAT IT DOES: takes the player's bananas one by one while he has any, once he was near
   HOW: every 8 ticks one leaves the racer and flies to the box
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's bananas, a new object */
void bananaThiefUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    s32 takesOne;
    Racer *racer;
    Object *banana;
    f32 dx;
    f32 dy;
    f32 dz;
    ObjectEntry entry;
    f32 speed;
    f32 value;                  /* a distance squared, then the time of the flight */

    racerObj = racerGet(obj->prop0.i);
    if (racerObj != NULL) {
        racer = racerObj->data.racer;
        takesOne = FALSE;
        if (racer->bananas != 0 && obj->prop1.i == 0) {
            dx = obj->trans.x - racerObj->trans.x;
            dy = obj->trans.y - racerObj->trans.y;
            dz = obj->trans.z - racerObj->trans.z;
            value = dx * dx + dy * dy + dz * dz;
            if (value < 50625.0f) {
                obj->prop1.i = 8;
                takesOne = TRUE;
            }
        }
        if (obj->prop1.i > 0) {
            obj->prop1.i -= updateRate;
            if (obj->prop1.i <= 0) {
                if (racer->bananas > 0) {
                    racer->bananas--;
                    if (racer->bananas != 0) {
                        takesOne = TRUE;
                    }
                    obj->prop1.i = 8;
                } else {
                    obj->prop1.i = 0;
                }
            }
        }
        if (takesOne) {
            entry.x = racerObj->trans.x;
            entry.y = (s16) racerObj->trans.y + 10;
            entry.z = racerObj->trans.z;
            entry.size = sizeof(ObjectEntry);
            entry.objectId = OBJECT_FLYING_BANANA;
            banana = objectSpawn(&entry, 1);
            if (banana != NULL) {
                banana->entry = NULL;
                speed = 10.0f;
                value = speed * 2 / 0.5;
                banana->velY = speed;
                banana->velX = (obj->trans.x - racerObj->trans.x) / value;
                banana->velZ = (obj->trans.z - racerObj->trans.z) / value;
                banana->prop1.p = racer;
                banana->prop0.i = value;
            }
        }
    }
}

/* @implements 0x8003D2AC us flyingBananaInit
   WHAT IT DOES: nothing
   HOW: who makes it sets it up
   WAITS: no
   entry: the object, its entry; exit: nothing */
void flyingBananaInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x8003D2B8 us flyingBananaUpdate
   WHAT IT DOES: a banana's flight from a racer to his box, where it counts
   HOW: falls by half a unit a tick; prop0 is the time of the flight, prop1 the racer; with ten
   there he has won
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's count */
void flyingBananaUpdate(Object *obj, s32 updateRate) {
    f32 updateRateF;
    Racer *racer;

    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    obj->velY -= 0.5 * updateRateF;
    objectMove(obj, obj->velX * updateRateF, obj->velY * updateRateF, obj->velZ * updateRateF);
    obj->prop0.i -= updateRate;
    if (obj->prop0.i <= 0) {
        racer = obj->prop1.p;
        racer->lap++;
        if (racer->lap >= MAX_BANANAS) {
            racer->finished = 1;
        }
        objectFree(obj);
        if (racer->playerIndex != -1) {
            soundPlay(SOUND_BANANA, NULL);
        }
    }
    obj->animFrame += updateRate * 8;
}

/* @implements 0x8003D3EC us bananaSpawnerInit
   WHAT IT DOES: sets up a point that makes bananas
   HOW: only its picture
   WAITS: no
   entry: the object, its entry; exit: animFrame */
void bananaSpawnerInit(Object *obj, ObjectEntry *entry) {
    obj->animFrame = 100;
}

/* @implements 0x8003D3FC us bananaSpawnerUpdate
   WHAT IT DOES: makes a banana, and 1200 ticks after it was taken the next
   HOW: prop0 is the time left, prop1 is set by the banana when it is taken
   WAITS: no
   entry: the object, the frame's ticks; exit: a new object */
void bananaSpawnerUpdate(Object *obj, s32 updateRate) {
    ObjectEntry entry;
    Object *banana;
    BananaState *state;

    if (obj->prop1.i != 0) {
        obj->prop0.i -= updateRate;
    }
    if (obj->prop0.i <= 0) {
        entry.x = obj->trans.x;
        entry.y = (s16) obj->trans.y - 3;
        entry.z = obj->trans.z;
        entry.size = sizeof(ObjectEntry);
        entry.objectId = OBJECT_BANANA;
        banana = objectSpawn(&entry, 1);
        obj->prop1.i = 1;
        if (banana != NULL) {
            banana->entry = NULL;
            state = banana->data.any;
            state->spawner = obj;
            explosionMake(obj->trans.x, obj->trans.y - 14.0f, obj->trans.z, OBJECT_EXPLOSION, SOUND_BANANA, 0.25f, 0);
            obj->prop1.i = 0;
        }
        obj->prop0.i = SPAWN_TIME;
    }
}

/* @implements 0x8003D534 us bananaInit
   WHAT IT DOES: sets up a banana, or takes it away when the cheat wants none
   HOW: it cannot be taken for 20 ticks
   WAITS: no
   entry: the object, its entry; exit: the object */
void bananaInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->prop1.h[0] = 20;
    obj->prop1.h[1] = 16;
    if (menuActiveCodes() & CHEAT_NO_BANANAS) {
        objectFree(obj);
    }
}

/* @implements 0x8003D5A0 us bananaUpdate
   WHAT IT DOES: a banana: turns, falls when it was dropped, and is taken by who comes near
   HOW: in the challenge where they are brought home nobody can hold more than two and the
   computer reaches farther
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's bananas */
void bananaUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;
    f32 place[3];
    f32 radius;
    f32 updateRateF;
    f32 velX;
    f32 velZ;
    s32 hit;
    s32 reach;
    s8 surface;
    BananaState *banana;
    BananaProps *props;
    void *oldSound;

    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    banana = obj->data.any;
    obj->animFrame += updateRate * 8;
    props = (BananaProps *) &obj->prop0;
    if (props->state == BANANA_TAKEN) {
        obj->trans.flags |= OBJECT_HIDDEN;
        props->fadeTime -= updateRate;
        obj->particleFlags = 1;
        emittersUpdate(obj, updateRate);
        if (props->fadeTime <= 0) {
            objectFree(obj);
        }
        return;
    }
    if (banana->timer > 0) {
        banana->timer -= updateRate;
    } else {
        banana->timer = 0;
        banana->bna_0 = 0;
    }
    if (props->state == BANANA_FALLS) {
        place[0] = obj->trans.x + obj->velX * updateRateF;
        place[1] = obj->trans.y + obj->velY * updateRateF;
        place[2] = obj->trans.z + obj->velZ * updateRateF;
        radius = 8.0f;
        hitListGather(1, &obj->trans.x, place, -1);
        hit = 0;
        hitListMovePoints(&obj->trans.x, place, &radius, &surface, 1, &hit);
        obj->velX = (place[0] - obj->trans.x) / updateRateF;
        obj->velY = (place[1] - obj->trans.y) / updateRateF;
        obj->velZ = (place[2] - obj->trans.z) / updateRateF;
        obj->trans.x = place[0];
        obj->trans.y = place[1];
        obj->trans.z = place[2];
        if (banana->vehicle != 2) {
            obj->velY -= 1.0;
            obj->velX *= 0.95;
            obj->velZ *= 0.95;
        } else {
            obj->velX = 0.0f;
            obj->velY = 0.0f;
            obj->velZ = 0.0f;
        }
        velX = obj->velX;
        if (velX < 0.0) {
            velX = -velX;
        }
        velZ = obj->velZ;
        if (velZ < 0.0) {
            velZ = -velZ;
        }
        if (hit > 0 && velX < 0.5 && velZ < 0.5) {
            props->state = BANANA_LIES;
        }
        radius = NO_WATER;
        if (blockWaterHeight(obj, &radius, NULL, 1)) {
            if (obj->trans.y < radius) {
                props->state = BANANA_LIES;
                obj->trans.y = radius;
            }
        }
    }
    reach = 70;
    if (banana->vehicle != 2) {
        reach = 55;
    }
    if (props->waitTime > 0) {
        props->waitTime -= updateRate;
    } else {
        props->waitTime = 0;
    }
    if (obj->interaction->distance < 120) {
        if (levelGetType() == COLLECT_BANANAS) {
            racerObj = obj->interaction->obj;
            if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
                racer = racerObj->data.racer;
                if (racer->playerIndex == -1) {
                    reach += 30;
                }
            }
        }
    }
    if (obj->interaction->distance < reach && props->waitTime == 0) {
        racerObj = obj->interaction->obj;
        if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (levelGetType() != COLLECT_BANANAS || racer->bananas < 2) {
                oldSound = racer->bananaSound;
                soundPointPlay(SOUND_BANANA, racerObj->trans.x, racerObj->trans.y, racerObj->trans.z, 4,
                              &racer->bananaSound);
                if (oldSound != NULL) {
                    soundPointStop(oldSound);
                }
                if (racer->playerIndex != -1 && racer->bananas == MAX_BANANAS - 1) {
                    soundPlayAt(racer->characterId + VOICE_ALL_BANANAS, racerObj->trans.x, racerObj->trans.y,
                                  racerObj->trans.z, NULL);
                }
                racer->bananas++;
                if (banana->spawner != NULL) {
                    banana->spawner->prop1.i = 1;
                }
                if (menuPlayerCount() >= 2) {
                    objectFree(obj);
                } else {
                    props->state = BANANA_TAKEN;
                    obj->particleFlags = 1;
                    emittersUpdate(obj, updateRate);
                }
            }
        }
    }
}
