/* dswater.c: the water of the Nintendo DS game that rises and falls: waterWaves, waterplaces, waterPatch and the water
 * of trackParts in ../src/ds, on the tracks of that cartridge that have it. A small field of heights, stepped by
 * the wave equation and pushed at a point now and then, lies again and again over all patches of the water. */
#include <string.h>
#include "dsdrive.h"
#include "level.h"
#include "textures.h"

#define CORNER_STEP 0x1333              /* from one point of the field to the next, */
#define POINT_STEP 77                   /* the same in this game's units, */
#define POINTS_IN_ONE 0xD55             /* and how many are in a unit */
#define POINT_OF 0x35555                /* the number of a point, by its place 64 to a unit */
#define FAR_POINTS 0x10000              /* so that no number is below 0 */
#define STIR_TIME 40                    /* frames between two pushes */
#define STIR_HEIGHT 40
#define FULL_WITHIN 0x9000              /* of the eye, squared; none is left from the other on */
#define NONE_FROM 0x31000
#define FLATTER 42
#define FLAT_FROM 0x7000                /* a patch that far away is one square */
#define LIGHT 24                        /* of 31, and up to so many steps more or less by the height */
#define LIGHT_STEPS 7
#define VIEWS 4
#define WATER_DRAW 0xA                  /* as a level's own texture: near hides far, and there is fog */
#define POOL_COLOUR 0xFFFFFF
#define TEXEL 32
#define BOTH_SIDES 0x40
#define SQUARES 15                      /* drawn at once: their corners are as many as there may be */
#define UNIT 64

typedef struct Water {
    s16 heights[2][(DS_WATER_SIDE + 2) * (DS_WATER_SIDE + 2)];
    s32 now;                            /* which of the two is the present */
    s32 timer;
    DsRandom random;
    s32 picture, pictureStep, pictureAge;
    fx32 keep, keepLast, spread;        /* the shares of a height, the one before it, its neighbours */
} Water;

static Water sWater;
OUTSIDE_RACE static Texture *sPictures[DS_WATER_PICTURES];
OUTSIDE_RACE static Vertex *sVertices;
OUTSIDE_RACE static Triangle sTriangles[2][SQUARES * 2];     /* of a piece of a row, halved either way */
OUTSIDE_RACE static Triangle sFlat[DS_WATER_PATCHES][2];
OUTSIDE_RACE static u8 sBlocks[DS_WATER_PATCHES];           /* of the level's model */
OUTSIDE_RACE static s32 sPointCount;

extern s32 gTickWhole;
extern s32 gTrackBuffer;
extern Camera *gTrackCamera;

static const DsWater *WaterOf(void) {
    return gDsGround != NULL ? gDsGround->water : NULL;
}

/* ---- the field of heights ---- */

static fx32 Ratio(fx32 a, fx32 b) {
    return dsDiv(dsMul(a, 0xA000), dsMul(b, 0xA000));
}

/* what a step takes of each height: (4 - 8k) / (ut + 2), (ut - 2) / (ut + 2) and 2k / (ut + 2), k = c2 t2 / d2 */
static void StepMake(const DsWater *water) {
    fx32 way;
    fx32 cell;
    fx32 below;
    fx32 part;

    way = dsMul(dsMul(water->time, water->time), dsMul(water->speed, water->speed));
    cell = dsMul(dsMul(0x1000, 0x1000), 0xA000);
    below = dsMul(dsMul(water->damping, water->speed) + 0x2000, 0xA000);
    part = dsDiv(dsMul(dsMul(0x8000, way), 0xA000), cell);
    sWater.keep = dsDiv(dsMul(0x4000 - part, 0xA000), below);
    sWater.keepLast = dsDiv(dsMul(dsMul(water->damping, water->speed) - 0x2000, 0xA000), below);
    part = dsDiv(dsMul(dsMul(0x2000, way), 0xA000), cell);
    sWater.spread = dsDiv(dsMul(part, 0xA000), below);
}

