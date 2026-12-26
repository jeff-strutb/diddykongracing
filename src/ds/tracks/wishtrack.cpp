/* wishtrack.cpp: a track that the player has drawn, made into a real one: the packed drawing becomes a ring of
   six-sided pieces with slopes, the pieces are put together to a course file from a file of models, everything that
   stands on it is placed, and the drawing itself becomes the map on the lower screen. */
#include "ds.h"
#include "nitro.h"
#include "coursemap.h"

extern "C" {

#define WISH_PIECES_MOST 85
#define WISH_MODELS 27                          /* pieces with their slopes, each also the other way round */
#define WISH_CLOUDS_MOST 20
#define WISH_STARTS 8
#define WISH_HEAP 0x29
#define WISH_PIECE_FILE 0x851                   /* the models of the pieces, a course file with a block for each */
#define WISH_CLEAR 0x2B26                       /* the colour of the map where there is no track */
#define WISH_SEED 0x2F45D307
#define WISH_ALIGN(x) (((x) + 3) & ~3)

/* what the numbers in a level's file stand for */
#define KIND_PATH_NODE 0x37
#define KIND_MAP_CORNER 0x6B
#define KIND_START 0xC1
#define KIND_WISH_CLOUD 0x15D
#define KIND_WISH_GATE 0x15E
#define KIND_PATH_MARK 0x6D
#define KIND_WISH_TREE 0x9A

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct { s32 x, y; } HexCell;

/* the ring of pieces; in cells, x and z three quarters of one and one apart */
typedef struct { Vec pos; s32 piece; } WishPiece;               /* 10; the lowest bit: gone through the other way */
typedef struct {
    s32 count;                                  /* 0 */
    fx32 slope;                                 /* 4: how much of it goes up and down, 0 to 1 */
    WishPiece pieces[WISH_PIECES_MOST];         /* 8 */
} WishCourse;                                   /* 558 */

typedef struct { s32 piece; s16 model; s16 mirror; } WishModel;         /* mirror: 1 across x, 2 across z */
/* the places along the way through a model, as numbers of points in the file of models */
typedef struct { s8 model; s8 way[3]; s8 starts[8]; } WishWay;          /* C */

/* a course file, see trackfile.h; everything counts from the start of the file or of the block */
typedef struct {
    s32 count;                                  /* 00: blocks */
    s32 blocks;                                 /* 04: the table of their places */
    u8 pad08[8];
    s32 seen;                                   /* 10: a row of bits for each block: which are seen from it */
    s32 seenSize;                               /* 14 */
    s32 textures;                               /* 18 */
    s32 texturePack;                            /* 1C */
    s32 tree;                                   /* 20 */
    u8 pad24[4];
    s32 points;                                 /* 28: loose points; see WishWay */
    fx32 lowest, highest;                       /* 2C, 30 */
    u8 pad34[4];
} WishGround;                                   /* 38 */
typedef struct {
    s16 texture;
    s16 normal[3];
    u32 corners, uvs, colours;
} WishTriangle;                                 /* 14 */
typedef struct {
    u32 blockFlags;                             /* 00 */
    u16 batches;                                /* 04: kinds of triangles; the first of them at 6C */
    u16 positionCount;                          /* 06 */
    u16 uvCount;                                /* 08 */
    u16 colourCount;                            /* 0A */
    s32 triangles;                              /* 0C */
    s32 cells;                                  /* 10: for each triangle the cells of the block it touches */
    s32 positions;                              /* 14 */
    s32 uvs;                                    /* 18 */
    s32 colours;                                /* 1C */
    s32 list;                                   /* 20 */
    Vec origin;                                 /* 24 */
    Vec move;                                   /* 30: the same in the units of the points */
    Vec min, size;                              /* 3C, 48 */
    Vec boxMin, boxSize;                        /* 54, 60 */
    u16 firstTriangle;                          /* 6C */
    u16 triangleCount;                          /* 6E */
    u32 flags;                                  /* 70 */
    u32 cellsTouched;                           /* 74: of all triangles together */
} WishBlock;                                    /* 78 */

/* the things that stand on a course, as its file has them. link: where its links are; range: how near the player must be,
   1 not made by the spawner; group: 0, or made only when that is called */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; } WishThing;            /* 14, all start so */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; s32 number; fx32 angle; } WishStart;            /* 1C */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; fx32 angle; } WishGate;                         /* 18 */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; MapPoint unset; s32 mapX, mapY; } WishCorner;     /* 24; see MapPlace in coursemap.cpp */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; fx32 angle; BOOL first; } WishNode;             /* 1C */
typedef struct { s16 kind; u16 link; s16 range; s16 group; Vec pos; s32 way; fx32 size; s32 choice; u8 speed; } WishMark;          /* 24 */
typedef struct { s16 prevCount, nextCount; s32 to[4]; } WishNodeLink;  /* 14: the node before, the next, two marks */
typedef struct { s16 prevCount, nextCount; s32 to; } WishMarkLink;     /* 8 */
typedef struct { s32 count; u8 things[4]; } WishPlacements;

/* what the race takes over */
typedef struct {
    WishGround *ground;                         /* 00 */
    WishPlacements *placements;                 /* 04 */
    BackdropInfo map;                           /* 08 */
} WishTrack;                                    /* 70 */

extern const WishWay wishWays[14];
extern const WishModel wishModels[WISH_MODELS];
extern const s32 wishSceneryKinds[5];             /* the kinds of scenery */
extern u8 gGameRules;

