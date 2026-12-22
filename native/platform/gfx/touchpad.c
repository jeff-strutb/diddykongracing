/* touchpad.c: the wheel, the pedals and the rest of what touch shows (os/touch.c), drawn over the picture
 * by whatever renderer there is. It is made to look like the game: signs in a frame of its own wood, with its
 * own large letters on them, and a balloon for the item. Each is an image made here at the size it is shown at, a pixel for a
 * pixel; only the wheel is turned. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "host.h"
#include "dkr_image.h"
#include "dkr_touch.h"
#include "../render/rdr_batch.h"

/* ---- plain letters, for what is typed: lines from point to point on a grid 4 across and 6 down, two digits a point ----- */
static const char *const k_letter[26] = {
    "062046 1434", "06003041423303 3344453606", "4130100105163645", "06003041453606", "40000646 0333", "400006 0333",
    "41301001051636454323", "0006 4046 0343", "2026", "4045361605", "0006 400346", "000646", "0600234046", "06004640",
    "103041453616050110", "06003041423303", "103041453616050110 3446", "06003041423303 2346", "413010010213334445361605",
    "0040 2026", "000516364540", "002640", "0016233640", "0046 4006", "002340 2326", "00400646"
};
static const char *const k_digit[10] = {
    "103041453616050110", "112026", "01103041420646", "004023334445361605", "36300444", "400002334445361605",
    "4130100105163645443303", "004016", "103041423313020110 1304051636454433", "0516364541301001021343"
};

static const char *letter(char c)
{
    if (c >= 'A' && c <= 'Z') return k_letter[c - 'A'];
    if (c >= '0' && c <= '9') return k_digit[c - '0'];
    switch (c) {
    case '_': return "0646";
    case '.': return "2526";
    case '?': return "01103041422324 2526";
    case '!': return "2024 2526";
    case '-': return "1333";
    }
    return "";
}

static float from_line(float x, float y, float x0, float y0, float x1, float y1)
{
    float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy, t = l > 0 ? ((x - x0) * dx + (y - y0) * dy) / l : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - x0 - t * dx, y - y0 - t * dy);
}

/* how far a point is from a text's lines; its grid's units, the text's upper left corner 0, 0 */
#define ADVANCE 6.2f
static float from_text(const char *text, float x, float y)
{
    int n = (int)strlen(text), i = (int)floorf((x + 1) / ADVANCE), k;
    float best = 1e9f;
    for (k = i - 1; k <= i + 1; k++) {
        const char *s = k >= 0 && k < n ? letter(text[k]) : "";
        float at = (float)k * ADVANCE;
        for (; s[0] && s[1]; s += 2) {
            if (s[0] == ' ')
                s++;
            if (s[2] && s[2] != ' ')
                best = fminf(best, from_line(x - at, y, s[0] - '0', s[1] - '0', s[2] - '0', s[3] - '0'));
        }
    }
    return best;
}
static float text_wide(const char *text) { return (float)strlen(text) * ADVANCE - (ADVANCE - 4); }

/* ---- the images ------------------------------------------------------------------------------- */
/* c over what is there, k of it */
static void over(float px[4], const float rgb[3], float k)
{
    float a = k + px[3] * (1 - k);
    int i;
    if (!(k > 0))
        return;
    for (i = 0; i < 3; i++)
        px[i] = (rgb[i] * k + px[i] * px[3] * (1 - k)) / a;
    px[3] = a;
}
static float cover(float inside) { return inside < 0 ? 0 : inside > 1 ? 1 : inside; }

/* how far inside a rounded box a point is, from its middle */
static float in_round(float x, float y, float w, float h, float r)
{
    float dx = fabsf(x) - (w * .5f - r), dy = fabsf(y) - (h * .5f - r);
    return dx > 0 && dy > 0 ? r - hypotf(dx, dy) : r - fmaxf(dx, dy);
}

static const float k_red[3] = { .88f, .13f, .10f }, k_violet[3] = { .42f, .16f, .78f }, k_blue[3] = { .10f, .22f, .72f },
                   k_none[3] = { .62f, .64f, .68f };        /* (the balloon without an item) */
