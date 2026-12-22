/* particlesetup.c: the memory of the particles: five pools, one for each kind, and the small models
 * of the particles, whose vertices and triangles are cut from two pieces of memory.
 */
#include "particle.h"

#define COLOUR_PARTICLES 0x80808080     /* who asked for the memory */
#define COLOUR_SPRITES 0x0000FFFF
#define FILE_PARTICLE_OFFSETS 40
#define FILE_PARTICLES 41
#define FILE_EMITTER_OFFSETS 42
#define FILE_EMITTERS 43
#define FILE_PARTICLE_SPRITES 47
#define NO_OFFSET -1
#define DOUBLE_SIDED 0x40
#define SPRITE_VERTICES 0               /* a sprite brings its own */
#define LINE_VERTICES 6
#define LINE_TRIANGLES 4
/* the triangles a particle has for itself; lines and trails share theirs */
#define TRIANGLE_OWN 1
#define QUAD_OWN 2
#define SPRITE_OWN 0
#define LINE_OWN 0
#define TRAIL_OWN 0
#define TRAIL_VERTICES 16               /* two sets of eight, used in turn */

typedef struct {
    s16 x, y;
} ShapeCorner;

extern Triangle gLineTriangles[5];
extern Triangle gTrailTriangles[8];
extern Sprite **gParticleSprites;
extern s32 gParticleSpriteCount;
extern ShapeCorner gTriShape[3];
extern ShapeCorner gQuadShape[4];

void *romLoadFile(s32 file);
void memFree(void *data);
void *memAllocSafe(s32 size, u32 colour);
void *assetGet(s32 asset);
Sprite *spriteLoad(s32 id, s32 flags);
void spriteFree(Sprite *sprite);

/* @implements 0x800AE270 us particlesFree
   WHAT IT DOES: frees the particles of a level
   HOW: the pools, the models and the sprites; the descriptions stay
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void particlesFree(void) {
    particleFreePools();
    particleFreeMeshes();
    particleFreeSprites();
}

/* @implements 0x800AE2A0 us particlesFreeAll
   WHAT IT DOES: frees all there is of the particles (unreached)
   HOW: as particlesFree, and the descriptions
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void particlesFreeAll(void) {
    particleFreePools();
    particleFreeMeshes();
    emittersFree();
    particleFreeSprites();
}

/* @implements 0x800AE2D8 us particleFreeSprites
   WHAT IT DOES: lets go of the sprites that were kept loaded
   HOW: frees each, then the list
   WAITS: no
   entry: nothing; exit: gParticleSprites cleared */
void particleFreeSprites(void) {
    s32 i;

    if (gParticleSprites != NULL) {
        for (i = 0; i < gParticleSpriteCount; i++) {
            spriteFree(gParticleSprites[i]);
        }
        memFree(gParticleSprites);
        gParticleSprites = NULL;
    }
}

/* @implements 0x800AE374 us particleFreePools
   WHAT IT DOES: frees the five pools
   HOW: each pointer that is set
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void particleFreePools(void) {
    if (gTriParticles != NULL) {
        memFree(gTriParticles);
        gTriParticles = NULL;
    }
    if (gQuadParticles != NULL) {
        memFree(gQuadParticles);
        gQuadParticles = NULL;
    }
    if (gSpriteParticles != NULL) {
        memFree(gSpriteParticles);
        gSpriteParticles = NULL;
    }
    if (gLineParticles != NULL) {
        memFree(gLineParticles);
        gLineParticles = NULL;
    }
    if (gTrailParticles != NULL) {
        memFree(gTrailParticles);
        gTrailParticles = NULL;
    }
}

/* @implements 0x800AE438 us particleFreeMeshes
   WHAT IT DOES: frees the vertices and triangles of the particles' models
   HOW: each pointer that is set
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void particleFreeMeshes(void) {
    if (gParticleVertices != NULL) {
        memFree(gParticleVertices);
        gParticleVertices = NULL;
    }
    if (gParticleTriangles != NULL) {
        memFree(gParticleTriangles);
        gParticleTriangles = NULL;
    }
}

/* @implements 0x800AE490 us emittersFree
   WHAT IT DOES: frees the descriptions of particles and emitters
   HOW: each pointer that is set
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void emittersFree(void) {
    if (gParticleDescData != NULL) {
        memFree(gParticleDescData);
        gParticleDescData = NULL;
    }
    if (gParticleDescs != NULL) {
        memFree(gParticleDescs);
        gParticleDescs = NULL;
    }
    if (gEmitterDescData != NULL) {
        memFree(gEmitterDescData);
        gEmitterDescData = NULL;
    }
    if (gEmitterDescs != NULL) {
        memFree(gEmitterDescs);
        gEmitterDescs = NULL;
    }
}

/* @implements 0x800AE530 us emittersInit
   WHAT IT DOES: loads the descriptions of particles and emitters
   HOW: files 40 and 42 are offsets into 41 and 43, made into pointers here. Each count is the last
        one's number, so the last description is never used
   WAITS: for the files
   entry: nothing; exit: gParticleDescs and gEmitterDescs set */
