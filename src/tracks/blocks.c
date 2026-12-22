/* blocks.c: draws the level's blocks and the objects in one viewport, in the right order, and tells
 * which block a place is in and which blocks the camera sees.
 */
#include "level.h"
#include "gamestate.h"

#define VIEW_PLANES 3
#define MAX_BLOCKS 128
#define CAMERA_FINISH 7
#define OBJECT_HIDDEN 0x80
#define OBJECT_LATE 0x100
#define OBJECT_HIDDEN_FROM 0x200        /* shifted up by the odd or even viewport */
#define OBJECT_NO_MODEL 0x8000
#define KIND_RACER 1

extern f32 gViewPlanePoints[VIEW_PLANES][9];
extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Vertex *gTrackVtx;
extern Camera *gTrackCamera;
extern s32 gBlockIsNear;
extern s32 gVisibleOffset;
extern s8 gTrackDrawsBlocks;
extern f32 gHitNormalX;
extern f32 gHitNormalY;
extern f32 gHitNormalZ;
extern s32 gHitSteep;
extern s32 gHitMode;
extern s32 gTrackBatchFlags;
extern Plane gViewPlanes[VIEW_PLANES];
extern f32 gTrackCameraX;
extern f32 gTrackCameraY;
extern f32 gTrackCameraZ;
extern s32 *gHitList;
extern s8 *gHitSurfaces;
extern s32 gHitCount;
extern s32 gViewportLayout;
extern f32 gBlockDistance;
extern s32 gWaveBlockCount;
extern s32 gViewDirection[3];
extern void *gVoidMemory;

