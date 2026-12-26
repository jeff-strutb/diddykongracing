/* score.c: how far a compiled function is from the ROM's. Both are read as instructions and lined up; what is only in one
 * costs most, another instruction less, another number or register least. 0 is the same code. Built by search.py. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;
typedef struct { u32 op; u8 reg[4]; u32 num; u8 far; } Ins;    /* far: the number is a place in the code and moves with it */

static u32 h16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 w32(const u8 *p) { return h16(p) | h16(p + 2) << 16; }

static int thumb(const u8 *b, int n, u32 at, Ins *o) {
    int k = 0;
    for (int i = 0; i + 1 < n; i += 2) {
        u32 h = h16(b + i), t = h >> 11; Ins *x = &o[k++];
        memset(x, 0xff, sizeof *x); x->num = 0; x->far = 0;
        if (t == 30 && i + 3 < n && (h16(b + i + 2) >> 11 == 31 || h16(b + i + 2) >> 11 == 29)) {
            u32 l = h16(b + i + 2);
            x->op = 1000 + (l >> 11); x->num = at + i + 4 + (u32) ((s32) (h << 21) >> 9) + ((l & 0x7ff) << 1); i += 2;
        } else if (t < 3) { x->op = t; x->reg[0] = h & 7; x->reg[1] = h >> 3 & 7; x->num = h >> 6 & 31; }
        else if (t == 3) { x->op = 10 + (h >> 9 & 3); x->reg[0] = h & 7; x->reg[1] = h >> 3 & 7; if (h >> 10 & 1) x->num = h >> 6 & 7; else x->reg[2] = h >> 6 & 7; }
        else if (t < 8) { x->op = 20 + t; x->reg[0] = h >> 8 & 7; x->num = h & 255; }
        else if (h >> 10 == 16) { x->op = 40 + (h >> 6 & 15); x->reg[0] = h & 7; x->reg[1] = h >> 3 & 7; }
        else if (h >> 10 == 17) { x->op = 60 + (h >> 8 & 3); x->reg[0] = (h & 7) | (h >> 4 & 8); x->reg[1] = h >> 3 & 15; }
        else if (t == 9) { u32 p = ((at + i + 4) & ~3u) + 4 * (h & 255) - at; x->op = 70; x->reg[0] = h >> 8 & 7; x->num = p + 3 < (u32) n ? w32(b + p) : p; }
        else if (h >> 12 == 5) { x->op = 80 + (h >> 9 & 7); x->reg[0] = h & 7; x->reg[1] = h >> 3 & 7; x->reg[2] = h >> 6 & 7; }
        else if (t >= 12 && t < 18) { x->op = 90 + t; x->reg[0] = h & 7; x->reg[1] = h >> 3 & 7; x->num = h >> 6 & 31; }
        else if (t == 18 || t == 19) { x->op = 110 + t; x->reg[0] = h >> 8 & 7; x->num = h & 255; }
        else if (t == 20 || t == 21) { x->op = 110 + t; x->reg[0] = h >> 8 & 7; x->num = h & 255; }
        else if (h >> 12 == 13) { x->op = 140 + (h >> 8 & 15); x->num = at + i + 4 + 2 * (s32) (int8_t) h; x->far = 1; }
        else if (t == 28) { x->op = 160; x->num = at + i + 4 + (u32) ((s32) (h << 21) >> 20); x->far = 1; }
        else { x->op = 200 + (h >> 7); x->num = h & 127; }
    }
    return k;
}

static int arm(const u8 *b, int n, u32 at, Ins *o) {
    int k = 0;
    for (int i = 0; i + 3 < n; i += 4) {
        u32 w = w32(b + i); Ins *x = &o[k++];
        memset(x, 0xff, sizeof *x); x->num = 0; x->far = 0;
        if ((w >> 25 & 7) == 5) { x->op = w >> 24; x->num = at + i + 8 + (u32) ((s32) (w << 8) >> 6); x->far = w >> 24 != 0xeb && w >> 25 != 0x7d; continue; }
        x->op = w >> 20;
        if ((w >> 25 & 7) == 4) { x->reg[0] = w >> 16 & 15; x->num = w & 0xffff; continue; }
        x->reg[0] = w >> 12 & 15; x->reg[1] = w >> 16 & 15;
        if ((w >> 25 & 7) == 2 && (w >> 16 & 15) == 15) { u32 p = i + 8 + (w & 0xfff); x->num = p + 3 < (u32) n ? w32(b + p) : p; }
        else if ((w >> 25 & 7) == 1 || (w >> 25 & 7) == 2) x->num = w & 0xfff;
        else { x->reg[2] = w & 15; x->num = w >> 4 & 0xff; if ((w & 0x90) == 0x90 || (w & 0x10)) { x->reg[3] = w >> 8 & 15; x->num &= 15; } }
    }
    return k;
}

static int change(const Ins *a, const Ins *b) {
    int c = 0;
    if (a->op != b->op) return 90;
    for (int i = 0; i < 4; i++) if (a->reg[i] != b->reg[i]) c += 6;
    if (a->num != b->num) c += a->far ? 0 : 14;
    return c;
}

int score(const u8 *a, int na, const u8 *b, int nb, u32 at, int is_thumb) {
    static Ins x[40000], y[40000]; static int row[2][40010];
    int n, m, band, *p = row[0], *q = row[1];
    if (na > 39000 || nb > 39000) return 1 << 30;
    if (na == nb && !memcmp(a, b, na)) return 0;
    n = is_thumb ? thumb(a, na, at, x) : arm(a, na, at, x);
    m = is_thumb ? thumb(b, nb, at, y) : arm(b, nb, at, y);
    band = abs(n - m) + 60;
    for (int j = 0; j <= m; j++) p[j] = j <= band ? 60 * j : 1 << 28;
    for (int i = 1; i <= n; i++) {
        int lo = i - band < 1 ? 1 : i - band, hi = i + band > m ? m : i + band, *t;
        q[lo - 1] = lo == 1 ? 60 * i : 1 << 28;
        for (int j = lo; j <= hi; j++) {
            int c = p[j - 1] + change(&x[i - 1], &y[j - 1]);
            if (j < i + band && p[j] + 60 < c) c = p[j] + 60;
            if (q[j - 1] + 60 < c) c = q[j - 1] + 60;
            q[j] = c;
        }
        if (hi < m) q[hi + 1] = 1 << 28;
        t = p; p = q; q = t;
    }
    return p[m] ? p[m] : 1;                             /* lined up alike, and yet some byte differs */
}