s32 divideS32(s32 a, s32 b);
BOOL playersAreMany(void);
void vecScale(fx32 s, const Vec *v, Vec *out);
fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
fx32 vecDistanceSquaredFlat(const Vec *a, const Vec *b);                 /* the same seen from above */
fx32 fxAtan2(fx32 y, fx32 x);
u32 areaTriangleCells(WishBlock *block, WishTriangle *triangle, const Vec16 *positions);
void trackTriangleTurn(WishTriangle *triangle);
void trackTriangleSetNormal(WishTriangle *triangle, Vec16 *positions);
void trackBlockSetBox(WishBlock *block);
WishBlock *trackFileGetBlock(WishGround *ground, s32 number);
u8 *trackBlockGetUvs(WishBlock *block);
u8 *trackBlockGetColours(WishBlock *block);
void *trackFileGetTextures(WishGround *ground);
const Vec *trackFileGetPoint(WishGround *ground, s32 number);
s32 netSessionCountOthers(void);
void *assetGet(s32 file);
s32 fxWrap(s32 x, s32 from, s32 to);
void mtx43MakeAt(Mtx43 *m, fx32 x, fx32 y, fx32 z);
s32 textureSetBytes(void *textures);
s32 bitsRead(const u8 *bits, s32 at, s32 count, s32 how);
void *heapAlloc(u32 size, s32 heap);
void heapFree(void *memory);
void *heapResize(void *memory, u32 size, s32 a);
u32 heapGetLargest(s32 heap);
void *objectNewTagged(u32 size, s32 heap);
void *arrayNewTagged(u32 size, s32 heap);
void objectFree(void *memory);
void arrayFree(void *memory);
s32 hexPiece(s32 from, s32 to);
s32 hexOpposite(s32 direction);
BOOL hexBlockIsMarked(s32 piece);
void hexCellCentre(s32 x, s32 y, fx32 *outX, fx32 *outY);
BOOL hexUnpackPieces(const u8 *drawing, s32 *pieces);
BOOL hexUnpackCells(const u8 *drawing, HexCell *cells);
void *hexCanvasInit(void *canvas, u16 *pixels, s32 width, s32 height, s32 boxWidth, s32 boxHeight, s32 left, s32 top);
void hexCanvasPlace(void *canvas, s32 x, s32 y, s32 *outX, s32 *outY);
void hexCanvasDrawPiece(void *canvas, s32 x, s32 y, s32 piece, fx32 part);
void hexCanvasFill(void *canvas, u32 colour);
void hexCanvasOutline(void *canvas, void **outTiles, void **outBlocks, void **outMap, void **outPalette, u32 colour);
void backdropLoad(s32 id, BackdropInfo *out);

BOOL wishIsTaken(WishCourse *course, const Vec *at, fx32 reach);
BOOL wishFindBeside(WishCourse *course, s32 piece, const Vec *used, s32 usedCount, Vec *out);
void wishBlockGetPos(WishGround *ground, WishBlock *block, Vec *out);
fx32 wishPieceAngle(s32 piece);
s32 wishCountSlopes(WishCourse *course, s32 from);
fx32 wishSlopeChance(WishCourse *course, fx32 up, s32 at, fx32 height);
BOOL wishChooseHeights(WishCourse *course);
void wishPieceGetModel(s32 piece, s32 *model, Mtx43 *mirror);
const WishWay *wishPieceGetWay(s32 piece);
void wishPieceGetPoint(s32 piece, s32 point, const Vec *pos, Vec *out);
void wishPointsMirror(WishBlock *block, Vec16 *points, s32 count, const Mtx43 *mirror);
void wishTrianglesMirror(WishTriangle *triangles, Vec16 *positions, s32 count, const Mtx43 *mirror);
WishGround *wishGroundMake(WishCourse *course);
BOOL wishCourseUnpack(const u8 *drawing, WishCourse *course);
void wishDirectionStep(s32 direction, fx32 *x, fx32 *z);
s32 wishPieceUp(s32 piece);
s32 wishPieceDown(s32 piece);
BOOL wishPieceCanSlope(s32 piece);

/* the upper half of a 64 bit random number, times a limit */
#define WISH_STEP(random) ((random) = (random) * 0x5D588B656C078965LL + 0x269EC3)
#define WISH_BELOW(random, limit) ((u32) ((s64) ((random) >> 32) * (limit) >> 32))

static inline s32 wishAbs(s32 x) { s32 s = x >> 31; return (x ^ s) - s; }
static inline s32 wishWrap(s32 x, s32 low, s32 high) {
    s32 range = high - low + 1;
    while (x > high)
        x -= range;
    return x;
}
static inline void wishVecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @draft ov0:020F45FC ds wishTrackMake
   from the packed drawing to a course, its placements and its map. The sum of the first four bytes begins the random
   numbers, so a drawing always gives the same track. The third point of three pieces is taken where the second piece
   lies, and more scenery may be written than was counted; both are mistakes of the game, the second is written over by
   what comes behind it */
