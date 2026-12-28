/* drawer.c: draws the lists of commands the game builds each tick (include/gbi.h: typed
 * records with native pointers) onto a renderer (render/rdr.h).
 *
 * The console drew them with a program of its own on its signal processor and the pixel
 * processor behind it, and this does what they did with this game's lists, in two steps:
 *
 * The game's thread runs a list once, when it is handed over (dkr_draw_capture). That gives
 * a Tick: every vertex where its matrix puts it, every triangle with the state it is drawn
 * under, the rectangles, in the order they are drawn. Nothing in it points into the game's
 * memory; textures are copied when they are first seen.
 *
 * The display's thread draws pictures from the ticks kept (dkr_draw_picture), as many as the
 * screen takes: each the newer of two ticks, with its vertices, rectangles, scissors and
 * colours on the way from where they were in the older. Culling, clipping, fog and the
 * viewport are worked out for each picture. A tick is at its place exactly when the next one
 * begins, so a picture shows the game as it was a little more than a tick ago.
 *
 * What is the same thing in both ticks is told by the keys in the list (gxKey): within one, the
 * first group of vertices belongs to the first, the second to the second, when both ticks
 * have as many. Otherwise those are paired that came from the same place in memory and have
 * the same shape (the course's blocks, of which others are seen each tick), and rectangles that
 * show the same (align_rects). What finds no partner, or was cut (gxCut), is drawn as the newer tick has it.
 *
 * Of the console's program (its commands are in gbi.h):
 *   - a vertex is transformed as it is loaded, by one of three matrices; with billboards on,
 *     where vertex 0 lies is added to it
 *   - fog takes the place of a vertex's alpha: its depth, -1 near to 1 far, by a factor and an
 *     offset
 *   - a triangle brings its own texture coordinates, and is seen from the front unless it says
 *     from both sides; with G_CULL_FRONT from behind, for a mirrored course
 *   - one that lies wholly beyond one side of the view is not drawn. One that reaches far
 *     beyond (half the view's size on each side) or through the near or far plane is cut there.
 *     The near plane lies nearer by as much as the picture is wider or taller than the console's:
 *     towards its sides things are seen that are beside the camera
 *     Colours run evenly across the screen between a triangle's corners, not in perspective,
 *     so where it is cut shows a little: the places are the console's
 *   - the other modes as set by the lists' own commands are a word apart from those set for the
 *     pixel processor directly (gbi.h, GX_SETOTHERMODE)
 *
 * The console's pixel processor drew the pixels an edge touches in part so that meshes whose
 * edges meet show no seam. Here each pixel has four samples, and the course's meshes were found
 * to share their corners all but a few times in each course: nothing is done for seams. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "host.h"
#include "drawer.h"
#include "dkr_keys.h"
#include "dkr_image.h"
#include "../render/rdr.h"
#include "../render/png.h"

/* ---- debugging switches (environment, read once) ------------------------------ *
 *   DKR_DRAWLOG=1        log each command that draws, and its state, to stderr
 *   DKR_TEXDUMP=DIR      write every texture made as a PNG
 *   DKR_TICKHASH=FILE    a line for each tick: its retrace, and hashes of its vertices' places,
 *                        their colours, the triangles, the rectangles and the states. No
 *                        renderer has a part in it: the same run gives the same file on
 *                        every system
 *   DKR_ONLYTRIS=N / DKR_SKIPTRIS=N   draw only the first N / skip the first N
 *                        triangles of each picture (to find what draws a region) */
static int s_log, s_only = -1, s_skip;
static const char *s_texdump;
static FILE *s_ticks;

static void *grown(void *p, int *room, int need, size_t size)
{
    if (need <= *room)
        return p;
    *room = need + need / 2 + 64;
    p = realloc(p, (size_t)*room * size);
    if (!p) {
        fprintf(stderr, "drawer: out of memory\n");
        abort();
    }
    return p;
}
/* an array and its size, array and array_room: room for n and `more' */
#define ROOM(array, n, more) ((array) = grown((array), &(array##_room), (n) + (more), sizeof *(array)))

/* ---- a tick, as it is kept --------------------------------------------------------- */
#define NONE (-1)

typedef struct {                /* a vertex: its place before the viewport, and its colour, 0..1 */
    float x, y, z, w;
    float r, g, b, a;
} Corner;

typedef struct {                /* what one key had, of one kind */
    int first, last, n;
} Chain;

typedef struct {
    uint64_t key;
    int next;                   /* in its bucket */
    Chain loads, runs, rects;
} Key;

typedef struct {                /* where a group came from, and its place in the chains */
    const void *src;            /* for telling it again: where it lay (never read through), */
    uint32_t shape;             /* and a number for how it looked */
    int key;
    int next;                   /* the next of its key */
    int bucket;                 /* the next in its bucket of the table by src */
    int cut;                    /* 1: not to be blended */
    int pair;                   /* the one of the tick before that it was; NONE */
} Place;

typedef struct {                /* vertices loaded together */
    Place at;
    int v0, n;                  /* in the tick's corners */
    float vp[4];                /* the viewport, in the picture's pixels: half its size, its middle */
    int fog;
    float fog_mul, fog_ofs;
    int lens;                   /* seen in perspective */
} Load;

enum { SEEN_BOTH, SEEN_FRONT, SEEN_BACK };
typedef struct {
    int v[3];
    uint8_t slot[3];            /* the vertex slots it named */
    uint8_t seen;               /* SEEN_ */
    uint8_t flat;               /* the first corner's colour all over */
    uint8_t turning;            /* its texture coordinates go straight from tick to tick (gxTrianglesTurning) */
    float st[3][2];             /* texels */
} Tri;

typedef struct {                /* triangles given together */
    Place at;
    int t0, n;
    int st;                     /* the state they are drawn under */
    float scissor[4];           /* in the picture's pixels, as all below */
} Run;

typedef struct {
    Place at;
    int st;
    float scissor[4];
    float box[4];               /* x0, y0, x1, y1 */
    float s, t, dsdx, dtdy;
    int fill;                   /* rdr_rect's */
    float rgba[4];
} Rect;

enum { DO_RUN, DO_RECT, DO_CLEAR };
typedef struct {
    int what, i;                /* DO_CLEAR: a rect, whose box's depth is cleared */
} Do;

#define BUCKETS 1024            /* a power of two */
typedef struct {
    uint32_t seq;               /* its number, from 1; 0: empty */
    int busy;                   /* a picture is being drawn from it */
    uint32_t at;                /* the retrace it began with */
    float w, h;                 /* the picture's size in the game's pixels */
    int ready;                  /* its textures are the renderer's */
    Corner *corner; int corner_room, ncorner;
    Load *load;     int load_room, nload;
    Tri *tri;       int tri_room, ntri;
    Run *run;       int run_room, nrun;
    Rect *rect;     int rect_room, nrect;
    Do *todo;       int todo_room, ntodo;
    RdrState *state; int state_room, nstate;    /* tile[].tex: a number of s_tex until ready */
    Key *key;       int key_room, nkey;
    int keys[BUCKETS], loads[BUCKETS], runs[BUCKETS];
} Tick;

/* A picture is drawn from two ticks that follow each other, the later of them one of the last
 * three; so the last four stay. Two more may be in use by a picture that was begun before
 * others came, and one is being made. */
#define TICKS 8
#define KEPT 4
static Tick s_tick[TICKS];
static uint32_t s_seq;          /* the newest tick's */
static double s_late;           /* how long after its retrace a tick comes, at worst, in retraces */
static host_mutex *s_lock;      /* the above, each tick's seq and busy, and the textures' lists */
static Tick *s_new;             /* the one being made */

static uint32_t hashed(uint32_t h, const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}

static uint64_t mix64(uint64_t h)
{
    h = (h ^ h >> 32) * 0xD6E8FEB86659FD93ull;
    h = (h ^ h >> 32) * 0xD6E8FEB86659FD93ull;
    return h ^ h >> 32;
}

static unsigned bucket_of(uint64_t h)
{
    return (unsigned)(h >> 20) & (BUCKETS - 1);
}

/* ---- textures: copies of the game's images ------------------------------------------ *
 * One for each way a slot reads an image: its address and number (gen), the first texel and the
 * size. The game's thread finds and makes them, and takes those no tick has used for a while
 * out; the thread that draws hands their pixels to the renderer, and lets the renderer's go. */
#define TEXTURES 8192
#define TEXKEEP  240                                  /* ticks */
typedef struct {
    const DkrImage *img;                              /* the game's thread's alone, this and the next six: */
    const uint32_t *rgba;
    uint32_t gen;
    int ox, oy;
    int next;                                         /* in its bucket */
    uint32_t used;                                    /* the last tick that has it */
    int w, h;
    uint32_t *px;                                     /* the pixels, until the renderer has them */
    int handle;                                       /* the renderer's */
    uint32_t sum;                                     /* for DKR_TICKHASH: a hash of the pixels */
} Tex;
static Tex s_tex[TEXTURES];                           /* 0 is none */
static int s_tex_bucket[BUCKETS];
static int s_tex_made = 1;                            /* those from here on were never used */
static int s_tex_free[TEXTURES], s_tex_nfree;         /* others that can be used again */
static int s_tex_gone[TEXTURES], s_tex_ngone;         /* taken out, the renderer's still to be let go */

typedef struct {                                      /* a texture as a slot has it */
    const DkrImage *img;                              /* NULL: none, a clear texture */
    int ox, oy;                                       /* its first texel's column and row in the image */
    int cms, cmt, masks, maskt, shifts, shiftt;
    int s0, t0, w, h;                                 /* the window: origin in quarter texels, size in texels */
} Slot;
static Slot s_slot[8];

/* one axis of a slot's texture: the texels its wrap can reach */
static int tile_size(int window, int mask, int mode)
{
    int n = window;
    if (mask && (!(mode & GX_TX_CLAMP) || (1 << mask) < n))
        n = 1 << mask;
    return n < 1 ? 1 : n > 1024 ? 1024 : n;
}

/* the w by h pixels of a slot's image from its first texel: one outside the image is its
 * nearest edge's */
