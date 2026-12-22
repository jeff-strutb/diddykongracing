/* void.c: the walls of one colour that hide what lies past the edges of a level. Where the blocks in
 * view end on a line across the view, 250 before the camera, their outlines are cut by that line; the
 * points are sorted across the view and the gaps between the outlines are filled with walls.
 */
#include "level.h"
#include "testprint.h"

#define ACROSS_MAX 300
#define ACROSS_MAX_F 300.0f
#define VOID_COLOUR 0x00FFFFFF
#define POINT_OPENS_ABOVE 1
#define POINT_STARTS 2
#define NO_POINT -1
/* The place of a cut across the view. */
#define ACROSS(n) (acrossX * crossX[n] + acrossZ * crossZ[n] + acrossD)

extern Gfx *gTrackDL;
extern Vertex *gTrackVtx;
extern Triangle *gTrackTri;
extern Camera *gTrackCamera;
extern u8 gVoidR;
extern u8 gVoidG;
extern u8 gVoidB;
extern void *gVoidMemory;
extern VoidBuffers *gVoidBuffers;
extern VoidPoint *gVoidPoints;
extern s8 *gVoidEdges;                  /* for each edge its first and its second point */
extern Vertex *gVoidVertices[2];
extern Vertex *gVoidVertexStart;
extern Triangle *gVoidTriangles[2];
extern Triangle *gVoidTriangleStart;
extern s16 gVoidEdgeCount;
extern s16 gVoidPointCount;
extern f32 gVoidAcrossX;
extern f32 gVoidAcrossZ;
extern f32 gVoidAcrossD;
extern f32 gVoidX;
extern f32 gVoidZ;
extern s8 gVoidFlip;
extern s16 gVoidVertexCount;
extern s16 gVoidWallCount;
extern s16 gVoidPointMax;
extern s16 gVoidWallMax;

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void textureSet(Gfx **dList, Texture *texture, s32 flags);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);

void voidAddBox(BoundingBox *box, f32 sine, f32 cosine, f32 distance);
void voidAddBlock(LevelBlock *block, f32 sine, f32 cosine, f32 distance);
void voidAddPoint(s16 across, s16 y, s32 flags);
void voidFillStrip(s16 count, s8 *edges, f32 right, f32 left);
s32 voidAddWall(f32 *lower, f32 *upper, f32 left, f32 right);

/* @implements 0x80025510 us voidAlloc
   WHAT IT DOES: allocates what the void needs: points, edges, and for each viewport two buffers
   HOW: one piece of memory cut up; with more than one viewport half the walls
   WAITS: no
   entry: the number of viewports; exit: nothing */
void voidAlloc(s32 viewports) {
    s32 size;
    s32 pointsSize;
    s32 edgesSize;
    s32 verticesSize;
    s32 trianglesSize;
    s32 i;
    u8 *memory;

    gVoidPointMax = 175;
    gVoidWallMax = 45;
    if (viewports > 1) {
        gVoidWallMax >>= 1;
    }
    pointsSize = gVoidPointMax * sizeof(VoidPoint) + 48;
    edgesSize = gVoidPointMax + 5;
    verticesSize = (gVoidWallMax * 4) * sizeof(Vertex) + 200;
    trianglesSize = (gVoidWallMax * 2) * sizeof(Triangle) + 160;
    gVoidBuffers = memAllocSafe(viewports * sizeof(VoidBuffers), VOID_COLOUR);
    size = pointsSize + edgesSize + (verticesSize + trianglesSize) * 2 * viewports;
    gVoidMemory = memAllocSafe(size, VOID_COLOUR);
    memory = gVoidMemory;
    if (memory != NULL) {
        gVoidPoints = (VoidPoint *) memory;
        memory += pointsSize;
        gVoidEdges = (s8 *) memory;
        memory += edgesSize;
        memory = (u8 *) ((s32) (memory + 8) & ~7);
        for (i = 0; i < viewports; i++) {
            gVoidBuffers[i].triangles[0] = (Triangle *) memory;
            memory += trianglesSize;
            gVoidBuffers[i].triangles[1] = (Triangle *) memory;
            memory += trianglesSize;
            gVoidBuffers[i].vertices[0] = (Vertex *) memory;
            memory += verticesSize;
            gVoidBuffers[i].vertices[1] = (Vertex *) memory;
            memory += verticesSize;
        }
    }
    gVoidFlip = 0;
}