BOOL wishTrackMake(const u8 *drawing, WishTrack *out) {
    WishCourse course;
    s32 shapes[WISH_PIECES_MOST];
    HexCell cells[WISH_PIECES_MOST];
    Vec used[WISH_CLOUDS_MOST];
    Vec ways[7];
    HexCell corners[2];
    s32 far[2];
    s32 x, y;
    void *tiles, *map, *blocks, *palette;
    WishGround *ground;
    u16 *pixels;
    s32 farthest;
    WishNode *nodes;
    WishMark *marks;
    WishThing *clouds, *scenery;
    s32 groups, sceneryCount, nodeCount;
    s32 cloudSize, scenerySize, nodeSize;
    u32 thingSize, linkSize;
    u8 *file;
    s32 at;
    const WishWay *way;
    u64 random;
    u32 seed = 0;

    for (u32 i = 0; i < 4; i++)
        seed += drawing[i];
    if (seed == 0)
        seed = WISH_SEED;
    random = seed;
    if (!wishCourseUnpack(drawing, &course))
        return FALSE;

    /* the map */
    pixels = (u16 *) arrayNewTagged(0xA8 * 0x9C * 2, WISH_HEAP);
    void *canvas = objectNewTagged(0x220, WISH_HEAP);
    if (canvas)
        canvas = hexCanvasInit(canvas, pixels, 0xA8, 0x9C, 0xA8, 0x9C, 0x10, 0xA);
    hexCanvasFill(canvas, WISH_CLEAR);
    hexUnpackPieces(drawing, shapes);
    hexUnpackCells(drawing, cells);
    for (s32 i = 0; i < course.count; i++) {
        s32 shape = shapes[i];
        shape >>= 1;
        hexCanvasDrawPiece(canvas, cells[i].x, cells[i].y, shape, FX_ONE);
    }

    /* two pieces far from each other tell how the map lies on the course */
    far[0] = 0;
    far[1] = course.count - 1;
    hexCanvasPlace(canvas, cells[far[0]].x, cells[far[0]].y, &corners[0].x, &corners[0].y);
    u32 most = 0;
    farthest = 0;
    for (s32 i = 1; i < course.count; i++) {
        hexCanvasPlace(canvas, cells[i].x, cells[i].y, &x, &y);
        u32 area = wishAbs(x - corners[0].x) * wishAbs(y - corners[0].y);
        if (area > most) {
            most = area;
            farthest = i;
        }
    }
    far[1] = farthest;
    hexCanvasPlace(canvas, cells[far[1]].x, cells[far[1]].y, &corners[1].x, &corners[1].y);
    corners[0].x += 8;
    corners[0].y += 5;
    corners[1].x += 8;
    corners[1].y += 5;
    hexCanvasOutline(canvas, &tiles, &blocks, &map, &palette, WISH_CLEAR);
    MI_CpuCopy8((u8 *) assetGet(0x11FF) + 0x1C0, (u8 *) palette + 0x1C0, 0x40);
    backdropLoad(0x5B, &out->map);
    out->map.palette = palette;
    out->map.layers[2].tiles = tiles;
    out->map.layers[2].screen = blocks;
    out->map.layers[2].map = map;
    out->map.layers[2].x = -0x4A;
    out->map.layers[2].y = -0x16;
    objectFree(canvas);
    arrayFree(pixels);

    /* how many of everything there will be */
    ground = wishGroundMake(&course);
    nodeCount = course.count * 3;
    s32 markCount = course.count * 6;
    s32 cloudCount = MIN(divideS32(course.count, 2), WISH_CLOUDS_MOST);
    if (playersAreMany() && netSessionCountOthers() > 5 && cloudCount > 10)
        cloudCount = 10;
    groups = fxWrap(5 - divideS32(WISH_PIECES_MOST - course.count, 30), 1, 5);
    if (playersAreMany() && !gGameRules)
        sceneryCount = 0;
    else
        sceneryCount = groups * 3;
    cloudSize = cloudCount * sizeof(WishThing);
    scenerySize = sceneryCount * sizeof(WishThing);
    nodeSize = nodeCount * sizeof(WishNode);
    s32 pathSize = nodeSize + markCount * sizeof(WishMark) + WISH_STARTS * sizeof(WishStart) + 2 * sizeof(WishCorner);
    s32 gateSize = cloudSize + pathSize + sizeof(WishGate);
    thingSize = scenerySize + gateSize;
    linkSize = nodeCount * sizeof(WishNodeLink);
    file = (u8 *) heapAlloc(thingSize + 4 + (linkSize + markCount * sizeof(WishMarkLink)), WISH_HEAP);
    at = 0;
    s32 pathThings = nodeCount + markCount + WISH_STARTS + 2;
    s32 gateThings = cloudCount + pathThings + 1;
    ((WishPlacements *) file)->count = sceneryCount + gateThings;

    /* the eight starts */
    s32 shape = shapes[0];
    s32 forward = shape;
    forward &= ~1;
    way = wishPieceGetWay(forward);
    WishBlock *block = trackFileGetBlock(ground, 0);
    fx32 angle = wishPieceAngle(shape);
    Vec origin;
    wishBlockGetPos(ground, block, &origin);
    WishStart *starts = (WishStart *) (file + 4);
    for (s32 i = 0; i < WISH_STARTS; i++) {
        Vec pos;
        wishPieceGetPoint(forward, way->starts[i], &origin, &pos);
        starts[i].kind = KIND_START;
        starts[i].link = 0;
        starts[i].number = i;
        starts[i].group = 0;
        starts[i].range = 1;
        starts[i].pos.x = pos.x;
        starts[i].pos.y = pos.y + 0x800;
        starts[i].pos.z = pos.z;
        starts[i].angle = angle;
    }

    /* the two places that are known on the map and on the course */
    WishCorner *corner = (WishCorner *) (file + 4 + WISH_STARTS * sizeof(WishStart));
    for (s32 i = 0; i < 2; i++) {
        Vec pos;
        wishBlockGetPos(ground, trackFileGetBlock(ground, far[i]), &pos);
        corner->kind = KIND_MAP_CORNER;
        corner->link = 0;
        corner->group = 0;
        corner->pos.x = pos.x;
        corner->pos.y = pos.y;
        corner->pos.z = pos.z;
        corner->mapX = corners[i].x + 0x4A;
        corner->mapY = corners[i].y + 0x16;
        corner->range = 1;
        corner++;
    }
    at += 4 + WISH_STARTS * sizeof(WishStart) + 2 * sizeof(WishCorner);

    /* clouds beside the track; those without a place stay at none */
    clouds = (WishThing *) (file + at);
    s32 step = divideS32(course.count, cloudCount);
    if (step <= 1)
        step = 1;
    s32 usedCount = 0;
    s32 done = 0;
    for (s32 piece = 0; done < cloudCount && piece < course.count; piece += step, done++) {
        WishThing *cloud = &clouds[done];
        Vec pos;
        if (wishFindBeside(&course, piece, used, usedCount, &pos)) {
            used[usedCount++] = pos;
            pos.x = FX_MulFunc(pos.x, 0x14000);
            pos.y = FX_MulFunc(pos.y, 0x7000);
            pos.z = FX_MulFunc(pos.z, 0x1151F);
            cloud->kind = KIND_WISH_CLOUD;
            cloud->link = 0;
            cloud->group = 0;
            cloud->range = 2;
            cloud->pos.x = pos.x;
            cloud->pos.y = pos.y;
            cloud->pos.z = pos.z;
        } else {
            cloud->kind = KIND_WISH_CLOUD;
            cloud->link = 0;
            cloud->group = 0;
            cloud->range = 1;
        }
    }
    for (; done < cloudCount; done++) {
        clouds[done].kind = KIND_WISH_CLOUD;
        clouds[done].link = 0;
        clouds[done].group = 0;
        clouds[done].range = 1;
    }
    at += cloudSize;

    /* scenery in threes: on the left, on the right and in the middle of the track */
    scenery = (WishThing *) (file + at);
    s32 apart = divideS32(course.count - 2, groups);
    if (apart <= 1)
        apart = 1;
    s32 placed = 0;
    for (s32 i = 0; i < sceneryCount; i++) {
        Vec here, next, from, to, along, up, side, pos;
        s32 piece = i * apart + 1;
        if (piece >= course.count - 1)
            break;
        WishBlock *hereBlock = trackFileGetBlock(ground, piece);
        WishBlock *nextBlock = trackFileGetBlock(ground, piece + 1);
        s32 hereShape = course.pieces[piece].piece * 2;
        s32 nextShape = course.pieces[piece + 1].piece * 2;
        const WishWay *hereWay = wishPieceGetWay(hereShape);
        const WishWay *nextWay = wishPieceGetWay(nextShape);
        wishBlockGetPos(ground, hereBlock, &here);
        wishBlockGetPos(ground, nextBlock, &next);
        wishPieceGetPoint(hereShape, hereWay->way[1], &here, &from);
        wishPieceGetPoint(nextShape, nextWay->way[1], &next, &to);
        up.x = 0;
        up.y = FX_ONE;
        up.z = 0;
        VEC_Subtract(&to, &from, &along);
        VEC_CrossProduct(&along, &up, &side);
        VEC_Normalize(&side, &side);
        VEC_CrossProduct(&side, &along, &up);
        VEC_Normalize(&up, &up);

        WishThing *thing = &scenery[placed];
        VEC_MultAdd(-0x14CD, &side, &from, &pos);
        VEC_MultAdd(0x333, &up, &pos, &pos);
        WISH_STEP(random);
        thing[0].kind = wishSceneryKinds[WISH_BELOW(random, 5)];
        thing[0].link = 0;
        thing[0].group = 0;
        thing[0].range = 2;
        thing[0].pos.x = pos.x;
        thing[0].pos.y = pos.y;
        thing[0].pos.z = pos.z;

        VEC_MultAdd(0x14CD, &side, &from, &pos);
        VEC_MultAdd(0x333, &up, &pos, &pos);
        WISH_STEP(random);
        thing[1].kind = wishSceneryKinds[WISH_BELOW(random, 5)];
        thing[1].link = 0;
        thing[1].group = 0;
        thing[1].range = 2;
        thing[1].pos.x = pos.x;
        thing[1].pos.y = pos.y;
        thing[1].pos.z = pos.z;

        pos = from;
        VEC_MultAdd(0x333, &up, &pos, &pos);
        WISH_STEP(random);
        thing[2].kind = wishSceneryKinds[WISH_BELOW(random, 5)];
        thing[2].link = 0;
        thing[2].group = 0;
        thing[2].range = 2;
        thing[2].pos.x = pos.x;
        thing[2].pos.y = pos.y;
        thing[2].pos.z = pos.z;

        placed += 3;
    }
    for (; placed < sceneryCount; placed++) {
        scenery[placed].kind = KIND_WISH_TREE;
        scenery[placed].link = 0;
        scenery[placed].group = 0;
        scenery[placed].range = 1;
    }
    at += scenerySize;

    /* the gate, at the end of the first piece that touches the second */
    {
        WishGate *gate = (WishGate *) (file + at);
        WishBlock *firstBlock = trackFileGetBlock(ground, 0);
        WishBlock *secondBlock = trackFileGetBlock(ground, 1);
        s32 firstShape = course.pieces[0].piece * 2;
        s32 secondShape = course.pieces[1].piece * 2;
        const WishWay *firstWay = wishPieceGetWay(firstShape);
        const WishWay *secondWay = wishPieceGetWay(secondShape);
        Vec first, second;
        wishBlockGetPos(ground, firstBlock, &first);
        wishBlockGetPos(ground, secondBlock, &second);
        wishPieceGetPoint(firstShape, firstWay->way[0], &first, &ways[0]);
        wishPieceGetPoint(firstShape, firstWay->way[2], &first, &ways[1]);
        wishPieceGetPoint(secondShape, secondWay->way[1], &second, &ways[2]);
        if (vecDistanceSquared(&ways[0], &ways[2]) > vecDistanceSquared(&ways[1], &ways[2]))
            ways[0] = ways[1];
        gate->kind = KIND_WISH_GATE;
        gate->link = 0;
        gate->group = 0;
        gate->range = 2;
        gate->pos.x = ways[0].x;
        gate->pos.y = ways[0].y;
        gate->pos.z = ways[0].z;
        gate->angle = wishPieceAngle(shapes[0]);
    }

    /* the path through the middle, three nodes to a piece, and two marks to each node; links count from file + 4 */
    s32 nodeAt = at + sizeof(WishGate) - 4;
    s32 markAt = nodeAt + nodeSize;
    u32 markLinkAt = thingSize + linkSize;
    at += sizeof(WishGate);
    nodes = (WishNode *) (file + at);
    marks = (WishMark *) ((u8 *) nodes + nodeSize);
    for (s32 piece = 0; piece < course.count; piece++) {
        Vec here, next, after;
        s32 nextPiece = wishWrap(piece + 1, 0, course.count - 1);
        s32 afterPiece = wishWrap(nextPiece + 1, 0, course.count - 1);
        s32 hereShape = course.pieces[piece].piece * 2;
        s32 nextShape = course.pieces[nextPiece].piece * 2;
        s32 afterShape = course.pieces[afterPiece].piece * 2;
        const WishWay *hereWay = wishPieceGetWay(hereShape);
        const WishWay *nextWay = wishPieceGetWay(nextShape);
        const WishWay *afterWay = wishPieceGetWay(afterShape);
        WishBlock *hereBlock = trackFileGetBlock(ground, piece);
        WishBlock *nextBlock = trackFileGetBlock(ground, nextPiece);
        trackFileGetBlock(ground, afterPiece);
        wishBlockGetPos(ground, hereBlock, &here);
        wishBlockGetPos(ground, nextBlock, &next);
        wishBlockGetPos(ground, nextBlock, &after);
        wishPieceGetPoint(hereShape, hereWay->way[0], &here, &ways[0]);
        wishPieceGetPoint(hereShape, hereWay->way[1], &here, &ways[1]);
        wishPieceGetPoint(hereShape, hereWay->way[2], &here, &ways[2]);
        wishPieceGetPoint(nextShape, nextWay->way[0], &next, &ways[3]);
        wishPieceGetPoint(nextShape, nextWay->way[1], &next, &ways[4]);
        wishPieceGetPoint(nextShape, nextWay->way[2], &next, &ways[5]);
        wishPieceGetPoint(afterShape, afterWay->way[1], &after, &ways[6]);
        /* a model does not know which way it is gone through: the ends that touch belong beside each other */
        if (vecDistanceSquared(&ways[0], &ways[4]) < vecDistanceSquared(&ways[2], &ways[4])) {
            fx32 x = ways[0].x, y = ways[0].y, z = ways[0].z;
            ways[0].x = ways[2].x;
            ways[0].y = ways[2].y;
            ways[0].z = ways[2].z;
            ways[2].x = x;
            ways[2].y = y;
            ways[2].z = z;
        }
        if (vecDistanceSquared(&ways[3], &ways[6]) < vecDistanceSquared(&ways[5], &ways[6])) {
            fx32 x = ways[3].x, y = ways[3].y, z = ways[3].z;
            ways[3].x = ways[5].x;
            ways[3].y = ways[5].y;
            ways[3].z = ways[5].z;
            ways[5].x = x;
            ways[5].y = y;
            ways[5].z = z;
        }
        for (s32 i = 0; i < 3; i++) {
            s32 number = i + piece * 3;
            WishNode *node = &nodes[number];
            node->kind = KIND_PATH_NODE;
            node->range = 1;
            node->pos.x = ways[i].x;
            node->pos.y = ways[i].y;
            node->pos.z = ways[i].z;
            node->first = number == 2;
            node->angle = fxAtan2(ways[i + 1].z - ways[i].z, ways[i].x - ways[i + 1].x) + 0x40000;
            node->link = thingSize + number * sizeof(WishNodeLink);
            WishNodeLink *link = (WishNodeLink *) (file + 4 + node->link);
            link->prevCount = 1;
            link->nextCount = 3;
            s32 other = number - 1;
            if (other < 0)
                other += nodeCount;
            link->to[0] = nodeAt + other * sizeof(WishNode);
            other = number + 1;
            if (other >= nodeCount)
                other = 0;
            link->to[1] = nodeAt + other * sizeof(WishNode);
            link->to[2] = markAt + number * 2 * sizeof(WishMark);
            link->to[3] = markAt + (number * 2 + 1) * sizeof(WishMark);

            Vec middle;
            VEC_Add(&ways[i], &ways[i + 1], &middle);
            vecScale(0x800, &middle, &middle);
            WishMark *mark = &marks[number * 2];
            mark->kind = KIND_PATH_MARK;
            mark->range = 1;
            mark->group = 0;
            mark->pos.x = middle.x;
            mark->pos.y = middle.y;
            mark->pos.z = middle.z;
            mark->way = 0;
            mark->size = 0;
            mark->speed = 0xFF;
            mark->choice = 0;
            mark->link = markLinkAt + number * 2 * sizeof(WishMarkLink);
            WishMarkLink *markLink = (WishMarkLink *) (file + 4 + mark->link);
            markLink->prevCount = 1;
            markLink->nextCount = 0;
            markLink->to = nodeAt + number * sizeof(WishNode);

            mark = &marks[number * 2 + 1];
            mark->kind = KIND_PATH_MARK;
            mark->range = 1;
            mark->group = 0;
            mark->pos.x = middle.x;
            mark->pos.y = middle.y + 0x4000;
            mark->pos.z = middle.z;
            mark->way = 100;
            mark->size = 0;
            mark->speed = 0xFF;
            mark->choice = 0;
            mark->link = markLinkAt + (number * 2 + 1) * sizeof(WishMarkLink);
            markLink = (WishMarkLink *) (file + 4 + mark->link);
            markLink->prevCount = 1;
            markLink->nextCount = 0;
            markLink->to = nodeAt + number * sizeof(WishNode);
        }
    }
    out->ground = ground;
    out->placements = (WishPlacements *) file;
    return TRUE;
}

