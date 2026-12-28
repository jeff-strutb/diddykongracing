/* gbi.h: how the game draws: a list of native drawing commands it builds each
 * frame, run by the drawer (platform/gfx/drawer.c).
 *
 * A command (Gfx) is a typed record in the host's byte order holding native
 * pointers: an operation and its operands, nothing packed into words. The macros
 * keep the names and arguments the game's code always used; what they build is a
 * native record. The models' lists and the lists in the game's own data are the
 * same records, made from the cartridge's once, by the build (convert/).
 *
 * A picture is bound to a slot (gxBindTexture): a native image (dkr_image.h), how
 * it wraps and the window of it that is read. Nothing is ever loaded.
 * There are no segments: every list, vertex and picture is a pointer.
 *
 * A list is read from end to end while it is handed over (MachineFrameDraw), with all it
 * points at; the game may use the memory again at once.
 *
 * At a list's start the geometry mode, the other modes the gSPSetOtherMode commands change,
 * the fog, the matrices and the vertices are as after a start of the console's program:
 * nothing set. The colours, the combiner, the scissor and the bound textures are as the
 * list before left them. */
#ifndef DKR_GBI_H
#define DKR_GBI_H
#include <stdint.h>
#include "dkr_image.h"

/* ---- the commands ---------------------------------------------------------- */
enum {
    GX_NOP,             /* nothing (a sync: the drawer has no pipeline to wait on) */
    GX_MTX,             /* x: the matrix slot 0..2 it goes into, which is then the one in use; p: Mtx. A
                           slot holds model, view and projection in one: the game multiplies them */
    GX_USEMTX,          /* x: the slot vertices are transformed with from here on */
    GX_BILLBOARD,       /* x: 1: where vertex slot 0 came to lie is added to where each vertex loaded from
                           here on does: sprites that face the camera; 0: not */
    GX_VIEWPORT,        /* x: 1: a view of the world (gxViewportWide); p: Vp */
    GX_VTX,             /* x: count, 1..32; y: 0: into the slots from 0, 1: behind those of the last
                           command that had 0 here (two such in a row take the same slots);
                           p: Vertex[count] */
    GX_TRIS,            /* x: count, 1..16; y: textured; p: Triangle[count] */
    GX_CALL,            /* p: a native list (Gfx), run to its GX_END */
    GX_CALLN,           /* a: n; p: a native list of which n commands are run (it has no GX_END) */
    GX_END,
    GX_GEOM_SET,        /* a: bits */
    GX_GEOM_CLEAR,      /* a: bits */
    GX_OTHERMODE_H,     /* x: shift; y: length; a: the field's value (in place) */
    GX_OTHERMODE_L,
    GX_SETOTHERMODE,    /* a: the high word (24 bits); b: the low. A GX_OTHERMODE_ after it brings back what
                           those before it had set, for they keep a word of their own */
    GX_TEXTURE,         /* y: the slot triangles are drawn with, and the next one, as texels 0 and 1 */
    GX_FOGFACTOR,       /* a: multiplier (16 bits) << 16 | offset (16 bits) */
    GX_FOGTABLE,        /* p: a FogTable: from here on how much fog there is goes by it and not by the
                           factor above; NULL: by that again */
    GX_TEXRECT,         /* x: tile; a: x0 | y0 << 16; b: x1 | y1 << 16 (10.2); then two GX_HALF */
    GX_HALF1,           /* a: a rectangle's s << 16 | t (texrect) */
    GX_HALF2,           /* a: its dsdx << 16 | dtdy */
    GX_SCISSOR,         /* y: 1: a view of the world (gxScissorWide); a: x0 | y0 << 16; b: x1 | y1 << 16 (10.2) */
    GX_FILLRECT,        /* a: x0 | y0 << 16; b: x1 | y1 << 16 (10.2; in the fill cycle x1 and y1 are in it,
                           else not). One that covers the 320 or the 240 covers the window; any other
                           lies where it says, beside them too */
    GX_FILLCOLOR,       /* a: colour (two RGBA5551 pixels) */
    GX_FOGCOLOR,        /* a: RGBA */
    GX_BLENDCOLOR,      /* a: RGBA */
    GX_PRIMCOLOR,       /* x: min level; y: LOD fraction; a: RGBA */
    GX_ENVCOLOR,        /* a: RGBA */
    GX_COMBINE,         /* a: the mux's high 24 bits; b: its low word */
    GX_PRIMDEPTH,       /* a: z << 16 | dz */
    GX_BIND,            /* a texture bound to a slot, first record (gxBindTexture): x: slot 0..7;
                           a: the first texel's column | row << 16 in the image; p: the DkrImage */
    GX_BIND_WRAP,       /* its second: x: slot; y: s wrap; z: t wrap (GX_TX_*); a: s mask | t mask << 8 |
                           s shift << 16 | t shift << 24 (a mask is log2 of the period, 0 none; a shift
                           divides the coordinate by 2 to its power up to 10, 11 to 15 multiply it by
                           2 to the power of 16 less it) */
    GX_WINDOW,          /* its third (or alone, to move the window): x: slot; a: s0 | t0 << 16 (the window's
                           origin, signed quarter texels); b: width | height << 16 (texels) */
    GX_JUMP,            /* p: a native list, not returned from */
    GX_CLEAR_DEPTH,     /* a: x0 | y0 << 16; b: x1 | y1 << 16 (pixels, x1 y1 not in it): the depth to the farthest.
                           Stretched over the window as the views of the world are */
    GX_CLEAR_COLOUR,    /* the same; x, y: the colour as RGBA5551, high byte then low */
    GX_KEY,             /* p: whose drawing follows, a: which part of it, b: its serial number. A picture
                           between two ticks blends a thing's matrices and vertices with those the same
                           key had in the tick before (gxKey) */
    GX_CUT,             /* x: 1: what follows is not blended with the tick before; 0: it is again */
    GX_ANCHOR,          /* x: GX_LEFT, GX_CENTRE, GX_RIGHT: what follows is moved out to that side of a
                           window wider than 4:3 */
    GX_KARTS,           /* x: GX_KARTS_RESTORED or GX_KARTS_ORIGINAL: the vertices and triangles that follow are
                           left out while the player has the other karts; GX_KARTS_ALL: no longer */
    GX_NOPS
};

