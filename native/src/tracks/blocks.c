/* blocks.c: draws the level's blocks and the objects in one viewport, in the right order, and tells
 * which block a place is in and which blocks the camera sees.
 */
#include "level.h"
#include "gamestate.h"
#include "actor.h"

#define LAYOUT_THREE 2
#define TT_VIEW 3                       /* of these the one of the camera beside the track, which has no racer */
#define VIEW_PLANES 3
#define MAX_BLOCKS 128
#define VIEW_MARGIN 1.1f               /* the planes at the sides stand this much outside the view */
#define CAMERA_FINISH 7
#define OBJECT_HIDDEN 0x80
#define OBJECT_LATE 0x100
#define OBJECT_HIDDEN_FROM 0x200        /* shifted up by the odd or even viewport */
#define OBJECT_NO_MODEL 0x8000
#define KIND_RACER 1
#define KIND_POSITION_ARROW 69
#define LEVEL_CHARACTER_SELECT 22
#define LAWN_BATCH 3                    /* of its only block: the lawn the characters stand on */
#define KEY_LAWN_BEFORE 3
#define LAWN_ROWS 2                     /* of them reach under the camera */
#define LAWN_VERTICES 32
#define FLOWERS_PICTURE 120             /* Object.header->modelIds: of the flowers at its edge */
#define KEY_LAWN 2                      /* behind blockDraw's 0 and 1 */

extern f32 gViewPlanePoints[VIEW_PLANES][9]; /* three points of each, before the camera */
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
extern f32 gBlockDistance;
extern s32 gWaveBlockCount;
extern s32 gViewDirection[3];
extern void *gVoidMemory;

/* trackDrawView
   WHAT IT DOES: draws the level for the viewport whose camera is set
   HOW: takes the light's direction from the camera, the visible blocks from the block it is in, and
        moves the waves around the viewport's racer, or around the camera when there is none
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
        if (gTrackCamera->mode != CAMERA_FINISH && count > 0 && !cameraInCutscene()
            && !(viewport == TT_VIEW && cameraGetLayout() == LAYOUT_THREE)) {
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

/* trackSetBatchFlags
   WHAT IT DOES: sets the flags every batch gets besides its own, for one viewport
   HOW: one store; trackDrawWorld clears it
   entry: the flags; exit: nothing */
void trackSetBatchFlags(s32 flags) {
    gTrackBatchFlags = flags;
}

/* lawnDrawBeside
   WHAT IT DOES: lays the lawn of the character select's scene on to both sides, which is no wider than
        a window of 4:3 sees
   HOW: the same again, as far to the side as it is wide: its ends have one shape, and its own two
        pieces meet as they do
   entry: nothing; exit: commands added */
static void lawnDrawBeside(void) {
    LevelBlock *block;
    TriangleBatch *batch;
    Vertex *vertices;
    Transform beside;
    f32 wide;
    f32 tall;
    s32 vertexCount;
    s32 left;
    s32 right;
    s32 copies;
    s32 i;

    MachineView(&wide, &tall);
    if (wide <= 1.0f) {
        return;
    }
    block = &gLevelModel->blocks[0];
    batch = &block->batches[LAWN_BATCH];
    vertices = &block->vertices[batch->vertexStart];
    vertexCount = batch[1].vertexStart - batch->vertexStart;
    left = vertices[0].x;
    right = vertices[0].x;
    for (i = 1; i < vertexCount; i++) {
        if (vertices[i].x < left) {
            left = vertices[i].x;
        }
        if (vertices[i].x > right) {
            right = vertices[i].x;
        }
    }
    copies = ceilf(wide * 0.5f);        /* to each side */
    beside.yaw = 0;
    beside.pitch = 0;
    beside.roll = 0;
    beside.scale = 1.0f;
    beside.y = 0.0f;
    beside.z = 0.0f;
    gxKey(gTrackDL++, block, 0, cameraGetActive() << 8 | KEY_LAWN);
    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
    textureSetFrame(&gTrackDL, gLevelModel->textures[batch->textureIndex].texture, batch->flags | 0xA, batch->frame << 14);
    for (i = -copies; i <= copies; i++) {
        if (i != 0) {
            beside.x = (right - left) * i;
            matrixPush(&gTrackDL, &gTrackMtx, &beside, 1.0f, 0.0f);
            gSPVertices(gTrackDL++, vertices, vertexCount);
            gSPTriangles(gTrackDL++, &block->triangles[batch->triangleStart],
                         batch[1].triangleStart - batch->triangleStart, 1);
            matrixPop(&gTrackDL);
        }
    }
}

