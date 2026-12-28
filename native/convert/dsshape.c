/* dsshape.c: the shape of a track of the Nintendo DS cartridge: its textures made into textures of this
 * game, and its blocks of triangles into blocks of a level's model. docs/ds/FORMATS.md describes the
 * files read here. A track's lengths are the same in both games. */
#include "dsshape.h"

/* ---- the textures ------------------------------------------------------------------------- */

#define PICTURE_BYTES 0x14
#define PALETTE_BYTES 8
#define PICTURE_REPEAT_S 1
#define PICTURE_REPEAT_T 2
#define PICTURE_FLIP_S 4
#define PICTURE_FLIP_T 8
#define PICTURE_EMPTY 0x4000            /* its texels lie elsewhere */
#define KEY_COLOUR 0x7C1F               /* first in a palette: what has it is not drawn */
#define FORMAT_SOLID (0x10 | TEX_RGBA16)

static u32 ColourOf(u32 colour, u32 alpha) {
    return dkr_rgba(dkr_c5(colour), dkr_c5(colour >> 5), dkr_c5(colour >> 10), alpha);
}

static const u8 *PaletteFind(const DsFile *file, u32 at, s32 count, u32 name, u32 *colours) {
    const u8 *head;
    s32 i;

    for (i = 0; i < count; i++) {
        head = ds_part(file, at, 1, PALETTE_BYTES);
        *colours = le16(head + 4) / 2;
        if (le32(head) == name) {
            return ds_part(file, at + PALETTE_BYTES, *colours, 2);
        }
        at = (at + PALETTE_BYTES + le16(head + 4) + 3) & ~3u;
    }
    conv_stop("file %d of the DS cartridge lacks a palette", file->number);
}

/* one texel: its colour and how solid it is, 0 to 255 */
static u32 TexelOf(s32 format, const u8 *texels, s32 at, const u8 *palette, u32 colours, s32 number) {
    u32 index;
    u32 alpha;
    u32 keyed;

    alpha = 255;
    keyed = FALSE;
    switch (format) {
    case 1:                             /* 5 bits of index, 3 of alpha */
        index = texels[at] & 0x1F;
        alpha = (texels[at] >> 5) * 255 / 7;
        break;
    case 2:
        index = texels[at >> 2] >> (at & 3) * 2 & 3;
        keyed = TRUE;
        break;
    case 3:
        index = texels[at >> 1] >> (at & 1) * 4 & 0xF;
        keyed = TRUE;
        break;
    case 4:
        index = texels[at];
        keyed = TRUE;
        break;
    case 6:                             /* 3 bits of index, 5 of alpha */
        index = texels[at] & 7;
        alpha = (texels[at] >> 3) * 255 / 31;
        break;
    default:                            /* 7: the colour itself, its top bit says it is there */
        index = le16(texels + at * 2);
        return ColourOf(index, index & 0x8000 ? 255 : 0);
    }
    if (index >= colours) {
        conv_stop("file %d of the DS cartridge has a texel of a colour it has not", number);
    }
    if (keyed && index == 0 && (le16(palette) & 0x7FFF) == KEY_COLOUR) {
        return 0;
    }
    return ColourOf(le16(palette + index * 2), alpha);
}

/* What can be looked through takes the colour of its solid neighbours: a texel is drawn between it and
 * those, and must not darken on the way */
void dsshape_edges(DkrImage *image) {
    s32 x;
    s32 y;
    s32 i;
    s32 j;
    s32 r;
    s32 g;
    s32 b;
    s32 count;
    u32 near;

    for (y = 0; y < image->h; y++) {
        for (x = 0; x < image->w; x++) {
            if (dkr_rgba_a(image->rgba[y * image->w + x]) != 0) {
                continue;
            }
            r = g = b = count = 0;
            for (i = -1; i <= 1; i++) {
                for (j = -1; j <= 1; j++) {
                    near = image->rgba[(y + i + image->h) % image->h * image->w + (x + j + image->w) % image->w];
                    if (dkr_rgba_a(near) != 0) {
                        r += dkr_rgba_r(near);
                        g += dkr_rgba_g(near);
                        b += dkr_rgba_b(near);
                        count++;
                    }
                }
            }
            if (count != 0) {
                image->rgba[y * image->w + x] = dkr_rgba(r / count, g / count, b / count, 0);
            }
        }
    }
}

/* where a picture of a list begins; where the one behind the last would, the palettes do */
static u32 PictureAt(const DsFile *file, u32 at, s32 number) {
    const u8 *head;
    s32 i;

    at += 4;
    for (i = 0; i < number; i++) {
        head = ds_part(file, at, 1, PICTURE_BYTES);
        at += PICTURE_BYTES;
        if (!(le16(head + 10) & PICTURE_EMPTY)) {
            at = (at + ((u32) le16(head + 12) << 16 | le16(head + 14)) * 16 + 3) & ~3u;
        }
    }
    return at;
}

u32 dsshape_picture_name(const DsFile *file, u32 at, s32 number) {
    return le32(ds_part(file, PictureAt(file, at, number), 1, 4));
}

/* a picture as the cartridge has it, for what is made larger */
u32 *dsshape_texels_of(const DsFile *file, u32 at, s32 number, s32 *width, s32 *height) {
    static const u8 sBits[8] = { 0, 8, 2, 4, 8, 0, 8, 16 };
    const u8 *head;
    const u8 *texels;
    const u8 *palette;
    u32 *made;
    u32 colours;
    u32 picture;
    s32 format;
    s32 i;

    picture = PictureAt(file, at, number);
    head = ds_part(file, picture, 1, PICTURE_BYTES);
    format = le16(head + 8);
    *width = le16(head + 16);
    *height = le16(head + 18);
    if (format > 7 || sBits[format] == 0 || *width == 0 || *height == 0 || *width > 512 || *height > 512) {
        conv_stop("file %d of the DS cartridge has a picture of format %d", file->number, format);
    }
    texels = ds_part(file, picture + PICTURE_BYTES, *width * *height * sBits[format] / 8, 1);
    palette = NULL;
    colours = 0;
    if (format != 7) {
        palette = PaletteFind(file, PictureAt(file, at, le16(ds_part(file, at, 1, 4))),
                              le16(ds_part(file, at, 1, 4) + 2), le32(head + 4), &colours);
    }
    made = malloc(*width * *height * sizeof(u32));
    if (made == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < *width * *height; i++) {
        made[i] = TexelOf(format, texels, i, palette, colours, file->number);
    }
    return made;
}

u32 *dsshape_texels(const DsFile *file, u32 at, s32 *width, s32 *height) {
    return dsshape_texels_of(file, at, 0, width, height);
}

#define BORDER_LEAST 24                 /* a colour's difference that is seen, or a clearness's */

