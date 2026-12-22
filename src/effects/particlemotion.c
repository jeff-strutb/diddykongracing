/* particlemotion.c: moves a particle on each frame. Its description names one of five ways to move;
 * a ribbon does not move, it only gains its two ends as its owner leaves it behind.
 */
#include "particle.h"

/* Particle.movement; any other number moves freely */
#define MOVE_PUSHED 2
#define MOVE_AT_ARM 3
#define MOVE_FROM_OWNER 4
#define MOVE_FORWARD 5

/* Particle.more.line.type: which way a ribbon is wide */
#define LINE_ALONG_X 0
#define LINE_ALONG_Y 1
#define LINE_ALONG_Z 2

void vecRotate(void *angle, Vec3f *point);
void vecRotateForward(void *angle, Vec3f *point);
f32 sqrtf(f32 x);
BoundingBox *blockGetBounds(s32 cell);
s32 blockAt(f32 x, f32 y, f32 z);
void objectFree(Object *obj);

/* @implements 0x800B22FC us particleUpdate
   WHAT IT DOES: moves a particle on and ends it when its time is over
   HOW: runs its frames, moves it, finds its cell again when it leaves the last one, then lets the
        opacity go to its target once the wait before it is over. A trail's point whose emitter is
        gone stays where it is
   WAITS: no
   entry: the particle, the ticks; exit: it is moved, or given back */
void particleUpdate(Particle *p, s32 updateRate) {
    BoundingBox *bounds;
    TrailParticle *point;

    gParticleRate = updateRate;
    point = NULL;
    if (p->kind == PARTICLE_LINE) {
        particleUpdateLine(p);
        return;
    }
    if ((p->flags & PARTICLE_ANIMATED) && gParticleRate > 0) {
        particleAnimate(p);
    }
    if (p->kind == PARTICLE_TRAIL) {
        point = (TrailParticle *) p;
        point->buffer = 1 - point->buffer;
        point->built = FALSE;
    }
    if (point == NULL || (point != NULL && point->emitter != NULL)) {
        if (p->movement == MOVE_PUSHED) {
            particleMovePushed(p);
        } else if (p->movement == MOVE_AT_ARM) {
            particleMoveAtArm(p);
        } else if (p->movement == MOVE_FROM_OWNER) {
            particleMoveFromOwner(p);
        } else if (p->movement == MOVE_FORWARD) {
            particleMoveForward(p);
        } else {
            particleMoveFree(p);
        }
    }
    bounds = blockGetBounds(p->cell);
    if (bounds != NULL) {
        if (p->trans.x < bounds->x1 || p->trans.x > bounds->x2 ||
            p->trans.y < bounds->y1 || p->trans.y > bounds->y2 ||
            p->trans.z < bounds->z1 || p->trans.z > bounds->z2) {
            p->cell = blockAt(p->trans.x, p->trans.y, p->trans.z);
        }
    } else {
        p->cell = blockAt(p->trans.x, p->trans.y, p->trans.z);
    }
    p->lifetime -= gParticleRate;
    if (p->lifetime <= 0) {
        objectFree((Object *) p);
    } else if (p->opacityTimer == 0) {
        p->opacity += gParticleRate * p->opacityVel;
        if (p->opacity < 255) {
            if (p->flags & PARTICLE_USE_FLAG_100) {
                p->trans.flags |= PARTICLE_CLEAR_100;
            } else {
                p->trans.flags |= PARTICLE_CLEAR_80;
            }
        }
    } else {
        p->opacityTimer -= gParticleRate;
        if (p->opacityTimer < 0) {
            p->opacity -= p->opacityTimer * p->opacityVel;
            p->opacityTimer = 0;
        }
    }
}

/* @implements 0x800B263C us particleLeaveTrail
   WHAT IT DOES: takes a point out of its trail
   HOW: moves the later points down in the emitter's list and tells each its new place
   WAITS: no
   entry: the point; exit: the list without it */
void particleLeaveTrail(TrailParticle *p) {
    s32 i;
    ParticleEmitter *emitter;

    emitter = p->emitter;
    if (emitter != NULL && emitter->count != 0 && (Particle *) p == emitter->u.trail.points[p->index]) {
        emitter->count--;
        for (i = p->index; i < emitter->count; i++) {
            emitter->u.trail.points[i] = emitter->u.trail.points[i + 1];
            p = (TrailParticle *) emitter->u.trail.points[i];
            p->index = i;
        }
    }
}

