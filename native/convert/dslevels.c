/* dslevels.c: the levels both cartridges have, with the shape of the Nintendo DS one where it is the
 * richer. Both keep them at the same places and in the same lengths, so all that stands on a level, its
 * checkpoints and its cameras stay those of this game.
 *
 * Of this game's shape stays
 * - what moves or changes its colour: water, falls, belts, lamps, signs. The DS game's faces under those
 *   go, or are only no longer drawn where one can drive against them;
 * - what one drives on: a texture there is the kind of ground this game has in the same places, so that
 *   every vehicle goes as fast as before. Where one picture lies on fast and on slow ground, as sand does,
 *   each face is the kind that is under most of it;
 * - the lid over a track, which nothing flies above;
 * - the numbers of the textures, by which the objects that move a texture know it;
 * - the map in the race display. */
#include "dsshape.h"
#include "dstrack.h"

/* the DS cartridge's file and this one's level model */
static const struct {
    s16 shape;
    s16 model;
} sLevels[] = {
    { 540, 21 },                        /* Spacedust Alley */
    { 539, 33 },                        /* Darkmoon Caverns */
    { 547, 18 },                        /* Spaceport Alpha */
    { 798, 34 },                        /* Star City */
    { 260, 36 },                        /* Future Fun Land */
    { 808, 52 },                        /* the last race against Wizpig */
    { 534, 5 },
    { 549, 3 },
    { 535, 30 },
    { 537, 7 },
    { 801, 14 },
    { 800, 6 },
    { 541, 9 },
    { 542, 29 },
    { 544, 11 },
    { 548, 4 },
    { 550, 31 },
    { 536, 24 },
    { 546, 20 },
    { 538, 23 },
    { 545, 32 },
    { 80, 0 },
    { 339, 13 },                        /* Dino Domain: a cave in this game, open to the sky there */
    { 341, 15 },
    { 804, 2 },
    { 851, 25 },
    { 262, 12 },
    { 264, 28 },
    { 263, 27 },
    { 806, 26 },
    { 807, 42 },
    { 854, 49 },                        /* Bubbler's bay, Smokey's castle and Bluey's mountain. Tricky's keeps this
                                           game's shape: the other's road takes another way to the top */
    { 852, 38 },
    { 853, 1 },
};
#define LEVELS ((s32) (sizeof(sLevels) / sizeof(sLevels[0])))
#define OPENED 13                       /* the model without a roof there: its levels get a sky, */
#define OWN_WALLS 31                    /* the model whose planes fly out through a gap in the walls that are not
                                           seen, which the other shape has closed */
#define WALL_SLOPE 0.6f
#define SKY_LEVEL 0                     /* that of the island outside */
#define HEADER_SKY 0x38                 /* where a level's header has its sky */
#define HEADER_DOME 0x49

/* a level model of this cartridge */
#define LEVEL_BYTES 0x4C
#define BLOCK_BYTES 0x44
#define BATCH_BYTES 12
#define TRIANGLE_BYTES 16
#define VERTEX_BYTES 10
#define SKIN_BYTES 8
#define BOX_BYTES 12

#define BATCH_COLOURS (7u << BATCH_COLOUR_SHIFT)
#define TRIANGLE_LOOK 0xC0              /* both sides, texture does not move */

#define KINDS 32                        /* of ground, there and here */
#define MOVED_LAST 126                  /* of the textures of batches that are moved: a signed byte names it */
#define ON_IT 6.0f                      /* so near a sign lies on a wall */
#define WIDE 200.0f                     /* water that reaches out of its block by more goes into the water's */
#define WATER_HIGH 16000                /* how much higher than the water that block is */
#define NEAR 150.0f                     /* how far a face may lie from the other game's to be the same ground */
#define SAME_PLACE 0.2f                 /* the part of a block that lies in another, seen from above */
#define SAME_HEIGHT 12.0f               /* and so near it is the same surface */
#define SAME_GROUND 60.0f               /* the ground of both games lies at most so far apart in height */
#define LOOKS 8                         /* a face is looked under in so many rows */
#define MIXED 0.03f                     /* a picture lies on a kind of ground when so much of it does */
#define COVERED 24.0f                   /* and so near it lies on it */
#define LINE_MODEL 49                   /* the start line on the ground under the water, which is deeper there: */
#define LINE_SKIN 6                     /* its texture */
#define FLOOR_SLOPE 0.6f
#define SHADOW_SLOPE 0.1f               /* a shadow on what is steeper would be a long streak */


static s32 EntryOfModel(s32 model) {
    s32 i;

    for (i = 0; i < LEVELS && sLevels[i].model != model; i++) {
    }
    return i;
}

/* a face of this cartridge's shape */
typedef struct OldFace {
    Face face;
    f32 normal[3];
    f32 distance;                       /* of its plane */
    f32 low[3];                         /* the box round it */
    f32 high[3];
    s32 kept;
    s32 block;
} OldFace;

typedef struct OldShape {
    const u8 *bytes;
    u32 size;
    s32 skinCount;
    s32 count;
    OldFace *faces;
    s32 blockCount;
    const u8 *boxes;
    const u8 *visible;                  /* for each block a row of bits: the blocks seen from it */
    const u8 *blocks;
    s32 waves;                          /* the first block with moving water, -1: none has */
} OldShape;

static s16 Half(const u8 *at) {
    return (s16) be16(at);
}

static const u8 *Part(const OldShape *old, u32 offset, s32 count, u32 bytes) {
    if (count < 0 || offset > old->size || (u64) count * bytes > old->size - offset) {
        conv_stop("a level model has %d records of %u bytes at 0x%X of its 0x%X bytes", count, bytes, offset, old->size);
    }
    return old->bytes + offset;
}

/* the plane a face is in; its normal is as long as 1, or 0 when it is only a line */
static void PlaneOf(const Face *face, f32 *normal, f32 *distance) {
    f32 a[3];
    f32 b[3];
    f32 length;
    s32 i;

    a[0] = face->corners[1].x - face->corners[0].x;
    a[1] = face->corners[1].y - face->corners[0].y;
    a[2] = face->corners[1].z - face->corners[0].z;
    b[0] = face->corners[2].x - face->corners[0].x;
    b[1] = face->corners[2].y - face->corners[0].y;
    b[2] = face->corners[2].z - face->corners[0].z;
    normal[0] = a[1] * b[2] - a[2] * b[1];
    normal[1] = a[2] * b[0] - a[0] * b[2];
    normal[2] = a[0] * b[1] - a[1] * b[0];
    length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    for (i = 0; i < 3; i++) {
        normal[i] = length > 0.0f ? normal[i] / length : 0.0f;
    }
    *distance = normal[0] * face->corners[0].x + normal[1] * face->corners[0].y + normal[2] * face->corners[0].z;
}

