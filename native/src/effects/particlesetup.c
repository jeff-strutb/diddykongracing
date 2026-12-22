/* particlesetup.c: the memory of the particles: five pools, one for each kind, and the small models
 * of the particles, whose vertices and triangles are cut from two pieces of memory.
 */
#include "particle.h"
#include "files.h"
#include "tick.h"

#define COLOUR_PARTICLES 0x80808080     /* who asked for the memory */
#define COLOUR_SPRITES 0x0000FFFF
#define SPRITE_NUMBER 0x3FFF
#define DOUBLE_SIDED 0x40
#define TRIANGLE_VERTICES 3
#define QUAD_VERTICES 4
#define LINE_VERTICES 6
#define LINE_TRIANGLES 4
#define TRAIL_VERTICES 8
#define TRAIL_TRIANGLES 8
/* the triangles a particle has for itself; lines and trails share theirs */
#define TRIANGLE_OWN 1
#define QUAD_OWN 2

/* How many times the console's numbers there is room for. Twice as many lines and points of trails are
 * made as there, one a tick, each as long as it was, and none is to be left out for want of room. All
 * together stay below what the list of objects has room for */
#define ROOM_TRIANGLES 4
#define ROOM_QUADS 4
#define ROOM_SPRITES 3
#define ROOM_LINES 6
#define ROOM_TRAILS 6

enum { POOL_TRIANGLE, POOL_QUAD, POOL_SPRITE, POOL_LINE, POOL_TRAIL, POOLS };

typedef struct ShapeCorner {
    s16 x, y;
} ShapeCorner;

extern Sprite **gParticleSprites;
extern s32 gParticleSpriteCount;
extern ShapeCorner gTriShape[3];
extern ShapeCorner gQuadShape[4];

static ParticlePool sPools[POOLS];
static Vertex *sVertices;               /* of all models */
static Triangle *sTriangles;

/* particlePool: the pool of a kind of particle
   Entry: PARTICLE_ kind; exit: the pool, NULL for a kind there is not */
ParticlePool *particlePool(s32 kind) {
    switch (kind) {
    case PARTICLE_TRIANGLE:
        return &sPools[POOL_TRIANGLE];
    case PARTICLE_QUAD:
        return &sPools[POOL_QUAD];
    case PARTICLE_SPRITE:
        return &sPools[POOL_SPRITE];
    case PARTICLE_LINE:
        return &sPools[POOL_LINE];
    case PARTICLE_TRAIL:
        return &sPools[POOL_TRAIL];
    }
    return NULL;
}

/* spritesFree: lets go of the sprites that were kept loaded
   Entry: nothing; exit: gParticleSprites cleared */
static void spritesFree(void) {
    s32 i;

    if (gParticleSprites != NULL) {
        for (i = 0; i < gParticleSpriteCount; i++) {
            spriteFree(gParticleSprites[i]);
        }
        memFree(gParticleSprites);
        gParticleSprites = NULL;
    }
}

/* poolsFree: frees the five pools and the particles' models
   Entry: nothing; exit: the pointers cleared */
static void poolsFree(void) {
    s32 i;

    for (i = 0; i < POOLS; i++) {
        if (sPools[i].memory != NULL) {
            memFree(sPools[i].memory);
            sPools[i].memory = NULL;
        }
        if (sPools[i].models != NULL) {
            memFree(sPools[i].models);
            sPools[i].models = NULL;
        }
        sPools[i].count = 0;
        sPools[i].max = 0;
    }
    if (sVertices != NULL) {
        memFree(sVertices);
        sVertices = NULL;
    }
    if (sTriangles != NULL) {
        memFree(sTriangles);
        sTriangles = NULL;
    }
}

/* particlesFree: frees the particles of a level
   The pools, the models and the sprites; the descriptions stay
   Entry: nothing; exit: the pointers cleared */
void particlesFree(void) {
    poolsFree();
    spritesFree();
}

/* particlesFreeAll: frees all there is of the particles (unreached)
   As particlesFree, and the descriptions
   Entry: nothing; exit: the pointers cleared */
void particlesFreeAll(void) {
    particlesFree();
    emittersFree();
}

/* emittersFree: frees the lists of the descriptions of particles and emitters
   The descriptions themselves are the pack's
   Entry: nothing; exit: the pointers cleared */
