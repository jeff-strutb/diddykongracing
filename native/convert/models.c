/* models.c: the levels' and the objects' models, with the objects' animations. A model's file is a
 * record with offsets counted from its own start; here each part becomes an array of its own, and each
 * offset a pointer. What the game works out when it loads a model (level.h, model.h say what) is left
 * empty: what the files hold there means nothing. */
#include "dstrack.h"
#include "convert.h"
#include "dsracers.h"
#include "level.h"
#include "model.h"

#define FILE_LEVEL_OFFSETS 26
#define FILE_LEVELS 27
#define FILE_MODEL_OFFSETS 28
#define FILE_MODELS 29
#define FILE_FIRST_MOTIONS 30           /* for each object model, and one more: its first animation */
#define FILE_MOTION_OFFSETS 31
#define FILE_MOTIONS 32

/* sizes in the files */
#define SKIN_BYTES 8
#define VERTEX_BYTES 10
#define TRIANGLE_BYTES 16
#define BATCH_BYTES 12
#define FACET_BYTES 8
#define BLOCK_BYTES 0x44
#define NODE_BYTES 8
#define LEVEL_BYTES 0x4C
#define MODEL_BYTES 0x54
#define HEAD_BYTES 12
#define PLACE_BYTES 6
#define STEP_BYTES 3

/* an unpacked file, and what to call it when something is wrong with it */
typedef struct Model {
    const u8 *bytes;
    u32 size;
    const char *kind;
    s32 number;
} Model;

/* a model's skins: ModelSkin and LevelTexture are the same */
_Static_assert(sizeof(ModelSkin) == sizeof(LevelTexture) && offsetof(ModelSkin, surface) == offsetof(LevelTexture, surface)
               && offsetof(ModelSkin, number) == offsetof(LevelTexture, number), "one record for both");

static s16 Half(const u8 *at) {
    return (s16) be16(at);
}

/* the bytes of count records at an offset, which must lie in the file */
static const u8 *Part(const Model *model, u32 offset, s32 count, u32 bytes) {
    if (count < 0 || offset > model->size || (u64) count * bytes > model->size - offset) {
        conv_stop("%s %d: %d records of %u bytes at 0x%X are not in its 0x%X bytes", model->kind, model->number, count,
                  bytes, offset, model->size);
    }
    return model->bytes + offset;
}

/* one packed model or animation: from offsets[number] to the next one */
static Model ModelUnpack(const char *kind, s32 file, const u8 *offsets, s32 number) {
    const u8 *packed;
    u32 packed_size;
    u32 start;
    u32 end;
    Model model;

    packed = conv_file(file, &packed_size);
    start = be32(offsets + number * 4);
    end = be32(offsets + number * 4 + 4);
    if (end <= start || end > packed_size) {
        conv_stop("%s %d lies at 0x%X to 0x%X of 0x%X bytes", kind, number, start, end, packed_size);
    }
    model.bytes = conv_unpack(packed + start, end - start, &model.size);
    model.kind = kind;
    model.number = number;
    return model;
}

/* a file of offsets ends with -1; one fewer than the numbers before it are the records it names */
static s32 OffsetsCount(const u8 *offsets, u32 size) {
    u32 i;

    for (i = 0; i < size / 4; i++) {
        if (be32(offsets + i * 4) == 0xFFFFFFFF) {
            return (s32) i - 1;
        }
    }
    conv_stop("a table of offsets has no end");
}

/* more: so many are left empty behind them */
static ModelSkin *SkinsMake(const Model *model, u32 offset, s32 count, s32 more) {
    const u8 *from;
    ModelSkin *skins;
    s32 i;

    if (count == 0) {
        return NULL;
    }
    from = Part(model, offset, count, SKIN_BYTES);
    skins = dkr_pack_alloc((count + more) * sizeof(ModelSkin));
    for (i = 0; i < count; i++, from += SKIN_BYTES) {
        skins[i].number = be32(from);
        skins[i].width = from[4];
        skins[i].height = from[5];
        skins[i].format = from[6];
        skins[i].surface = (s8) from[7];
    }
    return skins;
}

static Vertex *VerticesMake(const Model *model, u32 offset, s32 count, s32 more) {
    const u8 *from;
    Vertex *vertices;
    s32 i;

    from = Part(model, offset, count, VERTEX_BYTES);
    vertices = dkr_pack_alloc((count + more) * sizeof(Vertex));
    for (i = 0; i < count; i++, from += VERTEX_BYTES) {
        vertices[i].x = Half(from);
        vertices[i].y = Half(from + 2);
        vertices[i].z = Half(from + 4);
        vertices[i].r = from[6];
        vertices[i].g = from[7];
        vertices[i].b = from[8];
        vertices[i].a = from[9];
    }
    return vertices;
}