typedef struct Gfx {
    uint8_t  op;        /* GX_* */
    uint8_t  x, y, z;
    uint32_t a, b;
    const void *p;      /* a native pointer, when the operand is one */
} Gfx;

/* a matrix, row by row: m[3] is the place */
typedef struct Mtx { float m[4][4]; } Mtx;

/* a vertex: its place in model units and its colour. Its texture coordinates are the triangle's */
typedef struct Vertex {
    int16_t x, y, z;
    uint8_t r, g, b, a;
} Vertex;

/* a triangle: which vertex slots, and the texture coordinates at each, 32 to a texel. flags: 0x40 it
 * is seen from both sides, 0x80 it mirrors its surroundings and has no coordinates yet */
typedef struct Triangle {
    union {
        struct { uint8_t flags, vi0, vi1, vi2; } s;
        uint8_t v[4];           /* the same, by number */
    } vi;
    int16_t u0, v0;
    int16_t u1, v1;
    int16_t u2, v2;
} Triangle;

/* fog as the DS has it: a share of the fog's colour for how far a pixel is. share[0] of it up to `from',
 * each next one `step' farther, even between two, the last from there on. In the world's units */
#define FOG_SHARES 32
typedef struct FogTable {
    float from;
    float step;
    float share[FOG_SHARES];
} FogTable;

typedef struct Vp_t {                /* the viewport: scale and translation, in quarter pixels */
    int16_t vscale[4];
    int16_t vtrans[4];
} Vp_t;

typedef union Vp {
    Vp_t vp;
    long long force_structure_alignment;
} Vp;

/* a command's pointer operand: a pointer */
#define GX_PTR(x) ((const void *)(x))
/* the same, checked to be what the command wants */
#define GX_LIST(x) (1 ? (x) : (const Gfx *)0)

