/* particlemotion.c: moves a particle on each tick. Its description names one of five ways to move;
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

/* particleTurn: turns and scales a particle by a tick
   Entry: the particle; exit: its angles and scale */
static void particleTurn(Particle *p) {
    p->trans.scale += p->scaleVel;
    p->trans.yaw += p->spinYaw;
    p->trans.pitch += p->spinPitch;
    p->trans.roll += p->spinRoll;
}

/* particleMoveFromOwner: moves a particle that goes along with its owner
   Its velocity and gravity change its place from the owner
   Entry: the particle, the ticks; exit: it is moved, turned and scaled */
static void particleMoveFromOwner(Particle *p, s32 updateRate) {
    s32 i;

    for (i = 0; i < updateRate; i++) {
        p->local.x += p->vel.x;
        p->local.y += p->vel.y;
        p->vel.y -= p->more.gravity;
        p->local.z += p->vel.z;
        particleTurn(p);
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

/* particleMoveAtArm: moves a particle that turns about a point near its owner
   It hangs below that point, from.forwardSpeed away, by its own angle
   Entry: the particle, the ticks; exit: it is moved, turned and scaled */
static void particleMoveAtArm(Particle *p, s32 updateRate) {
    Vec3f arm;
    s32 i;

    for (i = 0; i < updateRate; i++) {
        particleTurn(p);
    }
    arm.x = 0.0f;
    arm.y = -p->from.forwardSpeed;
    arm.z = 0.0f;
    vecRotate(&p->trans, &arm);
    p->trans.x = arm.x + p->local.x;
    p->trans.y = arm.y + p->local.y;
    p->trans.z = arm.z + p->local.z;
    if (p->owner != NULL) {
        p->trans.x += p->owner->trans.x;
        p->trans.y += p->owner->trans.y;
        p->trans.z += p->owner->trans.z;
    }
}

/* particleMovePushed: moves a particle that is pushed along its own angle
   Each tick from.forwardSpeed is added to its velocity, downward as it is turned
   Entry: the particle, the ticks; exit: it is moved, turned and scaled */
static void particleMovePushed(Particle *p, s32 updateRate) {
    s32 i;
    Vec3f push;

    for (i = 0; i < updateRate; i++) {
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y;
        p->trans.z += p->vel.z;
        particleTurn(p);
        push.x = 0.0f;
        push.y = -p->from.forwardSpeed;
        push.z = 0.0f;
        vecRotate(&p->trans, &push);
        p->vel.x += push.x;
        p->vel.y += push.y;
        p->vel.y -= p->more.gravity;
        p->vel.z += push.z;
    }
}

/* particleMoveFree: moves a particle by its velocity and gravity alone
   A tick at a time
   Entry: the particle, the ticks; exit: it is moved, turned and scaled */
static void particleMoveFree(Particle *p, s32 updateRate) {
    s32 i;

    for (i = 0; i < updateRate; i++) {
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y;
        p->vel.y -= p->more.gravity;
        p->trans.z += p->vel.z;
        particleTurn(p);
    }
}

/* particleMoveForward: moves a particle the way it faces
   Its velocity is made anew each tick from its speed and angle; gravity does not add up
   Entry: the particle, the ticks; exit: it is moved, turned and scaled */
static void particleMoveForward(Particle *p, s32 updateRate) {
    s32 i;

    for (i = 0; i < updateRate; i++) {
        p->vel.x = 0.0f;
        p->vel.y = 0.0f;
        p->vel.z = -p->from.forwardSpeed;
        vecRotateForward(&p->trans, &p->vel);
        p->trans.x += p->vel.x;
        p->trans.y += p->vel.y - p->more.gravity;
        p->trans.z += p->vel.z;
        particleTurn(p);
    }
}

/* particleAnimate: runs a particle's frames
   A step each tick. At the last frame it turns back, starts again or stops there; running back it
   turns, starts again from the end or stops at the first
   Entry: the particle, the ticks; exit: its frame, and its flags when it stops or turns */
static void particleAnimate(Particle *p, s32 updateRate) {
    s32 i;
    s32 frames;
    s32 loop;
    s32 bounce;
    s32 wrap;
    s32 back;

    if (p->kind == PARTICLE_SPRITE) {
        frames = p->u.sprite->frameCount << 8;
    } else if (p->u.model->texture != NULL) {
        frames = p->u.model->texture->frames;
    } else {
        return;
    }
    loop = p->flags & PARTICLE_ANIM_LOOP;
    bounce = p->flags & PARTICLE_ANIM_BOUNCE;
    wrap = p->flags & PARTICLE_ANIM_WRAP;
    back = p->flags & PARTICLE_ANIM_BACK;
    for (i = 0; i < updateRate; i++) {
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
                    p->flags &= ~PARTICLE_ANIMATED;
                    return;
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
                    p->flags &= ~PARTICLE_ANIMATED;
                    return;
                }
            }
        }
    }
}

