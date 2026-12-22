/* particlemake.c: makes one particle from an emitter's description (EmitterDesc) and its own
 * (ParticleDesc), and gives it its place in a pool.
 */
#include "particle.h"
#include "tick.h"

#define UNITS 1.525878906e-05f          /* a random 16.16 fixed number as a float */

/* EmitterDesc.randomFlags: which values are off by some */
#define RANDOM_DISTANCE 0x1
#define RANDOM_SOURCE_YAW 0x2
#define RANDOM_SOURCE_PITCH 0x4
#define RANDOM_SOURCE_ANGLE 0x6
#define RANDOM_SPEED 0x10
#define RANDOM_SPEED_YAW 0x20
#define RANDOM_SPEED_PITCH 0x40
#define RANDOM_VEL_X 0x100
#define RANDOM_VEL_Y 0x200
#define RANDOM_VEL_Z 0x400
#define RANDOM_YAW 0x800
#define RANDOM_PITCH 0x1000
#define RANDOM_ROLL 0x2000
#define RANDOM_SPIN_YAW 0x4000
#define RANDOM_SPIN_PITCH 0x8000
#define RANDOM_SPIN_ROLL 0x10000
#define RANDOM_SCALE 0x20000
#define RANDOM_SCALE_VEL 0x40000
#define RANDOM_FORWARD_SPEED 0x80000
#define RANDOM_R 0x100000
#define RANDOM_G 0x200000
#define RANDOM_B 0x400000
#define RANDOM_A 0x800000

/* Particle.movement */
#define MOVE_FROM_OWNER 4
#define MOVE_FORWARD 5

#define NO_TEXTURE -1
#define TEXTURE_CLEAR 4                 /* Texture.flags: it has see-through texels */

/* offBy: a random amount either way
   Entry: the most, 16.16 fixed; exit: the amount */
static f32 offBy(s32 most) {
    return (f32) randomRange(-most, most) * UNITS;
}

/* emitterAngle: one of an emitter's two angles as the start of a transform, which is what the turning
   functions read
   A trail keeps its angles behind its list of points. The console read its speed angle one place too
   early there, and so does this: the yaw is the source's pitch, the pitch the speed's yaw
   Entry: the emitter, TRUE for the speed's, FALSE for the source's; exit: the transform, its other
   fields 0 */
static Transform emitterAngle(const ParticleEmitter *emitter, s32 speed) {
    Transform turn = { 0 };
    const Vec3s *angles;

    if (emitter->flags & EMITTER_TRAIL) {
        turn.yaw = speed ? emitter->u.trail.sourcePitch : emitter->u.trail.sourceYaw;
        turn.pitch = speed ? emitter->u.trail.speedYaw : emitter->u.trail.sourcePitch;
    } else {
        angles = speed ? &emitter->u.angles.speed : &emitter->u.angles.source;
        turn.yaw = angles->x;
        turn.pitch = angles->y;
        turn.roll = angles->z;
    }
    return turn;
}

/* particleSetVelocity: gives a new particle its velocity
   The description's own, plus or times its owner's, plus a speed along the emitter's speed angle turned
   with the owner; each with its random part. Velocities are a tick's
   Entry: the particle, its owner, the emitter, the description; exit: the velocity set */