#define GX_CMD(pkt, o, xx, yy, zz, aa, bb, pp)                          \
{                                                                       \
    Gfx *gx_cmd_ = (Gfx *)(pkt);                                        \
    gx_cmd_->op = (o);                                                  \
    gx_cmd_->x = (uint8_t)(xx);                                         \
    gx_cmd_->y = (uint8_t)(yy);                                         \
    gx_cmd_->z = (uint8_t)(zz);                                         \
    gx_cmd_->a = (uint32_t)(aa);                                        \
    gx_cmd_->b = (uint32_t)(bb);                                        \
    gx_cmd_->p = (pp);                                                  \
}

/* ---- libultra's constants the game uses ------------------------------------- */
#define G_SETOTHERMODE_L    0xb9
#define G_SETOTHERMODE_H    0xba
#ifndef MIN
#define MIN(a, b)           ((a) < (b) ? (a) : (b))
#endif
#define G_IM_FMT_RGBA       0
#define G_IM_FMT_CI         2
#define G_IM_FMT_I          4
#define G_IM_SIZ_4b         0
#define G_IM_SIZ_16b        2
#define G_MAXFBZ            0x3fff
#define GPACK_ZDZ(z, dz)    ((z) << 2 | (dz))
#define G_SC_NON_INTERLACE  0

#define G_MDSFT_RENDERMODE  3
#define G_MDSFT_RGBDITHER   6
#define G_MDSFT_CYCLETYPE   20

#define G_CYC_1CYCLE        (0 << G_MDSFT_CYCLETYPE)
#define G_CYC_FILL          (3 << G_MDSFT_CYCLETYPE)
#define G_CD_DISABLE        (3 << G_MDSFT_RGBDITHER)

/* render modes used so far, as libultra composes them */
#define G_RM_CLD_SURF       0x00404340
#define G_RM_CLD_SURF2      0x00104340
#define G_RM_OPA_SURF       0x0c084000
#define G_RM_OPA_SURF2      0x03024000

#define GPACK_RGBA5551(r, g, b, a) ((((r) << 8) & 0xf800) | (((g) << 3) & 0x7c0) | \
                                    (((b) >> 2) & 0x3e) | ((a) & 0x1))

#define _SHIFTL(v, s, w) \
    ((unsigned int)(((unsigned int)(v) & ((0x01 << (w)) - 1)) << (s)))

#define G_MDSFT_ALPHACOMPARE 0
#define G_MDSFT_ALPHADITHER 4
#define G_MDSFT_TEXTFILT    12
#define G_MDSFT_TEXTLUT     14
#define G_MDSFT_TEXTLOD     16
#define G_MDSFT_TEXTDETAIL  17
#define G_IM_FMT_IA         3
#define G_IM_SIZ_8b         1
#define G_MDSFT_TEXTPERSP   19
#define G_TP_NONE           (0 << G_MDSFT_TEXTPERSP)
#define G_TP_PERSP          (1 << G_MDSFT_TEXTPERSP)
#define G_CYC_2CYCLE        (1 << G_MDSFT_CYCLETYPE)
#define G_RM_PASS           0x0c080000
#define G_RM_XLU_SURF2      0x00104240
#ifndef MAX
#define MAX(a, b)           ((a) > (b) ? (a) : (b))
#endif

/* ---- the commands, by libultra's names -------------------------------------- */
#define gDPPipeSync(pkt)            GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL)
#define gDPFullSync(pkt)            GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL)

/* the game's own: matrix slots (0 to 3, not shifted), vertices, triangles, sprites, lists of n */
#define gSPMatrix(pkt, m, slot)     GX_CMD(pkt, GX_MTX, slot, 0, 0, 0, 0, (1 ? (m) : (const Mtx *)0))
#define gSPUseMatrix(pkt, slot)     GX_CMD(pkt, GX_USEMTX, slot, 0, 0, 0, 0, NULL)
#define gSelectMatrix(pkt, slot)    gSPUseMatrix(pkt, slot)
#define gSPBillboard(pkt, on)       GX_CMD(pkt, GX_BILLBOARD, on, 0, 0, 0, 0, NULL)
#define gSPVertices(pkt, v, n)      GX_CMD(pkt, GX_VTX, n, 0, 0, 0, 0, (1 ? (v) : (const Vertex *)0))
#define gSPMoreVertices(pkt, v, n)  GX_CMD(pkt, GX_VTX, n, 1, 0, 0, 0, (1 ? (v) : (const Vertex *)0))
#define gSPTriangles(pkt, t, n, textured) \
    GX_CMD(pkt, GX_TRIS, n, (textured) != 0, 0, 0, 0, (1 ? (t) : (const Triangle *)0))