/* how unlike two texels look: what is clear has no colour */
static s32 SeenApart(u32 a, u32 b) {
    s32 clearA;
    s32 clearB;

    clearA = dkr_rgba_a(a);
    clearB = dkr_rgba_a(b);
    return (abs((s32) dkr_rgba_r(a) * clearA - (s32) dkr_rgba_r(b) * clearB)
            + abs((s32) dkr_rgba_g(a) * clearA - (s32) dkr_rgba_g(b) * clearB)
            + abs((s32) dkr_rgba_b(a) * clearA - (s32) dkr_rgba_b(b) * clearB)) / 255 + abs(clearA - clearB);
}

/* Whether the first row or column of a picture does not go on from the last: where a face ends with one,
 * smooth texels let a line of the other show, which that cartridge's square ones do not */
static s32 HasBorder(const DkrImage *image, s32 down) {
    s32 length;
    s32 across;
    s32 least;
    s32 first;
    s32 second;
    s32 i;
    s32 j;
    s32 sum[2];
    u32 a;
    u32 b;

    length = down ? image->h : image->w;
    across = down ? image->w : image->h;
    if (length < 2) {
        return FALSE;
    }
    sum[0] = 0;
    sum[1] = 0;
    for (i = 0; i < 2; i++) {               /* over the edge, and next to it on either side */
        for (j = 0; j < across; j++) {
            for (least = 0; least < 2; least++) {
                first = i == 0 ? length - 1 : least ? length - 2 : 0;
                second = i == 0 ? 0 : first + 1;
                a = down ? image->rgba[first * image->w + j] : image->rgba[j * image->w + first];
                b = down ? image->rgba[second * image->w + j] : image->rgba[j * image->w + second];
                sum[i] += SeenApart(a, b);
            }
        }
    }
    return sum[0] > 2 * BORDER_LEAST * across && sum[0] > 2 * sum[1];
}

/* tint: what its colours are multiplied by, NULL: nothing. ends: sides after which it does not repeat */
static void PictureMake(const DsFile *file, u32 at, u32 palettes, s32 palette_count, const f32 *tint, s32 cut,
                        s32 ends, Picture *picture) {
    static const u8 sBits[8] = { 0, 8, 2, 4, 8, 0, 8, 16 };
    const u8 *head;
    const u8 *texels;
    const u8 *palette;
    Texture *texture;
    DkrImage *image;
    u32 colours;
    u32 colour;
    s32 format;
    s32 flags;
    s32 x;
    s32 y;
    s32 wide;
    s32 high;
    s32 glass;
    u32 sum[4];

    head = ds_part(file, at, 1, PICTURE_BYTES);
    format = le16(head + 8);
    flags = le16(head + 10);
    picture->width = le16(head + 16);
    picture->height = le16(head + 18);
    if (format > 7 || sBits[format] == 0 || (flags & PICTURE_EMPTY) || picture->width == 0 || picture->height == 0
        || picture->width > 512 || picture->height > 512) {
        conv_stop("file %d of the DS cartridge has a picture of format %d, %d by %d", file->number, format, picture->width,
                  picture->height);
    }
    texels = ds_part(file, at + PICTURE_BYTES, picture->width * picture->height * sBits[format] / 8, 1);
    palette = NULL;
    colours = 0;
    if (format != 7) {
        palette = PaletteFind(file, palettes, palette_count, le32(head + 4), &colours);
    }
    /* a side that is flipped repeats after two of them */
    wide = picture->width * ((flags & PICTURE_REPEAT_S) && (flags & PICTURE_FLIP_S) ? 2 : 1);
    high = picture->height * ((flags & PICTURE_REPEAT_T) && (flags & PICTURE_FLIP_T) ? 2 : 1);
    picture->repeatS = flags & PICTURE_REPEAT_S ? wide : 0;
    picture->repeatT = flags & PICTURE_REPEAT_T ? high : 0;
    picture->number = packCount(PACK_TEXTURE_2D);

    dkr_pack_begin(PACK_ID(PACK_TEXTURE_2D, picture->number));
    texture = dkr_pack_alloc(sizeof(Texture));
    image = dkr_image_new(wide, high);
    picture->clear = FALSE;
    glass = FALSE;
    for (y = 0; y < high; y++) {
        for (x = 0; x < wide; x++) {
            colour = TexelOf(format, texels,
                             (y < picture->height ? y : 2 * picture->height - 1 - y) * picture->width
                                 + (x < picture->width ? x : 2 * picture->width - 1 - x),
                             palette, colours, file->number);
            if (tint != NULL) {
                colour = dkr_rgba(Round(dkr_rgba_r(colour) * tint[0]), Round(dkr_rgba_g(colour) * tint[1]),
                                  Round(dkr_rgba_b(colour) * tint[2]), dkr_rgba_a(colour));
            }
            if (cut) {
                colour = dkr_rgba(dkr_rgba_r(colour), dkr_rgba_g(colour), dkr_rgba_b(colour), dkr_rgba_a(colour) < 128 ? 0 : 255);
            }
            image->rgba[y * wide + x] = colour;
            if (dkr_rgba_a(colour) != 255) {
                picture->clear = TRUE;
                glass |= dkr_rgba_a(colour) != 0;
            }
        }
    }
    memset(sum, 0, sizeof(sum));
    for (x = 0; x < wide * high; x++) {
        if (dkr_rgba_a(image->rgba[x]) == 255) {
            sum[0] += dkr_rgba_r(image->rgba[x]);
            sum[1] += dkr_rgba_g(image->rgba[x]);
            sum[2] += dkr_rgba_b(image->rgba[x]);
            sum[3]++;
        }
    }
    for (x = 0; x < 3; x++) {
        picture->mean[x] = sum[3] != 0 ? sum[x] / sum[3] : 0;
    }
    dsshape_edges(image);
    picture->format = glass ? FORMAT_GLASS : picture->clear && !cut ? FORMAT_CUT : FORMAT_SOLID;
    texture->width = wide;
    texture->height = high;
    texture->format = picture->format;
    texture->flags = TEX_REPEAT_LONG | (picture->repeatS ? 0 : TEX_CLAMP_S) | (picture->repeatT ? 0 : TEX_CLAMP_T) | ends;
    picture->borders = (picture->repeatS && HasBorder(image, FALSE) ? TEX_CLAMP_S : 0)
                       | (picture->repeatT && HasBorder(image, TRUE) ? TEX_CLAMP_T : 0);
    texture->frames = 1 << 8;
    texture->image = image;
    dkr_pack_end(texture);
}

Picture *dsshape_pictures_cut(const DsFile *file, u32 at, s32 cut, s32 *count) {
    const u8 *head;
    Picture *pictures;
    s32 i;

    head = ds_part(file, at, 1, 4);
    *count = le16(head);
    pictures = calloc(*count + 1, sizeof(Picture));
    if (pictures == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < *count; i++) {
        if (le16(ds_part(file, PictureAt(file, at, i), 1, PICTURE_BYTES) + 10) & PICTURE_EMPTY) {
            pictures[i].number = -1;
            continue;
        }
        PictureMake(file, PictureAt(file, at, i), PictureAt(file, at, *count), le16(head + 2), NULL, cut, 0,
                    &pictures[i]);
    }
    return pictures;
}

