/* models.c: the object models: loads each once and gives each object a use of its own, and works out
 * what the data leaves out: the normals for the light, and the planes with which things are kept out
 * of solid models.
 */
#include "model.h"

#define FREE_SLOT -1                    /* ModelSlot.id */
#define COLOUR_CACHE 0x00FF00FF         /* who asked for the memory */
#define COLOUR_MODELS 0xFF0000FF
#define COLOUR_INSTANCES 0xFFFF
#define COLOUR_NORMALS 0xFF7F7FFF

#define NOT_ANY 0x8000                  /* a texture's number: one of the models' own */
#define NEAR 4                          /* two corners nearer than this are one */

/* what lies behind a record begins at a whole 16 bytes */
#define ALIGNED(size) (((size) + 15) & ~(size_t) 15)

/* A loaded model */
typedef struct ModelSlot {
    s32 id;
    ObjectModel *model;
} ModelSlot;

extern ModelSlot *gModelSlots;          /* room for every model there is */
extern s32 *gFreeModelSlots;
extern s32 gModelSlotCount;             /* the slots ever used */
extern s32 gFreeModelSlotCount;
extern s32 gMotionLimit;                /* load no more than this many of a model's, 0: all */

/* @implements 0x8005F850 us modelsInit
   WHAT IT DOES: sets up the list of loaded models
   HOW: with room for all of them, and for the sums of the largest animation
   WAITS: no
   entry: nothing; exit: the lists */
void modelsInit(void) {
    const ObjectModel *model;
    s32 count;
    s32 places;
    s32 i;

    count = packCount(PACK_OBJECT_MODEL);
    gModelSlots = memAllocSafe(count * sizeof(ModelSlot), COLOUR_CACHE);
    gFreeModelSlots = memAllocSafe(count * sizeof(s32), COLOUR_CACHE);
    gModelSlotCount = 0;
    gFreeModelSlotCount = 0;
    places = 0;
    for (i = 0; i < count; i++) {
        model = packFile(PACK_OBJECT_MODEL, i);
        if (model != NULL && places < model->animatedVertexCount) {
            places = model->animatedVertexCount;
        }
    }
    gAnimationDeltas = memAllocSafe(places * sizeof(Vec3s), COLOUR_CACHE);
    gMotionLimit = 0;
}

/* @implements 0x8005F99C us modelNew
   WHAT IT DOES: gives a use of a model, which is loaded when nobody has it yet
   HOW: copies the record, loads the textures and makes the normals. A number that does not exist gives
   model 0
   WAITS: no
   entry: the number, MODEL_WANT_ bits; exit: the use or NULL */
ModelInstance *modelNew(s32 id, s32 wants) {
    s32 i;
    s32 slot;
    ObjectModel *model;
    ModelInstance *instance;
    s32 failed;

    if (id >= packCount(PACK_OBJECT_MODEL)) {
        id = 0;
    }
    for (i = 0; i < gModelSlotCount; i++) {
        if (id == gModelSlots[i].id) {
            model = gModelSlots[i].model;
            instance = modelNewInstance(model, wants);
            if (instance != NULL) {
                model->refCount++;
            }
            return instance;
        }
    }
    model = packCopy(PACK_OBJECT_MODEL, id, COLOUR_MODELS, 0, NULL);
    if (model == NULL) {
        return NULL;
    }
    model->refCount = 1;
    if (gMotionLimit != 0 && model->numberOfAnimations > gMotionLimit) {
        model->numberOfAnimations = gMotionLimit;
    }
    failed = FALSE;
    for (i = 0; i < model->numberOfTextures; i++) {
        model->textures[i].texture = textureLoad(model->textures[i].number | NOT_ANY);
        if (model->textures[i].texture == NULL) {
            failed = TRUE;
        }
    }
    if (!failed) {
        modelMakeNormals(model);
        instance = modelNewInstance(model, wants);
        if (instance != NULL) {
            if (gFreeModelSlotCount > 0) {
                gFreeModelSlotCount--;
                slot = gFreeModelSlots[gFreeModelSlotCount];
            } else {
                slot = gModelSlotCount;
                gModelSlotCount++;
            }
            gModelSlots[slot].id = id;
            gModelSlots[slot].model = model;
            return instance;
        }
    }
    modelFree(model);
    return NULL;
}