Camera *cameraGet(void);
s32 cameraGetActive(void);
void viewDirectionUpdate(void);
void mirrorSetLight(f32 x, f32 y, f32 z);
void wavesClearView(void);
Object **racersGet(s32 *count);
s32 cameraInCutscene(void);
void wavesFindView(s32 x, s32 y, s32 z, s32 viewport, s32 updateRate);
LevelHeader *levelGetHeader(void);
void laterListsReset(void);
GameState *gameStateGet(void);
s32 objectListSplit(s32 *last);
void drawReset(Gfx **dList);
void objectSortByDepth(s32 first, s32 last);
Object *objectAt(s32 index);
void objectDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Object *obj);
void shadowDraw(Object *obj, ShadowData *shadow);
void waterEffectDraw(Object *obj, ShadowData *waterEffect);
void wavesDraw(Gfx **dList, Mtx **mtx, s32 viewport);
void textureSet(Gfx **dList, Texture *texture, s32 flags);
void laterListsDraw(Gfx **dList);
void racerDrawShield(Gfx **dList, Mtx **mtx, Vertex **vtx, Object *obj);
void racerDrawMagnet(Gfx **dList, Mtx **mtx, Vertex **vtx, Object *obj);
s32 wavesAddBlock(LevelBlock *block);
void textureSetTwoLayers(Gfx **dList, Texture *texture, s32 flags, s32 frame);
void textureSetFrame(Gfx **dList, Texture *texture, s32 flags, s32 frame);
MtxF *cameraGetMatrix(void);
void guMtxXFMF(MtxF *mf, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
f32 sqrtf(f32 value);
f32 cameraDistance(f32 x, f32 y, f32 z);

s32 trackCameraBehindWall(void);
void voidDraw(u8 *blockIds, s32 count, s32 viewport);
void trackDrawWorld(void);
void blockDraw(s32 blockId, s32 second);
void blocksSort(s32 node, s32 first, s32 last, u8 *order, s32 *count);
void blockAddVisible(s32 block, s32 *count, u8 *order);
s32 blockInView(BoundingBox *box);
s32 trackObjectInView(Object *obj);

/* @implements 0x80028CD0 us trackDrawView
   WHAT IT DOES: draws the level for the viewport whose camera is set
   HOW: takes the light's direction from the camera, the visible blocks from the block it is in, and
        moves the waves around the viewport's racer, or around the camera when there is none
   WAITS: no
   entry: frames passed; exit: commands added */
void trackDrawView(s32 updateRate) {
    s32 cell;
    s32 count;
    s32 viewport;
    Object **racers;
    Racer *racer;
    s32 i;

    gTrackCamera = cameraGet();
    viewport = cameraGetActive();
    viewDirectionUpdate();
    mirrorSetLight(gViewDirection[0] / 65536.0f, gViewDirection[1] / 65536.0f, gViewDirection[2] / 65536.0f);
    cell = gTrackCamera->cell;
    if (cell >= 0 && cell < gLevelModel->blockCount) {
        gVisibleOffset = gLevelModel->blocks[cell].visibleOffset;
    } else {
        gVisibleOffset = -1;
    }
    gTrackCameraX = gTrackCamera->trans.x;
    gTrackCameraY = gTrackCamera->trans.y;
    gTrackCameraZ = gTrackCamera->trans.z;
    if (gWaveBlockCount) {
        wavesClearView();
        racers = racersGet(&count);
        if (gTrackCamera->mode != CAMERA_FINISH && count > 0 && !cameraInCutscene()) {
            i = -1;
            do {
                i++;
                racer = racers[i]->data.racer;
            } while (i < count - 1 && viewport != racer->playerIndex);
            wavesFindView(racers[i]->trans.x, racers[i]->trans.y, racers[i]->trans.z, cameraGetActive(), updateRate);
        } else {
            wavesFindView(gTrackCamera->trans.x, gTrackCamera->trans.y, gTrackCamera->trans.z, cameraGetActive(),
                          updateRate);
        }
    }
    levelGetHeader()->drawn = 1;
    trackDrawWorld();
}

/* @implements 0x80028FA0 us trackSetBatchFlags
   WHAT IT DOES: sets the flags every batch gets besides its own, for one viewport
   HOW: one store; trackDrawWorld clears it
   WAITS: no
   entry: the flags; exit: nothing */
void trackSetBatchFlags(s32 flags) {
    gTrackBatchFlags = flags;
}

/* @implements 0x80028FAC us trackDrawWorld
   WHAT IT DOES: draws blocks and objects of one viewport
   HOW: the blocks' solid batches near to far, solid objects, late objects from the last, the blocks'
        other batches far to near, waves, then the objects one sees through; last the void
   WAITS: no
   entry: nothing; exit: commands added */
void trackDrawWorld(void) {
    s32 last;
    s32 blockCount;
    Object *obj;
    s32 first;
    s32 flags;
    s32 hiddenFlag;
    u8 order[MAX_BLOCKS];
    u8 drawn[MAX_BLOCKS];
    s32 i;
    s32 visible;

    laterListsReset();
    if (gameStateGet()->level == 36) {
        gTrackBatchFlags = 1;
    }
    first = objectListSplit(&last);
    if (gLevelModel->blockCount > 1) {
        blockCount = 0;
        blocksSort(0, 0, gLevelModel->blockCount - 1, order, &blockCount);
    } else {
        blockCount = 1;
        order[0] = 0;
    }
    for (i = 1; i <= gLevelModel->blockCount; i++) {
        drawn[i] = 0;
    }
    drawn[0] = 1;
    if (gTrackDrawsBlocks) {
        for (i = 0; i < blockCount; i++) {
            blockDraw(order[i], 0);
            drawn[order[i] + 1] = 1;
        }
    }
    if (gLevelModel->blockCount < 2) {
        drawn[1] = 1;
    }
    drawReset(&gTrackDL);
    objectSortByDepth(first, last - 1);
    hiddenFlag = OBJECT_HIDDEN_FROM << (cameraGetActive() & 1);
    for (i = first; i < last; i++) {
        obj = objectAt(i);
        visible = 255;
        flags = obj->trans.flags;
        if (flags & OBJECT_HIDDEN) {
            visible = 0;
        } else if (!(flags & OBJECT_NO_MODEL)) {
            visible = obj->opacity;
        }
        if (flags & hiddenFlag) {
            visible = 0;
        }
        if (obj != NULL && visible == 255 && trackObjectInView(obj)
                && (drawn[obj->cell + 1] || obj->radius > 1000.0)) {
            if (obj->trans.flags & OBJECT_NO_MODEL) {
                objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
            } else {
                if (obj->shadow != NULL) {
                    shadowDraw(obj, obj->shadow);
                }
                objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
                if (obj->waterEffect != NULL && (obj->header->flags & 0x10)) {
                    waterEffectDraw(obj, obj->waterEffect);
                }
            }
        }
    }
    for (i = last - 1; i >= first; i--) {
        obj = objectAt(i);
        flags = obj->trans.flags;
        if (flags & hiddenFlag) {
            visible = 0;
        } else {
            visible = 1;
        }
        if (obj != NULL && visible && (flags & OBJECT_LATE) && drawn[obj->cell + 1] && trackObjectInView(obj)) {
            if (obj->trans.flags & OBJECT_NO_MODEL) {
                objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
            } else {
                if (obj->shadow != NULL) {
                    shadowDraw(obj, obj->shadow);
                }
                objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
                if (obj->waterEffect != NULL && (obj->header->flags & 0x10)) {
                    waterEffectDraw(obj, obj->waterEffect);
                }
            }
        }
    }
    if (gTrackDrawsBlocks) {
        for (i = blockCount - 1; i >= 0; i--) {
            blockDraw(order[i], 1);
        }
    }
    if (gWaveBlockCount) {
        wavesDraw(&gTrackDL, &gTrackMtx, cameraGetActive());
    }
    drawReset(&gTrackDL);
    textureSet(&gTrackDL, NULL, 10);
    laterListsDraw(&gTrackDL);
    for (i = last - 1; i >= first; i--) {
        obj = objectAt(i);
        visible = 255;
        flags = obj->trans.flags;
        if (flags & OBJECT_HIDDEN) {
            visible = 1;
        } else if (!(flags & OBJECT_NO_MODEL)) {
            visible = obj->opacity;
        }
        if (flags & hiddenFlag) {
            visible = 0;
        }
        if (obj->behaviorId == KIND_RACER && visible >= 255) {
            visible = 0;
        }
        if (obj != NULL && visible < 255 && drawn[obj->cell + 1] && trackObjectInView(obj)) {
            if (visible > 0) {
                if (obj->trans.flags & OBJECT_NO_MODEL) {
                    objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
                } else {
                    if (obj->shadow != NULL) {
                        shadowDraw(obj, obj->shadow);
                    }
                    objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
                    if (obj->waterEffect != NULL && (obj->header->flags & 0x10)) {
                        waterEffectDraw(obj, obj->waterEffect);
                    }
                }
            }
            if (obj->behaviorId == KIND_RACER) {
                racerDrawShield(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
                racerDrawMagnet(&gTrackDL, &gTrackMtx, &gTrackVtx, obj);
            }
        }
    }
    if (gVoidMemory != NULL && trackCameraBehindWall()) {
        voidDraw(order, blockCount, cameraGetActive());
    }
    gTrackBatchFlags = 0;
}

/* @implements 0x80029658 us blockDraw
   WHAT IT DOES: draws one block's batches, solid ones in the first pass, the others in the second
   HOW: skips hidden batches, and water where the waves are drawn instead
   WAITS: no
   entry: the block's number, 1 for the second pass; exit: commands added */
void blockDraw(s32 blockId, s32 second) {
    LevelBlock *block;
    s32 i;
    TriangleBatch *batch;
    Texture *texture;
    Vertex *vertices;
    Triangle *triangles;
    s32 vertexStart;
    s32 vertexCount;
    s32 triangleCount;
    s32 textureFlags;
    s32 flags;
    s32 draws;
    s32 frame;
    s32 hasWaves;
    s32 first;
    s32 end;
    s32 triangleStart;
    s32 brightness;
    s32 hidden;

    if (&block != NULL);        /* a test that left no code: block's address was taken */
    block = &gLevelModel->blocks[blockId];
    if (second && gWaveBlockCount) {
        hasWaves = wavesAddBlock(block);
    } else {
        hasWaves = 0;
    }
    if (second) {
        first = block->opaqueBatchCount;
        end = block->batchCount;
    } else {
        first = 0;
        end = block->opaqueBatchCount;
    }
    for (i = first; i < end; i++) {
        textureFlags = 0;
        batch = &block->batches[i];
        hidden = batch->flags & BATCH_HIDDEN;
        if (!hidden) {
            flags = batch->flags;
            draws = 0;
            if (batch->textureIndex == BATCH_NO_TEXTURE) {
                texture = NULL;
            } else {
                texture = gLevelModel->textures[batch->textureIndex].texture;
                textureFlags = texture->flags;
            }
            flags |= 0xA;
            if (!(flags & BATCH_BIT_4) && !(flags & BATCH_BIT_11)) {
                flags |= gTrackBatchFlags;
            }
            if ((!(textureFlags & 4) && !(flags & BATCH_WATER)) || (flags & BATCH_BIT_11)) {
                draws = 1;
            }
            if (second) {
                draws = (draws + 1) & 1;
            }
            if (hasWaves && (flags & BATCH_WATER)) {
                draws = 0;
            }
            if (draws) {
                vertexStart = batch->vertexStart;
                triangleStart = batch->triangleStart;
                vertexCount = batch[1].vertexStart - vertexStart;
                triangleCount = batch[1].triangleStart - triangleStart;
                vertices = &block->vertices[vertexStart];
                triangles = &block->triangles[triangleStart];
                frame = batch->frame << 14;
                if (BATCH_COLOUR(flags)) {
                    gDPSetEnvColor(gTrackDL++, gTrackHeader->colourCycles[BATCH_COLOUR(flags) - 1]->r, gTrackHeader->colourCycles[BATCH_COLOUR(flags) - 1]->g,
                                   gTrackHeader->colourCycles[BATCH_COLOUR(flags) - 1]->b, gTrackHeader->colourCycles[BATCH_COLOUR(flags) - 1]->a);
                } else {
                    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
                }
                if (flags & BATCH_LIGHT_CYCLE) {
                    brightness = gTrackHeader->lightCycle->brightness;
                    gDPSetPrimColor(gTrackDL++, 0, 0, brightness, brightness, brightness, brightness);
                    textureSetTwoLayers(&gTrackDL, texture, flags, frame);
                    gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                    gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, 1);
                    gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
                } else {
                    textureSetFrame(&gTrackDL, texture, flags, frame);
                    flags = 1;                  /* from here on: whether it has a texture */
                    if (texture == NULL) {
                        flags = 0;
                    }
                    gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
                    gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, flags);
                }
            }
        }
    }
}