/* the same, its texture coordinates blended between two ticks as its vertices are */
#define gxTrianglesTurning(pkt, t, n, textured) \
    GX_CMD(pkt, GX_TRIS, n, (textured) != 0, 1, 0, 0, (1 ? (t) : (const Triangle *)0))
#define gSPShortList(pkt, dl, n)    GX_CMD(pkt, GX_CALLN, 0, 0, 0, n, 0, GX_LIST(dl))
#define gSPShortDisplayList(pkt, dl, n) gSPShortList(pkt, dl, n)
#define gSPNoOp(pkt)                GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL)
#define gSPViewport(pkt, v)         GX_CMD(pkt, GX_VIEWPORT, 0, 0, 0, 0, 0, (1 ? (v) : (const Vp *)0))
/* a view of the world: the same, stretched from the picture's middle to fill the window */
#define gxViewportWide(pkt, v)      GX_CMD(pkt, GX_VIEWPORT, 1, 0, 0, 0, 0, (1 ? (v) : (const Vp *)0))
#define gxKey(pkt, owner, serial, part) GX_CMD(pkt, GX_KEY, 0, 0, 0, part, serial, GX_PTR(owner))
#define gxCut(pkt, on)              GX_CMD(pkt, GX_CUT, on, 0, 0, 0, 0, NULL)
#define gxAnchor(pkt, side)         GX_CMD(pkt, GX_ANCHOR, side, 0, 0, 0, 0, NULL)
enum { GX_CENTRE, GX_LEFT, GX_RIGHT };
#define gxKarts(pkt, which)         GX_CMD(pkt, GX_KARTS, which, 0, 0, 0, 0, NULL)
enum { GX_KARTS_ALL, GX_KARTS_RESTORED, GX_KARTS_ORIGINAL };
#define gSPDisplayList(pkt, dl)     GX_CMD(pkt, GX_CALL, 0, 0, 0, 0, 0, GX_LIST(dl))
#define gSPEndDisplayList(pkt)      GX_CMD(pkt, GX_END, 0, 0, 0, 0, 0, NULL)
#define gSPPerspNormalize(pkt, s)   GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL)
#define gSPSetOtherMode(pkt, cmd, sft, len, data) \
    GX_CMD(pkt, (cmd) == G_SETOTHERMODE_H ? GX_OTHERMODE_H : GX_OTHERMODE_L, sft, len, 0, data, 0, NULL)
#define gDPSetCombine(pkt, muxs0, muxs1) \
    GX_CMD(pkt, GX_COMBINE, 0, 0, 0, (muxs0) & 0xFFFFFF, muxs1, NULL)
#define gDPSetPrimDepth(pkt, z, dz) \
    GX_CMD(pkt, GX_PRIMDEPTH, 0, 0, 0, _SHIFTL(z, 16, 16) | _SHIFTL(dz, 0, 16), 0, NULL)
#define gDPSetPrimColor(pkt, m, l, r, g, b, a)                          \
    GX_CMD(pkt, GX_PRIMCOLOR, m, l, 0, _SHIFTL(r, 24, 8) | _SHIFTL(g, 16, 8) | \
           _SHIFTL(b, 8, 8) | _SHIFTL(a, 0, 8), 0, NULL)
/* places are signed quarter pixels in 16 bits: they may lie outside the 320 x 240 */
#define gDPFillRectangle(pkt, ulx, uly, lrx, lry) \
    GX_CMD(pkt, GX_FILLRECT, 0, 0, 0, _SHIFTL((ulx) * 4, 0, 16) | _SHIFTL((uly) * 4, 16, 16), \
           _SHIFTL((lrx) * 4, 0, 16) | _SHIFTL((lry) * 4, 16, 16), NULL)
