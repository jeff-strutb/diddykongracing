/* emitters.c: what gives off the particles. Object.particleFlags has a bit for each emitter of the
 * object; while it is set the emitter works, and when it is cleared it ends in its own way.
 */
#include "particle.h"
#include "testprint.h"

#define COLOUR_PARTICLES 0x80808080
#define MAX_POINTS 255
#define FADE_STEP 64                    /* of a ribbon's opacity in a frame */
#define WHEEL_EMITTERS 10               /* a racer's first ones, on a car */
#define NO_SURFACE 255
#define VEHICLE_CAR 0
#define VEHICLE_HOVERCRAFT 1
#define VEHICLE_PLANE 2

typedef struct {
    u8 r, g, b, a;
} ParticleColour;

extern Triangle gLineTriangles[5];
extern s16 gLineTexCoords[5 * 3];
extern Triangle gTrailTriangles[8];
extern s16 gTrailTexCoords[8 * 3];
extern s16 gParticleTexPhase;
extern s32 gRacerParticleColours[16];
extern ParticleColour gWheelParticleColours[WHEEL_EMITTERS];
extern s16 gHoverSprayScale[8];

void *memAllocSafe(s32 size, u32 colour);
void racerPoseSet(Object *obj);
void racerPoseClear(Object *obj);
void objectListAddParticle(Object *obj);

/* @implements 0x800AF134 us emitterChange
   WHAT IT DOES: makes an emitter give off something else
   HOW: only if it is not already so; numbers past the end stand for 0
   WAITS: no
   entry: the emitter, the two descriptions' numbers, its place; exit: it is set */
void emitterChange(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z) {
    EmitterDesc *desc;

    if (particleId >= gParticleDescCount) {
        testPrint("\n\nUnknown particle type in initParticleTrigger %d, Max %d.\n\n", particleId, gParticleDescCount);
        particleId = 0;
    }
    if (descId >= gEmitterDescCount) {
        testPrint("\n\nUnknown trigger type in initParticleTrigger %d, Max %d.\n\n", descId, gEmitterDescCount);
        descId = 0;
    }
    desc = gEmitterDescs[descId];
    if (particleId != emitter->particleId || desc != emitter->desc) {
        emitterFreeTrail(emitter);
        emitterSet(emitter, descId, particleId, x, y, z);
    }
}

/* @implements 0x800AF1E0 us emitterSetDefault
   WHAT IT DOES: sets an emitter up at the place its description gives
   HOW: does nothing for a number past the end
   WAITS: no
   entry: the emitter, the two descriptions' numbers; exit: it is set */
void emitterSetDefault(ParticleEmitter *emitter, s32 descId, s32 particleId) {
    EmitterDesc *desc;

    if (descId < gEmitterDescCount) {
        desc = gEmitterDescs[descId];
        emitterSet(emitter, descId, particleId, desc->x, desc->y, desc->z);
    } else {
        testPrint("\n\nUnknown trigger type in initParticleTrigger %d, Max %d.\n\n", descId, gEmitterDescCount);
    }
}

/* @implements 0x800AF29C us emitterSet
   WHAT IT DOES: sets an emitter up
   HOW: by its description it is a ribbon, a trail, which needs a list of its points, or the usual kind
   WAITS: no
   entry: the emitter, the two descriptions' numbers, its place; exit: it is set and off */
void emitterSet(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z) {
    EmitterDesc *desc;

    desc = gEmitterDescs[descId];
    emitter->desc = desc;
    emitter->particleId = particleId;
    emitter->x = x;
    emitter->y = y;
    emitter->z = z;
    emitter->colour = 0;
    if (desc->flags & EMIT_KIND_LINE) {
        emitter->flags = EMITTER_LINE;
        emitter->count = 0;
        emitter->u.place.x = 0.0f;
        emitter->u.place.y = 0.0f;
        emitter->u.place.z = 0.0f;
    } else if (desc->flags & EMIT_KIND_TRAIL) {
        emitter->count = 0;
        emitter->flags = EMITTER_TRAIL;
        if (gParticleDescs[particleId]->lifetime < MAX_POINTS + 1) {
            emitter->count2 = gParticleDescs[particleId]->lifetime;
        } else {
            emitter->count2 = MAX_POINTS;
        }
        emitter->u.trail.points = memAllocSafe(emitter->count2 * sizeof(Particle *), COLOUR_PARTICLES);
        emitter->u.trail.sourceYaw = desc->sourceYaw;
        emitter->u.trail.sourcePitch = desc->sourcePitch;
        emitter->u.trail.speedYaw = desc->speedYaw;
        emitter->u.trail.speedPitch = desc->speedPitch;
    } else {
        emitter->flags = 0;
        emitter->u.angles.source.x = desc->sourceYaw;
        emitter->u.angles.source.y = desc->sourcePitch;
        emitter->u.angles.source.z = desc->sourceRoll;
        emitter->u.angles.speed.x = desc->speedYaw;
        emitter->u.angles.speed.y = desc->speedPitch;
        emitter->u.angles.speed.z = desc->speedRoll;
    }
}