/* lawnFlowersPlace
   WHAT IT DOES: sets the flowers at the lawn's edge down on it. They stand in the air, which a window
        of 4:3 does not show; a taller one does
   HOW: the lawn is flat across, and slopes evenly from its last row but one to its last
   entry: the two rows, how much of the way down they go; exit: Object.trans.y */
static void lawnFlowersPlace(const Vertex *back, const Vertex *front, f32 part) {
    Object *obj;
    f32 ground;
    s32 last;
    s32 i;

    for (i = objectListSplit(&last); i < last; i++) {
        obj = objectAt(i);
        if (obj != NULL && !(obj->trans.flags & OBJECT_NO_MODEL) && obj->header->modelType == 1
                && obj->header->modelIds[0] == FLOWERS_PICTURE) {
            ground = back->y + (front->y - back->y) * (obj->trans.z - back->z) / (front->z - back->z);
            obj->trans.y = obj->entry->y + MIN(ground - obj->entry->y, 0.0f) * part;
        }
    }
}

/* lawnDrawBefore
   WHAT IT DOES: lays the same lawn on towards the camera, where a window of 4:3 sees no further than
        its edge and a taller one does
   HOW: its foremost row again, each time as far on and as far down as the row itself goes, until it
        is under the camera; all of it as light as that row's front
   entry: nothing; exit: commands added */
static void lawnDrawBefore(void) {
    static Vertex row1[LAWN_VERTICES];
    LevelBlock *block;
    TriangleBatch *batch;
    Vertex *vertices;
    Triangle *triangle;
    Transform before;
    f32 wide;
    f32 tall;
    s32 vertexCount;
    s32 front;
    s32 back;
    s32 low;
    s32 high;
    s32 row;
    s32 i;

    MachineView(&wide, &tall);
    block = &gLevelModel->blocks[0];
    batch = &block->batches[LAWN_BATCH];
    vertices = &block->vertices[batch->vertexStart];
    vertexCount = batch[1].vertexStart - batch->vertexStart;
    front = 0;
    for (i = 1; i < vertexCount; i++) {
        if (vertices[i].z > vertices[front].z) {
            front = i;
        }
    }
    back = -1;                          /* the row behind it */
    for (i = 0; i < vertexCount; i++) {
        if (vertices[i].z < vertices[front].z && (back < 0 || vertices[i].z > vertices[back].z)) {
            back = i;
        }
    }
    if (back < 0 || vertexCount > LAWN_VERTICES) {
        return;
    }
    lawnFlowersPlace(&vertices[back], &vertices[front], MIN((tall - 1.0f) * 4.0f, 1.0f));
    if (tall <= 1.0f) {
        return;
    }
    for (i = 0; i < vertexCount; i++) {
        row1[i] = vertices[i];
        row1[i].r = vertices[front].r;
        row1[i].g = vertices[front].g;
        row1[i].b = vertices[front].b;
    }
    low = vertices[back].z;
    high = vertices[front].z;
    before.yaw = 0;
    before.pitch = 0;
    before.roll = 0;
    before.scale = 1.0f;
    before.x = 0.0f;
    gxKey(gTrackDL++, block, 0, cameraGetActive() << 8 | KEY_LAWN_BEFORE);
    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
    textureSetFrame(&gTrackDL, gLevelModel->textures[batch->textureIndex].texture, batch->flags | 0xA, batch->frame << 14);
    for (row = 1; row <= LAWN_ROWS; row++) {
        before.y = (vertices[front].y - vertices[back].y) * row;
        before.z = (high - low) * row;
        matrixPush(&gTrackDL, &gTrackMtx, &before, 1.0f, 0.0f);
        gSPVertices(gTrackDL++, row1, vertexCount);
        for (i = batch->triangleStart; i < batch[1].triangleStart; i++) {
            triangle = &block->triangles[i];
            if (vertices[triangle->vi.s.vi0].z >= low && vertices[triangle->vi.s.vi1].z >= low
                    && vertices[triangle->vi.s.vi2].z >= low) {
                gSPTriangles(gTrackDL++, triangle, 1, 1);
            }
        }
        matrixPop(&gTrackDL);
    }
}