/* the next heights go where the last ones were; the border stays level */
static void Step(const DsWater *water) {
    const s16 *now;
    s16 *last;
    s32 row;
    s32 sum;
    s32 x;
    s32 z;

    row = water->width + 2;
    for (z = 1; z <= water->depth; z++) {
        now = &sWater.heights[sWater.now][z * row];
        last = &sWater.heights[1 - sWater.now][z * row];
        for (x = 1; x <= water->width; x++) {
            sum = (now[x - 1] + now[x + 1] + now[x + row] + now[x - row]) * (u16) sWater.spread;
            last[x] = (u32) (sum + last[x] * (s16) sWater.keepLast + now[x] * (s16) sWater.keep) >> 12;
        }
    }
    sWater.now = 1 - sWater.now;
}

/* one frame of that game, where there are 30 in a second */
static void Update(const DsWater *water) {
    s32 column;
    s32 row;

    sWater.timer++;
    if (sWater.timer >= STIR_TIME) {
        sWater.timer = 0;
        column = dsRandomBetween(&sWater.random, 0, water->width / 4 - 1);
        row = dsRandomBetween(&sWater.random, 0, water->depth / 4 - 1);
        sWater.heights[sWater.now][column + 1 + (row + 1) * (water->width + 2)] += STIR_HEIGHT;
    }
    Step(water);
    sWater.pictureAge++;
    if (sWater.pictureAge > water->pictureTime) {       /* they go to and fro */
        sWater.pictureAge = 0;
        sWater.picture += sWater.pictureStep;
        if (sWater.picture > water->pictureCount - 1) {
            sWater.picture = (water->pictureCount - 1) * 2 - sWater.picture;
            sWater.pictureStep = -sWater.pictureStep;
        }
        if (sWater.picture < 0) {
            sWater.picture = -sWater.picture;
            sWater.pictureStep = -sWater.pictureStep;
        }
    }
}

/* Entry: ticks passed, 0 while the game is paused */
void dsWaterUpdate(s32 ticks) {
    if (WaterOf() != NULL && ticks > 0 && gTickWhole) {
        Update(WaterOf());
    }
}

static s32 HeightAt(const DsWater *water, s32 x, s32 z) {
    return sWater.heights[sWater.now][(z % water->depth + 1) * (water->width + 2) + x % water->width + 1];
}

/* ---- the water at a place ---- */

/* the first area over a place, -1: none */
static s32 AreaAt(fx32 x, fx32 z) {
    const DsArea *area;
    const s16 *p;
    s32 axis;
    s32 line;
    s32 i;

    p = gDsGround->tree;
    for (;;) {
        axis = *p++;
        if (axis < 0) {
            break;
        }
        line = (s32) ((u32) (u16) p[0] << 16 | (u16) p[1]);
        p += 3;
        if (line <= (axis == 0 ? x : z)) {
            p += p[-1];
        }
    }
    for (i = 0; i < -axis; i++) {
        area = &gDsGround->areas[p[i]];
        if (x >= area->min.x && x <= area->min.x + area->size.x && z >= area->min.z && z <= area->min.z + area->size.z) {
            return p[i];
        }
    }
    return -1;
}

/* which corners of a square lie in an area: 1 is x1 z1, 2 is x1 z2, 4 is x2 z1, 8 is x2 z2 */
static s32 CornersIn(const DsArea *area, fx32 x1, fx32 x2, fx32 z1, fx32 z2) {
    s32 side;

    if (x2 < area->min.x || x1 > area->min.x + area->size.x || z2 < area->min.z || z1 > area->min.z + area->size.z) {
        return 0;
    }
    side = (z1 >= area->min.z ? 1 : 0) | (z2 <= area->min.z + area->size.z ? 2 : 0);
    return (x1 >= area->min.x ? side : 0) | (x2 <= area->min.x + area->size.x ? side << 2 : 0);
}

static void PatchHeight(const DsWater *water, s32 area, fx32 x, fx32 z, fx32 *height) {
    const DsPatch *patch;
    s32 i;

    x = dsMul(x, UNIT);
    z = dsMul(z, UNIT);
    for (i = 0; i < water->patchCount; i++) {
        patch = &water->patches[i];
        if (patch->area == area && x >= patch->x1 && x <= patch->x2 && z >= patch->z1 && z <= patch->z2) {
            x = dsMul(x, POINT_OF) >> 12;
            z = dsMul(z, POINT_OF) >> 12;
            *height = dsMul(water->height, HeightAt(water, x + FAR_POINTS, z + FAR_POINTS) + patch->top);
            return;
        }
    }
}