/* @implements 0x800AF404 us emittersScrollTextures
   WHAT IT DOES: slides the texture along all ribbons and trails
   HOW: writes the shared triangles again with the phase added
   WAITS: no
   entry: the ticks; exit: gLineTriangles and gTrailTriangles written */
void emittersScrollTextures(s32 updateRate) {
    s32 i;
    s32 j;

    gParticleTexPhase = (gParticleTexPhase + (updateRate << 6)) & 0x1FF;
    for (i = 0, j = 0; i < 5; i++) {
        gLineTriangles[i].v0 = gLineTexCoords[j] + gParticleTexPhase;
        gLineTriangles[i].v1 = gLineTexCoords[j + 1] + gParticleTexPhase;
        gLineTriangles[i].v2 = gLineTexCoords[j + 2] + gParticleTexPhase;
        j += 3;
    }
    for (i = 0, j = 0; i < 8; i++) {
        gTrailTriangles[i].v0 = gTrailTexCoords[j] + gParticleTexPhase;
        gTrailTriangles[i].v1 = gTrailTexCoords[j + 1] + gParticleTexPhase;
        gTrailTriangles[i].v2 = gTrailTexCoords[j + 2] + gParticleTexPhase;
        j += 3;
    }
}

/* @implements 0x800AF52C us emitterStart
   WHAT IT DOES: turns an emitter on
   HOW: sets its angles back where the description turns them; a trail first ends the points it has
   WAITS: no
   entry: the object, the emitter's number; exit: it is on and counted in emittersOn */
void emitterStart(Object *obj, s32 index) {
    ParticleEmitter *emitter;
    EmitterDesc *desc;
    s32 i;
    Particle *point;

    emitter = &EMITTERS(obj)[index];
    desc = emitter->desc;
    emitter->timer = 0;
    if (emitter->flags & EMITTER_LINE) {
        emitter->u.place.x = obj->trans.x;
        emitter->u.place.y = obj->trans.y;
        emitter->u.place.z = obj->trans.z;
    } else if (emitter->flags & EMITTER_TRAIL) {
        emitter->timer = gParticleDescs[emitter->particleId]->a << 8;
        if (emitter->count > 0) {
            for (i = 0; i < emitter->count; i++) {
                point = emitter->u.trail.points[i];
                point->lifetime = 0;
            }
        }
        if (desc->flags & EMIT_FROM_DISTANCE) {
            emitter->u.trail.sourceYaw = desc->sourceYaw;
            emitter->u.trail.sourcePitch = desc->sourcePitch;
        }
        if (desc->flags & EMIT_WITH_SPEED) {
            emitter->u.trail.speedYaw = desc->speedYaw;
            emitter->u.trail.speedPitch = desc->speedPitch;
        }
    } else {
        if (desc->flags & EMIT_FROM_DISTANCE) {
            emitter->count = 0;
            emitter->u.angles.source.x = desc->sourceYaw;
            emitter->u.angles.source.y = desc->sourcePitch;
            emitter->u.angles.source.z = desc->sourceRoll;
        }
        if (desc->flags & EMIT_WITH_SPEED) {
            emitter->count2 = 0;
            emitter->u.angles.speed.x = desc->speedYaw;
            emitter->u.angles.speed.y = desc->speedPitch;
            emitter->u.angles.speed.z = desc->speedRoll;
        }
    }
    emitter->flags &= ~EMITTER_ENDING;
    emitter->flags |= EMITTER_ON | EMITTER_FRESH;
    obj->emittersOn++;
}

/* @implements 0x800AF6E4 us emitterStop
   WHAT IT DOES: turns an emitter off
   HOW: clears its flag
   WAITS: no
   entry: the object, the emitter's number; exit: it is off and no longer counted */
void emitterStop(Object *obj, s32 index) {
    ParticleEmitter *emitter;

    emitter = &EMITTERS(obj)[index];
    emitter->flags &= ~EMITTER_ON;
    obj->emittersOn--;
}

/* @implements 0x800AF714 us emittersUpdateRacer
   WHAT IT DOES: works a racer's emitters
   HOW: as emittersUpdate, but with colours. On a car the first ten, at the wheels, take on a colour
        of their own as it slides; the next four and the plane's first two take the colour of the
        surface each wheel is on; a hovercraft's two sprays grow stronger the longer they run
   WAITS: no
   entry: the racer, the ticks; exit: particles made */