void emittersInit(void) {
    s32 i;

    emittersFree();
    gParticleDescs = romLoadFile(FILE_PARTICLE_OFFSETS);
    gParticleDescCount = -1;
    while ((s32) gParticleDescs[gParticleDescCount + 1] != NO_OFFSET) {
        gParticleDescCount++;
    }
    gParticleDescData = romLoadFile(FILE_PARTICLES);
    for (i = 0; i < gParticleDescCount; i++) {
        gParticleDescs[i] = (ParticleDesc *) ((s32) gParticleDescs[i] + (s32) gParticleDescData);
    }
    gEmitterDescs = romLoadFile(FILE_EMITTER_OFFSETS);
    gEmitterDescCount = -1;
    while ((s32) gEmitterDescs[gEmitterDescCount + 1] != NO_OFFSET) {
        gEmitterDescCount++;
    }
    gEmitterDescData = romLoadFile(FILE_EMITTERS);
    for (i = 0; i < gEmitterDescCount; i++) {
        gEmitterDescs[i] = (EmitterDesc *) ((s32) gEmitterDescs[i] + (s32) gEmitterDescData);
        if (gEmitterDescs[i]->colours != NO_COLOURS) {
            gEmitterDescs[i]->colours = assetGet((s32) gEmitterDescs[i]->colours);
        }
    }
}

/* @implements 0x800AE728 us particlesInit
   WHAT IT DOES: makes the pools for a level
   HOW: a number below 0 stands for the usual one. The models of a pool lie behind its particles;
        lines and trails share their triangles, which are in the program
   WAITS: for the sprites
   entry: how many of each kind; exit: the pools allocated and empty */