/* @implements 0x800257D0 us voidFree
   WHAT IT DOES: gives back the void's memory
   HOW: both pieces, when there are any
   WAITS: no
   entry: nothing; exit: nothing */
void voidFree(void) {
    if (gVoidMemory != NULL) {
        memFree(gVoidBuffers);
        memFree(gVoidMemory);
        gVoidMemory = NULL;
    }
}

/* @implements 0x8002581C us voidDraw
   WHAT IT DOES: finds and draws the void's walls for one viewport
   HOW: a block with corners on both sides of the line gives points where the line cuts it; four more
        points close the level's height; then a sweep across the view keeps the list of open edges and
        fills each strip between two points
   WAITS: no
   entry: the numbers of the blocks drawn, how many, the viewport; exit: commands added */
void voidDraw(u8 *blockIds, s32 count, s32 viewport) {
    s32 *words;
    s32 temp;
    s32 next;
    BoundingBox *box;
    Vertex *savedVtx;
    Triangle *savedTri;
    f32 sine;
    f32 cosine;
    f32 distance;
    s8 open[32];
    s16 i;
    s16 j;
    s16 openCount;
    s16 sorted;
    s16 left;

    gVoidTriangles[0] = gVoidBuffers[viewport].triangles[0];
    gVoidTriangles[1] = gVoidBuffers[viewport].triangles[1];
    gVoidVertices[0] = gVoidBuffers[viewport].vertices[0];
    gVoidVertices[1] = gVoidBuffers[viewport].vertices[1];
    textureSet(&gTrackDL, NULL, 3);
    gVoidEdgeCount = 0;
    gVoidPointCount = 0;
    sine = mathSinf(-gTrackCamera->trans.yaw);
    cosine = mathCosf(-gTrackCamera->trans.yaw);
    gVoidX = gTrackCamera->trans.x + sine * 250.0;
    gVoidZ = gTrackCamera->trans.z + cosine * 250.0;
    distance = -(sine * gVoidX + cosine * gVoidZ);
    gVoidAcrossX = -cosine;
    gVoidAcrossZ = sine;
    gVoidAcrossD = -(gVoidAcrossX * gVoidX + gVoidAcrossZ * gVoidZ);
    i = 0;
    while (i < count) {
        box = &gLevelModel->bounds[blockIds[i]];
        sorted = (sine * box->x1 + cosine * box->z1 + distance <= 0.0);
        sorted += (sine * box->x2 + cosine * box->z1 + distance <= 0.0);
        sorted += (sine * box->x1 + cosine * box->z2 + distance <= 0.0);
        sorted += (sine * box->x2 + cosine * box->z2 + distance <= 0.0);
        if (sorted & 3) {
            voidAddBlock(&gLevelModel->blocks[blockIds[i]], sine, cosine, distance);
            if (gLevelModel->blocks[blockIds[i]].flags & 2) {
                voidAddBox(box, sine, cosine, distance);
            }
        }
        i++;
    }
    voidAddPoint(ACROSS_MAX, gLevelModel->yMin - 195, POINT_OPENS_ABOVE);
    voidAddPoint(-ACROSS_MAX, gLevelModel->yMin - 195, POINT_OPENS_ABOVE);
    voidAddPoint(ACROSS_MAX, gLevelModel->yMax + 195, 0);
    voidAddPoint(-ACROSS_MAX, gLevelModel->yMax + 195, 0);
    if (gVoidPointCount < gVoidPointMax) {
        if (gVoidPointCount != 0) {
            i = 0;
            do {
                sorted = 1;
                words = (s32 *) gVoidPoints;
                while (i < gVoidPointCount - 1) {
                    if (gVoidPoints[i + 1].across < gVoidPoints[i].across) {
                        temp = words[0];
                        words[0] = words[2];
                        words[2] = temp;
                        temp = words[1];
                        words[1] = words[3];
                        words[3] = temp;
                        sorted = 0;
                    }
                    words += 2;
                    i++;
                }
                i = 0;
            } while (!sorted);
            openCount = 0;
            while (i < gVoidPointCount) {
                j = gVoidPoints[i].edge << 1;
                if (gVoidEdges[j] == NO_POINT) {
                    gVoidPoints[i].flags |= POINT_STARTS;
                    gVoidEdges[j] = i;
                } else {
                    gVoidEdges[j + 1] = i;
                }
                i++;
            }
            i = 0;
            next = gVoidPoints[0].across;
            left = next;
            savedVtx = gTrackVtx;
            savedTri = gTrackTri;
            gTrackVtx = gVoidVertices[gVoidFlip];
            gTrackTri = gVoidTriangles[gVoidFlip];
            gVoidFlip = 1 - gVoidFlip;
            gVoidVertexStart = gTrackVtx;
            gVoidTriangleStart = gTrackTri;
            gVoidVertexCount = 0;
            gVoidWallCount = 0;
            while (i < gVoidPointCount) {
                while (i < gVoidPointCount && gVoidPoints[i].across == left) {
                    if (gVoidPoints[i].flags & POINT_STARTS) {
                        open[openCount] = gVoidPoints[i].edge;
                        openCount++;
                    } else {
                        for (j = 0; j < openCount; j++) {
                            if (open[j] == gVoidPoints[i].edge) {
                                openCount--;
                                while (j < openCount) {
                                    open[j] = open[j + 1];
                                    j++;
                                }
                            }
                        }
                    }
                    i++;
                }
                if (i < gVoidPointCount) {
                    next = gVoidPoints[i].across;
                    if (left != next) {
                        voidFillStrip(openCount, open, next, left);
                        left = next;
                    }
                }
            }
            if (gVoidVertexCount != 0) {
                gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(gVoidVertexStart), gVoidVertexCount);
                gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(gVoidTriangleStart), gVoidVertexCount >> 1, 0);
            }
            gTrackVtx = savedVtx;
            gTrackTri = savedTri;
        }
    }
}