static const float k_black[3] = { 0, 0, 0 }, k_white[3] = { 1, 1, 1 }, k_yellow[3] = { 1, .88f, .12f }, k_orange[3] = { 1, .55f, .08f },
                   k_line[3] = { .05f, .06f, .42f };        /* round the game's letters */

/* the item button has the colour of the balloon carried */
static const float k_item[6][3] = {
    { .16f, .45f, 1 }, { .95f, .16f, .14f }, { .13f, .75f, .20f }, { 1, .84f, .10f }, { 1, 1, 1 }, { .96f, .90f, .76f }
};
#define RAINBOW 4

/* red at 0 to violet at 1 */
static void rainbow(float at, float rgb[3])
{
    float h = fminf(fmaxf(at, 0), 1) * 4.8f;
    rgb[0] = .15f + .85f * fminf(fmaxf(fabsf(h - 3) - 1, 0), 1);
    rgb[1] = .15f + .85f * fminf(fmaxf(2 - fabsf(h - 2), 0), 1);
    rgb[2] = .15f + .85f * fminf(fmaxf(2 - fabsf(h - 4), 0), 1);
}

static void mix(const float a[3], const float b[3], float t, float light, float out[3])
{
    int i;
    t = cover(t);
    for (i = 0; i < 3; i++)
        out[i] = fminf((a[i] + (b[i] - a[i]) * t) * light, 1);
}

/* the game's wood, a texel to a point, its grain along x */
static void wood(float x, float y, float light, float rgb[3])
{
    static const float plain[3] = { .85f, .50f, .15f };
    const DkrImage *m = touchWood();
    uint32_t c;
    int u, v;
    if (!m || !m->rgba) {
        mix(plain, plain, 0, light, rgb);
        return;
    }
    u = (int)floorf(y) % m->w;
    v = (int)floorf(x) % m->h;
    c = m->rgba[(v < 0 ? v + m->h : v) * m->w + (u < 0 ? u + m->w : u)];
    rgb[0] = fminf((float)dkr_rgba_r(c) / 255 * light, 1);
    rgb[1] = fminf((float)dkr_rgba_g(c) / 255 * light, 1);
    rgb[2] = fminf((float)dkr_rgba_b(c) / 255 * light, 1);
}

/* a sign: a face in a wooden frame, lit from above */
#define FRAME 9
static void sign(float c[4], float x, float y, float w, float h, const float face[3], float k)
{
    float in = in_round(x, y, w, h, 11 * k), rgb[3], edge = in / k, light;
    int side = w * .5f - fabsf(x) < h * .5f - fabsf(y);     /* its left or right board */
    over(c, k_black, cover(in + .5f) * .85f);
    light = 1.05f + ((side ? x < 0 : y < 0) ? .22f : -.25f) * (edge < FRAME * .5f ? 1 : -.6f);
    if (side)
        wood(y / k, x / k, light, rgb);
    else
        wood(x / k, y / k, light, rgb);
    over(c, rgb, cover(in - 1.8f * k + .5f));
    over(c, k_black, cover(in - (FRAME - 1.5f) * k + .5f) * .8f);
    mix(face, face, 0, 1.12f - .55f * (y / h + .5f) - (edge < FRAME + 4 ? .18f : 0), rgb);
    over(c, rgb, cover(in - FRAME * k + .5f));
}

/* how far inside a star of five points, its middle at 0, 0, a point up */
static float in_star(float x, float y, float r)
{
    float a = fmodf(atan2f(fabsf(x), -y) + 6.2831853f, 1.2566371f), d = hypotf(x, y);
    if (a > .62831853f)
        a = 1.2566371f - a;
    /* the edge from the point (r, 0) to the notch (.45 r at 36 degrees) */
    return (r - d * cosf(a)) * .3839f - d * sinf(a) * .9234f;
}

