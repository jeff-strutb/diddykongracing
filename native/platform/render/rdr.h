/* rdr.h: what is drawn, for a renderer (platform/render/<api>/).
 *
 * platform/gfx/drawer.c runs the game's lists: the transform, fog, culling and clipping
 * happen there, and what reaches a renderer is what the console's pixel processor was
 * given, described without reference to any graphics API: triangles in clip space with
 * their shade colour and texture coordinates, under the state that was current (the
 * colour combiner's equation, the blender's mode, the depth test, the two texture tiles
 * as decoded images with their wrap rules), and screen rectangles.
 *
 * A picture fills the whole window and has exactly the window's pixels, whatever its shape
 * and size: no bars, no fixed ratio, no largest size, no scaling after it was drawn. It is
 * made again when the window's size changes. Coordinates are in the game's pixels:
 * rdr_frame_begin says how many of them the picture is across and down (320 by 240 or
 * more on one axis, 0, 0 the window's upper left corner); a renderer turns them into
 * the window's (rdr_batch.h).
 *
 * All of it is called from one thread, the display's, but rdr_window (the main one's). It
 * draws as many pictures as the display takes, 60, 120, 144 or 240 a second: presents wait
 * for the display's refresh, and rdr_frame_wait is where the thread waits for it. */
#ifndef DKR_RDR_H
#define DKR_RDR_H
#include <stdint.h>

/* ---- the colour combiner: (A - B) * C + D per cycle, colour and alpha ---- */
enum {                      /* combiner inputs (each slot takes a subset) */
    RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE, RDR_CC_ENV,
    RDR_CC_ONE, RDR_CC_ZERO, RDR_CC_NOISE, RDR_CC_KEYCENTER, RDR_CC_KEYSCALE,
    RDR_CC_COMBINED_A, RDR_CC_TEXEL0_A, RDR_CC_TEXEL1_A, RDR_CC_PRIM_A, RDR_CC_SHADE_A,
    RDR_CC_ENV_A, RDR_CC_LOD_FRAC, /* (always 0: no texture of the game has levels) */
    RDR_CC_PRIM_LOD_FRAC, RDR_CC_K4, RDR_CC_K5
};

typedef struct RdrCombine {
    uint8_t rgb[2][4];      /* [cycle][a, b, c, d] */
    uint8_t a[2][4];
} RdrCombine;

/* ---- the blender, reduced to what a GPU blend does ---------------------- */
enum {
    RDR_BLEND_OPAQUE,       /* the pixel replaces the picture's */
    RDR_BLEND_ALPHA,        /* src * a + dst * (1 - a) */
    RDR_BLEND_ADD,          /* src * a + dst */
    RDR_BLEND_MEM           /* the picture is kept (a pass for the depth alone) */
};

/* ---- the texture filter ------------------------------------------------- *
 * texel (i, j)'s middle is at (i, j): that is how the console counted */
enum {
    RDR_POINT,              /* the texel the coordinate falls in */
    RDR_THREE_POINT,        /* the console's: between the three nearest */
    RDR_BILINEAR            /* between four: half way, their mean */
};

typedef struct RdrTile {    /* one texture tile, decoded */
    int tex;                /* the renderer's texture handle (rdr_texture), 0: none */
    int w, h;               /* the decoded image's size */
    float s0, t0;           /* the tile's origin, texels */
    float sscale, tscale;   /* the tile's shift as a scale on the coordinates */
    uint8_t clamp_s, clamp_t, mirror_s, mirror_t;
    int16_t mask_s, mask_t; /* wrap period, texels (0: clamp to the image) */
    int16_t clamp_w, clamp_h; /* a clamped axis clamps to 0..clamp_w-1 (the tile's size) first,
                                 then masks and mirrors, as the console did */
} RdrTile;

#define RDR_FOG_SHARES 32