/* @implements 0x8005FCD0 us modelNewInstance
   WHAT IT DOES: makes one more use of a loaded model, with vertices of its own when they will change
   HOW: two sets of vertices for an animated model, with room behind them for the animation's sums; one
   set for a lit one; else the model's own are used
   WAITS: no
   entry: the model, MODEL_WANT_ bits; exit: the use or NULL */
ModelInstance *modelNewInstance(ObjectModel *model, s32 wants) {
    size_t set;                 /* the bytes of one set of vertices */
    u8 *behind;
    ModelInstance *instance;

    set = ALIGNED(model->numberOfVertices * sizeof(Vertex));
    if (model->numberOfAnimations != 0 && (wants & MODEL_WANT_ANIMATION)) {
        instance = memAlloc(ALIGNED(sizeof(ModelInstance)) + set * 2 + model->animatedVertexCount * sizeof(Vec3s),
                            COLOUR_INSTANCES);
        if (instance == NULL) {
            return NULL;
        }
        behind = (u8 *) instance + ALIGNED(sizeof(ModelInstance));
        instance->vertices[0] = (Vertex *) behind;
        instance->vertices[1] = (Vertex *) (behind + set);
        instance->places = (Vec3s *) (behind + set * 2);
        instance->animUpdateTimer = VERTICES_ANIMATED;
    } else if (model->normals != NULL && (wants & MODEL_WANT_LIGHT)) {
        instance = memAlloc(ALIGNED(sizeof(ModelInstance)) + set, COLOUR_INSTANCES);
        if (instance == NULL) {
            return NULL;
        }
        behind = (u8 *) instance + ALIGNED(sizeof(ModelInstance));
        instance->vertices[0] = (Vertex *) behind;
        instance->vertices[1] = (Vertex *) behind;
        instance->places = NULL;
        instance->animUpdateTimer = VERTICES_LIT;
    } else {
        instance = memAlloc(sizeof(ModelInstance), COLOUR_INSTANCES);
        if (instance == NULL) {
            return NULL;
        }
        instance->vertices[0] = model->vertices;
        instance->vertices[1] = model->vertices;
        instance->places = NULL;
        instance->animUpdateTimer = VERTICES_SHARED;
    }
    instance->headX = 0;
    instance->headY = 0;
    instance->headZ = 0;
    instance->headTilt = 0;
    instance->model = model;
    instance->animationId = -1;
    instance->animationFrame = -1;
    instance->lastAnimFrame = -1;       /* no frame: the first is always worked out */
    instance->vertexBuffer = 0;
    instance->modelType = 0;
    if (instance->animUpdateTimer != VERTICES_SHARED) {
        memcpy(instance->vertices[0], model->vertices, model->numberOfVertices * sizeof(Vertex));
        if (instance->vertices[1] != instance->vertices[0]) {
            memcpy(instance->vertices[1], model->vertices, model->numberOfVertices * sizeof(Vertex));
        }
    }
    return instance;
}

/* @implements 0x8005FF40 us modelFreeInstance
   WHAT IT DOES: gives a use of a model back, and the model with its last one
   HOW: the model's slot goes to the free ones. When the last use is of a model that is not in the list
   nothing is given back
   WAITS: no
   entry: the use or NULL; exit: the memory free */
