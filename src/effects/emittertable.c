/* emittertable.c: takes a description of a particle or an emitter from the tables by number, or the
 * one after or before; and changes the opacity an emitter gives its particles.
 */
#include "particle.h"

ParticleDesc *particleDescGet(s32 index);
ParticleDesc *particleDescNext(s32 *index);
ParticleDesc *particleDescPrevious(s32 *index);
EmitterDesc *emitterDescGet(s32 index);
EmitterDesc *emitterDescNext(s32 *index);
EmitterDesc *emitterDescPrevious(s32 *index);
void emitterRaiseOpacity(Object *obj, s32 index, s32 step, s32 limit);
void emitterLowerOpacity(Object *obj, s32 index, s32 step, s32 limit);

/* @implements 0x800B4488 us particleDescGet
   WHAT IT DOES: gives a particle's description by number (unreached)
   HOW: the last one for a number past the end
   WAITS: no
   entry: the number; exit: the description */
ParticleDesc *particleDescGet(s32 index) {
    if (index < gParticleDescCount) {
        return gParticleDescs[index];
    }
    return gParticleDescs[gParticleDescCount - 1];
}

/* @implements 0x800B44D4 us particleDescNext
   WHAT IT DOES: gives the next particle's description (unreached)
   HOW: after the last comes the first
   WAITS: no
   entry: the number; exit: the number moved on, the description */
ParticleDesc *particleDescNext(s32 *index) {
    (*index)++;
    while (*index >= gParticleDescCount) {
        *index -= gParticleDescCount;
    }
    return gParticleDescs[*index];
}

/* @implements 0x800B452C us particleDescPrevious
   WHAT IT DOES: gives the particle's description before (unreached)
   HOW: before the first comes the last
   WAITS: no
   entry: the number; exit: the number moved back, the description */
ParticleDesc *particleDescPrevious(s32 *index) {
    (*index)--;
    while (*index < 0) {
        *index += gParticleDescCount;
    }
    return gParticleDescs[*index];
}

/* @implements 0x800B4578 us emitterDescGet
   WHAT IT DOES: gives an emitter's description by number (unreached)
   HOW: the last one for a number past the end
   WAITS: no
   entry: the number; exit: the description */
EmitterDesc *emitterDescGet(s32 index) {
    if (index < gEmitterDescCount) {
        return gEmitterDescs[index];
    }
    return gEmitterDescs[gEmitterDescCount - 1];
}

/* @implements 0x800B45C4 us emitterDescNext
   WHAT IT DOES: gives the next emitter's description (unreached)
   HOW: after the last comes the first
   WAITS: no
   entry: the number; exit: the number moved on, the description */
EmitterDesc *emitterDescNext(s32 *index) {
    (*index)++;
    while (*index >= gEmitterDescCount) {
        *index -= gEmitterDescCount;
    }
    return gEmitterDescs[*index];
}

/* @implements 0x800B461C us emitterDescPrevious
   WHAT IT DOES: gives the emitter's description before (unreached)
   HOW: before the first comes the last
   WAITS: no
   entry: the number; exit: the number moved back, the description */
EmitterDesc *emitterDescPrevious(s32 *index) {
    (*index)--;
    while (*index < 0) {
        *index += gEmitterDescCount;
    }
    return gEmitterDescs[*index];
}

/* @implements 0x800B4668 us emitterRaiseOpacity
   WHAT IT DOES: makes what an emitter gives off more solid
   HOW: keeps the opacity in the emitter's timer and marks it as its own
   WAITS: no
   entry: the object, the emitter's number, how much, the most out of 255; exit: the opacity set */
void emitterRaiseOpacity(Object *obj, s32 index, s32 step, s32 limit) {
    s32 opacity;

    limit <<= 8;
    opacity = (EMITTERS(obj)[index].timer & 0xFFFF) + step;
    if (opacity > limit) {
        EMITTERS(obj)[index].timer = limit;
    } else {
        EMITTERS(obj)[index].timer = opacity;
    }
    EMITTERS(obj)[index].flags |= EMITTER_OWN_OPACITY;
}

/* @implements 0x800B46BC us emitterLowerOpacity
   WHAT IT DOES: makes what an emitter gives off more see-through
   HOW: as emitterRaiseOpacity, downward
   WAITS: no
   entry: the object, the emitter's number, how much, the least out of 255; exit: the opacity set */
void emitterLowerOpacity(Object *obj, s32 index, s32 step, s32 limit) {
    s32 opacity;

    limit <<= 8;
    opacity = (EMITTERS(obj)[index].timer & 0xFFFF) - step;
    if (opacity < limit) {
        EMITTERS(obj)[index].timer = limit;
    } else {
        EMITTERS(obj)[index].timer = opacity;
    }
    EMITTERS(obj)[index].flags |= EMITTER_OWN_OPACITY;
}
