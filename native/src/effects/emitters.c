/* emitters.c: what gives off the particles. Object.particleFlags has a bit for each emitter of the
 * object; while it is set the emitter works, and when it is cleared it ends in its own way. What a call
 * does goes by its updateRate alone, not by the game's step: a single burst is given the two ticks of
 * one of the console's frames.
 */
#include "particle.h"
#include "racer.h"
#include "tick.h"

#define COLOUR_PARTICLES 0x80808080
#define MAX_POINTS 255
#define SPARE_POINTS 4                  /* of a trail: they are given back a tick or two after their end */
#define FADE_STEP 64                    /* of a ribbon's opacity in one of the console's frames */
#define WHEEL_EMITTERS 10               /* a racer's first ones, on a car */
#define NO_SURFACE 255
#define VEHICLE_CAR 0
#define VEHICLE_HOVERCRAFT 1
#define VEHICLE_PLANE 2
#define TEXTURE_PHASES 0x3FFF           /* 32 times round the texture: seldom is there a tick that jumps back */

typedef struct ParticleColour {
    u8 r, g, b, a;
} ParticleColour;

extern s16 gLineTexCoords[5 * 3];
extern s16 gTrailTexCoords[8 * 3];
extern s16 gParticleTexPhase;
extern u32 gRacerParticleColours[16];
extern ParticleColour gWheelParticleColours[WHEEL_EMITTERS];
extern s16 gHoverSprayScale[8];

s32 gParticleTexturesTurn;

/* emitterChange: makes an emitter give off something else
   Only if it is not already so; numbers past the end stand for 0
   Entry: the emitter, the two descriptions' numbers, its place; exit: it is set */
void emitterChange(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z) {
    if (particleId >= gParticleDescCount) {
        particleId = 0;
    }
    if (descId >= gEmitterDescCount) {
        descId = 0;
    }
    if (particleId != emitter->particleId || gEmitterDescs[descId] != emitter->desc) {
        emitterFreeTrail(emitter);
        emitterSet(emitter, descId, particleId, x, y, z);
    }
}

/* emitterSetDefault: sets an emitter up at the place its description gives
   Does nothing for a number past the end
   Entry: the emitter, the two descriptions' numbers; exit: it is set */
void emitterSetDefault(ParticleEmitter *emitter, s32 descId, s32 particleId) {
    const EmitterDesc *desc;

    if (descId < gEmitterDescCount) {
        desc = gEmitterDescs[descId];
        emitterSet(emitter, descId, particleId, desc->x, desc->y, desc->z);
    }
}

/* emitterSet: sets an emitter up
   By its description it is a ribbon, a trail, which needs a list of its points, or the usual kind. The
   description's lifetime is also the most points a trail may have. Here it gets a point each tick, as
   many as its first one lives, and some room more
   Numbers past the end stand for 0
   Entry: the emitter, the two descriptions' numbers, its place; exit: it is set and off */
