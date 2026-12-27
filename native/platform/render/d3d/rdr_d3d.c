/* rdr_d3d.c: rdr.h on Windows: Direct3D 12 where the machine has it, else
 * Direct3D 11 (rdr_d3d_api.h). DKR_D3D=11 or 12 in the environment forces
 * one (d3d_common.h). And what the two renderers have in common.
 *
 * Draws that follow one another with the same state are one (rdr_batch.h): their vertices
 * go straight into the renderer's ring, and the draw is issued when the state changes. The
 * textures' pixels are kept here, for a graphics card that is lost (a driver updated or
 * reset, an external card pulled): the renderer is then made again, whichever starts, with
 * all its textures, and the game goes on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdr_d3d_api.h"
#include "rdr_hlsl.h"
#include "d3d_common.h"
#include "host.h"

extern volatile int dkr_frames_shown;                 /* os/thread.c (DKR_STATS) */

typedef struct tex { uint8_t *rgba; int w, h, made; } tex;   /* made: the renderer has it */

static const rdr_d3d_api *s_api;
static void *s_window;                                /* the host's window (rdr_window) */
static int s_up;                                      /* rdr_init has succeeded once */
static int s_lost;                                    /* the graphics card went */
static tex *s_tex;                                    /* by handle; [0]: the empty 1x1 */
static int s_ntex, s_captex;

static int s_show, s_ww, s_wh;                        /* the window takes a picture, of this size */
static int s_drawing;
static int s_tw, s_th;                                /* the picture's size */
static float s_fb_w, s_fb_h, s_sx = 1, s_sy = 1;      /* target pixels to one of the game's */
static uint32_t s_frames;                             /* the noise's seed */

static RdrdDraw s_b, s_was;                           /* the draw being gathered (count 0: none); the last drawn */
static int s_was_ok;
static RdrState s_st;                                 /* the state of the last draw added, */
static int s_depth;                                   /* and whether it tested depth */

int rdrd_ok(long hr, const char *what)
{
    const unsigned long e = (unsigned long)hr;
    if (hr >= 0)
        return 1;
    /* DXGI_ERROR_DEVICE_REMOVED, _HUNG, _RESET, _DRIVER_INTERNAL_ERROR */
    if (e == 0x887A0005ul || e == 0x887A0006ul || e == 0x887A0007ul || e == 0x887A0020ul) {
        if (s_lost)
            return 0;
        s_lost = 1;
    }
    fprintf(stderr, "rdr: %s: 0x%08lx\n", what, e);
    return 0;
}

uint32_t *rdrd_pixels(int w, int h)
{
    static uint32_t *p;
    static size_t cap;
    size_t n = (size_t)w * (size_t)h;
    if (n > cap) {
        free(p);
        p = (uint32_t *)malloc(n * 4);
        cap = p ? n : 0;
    }
    return p;
}

void *rdrd_room(void *p, int *cap, int n, size_t size)
{
    int c = *cap ? *cap : 64;
    if (n <= *cap)
        return p;
    while (c < n)
        c *= 2;
    p = realloc(p, size * (size_t)c);
    if (!p) {
        fprintf(stderr, "rdr: out of memory\n");
        abort();
    }
    memset((uint8_t *)p + size * (size_t)*cap, 0, size * (size_t)(c - *cap));
    *cap = c;
    return p;
}

/* the host's window, on the main thread when it opens; the swap chain is made
 * for it when the renderer starts */
int rdr_window_now(void *window) { (void)window; return 0; }     /* (it stays) */

void rdr_window(void)
{
    s_window = host_window_handle();
}

/* a renderer, and the textures there are in it */
static int bring_up(void)
{
    const rdr_d3d_api *const order[2] = { &rdr_d3d12_api, &rdr_d3d11_api };
    const int want = d3dc_api_wanted();
    char gpu[128];
    int k, i, w, h;
    host_window_pixels(&w, &h);
    for (k = 0; k < 2; k++) {
        if (want && want != 12 - k)
            continue;
        s_lost = 0;
        gpu[0] = 0;
        if (order[k]->init(s_window, w, h, gpu, sizeof gpu)) {
            for (i = 0; i < s_ntex; i++)
                s_tex[i].made = s_tex[i].rgba && order[k]->texture(i, s_tex[i].rgba, s_tex[i].w, s_tex[i].h);
            if (s_tex[0].made) {
                s_api = order[k];
                fprintf(stderr, "rdr: %s on %s\n", s_api->name, gpu[0] ? gpu : "?");
                return 1;
            }
        }
        order[k]->release();
    }
    return 0;
}