/* @implements 0x800B26E0 us particleUpdateLine
   WHAT IT DOES: works a piece of a ribbon
   HOW: in its first two frames it gets the two ends, each across the emitter's place, wide by the
        scale; from then on it only fades and ends
   WAITS: no
   entry: the particle, gParticleRate; exit: its vertices or its opacity, or given back */
void particleUpdateLine(Particle *p) {
    f32 side[3];
    f32 length;
    f32 size;
    ParticleModel *model;
    Object *owner;
    ParticleEmitter *emitter;
    ColourCycle *colours;

    model = NULL;
    owner = p->owner;
    if (owner != NULL) {
        emitter = p->from.emitter;
        colours = emitter->desc->colours;
        model = p->u.model;
    }
    if (p->more.line.built < 2 && owner != NULL) {
        if (emitter->desc->flags & EMIT_SCALE_BY_SPEED) {
            length = sqrtf(owner->velX * owner->velX + owner->velY * owner->velY + owner->velZ * owner->velZ);
            size = p->trans.scale * length * 0.1f;
        } else {
            size = p->trans.scale;
        }
        if (!(p->flags & PARTICLE_ALONG_PATH)) {
            side[0] = 0.0f;
            side[1] = 0.0f;
            side[2] = 0.0f;
            switch (p->more.line.type) {
            default:
                side[0] = size;
                break;
            case LINE_ALONG_Z:
                side[2] = size;
                break;
            case LINE_ALONG_Y:
                side[1] = size;
                break;
            }
            vecRotate(owner, (Vec3f *) side);
        } else {
            side[0] = owner->velX;
            side[1] = owner->velY;
            side[2] = owner->velZ;
            length = side[0] * side[0] + side[1] * side[1] + side[2] * side[2];
            if (length < 0.01f) {
                length = 1.0f;
            } else {
                length = size / sqrtf(length);
            }
            side[0] *= length;
            side[1] *= length;
            side[2] *= length;
            switch (p->more.line.type) {
            case LINE_ALONG_X:
                length = side[0];
                side[0] = -side[2];
                side[2] = length;
                break;
            case LINE_ALONG_Y:
                length = side[1];
                side[1] = -side[2];
                side[2] = length;
                break;
            }
        }
        if (model != NULL && p->more.line.built == 0) {
            model->vertices[1].x = side[0] + emitter->u.place.x;
            model->vertices[1].y = side[1] + emitter->u.place.y;
            model->vertices[1].z = side[2] + emitter->u.place.z;
            model->vertices[1].r = model->vertices[0].r;
            model->vertices[1].g = model->vertices[0].g;
            model->vertices[1].b = model->vertices[0].b;
            model->vertices[1].a = emitter->count;
            model->vertices[2].x = emitter->u.place.x;
            model->vertices[2].y = emitter->u.place.y;
            model->vertices[2].z = emitter->u.place.z;
            if (colours != NO_COLOURS) {
                model->vertices[2].r = colours->steps[emitter->colour].r;
                model->vertices[2].g = colours->steps[emitter->colour].g;
                model->vertices[2].b = colours->steps[emitter->colour].b;
                model->vertices[2].a = emitter->count;
            } else {
                model->vertices[2].r = p->colour.c.r;
                model->vertices[2].g = p->colour.c.g;
                model->vertices[2].b = p->colour.c.b;
                model->vertices[2].a = emitter->count;
            }
            model->vertices[3].x = emitter->u.place.x - side[0];
            model->vertices[3].y = emitter->u.place.y - side[1];
            model->vertices[3].z = emitter->u.place.z - side[2];
            model->vertices[3].r = model->vertices[0].r;
            model->vertices[3].g = model->vertices[0].g;
            model->vertices[3].b = model->vertices[0].b;
            model->vertices[3].a = emitter->count;
            p->more.line.built = 1;
        } else if (model != NULL) {
            model->vertices[4].x = side[0] + emitter->u.place.x;
            model->vertices[4].y = side[1] + emitter->u.place.y;
            model->vertices[4].z = side[2] + emitter->u.place.z;
            model->vertices[4].r = model->vertices[2].r;
            model->vertices[4].g = model->vertices[2].g;
            model->vertices[4].b = model->vertices[2].b;
            model->vertices[4].a = emitter->count;
            model->vertices[5].x = emitter->u.place.x - side[0];
            model->vertices[5].y = emitter->u.place.y - side[1];
            model->vertices[5].z = emitter->u.place.z - side[2];
            model->vertices[5].r = model->vertices[2].r;
            model->vertices[5].g = model->vertices[2].g;
            model->vertices[5].b = model->vertices[2].b;
            model->vertices[5].a = emitter->count;
            p->more.line.built = 2;
        }
    } else {
        p->lifetime -= gParticleRate;
        if (p->lifetime <= 0) {
            objectFree((Object *) p);
        } else if (p->opacityTimer == 0) {
            p->opacity += gParticleRate * p->opacityVel;
            if (p->opacity < 255) {
                if (p->flags & PARTICLE_USE_FLAG_100) {
                    p->trans.flags |= PARTICLE_CLEAR_100;
                } else {
                    p->trans.flags |= PARTICLE_CLEAR_80;
                }
            }
        } else {
            p->opacityTimer -= gParticleRate;
            if (p->opacityTimer < 0) {
                p->opacity -= p->opacityTimer * p->opacityVel;
                p->opacityTimer = 0;
            }
        }
    }
    if (model != NULL && model->texture != NULL && (p->flags & PARTICLE_ANIMATED) && gParticleRate > 0) {
        particleAnimate(p);
    }
}

