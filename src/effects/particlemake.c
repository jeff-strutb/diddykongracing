/* particlemake.c: makes one particle from an emitter's description (EmitterDesc) and its own
 * (ParticleDesc), and gives it its place in a pool.
 */
#include "particle.h"
#include "testprint.h"

#define UNITS 1.525878906e-05           /* a random 16.16 fixed number as a float */

/* EmitterDesc.randomFlags: which values are off by some */
#define RANDOM_DISTANCE 0x1
#define RANDOM_SOURCE_YAW 0x2
#define RANDOM_SOURCE_PITCH 0x4
#define RANDOM_SOURCE_ANGLE 0x6
#define RANDOM_SPEED 0x10
#define RANDOM_SPEED_YAW 0x20
#define RANDOM_SPEED_PITCH 0x40
#define RANDOM_SPEED_ANGLE 0x60
#define RANDOM_VEL_X 0x100
#define RANDOM_VEL_Y 0x200
#define RANDOM_VEL_Z 0x400
#define RANDOM_VELOCITY 0x700
#define RANDOM_YAW 0x800
#define RANDOM_PITCH 0x1000
#define RANDOM_ROLL 0x2000
#define RANDOM_ANGLE 0x3800
#define RANDOM_SPIN_YAW 0x4000
#define RANDOM_SPIN_PITCH 0x8000
#define RANDOM_SPIN_ROLL 0x10000
#define RANDOM_SPIN 0x1C000
#define RANDOM_SCALE 0x20000
#define RANDOM_SCALE_VEL 0x40000
#define RANDOM_FORWARD_SPEED 0x80000
#define RANDOM_R 0x100000
#define RANDOM_G 0x200000
#define RANDOM_B 0x400000
#define RANDOM_A 0x800000
#define RANDOM_COLOUR 0xF00000

/* Particle.movement */
#define MOVE_FROM_OWNER 4
#define MOVE_FORWARD 5

#define NO_TEXTURE -1
#define TEXTURE_CLEAR 4                 /* Texture.flags: it has see-through texels */

void memFree(void *data);
s32 randomRange(s32 low, s32 high);
void vecRotate(void *angle, Vec3f *point);
void vecRotateForward(void *angle, Vec3f *point);
f32 sqrtf(f32 x);
Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
Sprite *spriteLoad(s32 id, s32 flags);
void spriteFree(Sprite *sprite);

/* @implements 0x800B0010 us particleSetVelocity
   WHAT IT DOES: gives a new particle its velocity
   HOW: the description's own, plus or times its owner's, plus a speed along the emitter's speed
        angle turned with the owner; each with its random part
   WAITS: no
   entry: the particle, its owner, the emitter, the description; exit: the velocity set */
void particleSetVelocity(Particle *p, Object *obj, ParticleEmitter *emitter, EmitterDesc *desc) {
    s32 random;
    Vec3f speed;
    Vec3s angle;

    if (desc->flags & EMIT_HAS_VELOCITY) {
        p->vel.x = desc->velX;
        p->vel.y = desc->velY;
        p->vel.z = desc->velZ;
    } else {
        p->vel.x = 0.0f;
        p->vel.y = 0.0f;
        p->vel.z = 0.0f;
    }
    random = desc->randomFlags & RANDOM_VELOCITY;
    if (random) {
        if (random & RANDOM_VEL_X) {
            p->vel.x += (f32) randomRange(-desc->velXRandom, desc->velXRandom) * UNITS;
        }
        if (random & RANDOM_VEL_Y) {
            p->vel.y += (f32) randomRange(-desc->velYRandom, desc->velYRandom) * UNITS;
        }
        if (random & RANDOM_VEL_Z) {
            p->vel.z += (f32) randomRange(-desc->velZRandom, desc->velZRandom) * UNITS;
        }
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
        random = desc->randomFlags;
        if (random & RANDOM_SPEED) {
            speed.z += (f32) randomRange(-desc->speedRandom, desc->speedRandom) * UNITS;
        }
        if (random & RANDOM_SPEED_ANGLE) {
            angle.x = emitter->u.angles.speed.x;
            if (random & RANDOM_SPEED_YAW) {
                angle.x += randomRange(-desc->speedYawRandom, desc->speedYawRandom);
            }
            angle.y = emitter->u.angles.speed.y;
            if (random & RANDOM_SPEED_PITCH) {
                angle.y += randomRange(-desc->speedPitchRandom, desc->speedPitchRandom);
            }
            vecRotateForward(&angle, &speed);
        } else {
            vecRotateForward(&emitter->u.angles.speed, &speed);
        }
        vecRotate(p->owner, &speed);
        p->vel.x += speed.x;
        p->vel.y += speed.y;
        p->vel.z += speed.z;
    }
}