/* one of the game's letters where it is drawn: its colour at x, y of its place, texels; 0 beside it */
static void texel(const DkrTouchGlyph *g, int x, int y, float w, float sum[4])
{
    uint32_t c;
    float a;
    x -= g->x;
    y -= g->y;
    if (!g->image || x < 0 || y < 0 || x >= g->w || y >= g->h || g->u + x >= g->image->w || g->v + y >= g->image->h)
        return;
    c = g->image->rgba[(g->v + y) * g->image->w + g->u + x];
    a = (float)dkr_rgba_a(c) / 255 * w;
    sum[0] += (float)dkr_rgba_r(c) / 255 * a;
    sum[1] += (float)dkr_rgba_g(c) / 255 * a;
    sum[2] += (float)dkr_rgba_b(c) / 255 * a;
    sum[3] += a;
}
#define LETTER_H 28
#define BANG_TOP 16                     /* the game has no '!' among them: an I as far as here, and the full stop */

/* what the painter needs of the image it is at: its text's letters, its picture */
static struct {
    int n;
    float w;
    struct { DkrTouchGlyph g, top; float at; } letter[DKR_SPOT_TEXT];   /* top: above BANG_TOP */
    int pw, ph;
    uint32_t px[TOUCH_PICTURE * TOUCH_PICTURE];
} s_on;
static void look_up(const DkrSpot *s)
{
    const char *t;
    s_on.n = 0;
    s_on.w = 0;
    s_on.pw = s_on.ph = 0;
    if (s->what == DKR_SPOT_ICON || s->what == DKR_SPOT_USES) {
        if (!touchPicture(s->what == DKR_SPOT_ICON ? TOUCH_ITEM : TOUCH_USES, s->item, s_on.px, &s_on.pw, &s_on.ph))
            s_on.pw = s_on.ph = 0;
        return;
    }
    if (s->what == DKR_SPOT_TYPED)
        return;
    for (t = s->text; *t; t++, s_on.n++) {
        DkrTouchGlyph *g = &s_on.letter[s_on.n].g, *top = &s_on.letter[s_on.n].top;
        touchGlyph(*t == '!' ? '.' : *t, g);
        *top = *g;
        if (*t == '!')
            touchGlyph('I', top);
        s_on.letter[s_on.n].at = s_on.w;
        s_on.w += (float)g->advance;
    }
}

/* the text in the game's letters about 0, 0; no wider than w; u: pixels to a texel at the most */
static void words(float c[4], float x, float y, float u, float w)
{
    float sum[4] = { 0, 0, 0, 0 }, rgb[3];
    int i, n;
    if (!s_on.n)
        return;
    u = fminf(u, w / s_on.w);
    x = x / u - .5f + s_on.w * .5f;
    y = y / u + LETTER_H * .5f - .5f;
    if (y < -1 || y > LETTER_H)
        return;
    for (i = 0; i < s_on.n; i++) {
        const DkrTouchGlyph *g = &s_on.letter[i].g;
        float at = s_on.letter[i].at;
        if (x >= at - 1 && x < at + (float)(g->x + g->w) + 3) {
            int x0 = (int)floorf(x - at), y0 = (int)floorf(y);
            float fx = x - at - (float)x0, fy = y - (float)y0, one[4] = { 0, 0, 0, 0 };
            for (n = 0; n < 4; n++)
                texel(y0 + (n >> 1) < BANG_TOP ? &s_on.letter[i].top : g, x0 + (n & 1), y0 + (n >> 1),
                      (n & 1 ? fx : 1 - fx) * (n >> 1 ? fy : 1 - fy), one);
            for (n = 0; n < 4; n++)
                sum[n] = one[n] + sum[n] * (1 - one[3]);
        }
    }
    if (sum[3] > 0) {
        rgb[0] = sum[0] / sum[3];
        rgb[1] = sum[1] / sum[3];
        rgb[2] = sum[2] / sum[3];
        over(c, rgb, sum[3]);
    }
}