static uint32_t *copied(const Slot *s, int w, int h)
{
    const DkrImage *im = s->img;
    uint32_t *px = (uint32_t *)calloc((size_t)w * (size_t)h, 4);
    int x, y;
    if (!px || !im || im->w < 1 || im->h < 1)
        return px;
    for (y = 0; y < h; y++) {
        int sy = s->oy + y < im->h ? s->oy + y : im->h - 1;
        const uint32_t *row = im->rgba + (size_t)sy * (size_t)im->w;
        for (x = 0; x < w; x++)
            px[y * w + x] = row[s->ox + x < im->w ? s->ox + x : im->w - 1];
    }
    return px;
}

static unsigned tex_bucket(const Slot *s, int w, int h)
{
    uint64_t k = (uint64_t)(uintptr_t)s->img;
    k = mix64(k ^ (s->img ? (uint64_t)s->img->gen << 32 : 0));
    return bucket_of(mix64(k ^ (uint64_t)s->ox << 48 ^ (uint64_t)s->oy << 32 ^ (uint64_t)w << 16 ^ (uint64_t)h));
}

static int slot_texture(const Slot *s, int *pw, int *ph)
{
    int w = tile_size(s->w, s->masks, s->cms), h = tile_size(s->h, s->maskt, s->cmt), i;
    unsigned b = tex_bucket(s, w, h);
    const uint32_t *rgba = s->img ? s->img->rgba : NULL;
    uint32_t gen = s->img ? s->img->gen : 0;
    Tex *t;
    *pw = w;
    *ph = h;
    for (i = s_tex_bucket[b]; i; i = s_tex[i].next) {
        t = &s_tex[i];
        if (t->img == s->img && t->gen == gen && t->rgba == rgba && t->ox == s->ox && t->oy == s->oy && t->w == w &&
            t->h == h) {
            t->used = s_new->seq;
            return i;
        }
    }
    host_mutex_lock(s_lock);
    i = s_tex_nfree ? s_tex_free[--s_tex_nfree] : s_tex_made < TEXTURES ? s_tex_made++ : 0;
    host_mutex_unlock(s_lock);
    if (!i)
        return 0;                                     /* (more than any scene has) */
    t = &s_tex[i];
    t->img = s->img;
    t->rgba = rgba;
    t->gen = gen;
    t->ox = s->ox;
    t->oy = s->oy;
    t->w = w;
    t->h = h;
    t->used = s_new->seq;
    t->next = s_tex_bucket[b];
    s_tex_bucket[b] = i;
    t->handle = 0;
    t->px = copied(s, w, h);
    if (s_ticks && t->px)
        t->sum = hashed(2166136261u, t->px, (size_t)w * (size_t)h * 4);
    if (s_texdump && t->px) {
        static int n;
        char path[512];
        snprintf(path, sizeof path, "%s/tex%05d_n%d_%dx%d.png", s_texdump, n++, i, w, h);
        png_write(path, (const uint8_t *)t->px, w, h, w * 4, PNG_RGBA);
    }
    return i;
}

/* the end of a tick: what none has used for a while is taken out, a part of the table each time */
static void textures_trim(void)
{
    static int at;
    int n, i;
    for (n = 0; n < BUCKETS / 16; n++, at = (at + 1) & (BUCKETS - 1)) {
        int *link = &s_tex_bucket[at];
        while ((i = *link) != 0) {
            if (s_new->seq - s_tex[i].used <= TEXKEEP) {
                link = &s_tex[i].next;
                continue;
            }
            *link = s_tex[i].next;
            host_mutex_lock(s_lock);
            s_tex_gone[s_tex_ngone++] = i;
            host_mutex_unlock(s_lock);
        }
    }
}

/* the thread that draws, when it holds no tick: the renderer's share of those taken out */
static void textures_let_go(void)
{
    host_mutex_lock(s_lock);
    while (s_tex_ngone) {
        int i = s_tex_gone[--s_tex_ngone];
        if (s_tex[i].handle)
            rdr_texture_free(s_tex[i].handle);
        free(s_tex[i].px);
        s_tex[i].px = NULL;
        s_tex[i].handle = 0;
        s_tex_free[s_tex_nfree++] = i;
    }
    host_mutex_unlock(s_lock);
}

/* the thread that draws: the renderer's handle for a texture */
static int tex_handle(int i)
{
    Tex *t = &s_tex[i];
    if (!i)
        return 0;
    if (!t->handle && t->px) {
        t->handle = rdr_texture((const uint8_t *)t->px, t->w, t->h);
        free(t->px);
        t->px = NULL;
    }
    return t->handle;
}

/* ---- the console's state, while a list runs ------------------------------------------ */
#define GEOM_ZBUFFER    0x00000001
#define GEOM_SMOOTH     0x00000200
#define GEOM_CULL_FRONT 0x00001000
#define GEOM_FOG        0x00010000
#define SLOTS 32                                      /* room for vertices; the console had it for 25 */

/* set anew for each list */
static struct {
    Mtx mtx[4];
    int mtx_now;
    int billboard;
    uint32_t geom;
    float fog_mul, fog_ofs;
    int fog_shared;                                   /* 1: it goes by fog_table */
    FogTable fog_table;
    int tile;                                         /* the slot triangles are drawn with */
    uint32_t omh, oml;                                /* the other modes, as the lists' commands keep them */
    int slot[SLOTS];                                  /* which corner lies in each, NONE */
    int loaded;                                       /* vertices of the last load from slot 0 on */
    float vp[4];                                      /* the viewport: half its size, its middle; as given */
    int vp_wide;
    int left_out;                                     /* vertices and triangles are passed over (gxKarts) */
    int anchor;
    int key;                                          /* in the tick's keys */
    int cut;
} S;

/* left by one list to the next */
static uint32_t s_omh, s_oml, s_fill;                 /* the modes the pixel processor has */
static uint32_t s_cc0, s_cc1;
static float s_prim[4], s_env[4], s_fogc[4], s_blendc[4], s_prim_lod;
static float s_scissor[4] = { 0, 0, FRAME_W, FRAME_H };
static int s_scissor_wide;

static int s_state;                                   /* the state triangles are drawn under; NONE: a command
                                                         since has changed it */
/* the window beyond the 320 by 240, for the tick being made */
static float s_wide, s_tall;                          /* the picture's size over theirs */
static float s_ox, s_oy;                              /* where theirs begins in it */

static void rgba32f(uint32_t c, float out[4])
{
    out[0] = (float)(c >> 24) / 255.0f;
    out[1] = (float)((c >> 16) & 0xFF) / 255.0f;
    out[2] = (float)((c >> 8) & 0xFF) / 255.0f;
    out[3] = (float)(c & 0xFF) / 255.0f;
}

/* ---- places in the window ------------------------------------------------------------- */
/* how far what is drawn now is moved across: into the middle, or to the anchor's side */
static float moved_across(void)
{
    return S.anchor == GX_LEFT ? 0 : S.anchor == GX_RIGHT ? s_ox * 2 : s_ox;
}

/* From *x0 to *x1 of a picture 0 to `size' across, moved by ofs into a window `whole' wide. What
 * covers the picture (but for its last pixel, at most) covers the window: fades, backgrounds.
 * All else lies where it says, beside the 320 by 240 too: a place there is one the window shows,
 * also when it begins before the picture and ends after it: a view as tall as its window */
static void widened(float *x0, float *x1, float size, float ofs, float whole)
{
    if (*x0 == 0 && *x1 >= size - 1) {
        *x0 = 0;
        *x1 = whole;
        return;
    }
    *x0 += ofs;
    *x1 += ofs;
}

static void scissor_now(float out[4])
{
    if (s_scissor_wide) {
        out[0] = s_scissor[0] * s_wide;
        out[1] = s_scissor[1] * s_tall;
        out[2] = s_scissor[2] * s_wide;
        out[3] = s_scissor[3] * s_tall;
    } else {
        memcpy(out, s_scissor, sizeof s_scissor);
        widened(&out[0], &out[2], FRAME_W, s_ox, s_new->w);
        widened(&out[1], &out[3], FRAME_H, s_oy, s_new->h);
    }
}

static void viewport_now(float out[4])
{
    if (S.vp_wide) {
        out[0] = S.vp[0] * s_wide;
        out[1] = S.vp[1] * s_tall;
        out[2] = S.vp[2] * s_wide;
        out[3] = S.vp[3] * s_tall;
    } else {
        out[0] = S.vp[0];
        out[1] = S.vp[1];
        out[2] = S.vp[2] + moved_across();
        out[3] = S.vp[3] + s_oy;
    }
}

/* ---- keys -------------------------------------------------------------------------------- */
static void key_now(const void *owner, uint32_t part, uint32_t serial)
{
    uint64_t k = mix64(mix64((uint64_t)(uintptr_t)owner) ^ ((uint64_t)part << 32 | serial));
    unsigned b = bucket_of(k);
    Key *n;
    int i;
    for (i = s_new->keys[b]; i != NONE; i = s_new->key[i].next)
        if (s_new->key[i].key == k) {
            S.key = i;
            return;
        }
    ROOM(s_new->key, s_new->nkey, 1);
    S.key = s_new->nkey++;
    n = &s_new->key[S.key];
    n->key = k;
    n->next = s_new->keys[b];
    s_new->keys[b] = S.key;
    n->loads = n->runs = n->rects = (Chain){ NONE, NONE, 0 };
}

/* group i takes its place at a chain's end. The one that was the last: the caller links it */
static int chained(Chain *c, int i)
{
    int last = c->last;
    if (last == NONE)
        c->first = i;
    c->last = i;
    c->n++;
    return last;
}

static void placed(Place *p, const void *src, uint32_t shape)
{
    p->src = src;
    p->shape = shape;
    p->key = S.key;
    p->next = p->bucket = p->pair = NONE;
    p->cut = S.cut;
}

static unsigned src_bucket(uint64_t key, const void *src, uint32_t shape)
{
    return bucket_of(mix64(key ^ (uint64_t)(uintptr_t)src ^ (uint64_t)shape << 32));
}

/* Each group's partner in the tick before. The chains run in the order the groups were given,
 * so of a key that has as many in both, partners come one after the other. was: the number of
 * each of this tick's keys in the one before. */