void particlesInit(s32 triangles, s32 quads, s32 sprites, s32 lines, s32 trails) {
    s32 i;
    s32 unused1;
    ParticleModel *models;
    s16 *ids;
    Vertex *vertex;
    Triangle *triangle;
    s32 unused2;

    gParticleColour = 0;
    if (triangles < 0) {
        triangles = 16;
    }
    if (quads < 0) {
        quads = 16;
    }
    if (sprites < 0) {
        sprites = 208;
    }
    if (lines < 0) {
        lines = 160;
    }
    if (trails < 0) {
        trails = 64;
    }
    gTriParticleMax = triangles;
    gTriParticlesFull = FALSE;
    gQuadParticleMax = quads;
    gQuadParticlesFull = FALSE;
    gSpriteParticleMax = sprites;
    gSpriteParticlesFull = FALSE;
    gLineParticleMax = lines;
    gLineParticlesFull = FALSE;
    gTrailParticleMax = trails;
    gTrailParticlesFull = FALSE;
    particleFreeMeshes();
    gParticleVertices = memAllocSafe((triangles * 3 + quads * 4 + sprites * SPRITE_VERTICES + lines * LINE_VERTICES + trails * TRAIL_VERTICES) * sizeof(Vertex), COLOUR_PARTICLES);
    gParticleTriangles = memAllocSafe((triangles * TRIANGLE_OWN + quads * QUAD_OWN + sprites * SPRITE_OWN + lines * LINE_OWN + trails * TRAIL_OWN) * sizeof(Triangle), COLOUR_PARTICLES);
    gParticleSkipOff = 0;
    particleFreePools();
    if (gTriParticleMax > 0) {
        gTriParticleCount = 0;
        gTriParticles = memAllocSafe(triangles * (sizeof(Particle) + sizeof(ParticleModel)), COLOUR_PARTICLES);
    }
    if (gQuadParticleMax > 0) {
        gQuadParticleCount = 0;
        gQuadParticles = memAllocSafe(quads * (sizeof(Particle) + sizeof(ParticleModel)), COLOUR_PARTICLES);
    }
    if (gSpriteParticleMax > 0) {
        gSpriteParticleCount = 0;
        gSpriteParticles = memAllocSafe(sprites * sizeof(Particle), COLOUR_PARTICLES);
    }
    if (gLineParticleMax > 0) {
        gLineParticleCount = 0;
        gLineParticles = memAllocSafe(lines * (sizeof(Particle) + sizeof(ParticleModel)), COLOUR_PARTICLES);
    }
    if (gTrailParticleMax > 0) {
        gTrailParticleCount = 0;
        gTrailParticles = memAllocSafe(trails * (sizeof(TrailParticle) + sizeof(ParticleModel)), COLOUR_PARTICLES);
    }
    vertex = &gParticleVertices[gSpriteParticleMax * SPRITE_VERTICES];
    triangle = &gParticleTriangles[gSpriteParticleMax * SPRITE_OWN];
    models = (ParticleModel *) ((u8 *) gTriParticles + gTriParticleMax * sizeof(Particle));
    for (i = 0; i < gTriParticleMax; i++) {
        gTriParticles[i].u.model = i + models;
        particleMakeTriangle(gTriParticles[i].u.model, &vertex, &triangle);
    }
    models = (ParticleModel *) ((u8 *) gQuadParticles + gQuadParticleMax * sizeof(Particle));
    for (i = 0; i < gQuadParticleMax; i++) {
        gQuadParticles[i].u.model = i + models;
        particleMakeQuad(gQuadParticles[i].u.model, &vertex, &triangle);
    }
    models = (ParticleModel *) ((u8 *) gLineParticles + gLineParticleMax * sizeof(Particle));
    for (i = 0; i < gLineParticleMax; i++) {
        gLineParticles[i].u.model = i + models;
        triangle = gLineTriangles;
        particleMakeLine(gLineParticles[i].u.model, &vertex, &triangle);
    }
    models = (ParticleModel *) ((u8 *) gTrailParticles + gTrailParticleMax * sizeof(TrailParticle));
    for (i = 0; i < gTrailParticleMax; i++) {
        gTrailParticles[i].p.u.model = i + models;
        triangle = gTrailTriangles;
        particleMakeTrail(gTrailParticles[i].p.u.model, &vertex, &triangle);
    }
    for (i = 0; i < gTriParticleMax; i++) {
        gTriParticles[i].kind = 0;
    }
    for (i = 0; i < gQuadParticleMax; i++) {
        gQuadParticles[i].kind = 0;
    }
    for (i = 0; i < gSpriteParticleMax; i++) {
        gSpriteParticles[i].kind = 0;
    }
    for (i = 0; i < gLineParticleMax; i++) {
        gLineParticles[i].kind = 0;
    }
    for (i = 0; i < gTrailParticleMax; i++) {
        gTrailParticles[i].p.kind = 0;
    }
    if (gParticleSprites == NULL) {
        ids = romLoadFile(FILE_PARTICLE_SPRITES);
        gParticleSpriteCount = 0;
        while (ids[gParticleSpriteCount] != -1) {
            gParticleSpriteCount++;
        }
        gParticleSprites = memAllocSafe(gParticleSpriteCount * sizeof(Sprite *), COLOUR_SPRITES);
        for (i = 0; i < gParticleSpriteCount; i++) {
            gParticleSprites[i] = spriteLoad(ids[i] & 0x3FFF, 1);
        }
        memFree(ids);
    }
}

/* @implements 0x800AEE14 us particleMakeTriangle
   WHAT IT DOES: makes the model of a particle that is one triangle
   HOW: takes three vertices and a triangle from the two pointers
   WAITS: no
   entry: the model, the next vertex and triangle; exit: the model made, both moved on */
