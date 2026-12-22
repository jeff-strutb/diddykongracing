/* void.c: the walls of one colour that hide what lies past the edges of a level. Where the blocks in
 * view end on a line across the view, 250 before the camera, their outlines are cut by that line; the
 * points are sorted across the view and the gaps between the outlines are filled with walls.
 */
#include "level.h"
#include "machine.h"

#define ACROSS_MAX 300.0                /* what a window of 4:3 needs to each side */
#define ACROSS_LIMIT 16000.0
#define MARGIN 195.0f                   /* above and below the level, for a window of 4:3 */
#define MARGIN_LIMIT 8000.0f
#define VOID_COLOUR 0x00FFFFFF
#define UNITS 16.0f                     /* the walls' places are kept in so many parts of the level's unit */
#define PLACE_LIMIT 32000.0f            /* a corner's place, in 16 bits */
#define HEIGHT_REACH 2000.0f            /* at least so far above and below the camera */
#define POINT_OPENS_ABOVE 1
#define POINT_STARTS 2
#define NO_POINT -1
#define POINTS_MAX 4096
#define WALLS_MAX 4096                  /* in one view */
#define OPEN_MAX 1024                   /* edges over one place */
#define KEY_VOID 0x40                   /* as trackDraw's keys: the owner is gLevelModel's place */

/* A corner of the void, sorted by its place across the view */
typedef struct VoidPoint {
    s32 across;                 /* both times sUnits */
    s32 y;
    s16 flags;
    s16 edge;                   /* its edge's number */
} VoidPoint;

extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Camera *gTrackCamera;
extern u8 gVoidR;
extern u8 gVoidG;
extern u8 gVoidB;
extern void *gVoidMemory;               /* the walls' vertices; NULL: the level has no void */

static VoidPoint sPoints[POINTS_MAX];
static s16 sEdges[POINTS_MAX + 2];      /* for each edge its first and its second point */
static s32 sPointCount;
static s32 sEdgeCount;
static Triangle *sTriangles;            /* the walls' triangles of all views */
static Vertex *sVertexNext;             /* where the next wall goes */
static Triangle *sTriangleNext;
static Vertex *sVertexStart;            /* the walls that wait to be drawn */
static Triangle *sTriangleStart;
static s32 sVertexCount;
static s32 sWallCount;
static f32 sAcrossX;                    /* the direction across the view, and the point it goes from */
static f32 sAcrossZ;
static f32 sAcrossD;
static f32 sX;
static f32 sZ;
static f64 sReach;                      /* so far to each side of that point */
static s32 sMargin;
static f32 sUnits;                      /* UNITS, less when it reaches far */

/* voidAlloc
   WHAT IT DOES: allocates what the void needs: for each view its walls
   HOW: one piece of memory for the vertices, one for the triangles
   entry: the number of views; exit: nothing */
void voidAlloc(s32 viewports) {
    gVoidMemory = memAllocSafe(viewports * WALLS_MAX * 4 * sizeof(Vertex), VOID_COLOUR);
    sTriangles = memAllocSafe(viewports * WALLS_MAX * 2 * sizeof(Triangle), VOID_COLOUR);
}

/* voidFree
   WHAT IT DOES: gives back the void's memory
   HOW: both pieces, when there are any
   entry: nothing; exit: nothing */
void voidFree(void) {
    if (gVoidMemory != NULL) {
        memFree(sTriangles);
        memFree(gVoidMemory);
        sTriangles = NULL;
        gVoidMemory = NULL;
    }
}

/* voidDraw
   WHAT IT DOES: finds and draws the void's walls for one viewport
   HOW: a block with corners on both sides of the line gives points where the line cuts it; four more
        points close the level's height; then a sweep across the view keeps the list of open edges and
        fills each strip between two points. On whole units of the level a wall began up to one unit
        beside the level's own, a line of more than two pixels in a large picture: places are kept in
        parts of a unit, from the camera. How far it reaches to the sides, up and down goes with
        the window's shape. The key also says how many points and walls there are: other walls than
        in the tick before are not blended with those
   entry: the numbers of the blocks drawn, how many, the viewport; exit: commands added */