/* the height at a place, between those of the four corners of a square from there on; none where there is no water or
 * where it lies above the limit */
fx32 dsWaterHeight(fx32 x, fx32 z, fx32 none, fx32 limit) {
    const DsWater *water;
    fx32 height[4];
    s32 area[4];
    s32 found;
    s32 corners;
    s32 i;
    s32 j;
    fx32 back;
    fx32 front;

    water = WaterOf();
    if (water == NULL) {
        return none;
    }
    found = 0;
    for (i = 0; i < 4; i++) {
        area[i] = -1;
    }
    for (i = 0; i < 4; i++) {
        height[i] = none;
        if (found & 1 << i) {
            continue;
        }
        j = AreaAt(x + (i >> 1) * CORNER_STEP, z + (i & 1) * CORNER_STEP);
        if (j < 0) {
            continue;
        }
        area[i] = j;
        if (i < 3) {
            corners = CornersIn(&gDsGround->areas[j], x, x + CORNER_STEP, z, z + CORNER_STEP);
            for (j = i + 1; j < 4; j++) {
                if (corners & 1 << j) {
                    area[j] = area[i];
                }
            }
            found |= corners;
        }
    }
    for (i = 0; i < 4; i++) {
        if (area[i] >= 0) {
            PatchHeight(water, area[i], x + (i >> 1) * CORNER_STEP, z + (i & 1) * CORNER_STEP, &height[i]);
        }
        if (limit != FX_MOST && height[i] > limit) {
            height[i] = none;
        }
    }
    if (height[0] == height[1] && height[0] == height[2] && height[0] == height[3]) {
        return height[0];
    }
    x = dsMul(POINTS_IN_ONE, x % CORNER_STEP);
    z = dsMul(POINTS_IN_ONE, z % CORNER_STEP);
    if (x < 0) {
        x += FX_ONE;
    }
    if (z < 0) {
        z += FX_ONE;
    }
    if (height[0] == none) {
        height[0] = height[2];
    }
    if (height[2] == none) {
        height[2] = height[0];
    }
    back = dsLerp(height[0], height[2], x);
    if (height[1] == none) {
        height[1] = height[3];
    }
    if (height[3] == none) {
        height[3] = height[1];
    }
    front = dsLerp(height[1], height[3], x);
    if (back == none) {
        back = front;
    }
    if (front == none) {
        front = back;
    }
    return dsLerp(back, front, z);
}

/* the same in this game's units. FALSE: there is none */
s32 dsWaterAt(f32 x, f32 z, f32 *y) {
    fx32 height;

    height = dsWaterHeight(x * UNIT, z * UNIT, DS_NO_WATER, FX_MOST);
    if (height == DS_NO_WATER) {
        return FALSE;
    }
    *y = (f32) height / UNIT;
    return TRUE;
}

/* ---- the picture ---- */

/* two triangles of a square, whose corners are the vertices first and first + 1 at x1, first + 2 and first + 3 at x2.
 * The picture lies on it once for each point; way: from which corner it is halved */
static void SquareSet(Triangle *pair, s32 first, s32 x1, s32 x2, s32 depth, s32 way, s32 side) {
    static const u8 sCorners[2][6] = { { 0, 1, 2, 2, 1, 3 }, { 0, 1, 3, 0, 3, 2 } };
    const u8 *corner;
    s32 i;

    side *= TEXEL;
    for (i = 0; i < 2; i++) {
        corner = &sCorners[way][i * 3];
        pair[i].vi.s.flags = BOTH_SIDES;
        pair[i].vi.s.vi0 = first + corner[0];
        pair[i].vi.s.vi1 = first + corner[1];
        pair[i].vi.s.vi2 = first + corner[2];
        pair[i].u0 = (corner[0] & 2 ? x2 : x1) * side;
        pair[i].v0 = (corner[0] & 1 ? depth : 0) * side;
        pair[i].u1 = (corner[1] & 2 ? x2 : x1) * side;
        pair[i].v1 = (corner[1] & 1 ? depth : 0) * side;
        pair[i].u2 = (corner[2] & 2 ? x2 : x1) * side;
        pair[i].v2 = (corner[2] & 1 ? depth : 0) * side;
    }
}