/* @implements 0x800B03C0 us particleSetPlace
   WHAT IT DOES: puts a new particle in its place
   HOW: the emitter's place, plus a distance along the emitter's source angle, turned with the
        owner. One that moves with its owner keeps the place unturned
   WAITS: no
   entry: the particle, its owner, the emitter, the description; exit: the place set */
void particleSetPlace(Particle *p, Object *obj, ParticleEmitter *emitter, EmitterDesc *desc) {
    s32 random;
    Vec3f source;
    Vec3s angle;

    p->local.x = emitter->x;
    p->local.y = emitter->y;
    p->local.z = emitter->z;
    p->from.forwardSpeed = desc->forwardSpeed;
    if (desc->randomFlags & RANDOM_FORWARD_SPEED) {
        p->from.forwardSpeed += (f32) randomRange(-desc->forwardSpeedRandom, desc->forwardSpeedRandom) * UNITS;
    }
    if (desc->flags & EMIT_FROM_DISTANCE) {
        source.x = 0.0f;
        source.y = 0.0f;
        source.z = -desc->distance;
        random = desc->randomFlags;
        if (random & RANDOM_DISTANCE) {
            source.z += (f32) randomRange(-desc->distanceRandom, desc->distanceRandom) * UNITS;
        }
        if (random & RANDOM_SOURCE_ANGLE) {
            angle.x = emitter->u.angles.source.x;
            if (random & RANDOM_SOURCE_YAW) {
                angle.x += randomRange(-desc->sourceYawRandom, desc->sourceYawRandom);
            }
            angle.y = emitter->u.angles.source.y;
            if (random & RANDOM_SOURCE_PITCH) {
                angle.y += randomRange(-desc->sourcePitchRandom, desc->sourcePitchRandom);
            }
            vecRotateForward(&angle, &source);
        } else {
            vecRotate(&emitter->u.angles.source, &source);
        }
        p->local.x += source.x;
        p->local.y += source.y;
        p->local.z += source.z;
    }
    if (p->movement != MOVE_FROM_OWNER) {
        vecRotate(obj, &p->local);
    }
    p->trans.x = p->local.x;
    p->trans.y = p->local.y;
    p->trans.z = p->local.z;
    if (p->movement == MOVE_FROM_OWNER) {
        vecRotate(obj, (Vec3f *) &p->trans.x);
    }
    p->trans.x += obj->trans.x;
    p->trans.y += obj->trans.y;
    p->trans.z += obj->trans.z;
}

/* @implements 0x800B0698 us particleMakePoint
   WHAT IT DOES: makes a point of a trail
   HOW: as particleMake, without most of the random parts
   WAITS: for a texture not loaded yet
   entry: the object, the emitter; exit: the particle, or NULL */
