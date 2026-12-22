/* blockplanes.c: works out a level block's planes when it is loaded: one for each triangle and one
 * that stands on each of its edges, for the collision test and for the heights of the ground.
 */
#include "level.h"

#define TRIANGLE_NOT_SOLID 0x80
#define PLANE_TURNED 0x8000
#define EDGE_HEIGHT 10.0f

extern s32 gBlockEdgePlanesOff;                  /* 1: the race types without edge planes */

/* blockBuildPlanes
   WHAT IT DOES: fills a block's planes: a triangle's own plane, then the planes of its edges
   HOW: an edge plane goes through the edge and a point 10 above it along the sum of the two
        triangles' normals; the neighbour gets the same plane with bit 15 set, turned over
   entry: the block, its facets naming the neighbours, room for four planes to each triangle: more
          are never made, one of its own and one at most for each edge; exit: the planes */
void blockBuildPlanes(LevelBlock *block) {
    s32 j;
    s32 start;
    s32 end;
    s32 vertexStart;
    s32 i;
    s32 k;
    s32 next;
    s32 m;
    s32 planeCount;
    s32 index1;
    s32 index2;
    s32 faceCount;
    s32 facePlane;
    s32 index;
    f32 x0;
    f32 y0;
    f32 z0;
    f32 x1;
    f32 y1;
    f32 z1;
    f32 x2;
    f32 y2;
    f32 z2;
    f32 a;
    f32 b;
    f32 c;
    f32 edgeA;
    f32 edgeB;
    f32 edgeC;
    f32 length;
    Plane *plane;
    Vertex *vertex;

    planeCount = 0;
    for (i = 0; i < block->batchCount; i++) {
        start = block->batches[i].triangleStart;
        end = block->batches[i + 1].triangleStart;
        vertexStart = block->batches[i].vertexStart;
        for (j = start; j < end; j++) {
            if (!(block->triangles[j].vi.s.flags & TRIANGLE_NOT_SOLID)) {
                vertex = &block->vertices[block->triangles[j].vi.s.vi0 + vertexStart];
                x0 = vertex->x;
                y0 = vertex->y;
                z0 = vertex->z;
                vertex = &block->vertices[block->triangles[j].vi.s.vi1 + vertexStart];
                x1 = vertex->x;
                y1 = vertex->y;
                z1 = vertex->z;
                vertex = &block->vertices[block->triangles[j].vi.s.vi2 + vertexStart];
                x2 = vertex->x;
                y2 = vertex->y;
                z2 = vertex->z;
                a = (z1 - z2) * y0 + y1 * (z2 - z0) + y2 * (z0 - z1);
                b = (x1 - x2) * z0 + z1 * (x2 - x0) + z2 * (x0 - x1);
                c = (y1 - y2) * x0 + x1 * (y2 - y0) + x2 * (y0 - y1);
                length = sqrtf(a * a + b * b + c * c);
                if (length > 0.0) {
                    a /= length;
                    b /= length;
                    c /= length;
                }
                index = planeCount++;
                block->planes[index].a = a;
                block->planes[index].b = b;
                block->planes[index].c = c;
                block->planes[index].d = -(x0 * a + y0 * b + z0 * c);
            }
        }
    }
    faceCount = planeCount;
    if (gBlockEdgePlanesOff) {
        return;
    }
    for (i = 0; i < block->batchCount; i++) {
        start = block->batches[i].triangleStart;
        end = block->batches[i + 1].triangleStart;
        vertexStart = block->batches[i].vertexStart;
        if (block->batches[i].flags & 0x200) {
            start = end;
        }
        for (j = start; j < end; j++) {
            if (!(block->triangles[j].vi.s.flags & TRIANGLE_NOT_SOLID)) {
                facePlane = block->facets[j].plane;
                a = block->planes[facePlane].a;
                b = block->planes[facePlane].b;
                c = block->planes[facePlane].c;
                for (k = 0; k < 3; k++) {
                    next = k + 1;
                    if (next >= 3) {
                        next = 0;
                    }
                    index1 = block->triangles[j].vi.v[k + 1] + vertexStart;
                    index2 = block->triangles[j].vi.v[next + 1] + vertexStart;
                    next = block->facets[j].edges[k];
                    plane = &block->planes[next];
                    if (next < faceCount) {
                        edgeA = plane->a + a;
                        edgeB = plane->b + b;
                        edgeC = plane->c + c;
                        vertex = &block->vertices[index1];
                        x0 = vertex->x;
                        y0 = vertex->y;
                        z0 = vertex->z;
                        vertex = &block->vertices[index2];
                        x1 = vertex->x;
                        y1 = vertex->y;
                        z1 = vertex->z;
                        x2 = edgeA * EDGE_HEIGHT + x0;
                        y2 = edgeB * EDGE_HEIGHT + y0;
                        z2 = edgeC * EDGE_HEIGHT + z0;
                        edgeA = (z1 - z2) * y0 + y1 * (z2 - z0) + y2 * (z0 - z1);
                        edgeB = (x1 - x2) * z0 + z1 * (x2 - x0) + z2 * (x0 - x1);
                        edgeC = (y1 - y2) * x0 + x1 * (y2 - y0) + x2 * (y0 - y1);
                        length = sqrtf(edgeA * edgeA + edgeB * edgeB + edgeC * edgeC);
                        if (length > 0.0) {
                            edgeA /= length;
                            edgeB /= length;
                            edgeC /= length;
                        }
                        if (next != facePlane) {
                            for (m = 0; m < 3; m++) {
                                if (facePlane == block->facets[next].edges[m]) {
                                    block->facets[next].edges[m] = planeCount | PLANE_TURNED;
                                }
                            }
                        }
                        block->facets[j].edges[k] = planeCount;
                        index = planeCount++;
                        block->planes[index].a = edgeA;
                        block->planes[index].b = edgeB;
                        block->planes[index].c = edgeC;
                        block->planes[index].d = -(x0 * edgeA + y0 * edgeB + z0 * edgeC);
                    }
                }
            }
        }
    }
}