int rdr_init(void)
{
    if (s_up)
        return 1;
    if (!s_ntex) {                                    /* handle 0: no texture, reads zero */
        s_tex = (tex *)rdrd_room(NULL, &s_captex, 1024, sizeof *s_tex);
        s_tex[0].rgba = (uint8_t *)calloc(1, 4);
        s_tex[0].w = s_tex[0].h = 1;
        s_ntex = 1;
    }
    if (!s_tex[0].rgba || !bring_up()) {
        fprintf(stderr, "rdr: neither Direct3D 12 nor 11 starts\n");
        return 0;
    }
    return s_up = 1;
}

/* a renderer there: made again when the card was lost, at once and then every second
 * until one starts */
static int ready(void)
{
    static uint64_t next;
    uint64_t now;
    int i;
    if (s_api && !s_lost)
        return 1;
    if (!s_up || (now = host_ticks_ns()) < next)
        return 0;
    if (s_api) {
        fprintf(stderr, "rdr: the graphics card was lost: made again\n");
        s_api->release();
        s_api = NULL;
        for (i = 0; i < s_ntex; i++)
            s_tex[i].made = 0;
    }
    s_show = 0;
    next = now + 1000000000ull;
    return bring_up();
}

/* ---- textures -------------------------------------------------------------------------- */
int rdr_texture(const uint8_t *rgba, int w, int h)
{
    const size_t n = (size_t)w * (size_t)h * 4;
    tex *t;
    int i;
    if (!s_up || w <= 0 || h <= 0)
        return 0;
    for (i = 1; i < s_ntex; i++)
        if (!s_tex[i].rgba)
            break;
    if (i == s_ntex)
        s_tex = (tex *)rdrd_room(s_tex, &s_captex, ++s_ntex, sizeof *s_tex);
    t = &s_tex[i];
    if (!(t->rgba = (uint8_t *)malloc(n)))
        return 0;
    memcpy(t->rgba, rgba, n);
    t->w = w;
    t->h = h;
    t->made = s_api && !s_lost && s_api->texture(i, rgba, w, h);
    if (!t->made && s_api && !s_lost) {               /* (on a lost card it is made with the others) */
        free(t->rgba);
        t->rgba = NULL;
        return 0;
    }
    return i;
}

static void flush(void);

void rdr_texture_free(int i)
{
    if (i <= 0 || i >= s_ntex || !s_tex[i].rgba)
        return;
    flush();                                          /* the gathered draw reads it, */
    s_was_ok = 0;                                     /* and its handle may be another's next */
    if (s_tex[i].made && s_api)
        s_api->texture_free(i);
    free(s_tex[i].rgba);
    memset(&s_tex[i], 0, sizeof s_tex[i]);
}

/* ---- a picture --------------------------------------------------------------------------- */
int rdr_frame_wait(void)
{
    if (!ready())
        return 0;
    if (s_show)                                       /* (it has waited, and nothing was drawn) */
        return 1;
    if (!s_window || !host_window_shown())
        return 0;
    host_window_pixels(&s_ww, &s_wh);
    if (s_ww <= 0 || s_wh <= 0)
        return 0;
    return s_show = s_api->wait(s_ww, s_wh);
}

void rdr_frame_begin(float fb_w, float fb_h, int keep)
{
    int w = s_ww, h = s_wh;
    if (s_drawing || !ready())
        return;
    if (!s_show) {
        host_window_pixels(&w, &h);
        rdr_target_size(w, h, &w, &h);
    }
    s_frames++;
    s_tw = w;
    s_th = h;
    s_fb_w = fb_w;
    s_fb_h = fb_h;
    s_sx = (float)w / fb_w;
    s_sy = (float)h / fb_h;
    s_b.count = 0;
    s_was_ok = 0;
    s_drawing = s_api->begin(w, h, rdr_decal_slope(s_sy), s_show, keep);
}