Picture *dsshape_pictures(const DsFile *file, u32 at, s32 *count) {
    return dsshape_pictures_cut(file, at, FALSE, count);
}

/* ---- the shape ---------------------------------------------------------------------------- */

#define TRACK_BYTES 0x30
#define BLOCK_BYTES 0x6C
#define BATCH_BYTES 12
#define TRIANGLE_BYTES 0x14
#define TEXTURE_WHOLE 256               /* a texture coordinate: once over the picture */

/* flags of a batch there */
#define DS_ON_ANOTHER 0x00000002        /* it lies in the plane of another: a line on the ground, a sign */
#define DS_HIDDEN 0x00000008
#define DS_SHADE_SHIFT 4                /* three bits: each of them makes a racer on it darker by as much */
#define DS_NOT_SOLID 0x00000100
#define DS_BOTH_SIDES 0x00000200
#define DS_WHEELS 0x00000400            /* ground: a wheel can stand on it */
#define DS_WATER 0x00020000
#define DS_NOT_PLANES 0x00040000        /* a plane flies through it */
#define DS_CARS_ONLY 0x00080000         /* and a hovercraft: the way behind a waterfall */

#define BACK_TO_BACK -0.99f             /* the cosine between two such faces */

/* the highest ground over a place that is not above a height; NO_GROUND: there is none */
f32 dsshape_ground_under(const Ground *ground, f32 x, f32 z, f32 top) {
    const Vertex *a;
    const Vertex *b;
    const Vertex *c;
    f32 whole;
    f32 partA;
    f32 partB;
    f32 y;
    f32 best;
    s32 i;

    best = NO_GROUND;
    for (i = 0; i < ground->count; i++) {
        a = &ground->corners[i][0];
        b = &ground->corners[i][1];
        c = &ground->corners[i][2];
        whole = (f32) (b->z - c->z) * (a->x - c->x) + (f32) (c->x - b->x) * (a->z - c->z);
        if (whole == 0.0f) {
            continue;
        }
        partA = ((b->z - c->z) * (x - c->x) + (c->x - b->x) * (z - c->z)) / whole;
        partB = ((c->z - a->z) * (x - c->x) + (a->x - c->x) * (z - c->z)) / whole;
        if (partA < 0.0f || partB < 0.0f || partA + partB > 1.0f) {
            continue;
        }
        y = c->y + (a->y - c->y) * partA + (b->y - c->y) * partB;
        if (y <= top && y > best) {
            best = y;
        }
    }
    return best;
}

void dsshape_ground(const Shape *shape, Ground *ground) {
    const Face *face;
    s32 i;
    s32 j;

    for (i = 0; i < shape->count; i++) {
        ground->corners = realloc(ground->corners, (ground->count + shape->blocks[i].count) * sizeof(ground->corners[0]));
        if (ground->corners == NULL) {
            conv_stop("out of memory");
        }
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->ground) {
                memcpy(ground->corners[ground->count++], face->corners, sizeof(ground->corners[0]));
            }
        }
    }
}

/* Whether its corners are on one line. That cartridge has some: they show nothing, and as they face
 * nowhere a racer would stop dead at them */
static s32 IsEmpty(const Face *face) {
    const Vertex *corners = face->corners;
    s32 ax = corners[1].x - corners[0].x;
    s32 ay = corners[1].y - corners[0].y;
    s32 az = corners[1].z - corners[0].z;
    s32 bx = corners[2].x - corners[0].x;
    s32 by = corners[2].y - corners[0].y;
    s32 bz = corners[2].z - corners[0].z;

    return (s64)ay * bz == (s64)az * by && (s64)az * bx == (s64)ax * bz && (s64)ax * by == (s64)ay * bx;
}

/* A face from a triangle there: its texture coordinates are counted from the first repeat it touches */
static void FaceRead(const DsFile *file, const u8 *triangle, u32 block, u32 flags, const Picture *pictures, s32 count, Face *face) {
    /* a fifth darker for each bit there, in eighths here */
    static const u8 sShades[8] = { 0, 2, 2, 3, 2, 3, 3, 4 };
    const u8 *head;
    const u8 *from;
    const Picture *picture;
    u32 corners;
    u32 uvs;
    u32 colours;
    u32 colour;
    s32 least;
    s32 most;
    s32 shift;
    s32 side;
    s32 repeat;
    s32 at[3];
    s32 i;
    s32 j;

    head = ds_part(file, block, 1, BLOCK_BYTES);
    corners = le32(triangle + 8);
    uvs = le32(triangle + 12);
    colours = le32(triangle + 16);
    face->texture = (s16) le16(triangle) < 0 ? -1 : (s16) le16(triangle) >> 1;
    if (face->texture >= count) {
        conv_stop("file %d of the DS cartridge has a triangle with texture %d of %d", file->number, face->texture, count);
    }
    picture = face->texture < 0 ? NULL : &pictures[face->texture];
    for (i = 0; i < 3; i++) {
        from = ds_part(file, block + le32(head + 0x14) + (corners >> i * 10 & 0x3FF) * 6, 1, 6);
        face->corners[i].x = (s16) le16(from) + (s32) le32(head + 0x30);
        face->corners[i].y = (s16) le16(from + 2) + (s32) le32(head + 0x34);
        face->corners[i].z = (s16) le16(from + 4) + (s32) le32(head + 0x38);
        colour = le16(ds_part(file, block + le32(head + 0x1C) + (colours >> i * 10 & 0x3FF) * 2, 1, 2));
        face->corners[i].r = dkr_c5(colour);
        face->corners[i].g = dkr_c5(colour >> 5);
        face->corners[i].b = dkr_c5(colour >> 10);
        face->corners[i].a = 255;
    }
    for (j = 0; j < 2 && picture != NULL; j++) {
        side = j == 0 ? picture->width : picture->height;
        repeat = (j == 0 ? picture->repeatS : picture->repeatT) * COORDINATE_ONE;
        for (i = 0; i < 3; i++) {
            from = ds_part(file, block + le32(head + 0x18) + (uvs >> i * 10 & 0x3FF) * 4, 1, 4);
            at[i] = (s16) le16(from + j * 2) * side * COORDINATE_ONE / TEXTURE_WHOLE;
        }
        least = MIN(at[0], MIN(at[1], at[2]));
        most = MAX(at[0], MAX(at[1], at[2]));
        shift = 0;
        if (repeat != 0) {                  /* from 0 on, or a little below it when that is too far */
            shift = (least >= 0 ? least / repeat : -((repeat - 1 - least) / repeat)) * repeat;
            while (most - shift > 0x7FFF) {
                shift += repeat;
            }
        }
        if (least - shift < -0x8000 || most - shift > 0x7FFF) {
            conv_stop("file %d of the DS cartridge has a triangle with too much of a texture", file->number);
        }
        for (i = 0; i < 3; i++) {
            face->uv[i][j] = at[i] - shift;
        }
    }

    face->cell = -1;
    face->look = flags & DS_BOTH_SIDES ? TRIANGLE_BOTH_SIDES : 0;
    face->solid = FALSE;
    face->passed = 0;
    face->ground = (flags & (DS_WHEELS | DS_WATER)) != 0 && (s16) le16(triangle + 4) > 0;
    face->second = picture != NULL && picture->clear;
    if (flags & DS_WATER) {
        face->flags = BATCH_STILL_WATER;
        face->second = TRUE;
    } else if (flags & DS_HIDDEN) {         /* not solid: only that cartridge's waves know it */
        face->solid = !(flags & DS_NOT_SOLID);
        face->flags = BATCH_HIDDEN | (face->solid ? 0 : BATCH_NO_WALLS) | (flags & DS_WHEELS ? 0 : BATCH_WALL);
        face->texture = -1;
        face->second = TRUE;
        if (face->solid && (flags & (DS_NOT_PLANES | DS_CARS_ONLY))) {
            face->passed = flags & DS_CARS_ONLY ? SURFACE_CARS_ONLY : SURFACE_NOT_PLANES;
        }
    } else {
        face->solid = !(flags & DS_NOT_SOLID);
        face->flags = (face->solid ? 0 : BATCH_NO_WALLS) | (flags & DS_WHEELS ? 0 : BATCH_WALL)
                      | sShades[flags >> DS_SHADE_SHIFT & 7] << BATCH_SHADE_SHIFT;
        if (flags & DS_ON_ANOTHER) {        /* drawn with the solid ones, clear or not */
            face->flags |= BATCH_BIT_11;
            face->second = FALSE;
        } else if (picture != NULL && picture->format == FORMAT_CUT) {
            face->flags |= BATCH_BIT_4;     /* solid but for the holes in its picture: it hides what is behind it */
        }
    }
}