static f32 Dot(const f32 *a, const f32 *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static f32 PlaceOn(const Vertex *corner, s32 axis) {
    return axis == 0 ? corner->x : axis == 1 ? corner->y : corner->z;
}

/* what is not drawn and stops a racer from the side */
static s32 IsUnseenWall(const Face *face, const f32 *normal) {
    return (face->flags & BATCH_HIDDEN) && face->solid && fabsf(normal[1]) < WALL_SLOPE;
}

/* A stay: it is water, or its texture has pictures one after the other, or its light or colour changes,
 * or an object moves its texture, or it is the lid of the track */
static s32 IsKept(u32 flags, s32 texture, s32 surface, const u8 *moved) {
    if ((flags & BATCH_HIDDEN) != 0) {
        return surface == SURFACE_15;
    }
    return (flags & (BATCH_WATER | BATCH_ANIMATED | BATCH_LIGHT_CYCLE | BATCH_COLOURS)) != 0
           || (texture != BATCH_NO_TEXTURE && moved[texture]);
}

/* the block an object stands in, as tracks/blocks.c finds it */
static s32 BlockAt(const OldShape *old, const LevelMover *mover) {
    const u8 *box;
    s32 best;
    s32 found;
    s32 distance;
    s32 i;

    best = 1000000;
    found = -1;
    for (i = 0; i < old->blockCount; i++) {
        box = old->boxes + i * BOX_BYTES;
        if (mover->x < Half(box + 6) && Half(box) < mover->x && mover->z < Half(box + 10) && Half(box + 4) < mover->z) {
            distance = abs(mover->y - ((Half(box + 8) + Half(box + 2)) >> 1));
            if (distance < best) {
                best = distance;
                found = i;
            }
        }
    }
    return found;
}

static OldShape OldRead(s32 number, LevelTexture *skins) {
    OldShape old;
    OldFace *made;
    Face *face;
    const u8 *head;
    const u8 *block;
    const u8 *batch;
    const u8 *triangle;
    const u8 *vertex;
    const u8 *skin;
    LevelMover movers[MOVERS];
    s32 places[MOVERS];                 /* the blocks they stand in */
    u8 moved[BATCH_NO_TEXTURE];
    u32 flags;
    s32 blocks;
    s32 moverCount;
    s32 texture;
    s32 waves;
    s32 opaque;
    s32 surface;
    s32 total;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 n;

    old.bytes = conv_level_model(number, &old.size);
    head = Part(&old, 0, 1, LEVEL_BYTES);
    old.skinCount = Half(head + 0x18);
    blocks = Half(head + 0x1A);
    if (old.skinCount >= BATCH_NO_TEXTURE) {
        conv_stop("level model %d has %d textures", number, old.skinCount);
    }
    moverCount = conv_moved(number, moved, old.skinCount, movers);
    skin = Part(&old, be32(head), old.skinCount, SKIN_BYTES);
    for (i = 0; i < old.skinCount; i++, skin += SKIN_BYTES) {
        memset(&skins[i], 0, sizeof(LevelTexture));
        skins[i].number = be32(skin);
        skins[i].width = skin[4];
        skins[i].height = skin[5];
        skins[i].format = skin[6];
        skins[i].surface = (s8) skin[7];
    }
    block = Part(&old, be32(head + 4), blocks, BLOCK_BYTES);
    old.blockCount = blocks;
    old.blocks = block;
    old.boxes = Part(&old, be32(head + 8), blocks, BOX_BYTES);
    old.visible = Part(&old, be32(head + 0x10), 1, 1);
    for (i = 0; i < moverCount; i++) {      /* a batch that is moved gets a texture of its own, by which to know it */
        places[i] = BlockAt(&old, &movers[i]);
        if (places[i] < 0) {
            continue;
        }
        batch = Part(&old, be32(block + places[i] * BLOCK_BYTES + 0xC) + movers[i].batch * BATCH_BYTES, 1, BATCH_BYTES);
        if (batch[0] == BATCH_NO_TEXTURE || old.skinCount + i > MOVED_LAST) {
            conv_stop("level model %d: batch %d of block %d cannot be moved", number, movers[i].batch, places[i]);
        }
        skins[old.skinCount + i] = skins[batch[0]];
    }
    old.waves = -1;
    total = 0;
    for (i = 0; i < blocks; i++) {
        total += Half(block + i * BLOCK_BYTES + 0x1E);
    }
    old.faces = calloc(total, sizeof(OldFace));
    if (old.faces == NULL) {
        conv_stop("out of memory");
    }
    old.count = 0;
    for (i = 0; i < blocks; i++, block += BLOCK_BYTES) {
        opaque = block[0x40];
        waves = block[0x2B] != 0;
        batch = Part(&old, be32(block + 0xC), Half(block + 0x20) + 1, BATCH_BYTES);
        for (j = 0; j < Half(block + 0x20); j++, batch += BATCH_BYTES) {
            flags = be32(batch + 8);
            surface = batch[0] != BATCH_NO_TEXTURE ? skins[batch[0]].surface : 0;
            texture = batch[0];
            for (m = 0; m < moverCount; m++) {
                if (places[m] == i && movers[m].batch == j) {
                    texture = old.skinCount + m;
                    moved[texture] = TRUE;
                }
            }
            if (old.waves < 0 && (flags & (BATCH_WATER | BATCH_MOVING_WATER)) == (BATCH_WATER | BATCH_MOVING_WATER)) {
                old.waves = i;
            }
            for (k = Half(batch + 4); k < Half(batch + BATCH_BYTES + 4); k++) {
                triangle = Part(&old, be32(block + 4) + k * TRIANGLE_BYTES, 1, TRIANGLE_BYTES);
                made = &old.faces[old.count++];
                face = &made->face;
                for (m = 0; m < 3; m++) {
                    vertex = Part(&old, be32(block) + (Half(batch + 2) + triangle[1 + m]) * VERTEX_BYTES, 1, VERTEX_BYTES);
                    face->corners[m].x = Half(vertex);
                    face->corners[m].y = Half(vertex + 2);
                    face->corners[m].z = Half(vertex + 4);
                    face->corners[m].r = vertex[6];
                    face->corners[m].g = vertex[7];
                    face->corners[m].b = vertex[8];
                    face->corners[m].a = vertex[9];
                    face->uv[m][0] = Half(triangle + 4 + m * 4);
                    face->uv[m][1] = Half(triangle + 6 + m * 4);
                    for (n = 0; n < 3; n++) {
                        made->low[n] = m == 0 ? PlaceOn(&face->corners[m], n) : MIN(made->low[n], PlaceOn(&face->corners[m], n));
                        made->high[n] = m == 0 ? PlaceOn(&face->corners[m], n) : MAX(made->high[n], PlaceOn(&face->corners[m], n));
                    }
                }
                face->texture = texture != BATCH_NO_TEXTURE ? texture : -1;
                face->flags = flags;
                if (waves && (flags & BATCH_WATER)) {
                    face->flags |= BATCH_MOVING_WATER;
                }
                face->second = j >= opaque;
                face->solid = (flags & BATCH_NO_WALLS) == 0;
                face->look = triangle[0] & TRIANGLE_LOOK;
                face->frame = batch[7];
                face->cell = waves && (flags & BATCH_WATER) ? i : -1;
                PlaneOf(face, made->normal, &made->distance);
                made->block = i;
                made->kept = IsKept(flags, texture, surface, moved)
                             || (number == OWN_WALLS && IsUnseenWall(face, made->normal));
            }
        }
    }
    old.skinCount += moverCount;
    return old;
}

/* how far a place is from a face: along its plane when it lies beside it, and off it */
static f32 DistanceTo(const Face *face, const f32 *normal, f32 plane, const f32 *place) {
    const Vertex *corners;
    f32 along[3];
    f32 off[3];
    f32 length;
    f32 best;
    f32 t;
    f32 sum;
    f32 side[3];
    s32 inside;
    s32 i;
    s32 n;

    corners = face->corners;
    best = 1.0e30f;
    inside = TRUE;
    for (i = 0; i < 3; i++) {
        length = 0.0f;
        t = 0.0f;
        for (n = 0; n < 3; n++) {
            along[n] = PlaceOn(&corners[(i + 1) % 3], n) - PlaceOn(&corners[i], n);
            off[n] = place[n] - PlaceOn(&corners[i], n);
            length += along[n] * along[n];
            t += along[n] * off[n];
        }
        side[0] = along[1] * off[2] - along[2] * off[1];
        side[1] = along[2] * off[0] - along[0] * off[2];
        side[2] = along[0] * off[1] - along[1] * off[0];
        inside &= Dot(side, normal) >= 0.0f;
        t = length > 0.0f ? MAX(0.0f, MIN(1.0f, t / length)) : 0.0f;
        sum = 0.0f;
        for (n = 0; n < 3; n++) {
            sum += (off[n] - along[n] * t) * (off[n] - along[n] * t);
        }
        best = MIN(best, sqrtf(sum));
    }
    if (inside) {
        best = fabsf(Dot(place, normal) - plane);
    }
    return best;
}

static void MiddleOf(const Face *face, f32 *middle) {
    s32 n;

    for (n = 0; n < 3; n++) {
        middle[n] = (PlaceOn(&face->corners[0], n) + PlaceOn(&face->corners[1], n) + PlaceOn(&face->corners[2], n)) / 3.0f;
    }
}

/* which faces of this game are looked through */
enum {
    THE_SOLID,                          /* those one can touch */
    THE_KEPT,                           /* those that stay */
    THE_LOOSE                           /* those one sees and drives through */
};

static s32 IsOneOf(const OldFace *old, s32 which) {
    switch (which) {
    case THE_SOLID:
        return old->face.solid;
    case THE_KEPT:
        return old->kept && !(old->face.flags & BATCH_HIDDEN);
    default:
        return !old->face.solid && !(old->face.flags & (BATCH_HIDDEN | BATCH_WATER));
    }
}

/* The nearest face of this game that looks the same way as one of the other */
static const OldFace *Nearest(const OldShape *old, const Face *face, f32 most, s32 which) {
    const OldFace *found;
    f32 normal[3];
    f32 middle[3];
    f32 distance;
    s32 far;
    s32 i;
    s32 n;

    MiddleOf(face, middle);
    PlaneOf(face, normal, &distance);
    found = NULL;
    for (i = 0; i < old->count; i++) {
        if (!IsOneOf(&old->faces[i], which)) {
            continue;
        }
        far = FALSE;
        for (n = 0; n < 3; n++) {
            far |= middle[n] < old->faces[i].low[n] - most || middle[n] > old->faces[i].high[n] + most;
        }
        if (far || Dot(normal, old->faces[i].normal) < (which == THE_SOLID ? 0.6f : 0.9f)) {
            continue;
        }
        distance = DistanceTo(&old->faces[i].face, old->faces[i].normal, old->faces[i].distance, middle);
        if (distance < most) {
            most = distance;
            found = &old->faces[i];
        }
    }
    return found;
}

/* it lies on another face, or one sees another through it */
static s32 LiesOn(const Face *face) {
    return face->second || (face->flags & BATCH_BIT_11) != 0;
}

/* A start line is laid down on the other shape's ground, which has the same corners but not all as high */
static void LineLay(const Shape *shape, OldShape *old, s32 model) {
    const Face *face;
    OldFace *line;
    Vertex *corner;
    f32 normal[3];
    f32 place[3];
    f32 distance;
    f32 best;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    for (i = 0; i < old->count && model == LINE_MODEL; i++) {
        line = &old->faces[i];
        if (line->face.texture != LINE_SKIN || !(line->face.flags & BATCH_BIT_11)) {
            continue;
        }
        for (m = 0; m < 3; m++) {
            corner = &line->face.corners[m];
            place[0] = corner->x;
            place[2] = corner->z;
            best = NEAR;
            for (j = 0; j < shape->count; j++) {
                for (k = 0; k < shape->blocks[j].count; k++) {
                    face = &shape->blocks[j].faces[k];
                    PlaneOf(face, normal, &distance);
                    if (!face->solid || (face->flags & (BATCH_HIDDEN | BATCH_WATER)) || normal[1] < FLOOR_SLOPE) {
                        continue;
                    }
                    place[1] = (distance - normal[0] * place[0] - normal[2] * place[2]) / normal[1];
                    if (fabsf(place[1] - line->low[1]) < best && DistanceTo(face, normal, distance, place) < ON_IT) {
                        best = fabsf(place[1] - line->low[1]);
                        corner->y = place[1] + (place[1] < 0.0f ? -0.5f : 0.5f);
                    }
                }
            }
        }
        PlaneOf(&line->face, line->normal, &line->distance);
        for (m = 0; m < 3; m++) {
            line->low[1] = m == 0 ? line->face.corners[m].y : MIN(line->low[1], line->face.corners[m].y);
            line->high[1] = m == 0 ? line->face.corners[m].y : MAX(line->high[1], line->face.corners[m].y);
        }
    }
}

/* This game's signs and lines on the ground stay where the other game has none, but has what they lie on */
static void SignsKeep(const Shape *shape, OldShape *old) {
    const Face *face;
    OldFace *sign;
    f32 places[4][3];
    f32 normal[3];
    f32 middle[3];
    f32 distance;
    s32 on;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 n;

    for (i = 0; i < old->count; i++) {
        sign = &old->faces[i];
        if (sign->kept || (sign->face.flags & BATCH_HIDDEN) || !(sign->face.flags & BATCH_BIT_11)) {
            continue;
        }
        MiddleOf(&sign->face, places[3]);
        for (m = 0; m < 3; m++) {           /* not quite the corners: they may lie on an edge */
            for (n = 0; n < 3; n++) {
                places[m][n] = PlaceOn(&sign->face.corners[m], n) * 0.9f + places[3][n] * 0.1f;
            }
        }
        on = 0;
        for (j = 0; j < shape->count && on >= 0; j++) {
            for (k = 0; k < shape->blocks[j].count && on >= 0; k++) {
                face = &shape->blocks[j].faces[k];
                PlaneOf(face, normal, &distance);
                if ((face->flags & BATCH_HIDDEN) || Dot(normal, sign->normal) < 0.95f) {
                    continue;
                }
                if (LiesOn(face)) {
                    MiddleOf(face, middle);
                    if (DistanceTo(face, normal, distance, places[3]) < COVERED
                        || DistanceTo(&sign->face, sign->normal, sign->distance, middle) < COVERED) {
                        on = -1;
                    }
                    continue;
                }
                for (m = 0; m < 4; m++) {
                    if (DistanceTo(face, normal, distance, places[m]) < ON_IT) {
                        on |= 1 << m;
                    }
                }
            }
        }
        sign->kept = on == 0xF;
    }
}

/* the shop's tent on the island: there is no shop here */
#define TENT_SHAPE 80
#define TENT_CLOTH 26                   /* its textures */
#define TENT_ROOF 27

static void TentRemove(Shape *shape) {
    Face *faces;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < shape->count && shape->file.number == TENT_SHAPE; i++) {
        faces = shape->blocks[i].faces;
        for (j = 0, k = 0; j < shape->blocks[i].count; j++) {
            if (faces[j].texture != TENT_CLOTH && faces[j].texture != TENT_ROOF) {
                faces[k++] = faces[j];
            }
        }
        shape->blocks[i].count = k;
    }
}