void voidDraw(u8 *blockIds, s32 count, s32 viewport) {
    VoidPoint temp;
    s32 next;
    BoundingBox *box;
    Gfx *key;
    f32 wide;
    f32 tall;
    f32 sine;
    f32 cosine;
    f32 distance;
    Transform place;
    s16 open[OPEN_MAX];
    s32 i;
    s32 j;
    s32 openCount;
    s32 sorted;
    s32 left;

    MachineView(&wide, &tall);
    sReach = MIN(ACROSS_MAX * wide, ACROSS_LIMIT);
    sMargin = MIN(MARGIN * tall, MARGIN_LIMIT);
    sUnits = MIN(UNITS, PLACE_LIMIT / MAX((f32) sReach, HEIGHT_REACH));
    textureSet(&gTrackDL, NULL, 3);
    sEdgeCount = 0;
    sPointCount = 0;
    sine = mathSinf(-gTrackCamera->trans.yaw);
    cosine = mathCosf(-gTrackCamera->trans.yaw);
    sX = gTrackCamera->trans.x + sine * 250.0;
    sZ = gTrackCamera->trans.z + cosine * 250.0;
    distance = -(sine * sX + cosine * sZ);
    sAcrossX = -cosine;
    sAcrossZ = sine;
    sAcrossD = -(sAcrossX * sX + sAcrossZ * sZ);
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
    voidAddPoint(sReach, gLevelModel->yMin - sMargin, POINT_OPENS_ABOVE);
    voidAddPoint(-sReach, gLevelModel->yMin - sMargin, POINT_OPENS_ABOVE);
    voidAddPoint(sReach, gLevelModel->yMax + sMargin, 0);
    voidAddPoint(-sReach, gLevelModel->yMax + sMargin, 0);
    if (sPointCount < POINTS_MAX) {
        if (sPointCount != 0) {
            i = 0;
            do {
                sorted = 1;
                while (i < sPointCount - 1) {
                    if (sPoints[i + 1].across < sPoints[i].across) {
                        temp = sPoints[i];
                        sPoints[i] = sPoints[i + 1];
                        sPoints[i + 1] = temp;
                        sorted = 0;
                    }
                    i++;
                }
                i = 0;
            } while (!sorted);
            openCount = 0;
            while (i < sPointCount) {
                j = sPoints[i].edge << 1;
                if (sEdges[j] == NO_POINT) {
                    sPoints[i].flags |= POINT_STARTS;
                    sEdges[j] = i;
                } else {
                    sEdges[j + 1] = i;
                }
                i++;
            }
            i = 0;
            next = sPoints[0].across;
            left = next;
            sVertexNext = (Vertex *) gVoidMemory + viewport * WALLS_MAX * 4;
            sTriangleNext = sTriangles + viewport * WALLS_MAX * 2;
            sVertexStart = sVertexNext;
            sTriangleStart = sTriangleNext;
            place.x = sX;
            place.y = gTrackCamera->trans.y;
            place.z = sZ;
            place.yaw = 0;
            place.pitch = 0;
            place.roll = 0;
            place.scale = 1.0f / sUnits;
            matrixPush(&gTrackDL, &gTrackMtx, &place, 1.0f, 0.0f);
            key = gTrackDL++;
            sVertexCount = 0;
            sWallCount = 0;
            while (i < sPointCount) {
                while (i < sPointCount && sPoints[i].across == left) {
                    if (sPoints[i].flags & POINT_STARTS) {
                        if (openCount < OPEN_MAX) {
                            open[openCount] = sPoints[i].edge;
                            openCount++;
                        }
                    } else {
                        for (j = 0; j < openCount; j++) {
                            if (open[j] == sPoints[i].edge) {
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
                if (i < sPointCount) {
                    next = sPoints[i].across;
                    if (left != next) {
                        voidFillStrip(openCount, open, next, left);
                        left = next;
                    }
                }
            }
            if (sVertexCount != 0) {
                gSPVertices(gTrackDL++, sVertexStart, sVertexCount);
                gSPTriangles(gTrackDL++, sTriangleStart, sVertexCount >> 1, 0);
            }
            gxKey(key, &gLevelModel, 0, ((sPointCount * 61 + sWallCount) & 0xFFFF) << 16 | viewport << 8 | KEY_VOID);
            matrixPop(&gTrackDL);
        }
    }
}

/* voidAddBox
   WHAT IT DOES: adds the floor line of a block's box where the line across the view cuts it
   HOW: finds the two sides cut, orders the cuts, keeps them within the reach to each side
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
            side[0] = sAcrossX * crossX[0] + sAcrossZ * crossZ[0] + sAcrossD;
            side[1] = sAcrossX * crossX[1] + sAcrossZ * crossZ[1] + sAcrossD;
            if (side[1] < side[0]) {
                t = side[0];
                side[0] = side[1];
                side[1] = t;
            }
            if (!(side[1] < -sReach) && !(side[0] > sReach)) {
                if (side[0] < -sReach) {
                    side[0] = -sReach;
                }
                if (side[1] > sReach) {
                    side[1] = sReach;
                }
                voidAddPoint(side[1], gLevelModel->yMin - sMargin, 0);
                voidAddPoint(side[0], gLevelModel->yMin - sMargin, 0);
            }
        }
    }
}

/* voidAddBlock
   WHAT IT DOES: adds an edge for each solid triangle the line across the view cuts
   HOW: works out the two cuts, keeps them within the reach to each side, and marks which side is open by
        the way the triangle faces
   entry: the block, the view's sine and cosine, its distance; exit: points added */
void voidAddBlock(LevelBlock *block, f32 sine, f32 cosine, f32 distance) {
    s16 batch;
    s16 tri;
    s16 vertexStart;
    s16 end;
    s16 i;
    s16 next;
    s16 from;
    s16 to;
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
    Plane *plane;
    f32 acrossD;
    f32 acrossZ;
    f32 acrossX;

    if (sPointCount < POINTS_MAX) {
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
                        acrossZ = sAcrossZ;
                        acrossX = sAcrossX;
                        acrossD = sAcrossD;
                        crossings = 0;
                        for (i = 0; i < 3; i++) {
                            next = i + 1;
                            if (next >= 3) {
                                next = 0;
                            }
                            if (side[i] ^ side[next]) {
                                /* always from the end before the line, so that two triangles that share
                                 * an edge get the same point, and no wall comes between them */
                                from = side[i] ? next : i;
                                to = side[i] ? i : next;
                                t = across[from] / (across[from] - across[to]);
                                crossX[crossings] = x[from] + (x[to] - x[from]) * t;
                                crossY[crossings] = y[from] + (y[to] - y[from]) * t;
                                crossZ[crossings] = z[from] + (z[to] - z[from]) * t;
                                crossings++;
                            }
                        }
                        across[0] = crossX[0] * acrossX + acrossZ * crossZ[0] + acrossD;
                        across[1] = crossX[1] * acrossX + acrossZ * crossZ[1] + acrossD;
                        crossings = 0;
                        side[0] = 0;
                        side[1] = 0;
                        if (across[0] < -sReach) {
                            side[0] |= 1;
                        }
                        if (across[0] > sReach) {
                            side[0] |= 2;
                        }
                        if (across[1] < -sReach) {
                            side[1] |= 1;
                        }
                        if (across[1] > sReach) {
                            side[1] |= 2;
                        }
                        if (!(side[0] | side[1])) {
                            crossings = 1;
                        } else if (side[1] != side[0]) {
                            i = 0;
                            if (across[1] < across[0]) {
                                i = 1;
                            }
                            next = 1 - i;
                            if (side[i] == 1) {
                                t = (-across[i] - sReach) / (across[next] - across[i]);
                                crossY[i] = crossY[i] + (crossY[next] - crossY[i]) * t;
                                across[i] = -sReach;
                            }
                            if (side[next] == 2) {
                                t = (across[next] - sReach) / (across[next] - across[i]);
                                crossY[next] = crossY[next] + (crossY[i] - crossY[next]) * t;
                                across[next] = sReach;
                            }
                            crossings = 1;
                        }
                        if (crossings) {
                            plane = &block->planes[block->facets[tri].plane];
                            t = plane->a * (crossX[0] + acrossX);
                            t += crossY[0] * plane->b;
                            t += (crossZ[0] + acrossZ) * plane->c;
                            t += plane->d;
                            crossings = (t > 0.0) << 2;
                            if (plane->b < 0.0f) {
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

/* voidAddPoint
   WHAT IT DOES: puts a point into the list, sorted by its place across the view, then its height
   HOW: finds the place and moves the later ones up; two points in a row make an edge
   entry: the place, the height, in the level's units, flags; exit: nothing, also when the list is full */
void voidAddPoint(f32 placeAcross, f32 placeY, s32 flags) {
    s32 across;
    s32 y;
    s32 i;
    s32 j;

    across = floorf(placeAcross * sUnits + 0.5f);
    y = floorf(placeY * sUnits + 0.5f);
    if (sPointCount < POINTS_MAX) {
        i = 0;
        while (i < sPointCount && sPoints[i].across < across) {
            i++;
        }
        while (i < sPointCount && across == sPoints[i].across && sPoints[i].y < y) {
            i++;
        }
        for (j = sPointCount; i < j; j--) {
            sPoints[j] = sPoints[j - 1];
        }
        sPoints[i].across = across;
        sPoints[i].y = y;
        sPoints[i].edge = sEdgeCount;
        sPoints[i].flags = flags;
        sEdges[sPointCount] = NO_POINT;
        if (sPointCount & 1) {
            sEdgeCount++;
        }
        sPointCount++;
    }
}

/* voidFillStrip
   WHAT IT DOES: fills the gaps between the edges that cross one strip of the view
   HOW: works out each edge's height at both sides of the strip, sorts the edges by the sum, and puts
        a wall where an edge with nothing above it lies under one with nothing below
   entry: the edges open, the strip's far and near side; exit: nothing; gives up at an upright edge */
void voidFillStrip(s16 count, s16 *edges, f32 right, f32 left) {
    VoidPoint *first;
    VoidPoint *second;
    f32 x1;
    f32 y1;
    f32 x2;
    f32 y2;
    s32 sorted;
    s32 i;
    s32 n;
    s32 slot;
    s32 nextSlot;
    f32 heights[OPEN_MAX * 2];
    f32 sums[OPEN_MAX];
    s16 order[OPEN_MAX];
    s16 temp;
    s32 opensAbove;
    s32 nextOpensAbove;

    if (count != 0) {
        n = 0;
        i = 0;
        while (i < count) {
            slot = edges[i] << 1;
            first = &sPoints[sEdges[slot]];
            second = &sPoints[sEdges[slot + 1]];
            x1 = first->across;
            y1 = first->y;
            x2 = second->across;
            y2 = second->y;
            if (x1 == x2) {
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
            opensAbove = sPoints[sEdges[edges[i] << 1]].flags & POINT_OPENS_ABOVE;
            nextOpensAbove = sPoints[sEdges[edges[i + 1] << 1]].flags & POINT_OPENS_ABOVE;
            if (opensAbove && !nextOpensAbove) {
                slot = order[i] << 1;
                nextSlot = order[i + 1] << 1;
                voidAddWall(&heights[slot], &heights[nextSlot], left, right);
            }
            i++;
        }
    }
}

/* A height as a wall's corner has it, from the camera and moved in by so much */
static s16 voidHeight(f32 height, f32 in) {
    height += (in - gTrackCamera->trans.y) * sUnits;
    return MAX(-PLACE_LIMIT, MIN(height, PLACE_LIMIT));
}

/* voidAddWall
   WHAT IT DOES: adds one wall of the void: four vertices and two triangles
   HOW: gives the places across the view their x and z from the middle of the line; draws what is there first
        when 24 vertices wait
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

    if (sWallCount >= WALLS_MAX) {
        return 0;
    }
    if (sVertexCount == 24) {
        gSPVertices(gTrackDL++, sVertexStart, sVertexCount);
        gSPTriangles(gTrackDL++, sTriangleStart, sVertexCount >> 1, 0);
        sVertexCount = 0;
        sVertexStart = sVertexNext;
        sTriangleStart = sTriangleNext;
    }
    vertex = sVertexNext;
    x1 = left * sAcrossX;
    z1 = left * sAcrossZ;
    x2 = right * sAcrossX;
    z2 = right * sAcrossZ;
    r = gVoidR;
    g = gVoidG;
    b = gVoidB;
    vertex->x = x1;
    vertex->y = voidHeight(lower[0], 2.0f);
    vertex->z = z1;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x2;
    vertex->y = voidHeight(lower[1], 2.0f);
    vertex->z = z2;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x1;
    vertex->y = voidHeight(upper[0], -2.0f);
    vertex->z = z1;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    vertex->x = x2;
    vertex->y = voidHeight(upper[1], -2.0f);
    vertex->z = z2;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = 255;
    vertex++;
    sVertexNext = vertex;
    triangle = sTriangleNext;
    n = sVertexCount;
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
    sTriangleNext = triangle;
    sVertexCount += 4;
    sWallCount++;
    return 0;
}