static void BoxAdd(BoundingBox *box, const Vertex *vertex) {
    box->x1 = MIN(box->x1, vertex->x);
    box->y1 = MIN(box->y1, vertex->y);
    box->z1 = MIN(box->z1, vertex->z);
    box->x2 = MAX(box->x2, vertex->x);
    box->y2 = MAX(box->y2, vertex->y);
    box->z2 = MAX(box->z2, vertex->z);
}

static void BlockRead(const DsFile *file, u32 at, const Picture *pictures, s32 count, ShapeBlock *block) {
    static const BoundingBox sNone = { 0x7FFF, 0x7FFF, 0x7FFF, -0x8000, -0x8000, -0x8000 };
    const u8 *head;
    const u8 *batch;
    const u8 *triangle;
    s32 batches;
    s32 i;
    u32 j;
    s32 k;

    head = ds_part(file, at, 1, BLOCK_BYTES);
    batches = le16(head + 4);
    batch = ds_part(file, at + BLOCK_BYTES, batches, BATCH_BYTES);
    block->count = 0;
    for (i = 0; i < batches; i++) {
        block->count += le16(batch + i * BATCH_BYTES + 2);
    }
    if (block->count == 0) {
        conv_stop("file %d of the DS cartridge has a block without a triangle", file->number);
    }
    block->waves = FALSE;
    block->faces = calloc(block->count, sizeof(Face));
    if (block->faces == NULL) {
        conv_stop("out of memory");
    }
    block->box = sNone;
    k = 0;
    for (i = 0; i < batches; i++, batch += BATCH_BYTES) {
        triangle = ds_part(file, at + le32(head + 0xC) + le16(batch) * TRIANGLE_BYTES, le16(batch + 2), TRIANGLE_BYTES);
        for (j = 0; j < le16(batch + 2); j++, triangle += TRIANGLE_BYTES) {
            FaceRead(file, triangle, at, le32(batch + 4), pictures, count, &block->faces[k]);
            if (IsEmpty(&block->faces[k])) {
                memset(&block->faces[k], 0, sizeof(Face));
                continue;
            }
            BoxAdd(&block->box, &block->faces[k].corners[0]);
            BoxAdd(&block->box, &block->faces[k].corners[1]);
            BoxAdd(&block->box, &block->faces[k].corners[2]);
            k++;
        }
    }
    block->count = k;
    if (k == 0) {
        conv_stop("file %d of the DS cartridge has a block without a triangle", file->number);
    }
    /* a place on a block's edge is in no block (blockAt) */
    block->box.x1--;
    block->box.x2++;
    block->box.z1--;
    block->box.z2++;
}

/* ---- the moving water: cut at the lines of a grid (tracks/wavegrid.c) */

#define CUT_CORNERS 8
#define CELL_DROPPED -2

/* a corner where an edge crosses a line of the grid. Which end comes first makes no difference: the
 * triangles on both sides of the edge get the same one */
static void EdgeCut(const Vertex *a, const s16 *uvA, const Vertex *b, const s16 *uvB, s32 alongZ, s32 line, Vertex *made,
                    s16 *uv) {
    const Vertex *c;
    const s16 *uvC;
    f32 t;

    if (b->x < a->x || (b->x == a->x && b->z < a->z)) {
        c = a;
        a = b;
        b = c;
        uvC = uvA;
        uvA = uvB;
        uvB = uvC;
    }
    t = alongZ ? (f32) (line - a->z) / (b->z - a->z) : (f32) (line - a->x) / (b->x - a->x);
    made->x = alongZ ? Round(a->x + (b->x - a->x) * t) : line;
    made->y = Round(a->y + (b->y - a->y) * t);
    made->z = alongZ ? line : Round(a->z + (b->z - a->z) * t);
    made->r = Round(a->r + (b->r - a->r) * t);
    made->g = Round(a->g + (b->g - a->g) * t);
    made->b = Round(a->b + (b->b - a->b) * t);
    made->a = 255;
    uv[0] = Round(uvA[0] + (uvB[0] - uvA[0]) * t);
    uv[1] = Round(uvA[1] + (uvB[1] - uvA[1]) * t);
}

/* keeps what of a polygon lies on one side of a line. Exit: its corners' number */
static s32 SideKeep(Vertex *corners, s16 uv[][2], s32 count, s32 alongZ, s32 line, s32 sign) {
    Vertex from[CUT_CORNERS];
    s16 fromUv[CUT_CORNERS][2];
    s32 made;
    s32 now;
    s32 then;
    s32 i;
    s32 j;

    memcpy(from, corners, count * sizeof(Vertex));
    memcpy(fromUv, uv, count * sizeof(fromUv[0]));
    made = 0;
    for (i = 0; i < count; i++) {
        j = (i + 1) % count;
        now = ((alongZ ? from[i].z : from[i].x) - line) * sign;
        then = ((alongZ ? from[j].z : from[j].x) - line) * sign;
        if (now >= 0) {
            corners[made] = from[i];
            memcpy(uv[made++], fromUv[i], sizeof(uv[0]));
        }
        if ((now > 0 && then < 0) || (now < 0 && then > 0)) {
            EdgeCut(&from[i], fromUv[i], &from[j], fromUv[j], alongZ, line, &corners[made], uv[made]);
            made++;
        }
    }
    return made;
}