void emittersFree(void) {
    if (gParticleDescs != NULL) {
        memFree(gParticleDescs);
        gParticleDescs = NULL;
    }
    if (gEmitterDescs != NULL) {
        memFree(gEmitterDescs);
        gEmitterDescs = NULL;
    }
}

/* emittersInit: finds the descriptions of particles and emitters
   Entry: nothing; exit: gParticleDescs and gEmitterDescs set */
void emittersInit(void) {
    s32 i;

    emittersFree();
    gParticleDescCount = packCount(PACK_PARTICLE);
    gParticleDescs = memAllocSafe(gParticleDescCount * sizeof(ParticleDesc *), COLOUR_PARTICLES);
    for (i = 0; i < gParticleDescCount; i++) {
        gParticleDescs[i] = packFile(PACK_PARTICLE, i);
    }
    gEmitterDescCount = packCount(PACK_EMITTER);
    gEmitterDescs = memAllocSafe(gEmitterDescCount * sizeof(EmitterDesc *), COLOUR_PARTICLES);
    for (i = 0; i < gEmitterDescCount; i++) {
        gEmitterDescs[i] = packFile(PACK_EMITTER, i);
    }
}

/* verticesWhite: takes vertices from the memory of all models
   Entry: the next free one, how many, the corners of a flat shape or NULL; exit: the vertices, white,
   the pointer moved on */
static Vertex *verticesWhite(Vertex **next, s32 count, const ShapeCorner *corner) {
    Vertex *vertices;
    s32 i;

    vertices = *next;
    for (i = 0; i < count; i++) {
        if (corner != NULL) {
            particleVertex(&vertices[i], corner[i].x, corner[i].y, 0.0f, 255, 255, 255, 255);
        } else {
            particleVertex(&vertices[i], 0.0f, 0.0f, 0.0f, 255, 255, 255, 255);
        }
    }
    *next += count;
    return vertices;
}

/* triangleSet: gives a triangle its corners; the texture is laid over it by particleFit...
   Entry: the triangle, three vertex numbers; exit: it, seen from both sides */
static void triangleSet(Triangle *triangle, s32 a, s32 b, s32 c) {
    memset(triangle, 0, sizeof(Triangle));
    triangle->vi.s.flags = DOUBLE_SIDED;
    triangle->vi.s.vi0 = a;
    triangle->vi.s.vi1 = b;
    triangle->vi.s.vi2 = c;
}

/* modelMake: makes the model of a particle
   Entry: the pool's number, the model, the next free vertex and triangle; exit: the model, both moved on */
static void modelMake(s32 pool, ParticleModel *model, Vertex **vertex, Triangle **triangle) {
    switch (pool) {
    case POOL_TRIANGLE:
        model->vertexCount = TRIANGLE_VERTICES;
        model->vertices = verticesWhite(vertex, TRIANGLE_VERTICES, gTriShape);
        model->triangleCount = TRIANGLE_OWN;
        model->triangles = *triangle;
        triangleSet(&model->triangles[0], 2, 1, 0);
        *triangle += TRIANGLE_OWN;
        break;
    case POOL_QUAD:
        model->vertexCount = QUAD_VERTICES;
        model->vertices = verticesWhite(vertex, QUAD_VERTICES, gQuadShape);
        model->triangleCount = QUAD_OWN;
        model->triangles = *triangle;
        triangleSet(&model->triangles[0], 3, 1, 0);
        triangleSet(&model->triangles[1], 3, 2, 1);
        *triangle += QUAD_OWN;
        break;
    case POOL_LINE:
        model->vertexCount = LINE_VERTICES;
        model->vertices = verticesWhite(vertex, LINE_VERTICES, NULL);
        model->triangleCount = LINE_TRIANGLES;
        model->triangles = gLineTriangles;
        break;
    case POOL_TRAIL:
        model->vertexCount = TRAIL_VERTICES;
        model->vertices = verticesWhite(vertex, TRAIL_VERTICES, NULL);
        model->triangleCount = TRAIL_TRIANGLES;
        model->triangles = gTrailTriangles;
        break;
    }
}

/* particlesInit: makes the pools for a level
   A number below 0 stands for the usual one. The console's step has the console's room, so that what
   it leaves out for want of it is left out too
   Entry: how many of each kind the console has; exit: the pools allocated and empty */
