/* objectlighting.c: the light on objects: where it comes from, the colours it gives a model's
 * vertices, and the shine of surfaces that mirror their surroundings.
 */
#include "game.h"
#include "level.h"

#define BATCH_MIRROR 0x8000             /* flags of a model's batch */
#define BATCH_MIRROR_VIEW 0x20000       /* by the camera, not by the light */
#define BATCH_NOT_LIT 255               /* TriangleBatch.frameFraction */

/* An object model's texture: 8 bytes */
typedef struct LitTexture {
    Texture *texture;           /* 0x00 */
    s32 ltt_4;                  /* 0x04 */
} LitTexture;

extern ObjectShading gLevelShading;        /* the level's light for all */
extern s16 gMirrorCoords[32][2];
extern Vec3s gMirrorNormals[2];         /* the light's direction, the vertex' normal */

void objShadeTurning(Object *obj, ObjectModel *model, s16 view, f32 brightness);
MtxF *cameraGetMatrix(void);
void mtxToFixed(MtxF in, s32 out[4][4]);
void mtxRotateVec(MtxF mtx, Vec3f *in, Vec3f *out);
void vecReflect(Vec3s *normal, Vec3s *out);
void mtxRotateShort(s32 mtx[4][4], Vec3s *normal);
void mtxFromTransform(MtxF mtx, Transform *trans);
void vecRotate(Vec3s *angle, Vec3f *vec);
void vecRotateInverse(Vec3s *angle, Vec3f *vec);
f32 sqrtf(f32 x);

void shadingSet(ObjectShading *shading, f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw);
void modelLight(Object *obj, ObjectModel *model, s16 view, Object *unused, f32 brightness, f32 unused2);
void modelMirror(ObjectModel *model, s16 roll, s16 pitch, s16 yaw);

/* @implements 0x8001D258 us shadingSetLevel
   WHAT IT DOES: sets the level's own light
   HOW: shadingSet for gLevelShading
   WAITS: no
   entry: the light everywhere, the light from one side, its direction; exit: gLevelShading */
void shadingSetLevel(f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw) {
    shadingSet(&gLevelShading, ambient, diffuse, roll, pitch, yaw);
}

/* @implements 0x8001D2A0 us shadingChange
   WHAT IT DOES: changes the light on one object by some amounts (unreached)
   HOW: keeps the first between 0 and 1 and the second between 0 and 2; a kind with a light of its own
   gets that one's colour, from the same side
   WAITS: no
   entry: the object, what to add to both lights and to the direction; exit: its shading */
void shadingChange(Object *obj, f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw) {
    if (obj->shading != NULL) {
        obj->shading->ambientLight += ambient;
        if (obj->shading->ambientLight < 0.0f) {
            obj->shading->ambientLight = 0.0f;
        } else if (obj->shading->ambientLight > 1.0f) {
            obj->shading->ambientLight = 1.0f;
        }
        obj->shading->directLight += diffuse;
        if (obj->shading->directLight < 0.0f) {
            obj->shading->directLight = 0.0f;
        }
        if (obj->shading->directLight >= 2.0f) {
            obj->shading->directLight = 1.99f;
        }
        shadingSet(obj->shading, obj->shading->ambientLight, obj->shading->directLight, obj->shading->directRoll + roll,
                   obj->shading->directPitch + pitch, obj->shading->directYaw + yaw);
        if (obj->header->neverLit != 0) {
            obj->shading->r = obj->header->ownLightR;
            obj->shading->g = obj->header->ownLightG;
            obj->shading->b = obj->header->ownLightB;
            obj->shading->a = obj->header->neverLit;
            obj->shading->lightX = -(obj->shading->directX >> 1);
            obj->shading->lightY = -(obj->shading->directY >> 1);
            obj->shading->lightZ = -(obj->shading->directZ >> 1);
        }
    }
}

/* @implements 0x8001D4B4 us shadingSet
   WHAT IT DOES: sets a light: how strong everywhere, how strong from one side, and that side
   HOW: turns a vector along z by the angles
   WAITS: no
   entry: the shading, both strengths, the angles; exit: the shading */
void shadingSet(ObjectShading *shading, f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw) {
    Vec3s angle;
    Vec3f vec;

    shading->ambient = 1.0f;
    shading->ambientLight = ambient;
    shading->directLight = diffuse;
    shading->directRoll = roll;
    shading->directPitch = pitch;
    shading->directYaw = yaw;
    angle.x = yaw;
    angle.y = pitch;
    angle.z = roll;
    vec.x = 0.0f;
    vec.y = 0.0f;
    vec.z = -16384.0f;
    vecRotate(&angle, &vec);
    shading->directX = -vec.x;
    shading->directY = -vec.y;
    shading->directZ = -vec.z;
    shading->primaryR = 0;
    shading->primaryG = 0;
    shading->primaryB = 0;
}