/* and the walls that are not seen, where this game's stay */
static void WallsRemove(Shape *shape, s32 model) {
    Face *faces;
    f32 normal[3];
    f32 distance;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < shape->count && model == OWN_WALLS; i++) {
        faces = shape->blocks[i].faces;
        for (j = 0, k = 0; j < shape->blocks[i].count; j++) {
            PlaneOf(&faces[j], normal, &distance);
            if (!IsUnseenWall(&faces[j], normal)) {
                faces[k++] = faces[j];
            }
        }
        shape->blocks[i].count = k;
    }
}

/* That cartridge marks ice as it marks water: a flat surface that shines. Where most of a texture lies
 * on hard ground of this game it is hard */
static void IceMake(Shape *shape, const OldShape *old) {
    f32 areas[BATCH_NO_TEXTURE][2];
    const OldFace *under;
    Face *face;
    s32 hard;
    s32 i;
    s32 j;

    memset(areas, 0, sizeof(areas));
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (!(face->flags & BATCH_WATER) || face->texture < 0) {
                continue;
            }
            under = Nearest(old, face, SAME_HEIGHT, THE_KEPT);
            hard = under == NULL && Nearest(old, face, SAME_HEIGHT, THE_SOLID) != NULL;
            areas[face->texture][hard] +=
                fabsf((f32) (face->corners[1].x - face->corners[0].x) * (face->corners[2].z - face->corners[0].z)
                      - (f32) (face->corners[2].x - face->corners[0].x) * (face->corners[1].z - face->corners[0].z));
        }
    }
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if ((face->flags & BATCH_WATER) && face->texture >= 0 && areas[face->texture][TRUE] > areas[face->texture][FALSE]) {
                face->flags = 0;
                face->solid = TRUE;
            }
        }
    }
}