/* @implements 0x80029AF8 us blocksSort
   WHAT IT DOES: lists the blocks the camera sees, the nearest first
   HOW: at each node of the tree goes first into the half the camera is in, then into the other
   WAITS: no
   entry: the node, its first and last block, the list and its length; exit: the list longer */
void blocksSort(s32 node, s32 first, s32 last, u8 *order, s32 *count) {
    BlockTreeNode *cut;
    s32 place;

    cut = &gLevelModel->tree[node];
    if (cut->axis == 0) {
        place = gTrackCamera->trans.x;
    } else if (cut->axis == 1) {
        place = gTrackCamera->trans.y;
    } else {
        place = gTrackCamera->trans.z;
    }
    if (place < cut->value) {
        if (cut->below != -1) {
            blocksSort(cut->below, first, cut->split - 1, order, count);
        } else {
            blockAddVisible(first, count, order);
        }
        if (cut->above != -1) {
            blocksSort(cut->above, cut->split, last, order, count);
        } else {
            blockAddVisible(last, count, order);
        }
    } else {
        if (cut->above != -1) {
            blocksSort(cut->above, cut->split, last, order, count);
        } else {
            blockAddVisible(last, count, order);
        }
        if (cut->below != -1) {
            blocksSort(cut->below, first, cut->split - 1, order, count);
        } else {
            blockAddVisible(first, count, order);
        }
    }
}