static Triangle *TrianglesMake(const Model *model, u32 offset, s32 count, s32 more) {
    const u8 *from;
    Triangle *triangles;
    s32 i;

    from = Part(model, offset, count, TRIANGLE_BYTES);
    triangles = dkr_pack_alloc((count + more) * sizeof(Triangle));
    for (i = 0; i < count; i++, from += TRIANGLE_BYTES) {
        memcpy(triangles[i].vi.v, from, 4);
        triangles[i].u0 = Half(from + 4);
        triangles[i].v0 = Half(from + 6);
        triangles[i].u1 = Half(from + 8);
        triangles[i].v1 = Half(from + 10);
        triangles[i].u2 = Half(from + 12);
        triangles[i].v2 = Half(from + 14);
    }
    return triangles;
}

/* The batches and the one that ends the last. Each is looked through: its texture, and its triangles'
 * corners, which are counted from its first vertex */
static TriangleBatch *BatchesMake(const Model *model, u32 offset, s32 count, s32 textures, const Triangle *triangles,
                                  s32 triangle_count, s32 vertex_count, s32 more) {
    const u8 *from;
    TriangleBatch *batches;
    s32 i;
    s32 j;
    s32 k;

    from = Part(model, offset, count + 1, BATCH_BYTES);
    batches = dkr_pack_alloc((count + 1 + more) * sizeof(TriangleBatch));
    for (i = 0; i <= count; i++, from += BATCH_BYTES) {
        batches[i].textureIndex = from[0];
        batches[i].bodyVertexCount = (s8) from[1];
        batches[i].vertexStart = Half(from + 2);
        batches[i].triangleStart = Half(from + 4);
        batches[i].frameFraction = from[6];
        batches[i].frame = from[7];
        batches[i].flags = be32(from + 8);
    }
    if (batches[0].vertexStart != 0 || batches[0].triangleStart != 0 || batches[count].vertexStart != vertex_count
        || batches[count].triangleStart != triangle_count) {
        conv_stop("%s %d: its batches are not of all its triangles", model->kind, model->number);
    }
    for (i = 0; i < count; i++) {
        if (batches[i].textureIndex != MODEL_NO_TEXTURE && batches[i].textureIndex >= textures) {
            conv_stop("%s %d: batch %d has texture %d of %d", model->kind, model->number, i, batches[i].textureIndex, textures);
        }
        if (batches[i + 1].vertexStart < batches[i].vertexStart || batches[i + 1].triangleStart < batches[i].triangleStart) {
            conv_stop("%s %d: batch %d ends before it begins", model->kind, model->number, i);
        }
        for (j = batches[i].triangleStart; j < batches[i + 1].triangleStart; j++) {
            for (k = 1; k < 4; k++) {
                if (batches[i].vertexStart + triangles[j].vi.v[k] >= batches[i + 1].vertexStart) {
                    conv_stop("%s %d: triangle %d has a corner of another batch", model->kind, model->number, j);
                }
            }
        }
    }
    return batches;
}

/* count halves in a row, NULL for none */
static s16 *HalvesMake(const Model *model, u32 offset, s32 count, s32 more) {
    const u8 *from;
    s16 *halves;
    s32 i;

    if (count == 0) {
        return NULL;
    }
    from = Part(model, offset, count, 2);
    halves = dkr_pack_alloc((count + more) * sizeof(s16));
    for (i = 0; i < count; i++) {
        halves[i] = Half(from + i * 2);
    }
    return halves;
}

/* ---- the levels --------------------------------------------------------------------------- */

static CollisionFacet *FacetsMake(const Model *model, u32 offset, s32 count) {
    const u8 *from;
    CollisionFacet *facets;
    s32 i;
    s32 j;

    from = Part(model, offset, count, FACET_BYTES);
    facets = dkr_pack_alloc(count * sizeof(CollisionFacet));
    for (i = 0; i < count; i++, from += FACET_BYTES) {
        facets[i].plane = be16(from);
        if (facets[i].plane != i) {
            conv_stop("%s %d: a triangle's plane is not its own", model->kind, model->number);
        }
        for (j = 0; j < 3; j++) {
            facets[i].edges[j] = be16(from + 2 + j * 2);
            if (facets[i].edges[j] >= count) {
                conv_stop("%s %d: a triangle's neighbour is not in its block", model->kind, model->number);
            }
        }
    }
    return facets;
}