/* @implements 0x80026070 us voidAddBox
   WHAT IT DOES: adds the floor line of a block's box where the line across the view cuts it
   HOW: finds the two sides cut, orders the cuts, keeps them within 300 to each side
   WAITS: no
   entry: the box, the view's sine and cosine, its distance; exit: two points added or none */
void voidAddBox(BoundingBox *box, f32 sine, f32 cosine, f32 distance) {
    f32 x[4];
    f32 z[4];
    f32 side[4];
    f32 t;
    f32 crossX[2];
    f32 crossZ[2];
    s16 i;
    s16 next;
    s16 behind[4];
    s16 count;
    s16 crossings;

    x[0] = box->x1;
    z[0] = box->z1;
    x[1] = box->x2;
    z[1] = box->z1;
    x[2] = box->x2;
    z[2] = box->z2;
    x[3] = box->x1;
    z[3] = box->z2;
    count = 0;
    for (i = 0; i < 4; i++) {
        side[i] = sine * x[i] + cosine * z[i] + distance;
        behind[i] = (side[i] <= 0.0);
        count += behind[i];
    }
    if (count != 0 && count != 4) {
        crossings = 0;
        for (i = 0; i < 4; i++) {
            next = i + 1;
            if (next >= 4) {
                next = 0;
            }
            if (behind[i] ^ behind[next]) {
                t = side[i] / (side[i] - side[next]);
                crossX[crossings] = x[i] + (x[next] - x[i]) * t;
                crossZ[crossings] = z[i] + (z[next] - z[i]) * t;
                crossings++;
            }
        }
        if (crossings == 2) {
            side[0] = gVoidAcrossX * crossX[0] + gVoidAcrossZ * crossZ[0] + gVoidAcrossD;
            side[1] = gVoidAcrossX * crossX[1] + gVoidAcrossZ * crossZ[1] + gVoidAcrossD;
            if (side[1] < side[0]) {
                t = side[0];
                side[0] = side[1];
                side[1] = t;
            }
            if (!(side[1] < -300.0) && !(side[0] > 300.0)) {
                if (side[0] < -300.0) {
                    side[0] = -ACROSS_MAX_F;
                }
                if (side[1] > 300.0) {
                    side[1] = ACROSS_MAX_F;
                }
                voidAddPoint(side[1], gLevelModel->yMin - 195, 0);
                voidAddPoint(side[0], gLevelModel->yMin - 195, 0);
            }
        }
    }
}