void emittersUpdateRacer(Object *obj, s32 updateRate) {
    s32 i;
    u32 flags;
    Racer *racer;
    s32 vehicle;
    s32 visible;
    s32 slide;
    s32 blend;
    s32 scale;
    ParticleDesc *particle;
    u8 *alpha;
    ParticleEmitter *line;
    ParticleEmitter *trail;

    racer = obj->data.racer;
    flags = obj->particleFlags;
    vehicle = racer->vehicle;
    i = 0;
    racerPoseSet(obj);
    for (; i < obj->header->particleCount; i++) {
        if (flags & 1) {
            visible = TRUE;
            switch (vehicle) {
            case VEHICLE_CAR:
                if (i >= 0 && i < WHEEL_EMITTERS) {
                    slide = racer->counterSteerTime;
                    if (slide < 0) {
                        slide = -slide;
                    }
                    slide -= 24;
                    if (slide > 0) {
                        particle = gParticleDescs[EMITTERS(obj)[i].particleId];
                        alpha = &gWheelParticleColours[i].a;
                        if (slide > 32) {
                            slide = 32;
                        }
                        blend = (slide << 4) - ((slide * slide) >> 2);
                        gParticleColour = ((((gWheelParticleColours[i].r - particle->r) * blend) >> 8) + particle->r) << 24;
                        gParticleColour |= (particle->g + (((gWheelParticleColours[i].g - particle->g) * blend) >> 8)) << 16;
                        gParticleColour |= (particle->b + (((gWheelParticleColours[i].b - particle->b) * blend) >> 8)) << 8;
                        if (slide > 16) {
                            slide = 16;
                        }
                        gParticleColour |= particle->a + (((*alpha - particle->a) * (slide << 4)) >> 8);
                    }
                } else {
                    switch (i) {
                    case 10:
                        if (racer->wheelSurface2 == NO_SURFACE) {
                            visible = FALSE;
                        }
                        gParticleColour = gRacerParticleColours[racer->wheelSurface2 & 0xF];
                        break;
                    case 11:
                        if (racer->wheelSurface3 == NO_SURFACE) {
                            visible = FALSE;
                        }
                        gParticleColour = gRacerParticleColours[racer->wheelSurface3 & 0xF];
                        break;
                    case 12:
                        if (racer->wheelSurfaces == NO_SURFACE) {
                            visible = FALSE;
                        }
                        gParticleColour = gRacerParticleColours[racer->wheelSurfaces & 0xF];
                        break;
                    case 13:
                        if (racer->wheelSurface1 == NO_SURFACE) {
                            visible = FALSE;
                        }
                        gParticleColour = gRacerParticleColours[racer->wheelSurface1 & 0xF];
                        break;
                    }
                }
                break;
            case VEHICLE_PLANE:
                if (i == 0) {
                    gParticleColour = gRacerParticleColours[racer->wheelSurfaces & 0xF];
                } else if (i == 1) {
                    gParticleColour = gRacerParticleColours[racer->wheelSurface1 & 0xF];
                }
                break;
            case VEHICLE_HOVERCRAFT:
                if (i == 2 || i == 3) {
                    scale = gHoverSprayScale[racer->racerIndex & 7];
                    scale += updateRate << 2;
                    if (scale > 256) {
                        scale = 256;
                    }
                    gHoverSprayScale[racer->racerIndex & 7] = scale;
                    gParticleOpacityScale = scale;
                }
                break;
            }
            if (visible) {
                if (!(EMITTERS(obj)[i].flags & EMITTER_ON)) {
                    emitterStart(obj, i);
                }
                if (EMITTERS(obj)[i].flags & EMITTER_LINE) {
                    emitterEmit(obj, &EMITTERS(obj)[i]);
                } else if (EMITTERS(obj)[i].flags & EMITTER_TRAIL) {
                    emitterEmit(obj, &EMITTERS(obj)[i]);
                } else {
                    EMITTERS(obj)[i].timer += updateRate;
                    if (EMITTERS(obj)[i].timer >= EMITTERS(obj)[i].desc->interval) {
                        emitterEmit(obj, &EMITTERS(obj)[i]);
                    }
                }
            }
        } else if (EMITTERS(obj)[i].flags & EMITTER_ON) {
            if (EMITTERS(obj)[i].flags & EMITTER_LINE) {
                line = &EMITTERS(obj)[i];
                line->count = 0;
                emitterStop(obj, i);
            } else if (EMITTERS(obj)[i].flags & EMITTER_TRAIL) {
                trail = &EMITTERS(obj)[i];
                EMITTERS(obj)[i].flags |= EMITTER_ENDING;
                if (trail->count == 0) {
                    emitterStop(obj, i);
                }
            } else {
                emitterStop(obj, i);
            }
            if (i == 2 || i == 3) {
                gHoverSprayScale[racer->racerIndex & 7] = 0;
            }
        }
        gParticleColour = 0;
        flags >>= 1;
        gParticleOpacityScale = 256;
    }
    racerPoseClear(obj);
}

