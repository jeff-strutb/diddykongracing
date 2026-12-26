/* tileimage.cpp: pictures made while the game runs. A picture of 16-bit colours is turned into tiles of 8 by 8 dots with
   four bits each, either with sixteen palettes and a map for a background, or with one palette for a sprite. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define PALETTE_SIZE (sizeof(((TilePalette *) 0)->colours) / sizeof(u16))

typedef struct {
    u16 colours[16];                /* 00: the first is clear */
    s32 count;                      /* 20 */
} TilePalette;

typedef struct { s32 count; u8 data[4]; } TileBank;                 /* 32 bytes each */
typedef struct { s32 count; u16 data[2]; } TileBlocks;              /* 16 each: a palette << 12 | a tile */
typedef struct { s32 size; u16 data[2]; } TileMap;                  /* size: height << 16 | width, in blocks */

/* One texture in the layout of the game's texture files. */
typedef struct {
    u8 names[8];                    /* 00: of itself and of its palette */
    s16 format;                     /* 08 */
    s16 flags;                        /* 0A */
    u8 pad0C[2];
    u16 size;                       /* 0E */
    s16 width;                      /* 10 */
    s16 height;                     /* 12 */
    u8 data[4];                     /* 14 */
} TextureRecord;

typedef struct { s16 textureCount; s16 paletteCount; TextureRecord texture; } TextureFile;

void *spriteFileMake(s32 width, s32 height, BOOL manyColours, void **data);      /* a new sprite picture */
void *heapAlloc(u32 size, s32 tag);
void objectFree(void *memory);
void arrayFree(void *memory);

s32 tilePaletteFind(TilePalette *self, u16 colour);

/* @implements main:0201ABA8 ds lineWalk
   calls the function for every dot of a line but the first */
void lineWalk(s32 x, s32 y, s32 toX, s32 toY, void (*plot)(s32 x, s32 y, void *arg), void *arg)
{
    s32 i;
    s32 errorX;
    s32 errorY;
    s32 stepX;
    s32 stepY;
    s32 dx = toX - x;
    s32 dy = toY - y;
    s32 width = dx < 0 ? -dx : dx;
    s32 height = dy < 0 ? -dy : dy;

    if (dx >= 0) {
        stepX = 1;
    } else {
        stepX = -1;
    }
    if (dy >= 0) {
        stepY = 1;
    } else {
        stepY = -1;
    }
    errorX = height >> 1;
    errorY = width >> 1;
    if (width >= height) {
        for (i = 0; i < width; i++) {
            errorY += height;
            if (errorY >= width) {
                errorY -= width;
                y += stepY;
            }
            x += stepX;
            plot(x, y, arg);
        }
    } else {
        for (s32 k = 0; k < height; k++) {
            errorX += width;
            if (errorX >= height) {
                errorX -= height;
                x += stepX;
            }
            y += stepY;
            plot(x, y, arg);
        }
    }
}

/* @implements main:0201AC68 ds tilePaletteFind */
s32 tilePaletteFind(TilePalette *self, u16 colour)
{
    for (s32 i = 0; i < self->count; i++) {
        if (colour == self->colours[i]) {
            return i;
        }
    }
    return -1;
}

/* @implements main:0201AC90 ds tilePaletteMerge
   FALSE when the colours are more than 16; the ones that did fit stay */
