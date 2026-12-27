/* textures.c: every picture of the cartridge: textures with their frames, sprites, whole screens,
 * and the fonts. The records are described in textures.h and font.h.
 *
 * Two files hold the textures, each with a table of where they begin that ends with -1. A texture is
 * its frames one behind the other, each a header of 32 bytes and its texels. A packed one has the
 * first frame's header once more in front, and then all of it packed. No texture is colour-indexed
 * and the file of palettes is empty; one that is stops the build. */
#include "convert.h"
#include "textures.h"
#include "font.h"

#define FILE_TEXTURES_2D 2
#define FILE_TABLE_2D 3
#define FILE_TEXTURES_3D 4
#define FILE_TABLE_3D 5
#define FILE_SCREENS 10
#define FILE_SCREEN_TABLE 11
#define FILE_SPRITES 12
#define FILE_SPRITE_TABLE 13
#define FILE_FONTS 44

#define TABLE_END 0xFFFFFFFF
#define TEXTURE_HEADER 32
#define SPRITE_HEADER 12
#define SCREEN_HEADER 16
#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define FONT_BYTES 0x400
#define LINES_TURNED 0x400              /* a texture's flag: every second line's halves are exchanged already */

/* a format of the display processor and a size of its texels, 4 bits << size */
#define FMT_RGBA 0
#define FMT_IA 3
#define FMT_I 4

static const struct { s32 format; s32 size; } formats[] = {
    [TEX_RGBA32] = {FMT_RGBA, 3},
    [TEX_RGBA16] = {FMT_RGBA, 2},
    [TEX_I8] = {FMT_I, 1},
    [TEX_I4] = {FMT_I, 0},
    [TEX_IA16] = {FMT_IA, 2},
    [TEX_IA8] = {FMT_IA, 1},
    [TEX_IA4] = {FMT_IA, 0},
};

/* A file and the table that says where its things begin. Exit: how many things it holds. */
static s32 TableRead(s32 file, s32 table_file, const u8 **data, const u8 **table) {
    u32 data_size;
    u32 table_size;
    u32 count;
    u32 i;

    *table = conv_file(table_file, &table_size);
    for (count = 0; count < table_size / 4 && be32(*table + count * 4) != TABLE_END; count++) {
    }
    if (count == table_size / 4) {
        conv_stop("the table in file %d has no end", table_file);
    }
    if (count <= 1) {
        *data = NULL;
        return 0;
    }
    count--;                            /* the last is where the file ends */
    *data = conv_file(file, &data_size);
    for (i = 0; i < count; i++) {
        if (be32(*table + i * 4) > be32(*table + i * 4 + 4)) {
            conv_stop("thing %u of file %d ends before it begins", i, file);
        }
    }
    if (be32(*table + count * 4) > data_size) {
        conv_stop("the table in file %d goes on past file %d", table_file, file);
    }
    return count;
}

/* The lines of a texture as they are seen. In the file every second one has its halves exchanged,
 * as the texture memory wants them: 4 bytes with the next 4, of 32 bit texels 8 with the next 8. */
static const u8 *LinesTurn(const u8 *texels, s32 pitch, s32 height, s32 half) {
    static u8 turned[0x10000];
    s32 x;
    s32 y;

    if (pitch * height > (s32) sizeof(turned) || pitch % (half * 2) != 0) {
        conv_stop("a texture with exchanged lines is %d bytes wide and %d lines high", pitch, height);
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < pitch; x++) {
            turned[y * pitch + x] = texels[y * pitch + ((y & 1) ? x ^ half : x)];
        }
    }
    return turned;
}

/* what of each texture of the sprites is not clear: left, right, top, bottom */
#define SEEN_TEXTURES 2048
static s16 sSeen[SEEN_TEXTURES][4];

static void SeenFind(const Texture *texture, s32 number) {
    s16 *seen;
    s32 x;
    s32 y;

    if (number >= SEEN_TEXTURES) {
        conv_stop("there are more than %d textures", SEEN_TEXTURES);
    }
    seen = sSeen[number];
    seen[0] = texture->width;
    seen[2] = texture->height;
    seen[1] = seen[3] = 0;
    for (y = 0; y < texture->height; y++) {
        for (x = 0; x < texture->width; x++) {
            if (dkr_rgba_a(texture->image->rgba[y * texture->image->w + x]) >= 128) {
                seen[0] = MIN(seen[0], x);
                seen[1] = MAX(seen[1], x + 1);
                seen[2] = MIN(seen[2], y);
                seen[3] = MAX(seen[3], y + 1);
            }
        }
    }
}