void particlesInit(s32 triangles, s32 quads, s32 sprites, s32 lines, s32 trails) {
    s32 i;
    s32 j;
    s32 count;
    s32 console;
    const s16 *ids;
    Vertex *vertex;
    Triangle *triangle;
    ParticlePool *pool;
    Particle *p;

    gParticleColour = 0;
    gParticleSkipOff = 0;
    poolsFree();
    console = gTickRate == 2;
    sPools[POOL_TRIANGLE].max = (triangles < 0 ? 16 : triangles) * (console ? 1 : ROOM_TRIANGLES);
    sPools[POOL_QUAD].max = (quads < 0 ? 16 : quads) * (console ? 1 : ROOM_QUADS);
    sPools[POOL_SPRITE].max = (sprites < 0 ? 208 : sprites) * (console ? 1 : ROOM_SPRITES);
    sPools[POOL_LINE].max = (lines < 0 ? 160 : lines) * (console ? 1 : ROOM_LINES);
    sPools[POOL_TRAIL].max = (trails < 0 ? 64 : trails) * (console ? 1 : ROOM_TRAILS);
    sVertices = memAllocSafe((sPools[POOL_TRIANGLE].max * TRIANGLE_VERTICES + sPools[POOL_QUAD].max * QUAD_VERTICES +
                              sPools[POOL_LINE].max * LINE_VERTICES + sPools[POOL_TRAIL].max * TRAIL_VERTICES) *
                                 sizeof(Vertex), COLOUR_PARTICLES);
    sTriangles = memAllocSafe((sPools[POOL_TRIANGLE].max * TRIANGLE_OWN + sPools[POOL_QUAD].max * QUAD_OWN) *
                                  sizeof(Triangle), COLOUR_PARTICLES);
    vertex = sVertices;
    triangle = sTriangles;
    for (i = 0; i < POOLS; i++) {
        pool = &sPools[i];
        pool->size = i == POOL_TRAIL ? sizeof(TrailParticle) : sizeof(Particle);
        if (pool->max > 0) {
            pool->memory = memAllocSafe(pool->max * pool->size, COLOUR_PARTICLES);
            if (i != POOL_SPRITE) {
                pool->models = memAllocSafe(pool->max * sizeof(ParticleModel), COLOUR_PARTICLES);
                for (j = 0; j < pool->max; j++) {
                    p = (Particle *) (pool->memory + j * pool->size);
                    p->u.model = &pool->models[j];
                    modelMake(i, p->u.model, &vertex, &triangle);
                }
            }
        }
    }
    if (gParticleSprites == NULL) {
        ids = packFile(PACK_PARTICLE_SPRITES, 0);
        count = 0;
        while (ids[count] != -1) {
            count++;
        }
        gParticleSpriteCount = count;
        gParticleSprites = memAllocSafe(count * sizeof(Sprite *), COLOUR_SPRITES);
        for (i = 0; i < count; i++) {
            gParticleSprites[i] = spriteLoad(ids[i] & SPRITE_NUMBER, 1);
        }
    }
}

/* particleFitTriangle: lays the texture over a particle that is a triangle
   The top in the middle of the texture's upper edge
   Entry: the particle with its texture; exit: the triangle's texture coordinates */
void particleFitTriangle(Particle *p) {
    ParticleModel *model;
    Triangle *t;
    s16 width;
    s16 height;

    model = p->u.model;
    t = model->triangles;
    width = (model->texture->width - 1) << 5;
    height = (model->texture->height - 1) << 5;
    t->u0 = width >> 1;
    t->v0 = 0;
    t->u1 = 0;
    t->v1 = height;
    t->u2 = width;
    t->v2 = height;
}

/* particleFitQuad: lays the texture over a particle that is a square
   The far edges only. One height is written as the width; all these textures are square
   Entry: the particle with its texture; exit: the triangles' texture coordinates */
void particleFitQuad(Particle *p) {
    ParticleModel *model;
    Triangle *t;
    s16 width;
    s16 height;

    model = p->u.model;
    t = model->triangles;
    width = (model->texture->width - 1) << 5;
    height = (model->texture->height - 1) << 5;
    t[0].v0 = height;
    t[0].u1 = width;
    t[1].v0 = width;
    t[1].u1 = width;
    t[1].v1 = height;
    t[1].u2 = width;
}
