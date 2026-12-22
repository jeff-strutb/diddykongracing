/* shadows.c: the shadows of objects and the rings they make on water. An object's square is cut
 * against the triangles under it; the pieces become vertices and triangles in buffers that are
 * filled once a frame, and are drawn with the object.
 */
#include "level.h"

#define SHADOW_BUFFERS 4
#define NO_MESH -1
#define NO_INDEX -1
#define KIND_FEW 1                      /* uses the second pair of buffers */
#define KIND_NEAR 2                     /* only made near the camera */
#define BEHAVIOR_RACER 1
#define BEHAVIOR_5 5
#define FLAG_NO_DRAW 0x8000
#define FLAG_NO_SHADOW 0x4000
#define BATCH_NO_SHADOW 0x6900
#define SHADOW_FLAGS 10
#define SHADOW_FLAGS_CLEAR 14
#define BATCH_VERTICES 24
#define EDGE_POINTS 32
#define CLIP_POINTS 8
#define TRI_DRAW_BOTH 0x40

/* A run of a mesh with one texture; the next one's starts are its ends */
typedef struct ShadowBatch {
    Texture *texture;           /* 0x00 */
    s16 triangleStart;          /* 0x04 */
    s16 vertexStart;            /* 0x06 */
} ShadowBatch;

/* A corner of a piece while it is cut */
typedef struct ClipPoint {
    f32 x;                      /* 0x00 */
    f32 y;                      /* 0x04 */
    f32 z;                      /* 0x08 */
    s16 clip_C;                 /* 0x0C */
    s16 index;                  /* 0x0E  into gShadowEdgePoints, -1: a corner of the ground */
} ClipPoint;

/* A corner of the ground inside the square */
typedef struct ShadowPoint {
    f32 x;                      /* 0x00 */
    f32 y;                      /* 0x04 */
    f32 z;                      /* 0x08 */
    Plane *plane;               /* 0x0C */
} ShadowPoint;

/* Where a side of the square cuts an edge of the ground, and that edge */
typedef struct ShadowEdgePoint {
    f32 x;                      /* 0x00 */
    f32 y;                      /* 0x04 */
    f32 z;                      /* 0x08 */
    Plane *plane;               /* 0x0C */
    f32 fromX;                  /* 0x10 */
    f32 fromZ;                  /* 0x14 */
    f32 toX;                    /* 0x18 */
    f32 toZ;                    /* 0x1C */
} ShadowEdgePoint;

/* One piece of a shadow: 12 bytes */
typedef struct ShadowPiece {
    u8 count;                   /* 0x00 */
    u8 edgeMask;                /* 0x01  a bit for each corner that is in gShadowEdgePoints */
    u8 points[8];               /* 0x02 */
    s16 shade;                  /* 0x0A  the colour cycle of the ground below, 0: none */
} ShadowPiece;

typedef struct {
    f32 x, z;
} PointXZ;

/* A triangle of the waves as waveTrianglesIn gives it: 20 bytes */
typedef struct WaveTriangle {
    Vec3s corners[3];           /* 0x00 */
    s16 wtr_12;                 /* 0x12 */
} WaveTriangle;

extern Gfx *gTrackDL;
extern s32 gShadowsOff;                  /* not 0: draws no shadows */
extern s32 gTrackBuffer;
extern f32 gShadeByCycle[8];            /* how dark the ground of each colour cycle is */
extern s32 gShadowBuffer;
extern s32 gWaterEffectBuffer;
extern s32 gShadowPointCount;
extern ShadowPoint gShadowPoints[];
extern s32 gShadowEdgePointCounts[4];
extern ShadowEdgePoint gShadowEdgePoints[];
extern s32 gShadowPieceCount;
extern ShadowPiece gShadowPieces[];
extern WaveTriangle gShadowWaveTriangles[];
extern Plane gShadowWavePlanes[];
extern s32 gShadowWavePlaneCount;
extern Plane *gShadowPlane;
extern Texture *gShadowTexture;
extern Object *gShadowObject;
extern f32 gShadowLift;
extern s16 gShadowYMin;
extern s16 gShadowYMax;
extern s16 gShadowGroundY;
extern f32 gShadowOpacity;
extern f32 gShadowSize;
extern f32 gShadowHalfX;
extern f32 gShadowHalfZ;
extern f32 gShadowArea;
extern s32 gShadowShade;
extern s32 gShadowOneShade;
extern f32 gShadowFadeStart;
extern f32 gShadowFadeLength;
extern Triangle *gShadowTriangleBuffers[SHADOW_BUFFERS];
extern Triangle *gShadowTriangles;
extern Vertex *gShadowVertexBuffers[SHADOW_BUFFERS];
extern Vertex *gShadowVertices;
extern ShadowBatch *gShadowBatchBuffers[SHADOW_BUFFERS];
extern ShadowBatch *gShadowBatches;
extern s32 gShadowBatchCount;
extern s32 gShadowTriangleCount;
extern s32 gShadowVertexCount;
extern s32 gWaveBlockCount;

s32 cameraGetLayout(void);
f32 cameraDistance(f32 x, f32 y, f32 z);
Object **objectList(s32 *first, s32 *count);
void textureSet(Gfx **dList, Texture *texture, s32 flags);
Texture *textureFrame(Texture *texture, s32 frame);
s32 blockCellMask(BoundingBox *bounds, s32 x1, s32 z1, s32 x2, s32 z2);
s32 pointInTriangle(s32 x, s32 z, Vertex *v0, Vertex *v1, Vertex *v2);
u32 menuActiveCodes(void);
s32 blocksTouchingBox(s32 *cells, s16 x1, s16 y1, s16 z1, s16 x2, s16 y2, s16 z2);
s32 waveTrianglesIn(s32 cell, WaveTriangle *triangles, Plane *planes, f32 x1, f32 z1, f32 x2, f32 z2);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
f32 triangleArea(f32 x0, f32 z0, f32 x1, f32 z1, f32 x2, f32 z2);