/* @implements 0x800B2FBC us particleAnimate
   WHAT IT DOES: runs a particle's frames
   HOW: a step each tick. At the last frame it turns back, starts again or stops there; running
        back it turns, starts again from the end or stops at the first
   WAITS: no
   entry: the particle, gParticleRate; exit: its frame, and its flags when it stops or turns */
void particleAnimate(Particle *p) {
    s32 i;
    s32 running;
    s32 frames;
    s32 loop;
    s32 bounce;
    s32 wrap;
    s32 back;

    running = -1;
    i = 0;
    if (p->kind == PARTICLE_SPRITE) {
        frames = p->u.sprite->frameCount;
        frames <<= 8;
    } else {
        frames = p->u.model->texture->frames;
    }
    loop = p->flags & PARTICLE_ANIM_LOOP;
    bounce = p->flags & PARTICLE_ANIM_BOUNCE;
    wrap = p->flags & PARTICLE_ANIM_WRAP;
    back = p->flags & PARTICLE_ANIM_BACK;
    while (i++ < gParticleRate && running) {
        if (!back) {
            p->frame += p->frameStep;
            if (p->frame >= frames) {
                if (bounce) {
                    p->frame = (frames << 1) - p->frame - 1;
                    back = TRUE;
                    p->flags |= PARTICLE_ANIM_BACK;
                } else if (wrap) {
                    p->frame -= frames;
                } else {
                    p->frame = frames - 1;
                    running = FALSE;
                    p->flags &= ~PARTICLE_ANIMATED;
                }
            }
        } else {
            p->frame -= p->frameStep;
            if (p->frame < 0) {
                if (wrap) {
                    if (loop) {
                        p->frame = -p->frame;
                        back = FALSE;
                        p->flags &= ~PARTICLE_ANIM_BACK;
                    } else {
                        p->frame += frames;
                    }
                } else {
                    p->frame = 0;
                    running = FALSE;
                    p->flags &= ~PARTICLE_ANIMATED;
                }
            }
        }
    }
}

/* @implements 0x800B3140 us particleMoveFromOwner
   WHAT IT DOES: moves a particle that goes along with its owner
   HOW: its velocity and gravity change its place from the owner
   WAITS: no
   entry: the particle, gParticleRate; exit: it is moved, turned and scaled */