#define PAIR_UP(array, chain, same)                                                               \
static void pair_##chain(Tick *n, const Tick *p, const int *was)                                  \
{                                                                                                 \
    int k, i, j;                                                                                  \
    for (k = 0; k < n->nkey; k++) {                                                               \
        const Chain *c = &n->key[k].chain, *o = was[k] == NONE ? NULL : &p->key[was[k]].chain;    \
        if (!o || !o->n)                                                                          \
            continue;                                                                             \
        if (c->n == o->n) {                                                                       \
            for (i = c->first, j = o->first; i != NONE && j != NONE;                              \
                 i = n->array[i].at.next, j = p->array[j].at.next)                                \
                if (!n->array[i].at.cut && n->array[i].same == p->array[j].same)                  \
                    n->array[i].at.pair = j;                                                      \
            continue;                                                                             \
        }                                                                                         \
        for (i = c->first; i != NONE; i = n->array[i].at.next)                                    \
            if (!n->array[i].at.cut)                                                              \
                n->array[i].at.pair = again_##chain(p, &n->array[i], n->key[k].key, was[k]);      \
    }                                                                                             \
}

static int again_loads(const Tick *p, const Load *l, uint64_t key, int was)
{
    int j = p->loads[src_bucket(key, l->at.src, l->at.shape)];
    while (j != NONE && (p->load[j].at.src != l->at.src || p->load[j].at.shape != l->at.shape ||
                         p->load[j].at.key != was || p->load[j].n != l->n))
        j = p->load[j].at.bucket;
    return j;
}

static int again_runs(const Tick *p, const Run *r, uint64_t key, int was)
{
    int j = p->runs[src_bucket(key, r->at.src, r->at.shape)];
    while (j != NONE && (p->run[j].at.src != r->at.src || p->run[j].at.shape != r->at.shape ||
                         p->run[j].at.key != was || p->run[j].n != r->n))
        j = p->run[j].at.bucket;
    return j;
}

/* rectangles come from no place in memory: align_rects tells them again */
static int again_rects(const Tick *p, const Rect *r, uint64_t key, int was)
{
    (void)p, (void)r, (void)key, (void)was;
    return NONE;
}

PAIR_UP(load, loads, n)
PAIR_UP(run, runs, n)
PAIR_UP(rect, rects, fill)

/* Of a key that has not as many rectangles as before (a name comes in at the window's edge, letter by
 * letter) those are paired that show the same, in their order, as many as can be: the longest
 * sequence that both ticks have. */
#define ALIGNED 200             /* of more than this none */
static void align_rects(Tick *n, const Tick *p, const int *was)
{
    static uint8_t both[ALIGNED + 1][ALIGNED + 1];      /* how many from i and from j on */
    int is[ALIGNED], js[ALIGNED], k, i, j;
    for (k = 0; k < n->nkey; k++) {
        const Chain *c = &n->key[k].rects, *o = was[k] == NONE ? NULL : &p->key[was[k]].rects;
        if (!o || !o->n || !c->n || c->n == o->n || c->n > ALIGNED || o->n > ALIGNED)
            continue;
        for (i = 0, j = c->first; j != NONE; j = n->rect[j].at.next)
            is[i++] = j;
        for (i = 0, j = o->first; j != NONE; j = p->rect[j].at.next)
            js[i++] = j;
        for (j = 0; j <= o->n; j++)
            both[c->n][j] = 0;
        for (i = c->n - 1; i >= 0; i--) {
            both[i][o->n] = 0;
            for (j = o->n - 1; j >= 0; j--)
                both[i][j] = n->rect[is[i]].at.shape == p->rect[js[j]].at.shape ? both[i + 1][j + 1] + 1
                           : both[i + 1][j] > both[i][j + 1] ? both[i + 1][j] : both[i][j + 1];
        }
        for (i = j = 0; i < c->n && j < o->n;) {
            Rect *r = &n->rect[is[i]];
            if (r->at.shape == p->rect[js[j]].at.shape) {
                if (!r->at.cut && r->fill == p->rect[js[j]].fill)
                    r->at.pair = js[j];
                i++, j++;
            } else if (both[i + 1][j] > both[i][j + 1])
                i++;
            else
                j++;
        }
    }
}

static void pair_up(Tick *n, const Tick *p)
{
    static int *was;
    static int was_room;
    int k, i;
    ROOM(was, 0, n->nkey);
    for (k = 0; k < n->nkey; k++) {
        i = p->keys[bucket_of(n->key[k].key)];
        while (i != NONE && p->key[i].key != n->key[k].key)
            i = p->key[i].next;
        was[k] = i;
    }
    pair_loads(n, p, was);
    pair_runs(n, p, was);
    pair_rects(n, p, was);
    align_rects(n, p, was);
}

/* ---- vertices ------------------------------------------------------------------------------ */
static void load_vertices(const Vertex *src, int n, int behind)
{
    const Mtx *m = &S.mtx[S.mtx_now];
    int first = behind ? S.loaded : 0, i, me = s_new->nload, last;
    Corner base = { 0 };
    uint32_t shape = 2166136261u;
    unsigned b;
    Load *l;
    if (!behind)
        S.loaded = n;
    if (first + n > SLOTS)
        n = SLOTS - first;
    if (n <= 0)
        return;
    if (S.billboard && S.slot[0] != NONE)
        base = s_new->corner[S.slot[0]];
    ROOM(s_new->corner, s_new->ncorner, n);
    ROOM(s_new->load, me, 1);
    s_new->nload++;
    l = &s_new->load[me];
    l->v0 = s_new->ncorner;
    l->n = n;
    for (i = 0; i < n; i++) {
        const Vertex *p = &src[i];
        Corner *c = &s_new->corner[s_new->ncorner];
        float x = p->x, y = p->y, z = p->z;
        c->x = base.x + x * m->m[0][0] + y * m->m[1][0] + z * m->m[2][0] + m->m[3][0];
        c->y = base.y + x * m->m[0][1] + y * m->m[1][1] + z * m->m[2][1] + m->m[3][1];
        c->z = base.z + x * m->m[0][2] + y * m->m[1][2] + z * m->m[2][2] + m->m[3][2];
        c->w = base.w + x * m->m[0][3] + y * m->m[1][3] + z * m->m[2][3] + m->m[3][3];
        c->r = p->r / 255.0f;
        c->g = p->g / 255.0f;
        c->b = p->b / 255.0f;
        c->a = p->a / 255.0f;
        shape = (shape ^ ((uint32_t)(uint16_t)p->x << 16 | (uint16_t)p->y)) * 16777619u;
        shape = (shape ^ (uint16_t)p->z) * 16777619u;
        S.slot[first + i] = s_new->ncorner++;
    }
    viewport_now(l->vp);
    l->fog = (S.geom & GEOM_FOG) != 0;
    l->fog_mul = S.fog_mul;
    l->fog_ofs = S.fog_ofs;
    l->lens = S.billboard || m->m[0][3] != 0 || m->m[1][3] != 0 || m->m[2][3] != 0;
    placed(&l->at, src, shape);
    last = chained(&s_new->key[S.key].loads, me);
    if (last != NONE)
        s_new->load[last].at.next = me;
    b = src_bucket(s_new->key[S.key].key, src, shape);
    l->at.bucket = s_new->loads[b];
    s_new->loads[b] = me;
    if (s_log)
        fprintf(stderr, "vertices %d at slot %d, matrix %d%s%s: %.2f %.2f %.2f %.2f ...\n", n, first, S.mtx_now,
                S.billboard ? ", billboard" : "", l->fog ? ", fog" : "", s_new->corner[l->v0].x,
                s_new->corner[l->v0].y, s_new->corner[l->v0].z, s_new->corner[l->v0].w);
}

/* ---- the state a primitive draws under ------------------------------------------------- */
#define Z RDR_CC_ZERO
static const uint8_t CC_A[16] = { RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                  RDR_CC_ENV, RDR_CC_ONE, RDR_CC_NOISE, Z, Z, Z, Z, Z, Z, Z, Z };
static const uint8_t CC_B[16] = { RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                  RDR_CC_ENV, RDR_CC_KEYCENTER, RDR_CC_K4, Z, Z, Z, Z, Z, Z, Z, Z };
static const uint8_t CC_C[32] = { RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                  RDR_CC_ENV, RDR_CC_KEYSCALE, RDR_CC_COMBINED_A, RDR_CC_TEXEL0_A,
                                  RDR_CC_TEXEL1_A, RDR_CC_PRIM_A, RDR_CC_SHADE_A, RDR_CC_ENV_A,
                                  RDR_CC_LOD_FRAC, RDR_CC_PRIM_LOD_FRAC, RDR_CC_K5,
                                  Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z, Z };
static const uint8_t CC_D[8] = { RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                 RDR_CC_ENV, RDR_CC_ONE, Z };
static const uint8_t AC_ABD[8] = { RDR_CC_COMBINED, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                   RDR_CC_ENV, RDR_CC_ONE, Z };
static const uint8_t AC_C[8] = { RDR_CC_LOD_FRAC, RDR_CC_TEXEL0, RDR_CC_TEXEL1, RDR_CC_PRIM, RDR_CC_SHADE,
                                 RDR_CC_ENV, RDR_CC_PRIM_LOD_FRAC, Z };
#undef Z

/* each half of the mux, to a cycle's inputs */
static void combine_first(uint8_t rgb[4], uint8_t a[4])
{
    rgb[0] = CC_A[(s_cc0 >> 20) & 15];
    rgb[1] = CC_B[(s_cc1 >> 28) & 15];
    rgb[2] = CC_C[(s_cc0 >> 15) & 31];
    rgb[3] = CC_D[(s_cc1 >> 15) & 7];
    a[0] = AC_ABD[(s_cc0 >> 12) & 7];
    a[1] = AC_ABD[(s_cc1 >> 12) & 7];
    a[2] = AC_C[(s_cc0 >> 9) & 7];
    a[3] = AC_ABD[(s_cc1 >> 9) & 7];
}

static void combine_second(uint8_t rgb[4], uint8_t a[4])
{
    rgb[0] = CC_A[(s_cc0 >> 5) & 15];
    rgb[1] = CC_B[(s_cc1 >> 24) & 15];
    rgb[2] = CC_C[s_cc0 & 31];
    rgb[3] = CC_D[(s_cc1 >> 6) & 7];
    a[0] = AC_ABD[(s_cc1 >> 21) & 7];
    a[1] = AC_ABD[(s_cc1 >> 3) & 7];
    a[2] = AC_C[(s_cc1 >> 18) & 7];
    a[3] = AC_ABD[s_cc1 & 7];
}

