/* objectbatches.c: the batches of triangles an object's model is made of: moving a texture over
 * them, and writing them into the display list. After it, the order of the list of objects: what
 * is drawn first stands in front.
 */
#include "objectparts.h"

#define ALL_MODELS 255

#define MODE_SEE_THROUGH 4
#define TEXTURE_BIT_3 8
#define TEXTURE_CUT 0x10                /* solid but for the holes in its picture */

#define HEAD_SLOT 2
#define MODEL_SLOT 1

extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern s16 gObjectListSplit;
extern Gfx *gObjectDL;

/* @implements 0x80014090 us objectScrollTexture
   WHAT IT DOES: moves one texture of an object's models by the steps in its header
   HOW: the triangles' first corner stays within the texture and the others keep their distance
   WAITS: no
   entry: the object, ticks; exit: the triangles of all its models or of the one in the header */
void objectScrollTexture(Object *obj, s32 ticks) {
    s16 stepU;
    s16 stepV;
    s16 width;
    s16 height;
    s32 textureIndex;
    s32 index;
    s32 last;
    s32 k;
    s32 i;
    s32 j;
    s16 u1;
    s16 v1;
    s16 u2;
    s16 v2;
    ModelInstance *instance;
    ObjectModel *model;
    Triangle *triangle;
    Texture *texture;

    stepU = obj->header->scrollStepU * ticks;
    stepV = obj->header->scrollStepV * ticks;
    index = obj->header->scrollModel;
    textureIndex = obj->header->scrollTexture;
    if (index == ALL_MODELS || index < obj->header->numberOfModelIds) {
        if (index == ALL_MODELS) {
            index = 0;
            last = obj->header->numberOfModelIds;
        } else {
            last = index + 1;
        }
        for (k = index; k < last; k++) {
            instance = obj->models[k];
            if (instance == NULL) {
                continue;
            }
            model = instance->model;
            if (textureIndex < model->numberOfTextures) {
                texture = model->textures[textureIndex].texture;
                width = texture->width << 5;
                height = texture->height << 5;
                for (i = 0; i < model->numberOfBatches; i++) {
                    if (textureIndex == model->batches[i].textureIndex) {
                        for (j = model->batches[i].triangleStart;
                             j < model->batches[i + 1].triangleStart; j++) {
                            triangle = &model->triangles[j];
                            u1 = triangle->u1 - triangle->u0;
                            v1 = triangle->v1 - triangle->v0;
                            u2 = triangle->u2 - triangle->u0;
                            v2 = triangle->v2 - triangle->v0;
                            triangle->u0 = (triangle->u0 + stepU) & (s16) (width - 1);
                            triangle->v0 = (triangle->v0 + stepV) & (s16) (height - 1);
                            triangle->u1 = triangle->u0 + u1;
                            triangle->v1 = triangle->v0 + v1;
                            triangle->u2 = triangle->u0 + u2;
                            triangle->v2 = triangle->v0 + v2;
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x800142B8 us objectModelsAge
   WHAT IT DOES: counts down for every model how long its vertices stay as they are
   HOW: ModelInstance.modelType: 0 has objectDrawModel work them out again
   WAITS: no
   entry: the objects; exit: the counts */
void objectModelsAge(void) {
    s32 i;
    s32 j;
    Object *obj;
    ModelInstance *instance;

    i = gFirstTickedObject;
    for (; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->header->modelType == MODEL_3D) {
            for (j = 0; j < obj->header->numberOfModelIds; j++) {
                instance = obj->models[j];
                if (instance != NULL && instance->modelType > 0) {
                    instance->modelType &= 3;
                    instance->modelType--;
                }
            }
        }
    }
}

/* @implements 0x800143A8 us objectDrawBatches
   WHAT IT DOES: writes the batches of an object's model into the display list
   HOW: up to the first one can see through, unless those are asked for. With the head turned, a
   batch's first vertices take the body's matrix and the rest the head's
   WAITS: no
   entry: the model, the object with the vertices, the first batch, 4 to draw all, whether the head
   is turned; exit: the batch it stopped at, -1 at the end */
s32 objectDrawBatches(ObjectModel *model, Object *obj, s32 first, s32 mode, s32 headTurned) {
    s32 i;
    s32 vertexCount;
    s32 bodyCount;
    s32 triangleCount;
    s32 textured;
    s32 frame;
    s32 flags;
    TriangleBatch *batch;
    Texture *texture;
    Triangle *triangles;
    Vertex *vertices;

    for (i = first; i < model->numberOfBatches; i++) {
        batch = &model->batches[i];     /* the one behind it says where it ends */
        if ((batch->flags & MODE_SEE_THROUGH) && !(mode & MODE_SEE_THROUGH)) {
            return i;
        }
        if (batch->flags & BATCH_HIDDEN) {
            continue;
        }
        vertexCount = batch[1].vertexStart - batch->vertexStart;
        if (headTurned) {
            bodyCount = batch->bodyVertexCount;
        } else {
            bodyCount = vertexCount;
        }
        triangleCount = batch[1].triangleStart - batch->triangleStart;
        triangles = &model->triangles[batch->triangleStart];
        vertices = &obj->vertices[batch->vertexStart];
        if (batch->textureIndex == BATCH_NO_TEXTURE) {
            frame = 0;
            texture = NULL;
            textured = FALSE;
        } else {
            frame = batch->frame << 14;
            texture = model->textures[batch->textureIndex].texture;
            textured = TRUE;
        }
        flags = batch->flags | TEXTURE_BIT_3;
        if ((mode & MODE_SEE_THROUGH) && !(batch->flags & (mode & ~MODE_SEE_THROUGH))) {
            flags |= MODE_SEE_THROUGH;
            if (batch->flags & MODEL_BATCH_COLOURED) {
                flags &= ~TEXTURE_CUT;  /* one of the DS cartridge's: all of it fades, not only what is solid */
            }
        }
        textureSetFrame(&gObjectDL, texture, flags, frame);
        if (batch->flags & (MODEL_BATCH_RESTORED | MODEL_BATCH_ORIGINAL)) {
            gxKarts(gObjectDL++, batch->flags & MODEL_BATCH_RESTORED ? GX_KARTS_RESTORED : GX_KARTS_ORIGINAL);
        }
        if (bodyCount == vertexCount) {
            gSPVertices(gObjectDL++, vertices, vertexCount);
        } else {
            if (bodyCount > 0) {
                gSPVertices(gObjectDL++, vertices, bodyCount);
                gSelectMatrix(gObjectDL++, HEAD_SLOT);
                gSPMoreVertices(gObjectDL++, vertices + bodyCount, vertexCount - bodyCount);
            } else {
                gSelectMatrix(gObjectDL++, HEAD_SLOT);
                gSPVertices(gObjectDL++, vertices, vertexCount);
            }
            gSelectMatrix(gObjectDL++, MODEL_SLOT);
        }
        gSPTriangles(gObjectDL++, triangles, triangleCount, textured);
        if (batch->flags & (MODEL_BATCH_RESTORED | MODEL_BATCH_ORIGINAL)) {
            gxKarts(gObjectDL++, GX_KARTS_ALL);
        }
    }
    return -1;
}

/* @implements 0x80014814 us objectListSplit
   WHAT IT DOES: brings the particles and the kinds with header flag 1 to the front of the list
   HOW: exchanges from both ends; the result stands until the list changes
   WAITS: no
   entry: where to put the number of objects; exit: the place of the first of the others */
s32 objectListSplit(s32 *count) {
    s32 low;
    s32 high;
    s32 first;
    s32 last;
    s32 found;
    Object *temp;

    *count = gObjectCount;
    if (gObjectListSplit != 0) {
        return gObjectListSplit;
    }
    low = gFirstTickedObject;
    high = gObjectCount - 1;
    first = low;
    last = high;
    while (low <= high) {
        found = FALSE;
        while (low <= last && !found) {
            if (!(gObjects[low]->trans.flags & OBJECT_IS_PARTICLE)) {
                if (gObjects[low]->header->flags & 1) {
                    low++;
                } else {
                    found = -1;
                }
            } else {
                low++;
            }
        }
        found = FALSE;
        while (high >= first && !found) {
            if (gObjects[high]->trans.flags & OBJECT_IS_PARTICLE) {
                found = -1;
            } else if (!(gObjects[high]->header->flags & 1)) {
                high--;
            } else {
                found = -1;
            }
        }
        if (low < high) {
            temp = gObjects[low];
            gObjects[low] = gObjects[high];
            gObjects[high] = temp;
            low++;
            high--;
        }
    }
    gObjectListSplit = low;
    return low;
}

/* @implements 0x800149C0 us objectMarkCut
   WHAT IT DOES: finds the objects a cut through the level goes through and marks them
   HOW: sorts the run by the side they are on, then those on the upper side by their other edge
   WAITS: no
   entry: the cut, a number not used, the run of the list, where to put the marked run, what is added
   to Object.cutMark; exit: the marks and the run (unreached) */
void objectMarkCut(BlockTreeNode *cut, s32 unused, s32 start, s32 end, s32 *first, s32 *last, s32 mark) {
    s32 i;
    s32 to;
    s32 from;
    f32 value;

    value = cut->value;
    to = objectSplitByPlane(start, end, value, cut->axis);
    from = objectSplitByPlane(start, to - 1, value, cut->axis + 8);
    for (i = from; i < to; i++) {
        SIGNED(gObjects[i]->cutMark) += mark;
    }
    *first = from;
    *last = to - 1;
}
