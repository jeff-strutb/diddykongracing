/* scenery.c: trees, signs, flowers and snowmen beside the track. Some are solid and swing about for
 * a while when a racer drives into them.
 */
#include "kinds.h"

#define SOUND_BUMP 316
#define BUMP_SWING 1820
#define BUMP_TIME 10

void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
s32 randomRange(s32 low, s32 high);
s32 menuPlayerCount(void);
void emittersUpdate(Object *obj, s32 updateRate);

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
    obj->prop0.i = 0;
    obj->prop1.i = 0;
}

/* @implements 0x80033DD0 us sceneryLoop
   WHAT IT DOES: lets scenery swing after a racer bumped into it
   HOW: the roll changes sides each frame and loses a little; the bump makes a sound and, with few
   players, one of the object's particle effects
   WAITS: no
   entry: the object, frames; exit: its roll and state */
void sceneryLoop(Object *obj, s32 updateRate) {
    SceneryState *state;
    s32 effect;

    if (obj->interaction != NULL) {
        state = (SceneryState *) &obj->prop0;
        if (state->timer > 0) {
            state->timer -= updateRate;
        }
        if ((obj->interaction->flags & HIT_BUMPED) && state->timer <= 0) {
            soundPointPlay(SOUND_BUMP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            state->bumpedBy = obj->interaction->obj;
            state->swing = BUMP_SWING;
            state->timer = BUMP_TIME;
            if (menuPlayerCount() < 2 && obj->header->particleCount > 0) {
                if (obj->header->particleCount == 1) {
                    effect = 0;
                } else {
                    effect = randomRange(0, obj->header->particleCount - 1);
                }
                obj->particleFlags = 1 << effect;
                emittersUpdate(obj, 2);
            }
        } else if (state->timer <= 0) {
            state->bumpedBy = NULL;
        }
        obj->trans.roll = state->swing;
        state->swing = (state->swing * -200) >> 8;
    }
}