/* the picture about 0, 0, as large as fits into w by h */
static void picture(float c[4], float x, float y, float w, float h)
{
    float u, sum[4] = { 0, 0, 0, 0 }, rgb[3], fx, fy;
    int x0, y0, n;
    if (!s_on.pw || !s_on.ph)
        return;
    u = fminf(w / (float)s_on.pw, h / (float)s_on.ph);
    x = x / u + (float)s_on.pw * .5f - .5f;
    y = y / u + (float)s_on.ph * .5f - .5f;
    x0 = (int)floorf(x);
    y0 = (int)floorf(y);
    fx = x - (float)x0;
    fy = y - (float)y0;
    for (n = 0; n < 4; n++) {
        int tx = x0 + (n & 1), ty = y0 + (n >> 1);
        uint32_t t;
        float a;
        if (tx < 0 || ty < 0 || tx >= s_on.pw || ty >= s_on.ph)
            continue;
        t = s_on.px[ty * s_on.pw + tx];
        a = (float)dkr_rgba_a(t) / 255 * (n & 1 ? fx : 1 - fx) * (n >> 1 ? fy : 1 - fy);
        sum[0] += (float)dkr_rgba_r(t) / 255 * a;
        sum[1] += (float)dkr_rgba_g(t) / 255 * a;
        sum[2] += (float)dkr_rgba_b(t) / 255 * a;
        sum[3] += a;
    }
    if (sum[3] > 0) {
        rgb[0] = sum[0] / sum[3];
        rgb[1] = sum[1] / sum[3];
        rgb[2] = sum[2] / sum[3];
        over(c, rgb, sum[3]);
    }
}