/* What one drives through in this game, one drives through in the other's shape of it, too */
static void LooseMake(Shape *shape, const OldShape *old) {
    Face *face;
    s32 i;
    s32 j;

    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->solid && !(face->flags & BATCH_HIDDEN) && Nearest(old, face, SAME_HEIGHT, THE_LOOSE) != NULL
                && Nearest(old, face, COVERED, THE_SOLID) == NULL) {
                face->solid = FALSE;
                face->flags |= BATCH_NO_WALLS;
            }
        }
    }
}

/* what a face there loses to one that stays: all of it, or only its look */
static void FacesCover(Shape *shape, const OldShape *old) {
    const OldFace *over;
    Face *face;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < shape->count; i++) {
        for (j = 0, k = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            over = face->flags & BATCH_HIDDEN ? NULL : Nearest(old, face, COVERED, THE_KEPT);
            if (over != NULL && LiesOn(&over->face) && !LiesOn(face)) {
                over = NULL;            /* the wall a sign is on, the ground under shallow water */
            }
            if (over != NULL && (!face->solid || over->face.solid)) {
                continue;
            }
            if (over != NULL) {
                face->flags = (face->flags & (BATCH_WALL | 7u << BATCH_SHADE_SHIFT)) | BATCH_HIDDEN;
                face->texture = -1;
                face->second = TRUE;
            }
            shape->blocks[i].faces[k++] = *face;
        }
        shape->blocks[i].count = k;
    }
}

/* the kinds one drives on that differ in how fast a car goes: road, grass and sand (gSurfaceDrag) */
#define ROAD_KIND 0
#define GRASS_KIND 1
#define SAND_KIND 2

/* what the DS game calls a picture of a road, or of grass: they stay one kind wherever they lie, so that what looks
 * like a road is as fast as one and what looks like grass is slow */
static s32 IsPlainPicture(s32 kind) {
    return kind == 0x1 || kind == 0x2 || kind == 0x3;
}

