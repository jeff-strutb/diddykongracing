/* emittertable.c: takes a description of a particle or an emitter from the tables by number, or the
 * one after or before; and changes the opacity an emitter gives its particles.
 */
#include "particle.h"

/* particleDescGet: gives a particle's description by number (unreached)
   The last one for a number past the end
   Entry: the number; exit: the description */
const ParticleDesc *particleDescGet(s32 index) {
    if (index < gParticleDescCount) {
        return gParticleDescs[index];
    }
    return gParticleDescs[gParticleDescCount - 1];
}

/* particleDescNext: gives the next particle's description (unreached)
   After the last comes the first
   Entry: the number; exit: the number moved on, the description */
const ParticleDesc *particleDescNext(s32 *index) {
    (*index)++;
    while (*index >= gParticleDescCount) {
        *index -= gParticleDescCount;
    }
    return gParticleDescs[*index];
}

/* particleDescPrevious: gives the particle's description before (unreached)
   Before the first comes the last
   Entry: the number; exit: the number moved back, the description */
const ParticleDesc *particleDescPrevious(s32 *index) {
    (*index)--;
    while (*index < 0) {
        *index += gParticleDescCount;
    }
    return gParticleDescs[*index];
}

/* emitterDescGet: gives an emitter's description by number (unreached)
   The last one for a number past the end
   Entry: the number; exit: the description */
const EmitterDesc *emitterDescGet(s32 index) {
    if (index < gEmitterDescCount) {
        return gEmitterDescs[index];
    }
    return gEmitterDescs[gEmitterDescCount - 1];
}

/* emitterDescNext: gives the next emitter's description (unreached)
   After the last comes the first
   Entry: the number; exit: the number moved on, the description */
const EmitterDesc *emitterDescNext(s32 *index) {
    (*index)++;
    while (*index >= gEmitterDescCount) {
        *index -= gEmitterDescCount;
    }
    return gEmitterDescs[*index];
}

/* emitterDescPrevious: gives the emitter's description before (unreached)
   Before the first comes the last
   Entry: the number; exit: the number moved back, the description */
const EmitterDesc *emitterDescPrevious(s32 *index) {
    (*index)--;
    while (*index < 0) {
        *index += gEmitterDescCount;
    }
    return gEmitterDescs[*index];
}

/* emitterRaiseOpacity: makes what an emitter gives off more solid
   Keeps the opacity in the emitter's timer and marks it as its own
   Entry: the object, the emitter's number, how much, the most out of 255; exit: the opacity set */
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

/* emitterLowerOpacity: makes what an emitter gives off more see-through
   As emitterRaiseOpacity, downward
   Entry: the object, the emitter's number, how much, the least out of 255; exit: the opacity set */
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
