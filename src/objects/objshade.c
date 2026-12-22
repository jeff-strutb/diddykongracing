/* objshade.c: the hand-written functions of objshade.s in C: the light on an object's model, vertex by
 * vertex, from one direction. The model's normals lie in a list of their own; batches that are not
 * lit have none, except those with a reflection.
 */
#include "game.h"

#define BATCH_NOT_LIT 255
#define BATCH_REFLECTION 0x8000

/* Triangles of an object's model with one texture. The next batch's starts are this one's ends. */
typedef struct ModelBatch {
    u8 textureIndex;            /* 0x00 */
    s8 mbt_1;                   /* 0x01 */
    s16 vertexStart;            /* 0x02 */
    s16 triangleStart;          /* 0x04 */
    u8 light;                   /* 0x06  BATCH_NOT_LIT: keeps its colours */
    u8 mbt_7;                   /* 0x07 */
    u32 flags;                  /* 0x08 */
} ModelBatch;

MtxF *cameraGetMatrix(void);
void mtxRotateVec(MtxF m, Vec3f *in, Vec3f *out);
void mtxFromInverse(MtxF m, Transform *trans);

/* @draft 0x800245F0 us objShadeStill
   WHAT IT DOES: lights an object whose light's direction is known in its own directions already
   HOW: the ambient light times 160, and up to half as much again where a normal looks into the light
   WAITS: no
   entry: the model, the object, the brightness, 1 for full; exit: the colours of vertices, all grey */
void objShadeStill(ObjectModel *model, Object *obj, f32 brightness) {
    ObjectShading *shading;
    ModelBatch *batch;
    ModelBatch *end;
    Vec3s *normal;
    Vertex *vertex;
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s32 ambient;
    s32 count;
    s32 level;

    shading = obj->shading;
    if (shading == NULL) {
        return;
    }
    ambient = shading->ambient * brightness * 160.0f;
    lightX = shading->directX;
    lightY = shading->directY;
    lightZ = shading->directZ;
    batch = model->batches;
    end = batch + model->numberOfBatches;
    normal = model->normals;
    vertex = obj->vertices;
    do {
        count = batch[1].vertexStart - batch[0].vertexStart;
        if (batch->light == BATCH_NOT_LIT) {
            vertex += count;
            if (batch->flags & BATCH_REFLECTION) {
                normal += count;
            }
        } else {
            do {
                level = (normal->x * lightX + normal->y * lightY + normal->z * lightZ) >> 11;
                normal++;
                if (level <= 0) {
                    level = ambient;
                } else {
                    level = ((u32) (level * ambient) >> 16) + ambient;
                    if (level >= 256) {
                        level = 255;
                    }
                }
                level |= level << 8;
                vertex->r = level >> 8;
                vertex->g = level;
                vertex->b = level >> 8;
                vertex->a = 255;
                vertex++;
            } while (--count != 0);
        }
        batch++;
    } while (batch < end);
}

/* @draft 0x80024744 us objShadeTurning
   WHAT IT DOES: lights an object that turns
   HOW: turns the light's direction, by the camera too when asked, into the object's own directions,
   then as objShadeStill, with an ambient and a direct part of their own
   WAITS: no
   entry: the object, the model, 0 for a light fixed in the world and not to the camera, the
   brightness, 1 for full; exit: the colours of vertices, all grey */
void objShadeTurning(Object *obj, ObjectModel *model, s32 lightFollowsCamera, f32 brightness) {
    ObjectShading *shading;
    ModelBatch *batch;
    ModelBatch *end;
    Vec3s *normal;
    Vertex *vertex;
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s32 ambient;
    s32 direct;
    s32 count;
    s32 level;
    f32 full;
    MtxF turn;
    Transform back;
    Vec3f light;

    shading = obj->shading;
    if (shading == NULL) {
        return;
    }
    light.x = shading->directX << 2;
    light.y = shading->directY << 2;
    light.z = shading->directZ << 2;
    if (lightFollowsCamera != 0) {
        mtxRotateVec(*cameraGetMatrix(), &light, &light);
    }
    back.yaw = -obj->trans.yaw;
    back.pitch = -obj->trans.pitch;
    back.roll = -obj->trans.roll;
    back.scale = 1.0f;
    back.x = 0.0f;
    back.y = 0.0f;
    back.z = 0.0f;
    mtxFromInverse(turn, &back);
    mtxRotateVec(turn, &light, &light);

    shading = obj->shading;
    full = shading->ambient * brightness * 255.0f;
    ambient = shading->ambientLight * full;
    direct = shading->directLight * full;
    lightX = light.x;
    lightY = light.y;
    lightZ = light.z;
    batch = model->batches;
    end = batch + model->numberOfBatches;
    normal = model->normals;
    vertex = obj->vertices;
    do {
        count = batch[1].vertexStart - batch[0].vertexStart;
        if (batch->light == BATCH_NOT_LIT) {
            vertex += count;
            if (batch->flags & BATCH_REFLECTION) {
                normal += count;
            }
        } else {
            do {
                level = (normal->x * lightX + normal->y * lightY + normal->z * lightZ) >> 7;
                normal++;
                if (level <= 0) {
                    level = ambient;
                } else {
                    level = ((u32) (level * direct) >> 21) + ambient;
                    if (level >= 256) {
                        level = 255;
                    }
                }
                level |= level << 8;
                vertex->r = level >> 8;
                vertex->g = level;
                vertex->b = level >> 8;
                vertex->a = 255;
                vertex++;
            } while (--count != 0);
        }
        batch++;
    } while (batch < end);
}