/* the kind of ground this game has under most of a face: looked for at places spread evenly over it; -1: none of the
 * three kinds is under half of it */
static s32 KindUnder(const OldShape *old, const LevelTexture *skins, const Face *face) {
    s32 found[SAND_KIND + 1] = { 0 };
    const OldFace *under;
    const Vertex *corners;
    f32 at[3];
    f32 a;
    f32 b;
    f32 y;
    f32 away;
    f32 best;
    s32 kind;
    s32 all;
    s32 i;
    s32 j;
    s32 k;
    s32 n;

    corners = face->corners;
    all = 0;
    for (i = 0; i < LOOKS; i++) {
        for (j = 0; j < LOOKS - i; j++) {
            a = (i + 1.0f / 3.0f) / LOOKS;
            b = (j + 1.0f / 3.0f) / LOOKS;
            for (n = 0; n < 3; n++) {
                at[n] = PlaceOn(&corners[0], n) * (1.0f - a - b) + PlaceOn(&corners[1], n) * a
                        + PlaceOn(&corners[2], n) * b;
            }
            y = at[1];
            all++;
            best = SAME_GROUND;
            kind = -1;
            for (k = 0; k < old->count; k++) {
                under = &old->faces[k];
                if (!under->face.solid || under->face.texture < 0 || under->normal[1] <= 0.5f || at[0] < under->low[0]
                    || at[0] > under->high[0] || at[2] < under->low[2] || at[2] > under->high[2]) {
                    continue;
                }
                at[1] = (under->distance - under->normal[0] * at[0] - under->normal[2] * at[2]) / under->normal[1];
                away = fabsf(at[1] - y);
                if (away < best && DistanceTo(&under->face, under->normal, under->distance, at) < 0.5f) {
                    best = away;
                    kind = skins[under->face.texture].surface;
                }
            }
            if (kind >= ROAD_KIND && kind <= SAND_KIND) {
                found[kind]++;
            }
        }
    }
    for (k = ROAD_KIND; k <= SAND_KIND; k++) {
        if (found[k] * 2 > all) {
            return k;
        }
    }
    return -1;
}

/* the skins become this game's, then those of the DS game once for each kind of ground they are here */
static void GroundsMake(Shape *shape, const OldShape *old, const LevelTexture *skins) {
    static f32 sArea[BATCH_NO_TEXTURE][2][KINDS];
    s16 made[BATCH_NO_TEXTURE][KINDS];
    LevelTexture own[BATCH_NO_TEXTURE];
    const OldFace *under;
    Face *face;
    f32 normal[3];
    f32 distance;
    f32 best;
    s32 level;
    f32 all;
    s32 kind;
    s32 count;
    s32 i;
    s32 j;
    s32 k;

    memset(sArea, 0, sizeof(sArea));
    memset(made, 0xFF, sizeof(made));
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->texture < 0 || !face->solid) {
                continue;
            }
            under = Nearest(old, face, NEAR, THE_SOLID);
            if (under == NULL || under->face.texture < 0) {
                continue;
            }
            PlaneOf(face, normal, &distance);
            if (normal[1] > SHADOW_SLOPE && !(under->face.flags & (BATCH_WALL | BATCH_HIDDEN | BATCH_WATER))) {
                face->flags &= ~BATCH_WALL;     /* a tree on a steep hill has its shadow here */
            }
            kind = skins[under->face.texture].surface;
            if (kind < 0 || kind >= KINDS) {
                conv_stop("a level of this game has a ground of kind %d", kind);
            }
            sArea[face->texture][normal[1] > 0.5f][kind] +=
                fabsf((f32) (face->corners[1].x - face->corners[0].x) * (face->corners[2].z - face->corners[0].z)
                      - (f32) (face->corners[2].x - face->corners[0].x) * (face->corners[1].z - face->corners[0].z)) + 1.0f;
        }
    }
    count = shape->skinCount;
    memcpy(own, shape->skins, count * sizeof(LevelTexture));
    memcpy(shape->skins, skins, old->skinCount * sizeof(LevelTexture));
    shape->skinCount = old->skinCount;
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->texture < 0) {
                continue;
            }
            PlaneOf(face, normal, &distance);
            level = normal[1] > 0.5f;
            kind = 0;
            best = 0.0f;
            for (k = 0; k < KINDS; k++) {
                if (sArea[face->texture][level][k] > best) {
                    best = sArea[face->texture][level][k];
                    kind = k;
                }
            }
            if (level && face->solid && kind <= SAND_KIND && !IsPlainPicture(own[face->texture].surface)) {
                all = 0.0f;
                for (k = 0; k < KINDS; k++) {
                    all += sArea[face->texture][level][k];
                }
                k = KindUnder(old, skins, face);
                if (k >= 0 && sArea[face->texture][level][k] > all * MIXED) {
                    kind = k;
                }
            }
            if ((face->flags & BATCH_WATER) != 0) {
                kind = SURFACE_WATER;
            }
            if (made[face->texture][kind] < 0) {
                if (shape->skinCount >= BATCH_NO_TEXTURE) {
                    conv_stop("file %d of the DS cartridge needs too many textures", shape->file.number);
                }
                shape->skins[shape->skinCount] = own[face->texture];
                shape->skins[shape->skinCount].surface = kind;
                made[face->texture][kind] = shape->skinCount++;
            }
            face->texture = made[face->texture][kind];
        }
    }
}

/* how much larger a box gets when a face is put in it */
static f32 Growth(const BoundingBox *box, const OldFace *face) {
    return MAX(0.0f, box->x1 - face->low[0]) + MAX(0.0f, face->high[0] - box->x2) + MAX(0.0f, box->y1 - face->low[1])
           + MAX(0.0f, face->high[1] - box->y2) + MAX(0.0f, box->z1 - face->low[2]) + MAX(0.0f, face->high[2] - box->z2);
}

/* a block of this game's shape is seen from one of the other's: from one here that is at the same place */
static s32 IsSeenFrom(const OldShape *old, s32 block, const BoundingBox *from) {
    const u8 *box;
    const u8 *row;
    s32 wide;
    s32 deep;
    s32 high;
    s32 i;

    for (i = 0; i < old->blockCount; i++) {
        box = old->boxes + i * BOX_BYTES;
        wide = MIN(from->x2, Half(box + 6)) - MAX(from->x1, Half(box));
        high = MIN(from->y2, Half(box + 8)) - MAX(from->y1, Half(box + 2));
        deep = MIN(from->z2, Half(box + 10)) - MAX(from->z1, Half(box + 4));
        if (wide <= 0 || deep <= 0 || high < 0
            || ((f32) wide * deep < SAME_PLACE * (from->x2 - from->x1) * (from->z2 - from->z1)
                && (f32) wide * deep < SAME_PLACE * (Half(box + 6) - Half(box)) * (Half(box + 10) - Half(box + 4)))) {
            continue;
        }
        row = old->visible + be16(old->blocks + i * BLOCK_BYTES + 0x28);
        if (i == block || (row[block / 8] >> (block & 7) & 1)) {
            return TRUE;
        }
    }
    return FALSE;
}

