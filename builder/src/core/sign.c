/* sign.c: the player's own key for the Android app, and what signing with it takes: SHA-256
 * (FIPS 180-4), ECDSA on the curve P-256 (FIPS 186-4, SEC 1), and the certificate that carries the
 * public key (X.509, signed by itself), as Android asks of every app.
 *
 * Android takes a new build over an earlier one only when both have the same key, and the game's
 * saves stay only then. So the key is made once, at the first Android build, from the system's random
 * bytes, and kept in the builder's own folder (rb_config_dir), readable by this user alone.
 *
 * The arithmetic is plain and slow (some milliseconds a signature), which is all one signature a
 * build needs. It is not made to hide its timing: nobody else is there to measure it. */
#include <stdlib.h>
#include <string.h>
#include "rb_int.h"

/* ---- SHA-256 ---------------------------------------------------------------------------- */
static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))

static void sha_block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64], s[8], t, u;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (; i < 64; i++)
        w[i] = w[i - 16] + w[i - 7] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) +
               (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(s, h, sizeof s);
    for (i = 0; i < 64; i++) {
        t = s[7] + (ROR(s[4], 6) ^ ROR(s[4], 11) ^ ROR(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
        u = (ROR(s[0], 2) ^ ROR(s[0], 13) ^ ROR(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof *s);
        s[4] += t;
        s[0] = t + u;
    }
    for (i = 0; i < 8; i++)
        h[i] += s[i];
}

void rb_sha256_init(rb_sha256 *s)
{
    static const uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(s->h, h, sizeof h);
    s->len = 0;
}

void rb_sha256_update(rb_sha256 *s, const void *d, size_t n)
{
    const uint8_t *p = d;
    size_t have = (size_t)(s->len & 63);
    s->len += n;
    if (have) {
        size_t k = 64 - have < n ? 64 - have : n;
        memcpy(s->buf + have, p, k);
        p += k;
        n -= k;
        if (have + k < 64)
            return;
        sha_block(s->h, s->buf);
    }
    for (; n >= 64; p += 64, n -= 64)
        sha_block(s->h, p);
    if (n)
        memcpy(s->buf, p, n);
}

void rb_sha256_final(rb_sha256 *s, uint8_t out[32])
{
    uint64_t bits = s->len * 8;
    uint8_t pad[72] = { 0x80 };
    size_t n = 64 - (size_t)((s->len + 8) & 63);
    int i;
    for (i = 0; i < 8; i++)
        pad[n + (size_t)i] = (uint8_t)(bits >> (56 - 8 * i));
    rb_sha256_update(s, pad, n + 8);
    for (i = 0; i < 32; i++)
        out[i] = (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4)));
}

/* ---- numbers of 256 bits, the lowest word first, modulo the curve's two primes ------------ */
typedef uint32_t num[8];
static const num P = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0, 0, 1, 0xFFFFFFFF };                    /* the field */
static const num N = { 0xFC632551, 0xF3B9CAC2, 0xA7179E84, 0xBCE6FAAD, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0xFFFFFFFF };  /* the points */
static const num GX = { 0xD898C296, 0xF4A13945, 0x2DEB33A0, 0x77037D81, 0x63A440F2, 0xF8BCE6E5, 0xE12C4247, 0x6B17D1F2 };
static const num GY = { 0x37BF51F5, 0xCBB64068, 0x6B315ECE, 0x2BCE3357, 0x7C0F9E16, 0x8EE7EB4A, 0xFE1A7F9B, 0x4FE342E2 };