/* @implements 0x80029D14 us blockAddVisible
   WHAT IT DOES: puts a block on the list when it can be seen
   HOW: by its bit in the row of the camera's block, then by the edges of the view
   WAITS: no
   entry: the block, the list's length and the list; exit: the list one longer or not */
void blockAddVisible(s32 block, s32 *count, u8 *order) {
    u8 visible;

    if (block < gLevelModel->blockCount) {
        if (gVisibleOffset != -1) {
            visible = (&gLevelModel->visible[gVisibleOffset])[block >> 3];
            visible >>= block & 7;
        } else {
            visible = 1;
        }
        if ((visible & 1) && blockInView(&gLevelModel->bounds[block])) {
            order[*count] = block;
            (*count)++;
        }
    }
}

/* @implements 0x80029DE0 us blockHoldsObject
   WHAT IT DOES: tells whether an object is in a block's box, or up to 25 outside (unreached)
   HOW: compares the place in whole numbers
   WAITS: no
   entry: the object, the block's number; exit: 1 or 0 */
s32 blockHoldsObject(Object *obj, s32 block) {
    BoundingBox *box;
    s32 x;
    s32 y;
    s32 z;

    if (block >= gLevelModel->blockCount) {
        return 0;
    }
    box = &gLevelModel->bounds[block];
    x = obj->trans.x;
    y = obj->trans.y;
    z = obj->trans.z;
    if (x < box->x2 + 25 && box->x1 - 25 < x && z < box->z2 + 25 && box->z1 - 25 < z && y < box->y2 + 25
            && box->y1 - 25 < y) {
        return 1;
    }
    return 0;
}