static s32 CellOf(s32 place, s32 origin, s32 size) {
    place -= origin;
    return place >= 0 ? place / size : -((size - 1 - place) / size);
}

/* a block's water, level by level: what is not level stays still */
static void WaterCut(ShapeBlock *block, s32 originX, s32 originZ) {
    Vertex corners[CUT_CORNERS];
    s16 uv[CUT_CORNERS][2];
    Face *face;
    Face *made;
    s32 room;
    s32 before;
    s32 count;
    s32 left;
    s32 right;
    s32 near;
    s32 far;
    s32 x;
    s32 z;
    s32 i;
    s32 j;

    before = block->count;
    room = before;
    for (i = 0; i < before; i++) {
        face = &block->faces[i];
        if (!(face->flags & BATCH_WATER) || face->corners[0].y != face->corners[1].y
            || face->corners[0].y != face->corners[2].y) {
            continue;
        }
        left = CellOf(MIN(face->corners[0].x, MIN(face->corners[1].x, face->corners[2].x)), originX, WAVE_CELL);
        right = CellOf(MAX(face->corners[0].x, MAX(face->corners[1].x, face->corners[2].x)) - 1, originX, WAVE_CELL);
        near = CellOf(MIN(face->corners[0].z, MIN(face->corners[1].z, face->corners[2].z)), originZ, WAVE_CELL);
        far = CellOf(MAX(face->corners[0].z, MAX(face->corners[1].z, face->corners[2].z)) - 1, originZ, WAVE_CELL);
        for (z = near; z <= far; z++) {
            for (x = left; x <= right; x++) {
                face = &block->faces[i];
                memcpy(corners, face->corners, sizeof(face->corners));
                memcpy(uv, face->uv, sizeof(face->uv));
                count = SideKeep(corners, uv, 3, FALSE, originX + x * WAVE_CELL, 1);
                count = SideKeep(corners, uv, count, FALSE, originX + (x + 1) * WAVE_CELL, -1);
                count = SideKeep(corners, uv, count, TRUE, originZ + z * WAVE_CELL, 1);
                count = SideKeep(corners, uv, count, TRUE, originZ + (z + 1) * WAVE_CELL, -1);
                for (j = 2; j < count; j++) {
                    if (((s32) corners[j - 1].x - corners[0].x) * ((s32) corners[j].z - corners[0].z)
                        == ((s32) corners[j].x - corners[0].x) * ((s32) corners[j - 1].z - corners[0].z)) {
                        continue;
                    }
                    if (block->count == room) {
                        room += room / 2 + 16;
                        block->faces = realloc(block->faces, room * sizeof(Face));
                        if (block->faces == NULL) {
                            conv_stop("out of memory");
                        }
                    }
                    made = &block->faces[block->count++];
                    *made = block->faces[i];
                    made->corners[0] = corners[0];
                    made->corners[1] = corners[j - 1];
                    made->corners[2] = corners[j];
                    memcpy(made->uv[0], uv[0], sizeof(uv[0]));
                    memcpy(made->uv[1], uv[j - 1], sizeof(uv[0]));
                    memcpy(made->uv[2], uv[j], sizeof(uv[0]));
                    made->flags |= BATCH_MOVING_WATER;
                    made->cell = (z & 0xFF) << 8 | (x & 0xFF);
                    block->waves = TRUE;
                }
            }
        }
        block->faces[i].cell = CELL_DROPPED;
    }
    for (i = 0, j = 0; i < block->count; i++) {
        if (block->faces[i].cell != CELL_DROPPED) {
            block->faces[j++] = block->faces[i];
        }
    }
    block->count = j;
}

/* no cell has water of two heights: a cell is one patch of the waves */
static void WaterCheck(const ShapeBlock *blocks, s32 count, s32 track) {
    s32 levels[256][2];
    const Face *face;
    s32 known;
    s32 i;
    s32 j;
    s32 k;

    known = 0;
    for (i = 0; i < count; i++) {
        for (j = 0; j < blocks[i].count; j++) {
            face = &blocks[i].faces[j];
            if (face->cell < 0) {
                continue;
            }
            for (k = 0; k < known && levels[k][0] != face->cell; k++) {
            }
            if (k == 256 || (k < known && levels[k][1] != face->corners[0].y)) {
                conv_stop("file %d of the DS cartridge has water at %d and at %d in one cell of its waves", track, levels[k & 255][1],
                          face->corners[0].y);
            }
            if (k == known) {
                levels[known][0] = face->cell;
                levels[known++][1] = face->corners[0].y;
            }
        }
    }
}

/* That cartridge colours its water by the corners, and the waves have colours of their own there: so the
 * moving water gets a picture that has the corners' mean colour, and the corners what is left of theirs.
 * Exit: the last of the pictures, their number one more; the faces that have it */
static void WaterColour(const DsFile *file, u32 at, ShapeBlock *blocks, s32 blocks_count, Picture *pictures, s32 *count,
                        s32 track) {
    f32 mean[3];
    Vertex *corner;
    Face *face;
    s32 texture;
    s32 corners;
    s32 i;
    s32 j;
    s32 k;

    memset(mean, 0, sizeof(mean));
    texture = -1;
    corners = 0;
    for (i = 0; i < blocks_count; i++) {
        for (j = 0; j < blocks[i].count; j++) {
            face = &blocks[i].faces[j];
            if (face->cell < 0) {
                continue;
            }
            if (face->texture < 0 || (texture >= 0 && texture != face->texture)) {
                conv_stop("file %d of the DS cartridge has moving water of more than one picture", track);
            }
            texture = face->texture;
            for (k = 0; k < 3; k++, corners++) {
                mean[0] += face->corners[k].r / 255.0f;
                mean[1] += face->corners[k].g / 255.0f;
                mean[2] += face->corners[k].b / 255.0f;
            }
        }
    }
    if (texture < 0) {
        return;
    }
    for (k = 0; k < 3; k++) {
        mean[k] = MAX(mean[k] / corners, 1.0f / 255.0f);
    }
    PictureMake(file, PictureAt(file, at, texture), PictureAt(file, at, *count), le16(ds_part(file, at, 1, 4) + 2), mean,
                FALSE, 0, &pictures[*count]);
    for (i = 0; i < blocks_count; i++) {
        for (j = 0; j < blocks[i].count; j++) {
            face = &blocks[i].faces[j];
            for (k = 0; k < 3 && face->cell >= 0; k++) {
                corner = &face->corners[k];
                corner->r = MIN(255, Round(corner->r / mean[0]));
                corner->g = MIN(255, Round(corner->g / mean[1]));
                corner->b = MIN(255, Round(corner->b / mean[2]));
            }
            if (face->cell >= 0) {
                face->texture = *count;
            }
        }
    }
    (*count)++;
}