static void uniforms(const RdrState *st, RdrdU *u)
{
    int c, k;
    memset(u, 0, sizeof *u);
    for (c = 0; c < 2; c++)
        for (k = 0; k < 4; k++) {
            u->cc[c * 2][k] = st->cc.rgb[c][k];
            u->cc[c * 2 + 1][k] = st->cc.a[c][k];
        }
    memcpy(u->prim, st->prim, sizeof u->prim);
    memcpy(u->env, st->env, sizeof u->env);
    memcpy(u->fog, st->fog, sizeof u->fog);
    memcpy(u->blendc, st->blend, sizeof u->blendc);
    u->plod = st->prim_lod_frac;
    u->scale = s_sy;
    u->cycle = st->cycle;
    u->filter = st->filter;
    u->fog_blend = st->fog_blend;
    u->fog_at[0] = st->fog_from;
    u->fog_at[1] = st->fog_step;
    u->fog_at[2] = (float)st->fog_shared;
    memcpy(u->fog_share, st->fog_share, sizeof u->fog_share);
    u->alpha_cmp = st->alpha_compare;
    u->balpha = st->blend_alpha;
    u->fb[0] = s_fb_w;
    u->fb[1] = s_fb_h;
    u->seed = (int32_t)s_frames;
    for (k = 0; k < RDR_NTEX; k++) {
        const RdrTile *t = &st->tile[k];
        if (!t->tex)
            continue;
        u->ntex |= 1 << k;
        u->tile[k].org[0] = t->s0;
        u->tile[k].org[1] = t->t0;
        u->tile[k].org[2] = t->sscale;
        u->tile[k].org[3] = t->tscale;
        u->tile[k].size[0] = t->w;
        u->tile[k].size[1] = t->h;
        u->tile[k].size[2] = t->mask_s;
        u->tile[k].size[3] = t->mask_t;
        u->tile[k].wrap[0] = t->clamp_s;
        u->tile[k].wrap[1] = t->clamp_t;
        u->tile[k].wrap[2] = t->mirror_s;
        u->tile[k].wrap[3] = t->mirror_t;
        u->tile[k].cl[0] = t->clamp_w;
        u->tile[k].cl[1] = t->clamp_h;
    }
}

/* the gathered draw, issued, with what is new in its state */
static void flush(void)
{
    int changed = RDRD_ALL;
    if (!s_drawing || !s_b.count)
        return;
    if (s_was_ok)
        changed = (s_b.mode != s_was.mode ? RDRD_MODE : 0) |
                  (memcmp(s_b.sc, s_was.sc, sizeof s_b.sc) ? RDRD_SC : 0) |
                  (memcmp(s_b.tex, s_was.tex, sizeof s_b.tex) ? RDRD_TEX : 0) |
                  (memcmp(&s_b.u, &s_was.u, sizeof s_b.u) ? RDRD_U : 0);
    if ((s_was_ok = s_api->draw(&s_b, changed)) != 0 && changed)
        s_was = s_b;
    s_b.count = 0;
}

static void draw(const RdrState *st, const RdrVtx *v, int n, int depth)
{
    RdrVtx *to;
    uint32_t first;
    if (!s_drawing || n <= 0)
        return;
    /* the last draw's state again: straight into its run */
    if (!(s_b.count && depth == s_depth && !memcmp(st, &s_st, sizeof *st))) {
        RdrdU u;
        int sc[4], h[RDR_NTEX], mode, k;
        if (!rdr_scissor(st, s_sx, s_sy, s_tw, s_th, sc))
            return;
        mode = rdr_mode(st, depth);
        uniforms(st, &u);
        rdr_handles(st, h);
        for (k = 0; k < RDR_NTEX; k++)
            if (h[k] <= 0 || h[k] >= s_ntex || !s_tex[h[k]].made)
                h[k] = 0;
        if (!s_b.count || mode != s_b.mode || memcmp(sc, s_b.sc, sizeof sc) || memcmp(h, s_b.tex, sizeof h) ||
            memcmp(&u, &s_b.u, sizeof u)) {
            flush();
            s_b.mode = mode;
            memcpy(s_b.sc, sc, sizeof sc);
            memcpy(s_b.tex, h, sizeof h);
            s_b.u = u;
        }
        s_st = *st;
        s_depth = depth;
    }
    if (s_b.count && !s_api->fits(n))
        flush();
    if (!(to = s_api->vertices(n, &first)))
        return;
    memcpy(to, v, (size_t)n * sizeof *v);
    if (!s_b.count)
        s_b.first = first;
    s_b.count += (uint32_t)n;
}

void rdr_triangles(const RdrState *st, const RdrVtx *v, int n)
{
    draw(st, v, n, 1);
}

void rdr_rect(const RdrState *st, float x0, float y0, float x1, float y1, float s, float t, float dsdx,
              float dtdy, int fill, const float rgba[4])
{
    RdrVtx q[RDR_RECT_VTX];
    RdrState f;
    int n;
    if (!s_drawing)
        return;
    n = rdr_rect_vertices(st, x0, y0, x1, y1, s, t, dsdx, dtdy, fill, rgba, s_sx, s_sy, &f, q);
    draw(&f, q, n, 0);
}

void rdr_clear_depth(void)
{
    if (!s_drawing)
        return;
    flush();
    s_api->clear_depth();
}

void rdr_frame_end(void)
{
    if (!s_drawing)
        return;
    flush();
    s_drawing = 0;
    if (s_api->end())
        dkr_frames_shown = dkr_frames_shown < 0 ? 1 : dkr_frames_shown + 1;
    s_show = 0;
}

const uint32_t *rdr_frame_pixels(int *w, int *h)
{
    *w = *h = 0;
    return s_api && !s_lost && !s_drawing ? s_api->pixels(w, h) : NULL;
}