static void particleSetVelocity(Particle *p, Object *obj, const ParticleEmitter *emitter, const EmitterDesc *desc) {
    s32 random;
    Vec3f speed;
    Transform angle;

    if (desc->flags & EMIT_HAS_VELOCITY) {
        p->vel.x = desc->velX;
        p->vel.y = desc->velY;
        p->vel.z = desc->velZ;
    } else {
        p->vel.x = 0.0f;
        p->vel.y = 0.0f;
        p->vel.z = 0.0f;
    }
    random = desc->randomFlags;
    if (random & RANDOM_VEL_X) {
        p->vel.x += offBy(desc->velXRandom);
    }
    if (random & RANDOM_VEL_Y) {
        p->vel.y += offBy(desc->velYRandom);
    }
    if (random & RANDOM_VEL_Z) {
        p->vel.z += offBy(desc->velZRandom);
    }
    switch (desc->flags & EMIT_HAS_VELOCITY) {
    case EMIT_ADD_VELOCITY:
        p->vel.x += obj->velX;
        p->vel.y += obj->velY;
        p->vel.z += obj->velZ;
        break;
    case EMIT_SCALE_VELOCITY:
        p->vel.x *= obj->velX;
        p->vel.y *= obj->velY;
        p->vel.z *= obj->velZ;
        break;
    }
    if (desc->flags & EMIT_WITH_SPEED) {
        speed.x = 0.0f;
        speed.y = 0.0f;
        speed.z = -desc->speed;
        if (random & RANDOM_SPEED) {
            speed.z += offBy(desc->speedRandom);
        }
        angle = emitterAngle(emitter, TRUE);
        if (random & RANDOM_SPEED_YAW) {
            angle.yaw += randomRange(-desc->speedYawRandom, desc->speedYawRandom);
        }
        if (random & RANDOM_SPEED_PITCH) {
            angle.pitch += randomRange(-desc->speedPitchRandom, desc->speedPitchRandom);
        }
        vecRotateForward(&angle, &speed);
        vecRotate(&p->owner->trans, &speed);
        p->vel.x += speed.x;
        p->vel.y += speed.y;
        p->vel.z += speed.z;
    }
}

/* particleSetPlace: puts a new particle in its place
   The emitter's place, plus a distance along the emitter's source angle, turned with the owner. One
   that moves with its owner keeps the place unturned
   Entry: the particle, its owner, the emitter, the description; exit: the place set */
static void particleSetPlace(Particle *p, Object *obj, const ParticleEmitter *emitter, const EmitterDesc *desc) {
    s32 random;
    Vec3f source;
    Transform angle;

    random = desc->randomFlags;
    p->local.x = emitter->x;
    p->local.y = emitter->y;
    p->local.z = emitter->z;
    p->from.forwardSpeed = desc->forwardSpeed;
    if (random & RANDOM_FORWARD_SPEED) {
        p->from.forwardSpeed += offBy(desc->forwardSpeedRandom);
    }
    if (desc->flags & EMIT_FROM_DISTANCE) {
        source.x = 0.0f;
        source.y = 0.0f;
        source.z = -desc->distance;
        if (random & RANDOM_DISTANCE) {
            source.z += offBy(desc->distanceRandom);
        }
        angle = emitterAngle(emitter, FALSE);
        if (random & RANDOM_SOURCE_ANGLE) {
            if (random & RANDOM_SOURCE_YAW) {
                angle.yaw += randomRange(-desc->sourceYawRandom, desc->sourceYawRandom);
            }
            if (random & RANDOM_SOURCE_PITCH) {
                angle.pitch += randomRange(-desc->sourcePitchRandom, desc->sourcePitchRandom);
            }
            vecRotateForward(&angle, &source);
        } else {
            vecRotate(&angle, &source);
        }
        p->local.x += source.x;
        p->local.y += source.y;
        p->local.z += source.z;
    }
    source = p->local;
    vecRotate(&obj->trans, &source);
    if (p->movement != MOVE_FROM_OWNER) {
        p->local = source;
    }
    p->trans.x = source.x + obj->trans.x;
    p->trans.y = source.y + obj->trans.y;
    p->trans.z = source.z + obj->trans.z;
}

/* particleSetClear: marks a particle as see-through, so that it is drawn after what is solid
   Entry: the particle; exit: Transform.flags */
void particleSetClear(Particle *p) {
    if (p->flags & PARTICLE_USE_FLAG_100) {
        p->trans.flags |= PARTICLE_CLEAR_100;
    } else {
        p->trans.flags |= PARTICLE_CLEAR_80;
    }
}

/* particleStart: what all particles have in common
   Entry: the new particle, its owner, its description; exit: its way of moving, how bright it is, its
   first frame */
static void particleStart(Particle *p, Object *obj, const ParticleDesc *particle) {
    p->cell = obj->cell;
    p->trans.flags = PARTICLE_MARK;
    p->movement = particle->movement;
    p->flags = particle->flags;
    p->owner = obj;
    p->ptc_38 = 0;
    p->ptc_34 = 0.0f;
    p->opacityTimer = particle->opacityTimer;
    p->frameStep = particle->frameStep;
    p->frame = 0;
    p->brightness = 255;
    if ((p->flags & PARTICLE_SHADED) && obj->shading != NULL) {
        p->brightness = obj->shading->ambient * 255.0f;
    }
}