#define GX_SCISSOR_(pkt, wide, ulx, uly, lrx, lry)                      \
    GX_CMD(pkt, GX_SCISSOR, 0, wide, 0,                                 \
           _SHIFTL((int)((float)(ulx) * 4.0f), 0, 16) | _SHIFTL((int)((float)(uly) * 4.0f), 16, 16), \
           _SHIFTL((int)((float)(lrx) * 4.0f), 0, 16) | _SHIFTL((int)((float)(lry) * 4.0f), 16, 16), NULL)
#define gDPSetScissor(pkt, mode, ulx, uly, lrx, lry) GX_SCISSOR_(pkt, 0, ulx, uly, lrx, lry)
/* a world view's scissor, stretched as gxViewportWide's */
#define gxScissorWide(pkt, ulx, uly, lrx, lry) GX_SCISSOR_(pkt, 1, ulx, uly, lrx, lry)
#define gDPSetFillColor(pkt, d)     GX_CMD(pkt, GX_FILLCOLOR, 0, 0, 0, d, 0, NULL)
/* a part of the screen cleared: its depth, its colour (RGBA5551) */
#define gxClearDepth(pkt, x0, y0, x1, y1) \
    GX_CMD(pkt, GX_CLEAR_DEPTH, 0, 0, 0, _SHIFTL(x0, 0, 16) | _SHIFTL(y0, 16, 16), \
           _SHIFTL(x1, 0, 16) | _SHIFTL(y1, 16, 16), NULL)
#define gxClearColour(pkt, x0, y0, x1, y1, c) \
    GX_CMD(pkt, GX_CLEAR_COLOUR, (c) >> 8, (c) & 0xFF, 0, _SHIFTL(x0, 0, 16) | _SHIFTL(y0, 16, 16), \
           _SHIFTL(x1, 0, 16) | _SHIFTL(y1, 16, 16), NULL)
/* a texture bound to a slot: the native image (its first texel is at column ox, row oy), how
 * each axis wraps (GX_TX_*) and its mask and shift, and the window of texels it is read
 * through: origin (s0, t0) in quarter texels, size (w, h) in texels. The three records run
 * in order. */
#define GX_TX_WRAP      0
#define GX_TX_MIRROR    1
#define GX_TX_CLAMP     2
#define gxBindTexture(pkt, slot, image, ox, oy, cms, cmt, \
                      masks, maskt, shifts, shiftt, s0, t0, w, h)       \
{                                                                       \
    GX_CMD(pkt, GX_BIND, slot, 0, 0, _SHIFTL(ox, 0, 16) | _SHIFTL(oy, 16, 16), 0, GX_PTR(image)); \
    GX_CMD(pkt, GX_BIND_WRAP, slot, cms, cmt,                           \
           _SHIFTL(masks, 0, 8) | _SHIFTL(maskt, 8, 8) | _SHIFTL(shifts, 16, 8) | _SHIFTL(shiftt, 24, 8), \
           0, NULL);                                                    \
    GX_CMD(pkt, GX_WINDOW, slot, 0, 0, _SHIFTL(s0, 0, 16) | _SHIFTL(t0, 16, 16),    \
           _SHIFTL(w, 0, 16) | _SHIFTL(h, 16, 16), NULL);               \
}
/* the window alone (a slot's texture read through another part of itself) */
#define gxTextureWindow(pkt, slot, s0, t0, w, h) \
    GX_CMD(pkt, GX_WINDOW, slot, 0, 0, _SHIFTL(s0, 0, 16) | _SHIFTL(t0, 16, 16), \
           _SHIFTL(w, 0, 16) | _SHIFTL(h, 16, 16), NULL)
#define gSPTexture(pkt, s, t, level, tile, on)                          \
    GX_CMD(pkt, GX_TEXTURE, 0, (tile) & 7, 0, 0, 0, NULL)
