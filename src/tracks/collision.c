/* collision.c: the hand-written functions of collision.s in C: points against the level's triangles.
 * hitListGather lists the triangles near the points' ways, hitListMovePoints moves each point out of
 * those it has gone through. The list holds a block's address without bit 31, then its facets' own
 * addresses, then the next block.
 */
#include "level.h"

#define MAX_BLOCKS 10
#define MAX_HITS 500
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

extern u32 *gHitList;
extern s8 *gHitSurfaces;                /* beside gHitList, for the facets */
extern s32 gHitCount;
extern s32 gHitSteep;
extern s32 gHitMode;
extern f32 gHitNormalX;
extern f32 gHitNormalY;
extern f32 gHitNormalZ;

s32 blockCellMask(BoundingBox *box, s32 xMin, s32 zMin, s32 xMax, s32 zMax);

/* @draft 0x80031130 us hitListGather
   WHAT IT DOES: lists the triangles that points could meet on their ways
   HOW: a box round all the ways, 20 wider; the first ten blocks it touches; of each the solid
   batches; of each the triangles in the same eighths of the block as the box.
   BUG: only a triangle that makes the count exactly 500 ends it, a block at that place runs past
   WAITS: no
   entry: how many points, from, to, the kind: -1 leaves out hidden batches, 2 surface 17, any but 0
   surface 18; exit: gHitList, gHitSurfaces, gHitCount; 0 */
s32 hitListGather(s32 count, Vec3f *from, Vec3f *to, s32 kind) {
    s32 xMin;
    s32 xMax;
    s32 zMin;
    s32 zMax;
    s32 x;
    s32 z;
    s32 found;
    s32 total;
    s32 i;
    s32 mask;
    s32 cells;
    s32 surface;
    Vec3f *end;
    BoundingBox *box;
    LevelBlock *block;
    LevelTexture *textures;
    TriangleBatch *batch;
    TriangleBatch *lastBatch;
    CollisionFacet *facet;
    s16 *cell;
    s16 *lastCell;
    u32 *list;
    s8 *surfaces;
    s16 masks[MAX_BLOCKS];
    LevelBlock *blocks[MAX_BLOCKS];

    xMin = FAR_AWAY;
    xMax = -FAR_AWAY;
    zMin = FAR_AWAY;
    zMax = -FAR_AWAY;
    if (count != 0) {
        end = from + count;
        do {
            x = from->x;
            z = from->z;
            if (xMax < x) {
                xMax = x;
            }
            if (x < xMin) {
                xMin = x;
            }
            if (zMax < z) {
                zMax = z;
            }
            if (z < zMin) {
                zMin = z;
            }
            x = to->x;
            z = to->z;
            if (xMax < x) {
                xMax = x;
            }
            if (x < xMin) {
                xMin = x;
            }
            if (zMax < z) {
                zMax = z;
            }
            if (z < zMin) {
                zMin = z;
            }
            from++;
            to++;
        } while (from < end);
    }
    xMin -= GATHER_MARGIN;
    xMax += GATHER_MARGIN;
    zMin -= GATHER_MARGIN;
    zMax += GATHER_MARGIN;
    if (xMax < xMin) {
        x = xMin;
        xMin = xMax;
        xMax = x;
    }
    if (zMax < zMin) {
        z = zMin;
        zMin = zMax;
        zMax = z;
    }

    found = 0;
    box = gLevelModel->bounds;
    block = gLevelModel->blocks;
    for (i = gLevelModel->blockCount; i != 0; i--) {
        if (box->x2 + BLOCK_MARGIN >= xMin && xMax >= box->x1 - BLOCK_MARGIN
            && box->z2 + BLOCK_MARGIN >= zMin && zMax >= box->z1 - BLOCK_MARGIN) {
            masks[found] = blockCellMask(box, xMin, zMin, xMax, zMax);
            blocks[found] = block;
            found++;
            if (found == MAX_BLOCKS) {
                break;
            }
        }
        box++;
        block++;
    }

    total = 0;
    if (found != 0) {
        list = gHitList;
        surfaces = gHitSurfaces;
        textures = gLevelModel->textures;
        for (i = 0; i < found; i++) {
            block = blocks[i];
            mask = masks[i];
            *list++ = (u32) block & 0x7FFFFFFF;
            surfaces++;
            total++;
            batch = block->batches;
            lastBatch = batch + block->batchCount;
            do {
                if (!(batch->flags & 0x200) && (kind != KIND_NO_HIDDEN || !(batch->flags & BATCH_HIDDEN))) {
                    surface = 0;
                    if (batch->textureIndex != BATCH_NO_TEXTURE) {
                        surface = textures[batch->textureIndex].surface;
                    }
                    if (batch->textureIndex == BATCH_NO_TEXTURE
                        || (surface != SURFACE_WATER && (kind != 2 || surface != SURFACE_17)
                            && (kind == 0 || surface != SURFACE_18))) {
                        cell = block->cells + batch[0].triangleStart;
                        lastCell = block->cells + batch[1].triangleStart;
                        facet = block->facets + batch[0].triangleStart;
                        do {
                            cells = *cell & mask;
                            if ((cells & 0xFF) && (cells & 0xFF00)) {
                                *list++ = (u32) facet;
                                total++;
                                *surfaces++ = surface;
                                if (total == MAX_HITS) {
                                    gHitCount = total;
                                    return 0;
                                }
                            }
                            cell++;
                            facet++;
                        } while (cell < lastCell);
                    }
                }
                batch++;
            } while (batch < lastBatch);
        }
    }
    gHitCount = total;
    return 0;
}