void modelFreeInstance(ModelInstance *instance) {
    s32 i;
    s32 slot;
    ObjectModel *model;

    if (instance != NULL) {
        model = instance->model;
        model->refCount--;
        if (model->refCount > 0) {
            memFree(instance);
        } else {
            slot = -1;
            for (i = 0; i < gModelSlotCount; i++) {
                if (model == gModelSlots[i].model) {
                    slot = i;
                }
            }
            if (slot != -1) {
                modelFree(model);
                gFreeModelSlots[gFreeModelSlotCount] = slot;
                gFreeModelSlotCount++;
                gModelSlots[slot].id = FREE_SLOT;
                gModelSlots[slot].model = NULL;
                memFree(instance);
            }
        }
    }
}

/* @implements 0x80060058 us modelFree
   WHAT IT DOES: gives a model's memory and its textures back
   HOW: the animations stay: they are the data's own
   WAITS: no
   entry: the model; exit: all free */
void modelFree(ObjectModel *model) {
    s32 i;

    for (i = 0; i < model->numberOfTextures; i++) {
        if (model->textures[i].texture != NULL) {
            textureFree(model->textures[i].texture);
        }
    }
    if (model->facets != NULL) {
        memFree(model->facets);
    }
    if (model->planes != NULL) {
        memFree(model->planes);
    }
    if (model->normals != NULL) {
        memFree(model->normals);
    }
    memFree(model);
}

/* @draft 0x8006017C us modelMakePlanes
   WHAT IT DOES: works out the planes of a model's solid triangles and of the walls over their edges
   HOW: a triangle's plane from its corners. A wall stands on the edge between two triangles and leans
   the way between their two planes: its third corner is 10 along the sum of the two normals
   WAITS: no
   entry: the model; exit: ObjectModel.facets, planes and numberOfFacets, or nothing when memory is short */
