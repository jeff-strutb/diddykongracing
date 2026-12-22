/* png.c: a frame to a PNG file, with no library, so any renderer on any OS can write its
 * shots. Each row has the filter that leaves the smallest numbers; the rows are then one
 * deflate block with the fixed codes, repeats looked for at a few earlier places only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"

static uint32_t s_crc[256];

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
    size_t i;
    if (!s_crc[1]) {
        uint32_t k, b;
        for (k = 0; k < 256; k++) {
            uint32_t v = k;
            for (b = 0; b < 8; b++)
                v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            s_crc[k] = v;
        }
    }
    for (i = 0; i < n; i++)
        c = s_crc[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c;
}

static void be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n)
{
    uint8_t h[8];
    uint32_t c;
    be32(h, n);
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n)
        fwrite(data, 1, n, f);
    c = crc(0xFFFFFFFFu, (const uint8_t *)type, 4);
    c = crc(c, data, n) ^ 0xFFFFFFFFu;
    be32(h, c);
    fwrite(h, 1, 4, f);
}

/* ---- deflate ------------------------------------------------------------------------ */
typedef struct Bits {
    uint8_t *p;
    size_t at;
    uint32_t held;
    int n;                                          /* bits held, under 8 between calls */
} Bits;

static void put(Bits *b, uint32_t v, int n)         /* n up to 16, the lowest first */
{
    b->held |= v << b->n;
    b->n += n;
    while (b->n >= 8) {
        b->p[b->at++] = (uint8_t)b->held;
        b->held >>= 8;
        b->n -= 8;
    }
}

static void put_code(Bits *b, uint32_t v, int n)    /* a Huffman code: the highest first */
{
    uint32_t r = 0;
    int i;
    for (i = 0; i < n; i++)
        r |= (v >> i & 1) << (n - 1 - i);
    put(b, r, n);
}

static void put_symbol(Bits *b, int s)              /* the fixed code of a byte, the end or a length */
{
    if (s < 144)
        put_code(b, 0x30 + (uint32_t)s, 8);
    else if (s < 256)
        put_code(b, 0x190 + (uint32_t)s - 144, 9);
    else if (s < 280)
        put_code(b, (uint32_t)s - 256, 7);
    else
        put_code(b, 0xC0 + (uint32_t)s - 280, 8);
}