/* particleSetColour: gives a particle a colour
   gParticleColour when there is one, else the description's
   Entry: the particle, its description; exit: its colour */
static void particleSetColour(Particle *p, const ParticleDesc *particle) {
    if (gParticleColour != 0) {
        p->colour.r = gParticleColour >> 24;
        p->colour.g = gParticleColour >> 16;
        p->colour.b = gParticleColour >> 8;
        p->colour.a = gParticleColour;
    } else {
        p->colour.r = particle->r;
        p->colour.g = particle->g;
        p->colour.b = particle->b;
        p->colour.a = particle->a;
    }
}

/* particleSetAngle: turns a new particle
   Entry: the particle, its owner, the emitter's description; exit: its angles and how they change */
static void particleSetAngle(Particle *p, const Object *obj, const EmitterDesc *desc) {
    p->trans.yaw = desc->yaw;
    p->trans.pitch = desc->pitch;
    p->trans.roll = desc->roll;
    if (!(desc->flags & EMIT_OWN_ANGLE)) {
        p->trans.yaw += obj->trans.yaw;
        p->trans.pitch += obj->trans.pitch;
        p->trans.roll += obj->trans.roll;
    }
    p->spinYaw = desc->spinYaw;
    p->spinPitch = desc->spinPitch;
    p->spinRoll = desc->spinRoll;
}

/* particleSetPull: the last of a particle's motion: its gravity, and its speed if it flies ahead
   Entry: the particle with its velocity; exit: both set */
static void particleSetPull(Particle *p) {
    p->more.gravity = gParticleGravity[(p->flags >> 4) & 7];
    if (p->movement == MOVE_FORWARD) {
        p->from.forwardSpeed = sqrtf(p->vel.x * p->vel.x + p->vel.y * p->vel.y + p->vel.z * p->vel.z);
    }
}

/* stripSetTexture: gives a piece of a ribbon or a point of a trail its texture
   Entry: the particle, its description; exit: its model's texture or NULL, its first frame */
static void stripSetTexture(Particle *p, const ParticleDesc *particle) {
    Texture *texture;

    texture = NULL;
    if (particle->textureId != NO_TEXTURE) {
        texture = textureLoad(particle->textureId);
        if (texture != NULL) {
            if (texture->flags & TEXTURE_CLEAR) {
                particleSetClear(p);
            }
            if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                p->frame = texture->frames - 1;
            }
        }
    }
    p->u.model->texture = texture;
}

/* emitterShare: a call's share of what an emitter does in one of the console's frames
   Entry: a whole number for a frame, the ticks gone; exit: all of it for two ticks, and for one tick
   such a part that two of them make it whole */
s32 emitterShare(s32 amount, s32 updateRate) {
    if (updateRate == 1) {
        return gTickWhole ? amount - amount / 2 : amount / 2;
    }
    return amount * updateRate / 2;
}

/* particleMakePoint: makes a point of a trail
   As particleMake, without most of the random parts
   Entry: the object, the emitter, the ticks gone; exit: the particle, or NULL */
Particle *particleMakePoint(Object *obj, ParticleEmitter *emitter, s32 updateRate) {
    const ParticleDesc *particle;
    const EmitterDesc *desc;
    Particle *p;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind != PARTICLE_TRAIL) {
        return NULL;
    }
    desc = emitter->desc;
    p = particleAlloc(PARTICLE_TRAIL);
    if (p == NULL) {
        return NULL;
    }
    ((TrailParticle *) p)->emitter = NULL;
    ((TrailParticle *) p)->built = FALSE;
    particleStart(p, obj, particle);
    p->trans.scale = particle->scale * desc->scale;
    p->scaleVel = particle->scale * desc->scaleVel;
    p->lifetime = particle->lifetime;
    p->colour.r = particle->r;
    p->colour.g = particle->g;
    p->colour.b = particle->b;
    p->colour.a = particle->a;
    if (emitter->flags & EMITTER_OWN_OPACITY) {
        p->opacity = emitter->timer;
    } else {
        p->opacity = particle->opacity << 8;
    }
    if (particle->opacity < 255) {
        particleSetClear(p);
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = ((particle->opacityTarget << 8) - (p->opacity & 0xFFFF)) / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    particleSetPlace(p, obj, emitter, desc);
    particleSetAngle(p, obj, desc);
    particleSetVelocity(p, obj, emitter, desc);
    particleSetPull(p);
    if (desc->flags & EMIT_TURN_SOURCE) {
        emitter->u.trail.sourceYaw += emitterShare(desc->sourceYawStep, updateRate);
        emitter->u.trail.sourcePitch += emitterShare(desc->sourcePitchStep, updateRate);
    }
    if (desc->flags & EMIT_TURN_SPEED) {
        emitter->u.trail.speedYaw += emitterShare(desc->speedYawStep, updateRate);
        emitter->u.trail.speedPitch += emitterShare(desc->speedPitchStep, updateRate);
    }
    stripSetTexture(p, particle);
    if (p->u.model->texture == NULL) {
        particleFree(p);
        return NULL;
    }
    ((TrailParticle *) p)->emitter = emitter;
    return p;
}

