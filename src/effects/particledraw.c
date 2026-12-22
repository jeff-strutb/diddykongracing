/* particledraw.c: draws one particle: a sprite, its own small model, a piece of a ribbon or the
 * stretch of a trail from one point to the one before.
 */
#include "particle.h"
#include "objectparts.h"


#define DRAW_SOLID 0xA                  /* flags for the sprite and the texture */
#define DRAW_CLEAR 0x10E
#define DRAW_LINE 0x0800010B

Object **objectList(s32 *start, s32 *count);
void vecRotate(void *angle, Vec3f *point);
void spriteDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, void *place, void *sprite, s32 flags);
void matrixPush(Gfx **dList, Mtx **mtx, void *place, f32 scale, f32 up);
void matrixPop(Gfx **dList);
void textureSetFrame(Gfx **dList, Texture *texture, u32 flags, s32 frame);

/* @implements 0x800B3678 us particlesDrawLate
   WHAT IT DOES: draws all particles that are to be drawn late (unreached)
   HOW: goes through the objects; the mark in Transform.flags tells a particle
   WAITS: no
   entry: the lists to draw to; exit: the lists moved on */
void particlesDrawLate(Gfx **dList, Mtx **mtx, Vertex **vtx) {
    Object **objects;
    Object *obj;
    Particle *p;
    s32 i;
    s32 count;

    objects = objectList(&i, &count);
    for (; i < count; i++) {
        obj = objects[i];
        p = (Particle *) obj;
        if (obj->trans.flags & PARTICLE_MARK_BIT) {
            if (p->flags & PARTICLE_DRAW_LATE) {
                particleDraw(p, dList, mtx, vtx, 0);
            }
        }
    }
}

/* @implements 0x800B3740 us particleDraw
   WHAT IT DOES: draws a particle
   HOW: its colour is the environment, its brightness and opacity the primitive. A ribbon with one
        end yet is one triangle, with both its whole model
   WAITS: no
   entry: the particle, the lists to draw to, flags of the ones to leave out; exit: the lists moved on */
void particleDraw(Particle *p, Gfx **dList, Mtx **mtx, Vertex **vtx, s32 skipFlags) {
    s32 flags;
    s32 opacity;
    s32 frame;                          /* of a trail: which of its two buffers */
    ParticleModel *model;
    Vertex *vertices;

    flags = DRAW_SOLID;
    if (!(p->flags & skipFlags) || gParticleSkipOff >= 512) {
        opacity = (p->opacity >> 8) & 0xFF;
        if (opacity > 0) {
            if (p->kind != PARTICLE_TRAIL && p->kind != PARTICLE_LINE) {
                gDPSetEnvColor((*dList)++, p->colour.c.r, p->colour.c.g, p->colour.c.b, p->colour.c.a);
                if (opacity != 255) {
                    flags = DRAW_CLEAR;
                    gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, opacity);
                } else {
                    gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
                }
                if (p->kind == PARTICLE_SPRITE) {
                    frame = p->frame;
                    p->frame >>= 8;
                    p->frame = (p->frame * 255) / p->u.sprite->frameCount;
                    spriteDraw(dList, mtx, vtx, p, p->u.sprite, flags);
                    p->frame = frame;
                } else {
                    model = p->u.model;
                    if (model->texture != NULL) {
                        matrixPush(dList, mtx, p, 1.0f, 0.0f);
                        textureSetFrame(dList, model->texture, flags, p->frame << 8);
                        gSPVertices((*dList)++, OS_K0_TO_PHYSICAL(model->vertices), model->vertexCount);
                        gSPTriangles((*dList)++, OS_K0_TO_PHYSICAL(model->triangles), model->triangleCount, 1);
                        matrixPop(dList);
                    }
                }
                if (opacity != 255 || p->brightness != 255) {
                    gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
                }
                if (p->colour.c.a != 0) {
                    gDPSetEnvColor((*dList)++, 255, 255, 255, 0);
                }
            } else {
                gDPSetEnvColor((*dList)++, 255, 255, 255, 0);
                if (p->kind == PARTICLE_TRAIL) {
                    if (p->lifetime > 0) {
                        gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, 255);
                        if (!((TrailParticle *) p)->built) {
                            particleBuildTrail((TrailParticle *) p);
                        }
                        model = p->u.model;
                        frame = ((TrailParticle *) p)->buffer;
                        frame <<= 3;
                        vertices = &model->vertices[frame];
                        textureSetFrame(dList, model->texture, DRAW_LINE, p->frame << 8);
                        gSPVertices((*dList)++, OS_K0_TO_PHYSICAL(vertices), model->vertexCount);
                        gSPTriangles((*dList)++, OS_K0_TO_PHYSICAL(model->triangles), model->triangleCount, 1);
                        if (p->brightness != 255) {
                            gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
                        }
                    }
                } else if (p->kind == PARTICLE_LINE) {
                    gDPSetPrimColor((*dList)++, 0, 0, p->brightness, p->brightness, p->brightness, opacity);
                    if (p->more.line.built >= 2) {
                        model = p->u.model;
                        textureSetFrame(dList, model->texture, DRAW_LINE, p->frame << 8);
                        gSPVertices((*dList)++, OS_K0_TO_PHYSICAL(model->vertices), model->vertexCount);
                        gSPTriangles((*dList)++, OS_K0_TO_PHYSICAL(model->triangles), model->triangleCount, 1);
                    } else if (p->more.line.built > 0) {
                        model = p->u.model;
                        textureSetFrame(dList, model->texture, DRAW_LINE, p->frame << 8);
                        gSPVertices((*dList)++, OS_K0_TO_PHYSICAL(model->vertices), 4);
                        gSPTriangles((*dList)++, OS_K0_TO_PHYSICAL(&model->triangles[model->triangleCount]), 1, 1);
                    }
                    if (opacity != 255 || p->brightness != 255) {
                        gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
                    }
                }
            }
        }
    }
}