/* one pixel of a spot, x, y from its middle; k: the pixels to a point */
static void paint(const DkrSpot *s, float x, float y, float k, float c[4])
{
    float d = hypotf(x, y), r = s->w * .5f, in, u, rgb[3];
    switch (s->what) {
    case DKR_SPOT_WHEEL: {              /* in the letters' colours: a rim, three spokes, a mark at the top, a star */
        float rim = 17 * k, part = fminf(r - d, d - (r - rim));
        if (d < r - rim * .5f) {
            part = fmaxf(part, 7 * k - fabsf(y));
            if (y > 0)
                part = fmaxf(part, 7 * k - fabsf(x));
        }
        over(c, k_line, cover(part + .5f));
        mix(k_yellow, k_orange, d > r - rim ? (r - 3 * k - d) / (rim - 6 * k) : .7f, 1, rgb);
        over(c, rgb, cover(part - 3 * k + .5f));
        if (y < 0 && d > r - rim)
            over(c, k_red, cover(fminf(part - 3 * k, 8 * k - fabsf(x)) + .5f));
        over(c, k_line, cover(27 * k - d + .5f));
        mix(k_red, k_red, 0, 1.25f - .5f * (y / (54 * k) + .5f), rgb);
        over(c, rgb, cover(24 * k - d + .5f));
        over(c, k_yellow, cover(in_star(x, y, 17 * k) + .5f));
        break;
    }
    case DKR_SPOT_RING:
        over(c, k_black, cover(r - d + .5f) * .25f);
        in = fminf(r - d, d - (r - 11 * k));
        over(c, k_line, cover(in + .5f));
        mix(k_yellow, k_orange, (r - 2 * k - d) / (7 * k), 1, rgb);
        over(c, rgb, cover(in - 2 * k + .5f));
        break;
    case DKR_SPOT_KNOB:
        over(c, k_line, cover(r - d + .5f));
        mix(k_red, k_red, 0, 1.3f - .6f * (y / s->h + .5f), rgb);
        over(c, rgb, cover(r - 3 * k - d + .5f));
        over(c, k_yellow, cover(in_star(x, y, r * .62f) + .5f));
        break;
    case DKR_SPOT_PAUSE:
        sign(c, x, y, s->w, s->h, k_blue, k);
        in = in_round(fabsf(x) - 6 * k, y, 8 * k, 20 * k, 2 * k);
        over(c, k_line, cover(in + 1.5f * k + .5f));
        mix(k_yellow, k_orange, y / (20 * k) + .5f, 1, rgb);
        over(c, rgb, cover(in + .5f));
        break;
    case DKR_SPOT_BACK:
        sign(c, x, y, s->w, s->h, k_blue, k);
        u = fminf(from_line(x, y, 3.5f * k, -7 * k, -4 * k, 0), from_line(x, y, -4 * k, 0, 3.5f * k, 7 * k));
        over(c, k_line, cover(4.2f * k - u + .5f));
        mix(k_yellow, k_orange, y / (18 * k) + .5f, 1, rgb);
        over(c, rgb, cover(2.6f * k - u + .5f));
        break;
    case DKR_SPOT_GO:
        words(c, x, y, k, s->w);
        break;
    case DKR_SPOT_ICON:
    case DKR_SPOT_USES:
        picture(c, x, y, s->w, s->h);
        break;
    case DKR_SPOT_TYPED:
        in = in_round(x, y, s->w, s->h, 10 * k);
        over(c, k_black, cover(in + .5f) * .8f);
        over(c, k_white, cover(fminf(in, 1.5f * k - in) + .5f) * .8f);
        u = fminf(s->h * .5f / 6, s->w * .92f / text_wide(s->text));
        over(c, k_white, cover(1.5f * k - from_text(s->text, x / u + text_wide(s->text) * .5f, y / u + 3) * u + .5f));
        break;
    case DKR_SPOT_ITEM: {               /* a balloon: narrower to its knot, a gleam at the upper left */
        const float *face = s->item >= 0 && s->item < 6 ? k_item[s->item] : k_none;
        float bow[3], ry = s->h * .5f - 6 * k, yy = y + 6 * k, half;
        if (s->item == RAINBOW) {
            rainbow(y / s->h + .5f, bow);
            face = bow;
        }
        half = (r - k) * (yy > 0 ? 1 - .16f * yy * yy / (ry * ry) : 1);
        in = (1 - hypotf(x / half, yy / ry)) * fminf(half, ry);
        u = fminf(s->h * .5f - y, (y - ry + 10 * k) * .8f + 3 * k - fabsf(x));     /* the knot */
        over(c, k_black, cover(fmaxf(in, u) + .5f) * .85f);
        mix(face, face, 0, .62f, rgb);
        over(c, rgb, cover(u - 2 * k + .5f));
        mix(face, face, 0, 1.1f - .5f * cover(hypotf(x + r * .25f, yy + ry * .3f) / (r * 1.5f)), rgb);
        over(c, rgb, cover(in - 2 * k + .5f));
        over(c, k_white, cover(1.2f - hypotf((x + r * .45f) / (r * .30f), (yy + ry * .55f) / (ry * .22f))) * .6f);
        words(c, x, yy, k * 1.1f, s->w * .84f);
        break;
    }
    default:                            /* a pedal */
        sign(c, x, y, s->w, s->h, s->what == DKR_SPOT_BRAKE ? k_red : k_violet, k);
        words(c, x, y, k * 1.1f, s->w - 2 * (FRAME + 1) * k);
    }
}

/* The images. To paint one takes many milliseconds, so a thread of its own does it, for all there can be as
 * soon as the window's size is known: the display's thread only gives a finished one to the renderer, one in
 * a picture. While one is not there yet, one of another size is shown in its place. */
enum { IMG_NONE, IMG_WANTED, IMG_PAINTING, IMG_PAINTED, IMG_READY };
typedef struct Image {
    int state, now;                     /* now: it is to be shown already */
    int tex, w, h;
    uint8_t *px;
    DkrSpot spot;                       /* what it is of: kind, size, item, text, k */
    unsigned used, turn;
} Image;
#define IMAGES 80
static Image s_img[IMAGES];
static unsigned s_now, s_turns;
static host_mutex *s_lock;
static host_cond *s_change;

static uint8_t *painted(const DkrSpot *s, int w, int h)
{
    uint8_t *px = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    int x, y, c;
    if (!px)
        return NULL;
    look_up(s);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            float p[4] = { 0, 0, 0, 0 };
            paint(s, (float)x + .5f - (float)w * .5f, (float)y + .5f - (float)h * .5f, s->k, p);
            for (c = 0; c < 4; c++)
                px[((size_t)y * (size_t)w + (size_t)x) * 4 + (size_t)c] = (uint8_t)(fminf(fmaxf(p[c], 0), 1) * 255 + .5f);
        }
    return px;
}