/* ribbonColour: colours a vertex as the ribbon is coloured where its emitter is now
   The description's colours go on by one with each of the console's frames; a tick in the middle of a
   frame lies halfway between two of them
   Entry: the emitter, the ribbon's piece, the vertex; exit: the vertex' colour, as solid as the emitter says */
void ribbonColour(const ParticleEmitter *emitter, const Particle *p, Vertex *vertex) {
    const ColourCycle *colours;
    s32 now;
    s32 next;

    colours = emitter->desc->colours;
    if (colours != NO_COLOURS) {
        now = emitter->colour;
        next = now;
        if (!gTickWhole) {
            next = now + 1 < colours->count ? now + 1 : 0;
        }
        vertex->r = (colours->steps[now].r + colours->steps[next].r) / 2;
        vertex->g = (colours->steps[now].g + colours->steps[next].g) / 2;
        vertex->b = (colours->steps[now].b + colours->steps[next].b) / 2;
    } else {
        vertex->r = p->colour.r;
        vertex->g = p->colour.g;
        vertex->b = p->colour.b;
    }
    vertex->a = emitter->count;
}

/* particleMakeRibbon: makes a piece of a ribbon
   Stands at the emitter's place; its two ends are made as its owner moves on (particleUpdate). All its
   vertices lie there at first, so that between two ticks each end grows out of the one before
   Entry: the object, the emitter, the ticks gone; exit: the particle, or NULL */
Particle *particleMakeRibbon(Object *obj, ParticleEmitter *emitter, s32 updateRate) {
    const ParticleDesc *particle;
    const EmitterDesc *desc;
    Particle *p;
    Vertex *vertices;
    s32 i;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind != PARTICLE_LINE) {
        return NULL;
    }
    desc = emitter->desc;
    p = particleAlloc(PARTICLE_LINE);
    if (p == NULL) {
        return NULL;
    }
    particleStart(p, obj, particle);
    p->from.emitter = emitter;
    p->trans.scale = particle->scale * desc->scale;
    p->scaleVel = particle->scale * desc->scaleVel;
    p->lifetime = particle->lifetime;
    particleSetColour(p, particle);
    p->colour.a = particle->a;
    p->opacity = particle->opacity << 8;
    if (particle->opacity < 255) {
        particleSetClear(p);
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = ((particle->opacityTarget - particle->opacity) << 8) / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    emitter->u.place.x = emitter->x;
    emitter->u.place.y = emitter->y;
    emitter->u.place.z = emitter->z;
    vecRotate(&obj->trans, &emitter->u.place);
    emitter->u.place.x += obj->trans.x;
    emitter->u.place.y += obj->trans.y;
    emitter->u.place.z += obj->trans.z;
    stripSetTexture(p, particle);
    if (desc->colours != NO_COLOURS && (gTickWhole || updateRate > 1)) {
        emitter->colour++;
        if (emitter->colour >= desc->colours->count) {
            emitter->colour = 0;
        }
    }
    vertices = p->u.model->vertices;
    particleVertex(&vertices[0], emitter->u.place.x, emitter->u.place.y, emitter->u.place.z, 0, 0, 0, 0);
    ribbonColour(emitter, p, &vertices[0]);
    for (i = 1; i < p->u.model->vertexCount; i++) {
        vertices[i] = vertices[0];
    }
    p->more.line.built = 0;
    p->more.line.type = particle->u.line.type;
    p->trans.x = obj->trans.x;
    p->trans.y = obj->trans.y;
    p->trans.z = obj->trans.z;
    emitter->timer = 0;
    return p;
}

