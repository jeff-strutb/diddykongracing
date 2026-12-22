/* smoke.c: pictures that run once and are gone: smoke, a balloon that bursts and an explosion, and
 * the lava that spurts up again and again.
 */
#include "kinds.h"

extern s32 osTvType;                  /* the console's television: 0 is PAL */

void objectFree(Object *obj);
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 flag);
s32 randomRange(s32 low, s32 high);
s32 menuPlayerCount(void);
void emittersUpdate(Object *obj, s32 updateRate);

/* @implements 0x80037578 us lavaSpurtInit
   WHAT IT DOES: sets the times between two spurts of lava
   HOW: from the entry
   WAITS: no
   entry: the object, its entry; exit: prop0 the first wait, prop1 the least wait after it */
void lavaSpurtInit(Object *obj, TimedEntry *entry) {
    obj->prop0.i = entry->firstDelay * 2;
    obj->prop1.i = entry->delay;
}

/* @implements 0x80037594 us lavaSpurtLoop
   WHAT IT DOES: waits hidden, then runs the picture of the spurt once
   HOW: the next wait is up to 30 frames longer than the entry's
   WAITS: no
   entry: the object, frames; exit: prop0, animFrame, flags */
void lavaSpurtLoop(Object *obj, s32 updateRate) {
    if (obj->prop0.i > 0) {
        obj->prop0.i -= updateRate;
        obj->trans.flags |= OBJECT_HIDDEN;
    } else {
        obj->trans.flags &= ~OBJECT_HIDDEN;
        obj->animFrame += updateRate * 4;
        if (obj->animFrame >= 256) {
            obj->animFrame = 0;
            obj->prop0.i = randomRange(0, 30) + obj->prop1.i;
        }
    }
}

/* @implements 0x800389AC us smokeInit
   WHAT IT DOES: nothing
   HOW: its maker sets it up
   WAITS: no
   entry: the object, its entry; exit: nothing */
void smokeInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x800389B8 us smokeLoop
   WHAT IT DOES: moves smoke on and frees it after its last picture
   HOW: by its speed
   WAITS: no
   entry: the object, frames; exit: place and animFrame, or freed */
void smokeLoop(Object *obj, s32 updateRate) {
    f32 rate;

    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    obj->trans.x += obj->velX * rate;
    obj->trans.y += obj->velY * rate;
    obj->trans.z += obj->velZ * rate;
    obj->animFrame += updateRate * 16;
    if (obj->animFrame > 255) {
        objectFree(obj);
        obj->animFrame = 255;
    }
}

/* @implements 0x80038A6C us burstInit
   WHAT IT DOES: nothing
   HOW: its maker sets it up
   WAITS: no
   entry: the object, its entry; exit: nothing */
void burstInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80038A78 us burstLoop
   WHAT IT DOES: runs a picture once and frees it (kind 25)
   HOW: 32 frames
   WAITS: no
   entry: the object, frames; exit: animFrame, or freed */
void burstLoop(Object *obj, s32 updateRate) {
    obj->animFrame += updateRate * 8;
    if (obj->animFrame > 255) {
        objectFree(obj);
        obj->animFrame = 255;
    }
}

/* @implements 0x80038AC8 us wardenSmokeInit
   WHAT IT DOES: nothing
   HOW: its maker sets it up
   WAITS: no
   entry: the object, its entry; exit: nothing */
void wardenSmokeInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80038AD4 us wardenSmokeLoop
   WHAT IT DOES: lets the park warden's smoke rise and frees it after its last picture
   HOW: a quarter of a unit a frame, 64 frames
   WAITS: no
   entry: the object, frames; exit: height and animFrame, or freed */
void wardenSmokeLoop(Object *obj, s32 updateRate) {
    f32 rate;

    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    obj->animFrame += updateRate * 4;
    obj->trans.y += rate * 0.25;
    if (obj->animFrame > 255) {
        objectFree(obj);
        obj->animFrame = 255;
    }
}

/* @implements 0x80038B74 us explosionInit
   WHAT IT DOES: sets an explosion up
   HOW: one of its models by chance; the entry says how many more follow it
   WAITS: no
   entry: the object, its entry; exit: prop0 the time, prop1 the opacity with the number above it */
void explosionInit(Object *obj, ObjectEntry *entry) {
    ByteEntry *byteEntry;

    byteEntry = (ByteEntry *) entry;
    obj->animFrame = 0;
    obj->trans.scale = 0.5f;
    obj->modelIndex = randomRange(0, obj->header->numberOfModelIds - 1);
    obj->prop0.i = 0;
    obj->prop1.i = 255;
    if (byteEntry->value != 0) {
        obj->prop1.i |= (byteEntry->value << 8) & 0xFF00;
    }
    obj->particleFlags = 1;
}

/* @implements 0x80038BF4 us explosionLoop
   WHAT IT DOES: lets an explosion grow and fade, and sets the next one off after 10 frames
   HOW: to its size in 20 frames, out in 20 more
   WAITS: no
   entry: the object, frames; exit: scale, prop0, prop1, or freed */
void explosionLoop(Object *obj, s32 updateRate) {
    s32 next;

    obj->prop0.i += updateRate;
    next = (obj->prop1.i >> 8) & 0xFF;
    if (obj->prop0.i > 10 && next != 0) {
        obj->prop1.i ^= next << 8;
        explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_EXPLOSION, 0, 1.0f, next - 1);
    }
    if (obj->prop0.i < 20) {
        obj->trans.scale = obj->prop0.i / 20.0f * 10.0f + 0.5f;
        obj->prop1.i |= 0xFF;
    } else if (obj->prop0.i < 40) {
        obj->trans.scale = (obj->prop0.i - 20) / 20.0f * 5.0f + 10.5f;
        obj->prop1.i = 255 - (obj->prop0.i - 20) * 12;
    } else {
        objectFree(obj);
    }
    if (obj->particleFlags != 0 && menuPlayerCount() < 2) {
        emittersUpdate(obj, 2);
        obj->particleFlags = 0;
    }
}