/* @implements ov0:020F5144 ds wishTrackFree */
void wishTrackFree(WishTrack *self) {
    heapFree(self->ground);
    heapFree(self->placements);
    heapFree(self->map.palette);
    heapFree(self->map.layers[2].tiles);
    heapFree(self->map.layers[2].screen);
    heapFree(self->map.layers[2].map);
}

/* @implements ov0:020F5170 ds wishIsTaken
   whether a piece of the track is nearer than that, seen from above */
BOOL wishIsTaken(WishCourse *course, const Vec *at, fx32 reach) {
    for (s32 i = 0; i < course->count; i++)
        if (vecDistanceSquaredFlat(&course->pieces[i].pos, at) < reach)
            return TRUE;
    return FALSE;
}

/* @implements ov0:020F51A4 ds wishFindBeside
   a cell next to a piece, but one, with neither track nor anything else in it; odd pieces look the other way round */
BOOL wishFindBeside(WishCourse *course, s32 piece, const Vec *used, s32 usedCount, Vec *out) {
    Vec at;
    fx32 dx, dz;
    s32 i;
    BOOL taken;
    fx32 x = course->pieces[piece].pos.x;
    fx32 y = course->pieces[piece].pos.y;
    fx32 z = course->pieces[piece].pos.z;

    for (i = 0; i < 6; i++) {
        s32 direction = i;
        if (piece & 1)
            direction = 5 - i;
        wishDirectionStep(direction, &dx, &dz);
        dx = FX_MulFunc(dx, 0x2000);
        dz = FX_MulFunc(dz, 0x2000);
        at.y = y;
        at.x = x + dx;
        at.z = z + dz;
        taken = FALSE;
        if (wishIsTaken(course, &at, FX_ONE)) {
            taken = TRUE;
        } else {
            for (s32 j = 0; j < usedCount; j++) {
                if (vecDistanceSquaredFlat(&at, &used[j]) < FX_ONE) {
                    taken = TRUE;
                    break;
                }
            }
        }
        if (!taken) {
            out->x = at.x;
            out->y = at.y;
            out->z = at.z;
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements ov0:020F5278 ds wishBlockGetPos */
void wishBlockGetPos(WishGround *ground, WishBlock *block, Vec *out) {
    wishVecSet(out, block->origin.x, block->origin.y, block->origin.z);
}

/* @implements ov0:020F528C ds wishPieceAngle
   the way one looks on the first piece */
fx32 wishPieceAngle(s32 piece) {
    fx32 angle = 0;

    switch (piece & ~1) {
    case 14:
        angle = 0x80000;
        break;
    case 2:
        angle = 0xC0000;
        break;
    case 26:
        angle = 0x40000;
        break;
    case 6:
        angle = 0x80000;
        break;
    case 18:
        angle = 0x80000;
        break;
    case 4:
        angle = 0xAA000;
        break;
    case 22:
        angle = 0x56000;
        break;
    }
    if (piece & 1)
        angle = (angle + 0x80000) & 0xFFFFF;
    return angle;
}

/* @implements ov0:020F5304 ds wishCountSlopes
   the pieces still to come that may go up or down */
s32 wishCountSlopes(WishCourse *course, s32 from) {
    s32 count = 0;

    for (s32 i = from + 1; i < course->count - 1; i++)
        if (wishPieceCanSlope(course->pieces[i].piece))
            count++;
    return count;
}

/* @implements ov0:020F5334 ds wishSlopeChance
   how likely the next piece must lead back to the ground: certain when the pieces left are just enough */
fx32 wishSlopeChance(WishCourse *course, fx32 up, s32 at, fx32 height) {
    height = (height ^ (height >> 31)) - (height >> 31);
    s32 left = wishCountSlopes(course, at);
    fx32 part;

    if (left == 0)
        return FX_ONE;
    if (height == 0)
        return 0;
    part = FX_Div(height, left << 12);
    part = MIN(part, FX_ONE);
    if (part <= 0xCCD)
        part = FX_MulFunc(part, FX_ONE - up);
    return part;
}

/* a 32 bit random number from 0 to below the limit, always from the same start */
#define WISH_DRAW(seed) ((seed) = (seed) * 0x5D588B65 + 0x269EC3, (u16) ((u16) ((((seed) >> 16) * FX_ONE) >> 16)))
#define WISH_SIGN(x) ((x) < 0 ? -FX_ONE : FX_ONE)

/* @implements ov0:020F5384 ds wishChooseHeights
   lets the track go up and down at random and come back to the ground; when it does not come back it stays flat. The
   lowest piece ends up at 1 */
BOOL wishChooseHeights(WishCourse *course) {
    fx32 slope = course->slope;
    fx32 height = 0;
    u32 seed = 0xABCD1234;
    s32 last = course->count - 1;

    for (s32 i = 2; i < last; i++) {
        fx32 step = 0;
        course->pieces[i].pos.y = height;
        if (wishPieceCanSlope(course->pieces[i].piece)) {
            fx32 chance = wishSlopeChance(course, 0x333, i, height);
            if (WISH_DRAW(seed) < chance) {
                if (height != 0)
                    step = -WISH_SIGN(height);
            } else if (wishAbs(height) < 0xA000) {
                if (WISH_DRAW(seed) < FX_MulFunc(FX_ONE - chance, slope)) {
                    if ((s32) WISH_DRAW(seed) < 0x333)
                        step = -WISH_SIGN(height);
                    else
                        step = WISH_SIGN(height);
                }
            }
            height += step;
            if (step == -FX_ONE)
                course->pieces[i].pos.y = height;
        }
    }
    if (height != 0) {
        for (s32 i = 0; i < course->count; i++)
            course->pieces[i].pos.y = 0;
        return FALSE;
    }
    for (s32 i = 0; i < course->count; i++) {
        s32 next = fxWrap(i + 1, 0, course->count - 1);
        if (course->pieces[next].pos.y - course->pieces[i].pos.y > 0)
            course->pieces[i].piece = wishPieceUp(course->pieces[i].piece);
    }
    for (s32 i = 0; i < course->count; i++) {
        s32 before = fxWrap(i - 1, 0, course->count - 1);
        if (course->pieces[i].pos.y - course->pieces[before].pos.y < 0)
            course->pieces[i].piece = wishPieceDown(course->pieces[i].piece);
    }
    fx32 lowest = 0x7FFFFFFF;
    for (s32 i = 0; i < course->count; i++)
        lowest = MIN(course->pieces[i].pos.y, lowest);
    fx32 rise = FX_ONE - lowest;
    for (s32 i = 0; i < course->count; i++)
        course->pieces[i].pos.y += rise;
    return TRUE;
}

/* @implements ov0:020F555C ds wishPieceGetModel
   the block of the file of models a piece is made of, and how it is mirrored */
void wishPieceGetModel(s32 piece, s32 *model, Mtx43 *mirror) {
    if (mirror)
        MTX_Identity43_(mirror);
    for (u32 i = 0; i < WISH_MODELS; i++) {
        if (wishModels[i].piece == piece * 2) {
            if (mirror) {
                fx32 x = FX_ONE;
                fx32 z = FX_ONE;
                s32 how = wishModels[i].mirror;
                if (how & 1)
                    x = -FX_ONE;
                if (how & 2)
                    z = -FX_ONE;
                MTX_Scale43_(mirror, x, FX_ONE, z);
            }
            if (model)
                *model = wishModels[i].model;
            break;
        }
    }
}

/* @implements ov0:020F55CC ds wishPieceGetWay */
const WishWay *wishPieceGetWay(s32 piece) {
    s32 model;

    wishPieceGetModel(piece >> 1, &model, NULL);
    for (u32 i = 0; i < 14; i++)
        if (model == wishWays[i].model)
            return &wishWays[i];
    return NULL;
}

/* @implements ov0:020F5608 ds wishPieceGetPoint
   a point of a model where the piece lies on the course */
void wishPieceGetPoint(s32 piece, s32 point, const Vec *pos, Vec *out) {
    Mtx43 mirror;
    Vec origin;
    Vec base = *pos;
    s32 model;

    wishPieceGetModel(piece >> 1, &model, &mirror);
    WishGround *models = (WishGround *) assetGet(WISH_PIECE_FILE);
    WishBlock *block = trackFileGetBlock(models, model);
    const Vec *at = trackFileGetPoint(models, point);
    wishBlockGetPos(models, block, &origin);
    wishVecSet(out, at->x, at->y, at->z);
    MTX_MultVec43(out, &mirror, out);
    VEC_Subtract(out, &origin, out);
    VEC_Add(out, &base, out);
}

/* @implements ov0:020F567C ds wishPointsMirror
   about the middle of the block */
void wishPointsMirror(WishBlock *block, Vec16 *points, s32 count, const Mtx43 *mirror) {
    Mtx43 move;
    Mtx43 m;
    Vec at;

    mtx43MakeAt(&move, block->move.x, block->move.y, block->move.z);
    MTX_Concat43(&move, mirror, &m);
    mtx43MakeAt(&move, -block->move.x, -block->move.y, -block->move.z);
    MTX_Concat43(&m, &move, &m);
    for (s32 i = 0; i < count; i++) {
        at.x = points->x;
        at.y = points->y;
        at.z = points->z;
        MTX_MultVec43(&at, &m, &at);
        points->x = at.x;
        points->y = at.y;
        points->z = at.z;
        points++;
    }
}

/* @implements ov0:020F56F4 ds wishTrianglesMirror
   turns the triangles round when the model is mirrored one way only, and works out their normals again */
void wishTrianglesMirror(WishTriangle *triangles, Vec16 *positions, s32 count, const Mtx43 *mirror) {
    for (s32 i = 0; i < count; i++) {
        fx32 z = mirror->m[2][2];
        fx32 x = mirror->m[0][0];
        if (x != z && (x == -FX_ONE || z == -FX_ONE))
            trackTriangleTurn(triangles);
        trackTriangleSetNormal(triangles, positions);
        triangles++;
    }
}

/* @implements ov0:020F5734 ds wishGroundMake
   the course file: a block for each piece, the points and triangles of every model once, and the textures of the file
   of models. All blocks see each other */
WishGround *wishGroundMake(WishCourse *course) {
    s32 triangles[WISH_MODELS];
    s32 positions[WISH_MODELS];
    s32 uvs[WISH_MODELS];
    s32 colours[WISH_MODELS];
    s32 cells[WISH_MODELS];
    WishGround *models = (WishGround *) assetGet(WISH_PIECE_FILE);
    s32 at = 0;
    WishGround *file = (WishGround *) heapAlloc(heapGetLargest(0), WISH_HEAP);

    file->count = course->count;
    file->textures = models->textures;
    at += sizeof(WishGround);
    file->blocks = at;
    file->lowest = 0x7FFFFFFF;
    file->highest = 0x80000000;
    file->seen = at;
    file->seenSize = 0;
    s32 *row = (s32 *) ((u8 *) file + at);
    s32 rowCount = (course->count * course->count + 31) / 32;
    for (u32 i = 0; i < rowCount; i++)
        *row++ = -1;
    at += rowCount * 4;
    at = WISH_ALIGN(at);

    file->tree = at;
    s16 *tree = (s16 *) ((u8 *) file + at);
    *tree++ = -course->count;
    for (s32 i = 0; i < course->count; i++)
        *tree++ = i;
    at += (course->count + 1) * 2;
    at = WISH_ALIGN(at);

    s32 *places = (s32 *) ((u8 *) file + at);
    file->blocks = at;
    for (s32 i = 0; i < course->count; i++)
        places[i] = -at;
    at += file->count * 4;
    at = WISH_ALIGN(at);

    s32 size = 0;
    for (s32 i = 0; i < WISH_MODELS; i++) {
        s32 model;
        wishPieceGetModel(i, &model, NULL);
        WishBlock *source = trackFileGetBlock(models, model);
        s32 count = source->triangleCount;
        cells[i] = size;
        size += count * 4;
        size = WISH_ALIGN(size);
        triangles[i] = size;
        size += count * sizeof(WishTriangle);
        size = WISH_ALIGN(size);
        positions[i] = size;
        size += source->positionCount * sizeof(Vec16);
        size = WISH_ALIGN(size);
        uvs[i] = size;
        size += source->uvCount * 4;
        size = WISH_ALIGN(size);
        colours[i] = size;
        size += source->colourCount * 2;
        size = WISH_ALIGN(size);
    }
    s32 shapeAt = at + course->count * sizeof(WishBlock);
    for (s32 i = 0; i < WISH_MODELS; i++) {
        cells[i] += shapeAt;
        triangles[i] += shapeAt;
        positions[i] += shapeAt;
        uvs[i] += shapeAt;
        colours[i] += shapeAt;
    }

    for (s32 i = 0; i < course->count; i++) {
        s32 model;
        Mtx43 mirror;
        fx32 x, y, z;
        s32 piece = course->pieces[i].piece;
        wishPieceGetModel(piece, &model, &mirror);
        WishBlock *block = (WishBlock *) ((u8 *) file + at);
        WishBlock *source = trackFileGetBlock(models, model);
        places[i] += at;
        MI_CpuCopy8(source, block, sizeof(WishBlock));
        block->flags = (block->flags & ~0x20B) | 0x200;
        block->flags = (block->flags & ~0x800404) | 0x400;
        if (hexBlockIsMarked(piece * 2))
            block->flags |= 0x800000;
        x = course->pieces[i].pos.x;
        y = course->pieces[i].pos.y;
        z = course->pieces[i].pos.z;
        x = FX_MulFunc(x, 0x500);
        y = FX_MulFunc(y, 0x1C0);
        z = FX_MulFunc(z, 0x454);
        block->move.x += x;
        block->move.y += y;
        block->move.z += z;
        block->min.x += FX_MulFunc(x, 0x40000);
        block->min.y += FX_MulFunc(y, 0x40000);
        block->min.z += FX_MulFunc(z, 0x40000);
        block->origin.x = FX_MulFunc(block->move.x, 0x40000);
        block->origin.y = FX_MulFunc(block->move.y, 0x40000);
        block->origin.z = FX_MulFunc(block->move.z, 0x40000);
        file->lowest = MIN(file->lowest, block->min.y);
        file->lowest = MIN(file->lowest, block->min.y + block->size.y);
        file->highest = MAX(file->highest, block->min.y);
        file->highest = MAX(file->highest, block->min.y + block->size.y);
        block->triangles = triangles[piece] - at;
        block->positions = positions[piece] - at;
        block->uvs = uvs[piece] - at;
        block->colours = colours[piece] - at;
        block->cells = cells[piece] - at;
        at += sizeof(WishBlock);
        at = WISH_ALIGN(at);
    }

    for (s32 i = 0; i < WISH_MODELS; i++) {
        s32 model;
        Mtx43 mirror;
        wishPieceGetModel(i, &model, &mirror);
        WishBlock *source = trackFileGetBlock(models, model);
        s32 cellSize = source->triangleCount * 4;
        s32 triangleSize = source->triangleCount * sizeof(WishTriangle);
        s32 positionSize = source->positionCount * sizeof(Vec16);
        s32 uvSize = source->uvCount * 4;
        s32 colourSize = source->colourCount * 2;
        MI_CpuCopy8((u8 *) source + source->cells, (u8 *) file + at, cellSize);
        at += cellSize;
        s32 triangleAt = WISH_ALIGN(at);
        MI_CpuCopy8((u8 *) source + source->triangles, (u8 *) file + triangleAt, triangleSize);
        at = triangleAt + triangleSize;
        s32 positionAt = WISH_ALIGN(at);
        MI_CpuCopy8((u8 *) source + source->positions, (u8 *) file + positionAt, positionSize);
        at = positionAt + positionSize;
        at = WISH_ALIGN(at);
        wishPointsMirror(source, (Vec16 *) ((u8 *) file + positionAt), source->positionCount, &mirror);
        wishTrianglesMirror((WishTriangle *) ((u8 *) file + triangleAt), (Vec16 *) ((u8 *) file + positionAt),
                            source->triangleCount, &mirror);
        MI_CpuCopy8(trackBlockGetUvs(source), (u8 *) file + at, uvSize);
        at += uvSize;
        at = WISH_ALIGN(at);
        MI_CpuCopy8(trackBlockGetColours(source), (u8 *) file + at, colourSize);
        at += colourSize;
        at = WISH_ALIGN(at);
    }

    void *textures = trackFileGetTextures(models);
    s32 textureSize = textureSetBytes(textures);
    file->texturePack = at;
    MI_CpuCopy8(textures, (u8 *) file + at, textureSize);
    at += textureSize;
    at = WISH_ALIGN(at);

    for (s32 i = 0; i < course->count; i++) {
        WishBlock *block = trackFileGetBlock(file, i);
        WishTriangle *triangle = (WishTriangle *) ((u8 *) block + block->triangles);
        const Vec16 *corners = (const Vec16 *) ((u8 *) block + block->positions);
        u32 *touched = (u32 *) ((u8 *) block + block->cells);
        trackBlockSetBox(block);
        block->cellsTouched = 0;
        for (s32 j = 0; j < block->triangleCount; j++) {
            u32 cell = areaTriangleCells(block, &triangle[j], corners);
            touched[j] = cell;
            block->cellsTouched |= cell;
        }
    }
    return (WishGround *) heapResize(file, at, 0);
}

/* @implements ov0:020F5C24 ds wishCourseUnpack
   FALSE when the drawing cannot be right */
BOOL wishCourseUnpack(const u8 *drawing, WishCourse *course) {
    s32 directions[WISH_PIECES_MOST];
    fx32 x, z;
    fx32 dx, dz;

    course->count = drawing[0];
    course->slope = drawing[1] << 4;
    if (course->count > WISH_PIECES_MOST)
        return FALSE;
    if (course->slope < 0 || course->slope > FX_ONE)
        return FALSE;
    hexCellCentre(drawing[2], drawing[3], &x, &z);
    x -= 8;
    z -= 8;
    for (s32 i = 0; i < course->count; i++) {
        s32 direction = bitsRead(drawing + 4, i * 3, 3, 0);
        if (direction > 6)
            return FALSE;
        directions[i] = direction;
        course->pieces[i].pos.x = x;
        course->pieces[i].pos.y = 0;
        course->pieces[i].pos.z = z;
        wishDirectionStep(direction, &dx, &dz);
        x += dx;
        z += dz;
    }
    s32 from = directions[course->count - 1];
    for (s32 i = 0; i < course->count; i++) {
        s32 to = directions[i];
        course->pieces[i].piece = hexPiece(hexOpposite(from), to);
        from = to;
    }
    wishChooseHeights(course);
    for (s32 i = 0; i < course->count; i++)
        course->pieces[i].piece >>= 1;
    return TRUE;
}

/* @implements ov0:020F5D2C ds wishDirectionStep
   the way to the neighbour in one of the six directions of the drawing */
void wishDirectionStep(s32 direction, fx32 *x, fx32 *z) {
    switch (direction) {
    case 0:
        *x = -0xC00;
        *z = -0x800;
        break;
    case 1:
        *x = 0xC00;
        *z = -0x800;
        break;
    case 2:
        *x = -0xC00;
        *z = 0x800;
        break;
    case 3:
        *x = 0xC00;
        *z = 0x800;
        break;
    case 4:
        *x = 0;
        *z = -FX_ONE;
        break;
    case 5:
        *x = 0;
        *z = FX_ONE;
        break;
    }
}

/* @implements ov0:020F5D9C ds wishPieceUp
   the piece of the same shape that goes up; -1 for none */
s32 wishPieceUp(s32 piece) {
    switch (piece) {
    case 4:
        return 40;
    case 5:
        return 38;
    case 14:
        return 44;
    case 15:
        return 42;
    case 22:
        return 46;
    case 23:
        return 48;
    case 2:
        return 32;
    case 3:
        return 30;
    case 26:
        return 34;
    case 27:
        return 36;
    case 8:
        return 50;
    case 9:
        return 52;
    }
    return -1;
}

/* @implements ov0:020F5E1C ds wishPieceDown
   the piece of the same shape that goes down; -1 for none */
s32 wishPieceDown(s32 piece) {
    switch (piece) {
    case 4:
        return 38;
    case 5:
        return 40;
    case 14:
        return 42;
    case 15:
        return 44;
    case 22:
        return 48;
    case 23:
        return 46;
    case 2:
        return 30;
    case 3:
        return 32;
    case 26:
        return 36;
    case 27:
        return 34;
    case 8:
        return 52;
    case 9:
        return 50;
    }
    return -1;
}

/* @implements ov0:020F5E9C ds wishPieceCanSlope */
BOOL wishPieceCanSlope(s32 piece) {
    switch (piece) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 8:
    case 9:
    case 14:
    case 15:
    case 22:
    case 23:
    case 26:
    case 27:
        return TRUE;
    }
    return FALSE;
}

}