void conv_sprite_box(s32 sprite, f32 *box) {
    const u8 *data;
    const u8 *table;
    const u8 *from;
    const u8 *header;
    const u8 *textures;
    const s16 *seen;
    s32 x;
    s32 y;
    s32 i;
    u32 size;

    TableRead(FILE_SPRITES, FILE_SPRITE_TABLE, &data, &table);
    from = data + be32(table + sprite * 4);
    TableRead(FILE_TEXTURES_3D, FILE_TABLE_3D, &textures, &table);
    box[0] = box[2] = 1.0e6f;
    box[1] = box[3] = -1.0e6f;
    for (i = from[SPRITE_HEADER]; i < from[SPRITE_HEADER + be16(from + 2)]; i++) {
        header = textures + be32(table + (be16(from) + i) * 4);
        size = be32(table + (be16(from) + i) * 4 + 4) - be32(table + (be16(from) + i) * 4);
        if (header[0x1D]) {
            header = conv_unpack(header + TEXTURE_HEADER, size - TEXTURE_HEADER, &size);
        }
        seen = sSeen[be16(from) + i];
        if (seen[0] >= seen[1]) {
            continue;
        }
        x = (s8) header[3] - (s16) be16(from + 4);
        y = (s16) be16(from + 6) - (s8) header[4];
        box[0] = MIN(box[0], x + seen[0]);
        box[1] = MAX(box[1], x + seen[1]);
        box[2] = MIN(box[2], y - seen[3]);
        box[3] = MAX(box[3], y - seen[2]);
    }
    if (box[0] >= box[1]) {
        conv_stop("nothing of sprite %d can be seen", sprite);
    }
}

/* One frame from its header and texels. Exit: its bytes in the file. */
static u32 FrameMake(Texture *texture, const u8 *from, u32 left, s32 number) {
    const u8 *texels;
    s32 format;
    s32 size;
    s32 pitch;
    u32 bytes;

    if (left < TEXTURE_HEADER) {
        conv_stop("texture %d ends in a header", number);
    }
    texture->width = from[0];
    texture->height = from[1];
    texture->format = from[2];
    texture->spriteX = from[3];
    texture->spriteY = from[4];
    texture->flags = be16(from + 6);
    texture->frames = be16(from + 0x12);
    texture->frameStep = be16(from + 0x14);
    format = TEX_FORMAT(texture);
    if (format >= (s32) (sizeof(formats) / sizeof(formats[0]))) {
        conv_stop("texture %d is of format %d", number, format);
    }
    size = formats[format].size;
    if (texture->width == 0 || texture->height == 0 || (texture->width * 4 << size) % 8 != 0) {
        conv_stop("texture %d is %d by %d", number, texture->width, texture->height);
    }
    pitch = (texture->width * 4 << size) / 8;
    bytes = TEXTURE_HEADER + pitch * texture->height;
    if (left < bytes) {
        conv_stop("texture %d has fewer texels than its size says", number);
    }
    texels = from + TEXTURE_HEADER;
    if (texture->flags & LINES_TURNED) {
        texels = LinesTurn(texels, pitch, texture->height, size == 3 ? 8 : 4);
        texture->flags &= ~LINES_TURNED;
    }
    texture->image = dkr_image_n64(formats[format].format, size, texture->width, texture->height, pitch, texels);
    return be16(from + 0x16) != 0 ? be16(from + 0x16) : bytes;
}

static void TexturesMake(u32 kind, s32 file, s32 table_file) {
    const u8 *data;
    const u8 *table;
    const u8 *from;
    Texture *texture;
    u32 size;
    u32 step;
    u32 at;
    s32 count;
    s32 frames;
    s32 i;
    s32 j;

    count = TableRead(file, table_file, &data, &table);
    for (i = 0; i < count; i++) {
        from = data + be32(table + i * 4);
        size = be32(table + i * 4 + 4) - be32(table + i * 4);
        if (size < TEXTURE_HEADER) {
            conv_stop("texture %d of file %d has no header", i, file);
        }
        if (from[0x1D]) {
            from = conv_unpack(from + TEXTURE_HEADER, size - TEXTURE_HEADER, &size);
            if (size < TEXTURE_HEADER) {
                conv_stop("texture %d of file %d has no header", i, file);
            }
        }
        frames = from[0x12];
        if (frames == 0) {
            conv_stop("texture %d of file %d has no frame", i, file);
        }
        dkr_pack_begin(PACK_ID(kind, i));
        texture = dkr_pack_alloc(frames * sizeof(Texture));
        at = 0;
        for (j = 0; j < frames; j++) {
            if (at > size) {
                conv_stop("texture %d of file %d has fewer frames than it says", i, file);
            }
            step = FrameMake(&texture[j], from + at, size - at, i);
            at += step;
        }
        if (kind == PACK_TEXTURE_3D) {
            SeenFind(texture, i);
        }
        dkr_pack_end(texture);
    }
}