/* trackDrawWorld
   WHAT IT DOES: draws blocks and objects of one viewport
   HOW: the blocks' solid batches near to far, solid objects, late objects from the last, the blocks'
        other batches far to near, waves, then the objects one sees through; last the void
   entry: nothing; exit: commands added */
void trackDrawWorld(void) {
    s32 last;
    s32 blockCount;
    Object *obj;
    s32 first;
    s32 flags;
    s32 hiddenFlag;
    u8 order[MAX_BLOCKS];
    u8 drawn[MAX_BLOCKS + 1];           /* by the block, 1 for the first; 0 is for no block */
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
        if (levelGetId() == LEVEL_CHARACTER_SELECT) {
            lawnDrawBeside();
            lawnDrawBefore();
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
    dsWaterDraw(&gTrackDL, &gTrackMtx, cameraGetActive(), drawn);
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

/* blockDraw
   WHAT IT DOES: draws one block's batches, solid ones in the first pass, the others in the second
   HOW: skips hidden batches, and water where the waves are drawn instead. The key is the block: which
        blocks are drawn changes from tick to tick
   entry: the block's number, 1 for the second pass; exit: commands added */
void blockDraw(s32 blockId, s32 second) {
    LevelBlock *block;
    s32 i;
    TriangleBatch *batch;
    Texture *texture;
    Vertex *vertices;
    Triangle *triangles;
    s32 vertexCount;
    s32 triangleCount;
    s32 textureFlags;
    s32 flags;
    s32 draws;
    s32 frame;
    s32 hasWaves;
    s32 first;
    s32 end;
    s32 colour;
    s32 brightness;
    s32 hidden;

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
    gxKey(gTrackDL++, block, 0, cameraGetActive() << 8 | second);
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
            if ((flags & BATCH_WATER) && waveBatchHidden(block, batch, hasWaves)) {
                draws = 0;
            }
            if (draws) {
                vertexCount = batch[1].vertexStart - batch->vertexStart;
                triangleCount = batch[1].triangleStart - batch->triangleStart;
                vertices = &block->vertices[batch->vertexStart];
                triangles = &block->triangles[batch->triangleStart];
                frame = batch->frame << 14;
                colour = (flags >> BATCH_COLOUR_SHIFT) & 7;
                if (colour) {
                    gDPSetEnvColor(gTrackDL++, gTrackHeader->colourCycles[colour - 1]->r, gTrackHeader->colourCycles[colour - 1]->g,
                                   gTrackHeader->colourCycles[colour - 1]->b, gTrackHeader->colourCycles[colour - 1]->a);
                } else {
                    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
                }
                if (flags & BATCH_LIGHT_CYCLE) {
                    brightness = gTrackHeader->lightCycle->brightness;
                    gDPSetPrimColor(gTrackDL++, 0, 0, brightness, brightness, brightness, brightness);
                    textureSetTwoLayers(&gTrackDL, texture, flags, frame);
                    gSPVertices(gTrackDL++, vertices, vertexCount);
                    gSPTriangles(gTrackDL++, triangles, triangleCount, 1);
                    gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
                } else {
                    textureSetFrame(&gTrackDL, texture, flags, frame);
                    flags = 1;                  /* from here on: whether it has a texture */
                    if (texture == NULL) {
                        flags = 0;
                    }
                    gSPVertices(gTrackDL++, vertices, vertexCount);
                    gSPTriangles(gTrackDL++, triangles, triangleCount, flags);
                }
            }
        }
    }
}

/* blocksSort
   WHAT IT DOES: lists the blocks the camera sees, the nearest first
   HOW: at each node of the tree goes first into the half the camera is in, then into the other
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

/* blockAddVisible
   WHAT IT DOES: puts a block on the list when it can be seen
   HOW: by its bit in the row of the camera's block, then by the edges of the view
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

/* blockAt
   WHAT IT DOES: finds the block a place is in
   HOW: of the blocks over that x and z the one whose middle is nearest in height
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

/* blocksOverPoint
   WHAT IT DOES: lists the blocks over an x and z
   HOW: with 4 to spare on each side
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

/* blocksTouchingBox
   WHAT IT DOES: lists the blocks a box touches
   HOW: with 4 to spare on each side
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

/* blockGetBounds
   WHAT IT DOES: gives a block's box by its number
   HOW: the original lets the number just past the last through
   entry: the number; exit: the box or NULL */