void particleMoveFromOwner(Particle *p) {
    s32 ticks;

    ticks = gParticleRate;
    while (ticks-- > 0) {
        p->local.x += p->vel.x;
        p->local.y += p->vel.y;
        p->vel.y -= p->more.gravity;
        p->local.z += p->vel.z;
        p->trans.yaw += p->spinYaw;
        p->trans.pitch += p->spinPitch;
        p->trans.roll += p->spinRoll;
        p->trans.scale += p->scaleVel;
    }
    p->trans.x = p->local.x;
    p->trans.y = p->local.y;
    p->trans.z = p->local.z;
    if (p->owner != NULL) {
        p->trans.x += p->owner->trans.x;
        p->trans.y += p->owner->trans.y;
        p->trans.z += p->owner->trans.z;
    }
}

/* @implements 0x800B3240 us particleMoveAtArm
   WHAT IT DOES: moves a particle that turns about a point near its owner
   HOW: it hangs below that point, from.forwardSpeed away, by its own angle
   WAITS: no
   entry: the particle, gParticleRate; exit: it is moved, turned and scaled */
void particleMoveAtArm(Particle *p) {
    s32 ticks;

    ticks = gParticleRate;
    while (ticks-- > 0) {
        p->trans.yaw += p->spinYaw;
        p->trans.pitch += p->spinPitch;
        p->trans.roll += p->spinRoll;
        p->trans.scale += p->scaleVel;
    }
    p->trans.x = 0.0f;
    p->trans.y = -p->from.forwardSpeed;
    p->trans.z = 0.0f;
    vecRotate(p, (Vec3f *) &p->trans.x);
    p->trans.x += p->local.x;
    p->trans.y += p->local.y;
    p->trans.z += p->local.z;
    if (p->owner != NULL) {
        p->trans.x += p->owner->trans.x;
        p->trans.y += p->owner->trans.y;
        p->trans.z += p->owner->trans.z;
    }
}

/* @implements 0x800B3358 us particleMovePushed
   WHAT IT DOES: moves a particle that is pushed along its own angle
   HOW: each tick from.forwardSpeed is added to its velocity, downward as it is turned
   WAITS: no
   entry: the particle, gParticleRate; exit: it is moved, turned and scaled */
void particleMovePushed(Particle *p) {
    s32 i;
    Vec3f push;

    i = 0;
    while (i++ < gParticleRate) {
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y;
        p->trans.z += p->vel.z;
        p->trans.scale += p->scaleVel;
        p->trans.yaw += p->spinYaw;
        p->trans.pitch += p->spinPitch;
        p->trans.roll += p->spinRoll;
        push.x = 0.0f;
        push.y = -p->from.forwardSpeed;
        push.z = 0.0f;
        vecRotate(p, &push);
        p->vel.x += push.x;
        p->vel.y += push.y;
        p->vel.y -= p->more.gravity;
        p->vel.z += push.z;
    }
}

/* @implements 0x800B34B0 us particleMoveFree
   WHAT IT DOES: moves a particle by its velocity and gravity alone
   HOW: a tick at a time
   WAITS: no
   entry: the particle, gParticleRate; exit: it is moved, turned and scaled */
void particleMoveFree(Particle *p) {
    s32 i;

    i = 0;
    while (i++ < gParticleRate) {
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y;
        p->vel.y -= p->more.gravity;
        p->trans.z += p->vel.z;
        p->trans.scale += p->scaleVel;
        p->trans.yaw += p->spinYaw;
        p->trans.pitch += p->spinPitch;
        p->trans.roll += p->spinRoll;
    }
}

/* @implements 0x800B3564 us particleMoveForward
   WHAT IT DOES: moves a particle the way it faces
   HOW: its velocity is made anew each tick from its speed and angle; gravity does not add up
   WAITS: no
   entry: the particle, gParticleRate; exit: it is moved, turned and scaled */
void particleMoveForward(Particle *p) {
    s32 i;

    i = 0;
    while (i++ < gParticleRate) {
        p->vel.x = 0.0f;
        p->vel.y = 0.0f;
        p->vel.z = -p->from.forwardSpeed;
        vecRotateForward(p, &p->vel);
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y - p->more.gravity;
        p->trans.z += p->vel.z;
        p->trans.scale += p->scaleVel;
        p->trans.yaw += p->spinYaw;
        p->trans.pitch += p->spinPitch;
        p->trans.roll += p->spinRoll;
    }
}
