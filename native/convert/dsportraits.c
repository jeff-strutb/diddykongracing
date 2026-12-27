/* dsportraits.c: the portraits of the racers only the Nintendo DS cartridge has: its own small pictures of their
 * heads (characterGetPicture in ../src/ds/system/game.cpp; how a picture lies in its file: docs/ds/FORMATS.md), in
 * the frame and as large as this cartridge's portraits are. */
#include "dsshape.h"
#include "dsracers.h"
#include "racers.h"

#define PICTURE_LIKE 52                 /* of the menus' pictures: the portrait whose frame these get */
#define FRAME 2                         /* texels at each side, there and here */
#define SIDE 24                         /* of a picture there; some have a column more, a shadow */
#define INNER (SIDE - 2 * FRAME)
#define TILE 8
#define TILE_BYTES 32
#define OBJECT_BYTES 8

/* the picture of each and its colours */
static const s16 sPictures[NEW_RACERS][2] = { { 0xE7A, 0x7F7 }, { 0xE75, 0x7F6 }, { 0x1344, 0x956 }, { 0x1345, 0x11BE } };
/* the shapes of the console's objects, in tiles */
static const u8 sShapes[12][2] = { { 1, 1 }, { 2, 2 }, { 4, 4 }, { 8, 8 }, { 2, 1 }, { 4, 1 }, { 4, 2 }, { 8, 4 },
                                   { 1, 2 }, { 1, 4 }, { 2, 4 }, { 4, 8 } };

static s32 sPortraits[NEW_RACERS] = { -1, -1, -1, -1 };

s32 conv_portrait(s32 racer) {
    return sPortraits[racer];
}

/* the first frame of a picture, from its left and upper edge: its objects stand each from the one before */
static void PictureRead(s32 picture, s32 colours, u32 *rgba) {
    const u8 *animation;
    const u8 *object;
    const u8 *texels;
    const u8 *palette;
    DsFile file;
    DsFile paint;
    u32 start;
    u32 colour;
    s32 left;
    s32 top;
    s32 atX;
    s32 atY;
    s32 pass;
    s32 tile;
    s32 texel;
    s32 x;
    s32 y;
    s32 i;
    s32 j;

    file = ds_file(picture, 0);
    paint = ds_file(colours, 0);
    palette = ds_part(&paint, 0, 16, 2);
    if (ds_part(&file, 0, 1, 12)[3] != 0) {
        conv_stop("the DS cartridge's portrait %d has 256 colours", picture);
    }
    start = le32(file.bytes + 8);
    animation = ds_part(&file, start, 1, 12);
    left = 0;
    top = 0;
    memset(rgba, 0, SIDE * SIDE * sizeof(u32));
    for (pass = 0; pass < 2; pass++) {      /* first only to find its corner */
        texels = ds_part(&file, start + le16(animation + 4), le16(animation + 10), 1);
        object = ds_part(&file, start + le16(animation + 6), le16(animation + 8), OBJECT_BYTES);
        atX = 0;
        atY = 0;
        tile = 0;
        for (i = 0; i < le16(animation + 8); i++, object += OBJECT_BYTES) {
            atX += (s16) le16(object);
            atY += (s16) le16(object + 2);
            if (object[5] >= 12 || object[4] != sShapes[object[5]][0] * sShapes[object[5]][1]
                || (tile + object[4]) * TILE_BYTES > le16(animation + 10)) {
                conv_stop("the DS cartridge's portrait %d is not made as one", picture);
            }
            for (j = 0; j < object[4] * TILE * TILE; j++) {
                texel = texels[tile * TILE_BYTES + j / 2] >> (j & 1) * 4 & 15;
                if (texel == 0) {
                    continue;
                }
                x = atX + j / (TILE * TILE) % sShapes[object[5]][0] * TILE + j % TILE;
                y = atY + j / (TILE * TILE) / sShapes[object[5]][0] * TILE + j / TILE % TILE;
                if (pass == 0) {
                    left = MIN(left, x);
                    top = MIN(top, y);
                } else if (x - left < SIDE && y - top < SIDE) {
                    colour = le16(palette + texel * 2);
                    rgba[(y - top) * SIDE + x - left] = dkr_rgba((colour & 31) * 255 / 31, (colour >> 5 & 31) * 255 / 31,
                                                                 (colour >> 10 & 31) * 255 / 31, 255);
                }
            }
            tile += object[4];
        }
    }
}

static void PortraitMake(s32 racer, const Texture *like) {
    u32 from[SIDE * SIDE];
    Texture *texture;
    DkrImage *image;
    f32 sum[3];
    f32 share;
    f32 u;
    f32 v;
    u32 colour;
    s32 side;
    s32 s;
    s32 t;
    s32 x;
    s32 y;
    s32 i;

    PictureRead(sPictures[racer][0], sPictures[racer][1], from);
    side = like->width - 2 * FRAME;
    sPortraits[racer] = packCount(PACK_TEXTURE_3D);
    dkr_pack_begin(PACK_ID(PACK_TEXTURE_3D, sPortraits[racer]));
    texture = dkr_pack_alloc(sizeof(Texture));
    *texture = *like;
    image = dkr_image_new(like->width, like->height);
    memcpy(image->rgba, like->image->rgba, like->width * like->height * sizeof(u32));
    for (y = 0; y < side; y++) {
        for (x = 0; x < side; x++) {
            u = MAX(0.0f, MIN(INNER - 1.0f, (x + 0.5f) * INNER / side - 0.5f));
            v = MAX(0.0f, MIN(INNER - 1.0f, (y + 0.5f) * INNER / side - 0.5f));
            memset(sum, 0, sizeof(sum));
            for (i = 0; i < 4; i++) {
                s = MIN(INNER - 1, (s32) u + (i & 1));
                t = MIN(INNER - 1, (s32) v + (i >> 1));
                share = (i & 1 ? u - (s32) u : 1.0f - (u - (s32) u)) * (i >> 1 ? v - (s32) v : 1.0f - (v - (s32) v));
                colour = from[(t + FRAME) * SIDE + s + FRAME];
                sum[0] += share * dkr_rgba_r(colour);
                sum[1] += share * dkr_rgba_g(colour);
                sum[2] += share * dkr_rgba_b(colour);
            }
            image->rgba[(y + FRAME) * like->width + x + FRAME] = dkr_rgba(Round(sum[0]), Round(sum[1]), Round(sum[2]), 255);
        }
    }
    texture->image = image;
    dkr_pack_end(texture);
}

void conv_dsportraits(void) {
    const Texture *like;
    s32 racer;

    if (!ds_present()) {
        return;
    }
    like = packFile(PACK_TEXTURE_3D, conv_menu_picture(PICTURE_LIKE));
    if (like->width != like->height || TEXTURE_FRAMES(like) != 1) {
        conv_stop("a portrait has %d by %d texels", like->width, like->height);
    }
    for (racer = 0; racer < NEW_RACERS; racer++) {
        PortraitMake(racer, like);
    }
}