void shadowShadeObject(Object *obj);
void shadowBuild(Object *obj, s32 isWater);
void shadowCutBlock(LevelBlock *block, s32 cellMask, s32 isWater);
void shadowCutWaves(s32 cell);
void shadowSetHeights(void);
void shadowBuildMesh(void);
f32 shadowLitPart(void);
s32 shadowBoxTouches(f32 xMin, f32 zMin, f32 xMax, f32 zMax, s32 count, ClipPoint *points);
s32 shadowClip(s32 count, ClipPoint *points, s32 sides, PointXZ *square);
void shadowFindGround(ClipPoint *points);

/* @implements 0x8002D384 us shadowDraw
   WHAT IT DOES: draws an object's shadow
   HOW: the mesh shadowBuild made this frame, fainter when the object or the mesh is; the last test
        compares the flags with 2, which they never are, so the colour is always set back
   WAITS: no
   entry: the object, its shadow; exit: gTrackDL moved on */
void shadowDraw(Object *obj, ShadowData *shadow) {
    s32 i;
    s32 alpha;
    s32 flags;
    s32 vertexStart;
    s32 triangleStart;
    s32 vertexCount;
    s32 triangleCount;
    Vertex *vertices;
    Triangle *triangles;

    if (obj->header->shadowGroup) {
        if (shadow->meshStart != NO_MESH && gShadowsOff == 0) {
            gShadowBuffer = gTrackBuffer;
            if (obj->header->shadowGroup == KIND_FEW) {
                gShadowBuffer += 2;
            }
            i = shadow->meshStart;
            gShadowBatches = gShadowBatchBuffers[gShadowBuffer];
            gShadowTriangles = gShadowTriangleBuffers[gShadowBuffer];
            gShadowVertices = gShadowVertexBuffers[gShadowBuffer];
            alpha = gShadowVertices[gShadowBatches[i].vertexStart].a;
            flags = SHADOW_FLAGS;
            if (alpha == 0 || obj->opacity == 0) {
                i = shadow->meshEnd;
            } else if (alpha != 255 || obj->opacity != 255) {
                flags = SHADOW_FLAGS_CLEAR;
                alpha = (obj->opacity * alpha) >> 8;
                gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, alpha);
            }
            while (i < shadow->meshEnd) {
                textureSet(&gTrackDL, gShadowBatches[i].texture, flags);
                triangleStart = gShadowBatches[i].triangleStart;
                vertexStart = gShadowBatches[i].vertexStart;
                triangleCount = gShadowBatches[i + 1].triangleStart - triangleStart;
                vertexCount = gShadowBatches[i + 1].vertexStart - vertexStart;
                triangles = &gShadowTriangles[triangleStart];
                vertices = &gShadowVertices[vertexStart];
                gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, 1);
                i++;
            }
            if (flags != 2) {
                gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
            }
        }
    }
}

/* @implements 0x8002D670 us waterEffectDraw
   WHAT IT DOES: draws the ring an object makes on water
   HOW: the mesh shadowBuild made this frame; the first kind is left out beyond 768 from the camera
   WAITS: no
   entry: the object, its water effect; exit: gTrackDL moved on */
void waterEffectDraw(Object *obj, ShadowData *effect) {
    s32 i;
    s32 vertexStart;
    s32 triangleStart;
    s32 vertexCount;
    s32 triangleCount;
    Vertex *vertices;
    Triangle *triangles;

    if (obj->header->waterEffectGroup) {
        if (effect->meshStart != NO_MESH && gShadowsOff == 0) {
            gWaterEffectBuffer = gTrackBuffer;
            i = effect->meshStart;
            if (obj->header->waterEffectGroup == KIND_FEW) {
                gWaterEffectBuffer += 2;
                if (cameraDistance(obj->trans.x, obj->trans.y, obj->trans.z) > 768.0f) {
                    i = effect->meshEnd;
                }
            }
            gShadowBatches = gShadowBatchBuffers[gWaterEffectBuffer];
            gShadowTriangles = gShadowTriangleBuffers[gWaterEffectBuffer];
            gShadowVertices = gShadowVertexBuffers[gWaterEffectBuffer];
            while (i < effect->meshEnd) {
                textureSet(&gTrackDL, gShadowBatches[i].texture, SHADOW_FLAGS);
                triangleStart = gShadowBatches[i].triangleStart;
                vertexStart = gShadowBatches[i].vertexStart;
                triangleCount = gShadowBatches[i + 1].triangleStart - triangleStart;
                vertexCount = gShadowBatches[i + 1].vertexStart - vertexStart;
                triangles = &gShadowTriangles[triangleStart];
                vertices = &gShadowVertices[vertexStart];
                gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, 1);
                i++;
            }
        }
    }
}

/* @implements 0x8002D8DC us shadowsUpdate
   WHAT IT DOES: makes the meshes of all shadows and water effects of one kind
   HOW: a shadow of the near kind fades out with the distance; with several players only racers and
        the objects of behaviour 5 have one, but at any distance
   WAITS: no
   entry: the kind of shadow, the kind of water effect, frames passed; exit: the buffers, and each
          object's first and last batch */
