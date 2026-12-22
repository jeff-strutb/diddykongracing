/* particledraw.c: draws one particle: a sprite, its own small model, a piece of a ribbon or the
 * stretch of a trail from one point to the one before. objectDraw has written the particle's key: its
 * matrix and vertices are blended between two ticks under that.
 */
#include "particle.h"
#include "objectparts.h"

#define DRAW_SOLID 0xA                  /* flags for the sprite and the texture */
#define DRAW_CLEAR 0x10E
#define DRAW_LINE 0x0800010B
#define LINE_ONE_END 4                  /* in gLineTriangles: the triangle of a line that has one end yet */
#define RING 4                          /* corners about a trail's point */

/* particlesDrawLate: draws all particles that are to be drawn late (unreached)
   Goes through the objects; the mark in Transform.flags tells a particle
   Entry: the lists to draw to; exit: the lists moved on */
void particlesDrawLate(Gfx **dList, Mtx **mtx, Vertex **vtx) {
    Object **objects;
    Object *obj;
    Particle *p;
    s32 i;
    s32 count;

    objects = objectList(&i, &count);
    for (; i < count; i++) {
        obj = objects[i];
        if (obj->trans.flags & PARTICLE_MARK_BIT) {
            p = (Particle *) obj;
            if (p->flags & PARTICLE_DRAW_LATE) {
                particleDraw(p, dList, mtx, vtx, 0);
            }
        }
    }
}

/* trailCornersMake: the four corners across a trail's point
   Entry: the point, where to; exit: the vertices */
static void trailCornersMake(const TrailParticle *point, Vertex *ring) {
    const Particle *p;
    Vec3f across;
    Vec3f up;
    u8 alpha;

    p = &point->p;
    alpha = p->opacity >> 8;
    across.x = p->trans.scale;
    across.y = 0.0f;
    across.z = 0.0f;
    vecRotate(&p->trans, &across);
    up.x = 0.0f;
    up.y = p->trans.scale;
    up.z = 0.0f;
    vecRotate(&p->trans, &up);
    particleVertex(&ring[0], across.x + p->trans.x, across.y + p->trans.y, across.z + p->trans.z,
                   p->colour.r, p->colour.g, p->colour.b, alpha);
    particleVertex(&ring[1], up.x + p->trans.x, up.y + p->trans.y, up.z + p->trans.z,
                   p->colour.r, p->colour.g, p->colour.b, alpha);
    particleVertex(&ring[2], p->trans.x - across.x, p->trans.y - across.y, p->trans.z - across.z,
                   p->colour.r, p->colour.g, p->colour.b, alpha);
    particleVertex(&ring[3], p->trans.x - up.x, p->trans.y - up.y, p->trans.z - up.z,
                   p->colour.r, p->colour.g, p->colour.b, alpha);
}

/* particleBuildTrail: makes the vertices of a whole trail for this tick
   From the newest point to the oldest, up to one that has ended: four corners across the point behind a
   copy of the four of the point before it, so that the pieces join. The newest point has its own twice;
   in the tick after it is joined to the next, and the trail grows from the one to the other
   Entry: any point of the trail; exit: the vertices of all, each marked as built */
static void particleBuildTrail(const TrailParticle *p) {
    s32 i;
    const ParticleEmitter *emitter;
    TrailParticle *point;
    Vertex *vertices;
    const Vertex *from;

    emitter = p->emitter;
    if (emitter == NULL || emitter->u.trail.points == NULL) {
        return;
    }
    from = NULL;
    for (i = emitter->count - 1; i >= 0; i--) {
        point = (TrailParticle *) emitter->u.trail.points[i];
        if (point->p.lifetime <= 0) {
            break;
        }
        vertices = point->p.u.model->vertices;
        trailCornersMake(point, &vertices[RING]);
        memcpy(vertices, from != NULL ? from : &vertices[RING], RING * sizeof(Vertex));
        from = &vertices[RING];
        point->built = TRUE;
    }
}

/* stripTriangles: draws the triangles of a ribbon or a trail, whose texture slides along it
   Entry: the display list, the triangles, how many; exit: the list moved on */