/* @implements 0x800AFC3C us emittersUpdate
   WHAT IT DOES: works an object's emitters
   HOW: starts those whose flag is newly set and lets the others end: a ribbon fades, a trail waits
        until its points are gone
   WAITS: no
   entry: the object, the ticks; exit: particles made */
void emittersUpdate(Object *obj, s32 updateRate) {
    s32 i;
    u32 flags;
    s32 opacity;
    ParticleEmitter *emitter;
    ParticleEmitter *trail;

    flags = obj->particleFlags;
    for (i = 0; i < obj->header->particleCount; i++) {
        if (flags & 1) {
            if (!(EMITTERS(obj)[i].flags & EMITTER_ON)) {
                emitterStart(obj, i);
            }
            if (EMITTERS(obj)[i].flags & EMITTER_LINE) {
                emitterEmit(obj, &EMITTERS(obj)[i]);
            } else if (EMITTERS(obj)[i].flags & EMITTER_TRAIL) {
                emitterEmit(obj, &EMITTERS(obj)[i]);
            } else {
                EMITTERS(obj)[i].timer += updateRate;
                if (EMITTERS(obj)[i].timer >= EMITTERS(obj)[i].desc->interval) {
                    emitterEmit(obj, &EMITTERS(obj)[i]);
                }
            }
        } else if (EMITTERS(obj)[i].flags & EMITTER_ON) {
            if (EMITTERS(obj)[i].flags & EMITTER_LINE) {
                emitter = &EMITTERS(obj)[i];
                opacity = emitter->count - FADE_STEP;
                if (opacity < 0) {
                    opacity = 0;
                }
                emitter->count = opacity;
                emitterEmit(obj, emitter);
                emitter->count = opacity;
                if (opacity == 0) {
                    emitterStop(obj, i);
                }
            } else if (EMITTERS(obj)[i].flags & EMITTER_TRAIL) {
                trail = &EMITTERS(obj)[i];
                EMITTERS(obj)[i].flags |= EMITTER_ENDING;
                if (trail->count == 0) {
                    emitterStop(obj, i);
                }
            } else {
                emitterStop(obj, i);
            }
        }
        flags >>= 1;
    }
}

/* @implements 0x800AFE5C us emitterEmit
   WHAT IT DOES: gives off an emitter's particles
   HOW: a ribbon one piece a frame, growing more solid; a trail one point while there is room; else
        a number of them each interval, each moved on by the time already past
   WAITS: no
   entry: the object, the emitter; exit: the particles made and listed with the objects */
void emitterEmit(Object *obj, ParticleEmitter *emitter) {
    s32 i;
    s32 opacity;
    Particle *p;
    Particle *piece;
    TrailParticle *point;
    EmitterDesc *desc;

    desc = emitter->desc;
    if (emitter->flags & EMITTER_LINE) {
        piece = particleMakeRibbon(obj, emitter);
        if (piece != NULL) {
            objectListAddParticle((Object *) piece);
        }
        emitter->flags &= ~EMITTER_FRESH;
        opacity = emitter->count + FADE_STEP;
        if (opacity > 255) {
            emitter->count = 255;
        } else {
            emitter->count = opacity;
        }
    } else if (emitter->flags & EMITTER_TRAIL) {
        if (emitter->count < emitter->count2) {
            point = (TrailParticle *) particleMakePoint(obj, emitter);
            emitter->flags &= ~EMITTER_FRESH;
            if (point != NULL) {
                objectListAddParticle((Object *) point);
                point->index = emitter->count;
                point->p.flags |= PARTICLE_IN_TRAIL;
                emitter->u.trail.points[emitter->count] = (Particle *) point;
                emitter->count++;
            }
        }
    } else {
        while (emitter->timer >= desc->interval) {
            emitter->timer -= desc->interval;
            for (i = 0; i < desc->count; i++) {
                p = particleMake(obj, emitter);
                if (p != NULL) {
                    objectListAddParticle((Object *) p);
                    particleUpdate(p, emitter->timer);
                }
                emitter->flags &= ~EMITTER_FRESH;
            }
        }
    }
}