static void *painter(void *arg)
{
    (void)arg;
    host_mutex_lock(s_lock);
    for (;;) {
        Image *m = NULL;
        int i;
        for (i = 0; i < IMAGES; i++)
            if (s_img[i].state == IMG_WANTED
                && (!m || s_img[i].now > m->now || (s_img[i].now == m->now && s_img[i].turn < m->turn)))
                m = &s_img[i];
        if (m) {
            DkrSpot s = m->spot;
            int w = m->w, h = m->h;
            uint8_t *px;
            uint64_t took;
            m->state = IMG_PAINTING;
            host_mutex_unlock(s_lock);
            took = host_ticks_ns();
            px = painted(&s, w, h);
            dkr_log("touch: painted %d %s %d, %d by %d: %.1f ms\n", s.what, s.text, s.item, w, h, (double)(host_ticks_ns() - took) / 1e6);
            host_mutex_lock(s_lock);
            m->px = px;
            m->state = px ? IMG_PAINTED : IMG_NONE;
            host_cond_broadcast(s_change);
        } else {
            host_cond_wait(s_change, s_lock, 0xFFFFFFFF);
        }
    }
    return NULL;
}

static int same(const DkrSpot *a, const DkrSpot *b)
{
    return a->what == b->what && a->item == b->item && !strcmp(a->text, b->text);
}

/* a spot's image, with two clear pixels round it; asked for when there is none, the one unused the longest
 * making room */
static Image *image(const DkrSpot *s, int now)
{
    int i, w = (int)ceilf(s->w) + 4, h = (int)ceilf(s->h) + 4;
    Image *m, *old = NULL;
    for (i = 0; i < IMAGES; i++) {
        m = &s_img[i];
        if (m->state != IMG_NONE && m->w == w && m->h == h && m->spot.k == s->k && same(&m->spot, s)) {
            m->used = s_now;
            m->now |= now;
            return m;
        }
        if (m->state != IMG_PAINTING && (!old || m->state == IMG_NONE || (old->state != IMG_NONE && m->used < old->used)))
            old = m;
    }
    if (!old || (old->state != IMG_NONE && old->used == s_now))
        return NULL;
    if (old->tex)
        rdr_texture_free(old->tex);
    free(old->px);
    memset(old, 0, sizeof *old);
    old->state = IMG_WANTED;
    old->now = now;
    old->turn = s_turns++;
    old->used = s_now;
    old->w = w;
    old->h = h;
    old->spot = *s;
    host_cond_broadcast(s_change);
    return old;
}

static int give(Image *m)
{
    if (m->state != IMG_PAINTED)
        return 0;
    m->tex = rdr_texture(m->px, m->w, m->h);
    free(m->px);
    m->px = NULL;
    m->state = m->tex ? IMG_READY : IMG_NONE;
    return 1;
}

/* the image to show a spot with now, NULL: none yet */
static Image *shown(const DkrSpot *s)
{
    Image *m = image(s, 1), *other = NULL;
    int i;
    while (m && dkr_config.headless && m->state != IMG_READY && m->state != IMG_NONE)
        if (!give(m))                   /* (a picture for a file waits for it) */
            host_cond_wait(s_change, s_lock, 0xFFFFFFFF);
    if (m)
        give(m);
    if (m && m->state == IMG_READY)
        return m;
    for (i = 0; i < IMAGES; i++) {
        m = &s_img[i];
        if (m->state == IMG_READY && (same(&m->spot, s) || (s->what == DKR_SPOT_TYPED && m->spot.what == s->what))
            && (!other || m->used > other->used))
            other = m;
    }
    if (other)
        other->used = s_now;
    return other;
}