BOOL tilePaletteMerge(TilePalette *self, const TilePalette *other)
{
    for (s32 i = 0; i < other->count; i++) {
        if (tilePaletteFind(self, other->colours[i]) < 0) {
            if (self->count < PALETTE_SIZE) {
                self->colours[self->count++] = other->colours[i];
            } else {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* @implements main:0201ACDC ds tilePaletteInit */
void tilePaletteInit(TilePalette *self, u16 clear)
{
    self->colours[0] = clear;
    self->count = 1;
}

/* @implements main:0201ACE4 ds tilePaletteFromTile */
BOOL tilePaletteFromTile(const u16 *dots, TilePalette *palette, u16 clear)
{
    tilePaletteInit(palette, clear);
    for (u32 i = 0; i < 64; i++) {
        if (tilePaletteFind(palette, *dots) < 0) {
            if (palette->count < PALETTE_SIZE) {
                palette->colours[palette->count++] = *dots;
            } else {
                return FALSE;
            }
        }
        dots++;
    }
    return TRUE;
}

/* @implements main:0201AD28 ds tilePack */
void tilePack(const u16 *dots, u8 *out, TilePalette *palette)
{
    s32 n;
    u32 i = 0;

    n = 0;
    for (; i < 64; i += 2) {
        out[n] = tilePaletteFind(palette, dots[1]) << 4 | tilePaletteFind(palette, dots[0]);
        dots += 2;
        n++;
    }
}

/* @implements main:0201AD60 ds imageMakeBackground
   in blocks of four by four tiles. FALSE when sixteen palettes do not do; then it frees the parts at 4 bytes past
   their start, a mistake of the game */
BOOL imageMakeBackground(const u16 *image, s32 width, s32 height, u16 clear, TileBank **outTiles, TileBlocks **outBlocks,
    TileMap **outMap, u16 **outPalettes)
{
    TilePalette palettes[16];
    u16 dots[64];
    TilePalette own;
    s32 across = (((width + 7) >> 3) + 3) >> 2;
    s32 down = (((height + 7) >> 3) + 3) >> 2;
    u32 tileCount = 0;
    u32 paletteCount = 0;
    s32 blockCount = 0;
    bool failed = FALSE;
    TileBank *tiles;
    TileBlocks *blocks;
    TileMap *map;
    u8 *tileData;
    u16 *mapData;
    u16 *blockData;

    tiles = (TileBank *) heapAlloc(across * 4 * (down * 4) * 32 + 4, 0);
    map = (TileMap *) heapAlloc(across * down * 2 + 4, 0);
    blocks = (TileBlocks *) heapAlloc(across * down * 32 + 4, 0);
    tileData = tiles->data;
    mapData = map->data;
    blockData = blocks->data;
    for (u32 i = 0; i < 16; i++) {
        tilePaletteInit(&palettes[i], clear);
    }

    for (s32 blockY = 0; blockY < down; blockY++) {
        for (s32 blockX = 0; blockX < across; blockX++) {
            for (s32 tileY = 0; tileY < 4; tileY++) {
                for (s32 tileX = 0; tileX < 4; tileX++) {
                    s32 x = blockX * 32 + tileX * 8;
                    s32 y = blockY * 32 + tileY * 8;
                    s32 right = x + 8 < width ? x + 8 : width;
                    s32 bottom = y + 8 < height ? y + 8 : height;
                    s32 which;

                    for (s32 i = 0; i < bottom - y; i++) {
                        const u16 *from = &image[x + (y + i) * width];

                        for (s32 k = 0; k < right - x; k++) {
                            dots[i * 8 + k] = *from++;
                        }
                    }
                    which = -1;
                    tilePaletteFromTile(dots, &own, clear);
                    for (s32 i = 0; i < (s32) paletteCount; i++) {
                        if (tilePaletteMerge(&palettes[i], &own)) {
                            which = i;
                            break;
                        }
                    }
                    if (which == -1) {
                        if (paletteCount < 16) {
                            which = paletteCount++;
                            palettes[which] = own;
                        } else {
                            failed = TRUE;
                            goto done;
                        }
                    }
                    blockData[blockCount * 16 + tileY * 4 + tileX] = which << 12 | tileCount;
                    tilePack(dots, &tileData[tileCount++ * 32], &palettes[which]);
                }
            }
            mapData[blockY * across + blockX] = blockCount++;
        }
    }

done:
    if (failed) {
        arrayFree(tileData);
        arrayFree(blockData);
        arrayFree(mapData);
    } else {
        u16 *colours;

        tiles->count = tileCount;
        blocks->count = blockCount;
        map->size = down << 16 | across;
        colours = (u16 *) heapAlloc(0x20000, 0);
        for (s32 i = 0; i < (s32) paletteCount; i++) {
            MIi_CpuCopy16(palettes[i].colours, &colours[i * 16], sizeof palettes[i].colours);
        }
        *outTiles = tiles;
        *outBlocks = blocks;
        *outMap = map;
        *outPalettes = colours;
    }
    return failed ? FALSE : TRUE;
}

/* @implements main:0201B044 ds imageMakeSprite
   FALSE and no picture when it has more than 15 colours and the clear one */
BOOL imageMakeSprite(const u16 *image, s32 width, s32 height, void **out, u16 *colours, u16 first)
{
    u16 dots[64];
    TilePalette palette;
    TilePalette own;
    u8 *data;
    BOOL failed = FALSE;
    s32 across = (width + 7) >> 3;
    s32 down = (height + 7) >> 3;
    s32 tileCount = 0;

    *out = spriteFileMake(across * 8, down * 8, FALSE, (void **) &data);
    tilePaletteInit(&palette, 0xFCFF);
    palette.colours[0] = first;
    for (s32 tileY = 0; tileY < down; tileY++) {
        for (s32 tileX = 0; tileX < across; tileX++) {
            s32 x = tileX * 8;
            s32 y = tileY * 8;
            s32 right = x + 8 < width ? x + 8 : width;
            s32 bottom = y + 8 < height ? y + 8 : height;

            for (s32 i = 0; i < bottom - y; i++) {
                const u16 *from = &image[x + (y + i) * width];

                for (s32 k = 0; k < right - x; k++) {
                    dots[i * 8 + k] = *from++;
                }
            }
            tilePaletteFromTile(dots, &own, 0xFCFF);
            if (!tilePaletteMerge(&palette, &own)) {
                failed = TRUE;
                goto done;
            }
            tilePack(dots, &data[tileCount++ * 32], &palette);
        }
    }

done:
    if (failed) {
        objectFree(*out);
        *out = NULL;
    } else {
        MIi_CpuCopy16(palette.colours, colours, sizeof palette.colours);
    }
    return failed ? FALSE : TRUE;
}

/* @implements main:0201B198 ds imageMakeTiles
   a sprite from a picture that has four bits for a dot already, by putting its dots in the order of tiles */
BOOL imageMakeTiles(const u32 *image, s32 width, s32 height, void **out)
{
    u32 *data;

    *out = spriteFileMake(width, height, FALSE, (void **) &data);
    u32 *to = data;
    s32 across = width >> 3;
    s32 down = height >> 3;
    for (s32 tileY = 0; tileY < down; tileY++) {
        for (s32 tileX = 0; tileX < across; tileX++) {
            s32 from = tileX + tileY * (across * 8);

            for (s32 i = 0; i < 8; i++) {
                *to = image[from + i * across];
                to++;
            }
        }
    }
    return TRUE;
}

/* @implements main:0201B208 ds imageMakeTextureFile
   a texture file around dots of four bits, with room for a palette. The size of the palette goes to the wrong place,
   into the dots, a mistake of the game */
void imageMakeTextureFile(const void *dots, s32 width, s32 height, TextureFile **out, u32 *outSize)
{
    const TextureRecord *record = &((TextureFile *) 0)->texture;    /* where they are in a file that begins at 0 */
    const u8 *data = record->data;
    s32 size = width * height >> 1;
    TextureFile *file = (TextureFile *) heapAlloc((u32) data + size + 0x28, 0);
    TextureRecord *texture;

    file->textureCount = 1;
    file->paletteCount = 1;
    texture = &file->texture;
    texture->format = 3;
    texture->width = width;
    texture->height = height;
    texture->size = size;
    texture->flags = 0;
    MI_CpuCopy8(dots, texture->data, texture->size);
    *(u16 *) ((u8 *) texture + texture->size + 4) = 0x20;
    *out = file;
    if (outSize != NULL) {
        *outSize = (u32) (data + size + 0x28);
    }
}

}