void modelMakePlanes(ObjectModel *model) {
    s32 t;
    s32 start;
    s32 end;
    s32 count;
    s32 b;
    s32 k;
    s32 next;
    s32 facet;
    s32 vertexStart;
    s32 first;
    s32 second;
    Vertex *vertex;
    f32 x1, y1, z1;
    f32 x2, y2, z2;
    f32 x3, y3, z3;
    f32 a, b2, c;
    f32 sumA, sumB, sumC;
    f32 length;
    s32 plane;

    if (model->facets != NULL) {
        return;
    }
    count = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        start = model->batches[b].triangleStart;
        end = model->batches[b + 1].triangleStart;
        if (!(model->batches[b].flags & MODEL_BATCH_NOT_SOLID)) {
            count = count + end - start;
        }
    }
    model->facets = memAlloc(count * sizeof(ModelFacet), COLOUR_MODELS);
    if (model->facets == NULL) {
        return;
    }
    model->planes = memAlloc(count * 4 * sizeof(Plane), COLOUR_MODELS);
    if (model->planes == NULL) {
        memFree(model->facets);
        model->facets = NULL;
        return;
    }

    count = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        start = model->batches[b].triangleStart;
        vertexStart = model->batches[b].vertexStart;
        end = model->batches[b + 1].triangleStart;
        if (model->batches[b].flags & MODEL_BATCH_NOT_SOLID) {
            end = start - 1;
        }
        for (t = start; t < end; t++) {
            vertex = &model->vertices[model->triangles[t].vi.v[1] + vertexStart];
            x1 = vertex->x;
            y1 = vertex->y;
            z1 = vertex->z;
            vertex = &model->vertices[model->triangles[t].vi.v[2] + vertexStart];
            x2 = vertex->x;
            y2 = vertex->y;
            z2 = vertex->z;
            vertex = &model->vertices[model->triangles[t].vi.v[3] + vertexStart];
            x3 = vertex->x;
            y3 = vertex->y;
            z3 = vertex->z;
            a = y1 * (z2 - z3) + y2 * (z3 - z1) + y3 * (z1 - z2);
            b2 = z1 * (x2 - x3) + z2 * (x3 - x1) + z3 * (x1 - x2);
            c = x1 * (y2 - y3) + x2 * (y3 - y1) + x3 * (y1 - y2);
            length = sqrtf(a * a + b2 * b2 + c * c);
            if (length > 0.0) {
                a /= length;
                b2 /= length;
                c /= length;
            }
            model->planes[count].a = a;
            model->planes[count].b = b2;
            model->planes[count].c = c;
            model->planes[count].d = -(x1 * a + y1 * b2 + z1 * c);
            model->facets[count].plane = count;
            model->facets[count].edges[0] = count;
            model->facets[count].edges[1] = count;
            model->facets[count].edges[2] = count;
            count++;
        }
    }
    model->numberOfFacets = count;
    modelFindNeighbours(model);

    facet = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        start = model->batches[b].triangleStart;
        vertexStart = model->batches[b].vertexStart;
        end = model->batches[b + 1].triangleStart;
        if (model->batches[b].flags & MODEL_BATCH_NOT_SOLID) {
            end = start - 1;
        }
        for (t = start; t < end; t++) {
            plane = model->facets[facet].plane;
            a = model->planes[plane].a;
            b2 = model->planes[plane].b;
            c = model->planes[plane].c;
            for (k = 0; k < 3; k++) {
                next = k + 1;
                if (next >= 3) {
                    next = 0;
                }
                first = model->triangles[t].vi.v[k + 1] + vertexStart;
                second = model->triangles[t].vi.v[next + 1] + vertexStart;
                plane = model->facets[facet].edges[k];
                sumA = model->planes[plane].a + a;
                sumB = model->planes[plane].b + b2;
                sumC = model->planes[plane].c + c;
                vertex = &model->vertices[first];
                x1 = vertex->x;
                y1 = vertex->y;
                z1 = vertex->z;
                vertex = &model->vertices[second];
                x2 = vertex->x;
                y2 = vertex->y;
                z2 = vertex->z;
                x3 = sumA * 10.0f + x1;
                y3 = sumB * 10.0f + y1;
                z3 = sumC * 10.0f + z1;
                sumA = y1 * (z2 - z3) + y2 * (z3 - z1) + y3 * (z1 - z2);
                sumB = z1 * (x2 - x3) + z2 * (x3 - x1) + z3 * (x1 - x2);
                sumC = x1 * (y2 - y3) + x2 * (y3 - y1) + x3 * (y1 - y2);
                length = sqrtf(sumA * sumA + sumB * sumB + sumC * sumC);
                if (length > 0.0) {
                    sumA /= length;
                    sumB /= length;
                    sumC /= length;
                }
                model->facets[facet].edges[k] = count;
                model->planes[count].a = sumA;
                model->planes[count].b = sumB;
                model->planes[count].c = sumC;
                model->planes[count].d = -(x1 * sumA + y1 * sumB + z1 * sumC);
                count++;
            }
            facet++;
        }
    }
}

/* @implements 0x80060910 us modelFindNeighbours
   WHAT IT DOES: finds for each edge of a model's solid triangles the triangle on its other side
   HOW: modelFindEdge; an edge with none gets the triangle itself
   WAITS: no
   entry: the model; exit: ModelFacet.edges */
void modelFindNeighbours(ObjectModel *model) {
    s32 count;
    s32 b;
    s32 k;
    s32 next;
    s32 t;
    s32 end;
    s32 start;
    s32 vertexStart;
    s32 other;
    s32 first;
    ModelBatch *batch;
    s32 edge;
    s32 otherBatch;

    count = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        batch = &model->batches[b];
        start = batch->triangleStart;
        vertexStart = batch->vertexStart;
        end = batch[1].triangleStart;
        if (batch->flags & MODEL_BATCH_NOT_SOLID) {
            end = start - 1;
        }
        for (t = start; t < end; t++) {
            model->facets[count].plane = count;
            for (k = 0; k < 3; k++) {
                next = k + 1;
                if (next >= 3) {
                    next = 0;
                }
                first = model->triangles[t].vi.v[k + 1] + vertexStart;
                other = modelFindEdge(model, t, first, model->triangles[t].vi.v[next + 1] + vertexStart,
                                      &otherBatch, &edge);
                if (other != -1) {
                    model->facets[count].edges[k] = other;
                } else {
                    model->facets[count].edges[k] = count;
                }
            }
            count++;
        }
    }
}