static void FaceAdd(ShapeBlock *block, const OldFace *old) {
    block->faces = realloc(block->faces, (block->count + 1) * sizeof(Face));
    if (block->faces == NULL) {
        conv_stop("out of memory");
    }
    block->faces[block->count++] = old->face;
    if (block->count == 1) {
        block->box = (BoundingBox) { old->low[0], old->low[1], old->low[2], old->high[0], old->high[1], old->high[2] };
    }
    block->box.x1 = MIN(block->box.x1, old->low[0] - 1);
    block->box.y1 = MIN(block->box.y1, old->low[1]);
    block->box.z1 = MIN(block->box.z1, old->low[2] - 1);
    block->box.x2 = MAX(block->box.x2, old->high[0] + 1);
    block->box.y2 = MAX(block->box.y2, old->high[1]);
    block->box.z2 = MAX(block->box.z2, old->high[2] + 1);
}

/* What stays goes into the block it reaches least out of. Moving water, and other water that would make a
 * block much larger, goes into one of its own, which is so high that nothing is ever nearest to its middle:
 * a thing is in the block of the ground there */
static void FacesKeep(Shape *shape, const OldShape *old) {
    BoundingBox boxes[BLOCKS];          /* as they are before anything is put in */
    f32 best;
    f32 growth;
    s32 count;
    s32 water;
    s32 found;
    s32 i;
    s32 j;

    count = shape->count;
    water = -1;
    for (i = 0; i < count; i++) {
        boxes[i] = shape->blocks[i].box;
    }
    for (i = 0; i < old->count; i++) {
        if (!old->faces[i].kept) {
            continue;
        }
        found = 0;
        best = 1.0e30f;
        for (j = 0; j < count; j++) {
            growth = Growth(&boxes[j], &old->faces[i]);
            if (growth < best) {
                best = growth;
                found = j;
            }
        }
        if (old->faces[i].face.cell >= 0 || ((old->faces[i].face.flags & BATCH_WATER) && best > WIDE)) {
            if (water < 0) {
                if (count == BLOCKS) {
                    conv_stop("file %d of the DS cartridge has no room for the water", shape->file.number);
                }
                water = shape->count++;
                memset(&shape->blocks[water], 0, sizeof(ShapeBlock));
                shape->blocks[water].seen = ~0ull;
            }
            found = water;
            shape->blocks[water].waves |= old->faces[i].face.cell >= 0;
        }
        FaceAdd(&shape->blocks[found], &old->faces[i]);
        for (j = 0; j < count; j++) {
            if (!(shape->blocks[j].seen >> found & 1) && IsSeenFrom(old, old->faces[i].block, &boxes[j])) {
                shape->blocks[j].seen |= 1ull << found;
            }
        }
    }
    if (water >= 0) {
        shape->blocks[water].box.y2 = MIN(shape->blocks[water].box.y2 + WATER_HIGH, 0x7FFF);
    }
}

/* the DS cartridge's file of a level's shape, -1: it has none, or there is no such cartridge */
static s32 ShapeOfModel(s32 model) {
    s32 i;

    i = EntryOfModel(model);
    return i < LEVELS && ds_present() ? sLevels[i].shape : -1;
}

s32 conv_dslevel_moved(s32 model, const LevelMover *mover) {
    LevelMover movers[MOVERS];
    u8 moved[BATCH_NO_TEXTURE];
    const u8 *head;
    u32 size;
    s32 count;
    s32 i;

    if (ShapeOfModel(model) < 0) {
        return -1;
    }
    head = conv_level_model(model, &size);
    count = conv_moved(model, moved, Half(head + 0x18), movers);
    for (i = 0; i < count; i++) {
        if (memcmp(&movers[i], mover, sizeof(LevelMover)) == 0) {
            return Half(head + 0x18) + i;
        }
    }
    conv_stop("level model %d: what moves batch %d is not known", model, mover->batch);
}

void conv_dslevel_header(s32 model, LevelHeader *level) {
    LevelTexture skins[BATCH_NO_TEXTURE];
    OldShape old;
    const u8 *box;

    if (ShapeOfModel(model) < 0) {
        return;
    }
    level->hasPits = TRUE;
    if (model == OPENED) {
        level->skyId = Half(conv_level_header(SKY_LEVEL) + HEADER_SKY);
        level->skyDome = (s8) conv_level_header(SKY_LEVEL)[HEADER_DOME];
    }
    old = OldRead(model, skins);
    if (old.waves >= 0) {                   /* the first block that has them gives the grid, as in this game */
        box = old.boxes + old.waves * BOX_BYTES;
        level->waveCell = Half(box + 6) - Half(box);
        level->waveCellZ = Half(box + 10) - Half(box + 4);
        level->waveX = Half(box);
        level->waveZ = Half(box + 4);
        level->waveWhole = TRUE;
    }
    free(old.faces);
}

/* ---- where the objects stand -------------------------------------------------------------- */

#define REACH 45.0f                     /* the ground may be so much above an object that stands on it, */
#define DEPTH 150.0f                    /* and so much below one that hangs over it */
#define FALL 600.0f                     /* where the ground is gone it goes down to one at most so deep */
#define EYE 30.0f                       /* how high over an object one looks round */
#define DIRECTIONS 8
#define ENCLOSED 4                      /* seen from behind in so many of them: inside rock */
#define ROOM 40.0f                      /* what an object that is moved wants round it, if it had it before */
#define RING_REACH 5.0f                  /* a ring reaches so far for each unit of the size in its entry */
#define RING_DEPTH 0.4f                 /* its front and its back lie so far from its middle, as a part of that */
#define STEP 10.0f
#define FARTHEST 500.0f
#define TURNS 24
#define WALK_ABOVE 192.0f                /* the ground of an animal's way is looked for from so far above it, */
#define WALK_BELOW 384.0f               /* so far down */