Particle *particleMakePoint(Object *obj, ParticleEmitter *emitter) {
    ParticleDesc *particle;
    Particle *p;
    ParticleModel *model;
    EmitterDesc *desc;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind != PARTICLE_TRAIL) {
        return NULL;
    }
    desc = emitter->desc;
    p = particleAlloc(PARTICLE_TRAIL);
    if (p == NULL) {
        return p;
    }
    p->cell = obj->cell;
    p->trans.flags = PARTICLE_MARK;
    p->movement = particle->movement;
    p->flags = particle->flags;
    p->owner = obj;
    ((TrailParticle *) p)->emitter = emitter;
    p->trans.scale = particle->scale * desc->scale;
    p->scaleVel = particle->scale * desc->scaleVel;
    p->lifetime = particle->lifetime;
    p->unreadFlag = 0;
    p->unreadValue = 0.0f;
    p->colour.c.r = particle->r;
    p->colour.c.g = particle->g;
    p->colour.c.b = particle->b;
    p->colour.c.a = particle->a;
    if ((p->flags & PARTICLE_SHADED) && obj->shading != NULL) {
        p->brightness = obj->shading->ambient * 255.0f;
    } else {
        p->brightness = 255;
    }
    p->opacityTimer = particle->opacityTimer;
    if (emitter->flags & EMITTER_OWN_OPACITY) {
        p->opacity = emitter->timer;
    } else {
        p->opacity = particle->opacity << 8;
    }
    if (particle->opacity < 255) {
        if (p->flags & PARTICLE_USE_FLAG_100) {
            p->trans.flags |= PARTICLE_CLEAR_100;
        } else {
            p->trans.flags |= PARTICLE_CLEAR_80;
        }
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = ((particle->opacityTarget << 8) - (p->opacity & 0xFFFF)) / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    particleSetPlace(p, obj, emitter, desc);
    if (desc->flags & EMIT_OWN_ANGLE) {
        p->trans.yaw = desc->yaw;
        p->trans.pitch = desc->pitch;
        p->trans.roll = desc->roll;
    } else {
        p->trans.yaw = obj->trans.yaw + desc->yaw;
        p->trans.pitch = obj->trans.pitch + desc->pitch;
        p->trans.roll = obj->trans.roll + desc->roll;
    }
    p->spinYaw = desc->spinYaw;
    p->spinPitch = desc->spinPitch;
    p->spinRoll = desc->spinRoll;
    particleSetVelocity(p, obj, emitter, desc);
    p->more.gravity = gParticleGravity[(p->flags >> 4) & 7];
    if (p->movement == MOVE_FORWARD) {
        p->from.forwardSpeed = sqrtf(p->vel.x * p->vel.x + p->vel.y * p->vel.y + p->vel.z * p->vel.z);
    }
    if (desc->flags & EMIT_TURN_SOURCE) {
        emitter->u.trail.sourceYaw += desc->sourceYawStep;
        emitter->u.trail.sourcePitch += desc->sourcePitchStep;
    }
    if (desc->flags & EMIT_TURN_SPEED) {
        emitter->u.trail.speedYaw += desc->speedYawStep;
        emitter->u.trail.speedPitch += desc->speedPitchStep;
    }
    p->frameStep = particle->frameStep;
    p->frame = 0;
    model = p->u.model;
    if (particle->textureId == NO_TEXTURE) {
        model->texture = NULL;
    } else {
        model->texture = textureLoad(particle->textureId);
        if (model->texture != NULL) {
            if (model->texture->flags & TEXTURE_CLEAR) {
                if (p->flags & PARTICLE_USE_FLAG_100) {
                    p->trans.flags |= PARTICLE_CLEAR_100;
                } else {
                    p->trans.flags |= PARTICLE_CLEAR_80;
                }
            }
            if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                p->frame = model->texture->frames - 1;
            }
        }
    }
    ((TrailParticle *) p)->buffer = 0;
    ((TrailParticle *) p)->type = particle->u.line.type;
    ((TrailParticle *) p)->built = FALSE;
    if (model->texture == NULL) {
        particleFree(p);
        return NULL;
    }
    return p;
}

/* @implements 0x800B0BAC us particleMakeRibbon
   WHAT IT DOES: makes a piece of a ribbon
   HOW: stands at the emitter's place; its two ends are made as its owner moves on
        (particleUpdateLine). The first vertex takes the next of the description's colours
   WAITS: for a texture not loaded yet
   entry: the object, the emitter; exit: the particle, or NULL */
