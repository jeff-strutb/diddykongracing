/* collision.c: points against the level's triangles. hitListGather lists the triangles near the
 * points' ways, hitListMovePoints moves each point out of those it has gone through.
 */
#include "level.h"

#define MAX_PUSHES 11                   /* a point pushed about this often goes back where it was */
#define FAR_AWAY 100000
#define GATHER_MARGIN 20
#define BLOCK_MARGIN 5
#define CELL_WIDTH_SHIFT 3              /* a block is cut into eighths */

#define SURFACE_4 4
#define SURFACE_17 17
#define SURFACE_18 18

#define KIND_NO_HIDDEN -1               /* hitListGather: also leaves out hidden batches */

#define TOUCHING -0.1f                  /* nearer to a plane than this is through it */
#define EDGE_SLACK 4.0f
#define PUSH_DEPTH 3.0f                 /* points deeper behind a plane are not pushed by it */
#define FLOOR_Y 0.707f
#define STEEP_Y 0.45f

/* gHitMode */
#define HIT_LIFT 0                      /* floors push straight up */
#define HIT_NO_STEEP 2

Hit gHits[MAX_HITS];

extern s32 gHitSteep;
extern s32 gHitMode;
extern f32 gHitNormalX;
extern f32 gHitNormalY;
extern f32 gHitNormalZ;

/* hitListGather
   WHAT IT DOES: lists the triangles that points could meet on their ways
   HOW: a box round all the ways, 20 wider; the blocks it touches; of each the solid batches; of each
   the triangles in the same eighths of the block as the box
   entry: how many points, x, y and z of each before and after, the kind: -1 leaves out hidden batches,
   2 surface 17, any but 0 surface 18; exit: gHits, gHitCount; 0 */
s32 hitListGather(s32 count, const f32 *from, const f32 *to, s32 kind) {
    s32 xMin;
    s32 xMax;
    s32 zMin;
    s32 zMax;
    s32 x;
    s32 z;
    s32 total;
    s32 i;
    s32 j;
    s32 mask;
    s32 cells;
    s32 surface;
    s32 tri;
    BoundingBox *box;
    LevelBlock *block;
    TriangleBatch *batch;
    Hit *hit;

    xMin = FAR_AWAY;
    xMax = -FAR_AWAY;
    zMin = FAR_AWAY;
    zMax = -FAR_AWAY;
    for (i = 0; i < count * 3; i += 3) {
        for (j = 0; j < 2; j++) {
            x = j == 0 ? from[i] : to[i];
            z = j == 0 ? from[i + 2] : to[i + 2];
            xMax = MAX(xMax, x);
            xMin = MIN(xMin, x);
            zMax = MAX(zMax, z);
            zMin = MIN(zMin, z);
        }
    }
    xMin -= GATHER_MARGIN;
    xMax += GATHER_MARGIN;
    zMin -= GATHER_MARGIN;
    zMax += GATHER_MARGIN;

    total = 0;
    hit = gHits;
    for (i = 0; i < gLevelModel->blockCount; i++) {
        box = &gLevelModel->bounds[i];
        if (box->x2 + BLOCK_MARGIN < xMin || xMax < box->x1 - BLOCK_MARGIN
            || box->z2 + BLOCK_MARGIN < zMin || zMax < box->z1 - BLOCK_MARGIN) {
            continue;
        }
        mask = blockCellMask(box, xMin, zMin, xMax, zMax);
        block = &gLevelModel->blocks[i];
        for (j = 0; j < block->batchCount; j++) {
            batch = &block->batches[j];
            if ((batch->flags & 0x200) || (kind == KIND_NO_HIDDEN && (batch->flags & BATCH_HIDDEN))) {
                continue;
            }
            surface = 0;
            if (batch->textureIndex != BATCH_NO_TEXTURE) {
                surface = gLevelModel->textures[batch->textureIndex].surface;
                if (surface == SURFACE_WATER || (kind == 2 && surface == SURFACE_17)
                    || (kind != 0 && surface == SURFACE_18)) {
                    continue;
                }
            }
            for (tri = batch[0].triangleStart; tri < batch[1].triangleStart; tri++) {
                cells = block->cells[tri] & mask;
                if ((cells & 0xFF) && (cells & 0xFF00) && total < MAX_HITS) {
                    hit->facet = &block->facets[tri];
                    hit->planes = block->planes;
                    hit->surface = surface;
                    hit->cliff = (batch->flags & BATCH_CLIFF) != 0;
                    hit++;
                    total++;
                }
            }
        }
    }
    gHitCount = total;
    return 0;
}