void emitterSet(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z) {
    const EmitterDesc *desc;
    s32 points;

    if (particleId >= gParticleDescCount) {
        particleId = 0;
    }
    if (descId >= gEmitterDescCount) {
        descId = 0;
    }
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
        points = gParticleDescs[particleId]->lifetime;
        if (gTickRate != 2) {
            points += SPARE_POINTS;
        }
        emitter->count2 = MIN(points, MAX_POINTS);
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

/* emittersScrollTextures: slides the texture along all ribbons and trails
   Writes the triangles they share again with the phase added
   Entry: the ticks; exit: gLineTriangles and gTrailTriangles; gParticleTexturesTurn is FALSE when the
   phase began again, for then the way from the last tick's is not the way the texture went */
void emittersScrollTextures(s32 updateRate) {
    s32 i;
    s32 phase;

    phase = gParticleTexPhase + (updateRate << 6);
    gParticleTexturesTurn = phase <= TEXTURE_PHASES;
    gParticleTexPhase = phase & TEXTURE_PHASES;
    for (i = 0; i < 5; i++) {
        gLineTriangles[i].v0 = gLineTexCoords[i * 3] + gParticleTexPhase;
        gLineTriangles[i].v1 = gLineTexCoords[i * 3 + 1] + gParticleTexPhase;
        gLineTriangles[i].v2 = gLineTexCoords[i * 3 + 2] + gParticleTexPhase;
    }
    for (i = 0; i < 8; i++) {
        gTrailTriangles[i].v0 = gTrailTexCoords[i * 3] + gParticleTexPhase;
        gTrailTriangles[i].v1 = gTrailTexCoords[i * 3 + 1] + gParticleTexPhase;
        gTrailTriangles[i].v2 = gTrailTexCoords[i * 3 + 2] + gParticleTexPhase;
    }
}

/* emitterStart: turns an emitter on
   Sets its angles back where the description turns them; a trail first ends the points it has
   Entry: the object, the emitter's number; exit: it is on and counted in emittersOn */
void emitterStart(Object *obj, s32 index) {
    ParticleEmitter *emitter;
    const EmitterDesc *desc;
    s32 i;

    emitter = &EMITTERS(obj)[index];
    desc = emitter->desc;
    emitter->timer = 0;
    if (emitter->flags & EMITTER_LINE) {
        emitter->u.place.x = obj->trans.x;
        emitter->u.place.y = obj->trans.y;
        emitter->u.place.z = obj->trans.z;
    } else if (emitter->flags & EMITTER_TRAIL) {
        emitter->timer = gParticleDescs[emitter->particleId]->a << 8;
        for (i = 0; i < emitter->count; i++) {
            emitter->u.trail.points[i]->lifetime = 0;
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

/* emitterStop: turns an emitter off
   Entry: the object, the emitter's number; exit: it is off and no longer counted */
void emitterStop(Object *obj, s32 index) {
    ParticleEmitter *emitter;

    emitter = &EMITTERS(obj)[index];
    emitter->flags &= ~EMITTER_ON;
    obj->emittersOn--;
}

/* emitterWork: works an emitter whose flag is set
   A ribbon gets a piece and a trail a point in each call, the others give off when their interval is over
   Entry: the object, the emitter's number, the ticks; exit: particles made */
static void emitterWork(Object *obj, s32 index, s32 updateRate) {
    ParticleEmitter *emitter;

    emitter = &EMITTERS(obj)[index];
    if (!(emitter->flags & EMITTER_ON)) {
        emitterStart(obj, index);
    }
    if (emitter->flags & (EMITTER_LINE | EMITTER_TRAIL)) {
        emitterEmit(obj, emitter, updateRate);
    } else {
        emitter->timer += updateRate;
        if (emitter->timer >= emitter->desc->interval) {
            emitterEmit(obj, emitter, updateRate);
        }
    }
}

/* emitterEnd: ends an emitter whose flag was cleared
   A trail waits until its points are gone; the others stop at once
   Entry: the object, the emitter's number; exit: it is off, or ending */
static void emitterEnd(Object *obj, s32 index) {
    ParticleEmitter *emitter;

    emitter = &EMITTERS(obj)[index];
    if (!(emitter->flags & EMITTER_LINE) && (emitter->flags & EMITTER_TRAIL)) {
        emitter->flags |= EMITTER_ENDING;
        if (emitter->count != 0) {
            return;
        }
    }
    emitterStop(obj, index);
}

/* wheelColour: the colour of what a car's wheel gives off as the car slides
   From the particle's own to one of the wheel's, the longer the car is steered against the slide; the
   alpha is there in half the time
   Entry: how long, in ticks, the emitter's number, what it gives off; exit: gParticleColour, when it is
   long enough */
static void wheelColour(s32 slide, s32 index, const ParticleDesc *particle) {
    const ParticleColour *to;
    s32 blend;
    s32 r;
    s32 g;
    s32 b;
    s32 a;

    if (slide < 0) {
        slide = -slide;
    }
    slide -= 24;
    if (slide <= 0) {
        return;
    }
    if (slide > 32) {
        slide = 32;
    }
    to = &gWheelParticleColours[index];
    blend = (slide << 4) - ((slide * slide) >> 2);
    r = particle->r + (((to->r - particle->r) * blend) >> 8);
    g = particle->g + (((to->g - particle->g) * blend) >> 8);
    b = particle->b + (((to->b - particle->b) * blend) >> 8);
    if (slide > 16) {
        slide = 16;
    }
    a = particle->a + (((to->a - particle->a) * (slide << 4)) >> 8);
    gParticleColour = (u32) r << 24 | (u32) g << 16 | (u32) b << 8 | (u32) a;
}

/* surfaceColour: the colour of what a wheel throws up from what it is on
   Entry: the surface; exit: gParticleColour; FALSE when the wheel is on nothing */
static s32 surfaceColour(s32 surface) {
    gParticleColour = gRacerParticleColours[surface & 0xF];
    return surface != NO_SURFACE;
}

/* emittersUpdateRacer: works a racer's emitters
   As emittersUpdate, but with colours. On a car the first ten, at the wheels, take on a colour of their
   own as it slides; the next four and the plane's first two take the colour of the surface each wheel
   is on; a hovercraft's two sprays grow stronger the longer they run
   Entry: the racer, the ticks; exit: particles made */
void emittersUpdateRacer(Object *obj, s32 updateRate) {
    static const u8 wheels[4] = { 2, 3, 0, 1 }; /* of emitters 10 to 13 */
    s32 i;
    u32 flags;
    Racer *racer;
    s32 vehicle;
    s32 visible;
    s32 scale;

    racer = obj->data.racer;
    flags = obj->particleFlags;
    vehicle = racer->vehicle;
    racerPoseSet(obj);
    for (i = 0; i < obj->header->particleCount; i++) {
        if (flags & 1) {
            visible = TRUE;
            switch (vehicle) {
            case VEHICLE_CAR:
                if (i < WHEEL_EMITTERS) {
                    wheelColour(racer->counterSteerTime, i, gParticleDescs[EMITTERS(obj)[i].particleId]);
                } else if (i < WHEEL_EMITTERS + 4) {
                    visible = surfaceColour(racer->wheelSurfaces[wheels[i - WHEEL_EMITTERS]]);
                }
                break;
            case VEHICLE_PLANE:
                if (i < 2) {
                    surfaceColour(racer->wheelSurfaces[i]);
                }
                break;
            case VEHICLE_HOVERCRAFT:
                if (i == 2 || i == 3) {
                    scale = gHoverSprayScale[racer->racerIndex & 7] + (updateRate << 2);
                    if (scale > 256) {
                        scale = 256;
                    }
                    gHoverSprayScale[racer->racerIndex & 7] = scale;
                    gParticleOpacityScale = scale;
                }
                break;
            }
            if (visible) {
                emitterWork(obj, i, updateRate);
            }
        } else if (EMITTERS(obj)[i].flags & EMITTER_ON) {
            if (EMITTERS(obj)[i].flags & EMITTER_LINE) {
                EMITTERS(obj)[i].count = 0;
            }
            emitterEnd(obj, i);
            if (i == 2 || i == 3) {
                gHoverSprayScale[racer->racerIndex & 7] = 0;
            }
        }
        gParticleColour = 0;
        gParticleOpacityScale = 256;
        flags >>= 1;
    }
    racerPoseClear(obj);
}

/* emittersUpdate: works an object's emitters
   Starts those whose flag is newly set and lets the others end: a ribbon fades, a trail waits until its
   points are gone
   Entry: the object, the ticks; exit: particles made */
void emittersUpdate(Object *obj, s32 updateRate) {
    s32 i;
    u32 flags;
    s32 opacity;
    ParticleEmitter *emitter;

    flags = obj->particleFlags;
    for (i = 0; i < obj->header->particleCount; i++) {
        emitter = &EMITTERS(obj)[i];
        if (flags & 1) {
            emitterWork(obj, i, updateRate);
        } else if (emitter->flags & EMITTER_ON) {
            if (emitter->flags & EMITTER_LINE) {
                opacity = emitter->count - emitterShare(FADE_STEP, updateRate);
                if (opacity < 0) {
                    opacity = 0;
                }
                emitter->count = opacity;
                emitterEmit(obj, emitter, updateRate);
                emitter->count = opacity;
                if (opacity == 0) {
                    emitterStop(obj, i);
                }
            } else {
                emitterEnd(obj, i);
            }
        }
        flags >>= 1;
    }
}

/* emitterEmit: gives off an emitter's particles
   A ribbon one piece a call, growing more solid; a trail one point while there is room; else a number of
   them each interval, each moved on by the time already past
   Entry: the object, the emitter, the ticks; exit: the particles made and listed with the objects */
void emitterEmit(Object *obj, ParticleEmitter *emitter, s32 updateRate) {
    s32 i;
    Particle *p;
    TrailParticle *point;
    const EmitterDesc *desc;

    desc = emitter->desc;
    if (emitter->flags & EMITTER_LINE) {
        p = particleMakeRibbon(obj, emitter, updateRate);
        if (p != NULL) {
            objectListAddParticle((Object *) p);
        }
        emitter->flags &= ~EMITTER_FRESH;
        emitter->count = MIN(emitter->count + emitterShare(FADE_STEP, updateRate), 255);
    } else if (emitter->flags & EMITTER_TRAIL) {
        if (emitter->count < emitter->count2) {
            point = (TrailParticle *) particleMakePoint(obj, emitter, updateRate);
            emitter->flags &= ~EMITTER_FRESH;
            if (point != NULL) {
                objectListAddParticle((Object *) point);
                point->index = emitter->count;
                point->p.flags |= PARTICLE_IN_TRAIL;
                emitter->u.trail.points[emitter->count] = &point->p;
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