/* @implements 0x80060AC8 us modelFindEdge
   WHAT IT DOES: finds another solid triangle of a model with a given edge
   HOW: compares all edges with edgeIsSame
   WAITS: no
   entry: the model, the triangle to leave out, the edge's two vertices, where the batch and the edge go
   exit: the triangle's number among the solid ones, -1 when there is none */
s32 modelFindEdge(ObjectModel *model, s32 skip, s32 from, s32 to, s32 *batchFound, s32 *edge) {
    s32 b;
    s32 end;
    s32 start;
    s32 t;
    s32 k;
    s32 next;
    s32 vertexStart;
    s32 count;
    s32 first;
    s32 second;

    count = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        start = model->batches[b].triangleStart;
        vertexStart = model->batches[b].vertexStart;
        end = model->batches[b + 1].triangleStart;
        if (model->batches[b].flags & MODEL_BATCH_NOT_SOLID) {
            end = start - 1;
        }
        for (t = start; t < end; t++) {
            if (t != skip) {
                for (k = 0; k < 3; k++) {
                    next = k + 1;
                    if (next >= 3) {
                        next = 0;
                    }
                    first = model->triangles[t].vi.v[k + 1] + vertexStart;
                    second = model->triangles[t].vi.v[next + 1] + vertexStart;
                    if (edgeIsSame(model->vertices, from, to, first, second)) {
                        *edge = k;
                        *batchFound = b;
                        return count;
                    }
                }
            }
            count++;
        }
    }
    return -1;
}

/* true when b lies within NEAR of a, for each of x, y and z */
#define IS_NEAR(a, b)                                                                                  \
    ((a)->x - NEAR < (b)->x && (b)->x < (a)->x + NEAR && (a)->y - NEAR < (b)->y                        \
     && (b)->y < (a)->y + NEAR && (a)->z - NEAR < (b)->z && (b)->z < (a)->z + NEAR)

/* @implements 0x80060C58 us edgeIsSame
   WHAT IT DOES: says if two edges are one, either way round
   HOW: by the vertices' numbers, then by their places
   WAITS: no
   entry: the vertices, the two of one edge, the two of the other
   exit: 1 the same vertices, 2 the same places, 0 not the same */
s32 edgeIsSame(Vertex *vertices, s32 a, s32 b, s32 c, s32 d) {
    Vertex *va;
    Vertex *vb;
    Vertex *vc;
    Vertex *vd;

    if ((a == c && b == d) || (a == d && b == c)) {
        return 1;
    }
    va = &vertices[a];
    vb = &vertices[b];
    vc = &vertices[c];
    vd = &vertices[d];
    if (IS_NEAR(vc, va)) {
        if (IS_NEAR(vd, vb)) {
            return 2;
        }
    } else if (IS_NEAR(vd, va)) {
        if (IS_NEAR(vc, vb)) {
            return 2;
        }
    }
    return 0;
}

/* @draft 0x80060EA8 us modelMakeNormals
   WHAT IT DOES: works out the normals of the vertices that are lit or mirror their surroundings
   HOW: the normals of the triangles are added up at their corners; corners at one place share a sum
   when their batches are of one group. One normal is kept for each vertex of those batches, in order
   WAITS: no
   entry: the model; exit: ObjectModel.normals, NULL when none is needed; 1 when memory is short */