/* particleAge: brings a particle nearer to its end
   Once the wait before it is over the opacity goes to its target
   Entry: the particle, the ticks; exit: its opacity, or given back */
static void particleAge(Particle *p, s32 updateRate) {
    p->lifetime -= updateRate;
    if (p->lifetime <= 0) {
        objectFree((Object *) p);
    } else if (p->opacityTimer == 0) {
        p->opacity += updateRate * p->opacityVel;
        if (p->opacity < 255) {
            particleSetClear(p);
        }
    } else {
        p->opacityTimer -= updateRate;
        if (p->opacityTimer < 0) {
            p->opacity -= p->opacityTimer * p->opacityVel;
            p->opacityTimer = 0;
        }
    }
}

/* ribbonSide: how far a ribbon's edge lies from its middle, and which way
   Wide by the scale, some by the owner's speed as well. It lies along one of the owner's axes, or
   across the way the owner goes
   Entry: the piece, its owner, the emitter; exit: the vector */
static Vec3f ribbonSide(const Particle *p, const Object *owner, const ParticleEmitter *emitter) {
    Vec3f side;
    f32 length;
    f32 size;

    size = p->trans.scale;
    if (emitter->desc->flags & EMIT_SCALE_BY_SPEED) {
        size = size * sqrtf(owner->velX * owner->velX + owner->velY * owner->velY + owner->velZ * owner->velZ) * 0.1f;
    }
    if (!(p->flags & PARTICLE_ALONG_PATH)) {
        side.x = 0.0f;
        side.y = 0.0f;
        side.z = 0.0f;
        switch (p->more.line.type) {
        default:
            side.x = size;
            break;
        case LINE_ALONG_Z:
            side.z = size;
            break;
        case LINE_ALONG_Y:
            side.y = size;
            break;
        }
        vecRotate(&owner->trans, &side);
        return side;
    }
    side.x = owner->velX;
    side.y = owner->velY;
    side.z = owner->velZ;
    length = side.x * side.x + side.y * side.y + side.z * side.z;
    if (length < 0.01f) {
        length = 1.0f;
    } else {
        length = size / sqrtf(length);
    }
    side.x *= length;
    side.y *= length;
    side.z *= length;
    switch (p->more.line.type) {
    case LINE_ALONG_X:
        length = side.x;
        side.x = -side.z;
        side.z = length;
        break;
    case LINE_ALONG_Y:
        length = side.y;
        side.y = -side.z;
        side.z = length;
        break;
    }
    return side;
}

/* ribbonEnd: puts two vertices of a ribbon across the emitter's place, one to each side
   Entry: the two, the place, the way across, whose colour they take, how solid; exit: both */
static void ribbonEnd(Vertex *left, Vertex *right, const Vec3f *place, const Vec3f *side, const Vertex *colour, u8 alpha) {
    particleVertex(left, side->x + place->x, side->y + place->y, side->z + place->z, colour->r, colour->g, colour->b, alpha);
    particleVertex(right, place->x - side->x, place->y - side->y, place->z - side->z, colour->r, colour->g, colour->b, alpha);
}