/* how often the water's texture repeats over a cell, as it does on the track. along: 0 u and x, 1 v and z */
static s32 WaterRepeat(const ShapeBlock *blocks, s32 count, const Picture *pictures, s32 along) {
    const Face *face;
    f32 whole;
    f32 slope;
    f32 du[2];
    f32 dx[2];
    f32 dz[2];
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < count; i++) {
        for (j = 0; j < blocks[i].count; j++) {
            face = &blocks[i].faces[j];
            if (face->cell < 0 || face->texture < 0) {
                continue;
            }
            for (k = 0; k < 2; k++) {
                du[k] = face->uv[k + 1][along] - face->uv[0][along];
                dx[k] = face->corners[k + 1].x - face->corners[0].x;
                dz[k] = face->corners[k + 1].z - face->corners[0].z;
            }
            whole = dx[0] * dz[1] - dx[1] * dz[0];
            slope = along ? (dx[0] * du[1] - dx[1] * du[0]) / whole : (du[0] * dz[1] - du[1] * dz[0]) / whole;
            slope *= (f32) WAVE_CELL / COORDINATE_ONE
                     / (along ? pictures[face->texture].height : pictures[face->texture].width);
            return MAX(1, MIN(16, Round(fabsf(slope))));
        }
    }
    return 1;
}

static s32 SamePlace(const Vertex *a, const Vertex *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static s32 SameVertex(const Vertex *a, const Vertex *b) {
    return SamePlace(a, b) && a->r == b->r && a->g == b->g && a->b == b->b && a->a == b->a;
}

/* They share an edge and lie back to back: one wall with two sides. A plane that stands on that edge
 * between them does not exist (tracks/blockplanes.c), so they are no neighbours */
static s32 BackToBack(const Face *a, const Face *b) {
    f32 along[2][2][3];
    f32 normal[2][3];
    f32 lengths[2];
    const Vertex *corners;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        corners = i == 0 ? a->corners : b->corners;
        for (j = 0; j < 2; j++) {
            along[i][j][0] = corners[j + 1].x - corners[0].x;
            along[i][j][1] = corners[j + 1].y - corners[0].y;
            along[i][j][2] = corners[j + 1].z - corners[0].z;
        }
        for (j = 0; j < 3; j++) {
            normal[i][j] = along[i][0][(j + 1) % 3] * along[i][1][(j + 2) % 3] - along[i][0][(j + 2) % 3] * along[i][1][(j + 1) % 3];
        }
        lengths[i] = sqrtf(normal[i][0] * normal[i][0] + normal[i][1] * normal[i][1] + normal[i][2] * normal[i][2]);
    }
    return normal[0][0] * normal[1][0] + normal[0][1] * normal[1][1] + normal[0][2] * normal[1][2] <= BACK_TO_BACK * lengths[0] * lengths[1];
}

/* Which triangle lies on the other side of each edge, of those one meets; its own number where none does */
static void FacetsMake(LevelBlock *block, Face **faces) {
    s32 count;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    count = block->triangleCount;
    block->facets = dkr_pack_alloc(count * sizeof(CollisionFacet));
    for (i = 0; i < count; i++) {
        block->facets[i].plane = i;
        for (k = 0; k < 3; k++) {
            block->facets[i].edges[k] = i;
        }
    }
    for (i = 0; i < count; i++) {
        for (k = 0; k < 3; k++) {
            if (!faces[i]->solid || block->facets[i].edges[k] != i) {
                continue;
            }
            for (j = i + 1; j < count && block->facets[i].edges[k] == i; j++) {
                for (m = 0; m < 3 && faces[j]->solid; m++) {
                    if (block->facets[j].edges[m] == j && SamePlace(&faces[i]->corners[k], &faces[j]->corners[(m + 1) % 3])
                        && SamePlace(&faces[i]->corners[(k + 1) % 3], &faces[j]->corners[m]) && !BackToBack(faces[i], faces[j])) {
                        block->facets[i].edges[k] = j;
                        block->facets[j].edges[m] = i;
                        break;
                    }
                }
            }
        }
    }
}

/* the order a block's faces are drawn in: what lies on others comes after them */
#define PASS_SOLID 0
#define PASS_ON_ANOTHER 1
#define PASS_CLEAR 2
#define PASSES 3

static s32 PassOf(const Face *face) {
    return face->second ? PASS_CLEAR : face->flags & BATCH_BIT_11 ? PASS_ON_ANOTHER : PASS_SOLID;
}

/* The faces of one look go into batches of so many vertices as can be drawn at once; first come those
 * that are drawn first */
static void BlockMake(LevelBlock *block, ShapeBlock *from, s32 number) {
    Face **order;                       /* as they lie in the batches */
    Vertex *vertices;
    TriangleBatch *batches;
    Triangle *triangle;
    Face *face;
    Face *other;
    s32 pass;
    s32 made;
    s32 vertex;
    s32 batch;
    s32 used;
    s32 open;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    order = calloc(from->count, sizeof(Face *));
    vertices = calloc(from->count * 3, sizeof(Vertex));
    batches = calloc(from->count + 1, sizeof(TriangleBatch));
    if (order == NULL || vertices == NULL || batches == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < from->count; i++) {
        from->faces[i].batch = -1;
    }
    made = 0;
    vertex = 0;
    batch = 0;
    for (pass = 0; pass < PASSES; pass++) {
        for (i = 0; i < from->count; i++) {
            face = &from->faces[i];
            if (PassOf(face) != pass || face->batch >= 0) {
                continue;
            }
            open = FALSE;
            used = 0;
            for (j = i; j < from->count; j++) {
                other = &from->faces[j];
                if (PassOf(other) != pass || other->batch >= 0 || other->texture != face->texture || other->flags != face->flags
                    || other->cell != face->cell || other->frame != face->frame) {
                    continue;
                }
                if (!open || used + 3 > BATCH_VERTICES) {
                    batches[batch].textureIndex = face->texture < 0 ? BATCH_NO_TEXTURE : face->texture;
                    batches[batch].vertexStart = vertex;
                    batches[batch].triangleStart = made;
                    batches[batch].flags = face->flags;
                    batches[batch].frame = face->frame;
                    batch++;
                    open = TRUE;
                    used = 0;
                }
                for (k = 0; k < 3; k++) {
                    for (m = 0; m < used && !SameVertex(&vertices[vertex - used + m], &other->corners[k]); m++) {
                    }
                    if (m == used) {
                        vertices[vertex++] = other->corners[k];
                        used++;
                    }
                    other->at[k] = m;
                }
                other->batch = batch - 1;
                order[made++] = other;
            }
        }
        if (pass == PASS_ON_ANOTHER) {
            if (batch > 255) {
                conv_stop("file %d of the DS cartridge has a block of %d batches", number, batch);
            }
            block->opaqueBatchCount = batch;
        }
    }
    batches[batch].vertexStart = vertex;
    batches[batch].triangleStart = made;
    if (vertex > 0x7FFF) {
        conv_stop("file %d of the DS cartridge has a block of %d vertices", number, vertex);
    }

    block->vertexCount = vertex;
    block->triangleCount = made;
    block->batchCount = batch;
    block->vertices = dkr_pack_alloc(vertex * sizeof(Vertex));
    memcpy(block->vertices, vertices, vertex * sizeof(Vertex));
    block->batches = dkr_pack_alloc((batch + 1) * sizeof(TriangleBatch));
    memcpy(block->batches, batches, (batch + 1) * sizeof(TriangleBatch));
    block->triangles = dkr_pack_alloc(made * sizeof(Triangle));
    for (i = 0; i < made; i++) {
        triangle = &block->triangles[i];
        triangle->vi.s.flags = order[i]->look;
        triangle->vi.s.vi0 = order[i]->at[0];
        triangle->vi.s.vi1 = order[i]->at[1];
        triangle->vi.s.vi2 = order[i]->at[2];
        triangle->u0 = order[i]->uv[0][0];
        triangle->v0 = order[i]->uv[0][1];
        triangle->u1 = order[i]->uv[1][0];
        triangle->v1 = order[i]->uv[1][1];
        triangle->u2 = order[i]->uv[2][0];
        triangle->v2 = order[i]->uv[2][1];
    }
    FacetsMake(block, order);
    free(order);
    free(vertices);
    free(batches);
}