static void SpritesMake(void) {
    const u8 *data;
    const u8 *table;
    const u8 *from;
    SpriteHeader *header;
    u32 size;
    s32 count;
    s32 frames;
    s32 i;
    s32 j;

    count = TableRead(FILE_SPRITES, FILE_SPRITE_TABLE, &data, &table);
    for (i = 0; i < count; i++) {
        from = data + be32(table + i * 4);
        size = be32(table + i * 4 + 4) - be32(table + i * 4);
        frames = size < SPRITE_HEADER ? -1 : (s16) be16(from + 2);
        if (frames < 0 || SPRITE_HEADER + frames + 1 > (s32) size) {
            conv_stop("sprite %d is cut off", i);
        }
        dkr_pack_begin(PACK_ID(PACK_SPRITE, i));
        header = dkr_pack_alloc(sizeof(SpriteHeader) + frames + 1);
        header->baseTexture = be16(from);
        header->frames = frames;
        header->x = be16(from + 4);
        header->y = be16(from + 6);
        for (j = 0; j <= frames; j++) {
            header->starts[j] = from[SPRITE_HEADER + j];
        }
        dkr_pack_end(header);
    }
}

static void ScreensMake(void) {
    const u8 *data;
    const u8 *table;
    DkrImage *image;
    u32 start;
    s32 count;
    s32 i;

    count = TableRead(FILE_SCREENS, FILE_SCREEN_TABLE, &data, &table);
    for (i = 0; i < count; i++) {
        start = be32(table + i * 4);
        if (be32(table + i * 4 + 4) - start < SCREEN_HEADER + SCREEN_WIDTH * SCREEN_HEIGHT * 2) {
            conv_stop("screen %d is cut off", i);
        }
        dkr_pack_begin(PACK_ID(PACK_SCREEN, i));
        image = dkr_image_n64(FMT_RGBA, 2, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH * 2,
                              data + start + SCREEN_HEADER);
        dkr_pack_end(image);
    }
}

static void FontsMake(void) {
    const u8 *from;
    const u8 *glyph;
    FontFile *file;
    Font *font;
    u32 size;
    s32 count;
    s32 i;
    s32 j;

    from = conv_file(FILE_FONTS, &size);
    count = size < 4 ? 0 : (s32) be32(from);
    if (count <= 0 || size < 4 + (u32) count * FONT_BYTES) {
        conv_stop("the fonts' file is cut off");
    }
    dkr_pack_begin(PACK_ID(PACK_FONTS, 0));
    file = dkr_pack_alloc(sizeof(FontFile) + count * sizeof(Font));
    file->count = count;
    from += 4;
    for (i = 0; i < count; i++, from += FONT_BYTES) {
        font = &file->fonts[i];
        font->fixedWidth = be16(from + 0x20);
        font->lineHeight = be16(from + 0x22);
        font->spaceWidth = be16(from + 0x24);
        font->tabWidth = be16(from + 0x26);
        for (j = 0; j < FONT_TEXTURES; j++) {
            font->textureIds[j] = be16(from + 0x40 + j * 2);
        }
        for (j = 0; j < FONT_GLYPHS; j++) {
            glyph = from + 0x100 + j * 8;
            font->glyphs[j].texture = glyph[0];
            font->glyphs[j].advance = glyph[1];
            font->glyphs[j].x = glyph[2];
            font->glyphs[j].y = glyph[3];
            font->glyphs[j].u = glyph[4];
            font->glyphs[j].v = glyph[5];
            font->glyphs[j].width = glyph[6];
            font->glyphs[j].height = glyph[7];
        }
    }
    dkr_pack_end(file);
}

void conv_textures(void) {
    TexturesMake(PACK_TEXTURE_2D, FILE_TEXTURES_2D, FILE_TABLE_2D);
    TexturesMake(PACK_TEXTURE_3D, FILE_TEXTURES_3D, FILE_TABLE_3D);
    SpritesMake();
    ScreensMake();
    FontsMake();
}
