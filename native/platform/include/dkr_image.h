/* dkr_image.h: the game's pictures as the host draws them, converted once by the build
 * (diddykongracing --convert) from the cartridge's texels.
 *
 * An image is w by h pixels, top row first, no padding, each an RGBA8 colour: a uint32_t
 * whose bytes in memory are r, g, b, a, which is what the renderers' rdr_texture takes. No
 * picture of this game is colour-indexed.
 *
 * The images of the pack are never written to in play. One the game makes itself lies in
 * memory it has got (dkr_image_lay), and may be painted anew at any time: dkr_image_changed
 * says that it was, before it is drawn with again.
 *
 * An image is read while the list that draws it is handed over (MachineFrameDraw) and at no
 * other time: the drawer has copies of its own from then on, for the pictures it still makes
 * of that tick. So the game may paint over an image, or free it, as soon as the call returns. */
#ifndef DKR_NATIVE_IMAGE_H
#define DKR_NATIVE_IMAGE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct DkrImage {
    int       w, h;
    uint32_t  gen;          /* tells it from another, or an older one, at the same address */
    uint32_t *rgba;         /* w * h colours */
} DkrImage;

/* a colour with its bytes in memory as r, g, b, a */
static inline uint32_t dkr_rgba(unsigned r, unsigned g, unsigned b, unsigned a)
{
    uint8_t v[4];
    uint32_t u;
    v[0] = (uint8_t)r;
    v[1] = (uint8_t)g;
    v[2] = (uint8_t)b;
    v[3] = (uint8_t)a;
    memcpy(&u, v, 4);
    return u;
}
static inline unsigned dkr_rgba_r(uint32_t c) { return ((const uint8_t *)&c)[0]; }
static inline unsigned dkr_rgba_g(uint32_t c) { return ((const uint8_t *)&c)[1]; }
static inline unsigned dkr_rgba_b(uint32_t c) { return ((const uint8_t *)&c)[2]; }
static inline unsigned dkr_rgba_a(uint32_t c) { return ((const uint8_t *)&c)[3]; }
/* a 5-bit channel as the display processor widened it: its high bits again below */
static inline unsigned dkr_c5(unsigned v) { return (v & 31) << 3 | (v & 31) >> 2; }

/* an RGBA5551 colour, as the game writes its literals, widened */
static inline uint32_t dkr_rgba5551(unsigned c)
{
    return dkr_rgba(dkr_c5(c >> 11), dkr_c5(c >> 6), dkr_c5(c >> 1), (c & 1) ? 255 : 0);
}

/* ---- images the game makes in play ------------------------------------------------- */
/* the bytes one takes, header and pixels */
static inline size_t dkr_image_size(int w, int h)
{
    return sizeof(DkrImage) + (size_t)w * (size_t)h * 4;
}
/* one in memory of that size, aligned to 8; its pixels are what lies there */
DkrImage *dkr_image_lay(void *mem, int w, int h);
/* its pixels are others than when it was last drawn with */
void dkr_image_changed(DkrImage *im);

/* ---- the converter alone (every allocation is the pack's: dkr_pack_alloc) --------- */
DkrImage *dkr_image_new(int w, int h);                            /* clear */
/* The texels of a cartridge image, w by h of them, `pitch' bytes a row, format fmt
 * (0 RGBA, 3 intensity and alpha, 4 intensity) and size siz (0 4-bit, 1 8-bit, 2 16-bit,
 * 3 32-bit) */
DkrImage *dkr_image_n64(int fmt, int siz, int w, int h, int pitch, const void *texels);
#endif