void shadowsUpdate(s32 kind, s32 waterKind, s32 updateRate) {
    s32 i;
    s32 count;
    s32 viewports;
    s32 made;
    f32 distance;
    s32 playerIndex;
    Object *obj;
    Object **objects;
    ObjectHeader *header;
    Texture *texture;
    ShadowData *shadow;
    ShadowData *effect;

    gShadowBuffer = gTrackBuffer;
    if (kind == KIND_FEW) {
        gShadowBuffer += 2;
    }
    gShadowTriangles = gShadowTriangleBuffers[gShadowBuffer];
    gShadowVertices = gShadowVertexBuffers[gShadowBuffer];
    gShadowBatches = gShadowBatchBuffers[gShadowBuffer];
    gShadowBatchCount = 0;
    gShadowTriangleCount = 0;
    gShadowVertexCount = 0;
    viewports = cameraGetLayout();
    objects = objectList(&i, &count);
    while (i < count) {
        obj = objects[i];
        header = obj->header;
        effect = obj->waterEffect;
        shadow = obj->shadow;
        i++;
        if (!(obj->trans.flags & FLAG_NO_DRAW)) {
            if (shadow != NULL && shadow->scale > 0.0f && kind == header->shadowGroup) {
                shadow->meshStart = NO_MESH;
            }
            if (obj->trans.flags & FLAG_NO_SHADOW) {
                shadow = NULL;
            }
            if ((shadow != NULL && header->shadowGroup == KIND_NEAR)
                || (effect != NULL && header->waterEffectGroup == KIND_NEAR)) {
                distance = cameraDistance(obj->trans.x, obj->trans.y, obj->trans.z);
            } else {
                distance = 0;
            }
            if (shadow != NULL && shadow->scale > 0.0f && kind == header->shadowGroup) {
                gShadowOpacity = 1.0f;
                shadow->meshStart = NO_MESH;
                made = FALSE;
                if (header->shadowGroup == KIND_NEAR && viewports > 0 && viewports < 4) {
                    if (obj->behaviorId == BEHAVIOR_RACER) {
                        playerIndex = obj->data.racer->playerIndex;
                        if (playerIndex != -1) {
                            shadowBuild(obj, FALSE);
                            made = TRUE;
                        }
                    } else if (obj->behaviorId == BEHAVIOR_5) {
                        shadowBuild(obj, FALSE);
                        made = TRUE;
                    }
                } else if (distance < header->shadowFadeEnd) {
                    if (distance > header->shadowFadeStart) {
                        gShadowOpacity = (header->shadowFadeEnd - distance) / (header->shadowFadeEnd - header->shadowFadeStart);
                    }
                    shadowBuild(obj, FALSE);
                    made = TRUE;
                }
                if (!made && obj->shading != NULL) {
                    shadowShadeObject(obj);
                }
            }
            if (effect != NULL && effect->scale > 0.0f && waterKind == header->waterEffectGroup) {
                effect->meshStart = NO_MESH;
                gShadowOpacity = 1.0f;
                texture = effect->texture;
                if (texture != NULL && updateRate && texture->frames != 0x100) {
                    effect->frame += effect->frameStep;
                    while (effect->frame > texture->frames) {
                        effect->frame -= texture->frames;
                    }
                }
                if (header->shadowGroup == KIND_NEAR && viewports > 0 && viewports < 4) {
                    if (obj->behaviorId == BEHAVIOR_RACER) {
                        playerIndex = obj->data.racer->playerIndex;
                        if (playerIndex != -1) {
                            shadowBuild(obj, TRUE);
                        }
                    } else if (obj->behaviorId == BEHAVIOR_5) {
                        shadowBuild(obj, TRUE);
                    }
                } else if (distance < header->shadowFadeEnd) {
                    if (distance > header->shadowFadeStart) {
                        gShadowOpacity = (header->shadowFadeEnd - distance) / (header->shadowFadeEnd - header->shadowFadeStart);
                    }
                    shadowBuild(obj, TRUE);
                }
            }
        }
    }
    gShadowBatches[gShadowBatchCount].triangleStart = gShadowTriangleCount;
    gShadowBatches[gShadowBatchCount].vertexStart = gShadowVertexCount;
}

/* @implements 0x8002DE30 us shadowShadeObject
   WHAT IT DOES: darkens an object that has no shadow this frame by the ground it is over
   HOW: finds the first triangle under it; its ambient light goes a fifth of the way to the
        light of that ground each time
   WAITS: no
   entry: the object; exit: its shading's ambient */