Particle *particleMakeRibbon(Object *obj, ParticleEmitter *emitter) {
    ParticleDesc *particle;
    Particle *p;
    ParticleModel *model;
    EmitterDesc *desc;
    ColourCycle *colours;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind != PARTICLE_LINE) {
        return NULL;
    }
    desc = emitter->desc;
    colours = desc->colours;
    p = particleAlloc(PARTICLE_LINE);
    if (p == NULL) {
        return NULL;
    }
    p->cell = obj->cell;
    p->trans.flags = PARTICLE_MARK;
    p->movement = particle->movement;
    p->flags = particle->flags;
    p->owner = obj;
    p->from.emitter = emitter;
    p->trans.scale = particle->scale * desc->scale;
    p->scaleVel = particle->scale * desc->scaleVel;
    p->lifetime = particle->lifetime;
    p->unreadFlag = 0;
    p->unreadValue = 0.0f;
    if (gParticleColour != 0) {
        p->colour.word = gParticleColour;
    } else {
        p->colour.c.r = particle->r;
        p->colour.c.g = particle->g;
        p->colour.c.b = particle->b;
    }
    p->colour.c.a = particle->a;
    if ((p->flags & PARTICLE_SHADED) && obj->shading != NULL) {
        p->brightness = obj->shading->ambient * 255.0f;
    } else {
        p->brightness = 255;
    }
    p->opacityTimer = particle->opacityTimer;
    p->opacity = particle->opacity << 8;
    if (particle->opacity < 255) {
        if (p->flags & PARTICLE_USE_FLAG_100) {
            p->trans.flags |= PARTICLE_CLEAR_100;
        } else {
            p->trans.flags |= PARTICLE_CLEAR_80;
        }
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = ((particle->opacityTarget - particle->opacity) << 8) / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    emitter->u.place.x = emitter->x;
    emitter->u.place.y = emitter->y;
    emitter->u.place.z = emitter->z;
    vecRotate(obj, &emitter->u.place);
    emitter->u.place.x += obj->trans.x;
    emitter->u.place.y += obj->trans.y;
    emitter->u.place.z += obj->trans.z;
    p->more.line.built = 0;
    p->more.line.type = 0;
    p->more.line.unread = -1;
    p->frameStep = particle->frameStep;
    p->frame = 0;
    model = p->u.model;
    if (particle->textureId == NO_TEXTURE) {
        model->texture = NULL;
    } else {
        model->texture = textureLoad(particle->textureId);
        if (model->texture != NULL) {
            if (model->texture->flags & TEXTURE_CLEAR) {
                if (p->flags & PARTICLE_USE_FLAG_100) {
                    p->trans.flags |= PARTICLE_CLEAR_100;
                } else {
                    p->trans.flags |= PARTICLE_CLEAR_80;
                }
            }
            if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                p->frame = model->texture->frames - 1;
            }
        }
    }
    model->vertices->x = emitter->u.place.x;
    model->vertices->y = emitter->u.place.y;
    model->vertices->z = emitter->u.place.z;
    if (colours != NO_COLOURS) {
        emitter->colour++;
        if (emitter->colour >= colours->count) {
            emitter->colour = 0;
        }
        model->vertices->r = colours->steps[emitter->colour].r;
        model->vertices->g = colours->steps[emitter->colour].g;
        model->vertices->b = colours->steps[emitter->colour].b;
        model->vertices->a = emitter->count;
    } else {
        model->vertices->r = p->colour.c.r;
        model->vertices->g = p->colour.c.g;
        model->vertices->b = p->colour.c.b;
        model->vertices->a = emitter->count;
    }
    p->more.line.type = particle->u.line.type;
    p->more.line.unread = particle->u.line.unreadBits;
    p->trans.x = obj->trans.x;
    p->trans.y = obj->trans.y;
    p->trans.z = obj->trans.z;
    emitter->timer = 0;
    return p;
}

/* @implements 0x800B1130 us particleMake
   WHAT IT DOES: makes a particle that is a sprite, a square or a triangle
   HOW: each value from the two descriptions with its random part; the emitter's angles turn on
        after so many particles. The roll of the source angle grows by its start value, not by a
        step of its own
   WAITS: for a picture not loaded yet
   entry: the object, the emitter; exit: the particle, or NULL */