static void put_repeat(Bits *b, int length, int back)
{
    static const uint16_t k_len[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67,
                                        83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint8_t k_len_bits[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4,
                                            5, 5, 5, 5, 0 };
    int i = 28, bits;
    while (k_len[i] > length)
        i--;
    put_symbol(b, 257 + i);
    put(b, (uint32_t)(length - k_len[i]), k_len_bits[i]);
    /* distances: two codes for each power of two from 4 on */
    back--;
    if (back < 4) {
        put_code(b, (uint32_t)back, 5);
        return;
    }
    for (bits = 1; back >> (bits + 2); bits++)
        ;
    put_code(b, (uint32_t)(2 * bits + (back >> bits)), 5);
    put(b, (uint32_t)back & ((1u << bits) - 1), bits);
}

#define WINDOW 32768
#define HASHES 32768
#define TRIES 8                                     /* earlier places looked at */
#define LONGEST 258

/* n bytes to out, which has room for n * 9 / 8 + 16; gives the size, 0 without memory */
static size_t deflate(const uint8_t *in, size_t n, uint8_t *out)
{
    int32_t *head = (int32_t *)malloc(HASHES * sizeof *head), *prev = (int32_t *)malloc(WINDOW * sizeof *prev);
    Bits b = { out, 0, 0, 0 };
    size_t i = 0;
    if (!head || !prev) {
        free(head);
        free(prev);
        return 0;
    }
    memset(head, 0xFF, HASHES * sizeof *head);
    put(&b, 1, 1);                                  /* the last block */
    put(&b, 1, 2);                                  /* the fixed codes */
    while (i < n) {
        size_t best = 0, from = 0, step, most = n - i < LONGEST ? n - i : LONGEST;
        if (most >= 3) {
            uint32_t h = (((uint32_t)in[i] << 16 | (uint32_t)in[i + 1] << 8 | in[i + 2]) * 2654435761u) >> 17;
            int32_t at = head[h];
            int t;
            for (t = 0; t < TRIES && at >= 0 && i - (size_t)at <= WINDOW; t++) {
                size_t l = 0;
                int32_t before = prev[at & (WINDOW - 1)];
                while (l < most && in[(size_t)at + l] == in[i + l])
                    l++;
                if (l > best) {
                    best = l;
                    from = (size_t)at;
                    if (l == most)
                        break;
                }
                if (before >= at)                   /* its place was taken by a later one */
                    break;
                at = before;
            }
        }
        if (best >= 3)
            put_repeat(&b, (int)best, (int)(i - from));
        else
            put_symbol(&b, in[i]);
        for (step = best >= 3 ? best : 1; step > 0; step--, i++)
            if (n - i >= 3) {
                uint32_t h = (((uint32_t)in[i] << 16 | (uint32_t)in[i + 1] << 8 | in[i + 2]) * 2654435761u) >> 17;
                prev[i & (WINDOW - 1)] = head[h];
                head[h] = (int32_t)i;
            }
    }
    put_symbol(&b, 256);
    if (b.n)
        put(&b, 0, 8 - b.n);
    free(head);
    free(prev);
    return b.at;
}

/* ---- the picture --------------------------------------------------------------------- */
static uint8_t foretold(int filter, int left, int up, int corner)
{
    int p = left + up - corner, a = abs(p - left), b = abs(p - up), c = abs(p - corner);
    switch (filter) {
    case 1: return (uint8_t)left;
    case 2: return (uint8_t)up;
    case 3: return (uint8_t)((left + up) / 2);
    case 4: return (uint8_t)(a <= b && a <= c ? left : b <= c ? up : corner);
    default: return 0;
    }
}

/* the row of n bytes at o + 1, o its filter's number, from its colours and those above it */
static void filter_row(uint8_t *o, const uint8_t *row, const uint8_t *above, size_t n)
{
    size_t i, sum, least = (size_t)-1;
    int f, best = 0;
    for (f = 0; f < 6; f++) {                       /* the last time round: the best one, to stay */
        int filter = f < 5 ? f : best;
        for (i = 0, sum = 0; i < n; i++) {
            uint8_t v = (uint8_t)(row[i] - foretold(filter, i < 3 ? 0 : row[i - 3], above[i], i < 3 ? 0 : above[i - 3]));
            o[i + 1] = v;
            sum += v < 128 ? v : 256u - v;
        }
        if (sum < least) {
            least = sum;
            best = filter;
        }
    }
    o[0] = (uint8_t)best;
}

int png_write(const char *path, const uint8_t *px, int w, int h, int stride, int order)
{
    size_t row = (size_t)w * 3, raw_n = (row + 1) * (size_t)h, i, at;
    uint8_t *raw = (uint8_t *)malloc(raw_n), *z = (uint8_t *)malloc(2 + raw_n + raw_n / 8 + 16 + 4), ihdr[13];
    uint8_t *rows = (uint8_t *)calloc(2, row), *now = rows, *above = rows ? rows + row : NULL;
    uint32_t a = 1, b = 0;
    FILE *f;
    int x, y;
    if (!raw || !z || !rows) {
        free(raw);
        free(z);
        free(rows);
        return 0;
    }
    for (y = 0; y < h; y++) {
        const uint8_t *s = px + (size_t)stride * (size_t)y;
        uint8_t *o = now, *t;
        for (x = 0; x < w; x++, s += 4) {
            *o++ = s[order == PNG_BGRA ? 2 : 0];
            *o++ = s[1];
            *o++ = s[order == PNG_BGRA ? 0 : 2];
        }
        filter_row(raw + (row + 1) * (size_t)y, now, above, row);
        t = now;
        now = above;
        above = t;
    }
    free(rows);
    z[0] = 0x78;
    z[1] = 0x01;
    at = deflate(raw, raw_n, z + 2);
    if (!at) {
        free(raw);
        free(z);
        return 0;
    }
    at += 2;
    for (i = 0; i < raw_n; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
    be32(z + at, b << 16 | a);
    at += 4;
    f = fopen(path, "wb");
    if (f) {
        static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
        fwrite(sig, 1, 8, f);
        be32(ihdr, (uint32_t)w);
        be32(ihdr + 4, (uint32_t)h);
        ihdr[8] = 8;                                /* bit depth */
        ihdr[9] = 2;                                /* RGB */
        ihdr[10] = ihdr[11] = ihdr[12] = 0;
        chunk(f, "IHDR", ihdr, 13);
        chunk(f, "IDAT", z, (uint32_t)at);
        chunk(f, "IEND", NULL, 0);
        fclose(f);
    }
    free(raw);
    free(z);
    return f != NULL;
}