void shadowShadeObject(Object *obj) {
    s32 yMax;
    s32 yMin;
    s32 cell;                           /* the object's block, later a corner's number */
    s32 cellMask;
    s32 min;
    s32 max;
    s32 found;
    s32 i;
    s32 j;
    s32 cells;
    s32 shade;
    LevelBlock *block;
    Vertex *vertices;
    Triangle *triangle;

    yMax = (s32) obj->trans.y + obj->header->shadowHighest;
    yMin = (s32) obj->trans.y + obj->header->shadowLowest;
    found = FALSE;
    cell = obj->cell;
    if (cell != -1) {
        cellMask = blockCellMask(&gLevelModel->bounds[cell], obj->trans.x - 16.0f, obj->trans.z - 16.0f,
                                 obj->trans.x + 16.0f, obj->trans.z + 16.0f);
        block = &gLevelModel->blocks[cell];
        for (i = 0; i < block->batchCount && !found; i++) {
            if (!(block->batches[i].flags & BATCH_NO_SHADOW)) {
                shade = (block->batches[i].flags >> 19) & 7;
                vertices = &block->vertices[block->batches[i].vertexStart];
                for (j = block->batches[i].triangleStart; j < block->batches[i + 1].triangleStart && !found; j++) {
                    cells = block->cells[j] & cellMask;
                    if ((cells & 0xFF) && (cells & 0xFF00)) {
                        triangle = &block->triangles[j];
                        min = vertices[triangle->vi.v[1]].y;
                        max = min;
                        for (cell = 1; cell < 3; cell++) {
                            if (vertices[triangle->vi.v[cell + 1]].y < min) {
                                min = vertices[triangle->vi.v[cell + 1]].y;
                            } else if (vertices[triangle->vi.v[cell + 1]].y > max) {
                                max = vertices[triangle->vi.v[cell + 1]].y;
                            }
                        }
                        if (max >= yMin && min <= yMax) {
                            if (pointInTriangle(obj->trans.x, obj->trans.z, &vertices[triangle->vi.v[1]],
                                                &vertices[triangle->vi.v[2]],
                                                &vertices[triangle->vi.v[3]])) {
                                found = TRUE;
                                obj->shading->ambient += ((1.0f - gShadeByCycle[shade]) - obj->shading->ambient) * 0.2;
                            }
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x8002E234 us shadowBuild
   WHAT IT DOES: makes the mesh of one object's shadow or water effect
   HOW: collects the blocks its box touches, cuts their triangles (or the waves') to its square, then
        sets heights and writes the mesh; two cheats make racers' shadows larger or smaller
   WAITS: no
   entry: the object, whether it is the water effect; exit: its first and last batch, and for a
          shadow the object's ambient light */
void shadowBuild(Object *obj, s32 isWater) {
    s32 cellMask;
    s32 cells[33];
    s32 y;
    s32 count;
    f32 size;
    f32 distance;
    s32 i;

    y = obj->trans.y;
    size = 1.0f;
    if (obj->behaviorId == BEHAVIOR_RACER) {
        i = menuActiveCodes(); /* the cheats */
        if (i & 0x10) {
            size = 1.4f;
        } else if (i & 0x20) {
            size = 0.714f;
        }
    }
    gShadowObject = obj;
    gShadowLift = 2.0f;
    if (isWater) {
        gShadowWavePlaneCount = 0;
        obj->waterEffect->meshStart = gShadowBatchCount;
        gShadowTexture = textureFrame(obj->waterEffect->texture, obj->waterEffect->frame << 8);
        gShadowYMax = obj->header->waterEffectHighest + y;
        gShadowYMin = obj->header->waterEffectLowest + y;
        if (gWaveBlockCount == 0 || cameraGetLayout() <= 0) {
            gShadowLift = 0.0f;
        }
        gShadowSize = obj->waterEffect->scale * size;
        gShadowHalfX = gShadowSize * 10.0f;
        gShadowHalfZ = gShadowSize * 10.0f;
        gShadowFadeStart = -1.0f;
    } else {
        obj->shadow->meshStart = gShadowBatchCount;
        gShadowTexture = obj->shadow->texture;
        gShadowYMax = obj->header->shadowHighest + y;
        gShadowYMin = obj->header->shadowLowest + y;
        if (obj->behaviorId != BEHAVIOR_RACER) {
            distance = obj->cameraDistance;
            if (distance < 0.0) {
                distance = -distance;
            }
            distance -= 512.0;
            if (distance < 0.0) {
                distance = 0.0f;
            }
            if (distance > 1024.0) {
                distance = 1024.0f;
            }
            gShadowLift += distance * 0.005f;
        }
        gShadowSize = obj->shadow->scale * size;
        gShadowHalfX = gShadowSize * 10.0f;
        gShadowHalfZ = gShadowSize * 10.0f;
        gShadowArea = 4.0f * gShadowHalfX * gShadowHalfZ;
        gShadowFadeStart = obj->header->shadowLowest * 0.125f;
        if (gShadowFadeStart < 0.0f) {
            gShadowFadeStart = -gShadowFadeStart;
        }
        gShadowFadeLength = 7.0f * gShadowFadeStart;
        gShadowGroundY = -0x8000;
    }
    gShadowSize = 144.0f / gShadowSize;
    count = blocksTouchingBox(cells, gShadowObject->trans.x - gShadowHalfX, gShadowYMin,
                          gShadowObject->trans.z - gShadowHalfZ, gShadowObject->trans.x + gShadowHalfX,
                          gShadowYMax, gShadowObject->trans.z + gShadowHalfZ);
    gShadowPieceCount = 0;
    gShadowPointCount = 0;
    for (i = 0; i < 4; i++) {
        gShadowEdgePointCounts[i] = 0;
    }
    gShadowShade = -1;
    gShadowOneShade = -1;
    for (i = 0; i < count; i++) {
        if (cells[i] >= 0) {
            if (isWater && gLevelModel->blocks[cells[i]].hasWaves && gWaveBlockCount) {
                shadowCutWaves(cells[i]);
            } else {
                cellMask = blockCellMask(&gLevelModel->bounds[cells[i]], obj->trans.x - gShadowHalfX,
                                         obj->trans.z - gShadowHalfZ, obj->trans.x + gShadowHalfX,
                                         obj->trans.z + gShadowHalfZ);
                shadowCutBlock(&gLevelModel->blocks[cells[i]], cellMask, isWater);
            }
        }
    }
    if (gShadowPieceCount > 0) {
        if (obj->shading != NULL && !isWater) {
            obj->shading->ambient = shadowLitPart();
        }
        shadowSetHeights();
        shadowBuildMesh();
    }
    if (!isWater) {
        obj->shadow->meshEnd = gShadowBatchCount;
    } else {
        obj->waterEffect->meshEnd = gShadowBatchCount;
    }
}

/* @implements 0x8002E904 us shadowCutBlock
   WHAT IT DOES: cuts a block's triangles to the square of the shadow and keeps the pieces
   HOW: for water only the batches of water, else only solid ground; a corner already known is used
        again; notes whether all pieces lie on ground of one colour cycle
   WAITS: no
   entry: the block, which eighths of it the square touches, whether it is a water effect;
          exit: gShadowPieces, gShadowPoints, gShadowEdgePoints */
void shadowCutBlock(LevelBlock *block, s32 cellMask, s32 isWater) {
    ClipPoint corners[CLIP_POINTS];
    PointXZ square[4];
    s32 i;
    s32 j;
    s32 end;
    s32 cells;
    s32 k;
    s32 m;
    s32 min;
    s32 max;
    s32 count;
    s32 shade;
    s32 known;
    s32 plane;
    Vertex *vertices;
    Triangle *triangle;

    square[0].x = gShadowObject->trans.x + gShadowHalfX;
    square[0].z = gShadowObject->trans.z + gShadowHalfZ;
    square[1].x = gShadowObject->trans.x - gShadowHalfX;
    square[1].z = gShadowObject->trans.z + gShadowHalfZ;
    square[2].x = gShadowObject->trans.x - gShadowHalfX;
    square[2].z = gShadowObject->trans.z - gShadowHalfZ;
    square[3].x = gShadowObject->trans.x + gShadowHalfX;
    square[3].z = gShadowObject->trans.z - gShadowHalfZ;
    for (i = 0; i < block->batchCount; i++) {
        if ((isWater && (block->batches[i].flags & BATCH_WATER))
            || (!isWater && !(block->batches[i].flags & BATCH_NO_SHADOW))) {
            vertices = &block->vertices[block->batches[i].vertexStart];
            j = block->batches[i].triangleStart;
            end = block->batches[i + 1].triangleStart;
            shade = (block->batches[i].flags >> 19) & 7;
            for (; j < end; j++) {
                cells = block->cells[j] & cellMask;
                if ((cells & 0xFF) && (cells & 0xFF00)) {
                    triangle = &block->triangles[j];
                    min = vertices[triangle->vi.v[1]].y;
                    max = min;
                    for (m = 1; m < 3; m++) {
                        if (vertices[triangle->vi.v[m + 1]].y < min) {
                            min = vertices[triangle->vi.v[m + 1]].y;
                        } else if (vertices[triangle->vi.v[m + 1]].y > max) {
                            max = vertices[triangle->vi.v[m + 1]].y;
                        }
                    }
                    if (gShadowYMax >= min && max >= gShadowYMin) {
                        for (m = 0; m != 3; m++) {
                            corners[m].x = vertices[triangle->vi.v[m + 1]].x;
                            corners[m].z = vertices[triangle->vi.v[m + 1]].z;
                            corners[m].index = NO_INDEX;
                        }
                        if (shadowBoxTouches(square[2].x, square[2].z, square[0].x, square[0].z, 3, corners)) {
                            plane = block->facets[j].plane;
                            plane <<= 2;            /* from here on: the number of its first float */
                            gShadowPlane = (Plane *) &((f32 *) block->planes)[plane];
                            if (((f32 *) block->planes)[plane + 1] != 0.0f) {
                                if (gShadowFadeStart > 0) {
                                    shadowFindGround(corners);
                                }
                                count = shadowClip(3, corners, 4, square);
                                if (count >= 3) {
                                    gShadowPieces[gShadowPieceCount].edgeMask = 0;
                                    for (k = 0; k < count; k++) {
                                        if (corners[k].index < 0) {
                                            known = NO_INDEX;
                                            m = 0;
                                            for (; m < gShadowPointCount && known == NO_INDEX; m++) {
                                                if (gShadowPoints[m].x == corners[k].x
                                                    && gShadowPoints[m].z == corners[k].z) {
                                                    known = m;
                                                }
                                            }
                                            if (known == NO_INDEX) {
                                                gShadowPoints[gShadowPointCount].x = corners[k].x;
                                                gShadowPoints[gShadowPointCount].plane = gShadowPlane;
                                                gShadowPoints[gShadowPointCount].z = corners[k].z;
                                                gShadowPieces[gShadowPieceCount].points[k] = gShadowPointCount++;
                                            } else {
                                                gShadowPieces[gShadowPieceCount].points[k] = known;
                                            }
                                        } else {
                                            gShadowPieces[gShadowPieceCount].points[k] = corners[k].index;
                                            gShadowPieces[gShadowPieceCount].edgeMask |= 1 << k;
                                        }
                                    }
                                    gShadowPieces[gShadowPieceCount].count = count;
                                    gShadowPieces[gShadowPieceCount].shade = shade;
                                    gShadowPieceCount++;
                                    if (gShadowShade >= 0 && shade != gShadowShade) {
                                        gShadowOneShade = 0;
                                    }
                                    gShadowShade = shade;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x8002EEEC us shadowCutWaves
   WHAT IT DOES: cuts the moving water of a block to the square of a water effect
   HOW: as shadowCutBlock does with the ground, on triangles and planes made for this frame's waves
   WAITS: no
   entry: the block's number; exit: gShadowPieces, gShadowPoints, gShadowEdgePoints */
void shadowCutWaves(s32 cell) {
    ClipPoint corners[CLIP_POINTS];
    PointXZ square[4];
    s32 i;
    s32 k;
    s32 m;
    s32 min;
    s32 max;
    s32 count;
    s32 known;
    s32 found;

    square[0].x = gShadowObject->trans.x + gShadowHalfX;
    square[0].z = gShadowObject->trans.z + gShadowHalfZ;
    square[1].x = gShadowObject->trans.x - gShadowHalfX;
    square[1].z = gShadowObject->trans.z + gShadowHalfZ;
    square[2].x = gShadowObject->trans.x - gShadowHalfX;
    square[2].z = gShadowObject->trans.z - gShadowHalfZ;
    square[3].x = gShadowObject->trans.x + gShadowHalfX;
    square[3].z = gShadowObject->trans.z - gShadowHalfZ;
    found = waveTrianglesIn(cell, gShadowWaveTriangles, &gShadowWavePlanes[gShadowWavePlaneCount], square[2].x,
                          square[2].z, square[0].x, square[0].z);
    for (i = 0; i < found; i++) {
        min = gShadowWaveTriangles[i].corners[0].y;
        max = gShadowWaveTriangles[i].corners[0].y;
        if (gShadowWaveTriangles[i].corners[1].y < min) {
            min = gShadowWaveTriangles[i].corners[1].y;
        } else if (gShadowWaveTriangles[i].corners[1].y > max) {
            max = gShadowWaveTriangles[i].corners[1].y;
        }
        if (gShadowWaveTriangles[i].corners[2].y < min) {
            min = gShadowWaveTriangles[i].corners[2].y;
        } else if (gShadowWaveTriangles[i].corners[2].y > max) {
            max = gShadowWaveTriangles[i].corners[2].y;
        }
        if (gShadowYMax >= min && max >= gShadowYMin) {
            corners[0].x = gShadowWaveTriangles[i].corners[0].x;
            corners[0].z = gShadowWaveTriangles[i].corners[0].z;
            corners[1].x = gShadowWaveTriangles[i].corners[1].x;
            corners[1].z = gShadowWaveTriangles[i].corners[1].z;
            corners[2].x = gShadowWaveTriangles[i].corners[2].x;
            corners[2].z = gShadowWaveTriangles[i].corners[2].z;
            for (m = 0; m != 3; m++) {
                corners[m].index = NO_INDEX;
            }
            gShadowPlane = &gShadowWavePlanes[gShadowWavePlaneCount + i];
            count = shadowClip(3, corners, 4, square);
            if (count >= 3) {
                gShadowPieces[gShadowPieceCount].edgeMask = 0;
                for (k = 0; k < count; k++) {
                    if (corners[k].index < 0) {
                        known = NO_INDEX;
                        m = 0;
                        for (; m < gShadowPointCount && known == NO_INDEX; m++) {
                            if (gShadowPoints[m].x == corners[k].x && gShadowPoints[m].z == corners[k].z) {
                                known = m;
                            }
                        }
                        if (known == NO_INDEX) {
                            gShadowPoints[gShadowPointCount].x = corners[k].x;
                            gShadowPoints[gShadowPointCount].plane = gShadowPlane;
                            gShadowPoints[gShadowPointCount].z = corners[k].z;
                            gShadowPieces[gShadowPieceCount].points[k] = gShadowPointCount++;
                        } else {
                            gShadowPieces[gShadowPieceCount].points[k] = known;
                        }
                    } else {
                        gShadowPieces[gShadowPieceCount].points[k] = corners[k].index;
                        gShadowPieces[gShadowPieceCount].edgeMask |= 1 << k;
                    }
                }
                gShadowPieces[gShadowPieceCount++].count = count;
            }
        }
    }
    gShadowWavePlaneCount += found;
}

/* @implements 0x8002F2AC us shadowSetHeights
   WHAT IT DOES: works out the height of every corner of the pieces
   HOW: from the plane of the triangle each was made with
   WAITS: no
   entry: gShadowPoints, gShadowEdgePoints; exit: their y */
void shadowSetHeights(void) {
    s32 i;
    s32 j;
    s32 index;
    Plane *plane;

    for (i = 0; i < gShadowPointCount; i++) {
        plane = gShadowPoints[i].plane;
        gShadowPoints[i].y = -(gShadowPoints[i].z * plane->c + gShadowPoints[i].x * plane->a + plane->d) / plane->b;
    }
    for (i = 0; i < 4; i++) {
        for (j = 0, index = i * EDGE_POINTS; j < gShadowEdgePointCounts[i]; j++) {
            plane = gShadowEdgePoints[index].plane;
            gShadowEdgePoints[index].y = -(gShadowEdgePoints[index].z * plane->c + gShadowEdgePoints[index].x * plane->a
                                           + plane->d) / plane->b;
            index++;
        }
    }
}

/* @implements 0x8002F440 us shadowBuildMesh
   WHAT IT DOES: writes the pieces as vertices and triangles into this frame's buffers
   HOW: the texture is turned with the object; a shadow grows and fades with the height above the
        ground; a new batch starts at 24 vertices; each piece is a fan from its first corner
   WAITS: no
   entry: the pieces; exit: the buffers and their counts */
void shadowBuildMesh(void) {
    s32 i;
    s32 j;
    s32 first;
    s32 mask;
    s16 u[8];
    s16 v[8];
    f32 cosine;
    f32 half;
    f32 sine;
    f32 scale;
    f32 height;
    f32 x;
    f32 z;
    s32 alpha;
    Vertex *vertex;
    Triangle *triangle;

    alpha = 255;
    sine = mathSinf(gShadowObject->trans.yaw);
    cosine = mathCosf(gShadowObject->trans.yaw);
    half = gShadowTexture->width << 4;
    scale = (gShadowTexture->width << 4) / gShadowHalfX;
    scale *= 1.4142f;
    if (gShadowFadeStart > 0.0f) {
        height = gShadowObject->trans.y - gShadowGroundY;
        if (gShadowFadeStart < height) {
            alpha = 255;
            alpha -= (s32) (255 * (height - gShadowFadeStart) / gShadowFadeLength);
            if (alpha < 0) {
                alpha = 0;
            }
        }
        if (height > 0.0f) {
            scale *= 1.0f + 0.005f * height;
        }
    }
    alpha = alpha * gShadowOpacity;
    first = 25;
    for (i = 0; i < gShadowPieceCount; i++) {
        if (gShadowPieces[i].count + first >= BATCH_VERTICES) {
            gShadowBatches[gShadowBatchCount].texture = gShadowTexture;
            gShadowBatches[gShadowBatchCount].triangleStart = gShadowTriangleCount;
            gShadowBatches[gShadowBatchCount].vertexStart = gShadowVertexCount;
            gShadowBatchCount++;
            first = 0;
        }
        mask = gShadowPieces[i].edgeMask;
        for (j = 0; j < gShadowPieces[i].count; j++) {
            vertex = &gShadowVertices[gShadowVertexCount++];
            if (mask & 1) {
                vertex->x = gShadowEdgePoints[gShadowPieces[i].points[j]].x;
                x = gShadowEdgePoints[gShadowPieces[i].points[j]].x - gShadowObject->trans.x;
                vertex->y = gShadowEdgePoints[gShadowPieces[i].points[j]].y + gShadowLift;
                vertex->z = gShadowEdgePoints[gShadowPieces[i].points[j]].z;
                z = gShadowEdgePoints[gShadowPieces[i].points[j]].z - gShadowObject->trans.z;
            } else {
                vertex->x = gShadowPoints[gShadowPieces[i].points[j]].x;
                x = gShadowPoints[gShadowPieces[i].points[j]].x - gShadowObject->trans.x;
                vertex->y = gShadowPoints[gShadowPieces[i].points[j]].y + gShadowLift;
                vertex->z = gShadowPoints[gShadowPieces[i].points[j]].z;
                z = gShadowPoints[gShadowPieces[i].points[j]].z - gShadowObject->trans.z;
            }
            mask >>= 1;
            vertex->r = 255;
            vertex->g = 255;
            vertex->b = 255;
            vertex->a = alpha;
            u[j] = (x * cosine - z * sine) * scale + half;
            v[j] = (z * cosine + x * sine) * scale + half;
        }
        for (j = 1; j < gShadowPieces[i].count - 1; j++) {
            triangle = &gShadowTriangles[gShadowTriangleCount++];
            triangle->vi.s.flags = TRI_DRAW_BOTH;
            triangle->vi.s.vi0 = first + j;
            triangle->vi.s.vi1 = first + j + 1;
            triangle->vi.s.vi2 = first;
            triangle->u0 = u[j];
            triangle->v0 = v[j];
            triangle->u1 = u[j + 1];
            triangle->v1 = v[j + 1];
            triangle->u2 = u[0];
            triangle->v2 = v[0];
        }
        first += gShadowPieces[i].count;
    }
}

/* @implements 0x8002FA64 us shadowLitPart
   WHAT IT DOES: says how much light the ground under a shadow has, 1 being all of it
   HOW: the area of the pieces, each by the darkness of its colour cycle, against the whole square
   WAITS: no
   entry: the pieces; exit: 0.01 to 1 */
f32 shadowLitPart(void) {
    f32 dark;
    s32 i;
    s32 k;
    s32 mask;
    f32 x0;
    f32 z0;
    f32 x1;
    f32 z1;
    f32 x2;
    f32 z2;

    dark = 0.0f;
    if (gShadowPieceCount > 0) {
        if (gShadowOneShade) {
            if (gShadowShade > 0) {
                dark = gShadeByCycle[gShadowShade] * gShadowArea;
            }
        } else {
            for (i = 0; i < gShadowPieceCount; i++) {
                if (gShadowPieces[i].shade > 0) {
                    mask = gShadowPieces[i].edgeMask;
                    if (mask & 1) {
                        x0 = gShadowEdgePoints[gShadowPieces[i].points[0]].x;
                        z0 = gShadowEdgePoints[gShadowPieces[i].points[0]].z;
                    } else {
                        x0 = gShadowPoints[gShadowPieces[i].points[0]].x;
                        z0 = gShadowPoints[gShadowPieces[i].points[0]].z;
                    }
                    mask >>= 1;
                    if (mask & 1) {
                        x1 = gShadowEdgePoints[gShadowPieces[i].points[1]].x;
                        z1 = gShadowEdgePoints[gShadowPieces[i].points[1]].z;
                    } else {
                        x1 = gShadowPoints[gShadowPieces[i].points[1]].x;
                        z1 = gShadowPoints[gShadowPieces[i].points[1]].z;
                    }
                    mask >>= 1;
                    for (k = 2; k < gShadowPieces[i].count; k++) {
                        if (mask & 1) {
                            x2 = gShadowEdgePoints[gShadowPieces[i].points[k]].x;
                            z2 = gShadowEdgePoints[gShadowPieces[i].points[k]].z;
                        } else {
                            x2 = gShadowPoints[gShadowPieces[i].points[k]].x;
                            z2 = gShadowPoints[gShadowPieces[i].points[k]].z;
                        }
                        mask >>= 1;
                        dark += triangleArea(x0, z0, x1, z1, x2, z2) * gShadeByCycle[gShadowPieces[i].shade];
                        x1 = x2;
                        z1 = z2;
                    }
                }
            }
        }
        if (dark > gShadowArea) {
            dark = gShadowArea * 0.99f;
        }
    }
    return (gShadowArea - dark) / gShadowArea;
}

/* @implements 0x8002FD74 us shadowBoxTouches
   WHAT IT DOES: tests whether the box around some points touches a rectangle, seen from above
   HOW: finds the least and most x and z of the points
   WAITS: no
   entry: the rectangle, how many points, the points; exit: -1: it does, 0: not */
s32 shadowBoxTouches(f32 xMin, f32 zMin, f32 xMax, f32 zMax, s32 count, ClipPoint *points) {
    s32 i;
    f32 leastX;
    f32 mostX;
    f32 mostZ;
    f32 leastZ;

    if (count > 0) {
        leastX = points[0].x;
        mostX = points[0].x;
        leastZ = points[0].z;
        mostZ = points[0].z;
        for (i = 1; i < count; i++) {
            if (points[i].x < leastX) {
                leastX = points[i].x;
            } else if (mostX < points[i].x) {
                mostX = points[i].x;
            }
            if (points[i].z < leastZ) {
                leastZ = points[i].z;
            } else if (mostZ < points[i].z) {
                mostZ = points[i].z;
            }
        }
        if (xMin <= mostX && zMin <= mostZ && leastX <= xMax && leastZ <= zMax) {
            return -1;
        }
    }
    return 0;
}

/* @implements 0x8002FF6C us shadowClip
   WHAT IT DOES: cuts a piece of ground to the sides of a square
   HOW: one side after another, from one buffer into the other; where a side cuts an edge the place
        is kept in gShadowEdgePoints under that side, and found again for the next triangle. A side
        keeps 32 places at most: after that the last one is written over
   WAITS: no
   entry: how many corners, the corners, how many sides, the square; exit: the corners that are left
          in the same array and their number, 0 when fewer than 3 */
s32 shadowClip(s32 count, ClipPoint *points, s32 sides, PointXZ *square) {
    ClipPoint buffer[CLIP_POINTS];
    ClipPoint *from;
    ClipPoint *to;
    ClipPoint *swap;
    s32 i;
    s32 j;
    s32 next;
    s32 made;
    s32 known;
    s32 left;
    s32 index;
    f32 a;
    f32 b;
    f32 c;
    f32 side1;
    f32 side2;
    f32 part;
    s32 number;
    s32 unused;

    from = points;
    to = buffer;
    number = count;
    i = 0;
    while (i < sides && number >= 3) {
        next = i + 1;
        if (next >= sides) {
            next = 0;
        }
        a = square[next].z - square[i].z;
        b = -(square[next].x - square[i].x);
        if (square[i].x < square[next].x) {
            c = -(a * square[i].x + b * square[i].z);
        } else {
            c = -(a * square[next].x + b * square[next].z);
        }
        for (j = 0, made = 0; j < number; j++) {
            next = j + 1;
            if (next >= number) {
                next = 0;
            }
            side1 = a * from[j].x + b * from[j].z + c;
            side2 = a * from[next].x + b * from[next].z + c;
            if ((side1 >= 0.0f && side2 < 0.0f) || (side1 < 0.0f && side2 >= 0.0f)) {
                left = gShadowEdgePointCounts[i];
                known = NO_INDEX;
                index = i * EDGE_POINTS;
                while (left > 0 && known < 0) {
                    left--;
                    if (gShadowEdgePoints[index].fromX == from[j].x && gShadowEdgePoints[index].fromZ == from[j].z
                        && gShadowEdgePoints[index].toX == from[next].x && gShadowEdgePoints[index].toZ == from[next].z) {
                        known = index;
                    } else if (gShadowEdgePoints[index].fromX == from[next].x && gShadowEdgePoints[index].fromZ == from[next].z
                               && gShadowEdgePoints[index].toX == from[j].x && gShadowEdgePoints[index].toZ == from[j].z) {
                        known = index;
                    }
                    index++;
                }
                if (known >= 0) {
                    to[made].index = known;
                    to[made].x = gShadowEdgePoints[known].x;
                    to[made].z = gShadowEdgePoints[known].z;
                    made++;
                } else {
                    part = side1 / (side1 - side2);
                    to[made].x = from[j].x + (from[next].x - from[j].x) * part;
                    to[made].z = from[j].z + (from[next].z - from[j].z) * part;
                    if (gShadowEdgePointCounts[i] >= EDGE_POINTS) {
                        gShadowEdgePointCounts[i] = EDGE_POINTS - 1;
                    }
                    index = gShadowEdgePointCounts[i] + i * EDGE_POINTS;
                    gShadowEdgePoints[index].fromX = from[j].x;
                    gShadowEdgePoints[index].fromZ = from[j].z;
                    gShadowEdgePoints[index].toX = from[next].x;
                    gShadowEdgePoints[index].toZ = from[next].z;
                    gShadowEdgePoints[index].x = to[made].x;
                    gShadowEdgePoints[index].z = to[made].z;
                    gShadowEdgePoints[index].plane = gShadowPlane;
                    gShadowEdgePointCounts[i]++;
                    to[made].index = index;
                    made++;
                }
            }
            if (side2 <= 0.0f) {
                to[made].index = from[next].index;
                to[made].x = from[next].x;
                to[made].z = from[next].z;
                made++;
            }
        }
        swap = from;
        from = to;
        number = made;
        i++;
        to = swap;
    }
    if (number >= 3) {
        if (from != points) {
            for (j = 0; j < number; j++) {
                points[j].x = from[j].x;
                points[j].z = from[j].z;
                points[j].index = from[j].index;
            }
        }
    } else {
        number = 0;
    }
    return number;
}

/* @implements 0x800304C8 us shadowFindGround
   WHAT IT DOES: when the object is over a triangle, keeps the highest ground found under it
   HOW: the object is inside when it lies on the same side of all three edges
   WAITS: no
   entry: the triangle's corners, gShadowPlane; exit: gShadowGroundY */
void shadowFindGround(ClipPoint *points) {
    f32 x;
    f32 z;
    f32 side0;
    f32 side1;
    f32 side2;
    s32 inside0;
    s32 inside1;
    s32 inside2;
    f32 y;

    inside0 = 0;
    inside1 = 0;
    inside2 = 0;
    x = gShadowObject->trans.x;
    z = gShadowObject->trans.z;
    side0 = (x - points[0].x) * (points[1].z - points[0].z) - (points[1].x - points[0].x) * (z - points[0].z);
    if (side0 >= 0.0f) {
        inside0 = 1;
    }
    side1 = (x - points[1].x) * (points[2].z - points[1].z) - (points[2].x - points[1].x) * (z - points[1].z);
    if (side1 >= 0.0f) {
        inside1 = 1;
    }
    if (inside0 == inside1) {
        side2 = (x - points[2].x) * (points[0].z - points[2].z) - (points[0].x - points[2].x) * (z - points[2].z);
        if (side2 >= 0.0f) {
            inside2 = 1;
        }
        if (inside1 == inside2) {
            y = -(gShadowPlane->a * x + gShadowPlane->c * z + gShadowPlane->d) / gShadowPlane->b;
            if (gShadowGroundY < y) {
                gShadowGroundY = y;
            }
        }
    }
}