Particle *particleMake(Object *obj, ParticleEmitter *emitter) {
    s32 random;
    ParticleDesc *particle;
    EmitterDesc *desc;
    ParticleModel *model;
    Particle *p;
    ColourCycle *colours;
    f32 scale;
    s8 failed;

    particle = gParticleDescs[emitter->particleId];
    if (particle->kind == PARTICLE_LINE || particle->kind == PARTICLE_TRAIL) {
        return NULL;
    }
    desc = emitter->desc;
    colours = desc->colours;
    p = particleAlloc(particle->kind);
    if (p == NULL) {
        return p;
    }
    p->cell = obj->cell;
    p->trans.flags = PARTICLE_MARK;
    p->movement = particle->movement;
    p->flags = particle->flags;
    p->owner = obj;
    if ((p->flags & PARTICLE_SHADED) && obj->shading != NULL) {
        p->brightness = obj->shading->ambient * 255.0f;
    } else {
        p->brightness = 255;
    }
    scale = desc->scale;
    if (desc->randomFlags & RANDOM_SCALE) {
        scale += (f32) randomRange(-desc->scaleRandom, desc->scaleRandom) * UNITS;
    }
    p->trans.scale = particle->scale * scale;
    scale = desc->scaleVel;
    if (desc->randomFlags & RANDOM_SCALE_VEL) {
        scale += (f32) randomRange(-desc->scaleVelRandom, desc->scaleVelRandom) * UNITS;
    }
    if (desc->flags & EMIT_SCALE_BY_SPEED) {
        p->scaleVel = sqrtf(obj->velX * obj->velX + obj->velY * obj->velY + obj->velZ * obj->velZ) * scale * 0.1f;
    } else {
        p->scaleVel = particle->scale * scale;
    }
    p->lifetime = randomRange(-particle->u.lifetimeRandom, particle->u.lifetimeRandom) + particle->lifetime;
    p->unreadFlag = 0;
    p->unreadValue = 0.0f;
    if (gParticleColour != 0) {
        p->colour.word = gParticleColour;
    } else if (colours != NO_COLOURS) {
        emitter->colour++;
        if (emitter->colour >= colours->count) {
            emitter->colour = 0;
        }
        p->colour.c.r = colours->steps[emitter->colour].r;
        p->colour.c.g = colours->steps[emitter->colour].g;
        p->colour.c.b = colours->steps[emitter->colour].b;
        p->colour.c.a = colours->steps[emitter->colour].a;
    } else {
        p->colour.c.r = particle->r;
        p->colour.c.g = particle->g;
        p->colour.c.b = particle->b;
        p->colour.c.a = particle->a;
    }
    random = desc->randomFlags & RANDOM_COLOUR;
    if (random) {
        if (random & RANDOM_R) {
            p->colour.c.r += randomRange(-desc->rRandom, desc->rRandom);
        }
        if (random & RANDOM_G) {
            p->colour.c.g += randomRange(-desc->gRandom, desc->gRandom);
        }
        if (random & RANDOM_B) {
            p->colour.c.b += randomRange(-desc->bRandom, desc->bRandom);
        }
        if (random & RANDOM_A) {
            p->colour.c.a += randomRange(-desc->aRandom, desc->aRandom);
        }
    }
    p->opacityTimer = particle->opacityTimer;
    p->opacity = particle->opacity * gParticleOpacityScale;
    if (particle->opacity < 255) {
        if (p->flags & PARTICLE_USE_FLAG_100) {
            p->trans.flags |= PARTICLE_CLEAR_100;
        } else {
            p->trans.flags |= PARTICLE_CLEAR_80;
        }
    }
    if (p->opacityTimer < p->lifetime) {
        p->opacityVel = (particle->opacityTarget - particle->opacity) * gParticleOpacityScale / (p->lifetime - p->opacityTimer);
    } else {
        p->opacityVel = 0;
    }
    failed = FALSE;
    p->frameStep = particle->frameStep;
    if (p->kind == PARTICLE_SPRITE) {
        p->u.sprite = spriteLoad(particle->textureId, 0);
        if (p->u.sprite != NULL) {
            if (p->u.sprite->textures[0]->flags & TEXTURE_CLEAR) {
                if (p->flags & PARTICLE_USE_FLAG_100) {
                    p->trans.flags |= PARTICLE_CLEAR_100;
                } else {
                    p->trans.flags |= PARTICLE_CLEAR_80;
                }
            }
            if (desc->flags & EMIT_RANDOM_FRAME) {
                p->frame = randomRange(0, p->u.sprite->frameCount - 1) << 8;
                if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                    p->frame |= 0xFF;
                }
            } else if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                p->frame = (p->u.sprite->frameCount << 8) - 1;
            } else {
                p->frame = 0;
            }
        } else {
            failed = TRUE;
        }
    } else if (p->kind == PARTICLE_QUAD || p->kind == PARTICLE_TRIANGLE) {
        model = p->u.model;
        if (model != NULL) {
            model->texture = textureLoad(particle->textureId);
            if (model->texture != NULL) {
                if (model->texture->flags & TEXTURE_CLEAR) {
                    if (p->flags & PARTICLE_USE_FLAG_100) {
                        p->trans.flags |= PARTICLE_CLEAR_100;
                    } else {
                        p->trans.flags |= PARTICLE_CLEAR_80;
                    }
                }
                if (desc->flags & EMIT_RANDOM_FRAME) {
                    p->frame = randomRange(0, (model->texture->frames >> 8) - 1) << 8;
                    if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                        p->frame |= 0xFF;
                    }
                } else if ((p->flags & PARTICLE_ANIMATED) == PARTICLE_ANIM_BOUNCE) {
                    p->frame = model->texture->frames - 1;
                } else {
                    p->frame = 0;
                }
            } else {
                failed = TRUE;
            }
        }
    }
    if (!failed) {
        if (p->kind == PARTICLE_TRIANGLE) {
            particleFitTriangle(p);
        }
        if (p->kind == PARTICLE_QUAD) {
            particleFitQuad(p);
        }
    }
    particleSetPlace(p, obj, emitter, desc);
    if (desc->flags & EMIT_OWN_ANGLE) {
        p->trans.yaw = desc->yaw;
        p->trans.pitch = desc->pitch;
        p->trans.roll = desc->roll;
    } else {
        p->trans.yaw = obj->trans.yaw + desc->yaw;
        p->trans.pitch = obj->trans.pitch + desc->pitch;
        p->trans.roll = obj->trans.roll + desc->roll;
    }
    random = desc->randomFlags & RANDOM_ANGLE;
    if (random) {
        if (random & RANDOM_YAW) {
            p->trans.yaw += randomRange(-desc->yawRandom, desc->yawRandom);
        }
        if (random & RANDOM_PITCH) {
            p->trans.pitch += randomRange(-desc->pitchRandom, desc->pitchRandom);
        }
        if (random & RANDOM_ROLL) {
            p->trans.roll += randomRange(-desc->rollRandom, desc->rollRandom);
        }
    }
    p->spinYaw = desc->spinYaw;
    p->spinPitch = desc->spinPitch;
    p->spinRoll = desc->spinRoll;
    random = desc->randomFlags & RANDOM_SPIN;
    if (random) {
        if (random & RANDOM_SPIN_YAW) {
            p->spinYaw += randomRange(-desc->spinYawRandom, desc->spinYawRandom);
        }
        if (random & RANDOM_SPIN_PITCH) {
            p->spinPitch += randomRange(-desc->spinPitchRandom, desc->spinPitchRandom);
        }
        if (random & RANDOM_SPIN_ROLL) {
            p->spinRoll += randomRange(-desc->spinRollRandom, desc->spinRollRandom);
        }
    }
    particleSetVelocity(p, obj, emitter, desc);
    p->more.gravity = gParticleGravity[(p->flags >> 4) & 7];
    if (p->movement == MOVE_FORWARD) {
        p->from.forwardSpeed = sqrtf(p->vel.x * p->vel.x + p->vel.y * p->vel.y + p->vel.z * p->vel.z);
    }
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
    if (p->u.model == NULL) {
        particleFree(p);
        return NULL;
    }
    return p;
}

