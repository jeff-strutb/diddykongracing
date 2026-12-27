/* scenery.c: trees, signs, flowers and snowmen beside the track. Some are solid and swing about for
 * a while when a racer drives into them.
 */
#include "kinds.h"

#define SOUND_BUMP 316
#define BUMP_SWING 1820
#define BUMP_TIME 10

/* the halves of prop1 */
#define TIMER 0
#define SWING 1

/* @implements 0x80033CC0 us sceneryInit
   WHAT IT DOES: sets a piece of scenery up: its size, shadow, turn and model
   HOW: from the entry, 64 being the full size and 10 the least; with a height it can be bumped into
   WAITS: no
   entry: the object, its entry; exit: transform, interaction and state set */
void sceneryInit(Object *obj, SceneryEntry *entry) {
    f32 scale;

    obj->trans.flags |= 2;
    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->shadow->scale = obj->header->shadeAmbient * scale;
    obj->modelIndex = entry->modelIndex;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    if (entry->height != 0) {
        obj->interaction->flags = HIT_PUSHED;
        obj->interaction->type = HIT_CYLINDER;
        obj->interaction->hitboxRadius = 20;
        obj->interaction->weight = 0;
        obj->interaction->cylinderBottom = -5;
        obj->interaction->cylinderTop = entry->height;
    }
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
    obj->prop0.obj = NULL;
    obj->prop1.i = 0;
}

/* @implements 0x80033DD0 us sceneryLoop
   WHAT IT DOES: lets scenery swing after a racer bumped into it
   HOW: the roll changes sides 30 times a second and loses a little; the bump makes a sound and,
   with few players, one of the object's particle effects
   WAITS: no
   entry: the object, frames; exit: its roll, prop0 who bumped into it, prop1 the
   time until the next bump counts and how far it leans */
void sceneryLoop(Object *obj, s32 updateRate) {
    s32 effect;

    if (dsIsPlant(obj)) {
        dsPlantUpdate(obj);
    } else if (obj->interaction != NULL) {
        if (obj->prop1.h[TIMER] > 0) {
            obj->prop1.h[TIMER] -= updateRate;
        }
        if ((obj->interaction->flags & HIT_BUMPED) && obj->prop1.h[TIMER] <= 0) {
            soundPointPlay(SOUND_BUMP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            obj->prop0.obj = obj->interaction->obj;
            obj->prop1.h[SWING] = BUMP_SWING;
            obj->prop1.h[TIMER] = BUMP_TIME;
            if (menuViewerCount() < 2 && obj->header->particleCount > 0) {
                if (obj->header->particleCount == 1) {
                    effect = 0;
                } else {
                    effect = randomRange(0, obj->header->particleCount - 1);
                }
                obj->particleFlags = 1 << effect;
                emittersUpdate(obj, 2);
            }
        } else if (obj->prop1.h[TIMER] <= 0) {
            obj->prop0.obj = NULL;
        }
        if (gTickWhole) {
            obj->trans.roll = obj->prop1.h[SWING];
            obj->prop1.h[SWING] = (obj->prop1.h[SWING] * -200) >> 8;
        }
    }
}