/* @draft 0x800314DC us blockCellMask
   WHAT IT DOES: which eighths of a block a box touches, seen from above
   HOW: cuts the box to the block, then a bit for each eighth it overlaps
   WAITS: no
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

/* @draft 0x80031600 us hitListMovePoints
   WHAT IT DOES: moves points, each a ball of its own radius, out of the triangles they went through
   HOW: twice over the list for each point. First the triangles whose plane it was before and is now
   behind, where its way crosses them: out along the normal, or straight up from a floor. After a
   push the list starts again; the eleventh puts the point back where it came from. Then those it is
   just behind now, whichever way it came. Only the first pass counts as a hit.
   gHitNormal is the last plane hit, but once a steep one is met only steep ones replace it.
   The list must begin with a block: until one has come the planes are not known
   WAITS: no
   entry: the old places, the new ones, the radii, the highest surface so far of each point, how many,
   where to count the hits; exit: the new places, the surfaces, *hits, gHitNormal, gHitSteep, and a
   bit for each point that hit */
s8 hitListMovePoints(Vec3f *from, Vec3f *to, f32 *radius, s8 *surface, s32 count, s32 *hits) {
    s32 pushes;
    s32 moved;
    s32 left;
    s32 i;
    s32 index;
    s32 turned;
    u32 *list;
    s8 *surfaces;
    CollisionFacet *facet;
    Plane *planes;
    Plane *plane;
    Plane *edge;
    f32 distance;
    f32 before;
    f32 x;
    f32 y;
    f32 z;
    f32 side;
    u8 bit;
    u8 result;

    result = 0;
    bit = 1;
    gHitSteep = FALSE;
    if (gHitCount == 0) {
        return result;
    }
    do {
        pushes = 0;
        do {
            moved = FALSE;
            surfaces = gHitSurfaces;
            list = gHitList;
            for (left = gHitCount; left != 0; left--) {
                if ((s32) *list > 0) {
                    planes = ((LevelBlock *) (*list | 0x80000000))->planes;
                } else {
                    facet = (CollisionFacet *) *list;
                    plane = &planes[facet->plane];
                    distance = to->x * plane->a + to->y * plane->b + to->z * plane->c + plane->d - *radius;
                    if (distance < TOUCHING) {
                        before = from->x * plane->a + from->y * plane->b + from->z * plane->c + plane->d
                                 - *radius;
                        if (!(before < TOUCHING)) {
                            side = 0.0f;
                            if (before - distance != 0.0f) {
                                side = before / (before - distance);
                            }
                            x = from->x + (to->x - from->x) * side;
                            y = from->y + (to->y - from->y) * side;
                            z = from->z + (to->z - from->z) * side;
                            for (i = 0; i < 3; i++) {
                                index = facet->edges[i];
                                turned = FALSE;
                                if (index & 0x8000) {
                                    index &= 0x7FFF;
                                    turned = TRUE;
                                }
                                edge = &planes[index];
                                side = x * edge->a + y * edge->b + z * edge->c + edge->d;
                                if (turned) {
                                    side = -side;
                                }
                                if (!(side <= EDGE_SLACK)) {
                                    break;
                                }
                            }
                            if (i == 3) {
                                if (plane->b >= FLOOR_Y && *surfaces != SURFACE_4 && gHitMode == HIT_LIFT) {
                                    x = to->x;
                                    y = (*radius - (to->x * plane->a + to->z * plane->c + plane->d)) / plane->b;
                                    z = to->z;
                                } else {
                                    if (plane->b < STEEP_Y && gHitMode != HIT_NO_STEEP) {
                                        gHitSteep = TRUE;
                                        gHitNormalX = plane->a;
                                        gHitNormalY = plane->b;
                                        gHitNormalZ = plane->c;
                                    }
                                    x = to->x - plane->a * distance;
                                    y = to->y - plane->b * distance;
                                    z = to->z - plane->c * distance;
                                }
                                if (!gHitSteep) {
                                    gHitNormalX = plane->a;
                                    gHitNormalY = plane->b;
                                    gHitNormalZ = plane->c;
                                }
                                if (*surface < *surfaces) {
                                    *surface = *surfaces;
                                }
                                pushes++;
                                moved = TRUE;
                                if (pushes >= MAX_PUSHES) {
                                    moved = FALSE;
                                    x = from->x;
                                    y = from->y;
                                    z = from->z;
                                }
                                to->x = x;
                                to->y = y;
                                to->z = z;
                                break;
                            }
                        }
                    }
                }
                surfaces++;
                list++;
            }
        } while (moved);
        if (pushes != 0) {
            (*hits)++;
            result |= bit;
        }
        bit <<= 1;

        pushes = 0;
        do {
            moved = FALSE;
            list = gHitList;
            for (left = gHitCount; left != 0; left--) {
                if ((s32) *list > 0) {
                    planes = ((LevelBlock *) (*list | 0x80000000))->planes;
                } else {
                    facet = (CollisionFacet *) *list;
                    plane = &planes[facet->plane];
                    distance = to->x * plane->a + to->y * plane->b + to->z * plane->c + plane->d - *radius;
                    if (distance < TOUCHING && !(distance <= -(*radius + PUSH_DEPTH))) {
                        x = to->x;
                        y = to->y;
                        z = to->z;
                        for (i = 0; i < 3; i++) {
                            index = facet->edges[i];
                            turned = FALSE;
                            if (index & 0x8000) {
                                index &= 0x7FFF;
                                turned = TRUE;
                            }
                            edge = &planes[index];
                            side = x * edge->a + y * edge->b + z * edge->c + edge->d;
                            if (turned) {
                                side = -side;
                            }
                            if (!(side <= EDGE_SLACK)) {
                                break;
                            }
                        }
                        if (i == 3) {
                            x = to->x - plane->a * distance;
                            y = to->y - plane->b * distance;
                            z = to->z - plane->c * distance;
                            pushes++;
                            moved = TRUE;
                            if (pushes >= MAX_PUSHES) {
                                moved = FALSE;
                                x = from->x;
                                y = from->y;
                                z = from->z;
                            }
                            to->x = x;
                            to->y = y;
                            to->z = z;
                            break;
                        }
                    }
                }
                list++;
            }
        } while (moved);
        from++;
        to++;
        radius++;
        surface++;
    } while (--count != 0);
    return result;
}