BoundingBox *blockGetBounds(s32 block) {
    if (block < 0 || gLevelModel->blockCount < block) {
        return NULL;
    }
    return &gLevelModel->bounds[block];
}

/* viewPlanesUpdate
   WHAT IT DOES: works out the three planes that bound the view: behind the camera, left and right
   HOW: turns three points of each plane with the camera and takes the plane through them. The two at
        the sides stand as much further out as the window shows more than 320 across, and never within
        what the lens takes in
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
    f32 (*mtx)[4];
    f32 wide;
    f32 tall;
    f32 lens;
    const f32 *point;

    mtx = *cameraGetMatrix();
    MachineView(&wide, &tall);
    /* what the points allow for is a slope of 1.3; the lens's own, half its height across 4 to 3 */
    lens = tanf(cameraGetFov() * (3.14159265f / 360.0f)) * (4.0f / 3.0f) * VIEW_MARGIN;
    point = gViewPlanePoints[1];
    lens *= (point[2] - point[5]) / point[3];
    if (lens > 1.0f) {
        wide *= lens;
    }
    i = 0;
    do {
        point = gViewPlanePoints[i];
        x1 = point[0] * wide;
        y1 = point[1];
        z1 = point[2];
        guMtxXFMF(mtx, x1, y1, z1, &x1, &y1, &z1);
        x2 = point[3] * wide;
        y2 = point[4];
        z2 = point[5];
        guMtxXFMF(mtx, x2, y2, z2, &x2, &y2, &z2);
        x3 = point[6] * wide;
        y3 = point[7];
        z3 = point[8];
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

/* blockInView
   WHAT IT DOES: tells whether any of a block's box is in view, and whether the block is near
   HOW: out of view when all eight corners are behind one of the planes; sums in 64 bit whole numbers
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

/* trackObjectInView
   WHAT IT DOES: tells whether an object is near enough and in view, and sets how solid it is drawn
   HOW: it fades over the last fifth of its distance, which is the same for any number of viewports; some
        kinds have an opacity of their own
   entry: the object; exit: 1 or 0; its opacity */
s32 trackObjectInView(Object *obj) {
    f32 toCamera;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    s32 distance;                       /* later the number of the view's plane */
    s32 alpha;
    f32 fadeStart;
    f32 side;
    Racer *racer;

    if (!(obj->trans.flags & OBJECT_NO_MODEL)) {
        if (obj->behaviorId == KIND_POSITION_ARROW && cameraGetLayout() != 0 && !positionArrowInView(obj)) {
            return 0;
        }
        alpha = 255;
        distance = obj->header->hideDistance;
        if (distance != 0) {
            toCamera = cameraDistance(obj->trans.x, obj->trans.y, obj->trans.z);
            if (distance < toCamera) {
                return 0;
            }
            fadeStart = distance * 0.8;
            if (fadeStart < toCamera) {
                distance = distance - fadeStart;
                if (distance > 0) {
                    toCamera -= fadeStart;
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
            case 58:                    /* a ghost */
                obj->opacity = obj->data.racer->opacity;
                break;
            case 50:
            case 51:
            case 53:
            case 54:
            case 56:
            case 70:
            case 72:
            case 81:
                obj->opacity = ((ActorState *) obj->data.any)->opacity;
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
            b = gViewPlanes[distance].b;
            c = gViewPlanes[distance].c;
            d = gViewPlanes[distance].d;
            side = obj->trans.x * a + b * obj->trans.y + c * obj->trans.z + d + obj->radius;
            if (side < 0.0f) {
                return 0;
            }
        }
    }
    return 1;
}

/* hitSetMode
   WHAT IT DOES: sets gHitMode for the collision code
   HOW: one store
   entry: the value; exit: nothing */
void hitSetMode(s32 value) {
    gHitMode = value;
}

/* hitGetNormal
   WHAT IT DOES: gives what the collision code left: a direction and a number
   HOW: four loads
   entry: where to put x, y and z; exit: the number */
s32 hitGetNormal(f32 *x, f32 *y, f32 *z) {
    *x = gHitNormalX;
    *y = gHitNormalY;
    *z = gHitNormalZ;
    return gHitSteep;
}

/* hitSetNormal: puts back what hitGetNormal gave, after hits that are not a racer's */
void hitSetNormal(f32 x, f32 y, f32 z, s32 steep) {
    gHitNormalX = x;
    gHitNormalY = y;
    gHitNormalZ = z;
    gHitSteep = steep;
}