/* the second cycle sees the two texels the other way round */
static uint8_t other_texel(uint8_t c)
{
    return c == RDR_CC_TEXEL0 ? RDR_CC_TEXEL1 : c == RDR_CC_TEXEL1 ? RDR_CC_TEXEL0
         : c == RDR_CC_TEXEL0_A ? RDR_CC_TEXEL1_A : c == RDR_CC_TEXEL1_A ? RDR_CC_TEXEL0_A : c;
}

static int uses_texel(const RdrState *st, int which)
{
    int t = which ? RDR_CC_TEXEL1 : RDR_CC_TEXEL0, ta = which ? RDR_CC_TEXEL1_A : RDR_CC_TEXEL0_A;
    int c, k;
    for (c = 0; c < st->cycle; c++)
        for (k = 0; k < 4; k++)
            if (st->cc.rgb[c][k] == t || st->cc.rgb[c][k] == ta || st->cc.a[c][k] == t)
                return 1;
    return 0;
}

/* a slot's 4-bit shift as a scale: down by up to 10 bits, else up */
static float shift_scale(int shift)
{
    return shift <= 10 ? 1.0f / (float)(1 << shift) : (float)(1 << (16 - shift));
}

static void fill_tile(RdrTile *rt, int t)
{
    const Slot *s = &s_slot[t & 7];
    rt->tex = slot_texture(s, &rt->w, &rt->h);
    rt->s0 = (float)s->s0 / 4.0f;
    rt->t0 = (float)s->t0 / 4.0f;
    rt->sscale = shift_scale(s->shifts);
    rt->tscale = shift_scale(s->shiftt);
    rt->clamp_s = (s->cms & GX_TX_CLAMP) != 0 || s->masks == 0;
    rt->clamp_t = (s->cmt & GX_TX_CLAMP) != 0 || s->maskt == 0;
    rt->mirror_s = (s->cms & GX_TX_MIRROR) != 0;
    rt->mirror_t = (s->cmt & GX_TX_MIRROR) != 0;
    rt->mask_s = (int16_t)(s->masks ? 1 << s->masks : 0);
    rt->mask_t = (int16_t)(s->maskt ? 1 << s->maskt : 0);
    rt->clamp_w = (int16_t)s->w;
    rt->clamp_h = (int16_t)s->h;
}

enum { CYCLE_ONE, CYCLE_TWO, CYCLE_COPY, CYCLE_FILL };
#define CYCLE_AT 20                                   /* its two bits in the other modes' high word */
#define FILTER_AT 12                                  /* and the texture filter's */
static int cycle_type(void)
{
    return (int)(s_omh >> CYCLE_AT) & 3;
}

/* the blender's equation, P * A + M * B, and what becomes of the pixel's coverage */
static void blender(RdrState *st)
{
    uint32_t bl = s_oml >> 16;
    int p = (bl >> 14) & 3, a = (bl >> 10) & 3, m = (bl >> 6) & 3, b = (bl >> 2) & 3;
    int cvg_x_alpha = (s_oml & 0x1000) != 0;
    st->aa = (s_oml & 0x8) != 0;
    st->force_bl = (s_oml & 0x4000) != 0;
    if (st->cycle == 2) {
        st->fog_blend = p == 3 && a == 2;             /* the first cycle: the fog, by the shade's alpha */
        p = (bl >> 12) & 3;                           /* the second mixes with the picture */
        a = (bl >> 8) & 3;
        m = (bl >> 4) & 3;
        b = bl & 3;
    }
    if (p == 0 && m == 1 && a != 3 && b == 0 && st->force_bl) {
        st->blend_mode = RDR_BLEND_ALPHA;             /* IN * A + MEM * (1 - A) */
        st->blend_alpha = a;                          /* A: 0 the pixel's, 1 the fog's, 2 the shade's */
    } else if (p == 0 && m == 1 && a != 3 && b == 2 && st->force_bl) {
        st->blend_mode = RDR_BLEND_ADD;
        st->blend_alpha = a;
    } else if (p == 1 && m == 1) {
        st->blend_mode = RDR_BLEND_MEM;
    } else {                                          /* (without FORCE_BL the picture shows only where */
        st->blend_mode = RDR_BLEND_OPAQUE;            /* an edge covers part of a pixel) */
    }
    st->alpha_compare = (s_oml & 3) == 1 ? 1 : (s_oml & 3) == 3 ? 2 : 0;
    /* The texture edge modes multiply the coverage by the pixel's alpha. An opaque one with
     * antialiasing mixes a texel in by its alpha, and does not draw one of none; without, it is
     * cut at half. A translucent one mixes by the alpha as it is, and does not draw one of none. */
    if (cvg_x_alpha && !st->alpha_compare) {
        if (st->blend_mode != RDR_BLEND_OPAQUE) {
            st->alpha_compare = 4;
        } else if (st->aa) {
            st->blend_mode = RDR_BLEND_ALPHA;
            st->alpha_compare = 4;
            st->cvg_x_alpha = 1;
        } else {
            st->alpha_compare = 3;
        }
    }
}

/* the state now, for what is drawn with slot `tile' and the next: its number among the tick's.
 * depth 0: a rectangle, which has none; textured 0: whatever the combiner says, no texture */
static int state(int tile, int depth, int textured)
{
    RdrState *st;
    int k, filter = (int)(s_omh >> FILTER_AT) & 3;
    ROOM(s_new->state, s_new->nstate, 1);
    st = &s_new->state[s_new->nstate];
    memset(st, 0, sizeof *st);
    st->cycle = cycle_type() == CYCLE_TWO ? 2 : 1;
    if (cycle_type() == CYCLE_COPY) {                 /* the texture as it is */
        for (k = 0; k < 3; k++)
            st->cc.rgb[0][k] = st->cc.a[0][k] = RDR_CC_ZERO;
        st->cc.rgb[0][3] = st->cc.a[0][3] = RDR_CC_TEXEL0;
        filter = 0;
    } else if (st->cycle == 2) {
        combine_first(st->cc.rgb[0], st->cc.a[0]);
        combine_second(st->cc.rgb[1], st->cc.a[1]);
        for (k = 0; k < 4; k++) {
            st->cc.rgb[1][k] = other_texel(st->cc.rgb[1][k]);
            st->cc.a[1][k] = other_texel(st->cc.a[1][k]);
        }
    } else {
        combine_second(st->cc.rgb[0], st->cc.a[0]);   /* one cycle runs the mux's second half */
    }
    memcpy(st->prim, s_prim, sizeof st->prim);
    memcpy(st->env, s_env, sizeof st->env);
    memcpy(st->fog, s_fogc, sizeof st->fog);
    memcpy(st->blend, s_blendc, sizeof st->blend);
    if (depth && S.fog_shared && (S.geom & GEOM_FOG)) {
        st->fog_shared = 1;
        st->fog_from = S.fog_table.from;
        st->fog_step = S.fog_table.step;
        memcpy(st->fog_share, S.fog_table.share, sizeof st->fog_share);
    }
    st->prim_lod_frac = s_prim_lod;
    if (textured && uses_texel(st, 0))
        fill_tile(&st->tile[0], tile);
    if (textured && uses_texel(st, 1))
        fill_tile(&st->tile[1], tile + 1);
    /* The averaging filter is the three-point one but in the very middle of four
     * texels, which only rectangles aim at: they get the mean of the four, which
     * there is what the bilinear one gives. */
    st->filter = !(filter & 2) ? RDR_POINT : (filter & 1) && !depth ? RDR_BILINEAR : RDR_THREE_POINT;
    if (cycle_type() != CYCLE_COPY)
        blender(st);
    if (depth && (S.geom & GEOM_ZBUFFER)) {
        st->z_test = (s_oml & 0x10) != 0;
        st->z_write = (s_oml & 0x20) != 0;
        st->z_decal = ((s_oml >> 10) & 3) == 3;
    }
    if (s_log)
        fprintf(stderr, "state geom %08X omh %08X oml %08X cc %06X %08X tex %d %dx%d, %d %dx%d filter %d blend %d ac %d z %d%d%d fog %d prim %.2f %.2f %.2f %.2f\n",
                S.geom, s_omh, s_oml, s_cc0, s_cc1, st->tile[0].tex, st->tile[0].w, st->tile[0].h, st->tile[1].tex,
                st->tile[1].w, st->tile[1].h, st->filter, st->blend_mode, st->alpha_compare, st->z_test, st->z_write,
                st->z_decal, st->fog_blend, s_prim[0], s_prim[1], s_prim[2], s_prim[3]);
    /* the one before again? */
    if (s_new->nstate && !memcmp(st, st - 1, sizeof *st))
        return s_new->nstate - 1;
    return s_new->nstate++;
}

/* ---- what is drawn ---------------------------------------------------------------------- */
static void todo(int what, int i)
{
    ROOM(s_new->todo, s_new->ntodo, 1);
    s_new->todo[s_new->ntodo++] = (Do){ what, i };
}

static void triangles(const Triangle *src, int n, int textured, int turning)
{
    static int was_textured;
    int i, k, me = s_new->nrun, last;
    unsigned b;
    Run *r;
    if (s_state == NONE || was_textured != textured)
        s_state = state(S.tile, 1, textured);
    was_textured = textured;
    ROOM(s_new->tri, s_new->ntri, n);
    ROOM(s_new->run, me, 1);
    s_new->nrun++;
    r = &s_new->run[me];
    r->t0 = s_new->ntri;
    r->st = s_state;
    scissor_now(r->scissor);
    for (i = 0; i < n; i++) {
        const Triangle *t = &src[i];
        Tri *o = &s_new->tri[s_new->ntri];
        const int16_t st[3][2] = { { t->u0, t->v0 }, { t->u1, t->v1 }, { t->u2, t->v2 } };
        for (k = 0; k < 3; k++) {
            int slot = t->vi.v[k + 1];
            o->slot[k] = (uint8_t)slot;
            o->v[k] = slot < SLOTS ? S.slot[slot] : NONE;
            o->st[k][0] = textured ? st[k][0] / 32.0f : 0;
            o->st[k][1] = textured ? st[k][1] / 32.0f : 0;
        }
        o->seen = (t->vi.s.flags & 0x40) ? SEEN_BOTH : (S.geom & GEOM_CULL_FRONT) ? SEEN_BACK : SEEN_FRONT;
        o->flat = !(S.geom & GEOM_SMOOTH);
        o->turning = (uint8_t)turning;
        if (o->v[0] != NONE && o->v[1] != NONE && o->v[2] != NONE)
            s_new->ntri++;
    }
    r->n = s_new->ntri - r->t0;
    placed(&r->at, src, (uint32_t)n);
    last = chained(&s_new->key[S.key].runs, me);
    if (last != NONE)
        s_new->run[last].at.next = me;
    b = src_bucket(s_new->key[S.key].key, r->at.src, r->at.shape);
    r->at.bucket = s_new->runs[b];
    s_new->runs[b] = me;
    todo(DO_RUN, me);
    if (s_log)
        fprintf(stderr, "triangles %d, from %d, state %d\n", r->n, r->t0, r->st);
}