s32 modelMakeNormals(ObjectModel *model) {
    Vertex *vertices;
    Triangle *triangles;
    Vec3f *faces;
    Vec3f *sums;
    ModelBatch *batches;
    Vec3s *normals;
    s16 *sumIds;
    s16 b;
    s16 i;
    s16 t;
    s16 v;
    s16 w;
    s16 j;
    s16 vertexStart;
    s16 sumCount;
    s16 sumId;
    s16 px;
    s16 py;
    s16 pz;
    u8 group;
    f32 length;
    f32 x[3];
    f32 y[3];
    f32 z[3];

    batches = model->batches;
    model->normals = NULL;
    i = 0;
    for (b = 0; b < model->numberOfBatches; b++) {
        if (batches[b].group != GROUP_NOT_LIT || (batches[b].flags & MODEL_BATCH_MIRROR)) {
            i += batches[b + 1].vertexStart - batches[b].vertexStart;
        }
    }
    if (i > 0) {
        vertices = model->vertices;
        triangles = model->triangles;
        faces = memAlloc(model->numberOfTriangles * sizeof(Vec3f), COLOUR_NORMALS);
        if (faces == NULL) {
            return 1;
        }
        normals = memAlloc(i * sizeof(Vec3s), COLOUR_NORMALS);
        if (normals == NULL) {
            memFree(faces);
            return 1;
        }
        for (b = 0; b < model->numberOfBatches; b++) {
            vertexStart = batches[b].vertexStart;
            for (t = batches[b].triangleStart; t < batches[b + 1].triangleStart; t++) {
                for (i = 0; i < 3; i++) {
                    sumId = triangles[t].vi.v[i + 1] + vertexStart;
                    x[i] = vertices[sumId].x;
                    y[i] = vertices[sumId].y;
                    z[i] = vertices[sumId].z;
                }
                faces[t].x = (z[0] - z[2]) * (y[0] - y[1]) - (y[0] - y[2]) * (z[0] - z[1]);
                faces[t].y = (z[0] - z[1]) * (x[0] - x[2]) - (x[0] - x[1]) * (z[0] - z[2]);
                faces[t].z = (x[0] - x[1]) * (y[0] - y[2]) - (x[0] - x[2]) * (y[0] - y[1]);
                length = sqrtf(faces[t].x * faces[t].x + faces[t].y * faces[t].y + faces[t].z * faces[t].z);
                if (length != 0.0f) {
                    faces[t].x /= length;
                    faces[t].y /= length;
                    faces[t].z /= length;
                }
            }
        }

        sumIds = memAlloc(model->numberOfVertices * sizeof(s16), COLOUR_NORMALS);
        if (sumIds == NULL) {
            memFree(faces);
            memFree(normals);
            return 1;
        }
        sumCount = 0;
        for (b = 0; b < model->numberOfBatches; b++) {
            for (v = batches[b].vertexStart; v < batches[b + 1].vertexStart; v++) {
                group = batches[b].group;
                if (group < GROUP_NOT_SHARED) {
                    sumId = -1;
                    px = vertices[v].x;
                    py = vertices[v].y;
                    pz = vertices[v].z;
                    for (j = 0; j <= b && sumId < 0; j++) {
                        if (batches[j].group == group) {
                            w = batches[j].vertexStart;
                            while (((j == b && w < v) || (j != b && w < batches[j + 1].vertexStart)) && sumId < 0) {
                                if (px == vertices[w].x && py == vertices[w].y && pz == vertices[w].z) {
                                    sumId = sumIds[w];
                                }
                                w++;
                            }
                        }
                    }
                    if (sumId < 0) {
                        sumIds[v] = sumCount;
                        sumCount++;
                    } else {
                        sumIds[v] = sumId;
                    }
                } else if (group == GROUP_NOT_SHARED) {
                    sumIds[v] = sumCount;
                    sumCount++;
                } else if (batches[b].flags & MODEL_BATCH_MIRROR) {
                    sumId = -1;
                    px = vertices[v].x;
                    py = vertices[v].y;
                    pz = vertices[v].z;
                    for (j = 0; j <= b && sumId < 0; j++) {
                        if (batches[j].flags & MODEL_BATCH_MIRROR) {
                            w = batches[j].vertexStart;
                            while (((j == b && w < v) || (j != b && w < batches[j + 1].vertexStart)) && sumId < 0) {
                                if (px == vertices[w].x && py == vertices[w].y && pz == vertices[w].z) {
                                    sumId = sumIds[w];
                                }
                                w++;
                            }
                        }
                    }
                    if (sumId < 0) {
                        sumIds[v] = sumCount;
                        sumCount++;
                    } else {
                        sumIds[v] = sumId;
                    }
                } else {
                    sumIds[v] = -1;
                }
            }
        }

        sums = memAlloc(sumCount * sizeof(Vec3f), COLOUR_NORMALS);
        if (sums == NULL) {
            memFree(faces);
            memFree(normals);
            memFree(sumIds);
            return 1;
        }
        for (i = 0; i < sumCount; i++) {
            sums[i].x = 0.0f;
            sums[i].y = 0.0f;
            sums[i].z = 0.0f;
        }
        for (b = 0; b < model->numberOfBatches; b++) {
            if (batches[b].group != GROUP_NOT_LIT || (batches[b].flags & MODEL_BATCH_MIRROR)) {
                vertexStart = batches[b].vertexStart;
                for (t = batches[b].triangleStart; t < batches[b + 1].triangleStart; t++) {
                    for (i = 0; i < 3; i++) {
                        sumId = triangles[t].vi.v[i + 1] + vertexStart;
                        sumId = sumIds[sumId];
                        if (sumId >= 0) {
                            sums[sumId].x += faces[t].x;
                            sums[sumId].y += faces[t].y;
                            sums[sumId].z += faces[t].z;
                        }
                    }
                }
            }
        }
        for (i = 0; i < sumCount; i++) {
            length = sqrtf(sums[i].x * sums[i].x + sums[i].y * sums[i].y + sums[i].z * sums[i].z);
            if (length != 0.0f) {
                length /= 8192.0f;
                sums[i].x /= length;
                sums[i].y /= length;
                sums[i].z /= length;
            }
        }
        w = 0;
        for (i = 0; i < model->numberOfVertices; i++) {
            sumId = sumIds[i];
            if (sumId >= 0) {
                normals[w].x = sums[sumId].x;
                normals[w].y = sums[sumId].y;
                normals[w].z = sums[sumId].z;
                w++;
            }
        }
        model->normals = normals;
        memFree(sumIds);
        memFree(sums);
        memFree(faces);
    }
    return 0;
}

