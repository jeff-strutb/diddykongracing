/* zippers.c: the arrows that speed a racer up: rings in the air or on the water, and those painted
 * on the ground.
 */
#include "kinds.h"
#include "racertick.h"

#define CHEAT_NO_ZIPPERS 0x200000
#define SOUND_ZIPPER 263
#define RUMBLE_ZIPPER 8
#define BOOSTING 15                     /* boostTime from here on: another boost has just begun */

/* @implements 0x8003588C us airZipperInit
   WHAT IT DOES: sets a zipper in the air or on the water up (kinds 57 and 93)
   HOW: size, turn and model from the entry; a cheat takes all zippers away
   WAITS: no
   entry: the object, its entry; exit: transform and interaction set, or freed */
void airZipperInit(Object *obj, SceneryEntry *entry) {
    f32 scale;

    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    if (menuActiveCodes() & CHEAT_NO_ZIPPERS) {
        objectFree(obj);
    }
}

/* @implements 0x8003596C us airZipperLoop
   WHAT IT DOES: tells the racers near a zipper that they are in it
   HOW: within 100; it is hidden and does nothing while airZippersAreShown is 0
   WAITS: no
   entry: the object, frames; exit: airZipperHit 1 and airZipper the zipper */
void airZipperLoop(Object *obj, s32 updateRate) {
    f32 dx;
    f32 dy;
    f32 dz;
    s32 distance;
    s32 i;
    s32 count;
    Object **racers;
    Object *racerObj;
    Racer *racer;
    const DsThingEntry *thing;

    thing = dsThingOf(obj);
    if (thing != NULL ? thing->own[3] != 0 && !dsPlanesRace() : airZippersAreShown() == 0) {
        obj->trans.flags |= OBJECT_HIDDEN;
    } else {
        obj->trans.flags &= ~OBJECT_HIDDEN;
    }
    if ((obj->interaction->distance < 100 || thing != NULL) && !(obj->trans.flags & OBJECT_HIDDEN)) {
        racers = racersGet(&count);
        for (i = 0; i < count; i++) {
            racerObj = racers[i];
            racer = racerObj->data.racer;
            if (racer->airZipperHit == 0 && (racer->boostTime < BOOSTING || dsDrives(racer))) {
                dx = racerObj->trans.x - obj->trans.x;
                dy = racerObj->trans.y - obj->trans.y;
                dz = racerObj->trans.z - obj->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (thing != NULL ? dsThingMeets(obj, thing, racerObj) : distance < 100) {
                    racer->airZipperHit = 1;
                    racer->airZipper = obj;
                }
            }
        }
    }
}

/* @implements 0x80035AE8 us groundZipperInit
   WHAT IT DOES: sets a zipper on the ground up
   HOW: as those in the air; prop0 is how near a racer must be, by its size
   WAITS: no
   entry: the object, its entry; exit: transform, interaction and prop0 set, or freed */
void groundZipperInit(Object *obj, SceneryEntry *entry) {
    f32 scale;

    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->shadow->scale = obj->header->shadeAmbient * scale;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
    obj->prop0.i = (s32) (28.0f * scale) + 15;
    if (obj->prop0.i < 0) {
        obj->prop0.i = 0;
    }
    if (obj->prop0.i > 255) {
        obj->prop0.i = 255;
    }
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    obj->interaction->cylinderBottom = -100;
    obj->interaction->cylinderTop = 100;
    if (menuActiveCodes() & CHEAT_NO_ZIPPERS) {
        objectFree(obj);
    }
}

/* @implements 0x80035C50 us groundZipperLoop
   WHAT IT DOES: boosts the racers that drive over it
   HOW: only with a wheel on the ground; sound and rumble for players
   WAITS: no
   entry: the object, frames; exit: boostTime the boost's time and boostKind its kind */
void groundZipperLoop(Object *obj, s32 updateRate) {
    s32 i;
    s32 distance;
    Racer *racer;
    Object *racerObj;
    s32 count;
    Object **racers;
    f32 dx;
    f32 dy;
    f32 dz;
    const DsThingEntry *thing;

    thing = dsThingOf(obj);
    obj->trans.flags &= ~OBJECT_HIDDEN;
    obj->trans.flags |= 0x1000;
    if (obj->interaction->distance < obj->prop0.i || thing != NULL) {
        racers = racersGet(&count);
        for (i = 0; i < count; i++) {
            racerObj = racers[i];
            racer = racerObj->data.racer;
            if ((racer->boostTime < BOOSTING && racer->wheelsDown != 0) || dsDrives(racer)) {
                dx = racerObj->trans.x - obj->trans.x;
                dy = racerObj->trans.y - obj->trans.y;
                dz = racerObj->trans.z - obj->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (thing != NULL ? dsThingMeets(obj, thing, racerObj) : distance < obj->prop0.i) {
                    if (racer->playerIndex != -1 && racer->boostTime < BOOSTING) {
                        soundPlayAt(SOUND_ZIPPER, racerObj->trans.x, racerObj->trans.y, racerObj->trans.z, NULL);
                    }
                    racer->boostTime = racerTicks(45);
                    racer->boostKind = 2;
                    if (racer->aNotHeld != 0) {
                        racer->boostKind |= 4;
                    }
                    if (racer->finished == 0) {
                        rumbleStart(racer->playerIndex, RUMBLE_ZIPPER);
                    }
                }
            }
        }
    }
}