/* a rectangle with nothing said of it but its scissor and its place in the chains */
static Rect *rect_new(int what)
{
    int me = s_new->nrect, last;
    Rect *r;
    ROOM(s_new->rect, me, 1);
    s_new->nrect++;
    r = &s_new->rect[me];
    memset(r, 0, sizeof *r);
    scissor_now(r->scissor);
    placed(&r->at, NULL, 0);
    if (what == DO_RECT) {
        last = chained(&s_new->key[S.key].rects, me);
        if (last != NONE)
            s_new->rect[last].at.next = me;
    }
    todo(what, me);
    return r;
}

/* a corner's coordinate from its 16 bits, in signed quarter pixels */
static float corner(uint32_t v)
{
    return (float)(int16_t)v / 4.0f;
}

/* Of a textured rectangle, one axis, x0 to x1 with the coordinate c at x0 and d more each pixel.
 * One that covers the picture covers the window: a texture that repeats goes on repeating, one
 * that was stretched is stretched further; a picture of its own size stays that, in the middle */
static void across(float *x0, float *x1, float *c, float *d, float size, float ofs, float shift, float whole,
                   int repeats)
{
    if (*x0 <= 0 && *x1 >= size && ofs > 0 && (repeats || fabsf(*d) <= 0.5f)) {
        if (repeats)
            *c -= *d * (*x0 + ofs);
        else
            *d *= (*x1 - *x0) / whole;
        *x0 = 0;
        *x1 = whole;
        return;
    }
    *x0 += shift;
    *x1 += shift;
}

/* textured: corners in 10.2 (the lower right not in it), the first texel in 10.5 and
 * the steps a pixel in 5.10 */
static void rect_tex(int tile, uint32_t ul, uint32_t lr, uint32_t st0, uint32_t steps)
{
    int st = state(tile, 0, 1);
    Rect *r = rect_new(DO_RECT);
    const RdrTile *rt = &s_new->state[st].tile[0];
    float look[4];                                    /* what it shows and how large, wherever it is */
    r->st = st;
    r->s = (float)(int16_t)(st0 >> 16) / 32.0f;
    r->t = (float)(int16_t)st0 / 32.0f;
    r->dsdx = (float)(int16_t)(steps >> 16) / 1024.0f;
    r->dtdy = (float)(int16_t)steps / 1024.0f;
    r->box[0] = corner(ul);
    r->box[1] = corner(ul >> 16);
    r->box[2] = corner(lr);
    r->box[3] = corner(lr >> 16);
    if (cycle_type() == CYCLE_COPY)                   /* four texels at a time */
        r->dsdx /= 4;
    if (s_log)
        fprintf(stderr, "texrect %.2f,%.2f-%.2f,%.2f st %.2f,%.2f step %.3f,%.3f state %d\n", r->box[0], r->box[1],
                r->box[2], r->box[3], r->s, r->t, r->dsdx, r->dtdy, st);
    look[0] = r->s, look[1] = r->t;
    look[2] = r->box[2] - r->box[0], look[3] = r->box[3] - r->box[1];
    r->at.shape = hashed(hashed(2166136261u, &rt->tex, sizeof rt->tex), look, sizeof look);
    across(&r->box[0], &r->box[2], &r->s, &r->dsdx, FRAME_W, s_ox, moved_across(), s_new->w, rt->mask_s && !rt->clamp_s);
    across(&r->box[1], &r->box[3], &r->t, &r->dtdy, FRAME_H, s_oy, s_oy, s_new->h, rt->mask_t && !rt->clamp_t);
}

/* a filled one's corners */
static void fill_box(Rect *r, float x0, float y0, float x1, float y1)
{
    r->box[0] = x0;
    r->box[1] = y0;
    r->box[2] = x1;
    r->box[3] = y1;
    widened(&r->box[0], &r->box[2], FRAME_W, moved_across(), s_new->w);
    widened(&r->box[1], &r->box[3], FRAME_H, s_oy, s_new->h);
}

/* a rectangle in one colour */
static void rect_colour(Rect *r, unsigned c5551)
{
    RdrState *st;
    ROOM(s_new->state, s_new->nstate, 1);
    st = &s_new->state[s_new->nstate];
    memset(st, 0, sizeof *st);
    st->cycle = 1;
    r->st = s_new->nstate++;
    r->fill = 1;
    r->rgba[0] = (float)((c5551 >> 11) & 31) / 31.0f;
    r->rgba[1] = (float)((c5551 >> 6) & 31) / 31.0f;
    r->rgba[2] = (float)((c5551 >> 1) & 31) / 31.0f;
    r->rgba[3] = 1.0f;
}

static void rect_fill(uint32_t ul, uint32_t lr)
{
    float x0 = corner(ul), y0 = corner(ul >> 16), x1 = corner(lr), y1 = corner(lr >> 16);
    Rect *r;
    if (cycle_type() == CYCLE_FILL) {                 /* the fill colour, x1 and y1 in it */
        r = rect_new(DO_RECT);
        fill_box(r, x0, y0, x1 + 1, y1 + 1);
        rect_colour(r, s_fill >> 16);
    } else {                                          /* the combiner's colour, without a texture */
        int st = state(0, 0, 0);
        r = rect_new(DO_RECT);
        r->st = st;
        r->fill = 2;
        fill_box(r, x0, y0, x1, y1);
    }
    if (s_log)
        fprintf(stderr, "fillrect %.2f,%.2f-%.2f,%.2f state %d\n", x0, y0, x1, y1, r->st);
}

/* a part of the picture cleared: its depth, or to a colour. It is stretched with the views */
static void clear(const Gfx *c, int colour)
{
    Rect *r = rect_new(colour ? DO_RECT : DO_CLEAR);
    r->box[0] = (float)(int16_t)c->a * s_wide;
    r->box[1] = (float)(int16_t)(c->a >> 16) * s_tall;
    r->box[2] = (float)(int16_t)c->b * s_wide;
    r->box[3] = (float)(int16_t)(c->b >> 16) * s_tall;
    if (colour)
        rect_colour(r, (unsigned)c->x << 8 | c->y);
}

/* ---- the list ---------------------------------------------------------------------- */
/* a field of the other modes as the lists' commands keep them; the pixel processor is then
 * given both words */
static void other_mode(uint32_t *mode, const Gfx *c)
{
    uint32_t mask = (c->y >= 32 ? 0xFFFFFFFFu : (1u << c->y) - 1) << (c->x & 31);
    *mode = (*mode & ~mask) | c->a;                   /* (a bit outside its field lands too) */
    s_omh = S.omh;
    s_oml = S.oml;
}

static void bind_wrap(const Gfx *c)
{
    Slot *s = &s_slot[c->x & 7];
    s->cms = c->y;
    s->cmt = c->z;
    s->masks = (int)(c->a & 15);
    s->maskt = (int)((c->a >> 8) & 15);
    s->shifts = (int)((c->a >> 16) & 15);
    s->shiftt = (int)((c->a >> 24) & 15);
}

static void bind_window(const Gfx *c)
{
    Slot *s = &s_slot[c->x & 7];
    s->s0 = (int16_t)c->a;
    s->t0 = (int16_t)(c->a >> 16);
    s->w = (int)(c->b & 0xFFFF);
    s->h = (int)(c->b >> 16);
}

/* a command no list should hold: named once, by its number, and passed over */
static void unknown(int op)
{
    static uint8_t told[256];
    if (!told[op & 0xFF]) {
        told[op & 0xFF] = 1;
        fprintf(stderr, "drawer: unknown command %d\n", op);
    }
}

#define DEEP 18                                       /* lists called from one another */
#define TO_ITS_END (-1)