/* particleSetPicture: gives a particle that is a sprite, a square or a triangle its picture
   Entry: the particle, the two descriptions; exit: its sprite or texture and its first frame; FALSE
   when there is no such sprite */
static s32 particleSetPicture(Particle *p, const ParticleDesc *particle, const EmitterDesc *desc) {
    Texture *texture;
    s32 frames;

    if (p->kind == PARTICLE_SPRITE) {
        p->u.sprite = spriteLoad(particle->textureId, 0);
        if (p->u.sprite == NULL) {
            return FALSE;
        }
        texture = p->u.sprite->textures[0];
        frames = p->u.sprite->frameCount;
    } else {
        texture = textureLoad(particle->textureId);
        p->u.model->texture = texture;
        if (texture == NULL) {
            return TRUE;
        }
        frames = texture->frames >> 8;
    }
    if (texture->flags & TEXTURE_CLEAR) {
        particleSetClear(p);
    }
    if (desc->flags & EMIT_RANDOM_FRAME) {
        p->frame = randomRange(0, frames - 1) << 8;
        if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
            p->frame |= 0xFF;
        }
    } else if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
        p->frame = (frames << 8) - 1;
    }
    if (p->kind == PARTICLE_TRIANGLE) {
        particleFitTriangle(p);
    } else if (p->kind == PARTICLE_QUAD) {
        particleFitQuad(p);
    }
    return TRUE;
}

/* particleMake: makes a particle that is a sprite, a square or a triangle
   Each value from the two descriptions with its random part; the emitter's angles turn on after so many
   particles. The roll of the source angle grows by its start value, not by a step of its own
   Entry: the object, the emitter; exit: the particle, or NULL */
Particle *particleMake(Object *obj, ParticleEmitter *emitter) {
    s32 random;
    const ParticleDesc *particle;
    const EmitterDesc *desc;
    const ColourCycle *colours;
    Particle *p;
    f32 scale;
    s32 pictured;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind == PARTICLE_LINE || particle->kind == PARTICLE_TRAIL) {
        return NULL;
    }
    desc = emitter->desc;
    random = desc->randomFlags;
    colours = desc->colours;
    p = particleAlloc(particle->kind);
    if (p == NULL) {
        return NULL;
    }
    particleStart(p, obj, particle);
    scale = desc->scale;
    if (random & RANDOM_SCALE) {
        scale += offBy(desc->scaleRandom);
    }
    p->trans.scale = particle->scale * scale;
    scale = desc->scaleVel;
    if (random & RANDOM_SCALE_VEL) {
        scale += offBy(desc->scaleVelRandom);
    }
    if (desc->flags & EMIT_SCALE_BY_SPEED) {
        p->scaleVel = sqrtf(obj->velX * obj->velX + obj->velY * obj->velY + obj->velZ * obj->velZ) * scale * 0.1f;
    } else {
        p->scaleVel = particle->scale * scale;
    }
    p->lifetime = randomRange(-particle->u.lifetimeRandom, particle->u.lifetimeRandom) + particle->lifetime;
    particleSetColour(p, particle);
    if (gParticleColour == 0 && colours != NO_COLOURS) {
        emitter->colour++;
        if (emitter->colour >= colours->count) {
            emitter->colour = 0;
        }
        p->colour.r = colours->steps[emitter->colour].r;
        p->colour.g = colours->steps[emitter->colour].g;
        p->colour.b = colours->steps[emitter->colour].b;
        p->colour.a = colours->steps[emitter->colour].a;
    }
    if (random & RANDOM_R) {
        p->colour.r += randomRange(-desc->rRandom, desc->rRandom);
    }
    if (random & RANDOM_G) {
        p->colour.g += randomRange(-desc->gRandom, desc->gRandom);
    }
    if (random & RANDOM_B) {
        p->colour.b += randomRange(-desc->bRandom, desc->bRandom);
    }
    if (random & RANDOM_A) {
        p->colour.a += randomRange(-desc->aRandom, desc->aRandom);
    }
    p->opacity = particle->opacity * gParticleOpacityScale;
    if (particle->opacity < 255) {
        particleSetClear(p);
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = (particle->opacityTarget - particle->opacity) * gParticleOpacityScale / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    pictured = particleSetPicture(p, particle, desc);
    particleSetPlace(p, obj, emitter, desc);
    particleSetAngle(p, obj, desc);
    if (random & RANDOM_YAW) {
        p->trans.yaw += randomRange(-desc->yawRandom, desc->yawRandom);
    }
    if (random & RANDOM_PITCH) {
        p->trans.pitch += randomRange(-desc->pitchRandom, desc->pitchRandom);
    }
    if (random & RANDOM_ROLL) {
        p->trans.roll += randomRange(-desc->rollRandom, desc->rollRandom);
    }
    if (random & RANDOM_SPIN_YAW) {
        p->spinYaw += randomRange(-desc->spinYawRandom, desc->spinYawRandom);
    }
    if (random & RANDOM_SPIN_PITCH) {
        p->spinPitch += randomRange(-desc->spinPitchRandom, desc->spinPitchRandom);
    }
    if (random & RANDOM_SPIN_ROLL) {
        p->spinRoll += randomRange(-desc->spinRollRandom, desc->spinRollRandom);
    }
    particleSetVelocity(p, obj, emitter, desc);
    particleSetPull(p);
    if (desc->flags & EMIT_TURN_SOURCE) {
        emitter->count++;
        if (emitter->count >= desc->sourcePeriod) {
            emitter->u.angles.source.x += desc->sourceYawStep;
            emitter->u.angles.source.y += desc->sourcePitchStep;
            emitter->u.angles.source.z += desc->sourceRoll;
            emitter->count -= desc->sourcePeriod;
        }
    }
    if (desc->flags & EMIT_TURN_SPEED) {
        emitter->count2++;
        if (emitter->count2 >= desc->speedPeriod) {
            emitter->u.angles.speed.x += desc->speedYawStep;
            emitter->u.angles.speed.y += desc->speedPitchStep;
            emitter->u.angles.speed.z += desc->speedRollStep;
            emitter->count2 -= desc->speedPeriod;
        }
    }
    if (!pictured) {
        particleFree(p);
        return NULL;
    }
    return p;
}