/* one can touch it; its plane, and the box round it */
typedef struct Wall {
    f32 corners[3][3];
    f32 normal[3];
    f32 distance;
    f32 low[3];
    f32 high[3];
    s32 both;                           /* it has no back */
} Wall;

typedef struct Room {
    Wall *walls;
    s32 count;
    Wall *waters;
    s32 waterCount;
} Room;

/* a ring one goes through: how far it reaches from its middle, which way it looks */
typedef struct Ring {
    f32 reach;
    f32 turn;
} Ring;

typedef struct View {
    s32 backs;                          /* in how many directions one sees the back of a wall first */
    f32 nearest;
} View;

static void WallAdd(Wall *wall, const Face *face) {
    s32 i;
    s32 n;

    PlaneOf(face, wall->normal, &wall->distance);
    wall->both = (face->look & TRIANGLE_BOTH_SIDES) != 0;
    for (n = 0; n < 3; n++) {
        for (i = 0; i < 3; i++) {
            wall->corners[i][n] = PlaceOn(&face->corners[i], n);
        }
        wall->low[n] = MIN(wall->corners[0][n], MIN(wall->corners[1][n], wall->corners[2][n]));
        wall->high[n] = MAX(wall->corners[0][n], MAX(wall->corners[1][n], wall->corners[2][n]));
    }
}

static void RoomAdd(Room *room, const Face *face) {
    if (face->flags & BATCH_WATER) {
        WallAdd(&room->waters[room->waterCount++], face);
    } else if (face->solid) {
        WallAdd(&room->walls[room->count++], face);
    }
}

static Room RoomMake(s32 count) {
    Room room;

    room.walls = calloc(count, sizeof(Wall));
    room.waters = calloc(count, sizeof(Wall));
    room.count = 0;
    room.waterCount = 0;
    if (room.walls == NULL || room.waters == NULL) {
        conv_stop("out of memory");
    }
    return room;
}

/* how far a wall is along a direction of length 1, -1: it is not there */
static f32 WallAhead(const Wall *wall, const f32 *from, const f32 *along) {
    f32 at[3];
    f32 off[3];
    f32 edge[3];
    f32 way;
    f32 slope;
    s32 i;
    s32 n;

    slope = Dot(wall->normal, along);
    if (fabsf(slope) < 0.0001f) {
        return -1.0f;
    }
    way = (wall->distance - Dot(wall->normal, from)) / slope;
    if (way < 0.0f) {
        return -1.0f;
    }
    for (n = 0; n < 3; n++) {
        at[n] = from[n] + along[n] * way;
        if (at[n] < wall->low[n] - 1.0f || at[n] > wall->high[n] + 1.0f) {
            return -1.0f;
        }
    }
    for (i = 0; i < 3; i++) {
        for (n = 0; n < 3; n++) {
            edge[n] = wall->corners[(i + 1) % 3][n] - wall->corners[i][n];
            off[n] = at[n] - wall->corners[i][n];
        }
        if ((edge[1] * off[2] - edge[2] * off[1]) * wall->normal[0] + (edge[2] * off[0] - edge[0] * off[2]) * wall->normal[1]
                + (edge[0] * off[1] - edge[1] * off[0]) * wall->normal[2] < -1.0f) {
            return -1.0f;
        }
    }
    return way;
}

/* how far one sees in a direction, and whether that is the back of a wall */
static f32 Sight(const Room *room, const f32 *from, const f32 *along, s32 *back) {
    f32 best;
    f32 way;
    s32 i;

    best = 1.0e30f;
    *back = FALSE;
    for (i = 0; i < room->count; i++) {
        way = WallAhead(&room->walls[i], from, along);
        if (way >= 0.0f && way < best) {
            best = way;
            *back = !room->walls[i].both && Dot(room->walls[i].normal, along) > 0.0f;
        }
    }
    return best;
}

static View LookRound(const Room *room, f32 x, f32 y, f32 z) {
    View view;
    f32 from[3] = { x, y + EYE, z };
    f32 along[3];
    f32 way;
    s32 back;
    s32 i;

    view.backs = 0;
    view.nearest = 1.0e30f;
    for (i = 0; i < DIRECTIONS; i++) {
        along[0] = sinf(2.0f * (f32) M_PI * i / DIRECTIONS);
        along[1] = 0.0f;
        along[2] = cosf(2.0f * (f32) M_PI * i / DIRECTIONS);
        way = Sight(room, from, along, &back);
        view.backs += back;
        view.nearest = MIN(view.nearest, way);
    }
    return view;
}

/* Whether a ring at a place is clear of the walls: from its middle there is as much room as it needs in the directions of
 * its own plane and before and behind it, or as much as it had where it stood; so at its front and its back too, for it is
 * deep. One on the ground or on water is not looked at below its middle */