static void run(const Gfx *g)
{
    struct { const Gfx *g; int left; } stack[DEEP];
    int sp = 0, left = TO_ITS_END;                    /* commands still to be run of this one */
    while (g) {
        const Gfx *c;
        if (left == 0) {
            if (sp == 0)
                return;
            sp--;
            g = stack[sp].g;
            left = stack[sp].left;
            continue;
        }
        c = g++;
        if (left > 0)
            left--;
        switch (c->op) {
        /* what is drawn */
        case GX_VTX:
            if (S.left_out)
                continue;
            load_vertices((const Vertex *)c->p, c->x, c->y);
            continue;
        case GX_TRIS:
            if (S.left_out)
                continue;
            triangles((const Triangle *)c->p, c->x, c->y != 0, c->z != 0);
            continue;
        case GX_TEXRECT:                              /* its coordinates follow */
            rect_tex(c->x, c->a, c->b, g[0].a, g[1].a);
            g += 2;
            if (left > 0)
                left = left > 2 ? left - 2 : 0;
            s_state = NONE;                           /* (a state is compared to the one before alone) */
            continue;
        case GX_FILLRECT:
            rect_fill(c->a, c->b);
            s_state = NONE;
            continue;
        case GX_CLEAR_DEPTH:
            clear(c, 0);
            continue;
        case GX_CLEAR_COLOUR:
            clear(c, 1);
            s_state = NONE;
            continue;

        /* where the list goes on */
        case GX_JUMP:
            g = (const Gfx *)c->p;
            left = TO_ITS_END;
            continue;
        case GX_CALL:
        case GX_CALLN:
            if (c->op == GX_CALLN && !c->a)
                continue;
            if (sp == DEEP) {
                fprintf(stderr, "drawer: lists called more than %d deep\n", DEEP);
                continue;
            }
            stack[sp].g = g;
            stack[sp++].left = left;
            g = (const Gfx *)c->p;
            left = c->op == GX_CALLN ? (int)c->a : TO_ITS_END;
            continue;
        case GX_END:
            if (sp == 0)
                return;
            sp--;
            g = stack[sp].g;
            left = stack[sp].left;
            continue;

        /* the vertices' transform and whose they are: no part of the state triangles are drawn under */
        case GX_MTX:
            S.mtx_now = c->x & 3;
            S.mtx[S.mtx_now] = *(const Mtx *)c->p;
            if (s_log) {
                const Mtx *m = &S.mtx[S.mtx_now];
                fprintf(stderr, "matrix %d  %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f\n",
                        S.mtx_now, m->m[0][0], m->m[0][1], m->m[0][2], m->m[0][3], m->m[1][0], m->m[1][1], m->m[1][2],
                        m->m[1][3], m->m[2][0], m->m[2][1], m->m[2][2], m->m[2][3], m->m[3][0], m->m[3][1], m->m[3][2],
                        m->m[3][3]);
            }
            continue;
        case GX_USEMTX: S.mtx_now = c->x & 3; continue;
        case GX_BILLBOARD: S.billboard = c->x != 0; continue;
        case GX_FOGFACTOR:
            S.fog_mul = (float)(int16_t)(c->a >> 16);
            S.fog_ofs = (float)(int16_t)c->a;
            continue;
        case GX_VIEWPORT: {
            const Vp_t *v = &((const Vp *)c->p)->vp;
            S.vp[0] = (float)v->vscale[0] / 4.0f;
            S.vp[1] = (float)v->vscale[1] / 4.0f;
            S.vp[2] = (float)v->vtrans[0] / 4.0f;
            S.vp[3] = (float)v->vtrans[1] / 4.0f;
            S.vp_wide = c->x != 0;
            if (s_log)
                fprintf(stderr, "viewport %g by %g at %g, %g%s\n", S.vp[0] * 2, S.vp[1] * 2, S.vp[2], S.vp[3],
                        S.vp_wide ? ", wide" : "");
            continue;
        }
        case GX_KEY: key_now(c->p, c->a, c->b); continue;
        case GX_CUT: S.cut = c->x != 0; continue;
        case GX_ANCHOR: S.anchor = c->x; continue;
        case GX_KARTS:
            S.left_out = c->x == (dkr_karts_original() ? GX_KARTS_RESTORED : GX_KARTS_ORIGINAL);
            continue;
        case GX_SCISSOR:                              /* (each run and rectangle keeps it) */
            s_scissor[0] = corner(c->a);
            s_scissor[1] = corner(c->a >> 16);
            s_scissor[2] = corner(c->b);
            s_scissor[3] = corner(c->b >> 16);
            s_scissor_wide = c->y != 0;
            continue;

        /* that state */
        case GX_GEOM_SET: S.geom |= c->a; break;
        case GX_GEOM_CLEAR: S.geom &= ~c->a; break;
        case GX_OTHERMODE_H: other_mode(&S.omh, c); break;
        case GX_OTHERMODE_L: other_mode(&S.oml, c); break;
        case GX_SETOTHERMODE:                         /* to the pixel processor directly */
            s_omh = c->a;
            s_oml = c->b;
            break;
        case GX_TEXTURE: S.tile = c->y & 7; break;
        case GX_BIND: {
            Slot *s = &s_slot[c->x & 7];
            s->img = (const DkrImage *)c->p;
            s->ox = (int)(c->a & 0xFFFF);
            s->oy = (int)(c->a >> 16);
            break;
        }
        case GX_BIND_WRAP: bind_wrap(c); break;
        case GX_WINDOW: bind_window(c); break;
        case GX_FILLCOLOR: s_fill = c->a; break;
        case GX_FOGTABLE:
            S.fog_shared = c->p != NULL;
            if (c->p != NULL)
                S.fog_table = *(const FogTable *)c->p;
            break;
        case GX_FOGCOLOR: rgba32f(c->a, s_fogc); break;
        case GX_BLENDCOLOR: rgba32f(c->a, s_blendc); break;
        case GX_PRIMCOLOR:
            rgba32f(c->a, s_prim);
            s_prim_lod = (float)c->y / 255.0f;
            break;
        case GX_ENVCOLOR: rgba32f(c->a, s_env); break;
        case GX_COMBINE:
            s_cc0 = c->a & 0xFFFFFF;
            s_cc1 = c->b;
            break;

        /* nothing to do: a sync; a rectangle's depth, which none is tested by */
        case GX_NOP:
        case GX_PRIMDEPTH:
            continue;
        default:
            unknown(c->op);
            continue;
        }
        s_state = NONE;
    }
}

/* ---- ticks ------------------------------------------------------------------------------ */
void dkr_draw_init(void)
{
    int i;
    s_lock = host_mutex_new();
    s_log = getenv("DKR_DRAWLOG") != NULL;
    s_texdump = getenv("DKR_TEXDUMP");
    if (getenv("DKR_TICKHASH"))
        s_ticks = fopen(getenv("DKR_TICKHASH"), "w");
    if (getenv("DKR_ONLYTRIS"))
        s_only = atoi(getenv("DKR_ONLYTRIS"));
    if (getenv("DKR_SKIPTRIS"))
        s_skip = atoi(getenv("DKR_SKIPTRIS"));
    for (i = 0; i < 8; i++)
        s_slot[i].w = s_slot[i].h = 1;
}

/* under the lock: the tick of a number; NULL when it is not there (any more) */
static Tick *tick_of(uint32_t seq)
{
    int i;
    for (i = 0; i < TICKS && seq; i++)
        if (s_tick[i].seq == seq)
            return &s_tick[i];
    return NULL;
}

/* a place for the next tick: none of the last KEPT, nor one a picture is being drawn from */
static Tick *tick_new(void)
{
    Tick *t = NULL;
    int i;
    host_mutex_lock(s_lock);
    for (i = 0; !t; i++)                              /* (TICKS leaves one) */
        if (!s_tick[i].busy && (!s_tick[i].seq || s_tick[i].seq + KEPT <= s_seq))
            t = &s_tick[i];
    t->seq = s_seq + 1;                               /* (no thread asks for it before it is the newest) */
    host_mutex_unlock(s_lock);
    return t;
}

/* DKR_TICKHASH's line */
static void tick_hash(const Tick *t)
{
    uint32_t place = 2166136261u, colour = place, tris = place, rects = place, states = place;
    int i;
    for (i = 0; i < t->ncorner; i++) {
        place = hashed(place, &t->corner[i].x, 4 * sizeof(float));
        colour = hashed(colour, &t->corner[i].r, 4 * sizeof(float));
    }
    for (i = 0; i < t->nload; i++) {
        const Load *l = &t->load[i];
        const float f[6] = { l->vp[0], l->vp[1], l->vp[2], l->vp[3], l->fog_mul, l->fog_ofs };
        place = hashed(place, f, sizeof f);
    }
    for (i = 0; i < t->ntri; i++) {
        const Tri *r = &t->tri[i];
        const int v[6] = { r->v[0], r->v[1], r->v[2], r->seen, r->flat, r->turning };
        tris = hashed(hashed(tris, v, sizeof v), r->st, sizeof r->st);
    }
    for (i = 0; i < t->nrun; i++) {
        const Run *r = &t->run[i];
        const int v[3] = { r->t0, r->n, r->st };
        tris = hashed(hashed(tris, v, sizeof v), r->scissor, sizeof r->scissor);
    }
    for (i = 0; i < t->nrect; i++) {
        const Rect *r = &t->rect[i];
        const float f[4] = { r->s, r->t, r->dsdx, r->dtdy };
        const int v[2] = { r->st, r->fill };
        rects = hashed(hashed(hashed(rects, r->scissor, sizeof r->scissor), r->box, sizeof r->box), f, sizeof f);
        rects = hashed(hashed(rects, v, sizeof v), r->rgba, sizeof r->rgba);
    }
    for (i = 0; i < t->nstate; i++) {
        RdrState st = t->state[i];                    /* (cleared before it was filled in) */
        st.tile[0].tex = (int)s_tex[st.tile[0].tex].sum;    /* (their numbers go by addresses) */
        st.tile[1].tex = (int)s_tex[st.tile[1].tex].sum;
        states = hashed(states, &st, sizeof st);
    }
    fprintf(s_ticks, "%u %08x %08x %08x %08x %08x\n", (unsigned)t->at, place, colour, tris, rects, states);
}

void dkr_draw_capture(const Gfx *list, uint32_t at, float wide, float tall)
{
    const Tick *before;
    double now;
    int i;
    Tick *t = s_new = tick_new();
    t->ncorner = t->nload = t->ntri = t->nrun = t->nrect = t->ntodo = t->nstate = t->nkey = 0;
    for (i = 0; i < BUCKETS; i++)
        t->keys[i] = t->loads[i] = t->runs[i] = NONE;
    t->at = at;
    t->ready = 0;
    t->w = FRAME_W * wide;
    t->h = FRAME_H * tall;
    s_wide = wide;
    s_tall = tall;
    s_ox = (t->w - FRAME_W) / 2;
    s_oy = (t->h - FRAME_H) / 2;

    memset(&S, 0, sizeof S);
    S.omh = 0x080CFF;                                 /* as the console's program starts with */
    S.vp[0] = S.vp[2] = FRAME_W / 2;
    S.vp[1] = S.vp[3] = FRAME_H / 2;
    for (i = 0; i < SLOTS; i++)
        S.slot[i] = NONE;
    S.anchor = GX_CENTRE;
    s_state = NONE;
    key_now(NULL, 0, 0);
    if (s_log)
        fprintf(stderr, "tick %u at retrace %u\n", (unsigned)t->seq, (unsigned)at);
    run(list);
    if (s_ticks)
        tick_hash(t);
    textures_trim();
    if (dkr_config.headless)                          /* (this thread draws too, and may not for long) */
        textures_let_go();

    host_mutex_lock(s_lock);
    before = tick_of(s_seq);                          /* (one of the last KEPT: it stays) */
    host_mutex_unlock(s_lock);
    if (before)
        pair_up(t, before);
    now = dkr_retraces();

    host_mutex_lock(s_lock);
    s_seq = t->seq;
    s_late -= 1.0 / 64;                               /* (what was late once is forgotten in a second or so) */
    s_late = fmin(1, fmax(s_late, now - at));
    host_mutex_unlock(s_lock);
}

