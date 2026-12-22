/* emitters.c: the kinds that only give off particles, and a racer's boost.
 */
#include "assets.h"
#include "objectparts.h"
#include "kinds.h"

#define ENTRY_SIZE 0x3F                 /* ObjectEntry.size without its flags */

/* @implements 0x8004203C us bubblerInit
   WHAT IT DOES: sets up a point that bubbles by chance
   HOW: the entry says with which particles and how often
   WAITS: no
   entry: the object, its entry; exit: prop0 is the chance of 1024 */
void bubblerInit(Object *obj, BubblerEntry *entry) {
    emitterChange(obj->particleEmitters, entry->particle, entry->behaviour, 0, 0, 0);
    obj->prop0.i = entry->chance;
}

/* @implements 0x80042090 us bubblerUpdate
   WHAT IT DOES: gives off particles in some frames
   HOW: by chance, 30 times a second; not with three or four players
   WAITS: no
   entry: the object, the frame's ticks; exit: new particles */
void bubblerUpdate(Object *obj, s32 updateRate) {
    if (gTickWhole) {
        if (randomRange(0, 1024) <= obj->prop0.i) {
            obj->particleFlags = 1;
        } else {
            obj->particleFlags = 0;
        }
    }
    if (menuPlayerCount() < 2) {
        emittersUpdate(obj, updateRate);
    }
}

/* @implements 0x8004210C us boostInit
   WHAT IT DOES: gives a boost its shape and state
   HOW: the entry's place in the table of boosts. An entry of a map (map 91 has one) ends before it
   says which: that one belongs to no racer and is never drawn
   WAITS: no
   entry: the object, its entry; exit: the object's data */
void boostInit(Object *obj, BoostEntry *entry) {
    BoostEffect *boosts;

    if ((entry->common.size & ENTRY_SIZE) > sizeof(ObjectEntry)) {
        boosts = assetOwn(ASSET_BOOSTS);
        obj->data.any = &boosts[entry->index];
    } else {
        obj->data.any = NULL;
    }
    obj->entry = NULL;
}

/* @implements 0x80042150 us kind94Init
   WHAT IT DOES: nothing
   HOW: the kind has no state
   WAITS: no
   entry: the object, its entry; exit: nothing */
void kind94Init(Object *obj, ObjectEntry *entry, s32 again) {
}

/* @implements 0x80042160 us kind94Update
   WHAT IT DOES: nothing
   HOW: the kind does not move
   WAITS: no
   entry: the object, the frame's ticks; exit: nothing */
void kind94Update(Object *obj, s32 updateRate) {
}

/* @implements 0x8004216C us nearEmitterInit
   WHAT IT DOES: nothing
   HOW: its entry says all
   WAITS: no
   entry: the object, its entry; exit: nothing */
void nearEmitterInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80042178 us nearEmitterUpdate
   WHAT IT DOES: gives off particles while a racer is near
   HOW: the entry says which emitters and how near, height not counted
   WAITS: no
   entry: the object, the frame's ticks; exit: new particles */
void nearEmitterUpdate(Object *obj, s32 updateRate) {
    s32 count;
    NearEmitterEntry *entry;
    Object *found[8];

    entry = (NearEmitterEntry *) obj->entry;
    count = racersNear(obj->trans.x, 0.0f, obj->trans.z, entry->radius, 1, found);
    if (count > 0) {
        obj->particleFlags = entry->emitters;
    } else {
        obj->particleFlags = 0;
    }
    emittersUpdate(obj, updateRate);
}