void particleMakeTriangle(ParticleModel *model, Vertex **vertex, Triangle **triangle) {
    s16 i;
    Vertex *v;
    Triangle *t;
    ShapeCorner *corner;

    model->vertexCount = 3;
    model->vertices = *vertex;
    v = *vertex;
    corner = gTriShape;
    for (i = 0; i < 3; i++) {
        v->x = corner->x;
        v->y = corner->y;
        corner++;
        v->z = 0;
        v->r = 255;
        v->g = 255;
        v->b = 255;
        v->a = 255;
        v++;
    }
    *vertex = v;
    model->triangleCount = 1;
    model->triangles = *triangle;
    t = *triangle;
    t->vi.s.flags = DOUBLE_SIDED;
    t->vi.s.vi0 = 2;
    t->vi.s.vi1 = 1;
    t->vi.s.vi2 = 0;
    t++;
    *triangle = t;
}

/* @implements 0x800AEEB8 us particleMakeQuad
   WHAT IT DOES: makes the model of a particle that is a square
   HOW: four vertices, two triangles; the texture's far edges are set by particleFitQuad
   WAITS: no
   entry: the model, the next vertex and triangle; exit: the model made, both moved on */
void particleMakeQuad(ParticleModel *model, Vertex **vertex, Triangle **triangle) {
    s16 i;
    Vertex *v;
    Triangle *t;
    ShapeCorner *corner;

    model->vertexCount = 4;
    model->vertices = *vertex;
    v = *vertex;
    corner = gQuadShape;
    for (i = 0; i < 4; i++) {
        v->x = corner->x;
        v->y = corner->y;
        corner++;
        v->z = 0;
        v->r = 255;
        v->g = 255;
        v->b = 255;
        v->a = 255;
        v++;
    }
    *vertex = v;
    model->triangleCount = 2;
    model->triangles = *triangle;
    t = *triangle;
    t->vi.s.flags = DOUBLE_SIDED;
    t->vi.s.vi0 = 3;
    t->u0 = 0;
    t->vi.s.vi1 = 1;
    t->v1 = 0;
    t->vi.s.vi2 = 0;
    t->u2 = 0;
    t->v2 = 0;
    t++;
    t->vi.s.flags = DOUBLE_SIDED;
    t->vi.s.vi0 = 3;
    t->u0 = 0;
    t->vi.s.vi1 = 2;
    t->vi.s.vi2 = 1;
    t->v2 = 0;
    t++;
    *triangle = t;
}

/* @implements 0x800AEF88 us particleMakeLine
   WHAT IT DOES: makes the model of a ribbon
   HOW: six vertices; the triangles are those shared by all
   WAITS: no
   entry: the model, the next vertex, the triangles; exit: the model made, the vertex moved on */
void particleMakeLine(ParticleModel *model, Vertex **vertex, Triangle **triangle) {
    s32 i;
    Vertex *v;

    model->vertexCount = LINE_VERTICES;
    model->triangleCount = LINE_TRIANGLES;
    model->vertices = *vertex;
    model->triangles = *triangle;
    v = *vertex;
    for (i = 0; i < LINE_VERTICES; i++) {
        v->r = 255;
        v->g = 255;
        v->b = 255;
        v->a = 255;
        v++;
    }
    *vertex = v;
}

/* @implements 0x800AF024 us particleMakeTrail
   WHAT IT DOES: makes the model of a point of a trail
   HOW: eight vertices, twice, to draw one set while the other is made
   WAITS: no
   entry: the model, the next vertex, the triangles; exit: the model made, the vertex moved on */
void particleMakeTrail(ParticleModel *model, Vertex **vertex, Triangle **triangle) {
    s32 i;
    Vertex *v;

    model->vertexCount = 8;
    model->triangleCount = 8;
    model->vertices = *vertex;
    model->triangles = *triangle;
    v = *vertex;
    for (i = 0; i < TRAIL_VERTICES; i++) {
        v->r = 255;
        v->g = 255;
        v->b = 255;
        v->a = 255;
        v++;
    }
    *vertex = v;
}

/* @implements 0x800AF0A4 us particleFitTriangle
   WHAT IT DOES: lays the texture over a particle that is a triangle
   HOW: the top in the middle of the texture's upper edge
   WAITS: no
   entry: the particle with its texture; exit: the triangle's texture coordinates */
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

/* @implements 0x800AF0F0 us particleFitQuad
   WHAT IT DOES: lays the texture over a particle that is a square
   HOW: the far edges only. One height is written as the width; all these textures are square
   WAITS: no
   entry: the particle with its texture; exit: the triangles' texture coordinates */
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