#define gDPSetCycleType(pkt, type)  \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_CYCLETYPE, 2, type)
#define gDPSetColorDither(pkt, mode) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_RGBDITHER, 2, mode)
#define gDPSetRenderMode(pkt, c0, c1) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, (c0) | (c1))
#define gSPSetGeometryMode(pkt, word)   GX_CMD(pkt, GX_GEOM_SET, 0, 0, 0, word, 0, NULL)
#define gSPClearGeometryMode(pkt, word) GX_CMD(pkt, GX_GEOM_CLEAR, 0, 0, 0, word, 0, NULL)
#define gDPSetBlendColor(pkt, r, g, b, a) \
    GX_CMD(pkt, GX_BLENDCOLOR, 0, 0, 0, _SHIFTL(r, 24, 8) | _SHIFTL(g, 16, 8) | _SHIFTL(b, 8, 8) | _SHIFTL(a, 0, 8), 0, NULL)
#define gDPSetAlphaCompare(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_L, G_MDSFT_ALPHACOMPARE, 2, type)
#define gDPSetAlphaDither(pkt, mode) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_ALPHADITHER, 2, mode)
#define gDPSetTextureFilter(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_TEXTFILT, 2, type)
#define G_TT_NONE           0
#define gDPSetTextureLUT(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_TEXTLUT, 2, type)
#define gDPSetTextureLOD(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_TEXTLOD, 1, type)
#define gDPSetTextureDetail(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_TEXTDETAIL, 2, type)
#define gDPSetTexturePersp(pkt, type) \
    gSPSetOtherMode(pkt, G_SETOTHERMODE_H, G_MDSFT_TEXTPERSP, 1, type)

#define gSPFogFactor(pkt, fm, fo) \
    GX_CMD(pkt, GX_FOGFACTOR, 0, 0, 0, _SHIFTL(fm, 16, 16) | _SHIFTL(fo, 0, 16), 0, NULL)
#define gSPFogPosition(pkt, min, max) \
    gSPFogFactor(pkt, (500 * 0x100) / ((max) - (min)), (500 - (min)) * 0x100 / ((max) - (min)))
#define gSPFogTable(pkt, table) \
    GX_CMD(pkt, GX_FOGTABLE, 0, 0, 0, 0, 0, table)
#define gDPSetFogColor(pkt, r, g, b, a) \
    GX_CMD(pkt, GX_FOGCOLOR, 0, 0, 0, _SHIFTL(r, 24, 8) | _SHIFTL(g, 16, 8) | _SHIFTL(b, 8, 8) | _SHIFTL(a, 0, 8), 0, NULL)
#define gDPSetEnvColor(pkt, r, g, b, a) \
    GX_CMD(pkt, GX_ENVCOLOR, 0, 0, 0, _SHIFTL(r, 24, 8) | _SHIFTL(g, 16, 8) | _SHIFTL(b, 8, 8) | _SHIFTL(a, 0, 8), 0, NULL)

/* the clip ratio: the drawer cuts triangles where the game's own ratio, 2, has them cut
   (four commands still, as the game counts its list) */
#define gSPClipRatio1(pkt)                                              \
{                                                                       \
    GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL);                           \
    GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL);                           \
    GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL);                           \
    GX_CMD(pkt, GX_NOP, 0, 0, 0, 0, 0, NULL);                           \
}
#define gSPClipRatio(pkt, r) gSPClipRatio1(pkt)

/* a rectangle: the command, then its texture coordinates and their steps. Places are
 * signed quarter pixels in 16 bits; the drawer clips */
#define gSPTextureRectangle(pkt, xl, yl, xh, yh, tile, s, t, dsdx, dtdy) \
{                                                                       \
    GX_CMD(pkt, GX_TEXRECT, (tile) & 7, 0, 0, _SHIFTL(xl, 0, 16) | _SHIFTL(yl, 16, 16), \
           _SHIFTL(xh, 0, 16) | _SHIFTL(yh, 16, 16), NULL);             \
    GX_CMD(pkt, GX_HALF1, 0, 0, 0, _SHIFTL(s, 16, 16) | _SHIFTL(t, 0, 16), 0, NULL); \
    GX_CMD(pkt, GX_HALF2, 0, 0, 0, _SHIFTL(dsdx, 16, 16) | _SHIFTL(dtdy, 0, 16), 0, NULL); \
}
#define gSPScisTextureRectangle(pkt, xl, yl, xh, yh, tile, s, t, dsdx, dtdy) \
    gSPTextureRectangle(pkt, xl, yl, xh, yh, tile, s, t, dsdx, dtdy)

#endif