/* particleAlloc: takes a free particle of a kind
   The first free one of its pool; the last is never given out. The number it gets keeps the drawing
   from blending it with what had its place before
   Entry: the kind; exit: the particle with a serial number of its own, or NULL */
Particle *particleAlloc(s32 kind) {
    ParticlePool *pool;
    Particle *p;
    s32 i;

    pool = particlePool(kind);
    if (pool == NULL || pool->memory == NULL || pool->count >= pool->max - 1) {
        return NULL;
    }
    for (i = 0; i < pool->max; i++) {
        p = (Particle *) (pool->memory + i * pool->size);
        if (p->kind == 0) {
            p->kind = kind;
            p->behaviorId = -1;
            objectNewSerial((Object *) p);
            pool->count++;
            return p;
        }
    }
    return NULL;
}

/* particleFree: gives a particle back
   Lets go of its picture; a point of a trail leaves the trail first
   Entry: the particle; exit: its place is free */
void particleFree(Particle *p) {
    ParticlePool *pool;

    pool = particlePool(p->kind);
    if (pool == NULL || pool->count <= 0) {
        return;
    }
    if (p->kind == PARTICLE_TRAIL) {
        particleLeaveTrail((TrailParticle *) p);
    }
    if (p->kind == PARTICLE_SPRITE) {
        if (p->u.sprite != NULL) {
            spriteFree(p->u.sprite);
        }
    } else if (p->u.model->texture != NULL) {
        textureFree(p->u.model->texture);
    }
    pool->count--;
    p->kind = 0;
}

/* emitterFreeTrail: takes a trail's list of points away
   Its points end at once and forget the emitter
   Entry: the emitter; exit: the list freed, if there was one */
void emitterFreeTrail(ParticleEmitter *emitter) {
    s32 i;
    TrailParticle *point;

    if ((emitter->flags & EMITTER_TRAIL) && emitter->u.trail.points != NULL) {
        for (i = 0; i < emitter->count; i++) {
            point = (TrailParticle *) emitter->u.trail.points[i];
            point->p.lifetime = 0;
            point->emitter = NULL;
        }
        memFree(emitter->u.trail.points);
        emitter->u.trail.points = NULL;
        emitter->count = 0;
    }
}