/* @implements 0x800B1CB8 us particleAlloc
   WHAT IT DOES: takes a free particle of a kind
   HOW: the first free one of its pool. The last is never given out; then a flag is set
   WAITS: no
   entry: the kind; exit: the particle, or NULL */
Particle *particleAlloc(s32 kind) {
    Particle *p;
    s32 i;

    p = NULL;
    i = 0;
    switch (kind) {
    case PARTICLE_SPRITE:
        if (gSpriteParticles != NULL) {
            if (gSpriteParticleCount >= gSpriteParticleMax - 1) {
                if (gSpriteParticlesFull == FALSE) {
                    testPrint("Sprite Particle buffer is full.\n");
                    gSpriteParticlesFull = TRUE;
                }
            } else {
                while (gSpriteParticles[i].kind != 0) {
                    i++;
                }
                gSpriteParticles[i].kind = PARTICLE_SPRITE;
                gSpriteParticleCount++;
                p = &gSpriteParticles[i];
            }
        }
        break;
    case PARTICLE_TRIANGLE:
        if (gTriParticles != NULL) {
            if (gTriParticleCount >= gTriParticleMax - 1) {
                if (gTriParticlesFull == FALSE) {
                    testPrint("Triangle Particle buffer is full.\n");
                    gTriParticlesFull = TRUE;
                }
            } else {
                while (gTriParticles[i].kind != 0) {
                    i++;
                }
                gTriParticles[i].kind = PARTICLE_TRIANGLE;
                gTriParticleCount++;
                p = &gTriParticles[i];
            }
        }
        break;
    case PARTICLE_QUAD:
        if (gQuadParticles != NULL) {
            if (gQuadParticleCount >= gQuadParticleMax - 1) {
                if (gQuadParticlesFull == FALSE) {
                    testPrint("Rectangle Particle buffer is full.\n");
                    gQuadParticlesFull = TRUE;
                }
            } else {
                while (gQuadParticles[i].kind != 0) {
                    i++;
                }
                gQuadParticles[i].kind = PARTICLE_QUAD;
                gQuadParticleCount++;
                p = &gQuadParticles[i];
            }
        }
        break;
    case PARTICLE_LINE:
        if (gLineParticles != NULL) {
            if (gLineParticleCount >= gLineParticleMax - 1) {
                if (gLineParticlesFull == FALSE) {
                    testPrint("Line Particle buffer is full.\n");
                    gLineParticlesFull = TRUE;
                }
            } else {
                while (gLineParticles[i].kind != 0) {
                    i++;
                }
                gLineParticles[i].kind = PARTICLE_LINE;
                gLineParticleCount++;
                p = &gLineParticles[i];
            }
        }
        break;
    case PARTICLE_TRAIL:
        if (gTrailParticles != NULL) {
            if (gTrailParticleCount >= gTrailParticleMax - 1) {
                if (gTrailParticlesFull == FALSE) {
                    testPrint("Point Particle buffer is full.\n");
                    gTrailParticlesFull = TRUE;
                }
            } else {
                while (gTrailParticles[i].p.kind != 0) {
                    i++;
                }
                gTrailParticles[i].p.kind = PARTICLE_TRAIL;
                gTrailParticleCount++;
                p = (Particle *) &gTrailParticles[i];
            }
        }
        break;
    default:
        testPrint("\n\nCan't allocate space for unknown particle type.");
        break;
    }
    if (p != NULL) {
        p->behaviorId = -1;
    }
    return p;
}