static void stripTriangles(Gfx **dList, const Triangle *triangles, s32 count) {
    if (gParticleTexturesTurn) {
        gxTrianglesTurning((*dList)++, triangles, count, 1);
    } else {
        gSPTriangles((*dList)++, triangles, count, 1);
    }
}

/* particleDrawTrail: draws a trail from one point to the one before it
   Entry: the point, the display list; exit: the list moved on */
static void particleDrawTrail(TrailParticle *point, Gfx **dList) {
    Particle *p;
    ParticleModel *model;

    p = &point->p;
    if (p->lifetime <= 0) {
        return;
    }
    gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, 255);
    if (!point->built) {
        particleBuildTrail(point);
    }
    model = p->u.model;
    textureSetFrame(dList, model->texture, DRAW_LINE, p->frame << 8);
    gSPVertices((*dList)++, model->vertices, model->vertexCount);
    stripTriangles(dList, model->triangles, model->triangleCount);
    if (p->brightness != 255) {
        gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
    }
}

/* particleDrawLine: draws a piece of a ribbon
   With one end yet it is one triangle, with both its whole model. All six vertices go along each time,
   those not made yet lying on the ones before, so that what is new grows between two ticks
   Entry: the particle, its opacity, the display list; exit: the list moved on */
static void particleDrawLine(const Particle *p, s32 opacity, Gfx **dList) {
    const ParticleModel *model;

    model = p->u.model;
    gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, opacity);
    textureSetFrame(dList, model->texture, DRAW_LINE, p->frame << 8);
    gSPVertices((*dList)++, model->vertices, model->vertexCount);
    if (p->more.line.built >= 2) {
        stripTriangles(dList, model->triangles, model->triangleCount);
    } else {
        stripTriangles(dList, &model->triangles[LINE_ONE_END], 1);
    }
    if (opacity != 255 || p->brightness != 255) {
        gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
    }
}

/* particleDraw: draws a particle
   Its colour is the environment, its brightness and opacity the primitive
   Entry: the particle, the lists to draw to, flags of the ones to leave out; exit: the lists moved on */
void particleDraw(Particle *p, Gfx **dList, Mtx **mtx, Vertex **vtx, s32 skipFlags) {
    s32 flags;
    s32 opacity;
    ParticleModel *model;
    SpritePlace place;

    if ((p->flags & skipFlags) && gParticleSkipOff < 512) {
        return;
    }
    opacity = (p->opacity >> 8) & 0xFF;
    if (opacity == 0) {
        return;
    }
    if (p->kind == PARTICLE_TRAIL || p->kind == PARTICLE_LINE) {
        gDPSetEnvColor((*dList)++, 255, 255, 255, 0);
        if (p->kind == PARTICLE_TRAIL) {
            particleDrawTrail((TrailParticle *) p, dList);
        } else {
            particleDrawLine(p, opacity, dList);
        }
        return;
    }
    flags = DRAW_SOLID;
    gDPSetEnvColor((*dList)++, p->colour.r, p->colour.g, p->colour.b, p->colour.a);
    if (opacity != 255) {
        flags = DRAW_CLEAR;
        gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, opacity);
    } else {
        gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
    }
    if (p->kind == PARTICLE_SPRITE) {
        place.trans = p->trans;
        place.frame = (p->frame >> 8) * 255 / p->u.sprite->frameCount;
        place.nearer = 0;
        spriteDraw(dList, mtx, vtx, &place.trans, place.frame, p->u.sprite, flags);
    } else {
        model = p->u.model;
        if (model->texture != NULL) {
            matrixPush(dList, mtx, &p->trans, 1.0f, 0.0f);
            textureSetFrame(dList, model->texture, flags, p->frame << 8);
            gSPVertices((*dList)++, model->vertices, model->vertexCount);
            gSPTriangles((*dList)++, model->triangles, model->triangleCount, 1);
            matrixPop(dList);
        }
    }
    if (opacity != 255 || p->brightness != 255) {
        gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
    }
    if (p->colour.a != 0) {
        gDPSetEnvColor((*dList)++, 255, 255, 255, 0);
    }
}