/* blockCellMask
   WHAT IT DOES: which eighths of a block a box touches, seen from above
   HOW: cuts the box to the block, then a bit for each eighth it overlaps
   entry: the block's box or NULL, the box: least x and z, greatest x and z; exit: bits 0 to 7 for x,
   bits 8 to 15 for z */
s32 blockCellMask(BoundingBox *box, s32 xMin, s32 zMin, s32 xMax, s32 zMax) {
    s32 mask;
    s32 bit;
    s32 width;
    s32 low;
    s32 high;
    s32 x1;
    s32 z1;
    s32 x2;
    s32 z2;

    mask = 0;
    if (box == NULL) {
        return mask;
    }
    x1 = box->x1;
    z1 = box->z1;
    x2 = box->x2;
    z2 = box->z2;
    if (xMax < x1) {
        xMax = x1;
    }
    if (xMin < x1) {
        xMin = x1;
    }
    if (zMax < z1) {
        zMax = z1;
    }
    if (zMin < z1) {
        zMin = z1;
    }
    if (x2 < xMax) {
        xMax = x2;
    }
    if (x2 < xMin) {
        xMin = x2;
    }
    if (z2 < zMax) {
        zMax = z2;
    }
    if (z2 < zMin) {
        zMin = z2;
    }

    width = ((x2 - x1) >> CELL_WIDTH_SHIFT) + 1;
    low = x1;
    high = x1 + width;
    for (bit = 1; bit < 0x100; bit <<= 1) {
        if (high >= xMin && xMax >= low) {
            mask |= bit;
        }
        high += width;
        low += width;
    }
    width = ((z2 - z1) >> CELL_WIDTH_SHIFT) + 1;
    low = z1;
    high = z1 + width;
    for (; bit < 0x10000; bit <<= 1) {
        if (high >= zMin && zMax >= low) {
            mask |= bit;
        }
        high += width;
        low += width;
    }
    return mask;
}

/* inTriangle
   WHAT IT DOES: whether a point in a triangle's plane lies in the triangle, or up to 4 outside
   HOW: on the inner side of all three planes that stand on its edges
   entry: the triangle, the point; exit: 1 or 0 */
static s32 inTriangle(const Hit *hit, f32 x, f32 y, f32 z) {
    s32 i;
    s32 index;
    const Plane *edge;
    f32 side;

    for (i = 0; i < 3; i++) {
        index = hit->facet->edges[i];
        edge = &hit->planes[index & 0x7FFF];
        side = x * edge->a + y * edge->b + z * edge->c + edge->d;
        if (index & 0x8000) {
            side = -side;
        }
        if (!(side <= EDGE_SLACK)) {
            return FALSE;
        }
    }
    return TRUE;
}

/* cliffPush
   WHAT IT DOES: where a point goes that is through a cliff's plane: out of it, at the same height
   entry: the plane, how far the point is from it, below 0 behind; the point; exit: its new place */
static void cliffPush(const Plane *plane, f32 distance, const f32 *point, f32 *x, f32 *y, f32 *z) {
    f32 level;

    level = plane->a * plane->a + plane->c * plane->c;
    *x = point[0] - plane->a * distance / level;
    *y = point[1];
    *z = point[2] - plane->c * distance / level;
}

/* hitListMovePoints
   WHAT IT DOES: moves points, each a ball of its own radius, out of the triangles they went through
   HOW: twice over the list for each point. First the triangles whose plane it was before and is now
   behind, where its way crosses them: out along the normal, or straight up from a floor, or level
   from a cliff, on which nothing stands. After a
   push the list starts again; the eleventh puts the point back where it came from. Then those it is
   just behind now, whichever way it came. Only the first pass counts as a hit.
   gHitNormal is the last plane hit, but once a steep one is met only steep ones replace it
   entry: x, y and z of each old place and of each new one, the radii, the highest surface so far of
   each point, how many, where to count the hits; exit: the new places, the surfaces, *hits,
   gHitNormal, gHitSteep, and a bit for each point that hit */