static void BlockMake(const Model *model, LevelBlock *block, const u8 *from, s32 textures) {
    block->vertexCount = Half(from + 0x1C);
    block->triangleCount = Half(from + 0x1E);
    block->batchCount = Half(from + 0x20);
    block->visibleOffset = Half(from + 0x28);
    block->hasWaves = (s8) from[0x2B];
    block->flags = be32(from + 0x3C);
    block->opaqueBatchCount = from[0x40];
    block->vertices = VerticesMake(model, be32(from), block->vertexCount, 0);
    block->triangles = TrianglesMake(model, be32(from + 4), block->triangleCount, 0);
    block->batches = BatchesMake(model, be32(from + 0xC), block->batchCount, textures, block->triangles, block->triangleCount,
                                 block->vertexCount, 0);
    block->facets = FacetsMake(model, be32(from + 0x14), block->triangleCount);
}

const u8 *conv_level_model(s32 number, u32 *size) {
    Model model;

    model = ModelUnpack("level model", FILE_LEVELS, conv_file(FILE_LEVEL_OFFSETS, size), number);
    *size = model.size;
    return model.bytes;
}

static void LevelMake(s32 number, const u8 *offsets) {
    Model model;
    LevelModel *level;
    const u8 *head;
    const u8 *from;
    s32 row;                    /* bytes with a bit for each block */
    s32 most;
    s32 i;

    model = ModelUnpack("level model", FILE_LEVELS, offsets, number);
    head = Part(&model, 0, 1, LEVEL_BYTES);
    dkr_pack_begin(PACK_ID(PACK_LEVEL_MODEL, number));
    level = dkr_pack_alloc(sizeof(LevelModel));
    level->textureCount = Half(head + 0x18);
    level->blockCount = Half(head + 0x1A);
    level->animatedTextureCount = Half(head + 0x1E);
    level->minimapId = be32(head + 0x20);
    level->minimapAngle = be16(head + 0x24);
    level->minimapScaleX = bef32(head + 0x28);
    level->minimapScaleZ = bef32(head + 0x2C);
    level->minimapOriginX = Half(head + 0x30);
    level->minimapOriginY = Half(head + 0x32);
    level->minimapX = Half(head + 0x34);
    level->minimapY = Half(head + 0x36);
    level->minimapColour = be32(head + 0x38);
    level->xMin = Half(head + 0x3C);
    level->xMax = Half(head + 0x3E);
    level->yMin = Half(head + 0x40);
    level->yMax = Half(head + 0x42);
    level->zMin = Half(head + 0x44);
    level->zMax = Half(head + 0x46);
    if (level->blockCount <= 0) {
        conv_stop("level model %d has no blocks", number);
    }
    level->textures = (LevelTexture *) SkinsMake(&model, be32(head), level->textureCount, 0);

    from = Part(&model, be32(head + 4), level->blockCount, BLOCK_BYTES);
    level->blocks = dkr_pack_alloc(level->blockCount * sizeof(LevelBlock));
    for (i = 0; i < level->blockCount; i++) {
        BlockMake(&model, &level->blocks[i], from + i * BLOCK_BYTES, level->textureCount);
    }

    from = Part(&model, be32(head + 8), level->blockCount, 12);
    level->bounds = dkr_pack_alloc(level->blockCount * sizeof(BoundingBox));
    for (i = 0; i < level->blockCount; i++, from += 12) {
        level->bounds[i].x1 = Half(from);
        level->bounds[i].y1 = Half(from + 2);
        level->bounds[i].z1 = Half(from + 4);
        level->bounds[i].x2 = Half(from + 6);
        level->bounds[i].y2 = Half(from + 8);
        level->bounds[i].z2 = Half(from + 10);
    }

    row = (level->blockCount + 7) / 8;
    most = 0;
    for (i = 0; i < level->blockCount; i++) {
        if (level->blocks[i].visibleOffset < 0) {
            conv_stop("level model %d: what is seen from block %d is not told", number, i);
        }
        if (most < level->blocks[i].visibleOffset) {
            most = level->blocks[i].visibleOffset;
        }
    }
    level->visible = dkr_pack_alloc(most + row);
    memcpy(level->visible, Part(&model, be32(head + 0x10), most + row, 1), most + row);

    if (level->blockCount > 1) {
        from = Part(&model, be32(head + 0x14), level->blockCount - 1, NODE_BYTES);
        level->tree = dkr_pack_alloc((level->blockCount - 1) * sizeof(BlockTreeNode));
        for (i = 0; i < level->blockCount - 1; i++, from += NODE_BYTES) {
            level->tree[i].below = Half(from);
            level->tree[i].above = Half(from + 2);
            level->tree[i].axis = from[4];
            level->tree[i].split = from[5];
            level->tree[i].value = Half(from + 6);
            if (level->tree[i].below >= level->blockCount - 1 || level->tree[i].above >= level->blockCount - 1) {
                conv_stop("level model %d: the tree of its blocks leads out of it", number);
            }
        }
    }
    dkr_pack_end(level);
    conv_dsground_like(number, level);
}