/* @implements 0x8001D5E0 us mirrorSetLight
   WHAT IT DOES: sets the direction that mirroring surfaces are reckoned from
   HOW: turned round and made 8192 long
   WAITS: no
   entry: the direction; exit: gMirrorNormals[0] */
void mirrorSetLight(f32 x, f32 y, f32 z) {
    f32 length;

    length = sqrtf(x * x + y * y + z * z);
    if (length != 0.0f) {
        length = -8192.0f / length;
        x *= length;
        y *= length;
        z *= length;
    }
    gMirrorNormals[0].x = x;
    gMirrorNormals[0].y = y;
    gMirrorNormals[0].z = z;
}

/* @implements 0x8001D6E4 us modelShade
   WHAT IT DOES: works out a model's colours and mirrored pictures before it is drawn
   HOW: looks through its batches for what is needed, then calls the functions for it
   WAITS: no
   entry: the model, the object, whether the light goes with the camera, how bright; exit: the
   object's vertices, the model's triangles */
void modelShade(ObjectModel *model, Object *obj, s32 view, f32 brightness) {
    s16 mirrors;
    s16 lit;
    s16 i;

    lit = 0;
    mirrors = 0;
    for (i = 0; i < model->numberOfBatches; i++) {
        if (((TriangleBatch *) model->batches)[i].frameFraction != BATCH_NOT_LIT) {
            lit = -1;
        }
        if (((TriangleBatch *) model->batches)[i].flags & BATCH_MIRROR) {
            mirrors = -1;
        }
    }
    if (lit) {
        if (obj->header->litFromSides) {
            modelLight(obj, model, view, obj, brightness, 1.0f);
        } else {
            objShadeTurning(obj, model, view, brightness);
        }
    }
    if (mirrors) {
        modelMirror(model, obj->trans.roll, obj->trans.pitch, obj->trans.yaw);
    }
}

/* @draft 0x8001D80C us modelLight
   WHAT IT DOES: gives an object's vertices the light of two lamps
   HOW: turns both directions into the model; the one's light goes to red, green and blue, the
   other's, with the light everywhere, to alpha
   WAITS: no
   entry: the object, its model, whether the light goes with the camera, how bright; exit: the
   object's vertices */
void modelLight(Object *obj, ObjectModel *model, s16 view, Object *unused, f32 brightness, f32 unused2) {
    s16 n;
    s16 j;
    s16 i;
    Vec3s angle;
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s32 shadeX;
    s32 shadeY;
    s32 shadeZ;
    s32 strength;
    s32 ambient;
    s32 diffuse;
    s32 colour;
    s32 alpha;
    Vec3f vec;
    Vertex *vertices;
    Vec3s *normals;
    s16 nx;
    s16 ny;
    s16 nz;

    if (obj->shading != NULL) {
        normals = (Vec3s *) model->normals;
        vertices = obj->vertices;
        n = 0;
        vec.x = -(obj->shading->lightX << 3);
        vec.y = -(obj->shading->lightY << 3);
        vec.z = -(obj->shading->lightZ << 3);
        angle.x = -obj->trans.yaw;
        angle.y = -obj->trans.pitch;
        angle.z = -obj->trans.roll;
        vecRotateInverse(&angle, &vec);
        if (obj->header->neverLit != 0 && view) {
            mtxRotateVec(*cameraGetMatrix(), &vec, &vec);
        }
        lightX = -vec.x;
        lightY = -vec.y;
        lightZ = -vec.z;
        strength = obj->shading->a;
        vec.x = obj->shading->directX << 2;
        vec.y = obj->shading->directY << 2;
        vec.z = obj->shading->directZ << 2;
        if (view) {
            mtxRotateVec(*cameraGetMatrix(), &vec, &vec);
        }
        vecRotateInverse(&angle, &vec);
        shadeX = vec.x;
        shadeY = vec.y;
        shadeZ = vec.z;
        ambient = obj->shading->ambientLight * obj->shading->ambient * 255.0f * brightness;
        diffuse = obj->shading->directLight * obj->shading->ambient * 255.0f * brightness;
        for (i = 0; i < model->numberOfBatches; i++) {
            if (((TriangleBatch *) model->batches)[i].frameFraction != BATCH_NOT_LIT) {
                for (j = ((TriangleBatch *) model->batches)[i].vertexStart;
                     j < ((TriangleBatch *) model->batches)[i + 1].vertexStart; j++) {
                    nx = normals[n].x;
                    ny = normals[n].y;
                    nz = normals[n].z;
                    colour = (nz * lightZ + nx * lightX + ny * lightY) >> 13;
                    if (colour > 0) {
                        colour = (colour * strength) >> 16;
                        if (colour > 255) {
                            colour = 255;
                        }
                    } else {
                        colour = 0;
                    }
                    alpha = (nz * shadeZ + nx * shadeX + ny * shadeY) >> 13;
                    if (alpha > 0) {
                        alpha = ((alpha * diffuse) >> 16) + ambient;
                        if (alpha > 255) {
                            alpha = 255;
                        }
                    } else {
                        alpha = ambient;
                    }
                    vertices[j].r = colour;
                    vertices[j].g = colour;
                    vertices[j].b = colour;
                    vertices[j].a = alpha;
                    n++;
                }
            } else if (((TriangleBatch *) model->batches)[i].flags & BATCH_MIRROR) {
                n += ((TriangleBatch *) model->batches)[i + 1].vertexStart
                     - ((TriangleBatch *) model->batches)[i].vertexStart;
            }
        }
    }
}