/* @implements 0x80029F18 us blockAt
   WHAT IT DOES: finds the block a place is in
   HOW: of the blocks over that x and z the one whose middle is nearest in height
   WAITS: no
   entry: the place; exit: the block's number or -1 */
s32 blockAt(f32 x, f32 y, f32 z) {
    s32 i;
    s32 best;
    s32 found;
    s32 distance;
    s32 xi;
    s32 zi;
    BoundingBox *box;

    if (gLevelModel == NULL) {
        return -1;
    }
    xi = x;
    zi = z;
    best = 1000000;
    found = -1;
    for (i = 0; i < gLevelModel->blockCount; i++) {
        box = &gLevelModel->bounds[i];
        if (xi < box->x2 && box->x1 < xi) {
            if (zi < box->z2 && box->z1 < zi) {
                distance = (box->y2 + box->y1) >> 1;
                distance = (s32) y - distance;
                if (distance < 0) {
                    distance = -distance;
                }
                if (distance < best) {
                    best = distance;
                    found = i;
                }
            }
        }
    }
    return found;
}

/* @implements 0x8002A05C us blocksOverPoint
   WHAT IT DOES: lists the blocks over an x and z
   HOW: with 4 to spare on each side
   WAITS: no
   entry: x, z, the list; exit: how many */
s32 blocksOverPoint(s32 x, s32 z, s32 *list) {
    s32 i;
    s32 count;
    BoundingBox *box;

    count = 0;
    for (i = 0; i < gLevelModel->blockCount; i++) {
        box = &gLevelModel->bounds[i];
        if (x < box->x2 + 4 && box->x1 - 4 < x && z < box->z2 + 4 && box->z1 - 4 < z) {
            *list = i;
            count++;
            list++;
        }
    }
    return count;
}

/* @implements 0x8002A134 us blocksTouchingBox
   WHAT IT DOES: lists the blocks a box touches
   HOW: with 4 to spare on each side
   WAITS: no
   entry: the list, the box's low corner, its high corner; exit: how many */
s32 blocksTouchingBox(s32 *list, s16 x1, s16 y1, s16 z1, s16 x2, s16 y2, s16 z2) {
    s32 i;
    s32 count;
    BoundingBox *box;

    x1 -= 4;
    y1 -= 4;
    z1 -= 4;
    x2 += 4;
    y2 += 4;
    z2 += 4;
    for (i = 0, count = 0; i < gLevelModel->blockCount; i++) {
        box = &gLevelModel->bounds[i];
        if (box->x2 >= x1 && x2 >= box->x1 && box->z2 >= z1 && z2 >= box->z1 && box->y2 >= y1 && y2 >= box->y1) {
            *list = i;
            count++;
            list++;
        }
    }
    return count;
}

/* @implements 0x8002A29C us blockGet
   WHAT IT DOES: gives a block by its number (unreached)
   HOW: the original lets the number just past the last through
   WAITS: no
   entry: the number; exit: the block or NULL */
LevelBlock *blockGet(s32 block) {
    if (block < 0 || gLevelModel->blockCount < block) {
        return NULL;
    }
    return &gLevelModel->blocks[block];
}