uint32_t dkr_draw_ticks(void)
{
    uint32_t n;
    host_mutex_lock(s_lock);
    n = s_seq;
    host_mutex_unlock(s_lock);
    return n;
}

/* ---- a picture --------------------------------------------------------------------------- */
typedef struct {                /* a vertex in the picture */
    RdrVtx v;                   /* x and y: the picture's pixels, times w */
    int off;                    /* the sides of the picture it lies beyond */
    int cut;                    /* and those it lies so far beyond that a triangle is cut */
} Seen;
static Seen *s_seen;
static int s_seen_room;

typedef struct {
    int on;
    float mul, ofs;
} Fog;
static Fog *s_fogs;             /* each load's */
static int s_fogs_room;
static Fog s_fog;               /* that of the run being drawn, for corners made by a cut */

static RdrVtx *s_out;           /* triangles gathered for one state */
static int s_out_room, s_nout;
static RdrState s_under;        /* that state */
static float s_w, s_h;          /* the picture's size */
static float s_k;               /* how far from the older tick to the newer */
static int s_depth_used;        /* depth was written since it was last cleared */
static int s_tris;

static float mixed(float a, float b)
{
    return a + (b - a) * s_k;
}

/* the places a triangle is cut at: this far beyond the picture, in its pixels */
#define BEYOND_W (FRAME_W / 2)
#define BEYOND_H (FRAME_H / 2)

enum { LEFT = 1, RIGHT = 2, ABOVE = 4, BELOW = 8, NEAR = 16, FAR = 32 };

static float fogged(const Fog *fog, float z, float w)
{
    float f = w > 0 ? z / w * fog->mul + fog->ofs : 0;
    return (f < 0 ? 0 : f > 255 ? 255 : f) / 255.0f;
}

/* the vertices of the tick, on their way from the one before */
static void place_vertices(const Tick *n, const Tick *p)
{
    int i, k;
    float wide = n->w / FRAME_W, tall = n->h / FRAME_H, nearer = wide > tall ? wide : tall;
    ROOM(s_seen, 0, n->ncorner);
    ROOM(s_fogs, 0, n->nload);
    for (i = 0; i < n->nload; i++) {
        const Load *l = &n->load[i], *o = p && l->at.pair != NONE ? &p->load[l->at.pair] : NULL;
        const Corner *c = &n->corner[l->v0], *d = o ? &p->corner[o->v0] : NULL;
        Seen *out = &s_seen[l->v0];
        Fog *fog = &s_fogs[i];
        float vp[4];
        for (k = 0; k < 4; k++)
            vp[k] = o ? mixed(o->vp[k], l->vp[k]) : l->vp[k];
        fog->on = l->fog;
        fog->mul = o && o->fog ? mixed(o->fog_mul, l->fog_mul) : l->fog_mul;
        fog->ofs = o && o->fog ? mixed(o->fog_ofs, l->fog_ofs) : l->fog_ofs;
        if (l->lens) {                          /* (for the depths as they are after what follows) */
            fog->ofs -= fog->mul * (nearer - 1);
            fog->mul *= nearer;
        }
        for (k = 0; k < l->n; k++, c++, out++) {
            Corner m = *c;
            RdrVtx *v = &out->v;
            float gw, gh;
            if (d) {
                m.x = mixed(d->x, c->x);
                m.y = mixed(d->y, c->y);
                m.z = mixed(d->z, c->z);
                m.w = mixed(d->w, c->w);
                m.r = mixed(d->r, c->r);
                m.g = mixed(d->g, c->g);
                m.b = mixed(d->b, c->b);
                m.a = mixed(d->a, c->a);
                d++;
            }
            /* depth is 1 - 2 near / w: so it is what a near plane at near / nearer gives */
            if (l->lens)
                m.z = (m.z + (nearer - 1) * m.w) / nearer;
            v->x = m.x * vp[0] + m.w * vp[2];
            v->y = m.w * vp[3] - m.y * vp[1];
            v->z = m.z;
            v->w = m.w;
            v->s = v->t = 0;
            v->r = m.r;
            v->g = m.g;
            v->b = m.b;
            v->a = l->fog ? fogged(fog, m.z, m.w) : m.a;
            gw = m.w * BEYOND_W;
            gh = m.w * BEYOND_H;
            out->off = (v->x < 0 ? LEFT : 0) | (v->x > m.w * s_w ? RIGHT : 0) | (v->y < 0 ? ABOVE : 0) |
                       (v->y > m.w * s_h ? BELOW : 0) | (m.z < -m.w ? NEAR : 0) | (m.z > m.w ? FAR : 0);
            out->cut = (v->x < -gw ? LEFT : 0) | (v->x > m.w * s_w + gw ? RIGHT : 0) | (v->y < -gh ? ABOVE : 0) |
                       (v->y > m.w * s_h + gh ? BELOW : 0) | (out->off & (NEAR | FAR));
        }
    }
}

/* how far a corner lies inside the place where a triangle is cut on one side */
static float inside(const RdrVtx *v, int side)
{
    switch (side) {
    case NEAR:  return v->w + v->z;
    case FAR:   return v->w - v->z;
    case LEFT:  return v->x + v->w * BEYOND_W;
    case RIGHT: return v->w * (s_w + BEYOND_W) - v->x;
    case ABOVE: return v->y + v->w * BEYOND_H;
    default:    return v->w * (s_h + BEYOND_H) - v->y;
    }
}

static RdrVtx between(const RdrVtx *a, const RdrVtx *b, float t)
{
    RdrVtx o;
#define MIX(f) o.f = a->f + (b->f - a->f) * t
    MIX(x);
    MIX(y);
    MIX(z);
    MIX(w);
    MIX(s);
    MIX(t);
    MIX(r);
    MIX(g);
    MIX(b);
    MIX(a);
#undef MIX
    return o;
}

/* the part of a triangle inside all those places, as a polygon of up to 9 corners; how
 * many it has (0: none is). sides: those it reaches beyond */
static int cut_off(RdrVtx p[9], int sides, int flat)
{
    static const uint8_t order[6] = { NEAR, FAR, LEFT, RIGHT, ABOVE, BELOW };
    RdrVtx q[18];
    int n = 3, i, k;
    for (i = 0; i < 6; i++) {
        int m = 0;
        float d[9];
        /* (what was cut at the near plane may reach beyond a side its corners did not) */
        if (!(sides & (order[i] | NEAR)))
            continue;
        for (k = 0; k < n; k++)
            d[k] = inside(&p[k], order[i]);
        for (k = 0; k < n; k++) {
            int j = (k + 1) % n;
            if (d[k] >= 0)
                q[m++] = p[k];
            /* always from the end inside to the one outside, so that two triangles
             * that share an edge cut it at the same point */
            if ((d[k] >= 0) != (d[j] >= 0)) {
                RdrVtx *o = &q[m++];
                *o = d[k] >= 0 ? between(&p[k], &p[j], d[k] / (d[k] - d[j])) : between(&p[j], &p[k], d[j] / (d[j] - d[k]));
                if (s_fog.on && !flat)
                    o->a = fogged(&s_fog, o->z, o->w);
            }
        }
        if (m < 3)
            return 0;
        n = m > 9 ? 9 : m;
        memcpy(p, q, sizeof *p * (size_t)n);
    }
    return n;
}

static void put_out(void)
{
    if (s_nout)
        rdr_triangles(&s_under, s_out, s_nout);
    s_nout = 0;
}

static void triangle(const Tri *t, const float st[3][2])
{
    const Seen *v[3] = { &s_seen[t->v[0]], &s_seen[t->v[1]], &s_seen[t->v[2]] };
    const RdrVtx *d = &v[0]->v, *e = &v[1]->v, *f = &v[2]->v;
    RdrVtx p[9];
    double det;
    int k, n = 3, sides = v[0]->cut | v[1]->cut | v[2]->cut;
    s_tris++;
    if ((s_only >= 0 && s_tris > s_only) || s_tris <= s_skip)
        return;
    if (v[0]->off & v[1]->off & v[2]->off)
        return;
    /* det(x, y, w) is the area on the screen times w0 w1 w2: its sign is the facing,
     * for a triangle that reaches behind the eye as well. y runs down. */
    det = (double)d->x * ((double)e->y * f->w - (double)f->y * e->w) -
          (double)d->y * ((double)e->x * f->w - (double)f->x * e->w) +
          (double)d->w * ((double)e->x * f->y - (double)f->x * e->y);
    if (det == 0 || (det > 0 && t->seen == SEEN_FRONT) || (det < 0 && t->seen == SEEN_BACK))
        return;
    for (k = 0; k < 3; k++) {
        p[k] = v[k]->v;
        p[k].s = st[k][0];
        p[k].t = st[k][1];
        if (t->flat && k) {
            p[k].r = p[0].r;
            p[k].g = p[0].g;
            p[k].b = p[0].b;
            p[k].a = p[0].a;
        }
    }
    if (sides && !(n = cut_off(p, sides, t->flat)))
        return;
    ROOM(s_out, s_nout, 3 * (n - 2));
    for (k = 1; k + 1 < n; k++) {
        s_out[s_nout++] = p[0];
        s_out[s_nout++] = p[k];
        s_out[s_nout++] = p[k + 1];
    }
}

/* the state of something the tick before had too: its colours on their way */
static void mix_state(RdrState *st, const RdrState *o)
{
    int k;
    if (st->cycle != o->cycle || memcmp(&st->cc, &o->cc, sizeof st->cc) || st->fog_blend != o->fog_blend ||
        st->blend_mode != o->blend_mode)
        return;                                       /* (they mean something else there) */
    for (k = 0; k < 4; k++) {
        st->prim[k] = mixed(o->prim[k], st->prim[k]);
        st->env[k] = mixed(o->env[k], st->env[k]);
        st->fog[k] = mixed(o->fog[k], st->fog[k]);
        st->blend[k] = mixed(o->blend[k], st->blend[k]);
    }
    st->prim_lod_frac = mixed(o->prim_lod_frac, st->prim_lod_frac);
}

/* the length after which a texture's coordinates begin again, 0 when they do not */
static float period_s(const RdrTile *t)
{
    return t->mask_s && !t->clamp_s ? (float)(t->mask_s * (t->mirror_s ? 2 : 1)) / t->sscale : 0;
}