/* one side of a box along x, y or z */
static s32 BoxSide(const BoundingBox *box, s32 axis, s32 end) {
    switch (axis) {
    case 0:
        return end ? box->x2 : box->x1;
    case 1:
        return end ? box->y2 : box->y1;
    default:
        return end ? box->z2 : box->z1;
    }
}

/* The tree that sorts blocks from near to far cuts them into two halves again and again, each a row of
 * numbers. So the blocks are put in that order here. A cut is best where the boxes reach least over it,
 * then where the halves are most alike. Entry: the blocks from first to last in order, which are
 * reordered; exit: the node's number */
static s32 TreeMake(LevelModel *level, const ShapeBlock *blocks, s32 *order, s32 first, s32 last, s32 *nodes) {
    s32 kept[BLOCKS];
    BlockTreeNode *node;
    s32 axis;
    s32 value;
    s32 over;
    s32 low;
    s32 cost;
    s32 best;
    s32 number;
    s32 i;
    s32 j;
    s32 m;

    number = (*nodes)++;
    node = &level->tree[number];
    best = 0x7FFFFFFF;
    for (axis = 0; axis < 3; axis++) {
        for (i = first; i <= last; i++) {
            value = BoxSide(&blocks[order[i]].box, axis, 0);
            over = 0;
            low = 0;
            for (j = first; j <= last; j++) {
                if (BoxSide(&blocks[order[j]].box, axis, 0) + BoxSide(&blocks[order[j]].box, axis, 1) < 2 * value) {
                    low++;
                    over += MAX(0, BoxSide(&blocks[order[j]].box, axis, 1) - value);
                } else {
                    over += MAX(0, value - BoxSide(&blocks[order[j]].box, axis, 0));
                }
            }
            if (low == 0 || low == last - first + 1) {
                continue;
            }
            cost = over * BLOCKS + abs(last - first + 1 - 2 * low);
            if (axis == 1) {
                cost += BLOCKS * 100;   /* what lies above another is seldom hidden by it here */
            }
            if (cost < best) {
                best = cost;
                node->axis = axis;
                node->value = value;
                node->split = first + low;
            }
        }
    }
    if (best == 0x7FFFFFFF) {
        node->axis = 0;                 /* all in one place: any order will do */
        node->split = first + (last - first + 1) / 2;
        node->value = blocks[order[node->split]].box.x1;
    }
    m = first;
    for (j = 0; j < 2 && best != 0x7FFFFFFF; j++) {
        for (i = first; i <= last; i++) {
            low = BoxSide(&blocks[order[i]].box, node->axis, 0) + BoxSide(&blocks[order[i]].box, node->axis, 1) < 2 * node->value;
            if (low == (j == 0)) {
                kept[m++] = order[i];
            }
        }
    }
    for (i = first; i < m; i++) {
        order[i] = kept[i];
    }
    node->below = node->split - 1 > first ? TreeMake(level, blocks, order, first, node->split - 1, nodes) : -1;
    node->above = last > node->split ? TreeMake(level, blocks, order, node->split, last, nodes) : -1;
    return number;
}

/* ---- all of it ------------------------------------------------------------------------------ */

static void SkinAdd(Shape *shape, const Picture *picture, s32 surface) {
    LevelTexture *skin;

    if (shape->skinCount >= BATCH_NO_TEXTURE) {
        conv_stop("file %d of the DS cartridge needs too many textures", shape->file.number);
    }
    if (picture->number < 0) {
        conv_stop("file %d of the DS cartridge has an empty texture", shape->file.number);
    }
    skin = &shape->skins[shape->skinCount++];
    memset(skin, 0, sizeof(LevelTexture));
    skin->number = picture->number;
    skin->width = picture->width;
    skin->height = picture->height;
    skin->format = picture->format;
    skin->surface = surface;
}

void dsshape_read(s32 number, Shape *shape) {
    const u8 *head;
    const u8 *from;
    u32 words;
    u32 word;
    s32 count;
    s32 i;

    memset(shape, 0, sizeof(Shape));
    shape->file = ds_file(number, TYPE_TRACK);
    head = ds_part(&shape->file, 0, 1, TRACK_BYTES);
    count = le32(head);
    words = le32(head + 0x14);
    if (count < 1 || count > BLOCKS || words != ((u32) count + 31) / 32) {
        conv_stop("file %d of the DS cartridge has %d blocks", number, count);
    }
    shape->count = count;
    shape->pictures = dsshape_pictures(&shape->file, le32(head + 0x1C), &shape->pictureCount);
    if ((u32) shape->pictureCount != le32(head + 0x18)) {
        conv_stop("file %d of the DS cartridge has %d textures", number, shape->pictureCount);
    }
    from = ds_part(&shape->file, le32(head + 8), shape->pictureCount, 2);
    for (i = 0; i < shape->pictureCount; i++) {
        SkinAdd(shape, &shape->pictures[i], le16(from + i * 2) >> 11);
    }
    from = ds_part(&shape->file, le32(head + 4), count, 4);
    for (i = 0; i < count; i++) {
        BlockRead(&shape->file, le32(head + 4) + le32(from + i * 4), shape->pictures, shape->pictureCount, &shape->blocks[i]);
        shape->blocks[i].seen = 1ull << i;
        for (word = 0; word < words; word++) {
            shape->blocks[i].seen |= (u64) le32(ds_part(&shape->file, le32(head + 0x10) + (i * words + word) * 4, 1, 4)) << word * 32;
        }
    }
}