typedef struct RdrState {
    int cycle;              /* 1 or 2 */
    RdrCombine cc;
    float prim[4], env[4], fog[4], blend[4];
    float prim_lod_frac;
    RdrTile tile[2];        /* texel 0 and texel 1 */
    int filter;             /* RDR_POINT, RDR_THREE_POINT, RDR_BILINEAR */
    int blend_mode;         /* RDR_BLEND_* */
    int blend_alpha;        /* the blend's alpha: 0 the combined alpha, 1 the fog colour's,
                               2 the shade's (the blender's A input) */
    int fog_blend;          /* the blender mixes in the fog colour by shade alpha, */
    int fog_shared;         /* or with 1 by how far each pixel is: fog_share[0] of it up to w fog_from, and
                               each next one fog_step farther, even between two; the last on from there */
    float fog_from, fog_step;
    float fog_share[RDR_FOG_SHARES];
    int alpha_compare;      /* 0 none, 1 against blend alpha, 2 dither, 3 below one half, 4 zero */
    int z_test, z_write;
    int z_decal;            /* it lies on what is drawn already (a shadow, a mark on the road): it
                               passes where it is no deeper than that by more than its own depth
                               changes over one of the game's pixels (rdr_batch.h, rdr_decal_slope) */
    int aa;                 /* the mode antialiases its edges */
    int force_bl;           /* it always mixes with the picture (translucent surfaces) */
    int cvg_x_alpha;        /* a texture edge: the pixel's alpha is how much of it is covered */
    float scissor[4];       /* x0, y0, x1, y1, in the picture's pixels */
} RdrState;

typedef struct RdrVtx {
    float x, y, z, w;       /* x/w, y/w: the picture's pixels, y down; z/w: -1 near .. 1 far */
    float s, t;             /* texture coordinates, texels */
    float r, g, b, a;       /* shade, 0..1 (a: fog when the blender fogs); linear on the screen,
                               not in perspective */
} RdrVtx;

/* ---- what a renderer implements ----------------------------------------- */
int  rdr_init(void);                                   /* 1 on success */
void rdr_window(void);      /* the host's window is open (called on the main thread) */
/* The window as host_window_take gave it, before each picture: another than before is drawn into from
 * here on, and nothing of the one before is used any more; NULL: it went, and nothing is drawn. 1 when
 * it is another */
int  rdr_window_now(void *window);
/* Wait until the display can take another picture, and be ready to draw it: what it is
 * to show is settled after this, as late as can be. No more than two pictures wait to be shown.
 * 0: there is nothing to show one on now (no window, a hidden or minimised one, an error that
 * may pass); the caller waits a little itself, and may still draw a picture to keep it */
int  rdr_frame_wait(void);
/* a new picture, black, its depth the farthest: fb_w by fb_h of the game's pixels over all of
 * rdr_target_size's. keep: rdr_frame_pixels will be asked for it */
void rdr_frame_begin(float fb_w, float fb_h, int keep);
int  rdr_texture(const uint8_t *rgba, int w, int h);   /* an RGBA8 image; a handle, not 0 */
void rdr_texture_free(int tex);                        /* (a picture already ended may still read it) */
void rdr_triangles(const RdrState *st, const RdrVtx *v, int n);   /* n vertices, n/3 triangles */
/* a screen rectangle in the picture's pixels, x0,y0 inclusive .. x1,y1 exclusive.
 * fill 0: textured, s,t at the top left and their steps per pixel (rdr_batch.h says what
 * each of a larger output's pixels then shows); 1: rgba, whatever the state's combiner;
 * 2: the combiner's colour, without a texture. It has no depth */
void rdr_rect(const RdrState *st, float x0, float y0, float x1, float y1,
              float s, float t, float dsdx, float dtdy, int fill, const float rgba[4]);
void rdr_clear_depth(void);
void rdr_frame_end(void);                              /* the picture is finished: on to the display */
/* the last finished picture, if it was begun with keep: 0xAARRGGBB, top row first; NULL when
 * the renderer cannot read it back */
const uint32_t *rdr_frame_pixels(int *w, int *h);
#endif
