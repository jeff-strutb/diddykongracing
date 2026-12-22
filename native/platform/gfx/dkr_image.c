/* dkr_image.c: the game's pictures (dkr_image.h): those of the cartridge, converted when
 * the game is built, and those the game makes in play. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dkr_image.h"
#include "pack.h"

enum { FMT_RGBA = 0, FMT_IA = 3, FMT_I = 4 };

/* ---- in play ---------------------------------------------------------------------------- */
/* the numbers of the images made in play begin above all of the pack's */
static uint32_t play_gen(void)
{
    static uint32_t made;
    return 0x80000000u | ++made;
}

DkrImage *dkr_image_lay(void *mem, int w, int h)
{
    DkrImage *im = (DkrImage *)mem;
    im->w = w;
    im->h = h;
    im->rgba = (uint32_t *)(im + 1);
    im->gen = play_gen();
    return im;
}

void dkr_image_changed(DkrImage *im)
{
    im->gen = play_gen();
}

/* ---- the converter ----------------------------------------------------------------------- */
DkrImage *dkr_image_new(int w, int h)
{
    static uint32_t made;           /* every image of the pack has a number, the same in every run */
    DkrImage *im = (DkrImage *)dkr_pack_alloc(dkr_image_size(w, h));
    im->w = w;
    im->h = h;
    im->gen = ++made;
    im->rgba = (uint32_t *)(im + 1);
    return im;
}

/* a texel's bits at x in its row; of a 32-bit one the colour in the cartridge's order */
static uint32_t texel_at(const uint8_t *row, int siz, int x)
{
    switch (siz) {
    case 0:
        return (x & 1) ? row[x >> 1] & 0xFu : row[x >> 1] >> 4;
    case 1:
        return row[x];
    case 2:
        return (uint32_t)row[x * 2] << 8 | row[x * 2 + 1];
    default:
        return (uint32_t)row[x * 4] << 24 | (uint32_t)row[x * 4 + 1] << 16 | (uint32_t)row[x * 4 + 2] << 8 |
               row[x * 4 + 3];
    }
}

/* the colour a texel stands for */
static uint32_t texel_colour(int fmt, int siz, uint32_t v)
{
    unsigned i, a;
    switch (fmt << 4 | siz) {
    case FMT_RGBA << 4 | 2:
        return dkr_rgba5551(v);
    case FMT_RGBA << 4 | 3:
        return dkr_rgba(v >> 24, v >> 16 & 255, v >> 8 & 255, v & 255);
    case FMT_IA << 4 | 0:                             /* three bits, as the display processor widened them */
        i = v >> 1;
        i = i << 5 | i << 2 | i >> 1;
        a = (v & 1) ? 255 : 0;
        break;
    case FMT_IA << 4 | 1:
        i = (v >> 4) * 17;
        a = (v & 15) * 17;
        break;
    case FMT_IA << 4 | 2:
        i = v >> 8;
        a = v & 255;
        break;
    case FMT_I << 4 | 0:
        i = a = v * 17;
        break;
    case FMT_I << 4 | 1:
        i = a = v;
        break;
    default:
        fprintf(stderr, "convert: no picture has format %d and size %d\n", fmt, siz);
        exit(1);
    }
    return dkr_rgba(i, i, i, a);
}

DkrImage *dkr_image_n64(int fmt, int siz, int w, int h, int pitch, const void *texels)
{
    const uint8_t *row = (const uint8_t *)texels;
    DkrImage *im;
    int x, y;
    if (!texels || w <= 0 || h <= 0)
        return NULL;
    im = dkr_image_new(w, h);
    for (y = 0; y < h; y++, row += pitch)
        for (x = 0; x < w; x++)
            im->rgba[y * w + x] = texel_colour(fmt, siz, texel_at(row, siz, x));
    return im;
}
