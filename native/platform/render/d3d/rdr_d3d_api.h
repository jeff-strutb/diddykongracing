/* rdr_d3d_api.h: the two Direct3D renderers behind rdr.h on Windows
 * (rdr_d3d12.c, rdr_d3d11.c), chosen at rdr_init by rdr_d3d.c: Direct3D 12
 * where the machine has it, else 11 (d3d_common.h).
 *
 * rdr_d3d.c does what is the same for both: it keeps the textures' pixels, gathers the
 * draws that follow one another with the same state into one, follows the window's size,
 * and when the graphics card is lost makes all of it again. A renderer has its table of
 * functions here, and does as rdr_vulkan.c: a picture is drawn 4 samples to a pixel, with
 * a depth buffer, at the window's own pixels, and resolved straight into the swap chain's
 * buffer; the combiner, the tiles' wrap rules and the alpha compare are in the pixel shader
 * (rdr_hlsl.h), the blender's modes fixed-function blends. */
#ifndef DKR_RDR_D3D_API_H
#define DKR_RDR_D3D_API_H
#include <stddef.h>
#include <stdint.h>
#include "../rdr_batch.h"

/* one draw's state as the shaders read it: rdr_hlsl.h's cbuffer U, the
 * same layout as rdr_vulkan.c's U (std140 and HLSL's packing agree here) */
typedef struct RdrdTile { float org[4]; int32_t size[4], wrap[4], cl[4]; } RdrdTile;
typedef struct RdrdU {
    int32_t cc[4][4];
    float prim[4], env[4], fog[4], blendc[4];
    float plod, scale;                /* scale: target pixels to one of the picture's */
    int32_t cycle, filter, fog_blend, alpha_cmp, ntex, balpha, seed, pad;
    float fb[2];
    RdrdTile tile[RDR_NTEX];
    float fog_at[4];                  /* from, step, 1: by distance */
    float fog_share[RDR_FOG_SHARES];
} RdrdU;
_Static_assert(offsetof(RdrdU, prim) == 64 && offsetof(RdrdU, plod) == 128 && offsetof(RdrdU, fb) == 168 &&
               offsetof(RdrdU, tile) == 176 && offsetof(RdrdU, fog_at) == 304 && sizeof(RdrdU) == 448, "RdrdU must match rdr_hlsl.h");

/* a run of vertices to draw under one state */
typedef struct RdrdDraw {
    int mode;                         /* rdr_mode */
    int sc[4];                        /* the scissor: left, top, right, bottom */
    int tex[RDR_NTEX];                /* textures' handles */
    uint32_t first, count;            /* its vertices, in the renderer's ring */
    RdrdU u;
} RdrdDraw;
enum { RDRD_MODE = 1, RDRD_SC = 2, RDRD_TEX = 4, RDRD_U = 8, RDRD_ALL = 15 };

typedef struct rdr_d3d_api {
    const char *name;
    /* the device, and a swap chain for hwnd, of w x h pixels (no window: NULL; minimised:
     * 0 x 0, the swap chain then made by wait); gpu: the adapter's name, out */
    int  (*init)(void *hwnd, int w, int h, char *gpu, int ngpu);
    void (*release)(void);            /* all of it, also after an init that failed */
    int  (*texture)(int tex, const uint8_t *rgba, int w, int h);   /* made for this handle; 0: not */
    void (*texture_free)(int tex);
    /* the swap chain made w x h, and waited for until it takes another picture: 0, not now */
    int  (*wait)(int w, int h);
    /* a picture of w x h; slope: rdr_decal_slope's; show: into the window (wait has said 1);
     * keep: pixels will ask for it */
    int  (*begin)(int w, int h, float slope, int show, int keep);
    int  (*fits)(int n);              /* n more vertices go on where the last ones end */
    RdrVtx *(*vertices)(int n, uint32_t *first);   /* room for them, and where that is; NULL: none */
    int  (*draw)(const RdrdDraw *d, int changed);  /* changed: RDRD_*, since the last; 0: failed */
    void (*clear_depth)(void);
    int  (*end)(void);                /* 1: the picture went to the window */
    const uint32_t *(*pixels)(int *w, int *h);
} rdr_d3d_api;

extern const rdr_d3d_api rdr_d3d12_api, rdr_d3d11_api;

/* ---- shared by the two (rdr_d3d.c) ---- */
/* 1 when hr is a success; else it is told, and noted when it says the card is lost */
int rdrd_ok(long hr, const char *what);
/* room for a picture read back */
uint32_t *rdrd_pixels(int w, int h);
/* p, holding cap things of size, made to hold n (zeroed, the new ones) */
void *rdrd_room(void *p, int *cap, int n, size_t size);

/* the HLSL of both renderers (rdr_hlsl.h) */
extern const char rdrd_hlsl[];

#endif