/* @implements 0x800B3E64 us particleBuildTrail
   WHAT IT DOES: makes the vertices of a whole trail for this frame
   HOW: from the newest point to the oldest, up to one that has ended: four corners across the
        point, then a copy of the four of the point before it, so that the pieces join
   WAITS: no
   entry: any point of the trail; exit: the vertices of all, each marked as built */
void particleBuildTrail(TrailParticle *p) {
    s32 i;
    s32 j;
    f32 up[3];
    f32 across[3];
    ParticleEmitter *emitter;
    TrailParticle *point;
    TrailParticle *previous;
    ParticleModel *model;
    ParticleModel *previousModel;
    Vertex *vertex;
    Vertex *from;

    emitter = p->emitter;
    previous = NULL;
    previousModel = NULL;
    if (emitter != NULL && emitter->u.trail.points != NULL) {
        for (i = emitter->count - 1; i >= 0; i--) {
            point = (TrailParticle *) emitter->u.trail.points[i];
            if (point->p.lifetime == 0) {
                break;
            }
            model = point->p.u.model;
            across[0] = point->p.trans.scale;
            across[1] = 0.0f;
            across[2] = 0.0f;
            vecRotate(point, (Vec3f *) across);
            up[0] = 0.0f;
            up[1] = point->p.trans.scale;
            up[2] = 0.0f;
            vecRotate(point, (Vec3f *) up);
            vertex = &model->vertices[(point->buffer << 3) + 4];
            vertex->x = across[0] + point->p.trans.x;
            vertex->y = across[1] + point->p.trans.y;
            vertex->z = across[2] + point->p.trans.z;
            vertex->r = point->p.colour.c.r;
            vertex->g = point->p.colour.c.g;
            vertex->b = point->p.colour.c.b;
            vertex->a = point->p.opacity >> 8;
            vertex++;
            vertex->x = up[0] + point->p.trans.x;
            vertex->y = up[1] + point->p.trans.y;
            vertex->z = up[2] + point->p.trans.z;
            vertex->r = point->p.colour.c.r;
            vertex->g = point->p.colour.c.g;
            vertex->b = point->p.colour.c.b;
            vertex->a = point->p.opacity >> 8;
            vertex++;
            vertex->x = point->p.trans.x - across[0];
            vertex->y = point->p.trans.y - across[1];
            vertex->z = point->p.trans.z - across[2];
            vertex->r = point->p.colour.c.r;
            vertex->g = point->p.colour.c.g;
            vertex->b = point->p.colour.c.b;
            vertex->a = point->p.opacity >> 8;
            vertex++;
            vertex->x = point->p.trans.x - up[0];
            vertex->y = point->p.trans.y - up[1];
            vertex->z = point->p.trans.z - up[2];
            vertex->r = point->p.colour.c.r;
            vertex->g = point->p.colour.c.g;
            vertex->b = point->p.colour.c.b;
            vertex->a = point->p.opacity >> 8;
            vertex = &model->vertices[point->buffer << 3];
            if (previousModel != NULL) {
                from = &previousModel->vertices[(previous->buffer << 3) + 4];
            } else {
                from = &model->vertices[(point->buffer << 3) + 4];
            }
            for (j = 0; j < 4; j++) {
                vertex->x = from->x;
                vertex->y = from->y;
                vertex->z = from->z;
                vertex->r = from->r;
                vertex->g = from->g;
                vertex->b = from->b;
                vertex->a = from->a;
                vertex++;
                from++;
            }
            previous = point;
            previousModel = model;
            point->built = -1;
        }
    }
}