/* sx, sy: the window's pixels to one of the picture's */
static void put(const DkrSpot *s, const Image *m, float sx, float sy, float w, float h)
{
    static const uint8_t corner[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    const int free_ = s->what == DKR_SPOT_WHEEL || s->what == DKR_SPOT_KNOB;   /* between the pixels */
    float grow = s->on && s->what >= DKR_SPOT_BRAKE && s->what <= DKR_SPOT_SLIDE ? .94f : s->grow;
    const int icon = s->what == DKR_SPOT_ICON || s->what == DKR_SPOT_USES;
    float x = s->x, y = s->y, co, si;
    RdrState st;
    RdrVtx v[6];
    int i;
    if (icon && s->on)
        grow = .94f;
    if (m->spot.w > 0)                  /* (one of another size) */
        grow *= s->w / m->spot.w;
    co = cosf(s->turn) * grow;
    si = sinf(s->turn) * grow;
    if (!free_ && grow == 1) {
        x = floorf(x - (float)m->w * .5f + .5f) + (float)m->w * .5f;
        y = floorf(y - (float)m->h * .5f + .5f) + (float)m->h * .5f;
    }
    memset(&st, 0, sizeof st);
    memset(v, 0, sizeof v);
    st.cycle = 1;
    st.cc.rgb[0][0] = RDR_CC_TEXEL0;
    st.cc.rgb[0][1] = RDR_CC_ZERO;
    st.cc.rgb[0][2] = RDR_CC_ONE;
    st.cc.rgb[0][3] = RDR_CC_ZERO;
    st.cc.a[0][0] = RDR_CC_TEXEL0;
    st.cc.a[0][1] = RDR_CC_ZERO;
    st.cc.a[0][2] = RDR_CC_PRIM;
    st.cc.a[0][3] = RDR_CC_ZERO;
    st.prim[0] = st.prim[1] = st.prim[2] = 1;
    st.prim[3] = s->alpha;
    st.tile[0].tex = m->tex;
    st.tile[0].w = m->w;
    st.tile[0].h = m->h;
    st.tile[0].sscale = st.tile[0].tscale = 1;
    st.filter = RDR_BILINEAR;
    st.blend_mode = RDR_BLEND_ALPHA;
    st.force_bl = 1;
    st.scissor[2] = w;
    st.scissor[3] = h;
    for (i = 0; i < 6; i++) {
        float cx = ((float)corner[i][0] - .5f) * (float)m->w, cy = ((float)corner[i][1] - .5f) * (float)m->h;
        v[i].x = (x + cx * co - cy * si) / sx;
        v[i].y = (y + cx * si + cy * co) / sy;
        v[i].z = -1;
        v[i].w = 1;
        v[i].s = cx + (float)m->w * .5f - .5f;      /* (a texel's middle is at its number) */
        v[i].t = cy + (float)m->h * .5f - .5f;
        v[i].r = v[i].g = v[i].b = v[i].a = 1;
    }
    rdr_triangles(&st, v, 6);
}

void dkr_touch_draw(float w, float h)
{
    static DkrSpot soon[DKR_SPOTS_SOON];
    DkrSpot spot[DKR_SPOTS];
    static double most = 1;             /* the longest it took, for the log */
    uint64_t from = host_ticks_ns();
    double took;
    int n, i, tw, th;
    if (!dkr_touch_there())
        return;
    if (!s_lock) {
        s_lock = host_mutex_new();
        s_change = host_cond_new();
        host_thread_start(painter, NULL);
    }
    s_now++;
    host_window_pixels(&tw, &th);
    rdr_target_size(tw, th, &tw, &th);
    n = dkr_touch_look(spot);
    host_mutex_lock(s_lock);
    for (i = 0; i < n; i++) {
        const Image *m = shown(&spot[i]);
        if (m)
            put(&spot[i], m, (float)tw / w, (float)th / h, w, h);
        else
            dkr_log("touch: %d is not painted yet, picture %u\n", spot[i].what, s_now);
    }
    n = dkr_touch_soon(soon);
    for (i = 0; i < n; i++)
        image(&soon[i], 0);
    for (i = 0; i < IMAGES && !give(&s_img[i]); i++)
        ;
    host_mutex_unlock(s_lock);
    took = (double)(host_ticks_ns() - from) / 1e6;
    if (took > most) {
        most = took;
        dkr_log("touch: %.1f ms to show the controls, picture %u\n", took, s_now);
    }
}