/* @implements 0x800B2040 us particleFree
   WHAT IT DOES: gives a particle back
   HOW: lets go of its picture; a point of a trail leaves the trail first
   WAITS: no
   entry: the particle; exit: its place is free */
void particleFree(Particle *p) {
    switch (p->kind) {
    case 0:
        testPrint("\n\nParticle has been freed twice, this is Super Safe, Honest!\n");
        break;
    case PARTICLE_SPRITE:
        if (gSpriteParticleCount > 0) {
            if (p->u.sprite != NULL) {
                spriteFree(p->u.sprite);
            }
            gSpriteParticleCount--;
            p->kind = 0;
        } else {
            testPrint("\n\nSprite Particle Buffer is empty.\n\n");
        }
        break;
    case PARTICLE_TRIANGLE:
        if (gTriParticleCount > 0) {
            if (p->u.model->texture != NULL) {
                textureFree(p->u.model->texture);
            }
            gTriParticleCount--;
            p->kind = 0;
        } else {
            testPrint("\n\nTriangle Particle Buffer is empty.\n\n");
        }
        break;
    case PARTICLE_QUAD:
        if (gQuadParticleCount > 0) {
            if (p->u.model->texture != NULL) {
                textureFree(p->u.model->texture);
            }
            gQuadParticleCount--;
            p->kind = 0;
        } else {
            testPrint("\n\nRectangle Particle Buffer is empty.\n\n");
        }
        break;
    case PARTICLE_LINE:
        if (gLineParticleCount > 0) {
            if (p->u.model->texture != NULL) {
                textureFree(p->u.model->texture);
            }
            gLineParticleCount--;
            p->kind = 0;
        } else {
            testPrint("\n\nLine Particle buffer is empty.\n\n");
        }
        break;
    case PARTICLE_TRAIL:
        if (gTrailParticleCount > 0) {
            particleLeaveTrail((TrailParticle *) p);
            if (p->u.model->texture != NULL) {
                textureFree(p->u.model->texture);
            }
            gTrailParticleCount--;
            p->kind = 0;
        } else {
            testPrint("\n\nPoint Particle buffer is empty.\n\n");
        }
        break;
    default:
        testPrint("\n\nCan't deallocate space for unknown particle type.\n\n");
        break;
    }
}

/* @implements 0x800B2260 us emitterFreeTrail
   WHAT IT DOES: takes a trail's list of points away
   HOW: its points end at once and forget the emitter
   WAITS: no
   entry: the emitter; exit: the list freed, if there was one */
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
    }
}