/* @implements 0x8002A2DC us blockGetBounds
   WHAT IT DOES: gives a block's box by its number
   HOW: the original lets the number just past the last through
   WAITS: no
   entry: the number; exit: the box or NULL */
BoundingBox *blockGetBounds(s32 block) {
    if (block < 0 || gLevelModel->blockCount < block) {
        return NULL;
    }
    return &gLevelModel->bounds[block];
}

/* @implements 0x8002A31C us viewPlanesUpdate
   WHAT IT DOES: works out the three planes that bound the view: behind the camera, left and right
   HOW: turns three points of each plane with the camera and takes the plane through them
   WAITS: no
   entry: nothing; exit: gViewPlanes */
void viewPlanesUpdate(void) {
    f32 x1;
    f32 y1;
    f32 z1;
    f32 x2;
    f32 y2;
    f32 z2;
    f32 x3;
    f32 y3;
    f32 z3;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    f32 inverse;
    s32 i;
    MtxF *mtx;

    mtx = cameraGetMatrix();
    i = 0;
    do {
        x1 = gViewPlanePoints[i][0];
        y1 = gViewPlanePoints[i][1];
        z1 = gViewPlanePoints[i][2];
        guMtxXFMF(mtx, x1, y1, z1, &x1, &y1, &z1);
        x2 = gViewPlanePoints[i][3];
        y2 = gViewPlanePoints[i][4];
        z2 = gViewPlanePoints[i][5];
        guMtxXFMF(mtx, x2, y2, z2, &x2, &y2, &z2);
        x3 = gViewPlanePoints[i][6];
        y3 = gViewPlanePoints[i][7];
        z3 = gViewPlanePoints[i][8];
        guMtxXFMF(mtx, x3, y3, z3, &x3, &y3, &z3);
        a = (z2 - z3) * y1 + y2 * (z3 - z1) + y3 * (z1 - z2);
        b = (x2 - x3) * z1 + z2 * (x3 - x1) + z3 * (x1 - x2);
        c = (y2 - y3) * x1 + x2 * (y3 - y1) + x3 * (y1 - y2);
        inverse = 1.0 / sqrtf(a * a + b * b + c * c);
        if (inverse > 0.0) {
            a *= inverse;
            b *= inverse;
            c *= inverse;
        }
        d = -(x1 * a + y1 * b + z1 * c);
        gViewPlanes[i].a = a;
        gViewPlanes[i].b = b;
        gViewPlanes[i].c = c;
        gViewPlanes[i].d = d;
        i++;
    } while (i < VIEW_PLANES);
}

/* @implements 0x8002A5F8 us blockInView
   WHAT IT DOES: tells whether any of a block's box is in view, and whether the block is near
   HOW: out of view when all eight corners are behind one of the planes; sums in 64 bit whole numbers
   WAITS: no
   entry: the box; exit: 1 or 0; gBlockDistance and gBlockIsNear when 1 */
s32 blockInView(BoundingBox *box) {
    s32 inside;
    s32 corner;
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    s64 sum;

    for (i = 0; i < VIEW_PLANES; i++) {
        a = gViewPlanes[i].a;
        b = gViewPlanes[i].b;
        c = gViewPlanes[i].c;
        d = gViewPlanes[i].d;
        for (corner = 0, inside = 0; corner < 8 && !inside; corner++) {
            if (corner & 1) {
                sum = box->x1 * a;
            } else {
                sum = box->x2 * a;
            }
            if (corner & 2) {
                sum += box->y1 * b;
            } else {
                sum += box->y2 * b;
            }
            if (corner & 4) {
                sum += box->z1 * c;
            } else {
                sum += box->z2 * c;
            }
            sum += d;
            if (sum > 0) {
                inside = 1;
            }
        }
        if (corner == 8 && !inside) {
            return 0;
        }
    }
    x = (box->x2 + box->x1) >> 1;
    y = (box->y2 + box->y1) >> 1;
    z = (box->z2 + box->z1) >> 1;
    gBlockDistance = cameraDistance(x, y, z);
    if (gBlockDistance < 1000.0) {
        gBlockIsNear = 1;
    } else {
        gBlockIsNear = 0;
    }
    return 1;
}