static void TrianglesMake(const DsWater *water) {
    s32 i;

    for (i = 0; i < SQUARES; i++) {
        SquareSet(&sTriangles[0][i * 2], i * 2, i, i + 1, 1, 0, water->pictureSide);
        SquareSet(&sTriangles[1][i * 2], i * 2, i, i + 1, 1, 1, water->pictureSide);
    }
    for (i = 0; i < water->patchCount; i++) {
        SquareSet(sFlat[i], 0, 0, water->patches[i].width - 1, water->patches[i].depth - 1, 0, water->pictureSide);
    }
}

/* in which block of the model each patch is: the middle of a triangle of it tells */
static void BlocksFind(const DsWater *water) {
    const TriangleBatch *batch;
    const LevelBlock *block;
    const Vertex *vertices;
    const u8 *corners;
    s32 number;
    s32 i;
    s32 j;
    s32 k;
    f32 x;
    f32 z;

    for (number = 0; number < gLevelModel->blockCount; number++) {
        block = &gLevelModel->blocks[number];
        for (i = 0; i < block->batchCount; i++) {
            batch = &block->batches[i];
            if ((batch->flags & (BATCH_WATER | BATCH_HIDDEN)) != (BATCH_WATER | BATCH_HIDDEN)) {
                continue;
            }
            vertices = &block->vertices[batch->vertexStart];
            for (j = batch->triangleStart; j < batch[1].triangleStart; j++) {
                corners = block->triangles[j].vi.v;
                x = (vertices[corners[1]].x + vertices[corners[2]].x + vertices[corners[3]].x) / 3.0f;
                z = (vertices[corners[1]].z + vertices[corners[2]].z + vertices[corners[3]].z) / 3.0f;
                for (k = 0; k < water->patchCount; k++) {
                    if (x >= water->patches[k].x1 && x <= water->patches[k].x2 && z >= water->patches[k].z1
                        && z <= water->patches[k].z2) {
                        sBlocks[k] = number;
                    }
                }
            }
        }
    }
}

/* a new level: its ground and its model are there */
void dsWaterLoad(void) {
    const DsWater *water;
    s32 width;
    s32 i;

    memset(&sWater, 0, sizeof(sWater));
    sWater.pictureStep = 1;
    water = WaterOf();
    if (water == NULL) {
        return;
    }
    sWater.random = (DsRandom) { 0x03F1A78B2F45D307ULL, 0x5D588B656C078965ULL, 0x269EC3ULL };
    StepMake(water);
    TrianglesMake(water);
    BlocksFind(water);
    sPointCount = 0;
    for (i = 0; i < water->patchCount; i++) {
        sPointCount += water->patches[i].width * water->patches[i].depth * 2;
    }
    sVertices = memAllocSafe(2 * VIEWS * sPointCount * sizeof(Vertex), POOL_COLOUR);
    for (i = 0; i < water->pictureCount; i++) {
        sPictures[i] = textureLoad((water->pictures + i) | ID_2D);
    }
}

void dsWaterFree(void) {
    const DsWater *water;
    s32 i;

    water = WaterOf();
    if (water == NULL || sVertices == NULL) {
        return;
    }
    memFree(sVertices);
    sVertices = NULL;
    for (i = 0; i < water->pictureCount; i++) {
        textureFree(sPictures[i]);
    }
}

/* the light by the height, seven steps to both sides */
static u8 LightOf(s32 height) {
    return (LIGHT + dsClamp(dsMul(height << 2, LIGHT_STEPS), -LIGHT_STEPS, LIGHT_STEPS)) * 255 / 31;
}

/* a height as it is seen from away, squared */
static s32 Faded(s32 height, fx32 away) {
    if (away <= FULL_WITHIN) {
        return height;
    }
    return away < NONE_FROM ? dsMul(height, MAX(FX_ONE - dsMul(away, FLATTER), 0)) : 0;
}