/* @implements 0x800619F4 us modelsLimitMotions
   WHAT IT DOES: says how many animations the models loaded from now on may have
   HOW: modelNew keeps to it
   WAITS: no
   entry: the number, 0: all; exit: gMotionLimit */
void modelsLimitMotions(s32 count) {
    gMotionLimit = count;
}

/* @implements 0x80061C0C us objectFixAnimation
   WHAT IT DOES: brings an object's model, animation and frame back to ones that exist
   HOW: frames are sixteenths; behind the last frame it starts anew and the model is worked out again
   WAITS: no
   entry: the object; exit: modelIndex, animationId, animFrame */
void objectFixAnimation(Object *obj) {
    s32 last;
    s32 frame;
    ModelInstance *instance;
    ObjectModel *model;

    if (obj->modelIndex < 0) {
        obj->modelIndex = 0;
    }
    last = obj->header->numberOfModelIds - 1;
    if (obj->modelIndex > last) {
        obj->modelIndex = last;
    }
    instance = obj->models[obj->modelIndex];
    model = instance->model;
    if (model->animations != NULL) {
        if (obj->animationId < 0) {
            obj->animationId = 0;
        }
        if (obj->animationId >= model->numberOfAnimations) {
            obj->animationId = model->numberOfAnimations - 1;
        }
        if (model->numberOfAnimations > 0) {
            last = model->animations[obj->animationId].frames - 2;
        } else {
            last = 0;
        }
        frame = obj->animFrame >> 4;
        if (frame < 0) {
            obj->animFrame = last;
            frame = obj->animFrame >> 4;
        }
        if (frame > last) {
            obj->animFrame = 0;
            instance->animationId = -1;
        }
    }
}