/* @draft 0x8001DD54 us modelMirror
   WHAT IT DOES: moves the picture on a model's mirroring surfaces as the model turns
   HOW: turns each vertex' normal, reckons the mirrored light from it unless the batch goes by the
   camera, and takes x and y of that as the place in the picture, for its size
   WAITS: no
   entry: the model, the object's angles; exit: the texture places of its triangles */
void modelMirror(ObjectModel *model, s16 roll, s16 pitch, s16 yaw) {
    s32 fixedMtx[4][4];
    MtxF mtx;
    Transform trans;
    Texture *texture;
    Triangle *triangles;
    Vec3s *normals;
    s32 byCamera;
    s16 shiftV;
    s16 maskV;
    s16 shiftU;
    s16 maskU;
    s16 u;
    s16 v;
    s16 i;
    s16 j;
    s16 k;
    s16 n;

    triangles = model->triangles;
    normals = (Vec3s *) model->normals;
    n = 0;
    trans.roll = roll;
    trans.pitch = pitch;
    trans.yaw = yaw;
    trans.x = 0.0f;
    trans.y = 0.0f;
    trans.z = 0.0f;
    trans.scale = 1.0f;
    mtxFromTransform(mtx, &trans);
    mtxToFixed(mtx, fixedMtx);
    for (i = 0; i < model->numberOfBatches; i++) {
        if (((TriangleBatch *) model->batches)[i].flags & BATCH_MIRROR) {
            byCamera = ((((TriangleBatch *) model->batches)[i].flags & BATCH_MIRROR_VIEW) | BATCH_MIRROR)
                       ^ BATCH_MIRROR;
            texture = ((LitTexture *) model->textures)[((TriangleBatch *) model->batches)[i].textureIndex].texture;
            k = 0;
            switch (texture->width) {
                default:
                    maskU = 511;
                    shiftU = 7;
                    break;
                case 128:
                    maskU = 4095;
                    shiftU = 4;
                    break;
                case 64:
                    maskU = 2047;
                    shiftU = 5;
                    break;
                case 32:
                    maskU = 1023;
                    shiftU = 6;
                    break;
            }
            switch (texture->height) {
                default:
                    maskV = 511;
                    shiftV = 7;
                    break;
                case 128:
                    maskV = 4095;
                    shiftV = 4;
                    break;
                case 64:
                    maskV = 2047;
                    shiftV = 5;
                    break;
                case 32:
                    maskV = 1023;
                    shiftV = 6;
                    break;
            }
            for (j = ((TriangleBatch *) model->batches)[i].vertexStart;
                 j < ((TriangleBatch *) model->batches)[i + 1].vertexStart; j++) {
                gMirrorNormals[1].x = normals[n].x;
                gMirrorNormals[1].y = normals[n].y;
                gMirrorNormals[1].z = normals[n].z;
                n++;
                mtxRotateShort(fixedMtx, &gMirrorNormals[1]);
                if (!byCamera) {
                    vecReflect(&gMirrorNormals[0], &gMirrorNormals[1]);
                }
                u = gMirrorNormals[1].x;
                v = gMirrorNormals[1].y;
                if (u > 0) {
                    u--;
                }
                if (v > 0) {
                    v--;
                }
                u = u * 4 + 0x8000;
                v = v * 4 + 0x8000;
                gMirrorCoords[k][0] = (u >> shiftU) & maskU;
                gMirrorCoords[k][1] = (v >> shiftV) & maskV;
                k++;
            }
            for (j = ((TriangleBatch *) model->batches)[i].triangleStart;
                 j < ((TriangleBatch *) model->batches)[i + 1].triangleStart; j++) {
                triangles[j].u0 = gMirrorCoords[triangles[j].vi.v[1]][0];
                triangles[j].v0 = gMirrorCoords[triangles[j].vi.v[1]][1];
                triangles[j].u1 = gMirrorCoords[triangles[j].vi.v[2]][0];
                triangles[j].v1 = gMirrorCoords[triangles[j].vi.v[2]][1];
                triangles[j].u2 = gMirrorCoords[triangles[j].vi.v[3]][0];
                triangles[j].v2 = gMirrorCoords[triangles[j].vi.v[3]][1];
            }
        } else if (((TriangleBatch *) model->batches)[i].frameFraction < BATCH_NOT_LIT) {
            n += ((TriangleBatch *) model->batches)[i + 1].vertexStart
                 - ((TriangleBatch *) model->batches)[i].vertexStart;
        }
    }
}