static float period_t(const RdrTile *t)
{
    return t->mask_t && !t->clamp_t ? (float)(t->mask_t * (t->mirror_t ? 2 : 1)) / t->tscale : 0;
}

/* Texture coordinates on their way, those of n corners on one axis, 2 apart. A texture that
 * moves on over a surface begins again after a while: it goes the short way. Coordinates that
 * have no more to do with those before stay as they are. */
#define SLIDE 16.0f                                   /* the most texels a corner goes in a tick */
static void mix_coords(const float *old, const float *new, float *out, int n, float period)
{
    float mean = 0, most = 0, back;
    int i;
    for (i = 0; i < n; i++)
        mean += (new[i * 2] - old[i * 2]) / (float)n;
    back = period > 0 ? period * floorf(mean / period + 0.5f) : 0;
    for (i = 0; i < n; i++)
        most = fmaxf(most, fabsf(new[i * 2] - old[i * 2] - back));
    for (i = 0; i < n; i++)
        out[i * 2] = most > SLIDE ? new[i * 2] : mixed(old[i * 2] + back, new[i * 2]);
}

static void draw_run(const Tick *n, const Tick *p, const Run *r)
{
    const Run *o = p && r->at.pair != NONE ? &p->run[r->at.pair] : NULL;
    const RdrState *st = &n->state[r->st];
    RdrState now;
    int i, j, k;
    if (!r->n)
        return;
    memcpy(&now, st, sizeof now);
    memcpy(now.scissor, r->scissor, sizeof now.scissor);
    if (o) {
        if (memcmp(&p->state[o->st], st, offsetof(RdrState, tile)))
            mix_state(&now, &p->state[o->st]);
        for (k = 0; k < 4; k++)
            now.scissor[k] = mixed(o->scissor[k], r->scissor[k]);
    }
    if (s_nout && memcmp(&now, &s_under, sizeof now))
        put_out();
    memcpy(&s_under, &now, sizeof now);
    s_depth_used |= st->z_write;
    for (i = 0; i < r->n; i++) {
        const Tri *t = &n->tri[r->t0 + i], *u = o ? &p->tri[o->t0 + i] : NULL;
        float st3[3][2];
        if (!u || !(st->tile[0].tex | st->tile[1].tex) || memcmp(t->slot, u->slot, sizeof t->slot)) {
            triangle(t, t->st);
            continue;
        }
        if (t->turning) {
            for (j = 0; j < 3; j++)
                for (k = 0; k < 2; k++)
                    st3[j][k] = mixed(u->st[j][k], t->st[j][k]);
        } else {
            const RdrTile *tile = &st->tile[st->tile[0].tex ? 0 : 1];
            mix_coords(&u->st[0][0], &t->st[0][0], &st3[0][0], 3, period_s(tile));
            mix_coords(&u->st[0][1], &t->st[0][1], &st3[0][1], 3, period_t(tile));
        }
        triangle(t, (const float (*)[2])st3);
    }
}

/* how far a rectangle may go in a tick and still be the same thing, in the game's pixels */
#define STRIDE 120.0f
#define STRIDE_OTHER 24.0f                            /* and when it shows another picture */

/* how far a rectangle's edges went, those on the window's border apart: a bar may leave it at once */
static float moved(const Tick *n, const Rect *r, const Rect *o)
{
    float far = 0;
    int k;
    for (k = 0; k < 4; k++) {
        float border = k < 2 ? 0 : k == 2 ? n->w : n->h;
        if (r->box[k] != border && o->box[k] != border)
            far = fmaxf(far, fabsf(r->box[k] - o->box[k]));
    }
    return far;
}

static void draw_rect(const Tick *n, const Tick *p, const Rect *r)
{
    const Rect *o = p && r->at.pair != NONE ? &p->rect[r->at.pair] : NULL;
    const RdrState *was = o ? &p->state[o->st] : NULL;
    RdrState st;
    float box[4], rgba[4], c[2] = { r->s, r->t }, step[2] = { r->dsdx, r->dtdy };
    int k;
    put_out();
    memcpy(&st, &n->state[r->st], sizeof st);
    memcpy(st.scissor, r->scissor, sizeof st.scissor);
    memcpy(box, r->box, sizeof box);
    memcpy(rgba, r->rgba, sizeof rgba);
    if (o && moved(n, r, o) <= (was->tile[0].tex == st.tile[0].tex ? STRIDE : STRIDE_OTHER)) {
        for (k = 0; k < 4; k++) {
            box[k] = mixed(o->box[k], r->box[k]);
            rgba[k] = mixed(o->rgba[k], r->rgba[k]);
            st.scissor[k] = mixed(o->scissor[k], r->scissor[k]);
        }
        mix_state(&st, was);
        /* (of a texture that does not repeat another part is another picture: a letter) */
        if (r->fill == 0 && r->dsdx * o->dsdx > 0 && period_s(&st.tile[0]) > 0) {
            mix_coords(&o->s, &r->s, &c[0], 1, period_s(&st.tile[0]));
            step[0] = mixed(o->dsdx, r->dsdx);
        }
        if (r->fill == 0 && r->dtdy * o->dtdy > 0 && period_t(&st.tile[0]) > 0) {
            mix_coords(&o->t, &r->t, &c[1], 1, period_t(&st.tile[0]));
            step[1] = mixed(o->dtdy, r->dtdy);
        }
    }
    if (box[2] > box[0] && box[3] > box[1])
        rdr_rect(&st, box[0], box[1], box[2], box[3], c[0], c[1], step[0], step[1], r->fill, rgba);
}

/* the depth of a part of the picture, to the farthest */
static void clear_depth(const Rect *r)
{
    RdrState st;
    RdrVtx q[6];
    int i;
    if (!s_depth_used)
        return;                                       /* it is there already, all of it */
    put_out();
    memset(&st, 0, sizeof st);
    st.scissor[0] = fmaxf(r->box[0], r->scissor[0]);
    st.scissor[1] = fmaxf(r->box[1], r->scissor[1]);
    st.scissor[2] = fminf(r->box[2], r->scissor[2]);
    st.scissor[3] = fminf(r->box[3], r->scissor[3]);
    if (st.scissor[0] >= st.scissor[2] || st.scissor[1] >= st.scissor[3])
        return;
    if (st.scissor[0] <= 0 && st.scissor[1] <= 0 && st.scissor[2] >= s_w && st.scissor[3] >= s_h) {
        rdr_clear_depth();
        s_depth_used = 0;
        return;
    }
    st.cycle = 1;                                     /* a part: the farthest depth drawn there, no colour */
    st.blend_mode = RDR_BLEND_MEM;
    st.z_write = 1;
    memset(q, 0, sizeof q);
    for (i = 0; i < 6; i++) {                         /* two triangles over all of it */
        q[i].x = i == 1 || i == 3 || i == 4 ? s_w : 0;
        q[i].y = i == 2 || i >= 4 ? s_h : 0;
        q[i].z = q[i].w = 1;
    }
    rdr_triangles(&st, q, 6);
}

/* a tick's textures are the renderer's from here on */
static void make_ready(Tick *n)
{
    int i, k;
    if (n->ready)
        return;
    for (i = 0; i < n->nstate; i++)
        for (k = 0; k < 2; k++)
            n->state[i].tile[k].tex = tex_handle(n->state[i].tile[k].tex);
    n->ready = 1;
}

static void draw(const Tick *n, const Tick *p, int keep)
{
    int i, load = 0;
    s_w = n->w;
    s_h = n->h;
    s_nout = s_tris = s_depth_used = 0;
    rdr_frame_begin(n->w, n->h, keep);
    place_vertices(n, p);
    for (i = 0; i < n->ntodo; i++) {
        const Do *d = &n->todo[i];
        if (d->what == DO_RUN) {
            const Run *r = &n->run[d->i];
            if (r->n) {                               /* its vertices' load; most often the next one */
                int c = n->tri[r->t0].v[0];
                while (n->load[load].v0 > c)
                    load--;
                while (load + 1 < n->nload && n->load[load + 1].v0 <= c)
                    load++;
                s_fog = s_fogs[load];
            }
            draw_run(n, p, r);
        } else if (d->what == DO_RECT) {
            draw_rect(n, p, &n->rect[d->i]);
        } else {
            clear_depth(&n->rect[d->i]);
        }
    }
    put_out();
    dkr_touch_draw(n->w, n->h);
    rdr_frame_end();
}

int dkr_draw_start(void)
{
    static int started;                               /* 1: there is a renderer; -1: there is none */
    if (!started)
        started = rdr_init() ? 1 : -1;
    return started > 0;
}

static uint32_t s_shown;                              /* the tick of the last picture */
static float s_shown_k;                               /* and how far on the way to it that was */

int dkr_draw_settled(void)
{
    return s_shown == dkr_draw_ticks() && s_shown_k >= 1;
}

/* the longest way between two ticks that is still shown, in retraces: past that the game was
 * not drawing (a level was loaded) */
#define LONGEST 4

int dkr_draw_picture(double now, int blend, int keep)
{
    Tick *n, *p = NULL;
    double k = 1;
    int i;
    host_mutex_lock(s_lock);
    n = tick_of(s_seq);
    if (!n) {
        host_mutex_unlock(s_lock);
        return 0;
    }
    if (blend) {
        /* The way to a tick begins when it is sure to have come, by its retrace and not by when
         * it came: then every picture is as far on as the time is, whatever the game took */
        double t = now - s_late;
        for (i = 0; i < KEPT - 2 && t < n->at && tick_of(n->seq - 1); i++)
            n = tick_of(n->seq - 1);
        p = tick_of(n->seq - 1);
        if (p && n->at > p->at && n->at - p->at <= LONGEST)
            k = fmin(1, fmax(0, (t - n->at) / (double)(n->at - p->at)));
        if (k >= 1)
            p = NULL;
    }
    n->busy = 1;
    if (p)
        p->busy = 1;
    host_mutex_unlock(s_lock);

    make_ready(n);
    if (p)
        make_ready(p);
    s_k = (float)k;
    draw(n, p, keep);
    s_shown = n->seq;
    s_shown_k = p ? s_k : 1;

    host_mutex_lock(s_lock);
    n->busy = 0;
    if (p)
        p->busy = 0;
    host_mutex_unlock(s_lock);
    textures_let_go();
    return 1;
}
