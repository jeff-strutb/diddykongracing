/* effectbox.c: torches and mist, which only run through their pictures, and the boxes of the map in
 * which a racer is moved by something.
 */
#include "kinds.h"

Object **racersGet(s32 *count);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);

/* @implements 0x80034AF0 us torchInit
   WHAT IT DOES: sets the size and the speed of a torch or mist
   HOW: 64 is the full size, 10 the least
   WAITS: no
   entry: the object, its entry; exit: scale, prop0 the speed */
void torchInit(Object *obj, TorchEntry *entry) {
    f32 scale;

    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->prop0.i = entry->speed;
}

/* @implements 0x80034B4C us torchLoop
   WHAT IT DOES: runs the picture on
   HOW: by the speed of the entry
   WAITS: no
   entry: the object, frames; exit: animFrame */
void torchLoop(Object *obj, s32 updateRate) {
    obj->animFrame += obj->prop0.i * updateRate;
}

/* @implements 0x80034B68 us effectBoxInit
   WHAT IT DOES: nothing
   HOW: the loop reads the entry itself
   WAITS: no
   entry: the object, its entry; exit: nothing */
void effectBoxInit(Object *obj, EffectBoxEntry *entry) {
}

/* @implements 0x80034B74 us effectBoxLoop
   WHAT IT DOES: gives every racer in the box its effect
   HOW: turns the racer's place into the box's axes; effect 1 gets weaker in the box's upper half
   WAITS: no
   entry: the object, frames; exit: boxEffect the effect and boxStrength its strength */
void effectBoxLoop(Object *obj, s32 updateRate) {
    Object **racers;
    s32 i;
    s32 count;
    EffectBoxEntry *entry;
    Object *racerObj;
    Racer *racer;
    f32 cosine;
    f32 sine;
    f32 halfX;
    f32 halfY;
    f32 halfZ;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 across;

    entry = (EffectBoxEntry *) obj->entry;
    racers = racersGet(&count);
    cosine = mathCosf(-(entry->yaw << 8));
    sine = mathSinf(-(entry->yaw << 8));
    halfX = entry->sizeX * 3;
    halfY = entry->sizeY * 3;
    halfZ = entry->sizeZ * 3;
    for (i = 0; i < count; i++) {
        racerObj = racers[i];
        dx = racerObj->trans.x - obj->trans.x;
        dy = racerObj->trans.y - obj->trans.y;
        dz = racerObj->trans.z - obj->trans.z;
        if (-halfY < dy && dy < halfY) {
            across = dx * cosine + dz * sine;
            if (-halfX < across && across < halfX) {
                dz = -dx * sine + dz * cosine;
                if (-halfZ < dz && dz < halfZ) {
                    racer = racerObj->data.racer;
                    dx = halfY / 2;
                    racer->boxEffect = entry->effect;
                    racer->boxStrength = entry->strength;
                    if (dx < dy && racer->boxEffect == 1) {
                        dy = 1.0 - (dy - dx) / dx;
                        racer->boxStrength = racer->boxStrength * dy;
                    }
                }
            }
        }
    }
}