/* @implements 0x8002A900 us trackObjectInView
   WHAT IT DOES: tells whether an object is near enough and in view, and sets how solid it is drawn
   HOW: it fades over the last fifth of its distance; half the distance with four viewports; some
        kinds have an opacity of their own
   WAITS: no
   entry: the object; exit: 1 or 0; its opacity */
s32 trackObjectInView(Object *obj) {
    f32 toCamera;                       /* later the view's plane's b */
    f32 a;
    f32 c;
    f32 d;
    f32 edge;                           /* where the fading starts, later how far inside a plane */
    s32 distance;                       /* later the number of the view's plane */
    s32 alpha;
    Racer *racer;
    u8 *data;

    if (!(obj->trans.flags & OBJECT_NO_MODEL)) {
        alpha = 255;
        distance = obj->header->hideDistance;
        if (distance != 0) {
            if (gViewportLayout == 3) {
                distance *= 0.5;
            }
            toCamera = cameraDistance(obj->trans.x, obj->trans.y, obj->trans.z);
            if (distance < toCamera) {
                return 0;
            }
            edge = distance * 0.8;
            if (edge < toCamera) {
                distance = distance - edge;
                if (distance > 0) {
                    toCamera -= edge;
                    alpha = (f32) (1.0 - toCamera / distance) * 255.0;
                }
                if (alpha == 0) {
                    alpha = 1;
                }
            }
        }
        switch (obj->behaviorId) {
            case 1:
                racer = obj->data.racer;
                obj->opacity = ((racer->opacity + 1) * alpha) >> 8;
                break;
            case 58:
                data = obj->data.any;
                obj->opacity = data[0x1F7];
                break;
            case 50:
            case 51:
            case 53:
            case 54:
            case 56:
            case 70:
            case 72:
            case 81:
                data = obj->data.any;
                obj->opacity = data[0x42];
                break;
            case 62:
            case 77:
            case 80:
                break;
            default:
                obj->opacity = alpha;
                break;
        }
        for (distance = 0; distance < VIEW_PLANES; distance++) {
            a = gViewPlanes[distance].a;
            toCamera = gViewPlanes[distance].b;
            c = gViewPlanes[distance].c;
            d = gViewPlanes[distance].d;
            edge = obj->trans.x * a + toCamera * obj->trans.y + c * obj->trans.z + d + obj->radius;
            if (edge < 0.0f) {
                return 0;
            }
        }
    }
    return 1;
}

/* @implements 0x8002AC00 us blockSetVisible
   WHAT IT DOES: sets whether one block is seen from another (unreached)
   HOW: one bit in the first block's row
   WAITS: no
   entry: from where, which block, 1 or 0; exit: nothing */
void blockSetVisible(s32 from, s32 block, s32 visible) {
    s32 offset;

    if (from < gLevelModel->blockCount && block < gLevelModel->blockCount) {
        offset = gLevelModel->blocks[from].visibleOffset;
        if (visible) {
            (&gLevelModel->visible[offset])[block >> 3] |= (u8) (1 << (block & 7));
        } else {
            (&gLevelModel->visible[offset])[block >> 3] &= ~(u8) (1 << (block & 7));
        }
    }
}

/* @implements 0x8002ACA0 us trackGetHits
   WHAT IT DOES: gives the list of facets the last search for a line found (unreached)
   HOW: three loads
   WAITS: no
   entry: where to put the count, the list and the surfaces; exit: nothing */
void trackGetHits(s32 *count, s32 **list, s8 **surfaces) {
    *count = gHitCount;
    *list = gHitList;
    *surfaces = gHitSurfaces;
}

/* @implements 0x8002ACC8 us hitSetMode
   WHAT IT DOES: sets gHitMode for the collision code
   HOW: one store
   WAITS: no
   entry: the value; exit: nothing */
void hitSetMode(s32 value) {
    gHitMode = value;
}

/* @implements 0x8002ACD4 us hitGetNormal
   WHAT IT DOES: gives what the collision code left: a direction and a number
   HOW: four loads
   WAITS: no
   entry: where to put x, y and z; exit: the number */
s32 hitGetNormal(f32 *x, f32 *y, f32 *z) {
    *x = gHitNormalX;
    *y = gHitNormalY;
    *z = gHitNormalZ;
    return gHitSteep;
}
