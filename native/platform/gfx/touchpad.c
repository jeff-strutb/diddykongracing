/* touchpad.c: the wheel, the pedals and the rest of what touch shows (os/touch.c), drawn over the picture
 * by whatever renderer there is. Each is an image made here at the size it is shown at, a pixel for a
 * pixel; only the wheel is turned. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "host.h"
#include "../render/rdr_batch.h"

/* ---- letters: lines from point to point on a grid 4 across and 6 down, two digits a point ----- */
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

static const float k_colour[DKR_SPOT_KINDS][3] = {
    [DKR_SPOT_WHEEL] = { .96f, .83f, .30f },
    [DKR_SPOT_RING] = { .96f, .83f, .30f },
    [DKR_SPOT_KNOB] = { .96f, .83f, .30f },
    [DKR_SPOT_BRAKE] = { .91f, .29f, .24f },
    [DKR_SPOT_GAS] = { .33f, .78f, .36f },
    [DKR_SPOT_ITEM] = { .62f, .64f, .68f },             /* (without an item) */
    [DKR_SPOT_HOP] = { .68f, .46f, .94f },
    [DKR_SPOT_PAUSE] = { 1, 1, 1 },
    [DKR_SPOT_BACK] = { 1, 1, 1 },
    [DKR_SPOT_TYPED] = { 1, 1, 1 },
};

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

/* one pixel of a spot, x, y from its middle; k: the pixels to a point */
static void paint(const DkrSpot *s, float x, float y, float k, float c[4])
{
    static const float black[3] = { 0, 0, 0 }, white[3] = { 1, 1, 1 };
    const float *rgb = k_colour[s->what];
    float d = hypotf(x, y), r = s->w * .5f, in, u;
    switch (s->what) {
    case DKR_SPOT_WHEEL: {              /* a rim, a hub, three spokes, and a mark at the top */
        float rim = 14 * k, part = fminf(r - d, d - (r - rim));
        if (d < r - rim * .5f) {
            part = fmaxf(part, 21 * k - d);
            part = fmaxf(part, 6 * k - fabsf(y));
            if (y > 0)
                part = fmaxf(part, 6 * k - fabsf(x));
        }
        over(c, black, cover(part + .5f) * .9f);
        over(c, rgb, cover(part - 2 * k + .5f));
        if (y < 0 && d > r - rim)
            over(c, white, cover(fminf(part - 2 * k, 5 * k - fabsf(x)) + .5f));
        over(c, black, cover(9 * k - d + .5f) * .35f);
        break;
    }
    case DKR_SPOT_RING:
        over(c, black, cover(r - d + .5f) * .25f);
        over(c, rgb, cover(fminf(r - d, d - (r - 4 * k)) + .5f));
        break;
    case DKR_SPOT_KNOB:
        over(c, black, cover(r - d + .5f) * .9f);
        over(c, rgb, cover(r - 2 * k - d + .5f));
        over(c, black, cover(fminf(r * .62f - d, d - (r * .62f - 2 * k)) + .5f) * .3f);
        break;
    case DKR_SPOT_PAUSE:
        over(c, black, cover(in_round(x, y, s->w, s->h, 12 * k) + .5f) * .45f);
        in = in_round(fabsf(x) - 7 * k, y, 6 * k, 22 * k, 2 * k);
        over(c, white, cover(in + .5f));
        break;
    case DKR_SPOT_BACK:
        over(c, black, cover(r - d + .5f) * .5f);
        u = fminf(from_line(x, y, 5 * k, -9 * k, -5 * k, 0), from_line(x, y, -5 * k, 0, 5 * k, 9 * k));
        over(c, white, cover(2.2f * k - u + .5f));
        break;
    case DKR_SPOT_TYPED:
        in = in_round(x, y, s->w, s->h, 10 * k);
        over(c, black, cover(in + .5f) * .8f);
        over(c, white, cover(fminf(in, 1.5f * k - in) + .5f) * .8f);
        u = fminf(s->h * .5f / 6, s->w * .92f / text_wide(s->text));
        over(c, white, cover(1.5f * k - from_text(s->text, x / u + text_wide(s->text) * .5f, y / u + 3) * u + .5f));
        break;
    default: {                          /* a pedal: ribs across it, its name at the foot */
        float foot = 26 * k, rib = 13 * k, at;
        float bow[3];
        in = in_round(x, y, s->w, s->h, 14 * k);
        if (s->what == DKR_SPOT_ITEM && s->item == RAINBOW) {
            rainbow(y / s->h + .5f, bow);
            rgb = bow;
        } else if (s->what == DKR_SPOT_ITEM && s->item >= 0 && s->item < 6)
            rgb = k_item[s->item];
        over(c, rgb, cover(in + .5f) * (.88f + .12f * -y / s->h * 2));
        over(c, black, cover(fminf(in, 2.5f * k - in) + .5f) * .55f);
        at = y + s->h * .5f - 12 * k;
        if (y < s->h * .5f - foot - 8 * k && at > 0) {
            at = fmodf(at, rib);
            over(c, black, cover(fminf(fminf(at, 5 * k - at), s->w * .5f - 12 * k - fabsf(x)) + .5f) * .3f);
        }
        u = fminf(12 * k / 6, s->w * .8f / text_wide(s->text));
        at = from_text(s->text, x / u + text_wide(s->text) * .5f, (y - s->h * .5f + foot * .5f + 4 * k) / u + 3) * u;
        over(c, black, cover(2.6f * k - at + .5f) * .7f);
        over(c, white, cover(1.3f * k - at + .5f));
    }
    }
}