/* a face that shows a picture more than once and stops at its end stops half a texel before that */
static void EndsKeep(Face *face, s32 side, s32 length) {
    s32 least;
    s32 most;
    s32 k;

    least = MIN(face->uv[0][side], MIN(face->uv[1][side], face->uv[2][side]));
    most = MAX(face->uv[0][side], MAX(face->uv[1][side], face->uv[2][side]));
    if (most - least <= COORDINATE_ONE) {
        return;
    }
    for (k = 0; k < 3; k++) {
        if (face->uv[k][side] % length != 0) {
            continue;
        }
        if (face->uv[k][side] == least) {
            face->uv[k][side] += COORDINATE_ONE / 2;
        } else if (face->uv[k][side] == most) {
            face->uv[k][side] -= COORDINATE_ONE / 2;
        }
    }
}

/* The faces that show a picture once, up to an end that does not go on into its beginning, get one that
 * ends there */
void dsshape_borders(Shape *shape) {
    s16 made[BATCH_NO_TEXTURE][4];
    Picture picture;
    Face *face;
    u32 list;
    s32 borders;
    s32 ends;
    s32 which;
    s32 count;
    s32 i;
    s32 j;
    s32 k;

    memset(made, 0xFF, sizeof(made));
    list = le32(ds_part(&shape->file, 0, 1, TRACK_BYTES) + 0x1C);
    count = le16(ds_part(&shape->file, list, 1, 4));
    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->texture < 0 || face->texture >= count || (face->flags & BATCH_WATER)) {
                continue;
            }
            borders = shape->pictures[face->texture].borders;
            if (shape->slides[face->texture] != 0) {
                borders &= ~TEX_CLAMP_T;    /* its other end comes along */
            }
            ends = borders;
            for (k = 0; k < 3; k++) {
                if (face->uv[k][0] < 0 || face->uv[k][0] > shape->pictures[face->texture].repeatS * COORDINATE_ONE) {
                    ends &= ~TEX_CLAMP_S;
                }
                if (face->uv[k][1] < 0 || face->uv[k][1] > shape->pictures[face->texture].repeatT * COORDINATE_ONE) {
                    ends &= ~TEX_CLAMP_T;
                }
            }
            if (borders & ~ends & TEX_CLAMP_S) {
                EndsKeep(face, 0, shape->pictures[face->texture].repeatS * COORDINATE_ONE);
            }
            if (borders & ~ends & TEX_CLAMP_T) {
                EndsKeep(face, 1, shape->pictures[face->texture].repeatT * COORDINATE_ONE);
            }
            if (ends == 0) {
                continue;
            }
            which = (ends & TEX_CLAMP_S ? 1 : 0) | (ends & TEX_CLAMP_T ? 2 : 0);
            if (made[face->texture][which] < 0) {
                PictureMake(&shape->file, PictureAt(&shape->file, list, face->texture), PictureAt(&shape->file, list, count),
                            le16(ds_part(&shape->file, list, 1, 4) + 2), NULL, FALSE, ends, &picture);
                made[face->texture][which] = shape->skinCount;
                shape->slides[shape->skinCount] = shape->slides[face->texture];
                SkinAdd(shape, &picture, shape->skins[face->texture].surface);
            }
            face->texture = made[face->texture][which];
        }
    }
}

void dsshape_free(Shape *shape) {
    s32 i;

    for (i = 0; i < shape->count; i++) {
        free(shape->blocks[i].faces);
    }
    free(shape->pictures);
}

/* The kind of ground is a texture's, also of what is not drawn. Any picture will do */
void dsshape_passed(Shape *shape) {
    s32 made[2] = { -1, -1 };
    Face *face;
    s32 which;
    s32 i;
    s32 j;

    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (face->passed == 0 || face->texture >= 0) {
                continue;
            }
            which = face->passed == SURFACE_CARS_ONLY;
            if (made[which] < 0) {
                if (shape->skinCount == 0 || shape->skinCount >= BATCH_NO_TEXTURE) {
                    conv_stop("file %d of the DS cartridge has no room for the kind of its walls", shape->file.number);
                }
                made[which] = shape->skinCount++;
                shape->skins[made[which]] = shape->skins[0];
                shape->skins[made[which]].surface = face->passed;
            }
            face->texture = made[which];
        }
    }
}

/* a hidden sheet that is not solid: that cartridge draws waves of its own there */
static s32 IsSheet(const Face *face) {
    return (face->flags & BATCH_HIDDEN) && !face->solid;
}

void dsshape_sheets(Shape *shape) {
    Face *face;
    s32 i;
    s32 j;

    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (IsSheet(face)) {
                face->flags = BATCH_STILL_WATER | BATCH_HIDDEN;
            }
        }
    }
}

void dsshape_make(Shape *shape, LevelModel *level) {
    s32 order[BLOCKS];
    ShapeBlock *block;
    BoundingBox all;
    s32 count;
    s32 row;
    s32 nodes;
    s32 i;
    s32 j;

    count = shape->count;
    for (i = 0; i < count; i++) {
        order[i] = i;
    }
    level->textureCount = shape->skinCount;
    level->textures = dkr_pack_alloc(shape->skinCount * sizeof(LevelTexture));
    memcpy(level->textures, shape->skins, shape->skinCount * sizeof(LevelTexture));
    level->blockCount = count;
    level->ownWater = TRUE;
    if (count > 1) {
        level->tree = dkr_pack_alloc((count - 1) * sizeof(BlockTreeNode));
        nodes = 0;
        TreeMake(level, shape->blocks, order, 0, count - 1, &nodes);
    }
    level->blocks = dkr_pack_alloc(count * sizeof(LevelBlock));
    level->bounds = dkr_pack_alloc(count * sizeof(BoundingBox));
    row = (count + 7) / 8;
    level->visible = dkr_pack_alloc(count * row);
    all = shape->blocks[0].box;
    for (i = 0; i < count; i++) {
        block = &shape->blocks[order[i]];
        BlockMake(&level->blocks[i], block, shape->file.number);
        level->blocks[i].hasWaves = block->waves;
        level->bounds[i] = block->box;
        level->blocks[i].visibleOffset = i * row;
        for (j = 0; j < count; j++) {
            if (block->seen >> order[j] & 1) {
                level->visible[i * row + j / 8] |= 1 << (j & 7);
            }
        }
        BoxAdd(&all, &(Vertex) { .x = block->box.x1, .y = block->box.y1, .z = block->box.z1 });
        BoxAdd(&all, &(Vertex) { .x = block->box.x2, .y = block->box.y2, .z = block->box.z2 });
    }
    level->xMin = all.x1;
    level->xMax = all.x2;
    level->yMin = all.y1;
    level->yMax = all.y2;
    level->zMin = all.z1;
    level->zMax = all.z2;
}