/* ---- the objects' models ------------------------------------------------------------------- */

/* An animation: the frames' number, then for each frame a head and the places. The first frame's are
 * halves, the others' bytes. It is no part of the model's record: copies of that share it */
static MotionData *MotionMake(const u8 *offsets, s32 number, s32 places, s32 *frames) {
    Model model;
    MotionData *motion;
    MotionHead *heads;
    MotionStep *steps;
    Vec3s *first;
    const u8 *from;
    s32 i;
    s32 j;

    model = ModelUnpack("animation", FILE_MOTIONS, offsets, number);
    *frames = be32(Part(&model, 0, 1, 4));
    if (*frames < 2 || *frames > 0x1000) {
        conv_stop("animation %d has %d frames", number, *frames);
    }
    motion = dkr_pack_alloc(sizeof(MotionData));
    heads = dkr_pack_alloc(*frames * sizeof(MotionHead));
    first = dkr_pack_alloc(places * sizeof(Vec3s));
    steps = dkr_pack_alloc((*frames - 1) * places * sizeof(MotionStep));
    motion->heads = heads;
    motion->first = first;
    motion->steps = steps;
    motion->finer = 1;
    Part(&model, 4 + HEAD_BYTES + places * PLACE_BYTES, *frames - 1, HEAD_BYTES + places * STEP_BYTES);
    from = Part(&model, 4, 1, HEAD_BYTES + places * PLACE_BYTES);
    for (i = 0; i < *frames; i++) {
        heads[i].x = Half(from);
        heads[i].y = Half(from + 2);
        heads[i].z = Half(from + 4);
        heads[i].unused[0] = Half(from + 6);
        heads[i].unused[1] = Half(from + 8);
        heads[i].tilt = Half(from + 10);
        from += HEAD_BYTES;
        for (j = 0; j < places; j++) {
            if (i == 0) {
                first[j].x = Half(from);
                first[j].y = Half(from + 2);
                first[j].z = Half(from + 4);
                from += PLACE_BYTES;
            } else {
                steps->x = (s8) from[0];
                steps->y = (s8) from[1];
                steps->z = (s8) from[2];
                steps++;
                from += STEP_BYTES;
            }
        }
    }
    return motion;
}

void conv_object_box(s32 model, f32 *box) {
    Model file;
    const u8 *head;
    const u8 *vertex;
    u32 size;
    s32 i;

    file = ModelUnpack("object model", FILE_MODELS, conv_file(FILE_MODEL_OFFSETS, &size), model);
    head = Part(&file, 0, 1, MODEL_BYTES);
    vertex = Part(&file, be32(head + 4), Half(head + 0x24), VERTEX_BYTES);
    box[0] = box[2] = 32767.0f;
    box[1] = box[3] = -32768.0f;
    for (i = 0; i < Half(head + 0x24); i++, vertex += VERTEX_BYTES) {
        box[0] = MIN(box[0], Half(vertex));
        box[1] = MAX(box[1], Half(vertex));
        box[2] = MIN(box[2], Half(vertex + 2));
        box[3] = MAX(box[3], Half(vertex + 2));
    }
}