typedef struct Image {
    int tex, what, item, w, h;
    float k;
    char text[DKR_SPOT_TEXT];
    unsigned used;
} Image;
#define IMAGES 20
static Image s_img[IMAGES];
static unsigned s_now;

/* the image of a spot, with two clear pixels round it; the one unused the longest makes room */
static const Image *image(const DkrSpot *s, float k)
{
    int i, old = 0, x, y, c, w = (int)ceilf(s->w) + 4, h = (int)ceilf(s->h) + 4;
    uint8_t *px;
    Image *m;
    for (i = 0; i < IMAGES; i++) {
        m = &s_img[i];
        if (m->tex && m->what == s->what && m->item == s->item && m->w == w && m->h == h && m->k == k && !strcmp(m->text, s->text)) {
            m->used = s_now;
            return m;
        }
        if (m->used < s_img[old].used || (!m->tex && s_img[old].tex))
            old = i;
    }
    m = &s_img[old];
    if (m->tex)
        rdr_texture_free(m->tex);
    memset(m, 0, sizeof *m);
    px = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (!px)
        return NULL;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            float p[4] = { 0, 0, 0, 0 };
            paint(s, (float)x + .5f - (float)w * .5f, (float)y + .5f - (float)h * .5f, k, p);
            for (c = 0; c < 4; c++)
                px[((size_t)y * (size_t)w + (size_t)x) * 4 + (size_t)c] = (uint8_t)(fminf(fmaxf(p[c], 0), 1) * 255 + .5f);
        }
    m->tex = rdr_texture(px, w, h);
    free(px);
    if (!m->tex)
        return NULL;
    m->what = s->what;
    m->item = s->item;
    m->w = w;
    m->h = h;
    m->k = k;
    m->used = s_now;
    memcpy(m->text, s->text, sizeof m->text);
    return m;
}

/* sx, sy: the window's pixels to one of the picture's */
static void put(const DkrSpot *s, const Image *m, float sx, float sy, float w, float h)
{
    static const uint8_t corner[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    const int free_ = s->what == DKR_SPOT_WHEEL || s->what == DKR_SPOT_KNOB;   /* between the pixels */
    float grow = s->on && s->what >= DKR_SPOT_BRAKE && s->what <= DKR_SPOT_HOP ? .94f : 1;
    float x = s->x, y = s->y, co = cosf(s->turn) * grow, si = sinf(s->turn) * grow;
    RdrState st;
    RdrVtx v[6];
    int i;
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
    DkrSpot spot[DKR_SPOTS];
    float k = 1;
    int n, i, tw, th;
    if (!dkr_touch_there() || !(n = dkr_touch_look(spot, &k)))
        return;
    s_now++;
    host_window_pixels(&tw, &th);
    rdr_target_size(tw, th, &tw, &th);
    for (i = 0; i < n; i++) {
        const Image *m = image(&spot[i], k);
        if (m)
            put(&spot[i], m, (float)tw / w, (float)th / h, w, h);
    }
}