/* @implements 0x80026430 us voidAddBlock
   WHAT IT DOES: adds an edge for each solid triangle the line across the view cuts
   HOW: works out the two cuts, keeps them within 300 to each side, and marks which side is open by
        the way the triangle faces
   WAITS: no
   entry: the block, the view's sine and cosine, its distance; exit: points added */
void voidAddBlock(LevelBlock *block, f32 sine, f32 cosine, f32 distance) {
    s16 batch;
    s16 tri;
    s16 vertexStart;
    s16 end;
    s16 i;
    s16 next;
    f32 t;
    s16 count;
    s16 crossings;                      /* how many cuts, then the points' flags */
    s8 side[4];
    Vertex *vertex;
    f32 x[3];
    f32 y[3];
    f32 z[3];
    f32 across[3];
    s16 first;
    f32 crossY[2];
    f32 crossX[2];
    f32 crossZ[2];
    f32 firstY[2];
    f32 acrossD;
    f32 acrossZ;
    f32 acrossX;

    if (gVoidPointCount < gVoidPointMax) {
        for (batch = 0; batch < block->batchCount; batch++) {
            first = block->batches[batch].triangleStart;
            vertexStart = block->batches[batch].vertexStart;
            end = block->batches[batch + 1].triangleStart;
            if (block->batches[batch].flags & BATCH_NOT_SOLID) {
                first = end;
            }
            for (tri = first; tri < end; tri++) {
                if (!(block->triangles[tri].vi.s.flags & 0x40)) {
                    count = 0;
                    for (i = 0; i < 3; i++) {
                        vertex = &block->vertices[block->triangles[tri].vi.v[i + 1] + vertexStart];
                        x[i] = vertex->x;
                        y[i] = vertex->y;
                        z[i] = vertex->z;
                        across[i] = sine * x[i] + cosine * z[i] + distance;
                        side[i] = (across[i] <= 0.0);
                        count += (side[i] <= 0.0);
                    }
                    if (count == 1 || count == 2) {
                        acrossZ = gVoidAcrossZ;
                        acrossX = gVoidAcrossX;
                        acrossD = gVoidAcrossD;
                        crossings = 0;
                        for (i = 0; i < 3; i++) {
                            next = i + 1;
                            if (next >= 3) {
                                next = 0;
                            }
                            if (side[i] ^ side[next]) {
                                t = across[i] / (across[i] - across[next]);
                                crossX[crossings] = x[i] + (x[next] - x[i]) * t;
                                crossY[crossings] = y[i] + (y[next] - y[i]) * t;
                                firstY[crossings] = crossY[crossings];
                                crossZ[crossings] = z[i] + (z[next] - z[i]) * t;
                                crossings++;
                            }
                        }
                        t = ACROSS(0);
                        if (t == ACROSS(1));             /* a test that left no code: the two cuts in one place */
                        across[0] = ACROSS(0);
                        across[1] = ACROSS(1);
                        crossings = 0;
                        side[0] = 0;
                        side[1] = 0;
                        if (across[0] < -300.0) {
                            side[0] |= 1;
                        }
                        if (across[0] > 300.0) {
                            side[0] |= 2;
                        }
                        if (across[1] < -300.0) {
                            side[1] |= 1;
                        }
                        if (across[1] > 300.0) {
                            side[1] |= 2;
                        }
                        if (!(side[0] | side[1])) { crossings = 1; } else if (side[0] ^ side[1]) {
                            i = 0;
                            if (across[1] < across[0]) {
                                i = 1;
                            }
                            next = 1 - i;
                            if (side[i] == 1) {
                                t = (-across[i] - 300.0) / (across[next] - across[i]);
                                crossY[i] = crossY[i] + (crossY[next] - crossY[i]) * t;
                                across[i] = -ACROSS_MAX_F;
                            }
                            if (side[next] == 2) {
                                t = (across[next] - 300.0) / (across[next] - across[i]);
                                crossY[next] = crossY[next] + (crossY[i] - crossY[next]) * t;
                                across[next] = ACROSS_MAX_F;
                            }
                            crossings = 1;
                        }
                        if (crossings) {
                            next = block->facets[tri].plane << 2;
                            t = (crossX[0] + acrossX) * ((f32 *) block->planes)[next];
                            t += crossY[0] * ((f32 *) block->planes)[next + 1];
                            t += (crossZ[0] + acrossZ) * ((f32 *) block->planes)[next + 2];
                            t += ((f32 *) block->planes)[next + 3];
                            crossings = (t > 0.0) << 2;
                            if (((f32 *) block->planes)[next + 1] < 0.0f) {
                                crossings |= POINT_OPENS_ABOVE;
                            }
                            if (across[0] == across[1]) {
                                crossings |= 8;
                            }
                            voidAddPoint(across[0], crossY[0], crossings);
                            voidAddPoint(across[1], crossY[1], crossings);
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x80026C14 us voidAddPoint
   WHAT IT DOES: puts a point into the list, sorted by its place across the view, then its height
   HOW: finds the place and moves the later ones up; two points in a row make an edge
   WAITS: no
   entry: the place, the height, flags; exit: nothing, also when the list is full */
void voidAddPoint(s16 across, s16 y, s32 flags) {
    s16 i;
    s16 j;

    if (gVoidPointCount < gVoidPointMax) {
        i = 0;
        while (i < gVoidPointCount && gVoidPoints[i].across < across) {
            i++;
        }
        while (i < gVoidPointCount && across == gVoidPoints[i].across && gVoidPoints[i].y < y) {
            i++;
        }
        for (j = gVoidPointCount; i < j; j--) {
            gVoidPoints[j].across = gVoidPoints[j - 1].across;
            gVoidPoints[j].y = gVoidPoints[j - 1].y;
            gVoidPoints[j].edge = gVoidPoints[j - 1].edge;
            gVoidPoints[j].flags = gVoidPoints[j - 1].flags;
        }
        gVoidPoints[i].across = across;
        gVoidPoints[i].y = y;
        gVoidPoints[i].unread = 0;
        gVoidPoints[i].edge = gVoidEdgeCount;
        gVoidPoints[i].flags = flags;
        gVoidEdges[gVoidPointCount] = NO_POINT;
        if (gVoidPointCount & 1) {
            gVoidEdgeCount++;
        }
        gVoidPointCount++;
    }
}

/* @implements 0x80026E54 us voidFillStrip
   WHAT IT DOES: fills the gaps between the edges that cross one strip of the view
   HOW: works out each edge's height at both sides of the strip, sorts the edges by the sum, and puts
        a wall where an edge with nothing above it lies under one with nothing below
   WAITS: no
   entry: the edges open, the strip's far and near side; exit: nothing; gives up at an upright edge */
void voidFillStrip(s16 count, s8 *edges, f32 right, f32 left) {
    VoidPoint *first;
    VoidPoint *second;
    f32 x1;
    f32 y1;
    f32 x2;
    f32 y2;
    s32 sorted;
    s16 i;
    s16 n;
    s16 slot;
    s16 nextSlot;
    f32 heights[20];
    f32 sums[10];
    s8 order[10];
    s8 temp;
    s8 opensAbove;
    s8 nextOpensAbove;

    if (count < 10 && count != 0) {
        n = 0;
        i = 0;
        while (i < count) {
            slot = edges[i] << 1;
            first = &gVoidPoints[gVoidEdges[slot]];
            second = &gVoidPoints[gVoidEdges[slot + 1]];
            x1 = first->across;
            y1 = first->y;
            x2 = second->across;
            y2 = second->y;
            if (x1 == x2) {
                testPrint("Solid Clipping x0=x1 Error!!!\n");
                return;
            }
            heights[n++] = (y2 - y1) * ((x1 - left) / (x1 - x2)) + y1;
            sums[i] = heights[n - 1];
            order[i] = i;
            heights[n++] = (y1 - y2) * ((right - x2) / (x1 - x2)) + y2;
            sums[i] += heights[n - 1];
            i++;
        }
        i = 0;
        do {
            sorted = 1;
            while (i < count - 1) {
                if (sums[order[i + 1]] < sums[order[i]]) {
                    temp = edges[i];
                    edges[i] = edges[i + 1];
                    edges[i + 1] = temp;
                    temp = order[i];
                    order[i] = order[i + 1];
                    order[i + 1] = temp;
                    sorted = 0;
                }
                i++;
            }
            i = 0;
        } while (!sorted);
        while (i < count - 1) {
            opensAbove = gVoidPoints[gVoidEdges[edges[i] << 1]].flags & POINT_OPENS_ABOVE;
            nextOpensAbove = gVoidPoints[gVoidEdges[edges[i + 1] << 1]].flags & POINT_OPENS_ABOVE;
            if (opensAbove && !nextOpensAbove) {
                slot = order[i] << 1;
                nextSlot = order[i + 1] << 1;
                voidAddWall(&heights[slot], &heights[nextSlot], left, right);
            }
            i++;
        }
    }
}

/* @implements 0x80027184 us voidAddWall
   WHAT IT DOES: adds one wall of the void: four vertices and two triangles
   HOW: turns the places across the view back into the level's x and z; draws what is there first
        when 24 vertices wait
   WAITS: no
   entry: the lower and the upper heights at both sides, the sides; exit: 0 */
s32 voidAddWall(f32 *lower, f32 *upper, f32 left, f32 right) {
    Vertex *vertex;
    Triangle *triangle;
    s16 x1;
    s16 z1;
    s16 x2;
    s16 z2;
    u8 r;
    u8 g;
    u8 b;
    u8 n;

    if (gVoidWallCount >= gVoidWallMax) {
        return 0;
    }
    if (gVoidVertexCount == 24) {
        gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(gVoidVertexStart), gVoidVertexCount);
        gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(gVoidTriangleStart), gVoidVertexCount >> 1, 0);
        gVoidVertexCount = 0;
        gVoidVertexStart = gTrackVtx;
        gVoidTriangleStart = gTrackTri;
    }
    vertex = gTrackVtx;
    x1 = left * gVoidAcrossX + gVoidX;
    z1 = left * gVoidAcrossZ + gVoidZ;
    x2 = right * gVoidAcrossX + gVoidX;
    z2 = right * gVoidAcrossZ + gVoidZ;
    r = gVoidR;
    g = gVoidG;
    b = gVoidB;
    vertex->x = x1;
    vertex->y = lower[0] + 2.0f;
    vertex->z = z1;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x2;
    vertex->y = lower[1] + 2.0f;
    vertex->z = z2;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x1;
    vertex->y = upper[0] - 2.0f;
    vertex->z = z1;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x2;
    vertex->y = upper[1] - 2.0f;
    vertex->z = z2;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    gTrackVtx = vertex;
    triangle = gTrackTri;
    n = gVoidVertexCount;
    triangle->vi.s.flags = 0x40;
    triangle->vi.s.vi0 = n + 2;
    triangle->vi.s.vi1 = n + 1;
    triangle->vi.s.vi2 = n;
    triangle->u0 = 992;
    triangle->v0 = 992;
    triangle->u1 = 992;
    triangle->v1 = 0;
    triangle->u2 = 1;
    triangle->v2 = 0;
    triangle++;
    triangle->vi.s.flags = 0x40;
    triangle->vi.s.vi0 = n + 3;
    triangle->vi.s.vi1 = n + 1;
    triangle->vi.s.vi2 = n + 2;
    triangle->u0 = 1;
    triangle->v0 = 992;
    triangle->u1 = 992;
    triangle->v1 = 992;
    triangle->u2 = 1;
    triangle->v2 = 0;
    triangle++;
    gTrackTri = triangle;
    gVoidVertexCount += 4;
    gVoidWallCount++;
    return 0;
}
