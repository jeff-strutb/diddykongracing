/* eggs.c: the eggs of the egg challenge: a racer carries one off, drops it, and it hatches when it
 * has lain in his nest for ten seconds.
 */
#include "kinds.h"

/* surfaces an egg can land on */
#define SURFACE_EGG_START 5
#define SURFACE_EGG_NEST 6              /* the first of four, one for each racer */
#define SURFACE_EGG_NESTS_END 10

#define HATCH_TIME 600
#define EGGS_TO_WIN 3

extern s32 osTvType;                  /* the console's television: 0 is PAL */

Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
Object *racerGet(s32 player);
void hitListGather(s32 count, f32 *from, f32 *to, s32 flags);
s32 hitListMovePoints(f32 *from, f32 *to, f32 *radius, s8 *surface, s32 count, s32 *hit);
void mtxFromInverse(MtxF mtx, Transform *trans);
void guMtxXFMF(MtxF mtx, f32 x, f32 y, f32 z, f32 *outX, f32 *outY, f32 *outZ);

void eggTake(Object *obj, Egg *egg);

/* @implements 0x8003522C us eggInit
   WHAT IT DOES: sets up how an egg is touched
   HOW: only the distance to it is wanted
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void eggInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x80035260 us eggLoop
   WHAT IT DOES: lets an egg wait, fall, lie in a nest or hatch
   HOW: by its state. A falling egg slides along the level's faces and is freed where it cannot
   stay; in a nest it can be stolen again after a second; three hatched eggs finish the race
   WAITS: no
   entry: the object, frames; exit: the egg's state, the nest owner's eggsInNest (eggs in the nest)
   and lap (eggs hatched) */
void eggLoop(Object *obj, s32 updateRate) {
    Egg *egg;
    Object *racerObj;
    Racer *racer;
    f32 pos[3];
    f32 radius;
    f32 rate;
    s32 hit;
    s8 surface;

    egg = obj->data.any;
    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    switch (egg->state) {
        case EGG_FREE:
            eggTake(obj, egg);
            break;
        case EGG_FALLING:
            obj->trans.flags &= ~OBJECT_HIDDEN;
            pos[0] = obj->trans.x + obj->velX * rate;
            pos[1] = obj->trans.y + obj->velY * rate;
            pos[2] = obj->trans.z + obj->velZ * rate;
            radius = 9.0f;
            hitListGather(1, &obj->trans.x, pos, -1);
            hit = 0;
            surface = 0;
            hitListMovePoints(&obj->trans.x, pos, &radius, &surface, 1, &hit);
            obj->velX = (pos[0] - obj->trans.x) / rate;
            obj->velY = (pos[1] - obj->trans.y) / rate;
            obj->velZ = (pos[2] - obj->trans.z) / rate;
            obj->trans.x = pos[0];
            obj->trans.y = pos[1];
            obj->trans.z = pos[2];
            obj->velY -= 0.5;
            obj->velX *= 0.98;
            obj->velZ *= 0.98;
            obj->velY *= 0.95;
            if (obj->trans.y < -2000.0f ||
                (hit != 0 && (surface < SURFACE_EGG_START || surface >= SURFACE_EGG_NESTS_END))) {
                if (egg->creator != NULL) {
                    egg->creator->prop0.i = 0;
                }
                objectFree(obj);
            }
            if (hit != 0 && surface == SURFACE_EGG_START) {
                egg->state = EGG_FREE;
                obj->velX = 0.0f;
                obj->velZ = 0.0f;
            }
            if (hit != 0 && surface >= SURFACE_EGG_NEST && surface < SURFACE_EGG_NESTS_END) {
                egg->nest = surface - SURFACE_EGG_NEST;
                egg->state = EGG_IN_NEST;
                racerObj = racerGet(egg->nest);
                if (racerObj != NULL) {
                    racer = racerObj->data.racer;
                    racer->eggsInNest++;
                }
                egg->timer = HATCH_TIME;
                obj->velX = 0.0f;
                obj->velZ = 0.0f;
            }
            break;
        case EGG_IN_NEST:
            egg->timer -= updateRate;
            racerObj = racerGet(egg->nest);
            if (racerObj != NULL) {
                racer = racerObj->data.racer;
            }
            if (egg->timer <= 0) {
                if (racerObj != NULL) {
                    racer->lap++;
                }
                egg->state = EGG_HATCHED;
                egg->creator->prop0.i = 0;
            }
            if (egg->timer < HATCH_TIME - 60) {
                eggTake(obj, egg);
            }
            if (racerObj != NULL && egg->state != EGG_IN_NEST) {
                racer->eggsInNest--;
            }
            break;
        case EGG_HATCHED:
            racerObj = racerGet(egg->nest);
            if (racerObj != NULL) {
                racer = racerObj->data.racer;
                if (racer->lap >= EGGS_TO_WIN) {
                    racer->finished = 1;
                }
            }
            obj->animFrame = 128;
            break;
    }
}

/* @implements 0x80035640 us eggCreatorInit
   WHAT IT DOES: nothing
   HOW: the loop makes the egg
   WAITS: no
   entry: the object, its entry; exit: nothing */
void eggCreatorInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x8003564C us eggCreatorLoop
   WHAT IT DOES: puts a new egg down when there is none
   HOW: prop0 holds the egg; the egg clears it when it is gone or hatched
   WAITS: no
   entry: the object, frames; exit: prop0 the new egg */
void eggCreatorLoop(Object *obj, s32 updateRate) {
    ObjectEntry entry;
    Object *newObj;
    Egg *egg;

    if (obj->prop0.p == NULL) {
        entry.x = obj->trans.x;
        entry.y = obj->trans.y;
        entry.z = obj->trans.z;
        entry.size = sizeof(ObjectEntry);
        entry.objectId = OBJECT_EGG;
        newObj = objectSpawn(&entry, 1);
        if (newObj != NULL) {
            egg = newObj->data.any;
            egg->creator = obj;
            obj->prop0.p = newObj;
            newObj->entry = NULL;
        }
    }
}

/* @implements 0x80036040 us eggTake
   WHAT IT DOES: gives the egg to a racer who is near and has free hands
   HOW: hides it and turns its place into the racer's own space
   WAITS: no
   entry: the object, the egg; exit: heldObject the egg, its state
   bug: the nearest thing is read without a look whether there is one */
void eggTake(Object *obj, Egg *egg) {
    Racer *racer;
    Object *racerObj;
    MtxF mtx;
    Transform trans;

    if (obj->interaction->distance < 40) {
        racerObj = obj->interaction->obj;
        if (racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->heldObject == NULL) {
                egg->state = EGG_CARRIED;
                obj->trans.flags |= OBJECT_HIDDEN;
                racer->heldObject = obj;
                trans.yaw = -racerObj->trans.yaw;
                trans.pitch = -racerObj->trans.pitch;
                trans.roll = -racerObj->trans.roll;
                trans.scale = 1.0f;
                trans.x = -racerObj->trans.x;
                trans.y = -racerObj->trans.y;
                trans.z = -racerObj->trans.z;
                mtxFromInverse(mtx, &trans);
                guMtxXFMF(mtx, obj->trans.x, obj->trans.y, obj->trans.z, &obj->trans.x, &obj->trans.y, &obj->trans.z);
                obj->trans.x /= racerObj->trans.scale;
                obj->trans.y /= racerObj->trans.scale;
                obj->trans.z /= racerObj->trans.scale;
            }
        }
    }
}