static void n_get(num r, const uint8_t b[32])
{
    int i;
    for (i = 0; i < 8; i++)
        r[7 - i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
}

static void n_put(uint8_t b[32], const num a)
{
    int i;
    for (i = 0; i < 32; i++)
        b[i] = (uint8_t)(a[7 - i / 4] >> (24 - 8 * (i % 4)));
}

static int n_zero(const num a)
{
    uint32_t v = 0;
    int i;
    for (i = 0; i < 8; i++)
        v |= a[i];
    return v == 0;
}

static int n_cmp(const num a, const num b)
{
    int i;
    for (i = 7; i >= 0; i--)
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return 0;
}

static uint32_t n_add(num r, const num a, const num b)       /* the carry */
{
    uint64_t c = 0;
    int i;
    for (i = 0; i < 8; i++) {
        c += (uint64_t)a[i] + b[i];
        r[i] = (uint32_t)c;
        c >>= 32;
    }
    return (uint32_t)c;
}

static uint32_t n_sub(num r, const num a, const num b)       /* the borrow */
{
    uint64_t c = 0;
    int i;
    for (i = 0; i < 8; i++) {
        c = (uint64_t)a[i] - b[i] - c;
        r[i] = (uint32_t)c;
        c = c >> 63;
    }
    return (uint32_t)c;
}

static void m_add(num r, const num a, const num b, const num m)
{
    if (n_add(r, a, b) || n_cmp(r, m) >= 0)
        n_sub(r, r, m);
}

static void m_sub(num r, const num a, const num b, const num m)
{
    if (n_sub(r, a, b))
        n_add(r, r, m);
}

static void m_mul(num r, const num a, const num b, const num m)
{
    uint32_t w[16] = { 0 };
    num t = { 0 };
    int i, j;
    for (i = 0; i < 8; i++) {
        uint64_t c = 0;
        for (j = 0; j < 8; j++) {
            c += (uint64_t)a[i] * b[j] + w[i + j];
            w[i + j] = (uint32_t)c;
            c >>= 32;
        }
        w[i + 8] = (uint32_t)c;
    }
    for (i = 511; i >= 0; i--) {                    /* what is left of a long division */
        uint32_t top = t[7] >> 31;
        for (j = 7; j > 0; j--)
            t[j] = t[j] << 1 | t[j - 1] >> 31;
        t[0] = t[0] << 1 | (w[i / 32] >> (i % 32) & 1);
        if (top || n_cmp(t, m) >= 0)
            n_sub(t, t, m);
    }
    memcpy(r, t, sizeof t);
}

static void m_inv(num r, const num a, const num m)          /* a to the power m - 2 (Fermat) */
{
    static const num two = { 2 };
    num e, x = { 1 }, b;
    int i;
    memcpy(b, a, sizeof b);
    n_sub(e, m, two);
    for (i = 0; i < 256; i++) {
        if (e[i / 32] >> (i % 32) & 1)
            m_mul(x, x, b, m);
        m_mul(b, b, b, m);
    }
    memcpy(r, x, sizeof x);
}

/* ---- points of the curve (x / z^2, y / z^3; z 0: none) ------------------------------------- */
typedef struct pt { num x, y, z; } pt;

static void p_dbl(pt *r, const pt *a)
{
    num d, g, b, al, t, u;
    pt q;
    if (n_zero(a->z)) {
        *r = *a;
        return;
    }
    m_mul(d, a->z, a->z, P);
    m_mul(g, a->y, a->y, P);
    m_mul(b, a->x, g, P);
    m_sub(t, a->x, d, P);
    m_add(u, a->x, d, P);
    m_mul(t, t, u, P);
    m_add(al, t, t, P);
    m_add(al, al, t, P);
    m_add(t, b, b, P);
    m_add(t, t, t, P);              /* 4b */
    m_add(u, t, t, P);              /* 8b */
    m_mul(q.x, al, al, P);
    m_sub(q.x, q.x, u, P);
    m_mul(q.z, a->y, a->z, P);
    m_add(q.z, q.z, q.z, P);
    m_sub(t, t, q.x, P);
    m_mul(t, al, t, P);
    m_mul(g, g, g, P);
    m_add(g, g, g, P);
    m_add(g, g, g, P);
    m_add(g, g, g, P);              /* 8g^2 */
    m_sub(q.y, t, g, P);
    *r = q;
}

static void p_add(pt *r, const pt *a, const pt *b)
{
    num z1, z2, u1, u2, s1, s2, h, k, t, h2, h3;
    pt q;
    if (n_zero(a->z)) {
        *r = *b;
        return;
    }
    if (n_zero(b->z)) {
        *r = *a;
        return;
    }
    m_mul(z1, a->z, a->z, P);
    m_mul(z2, b->z, b->z, P);
    m_mul(u1, a->x, z2, P);
    m_mul(u2, b->x, z1, P);
    m_mul(s1, a->y, z2, P);
    m_mul(s1, s1, b->z, P);
    m_mul(s2, b->y, z1, P);
    m_mul(s2, s2, a->z, P);
    m_sub(h, u2, u1, P);
    m_sub(k, s2, s1, P);
    if (n_zero(h)) {
        if (n_zero(k))
            p_dbl(r, a);
        else
            memset(r, 0, sizeof *r);
        return;
    }
    m_mul(h2, h, h, P);
    m_mul(h3, h2, h, P);
    m_mul(u1, u1, h2, P);
    m_mul(q.x, k, k, P);
    m_sub(q.x, q.x, h3, P);
    m_sub(q.x, q.x, u1, P);
    m_sub(q.x, q.x, u1, P);
    m_sub(t, u1, q.x, P);
    m_mul(t, t, k, P);
    m_mul(s1, s1, h3, P);
    m_sub(q.y, t, s1, P);
    m_mul(q.z, a->z, b->z, P);
    m_mul(q.z, q.z, h, P);
    *r = q;
}

static void p_mul(pt *r, const num k, const pt *a)
{
    pt q;
    int i;
    memset(&q, 0, sizeof q);
    for (i = 255; i >= 0; i--) {
        p_dbl(&q, &q);
        if (k[i / 32] >> (i % 32) & 1)
            p_add(&q, &q, a);
    }
    *r = q;
}

static void p_affine(num x, num y, const pt *a)
{
    num i, i2;
    m_inv(i, a->z, P);
    m_mul(i2, i, i, P);
    m_mul(x, a->x, i2, P);
    m_mul(i2, i2, i, P);
    m_mul(y, a->y, i2, P);
}

static void base_point(pt *g)
{
    memset(g, 0, sizeof *g);
    memcpy(g->x, GX, sizeof GX);
    memcpy(g->y, GY, sizeof GY);
    g->z[0] = 1;
}

/* a number from 1 to N - 1 */
static int n_random(num k)
{
    uint8_t b[32];
    int tries;
    for (tries = 0; tries < 100; tries++) {
        if (!rb_random(b, sizeof b))
            return 0;
        n_get(k, b);
        if (!n_zero(k) && n_cmp(k, N) < 0)
            return 1;
    }
    return 0;
}

/* ---- DER -------------------------------------------------------------------------------------- */
/* a value of n bytes with its tag and length before it; returns how many it is then */
static size_t der(uint8_t *out, uint8_t tag, const void *v, size_t n)
{
    size_t h = n < 0x80 ? 2 : n < 0x100 ? 3 : 4;
    memmove(out + h, v, n);
    out[0] = tag;
    if (n < 0x80) {
        out[1] = (uint8_t)n;
    } else if (n < 0x100) {
        out[1] = 0x81;
        out[2] = (uint8_t)n;
    } else {
        out[1] = 0x82;
        out[2] = (uint8_t)(n >> 8);
        out[3] = (uint8_t)n;
    }
    return h + n;
}

static size_t der_int(uint8_t *out, const uint8_t *b, size_t n)
{
    uint8_t t[40] = { 0 };
    while (n > 1 && !*b)
        b++, n--;
    memcpy(t + 1, b, n);
    return *b & 0x80 ? der(out, 0x02, t, n + 1) : der(out, 0x02, b, n);
}

/* ---- the signature ---------------------------------------------------------------------------- */
/* whether (r, s) is the signature of e by the key whose public point is q */
static int verify(const num r, const num s, const num e, const pt *q)
{
    num w, u, v, x, y;
    pt g, a, b;
    base_point(&g);
    m_inv(w, s, N);
    m_mul(u, e, w, N);
    m_mul(v, r, w, N);
    p_mul(&a, u, &g);
    p_mul(&b, v, q);
    p_add(&a, &a, &b);
    if (n_zero(a.z))
        return 0;
    p_affine(x, y, &a);
    if (n_cmp(x, N) >= 0)
        n_sub(x, x, N);
    return n_cmp(x, r) == 0;
}

size_t rb_key_sign(const rb_key *key, const uint8_t hash[32], uint8_t out[72])
{
    num d, e, k, r, s, y, t;
    pt g, q;
    uint8_t b[32], v[72];
    size_t n;
    int tries;
    n_get(d, key->d);
    n_get(e, hash);
    if (n_cmp(e, N) >= 0)
        n_sub(e, e, N);
    base_point(&g);
    for (tries = 0; tries < 100; tries++) {
        if (!n_random(k))
            return 0;
        p_mul(&q, k, &g);
        p_affine(r, y, &q);
        if (n_cmp(r, N) >= 0)
            n_sub(r, r, N);
        if (n_zero(r))
            continue;
        m_mul(t, r, d, N);
        m_add(t, t, e, N);
        m_inv(s, k, N);
        m_mul(s, s, t, N);
        if (!n_zero(s))
            break;
    }
    p_mul(&q, d, &g);
    if (tries == 100 || !verify(r, s, e, &q))
        return 0;
    n_put(b, r);
    n = der_int(v, b, 32);
    n_put(b, s);
    n += der_int(v + n, b, 32);
    return der(out, 0x30, v, n);
}

/* ---- the key and its certificate ------------------------------------------------------------- */
#define KEY_FILE "android-signing.key"
static const char KEY_MAGIC[8] = { 'D', 'K', 'R', 'K', 'E', 'Y', '1', '\n' };   /* then d, the certificate */

/* what stands before the point in a P-256 public key's SubjectPublicKeyInfo */
static const uint8_t SPKI[27] = { 0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01, 0x06, 0x08, 0x2A,
                                  0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00, 0x04 };
static const uint8_t ECDSA_SHA256[12] = { 0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02 };

static void public_key(rb_key *k)
{
    num d, x, y;
    pt q;
    n_get(d, k->d);
    base_point(&q);
    p_mul(&q, d, &q);
    p_affine(x, y, &q);
    memcpy(k->spki, SPKI, sizeof SPKI);
    n_put(k->spki + 27, x);
    n_put(k->spki + 59, y);
}

static int make_cert(rb_key *k)
{
    static const uint8_t cn[5] = { 0x06, 0x03, 0x55, 0x04, 0x03 };      /* commonName */
    static const char from[] = "200101000000Z", to[] = "491231235959Z";
    uint8_t name[96], v[96], tbs[400], body[512], serial[8], hash[32], sig[73];
    size_t nn, n, t = 0, b;
    rb_sha256 s;
    memcpy(v, cn, sizeof cn);
    n = sizeof cn + der(v + sizeof cn, 0x0C, RB_BUILDER, strlen(RB_BUILDER));
    nn = der(name, 0x30, v, n);
    nn = der(name, 0x31, name, nn);
    nn = der(name, 0x30, name, nn);
    if (!rb_random(serial, sizeof serial))
        return 0;
    serial[0] = (uint8_t)((serial[0] & 0x3F) | 0x40);
    t += der_int(tbs, serial, sizeof serial);
    memcpy(tbs + t, ECDSA_SHA256, sizeof ECDSA_SHA256);
    t += sizeof ECDSA_SHA256;
    memcpy(tbs + t, name, nn);                          /* the issuer */
    t += nn;
    n = der(v, 0x17, from, 13);
    n += der(v + n, 0x17, to, 13);
    t += der(tbs + t, 0x30, v, n);
    memcpy(tbs + t, name, nn);                          /* whose it is: the same */
    t += nn;
    memcpy(tbs + t, k->spki, sizeof k->spki);
    t += sizeof k->spki;
    b = der(body, 0x30, tbs, t);
    rb_sha256_init(&s);
    rb_sha256_update(&s, body, b);
    rb_sha256_final(&s, hash);
    memcpy(body + b, ECDSA_SHA256, sizeof ECDSA_SHA256);
    b += sizeof ECDSA_SHA256;
    sig[0] = 0;                                         /* (a bit string: no bits left over) */
    if (!(n = rb_key_sign(k, hash, sig + 1)))
        return 0;
    b += der(body + b, 0x03, sig, n + 1);
    k->cert_n = der(k->cert, 0x30, body, b);
    return 1;
}

int rb_key_get(rb_key *k, char *err, size_t errlen)
{
    char dir[2048], path[2048];
    uint8_t *f, file[8 + 32 + sizeof k->cert];
    size_t n = 0;
    num d;
    memset(k, 0, sizeof *k);
    if (!rb_config_dir(dir, sizeof dir)) {
        rb_err(err, errlen, "cannot make the folder the Android signing key is kept in");
        return 0;
    }
    rb_join(path, sizeof path, dir, KEY_FILE);
    if (rb_exists(path)) {
        size_t i;
        f = rb_read_file(path, &n);
        if (f && n > 40 && n <= sizeof file && !memcmp(f, KEY_MAGIC, 8)) {
            memcpy(k->d, f + 8, 32);
            k->cert_n = n - 40;
            memcpy(k->cert, f + 40, k->cert_n);
            n_get(d, k->d);
            if (!n_zero(d) && n_cmp(d, N) < 0) {
                public_key(k);
                for (i = 0; i + sizeof k->spki <= k->cert_n; i++)
                    if (!memcmp(k->cert + i, k->spki, sizeof k->spki)) {
                        free(f);
                        return 1;
                    }
            }
        }
        free(f);
        /* (never replaced on its own: a new key means the game on the phone cannot be updated) */
        rb_err(err, errlen, "the Android signing key at %s is damaged. Put a good copy back, or delete it to have a new one "
                            "made: the game must then be removed from the phone, with its saves, before it is installed again", path);
        return 0;
    }
    if (!n_random(d)) {
        rb_err(err, errlen, "the system gave no random numbers to make a signing key from");
        return 0;
    }
    n_put(k->d, d);
    public_key(k);
    if (!make_cert(k)) {
        rb_err(err, errlen, "cannot make the Android signing key");
        return 0;
    }
    memcpy(file, KEY_MAGIC, 8);
    memcpy(file + 8, k->d, 32);
    memcpy(file + 40, k->cert, k->cert_n);
    if (!rb_write_private(path, file, 40 + k->cert_n)) {
        if (rb_exists(path))                            /* (another build made one just now: that one is the key) */
            return rb_key_get(k, err, errlen);
        rb_err(err, errlen, "cannot keep the Android signing key at %s", path);
        return 0;
    }
    return 1;
}