s8 hitListMovePoints(const f32 *from, f32 *to, const f32 *radius, s8 *surface, s32 count, s32 *hits) {
    s32 pushes;
    s32 moved;
    s32 stands;
    const Hit *hit;
    const Hit *end;
    const Plane *plane;
    f32 distance;
    f32 before;
    f32 x;
    f32 y;
    f32 z;
    f32 along;
    u8 bit;
    u8 result;

    result = 0;
    bit = 1;
    gHitSteep = FALSE;
    end = gHits + gHitCount;
    for (; count != 0 && gHitCount != 0; count--) {
        pushes = 0;
        stands = FALSE;
        do {
            moved = FALSE;
            for (hit = gHits; hit < end; hit++) {
                plane = &hit->planes[hit->facet->plane];
                distance = to[0] * plane->a + to[1] * plane->b + to[2] * plane->c + plane->d - *radius;
                if (!(distance < TOUCHING)) {
                    continue;
                }
                before = from[0] * plane->a + from[1] * plane->b + from[2] * plane->c + plane->d - *radius;
                if (before < TOUCHING) {
                    continue;
                }
                along = 0.0f;
                if (before - distance != 0.0f) {
                    along = before / (before - distance);
                }
                x = from[0] + (to[0] - from[0]) * along;
                y = from[1] + (to[1] - from[1]) * along;
                z = from[2] + (to[2] - from[2]) * along;
                if (!inTriangle(hit, x, y, z)) {
                    continue;
                }
                if (hit->cliff) {
                    cliffPush(plane, distance, to, &x, &y, &z);
                    gHitSteep = TRUE;
                    gHitNormalX = plane->a;
                    gHitNormalY = plane->b;
                    gHitNormalZ = plane->c;
                } else if (plane->b >= FLOOR_Y && hit->surface != SURFACE_4 && gHitMode == HIT_LIFT) {
                    x = to[0];
                    y = (*radius - (to[0] * plane->a + to[2] * plane->c + plane->d)) / plane->b;
                    z = to[2];
                } else {
                    if (plane->b < STEEP_Y && gHitMode != HIT_NO_STEEP) {
                        gHitSteep = TRUE;
                        gHitNormalX = plane->a;
                        gHitNormalY = plane->b;
                        gHitNormalZ = plane->c;
                    }
                    x = to[0] - plane->a * distance;
                    y = to[1] - plane->b * distance;
                    z = to[2] - plane->c * distance;
                }
                if (!gHitSteep) {
                    gHitNormalX = plane->a;
                    gHitNormalY = plane->b;
                    gHitNormalZ = plane->c;
                }
                if (!hit->cliff) {
                    if (*surface < hit->surface) {
                        *surface = hit->surface;
                    }
                    stands = TRUE;
                }
                pushes++;
                moved = TRUE;
                if (pushes >= MAX_PUSHES) {
                    moved = FALSE;
                    x = from[0];
                    y = from[1];
                    z = from[2];
                }
                to[0] = x;
                to[1] = y;
                to[2] = z;
                break;
            }
        } while (moved);
        if (pushes != 0) {
            (*hits)++;
            if (stands) {
                result |= bit;
            }
        }
        bit <<= 1;

        pushes = 0;
        do {
            moved = FALSE;
            for (hit = gHits; hit < end; hit++) {
                plane = &hit->planes[hit->facet->plane];
                distance = to[0] * plane->a + to[1] * plane->b + to[2] * plane->c + plane->d - *radius;
                if (!(distance < TOUCHING) || distance <= -(*radius + PUSH_DEPTH)
                    || !inTriangle(hit, to[0], to[1], to[2])) {
                    continue;
                }
                if (hit->cliff) {
                    cliffPush(plane, distance, to, &x, &y, &z);
                } else {
                    x = to[0] - plane->a * distance;
                    y = to[1] - plane->b * distance;
                    z = to[2] - plane->c * distance;
                }
                pushes++;
                moved = TRUE;
                if (pushes >= MAX_PUSHES) {
                    moved = FALSE;
                    x = from[0];
                    y = from[1];
                    z = from[2];
                }
                to[0] = x;
                to[1] = y;
                to[2] = z;
                break;
            }
        } while (moved);
        from += 3;
        to += 3;
        radius++;
        surface++;
    }
    return result;
}