/* particleUpdateLine: works a piece of a ribbon
   In its first two ticks it gets the two ends, each across the emitter's place; the second lies on the
   first until it is made. From then on it only fades and ends. The console made a piece a frame,
   here it is one a tick: each half as long and as many ticks to live
   Entry: the particle, the ticks; exit: its vertices or its opacity, or given back */
static void particleUpdateLine(Particle *p, s32 updateRate) {
    Vec3f side;
    Vertex *vertices;
    const Object *owner;
    const ParticleEmitter *emitter;

    owner = p->owner;
    if (p->more.line.built < 2 && owner != NULL) {
        emitter = p->from.emitter;
        side = ribbonSide(p, owner, emitter);
        vertices = p->u.model->vertices;
        if (p->more.line.built == 0) {
            ribbonEnd(&vertices[1], &vertices[3], &emitter->u.place, &side, &vertices[0], emitter->count);
            particleVertex(&vertices[2], emitter->u.place.x, emitter->u.place.y, emitter->u.place.z, 0, 0, 0, 0);
            ribbonColour(emitter, p, &vertices[2]);
            vertices[4] = vertices[1];
            vertices[5] = vertices[3];
            p->more.line.built = 1;
        } else {
            ribbonEnd(&vertices[4], &vertices[5], &emitter->u.place, &side, &vertices[2], emitter->count);
            p->more.line.built = 2;
        }
    } else {
        particleAge(p, updateRate);
    }
    if (p->flags & PARTICLE_ANIMATED) {
        particleAnimate(p, updateRate);
    }
}

/* particleUpdate: moves a particle on and ends it when its time is over
   Runs its frames, moves it, finds its cell again when it leaves the last one. A trail's point whose
   emitter is gone stays where it is
   Entry: the particle, the ticks; exit: it is moved, or given back */
void particleUpdate(Particle *p, s32 updateRate) {
    BoundingBox *bounds;
    s32 stays;

    if (p->kind == PARTICLE_LINE) {
        particleUpdateLine(p, updateRate);
        return;
    }
    if (p->flags & PARTICLE_ANIMATED) {
        particleAnimate(p, updateRate);
    }
    stays = FALSE;
    if (p->kind == PARTICLE_TRAIL) {
        ((TrailParticle *) p)->built = FALSE;
        stays = ((TrailParticle *) p)->emitter == NULL;
    }
    if (!stays) {
        switch (p->movement) {
        case MOVE_PUSHED:
            particleMovePushed(p, updateRate);
            break;
        case MOVE_AT_ARM:
            particleMoveAtArm(p, updateRate);
            break;
        case MOVE_FROM_OWNER:
            particleMoveFromOwner(p, updateRate);
            break;
        case MOVE_FORWARD:
            particleMoveForward(p, updateRate);
            break;
        default:
            particleMoveFree(p, updateRate);
            break;
        }
    }
    bounds = blockGetBounds(p->cell);
    if (bounds == NULL || p->trans.x < bounds->x1 || p->trans.x > bounds->x2 ||
        p->trans.y < bounds->y1 || p->trans.y > bounds->y2 ||
        p->trans.z < bounds->z1 || p->trans.z > bounds->z2) {
        p->cell = blockAt(p->trans.x, p->trans.y, p->trans.z);
    }
    particleAge(p, updateRate);
}

/* particleLeaveTrail: takes a point out of its trail
   Moves the later points down in the emitter's list and tells each its new place
   Entry: the point; exit: the list without it */
void particleLeaveTrail(TrailParticle *p) {
    s32 i;
    ParticleEmitter *emitter;
    TrailParticle *later;

    emitter = p->emitter;
    if (emitter != NULL && emitter->u.trail.points != NULL && p->index < emitter->count &&
        &p->p == emitter->u.trail.points[p->index]) {
        emitter->count--;
        for (i = p->index; i < emitter->count; i++) {
            emitter->u.trail.points[i] = emitter->u.trail.points[i + 1];
            later = (TrailParticle *) emitter->u.trail.points[i];
            later->index = i;
        }
    }
}