/* 0: too far away, one flat square; else which way the squares of the field are halved */
static s32 CutOf(const DsPatch *patch, const DsVec *eye) {
    fx32 x1;
    fx32 x2;
    fx32 z1;
    fx32 z2;

    x1 = patch->x1 * UNIT;
    z1 = patch->z1 * UNIT;
    x2 = x1 + patch->width * CORNER_STEP;
    z2 = z1 + patch->depth * CORNER_STEP;
    if (MAX(MAX(x1 - eye->x, eye->x - x2), MAX(z1 - eye->z, eye->z - z2)) > FLAT_FROM) {
        return 0;
    }
    return MAX(dsAbs(x1 - eye->x), dsAbs(eye->x - x2)) > MAX(dsAbs(z1 - eye->z), dsAbs(eye->z - z2)) ? 2 : 1;
}

/* a point of a patch as the eye sees it */
static Vertex VertexAt(const DsWater *water, const DsPatch *patch, const DsVec *eye, s32 x, s32 z) {
    fx32 toX;
    fx32 toZ;
    s32 height;
    u8 light;

    toX = eye->x - patch->x1 * UNIT - x * CORNER_STEP;
    toZ = eye->z - patch->z1 * UNIT - z * CORNER_STEP;
    height = HeightAt(water, patch->x1 / POINT_STEP + FAR_POINTS + x, patch->z1 / POINT_STEP + FAR_POINTS + z);
    height = Faded(height, dsMul(toZ, toZ) + dsMul(toX, toX));
    light = LightOf(height);
    return (Vertex) { x * POINT_STEP, height, z * POINT_STEP, light, light, light, 255 };
}

/* Entry: the display list and the matrices, the camera, for each block whether it is drawn */
void dsWaterDraw(Gfx **dList, Mtx **mtx, s32 view, const u8 *drawn) {
    const DsWater *water;
    const DsPatch *patch;
    Transform trans;
    Vertex *vertex;
    DsVec eye;
    s32 squares;
    s32 cut;
    s32 i;
    s32 x;
    s32 z;

    water = WaterOf();
    if (water == NULL) {
        return;
    }
    eye = (DsVec) { gTrackCamera->trans.x * UNIT, 0, gTrackCamera->trans.z * UNIT };
    vertex = &sVertices[(gTrackBuffer * VIEWS + view % VIEWS) * sPointCount];
    drawReset(dList);
    gDPSetPrimColor((*dList)++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor((*dList)++, 255, 255, 255, 0);
    textureSet(dList, sPictures[sWater.picture], WATER_DRAW);
    memset(&trans, 0, sizeof(trans));
    trans.scale = 1.0f;
    for (i = 0; i < water->patchCount; i++) {
        patch = &water->patches[i];
        if (!drawn[sBlocks[i] + 1]) {
            continue;
        }
        cut = CutOf(patch, &eye);
        trans.x = patch->x1;
        trans.y = (f32) dsMul(water->height, patch->top) / UNIT;
        trans.z = patch->z1;
        gxKey((*dList)++, patch, 0, view << 8 | cut);
        matrixPush(dList, mtx, &trans, (f32) water->height / FX_ONE / UNIT, 0.0f);
        if (cut == 0) {
            for (x = 0; x < 4; x++) {
                vertex[x] = (Vertex) { (x >> 1) * (patch->width - 1) * POINT_STEP, 0, (x & 1) * (patch->depth - 1) * POINT_STEP,
                                       LightOf(0), LightOf(0), LightOf(0), 255 };
            }
            gSPVertices((*dList)++, vertex, 4);
            gSPTriangles((*dList)++, sFlat[i], 2, 1);
            vertex += 4;
        }
        for (z = 0; z < patch->depth - 1 && cut != 0; z++) {
            for (x = 0; x < patch->width; x++) {
                vertex[x * 2] = VertexAt(water, patch, &eye, x, z);
                vertex[x * 2 + 1] = VertexAt(water, patch, &eye, x, z + 1);
            }
            for (x = 0; x < patch->width - 1; x += SQUARES) {
                squares = MIN(SQUARES, patch->width - 1 - x);
                gSPVertices((*dList)++, &vertex[x * 2], squares * 2 + 2);
                gSPTriangles((*dList)++, sTriangles[cut - 1], squares * 2, 1);
            }
            vertex += patch->width * 2;
        }
        matrixPop(dList);
    }
}