static void ObjectModelMake(s32 number, const u8 *offsets, const u8 *motion_offsets, s32 first_motion, s32 motion_count) {
    Model file;
    ObjectModel *model;
    const u8 *head;
    ModelMore more;
    MotionData *motions[128];
    s32 frames[128];
    s32 places;
    s32 i;

    file = ModelUnpack("object model", FILE_MODELS, offsets, number);
    head = Part(&file, 0, 1, MODEL_BYTES);
    places = Half(head + 0x4A);
    if (motion_count < 0 || motion_count > 128 || (motion_count != 0 && places <= 0)) {
        conv_stop("object model %d has %d animations of %d places", number, motion_count, places);
    }
    for (i = 0; i < motion_count; i++) {
        motions[i] = MotionMake(motion_offsets, first_motion + i, places, &frames[i]);
    }
    memset(&more, 0, sizeof(more));
    conv_dsparts_make(number, &more);

    dkr_pack_begin(PACK_ID(PACK_OBJECT_MODEL, number));
    model = dkr_pack_alloc(sizeof(ObjectModel));
    model->attachPointCount = Half(head + 0x18);
    model->ballsLength = Half(head + 0x20);
    model->numberOfTextures = Half(head + 0x22);
    model->numberOfVertices = Half(head + 0x24);
    model->numberOfTriangles = Half(head + 0x26);
    model->numberOfBatches = Half(head + 0x28);
    model->radius = bef32(head + 0x3C);
    model->animatedVertexCount = places;
    model->animatedBatches = Half(head + 0x50);
    model->numberOfAnimations = motion_count;
    model->textures = SkinsMake(&file, be32(head), model->numberOfTextures, more.textures);
    model->vertices = VerticesMake(&file, be32(head + 4), model->numberOfVertices, more.vertices);
    model->triangles = TrianglesMake(&file, be32(head + 8), model->numberOfTriangles, more.triangles);
    model->attachPoints = HalvesMake(&file, be32(head + 0x14), model->attachPointCount, 0);
    model->balls = HalvesMake(&file, be32(head + 0x1C), model->ballsLength, 0);
    model->batches = BatchesMake(&file, be32(head + 0x38), model->numberOfBatches, model->numberOfTextures, model->triangles,
                                 model->numberOfTriangles, model->numberOfVertices, more.batches);
    for (i = 0; i < model->attachPointCount; i++) {
        if (model->attachPoints[i] < 0 || model->attachPoints[i] >= model->numberOfVertices) {
            conv_stop("object model %d holds something at vertex %d, which it has not", number, model->attachPoints[i]);
        }
    }
    for (i = 0; i < model->ballsLength; i += 2) {
        if (model->balls[i] < 0 || model->balls[i] >= model->numberOfVertices) {
            conv_stop("object model %d has a ball at vertex %d, which it has not", number, model->balls[i]);
        }
    }
    if (motion_count != 0) {
        model->movingPlaces = HalvesMake(&file, be32(head + 0x4C), model->numberOfVertices, more.vertices);
        for (i = 0; i < model->numberOfVertices; i++) {
            if (model->movingPlaces[i] < -1 || model->movingPlaces[i] >= places) {
                conv_stop("object model %d: vertex %d moves with place %d of %d", number, i, model->movingPlaces[i], places);
            }
        }
        model->animations = dkr_pack_alloc(motion_count * sizeof(ModelMotion));
        for (i = 0; i < motion_count; i++) {
            model->animations[i].data = motions[i];
            model->animations[i].frames = frames[i];
        }
    }
    if (more.batches != 0) {
        conv_dsparts_add(model);
    }
    dkr_pack_end(model);
}

void conv_models(void) {
    const u8 *offsets;
    const u8 *motion_offsets;
    const u8 *first_motions;
    u32 size;
    u32 motions_size;
    s32 motion_count;
    s32 count;
    s32 first;
    s32 next;
    s32 i;

    offsets = conv_file(FILE_LEVEL_OFFSETS, &size);
    count = OffsetsCount(offsets, size);
    for (i = 0; i < count; i++) {
        if (!conv_dslevel(i)) {
            LevelMake(i, offsets);
        }
    }

    offsets = conv_file(FILE_MODEL_OFFSETS, &size);
    count = OffsetsCount(offsets, size);
    motion_offsets = conv_file(FILE_MOTION_OFFSETS, &motions_size);
    motion_count = OffsetsCount(motion_offsets, motions_size);
    first_motions = conv_file(FILE_FIRST_MOTIONS, &size);
    if (size < (count + 1) * 2) {
        conv_stop("%d object models, but animations named for %u", count, size / 2);
    }
    for (i = 0; i < count; i++) {
        first = Half(first_motions + i * 2);
        next = Half(first_motions + i * 2 + 2);
        if (first < 0 || next < first || next > motion_count) {
            conv_stop("object model %d: its animations are %d to %d of %d", i, first, next, motion_count);
        }
        ObjectModelMake(i, offsets, motion_offsets, first, next - first);
    }
}