static s32 RingFits(const Room *old, const f32 *stood, const Room *now, const f32 *at, const Ring *ring, s32 hangs) {
    f32 along[3];
    f32 before[3];
    f32 from[3];
    f32 angle;
    f32 off;
    f32 way;
    s32 back;
    s32 slice;
    s32 i;

    for (slice = -1; slice <= 1; slice += 2) {
        along[0] = slice * sinf(ring->turn);
        along[1] = 0.0f;
        along[2] = slice * cosf(ring->turn);
        way = Sight(now, at, along, &back);
        if (way < ring->reach && way < Sight(old, stood, along, &back) - 1.0f) {
            return FALSE;
        }
    }
    for (slice = -1; slice <= 1; slice++) {
        off = slice * ring->reach * RING_DEPTH;
        for (i = 0; i < 3; i++) {
            before[i] = stood[i];
            from[i] = at[i];
        }
        before[0] += sinf(ring->turn) * off;
        before[2] += cosf(ring->turn) * off;
        from[0] += sinf(ring->turn) * off;
        from[2] += cosf(ring->turn) * off;
        for (i = 0; i < (hangs ? DIRECTIONS : DIRECTIONS / 2 + 1); i++) {
            angle = 2.0f * (f32) M_PI * i / DIRECTIONS;
            along[0] = cosf(angle) * cosf(ring->turn);
            along[1] = sinf(angle);
            along[2] = -cosf(angle) * sinf(ring->turn);
            way = Sight(now, from, along, &back);
            if (way < ring->reach && way < Sight(old, before, along, &back) - 1.0f) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* the ground, or the water, nearest to a height; FALSE: none is between low and high */
static s32 HeightNear(const Wall *walls, s32 count, f32 x, f32 z, f32 low, f32 high, f32 to, f32 *height) {
    static const f32 sDown[3] = { 0.0f, -1.0f, 0.0f };
    f32 from[3] = { x, high, z };
    f32 way;
    s32 found;
    s32 i;

    found = FALSE;
    for (i = 0; i < count; i++) {
        if (walls[i].normal[1] < 0.5f || x < walls[i].low[0] - 1.0f || x > walls[i].high[0] + 1.0f) {
            continue;
        }
        way = WallAhead(&walls[i], from, sDown);
        if (way >= 0.0f && high - way >= low && (!found || fabsf(high - way - to) < fabsf(*height - to))) {
            *height = high - way;
            found = TRUE;
        }
    }
    return found;
}

/* the walls of a level model as it was and as it is, kept for its objects */
static struct {
    Room before;
    Room now;
} sRooms[LEVELS];

static void RoomsMake(s32 model, const Shape *shape, const OldShape *old) {
    s32 entry;
    s32 count;
    s32 i;
    s32 j;

    entry = EntryOfModel(model);
    sRooms[entry].before = RoomMake(old->count);
    for (i = 0; i < old->count; i++) {
        RoomAdd(&sRooms[entry].before, &old->faces[i].face);
    }
    count = 0;
    for (i = 0; i < shape->count; i++) {
        count += shape->blocks[i].count;
    }
    sRooms[entry].now = RoomMake(count);
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            RoomAdd(&sRooms[entry].now, &shape->blocks[i].faces[j]);
        }
    }
}

/* An object of a level model with the DS cartridge's shape keeps its height over the ground, which may be
 * higher or lower there, and comes out of rock to the nearest place that is free. What stood on nothing solid comes up to
 * the ground if that is over it now. size and turn: of a ring as its entry has them, else 0 */
void conv_dslevel_place(s32 model, s32 hangs, s32 size, s32 turn, s16 *place) {
    const Room *old;
    const Room *now;
    View before;
    View after;
    Ring ring;
    f32 stood[3];
    f32 at[3];
    f32 tried[3];
    f32 ground;
    f32 water;
    f32 room;
    f32 angle;
    f32 away;
    f32 under;
    f32 height;
    s32 stands;
    s32 floats;
    s32 i;
    s32 j;

    if (ShapeOfModel(model) < 0) {
        return;
    }
    old = &sRooms[EntryOfModel(model)].before;
    now = &sRooms[EntryOfModel(model)].now;
    for (i = 0; i < 3; i++) {
        stood[i] = at[i] = place[i];
    }
    stands = HeightNear(old->walls, old->count, at[0], at[2], at[1] - DEPTH, at[1] + REACH, at[1], &ground);
    floats = HeightNear(old->waters, old->waterCount, at[0], at[2], at[1] - DEPTH, at[1] + REACH, at[1], &water)
             && (!stands || water > ground);
    before = LookRound(old, at[0], at[1], at[2]);
    if (!hangs && !stands && !floats
        && HeightNear(now->walls, now->count, at[0], at[2], at[1], at[1] + DEPTH, at[1], &height)) {
        at[1] = height;
    }
    ring.reach = size * RING_REACH;
    ring.turn = 2.0f * (f32) M_PI * turn / 64.0f;
    room = MIN(before.nearest, ROOM);
    for (away = 0.0f; away <= FARTHEST; away += STEP) {
        for (i = 0; i < (away == 0.0f ? 1 : TURNS); i++) {
            angle = 2.0f * (f32) M_PI * i / TURNS;
            tried[0] = at[0] + sinf(angle) * away;
            tried[1] = at[1];
            tried[2] = at[2] + cosf(angle) * away;
            if (!hangs && (stands || floats)) {
                under = floats ? water : ground;
                if (HeightNear(now->walls, now->count, tried[0], tried[2], under - DEPTH, under + DEPTH, under, &height)
                    || (!floats && HeightNear(now->walls, now->count, tried[0], tried[2], under - FALL, under, under, &height))) {
                    if (!floats || height > under) {
                        tried[1] += height - under;
                    }
                } else if (!floats && away > 0.0f) {
                    continue;
                }
            }
            if (size != 0 && !RingFits(old, stood, now, tried, &ring, hangs)) {
                continue;
            }
            after = LookRound(now, tried[0], tried[1], tried[2]);
            if (away == 0.0f ? after.backs < ENCLOSED || before.backs > 1
                             : after.backs <= before.backs && after.nearest >= room) {
                for (j = 0; j < 3; j++) {
                    place[j] = Round(tried[j]);
                }
                return;
            }
        }
    }
}

/* as beastUpdate (../src/ds/objects/beast.cpp) looks for the ground under an animal's way */
s32 conv_dslevel_ground(s32 model, f32 x, f32 y, f32 z, f32 *height) {
    const Room *now;

    if (ShapeOfModel(model) < 0) {
        return FALSE;
    }
    now = &sRooms[EntryOfModel(model)].now;
    return HeightNear(now->walls, now->count, x, z, y - WALK_BELOW, y + WALK_ABOVE, y + WALK_ABOVE, height);
}

s32 conv_dslevel(s32 number) {
    static Shape sShape;
    LevelTexture skins[BATCH_NO_TEXTURE];
    OldShape old;
    LevelModel *level;
    const u8 *head;

    if (ShapeOfModel(number) < 0) {
        return FALSE;
    }
    dsshape_read(ShapeOfModel(number), &sShape);
    old = OldRead(number, skins);
    TentRemove(&sShape);
    WallsRemove(&sShape, number);
    dsshape_borders(&sShape);
    IceMake(&sShape, &old);
    LooseMake(&sShape, &old);
    LineLay(&sShape, &old, number);
    SignsKeep(&sShape, &old);
    FacesCover(&sShape, &old);
    GroundsMake(&sShape, &old, skins);
    dsshape_passed(&sShape);
    FacesKeep(&sShape, &old);
    RoomsMake(number, &sShape, &old);

    head = old.bytes;
    dkr_pack_begin(PACK_ID(PACK_LEVEL_MODEL, number));
    level = dkr_pack_alloc(sizeof(LevelModel));
    dsshape_make(&sShape, level);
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
    level->xMin = Half(head + 0x3C);    /* what the map's marks are placed in */
    level->xMax = Half(head + 0x3E);
    level->yMin = Half(head + 0x40);
    level->yMax = Half(head + 0x42);
    level->zMin = Half(head + 0x44);
    level->zMax = Half(head + 0x46);
    dkr_pack_end(level);
    conv_dsground_like(number, level);
    dsshape_free(&sShape);
    free(old.faces);
    return TRUE;
}
