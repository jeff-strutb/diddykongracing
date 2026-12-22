/* apk.c: the Android app, from the one the builder ships without its data. An .apk is a zip, and
 * the system maps the game's library and its data from it as they lie there. So nothing that is in
 * it moves: the data is put behind the last file, stored as it is, a new directory after that, and
 * between the two the signature (APK Signature Scheme v2, all that Android 8 and later ask for). */
#include <stdlib.h>
#include <string.h>
#include "rb_int.h"

#define DATA_NAME "assets/dkrdata.bin"
#define ALIGN 4096u                 /* where the data starts in the file: a page, to be mapped */
#define CHUNK 0x100000u             /* the scheme hashes the file in pieces of 1 MB */
#define ALG_ECDSA_SHA256 0x0201u
#define V2_ID 0x7109871Au
static const char MAGIC[17] = "APK Sig Block 42";

typedef struct buf { uint8_t *p; size_t n, cap; int bad; } buf;

static void put(buf *b, const void *p, size_t n)
{
    if (b->bad)
        return;
    if (b->n + n > b->cap) {
        size_t c = (b->n + n) * 5 / 4 + 256;
        uint8_t *q = realloc(b->p, c);
        if (!q) {
            b->bad = 1;
            return;
        }
        b->p = q;
        b->cap = c;
    }
    if (n)
        memcpy(b->p + b->n, p, n);
    b->n += n;
}
static void put16(buf *b, uint32_t v) { uint8_t c[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; put(b, c, 2); }
static void put32(buf *b, uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }
static void put64(buf *b, uint64_t v) { put32(b, (uint32_t)v); put32(b, (uint32_t)(v >> 32)); }
/* its length, then it */
static void put_lp(buf *b, const void *p, size_t n) { put32(b, (uint32_t)n); put(b, p, n); }
static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return get16(p) | get16(p + 2) << 16; }
static void set32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t t[256], c, i;
    int k;
    for (i = 0; i < 256; i++) {
        for (c = i, k = 0; k < 8; k++)
            c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
        t[i] = c;
    }
    for (c = 0xFFFFFFFFu; n; n--)
        c = t[(c ^ *p++) & 0xFF] ^ c >> 8;
    return ~c;
}

/* a file stored behind what is in the zip, starting at a multiple of `align`; its line of the directory */
static void add(buf *zip, buf *dir, const char *name, const uint8_t *p, size_t n, uint32_t align)
{
    uint32_t at = (uint32_t)zip->n, crc = crc32_of(p, n), len = (uint32_t)strlen(name), pad;
    static const uint8_t zero[ALIGN] = { 0 };
    pad = (align - (at + 30 + len + 6) % align) % align;    /* (an extra field as zipalign makes them: 6 bytes and zeros) */
    put32(zip, 0x04034B50);
    put16(zip, 10);
    put16(zip, 0);
    put16(zip, 0);                                          /* stored */
    put32(zip, 0x5A210000);                                 /* 2025-01-01 0:00: the same input makes the same file */
    put32(zip, crc);
    put32(zip, (uint32_t)n);
    put32(zip, (uint32_t)n);
    put16(zip, len);
    put16(zip, 6 + pad);
    put(zip, name, len);
    put16(zip, 0xD935);
    put16(zip, 2 + pad);
    put16(zip, align);
    put(zip, zero, pad);
    put(zip, p, n);
    put32(dir, 0x02014B50);
    put16(dir, 10);
    put16(dir, 10);
    put16(dir, 0);
    put16(dir, 0);
    put32(dir, 0x5A210000);
    put32(dir, crc);
    put32(dir, (uint32_t)n);
    put32(dir, (uint32_t)n);
    put16(dir, len);
    put16(dir, 0);
    put16(dir, 0);
    put16(dir, 0);
    put16(dir, 0);
    put32(dir, 0);
    put32(dir, at);
    put(dir, name, len);
}

/* the scheme's hash of the file: of each part (the files, the directory, the zip's end) in pieces
 * of 1 MB, then of those hashes */
static void digest(const buf part[3], uint8_t out[32])
{
    rb_sha256 all, s;
    uint8_t h[5], d[32];
    uint32_t count = 0;
    size_t at;
    int i;
    for (i = 0; i < 3; i++)
        count += (uint32_t)((part[i].n + CHUNK - 1) / CHUNK);
    rb_sha256_init(&all);
    h[0] = 0x5A;
    set32(h + 1, count);
    rb_sha256_update(&all, h, 5);
    for (i = 0; i < 3; i++)
        for (at = 0; at < part[i].n; at += CHUNK) {
            size_t n = part[i].n - at < CHUNK ? part[i].n - at : CHUNK;
            rb_sha256_init(&s);
            h[0] = 0xA5;
            set32(h + 1, (uint32_t)n);
            rb_sha256_update(&s, h, 5);
            rb_sha256_update(&s, part[i].p + at, n);
            rb_sha256_final(&s, d);
            rb_sha256_update(&all, d, 32);
        }
    rb_sha256_final(&all, out);
}

/* the block that holds the signature; 1 when it is made */
static int signing_block(const buf part[3], const rb_key *key, buf *out)
{
    buf a = { 0 }, data = { 0 }, signer = { 0 };
    uint8_t d[32], sig[72];
    rb_sha256 s;
    size_t n = 0;
    int ok;
    digest(part, d);
    /* what is signed: the hash, the certificate, and no further attributes */
    put32(&data, 4 + 4 + 4 + 32);
    put32(&data, 4 + 4 + 32);
    put32(&data, ALG_ECDSA_SHA256);
    put_lp(&data, d, 32);
    put32(&data, (uint32_t)(4 + key->cert_n));
    put_lp(&data, key->cert, key->cert_n);
    put32(&data, 0);
    if (!data.bad) {
        rb_sha256_init(&s);
        rb_sha256_update(&s, data.p, data.n);
        rb_sha256_final(&s, d);
        n = rb_key_sign(key, d, sig);
    }
    /* the one signer: that, its signature, its public key */
    put_lp(&signer, data.p, data.n);
    put32(&signer, (uint32_t)(4 + 4 + 4 + n));
    put32(&signer, (uint32_t)(4 + 4 + n));
    put32(&signer, ALG_ECDSA_SHA256);
    put_lp(&signer, sig, n);
    put_lp(&signer, key->spki, sizeof key->spki);
    put32(&a, (uint32_t)(4 + signer.n));
    put_lp(&a, signer.p, signer.n);
    /* the block: its size (but for these 8 bytes), the scheme's entry, its size again, its name */
    put64(out, 8 + 4 + a.n + 8 + 16);
    put64(out, 4 + a.n);
    put32(out, V2_ID);
    put(out, a.p, a.n);
    put64(out, 8 + 4 + a.n + 8 + 16);
    put(out, MAGIC, 16);
    ok = n && !a.bad && !data.bad && !signer.bad && !out->bad;
    free(a.p);
    free(data.p);
    free(signer.p);
    return ok;
}

int rb_apk_make(const char *base, const char *data, const char *out, char *err, size_t errlen)
{
    static const char mark[] = RB_VERSION "\n";
    buf zip = { 0 }, dir = { 0 }, end = { 0 }, block = { 0 }, part[3];
    rb_key key;
    uint8_t *b, *d = NULL;
    size_t bn = 0, dn = 0, e, cd, cdn, files;
    uint32_t count;
    FILE *f;
    int ok = 0;
    if (!rb_key_get(&key, err, errlen))
        return 0;
    b = rb_read_file(base, &bn);
    d = rb_read_file(data, &dn);
    if (!b || !d) {
        rb_err(err, errlen, "cannot read %s", b ? data : base);
        goto done;
    }
    /* the zip's end (it has no comment), its directory, and where the files stop: at an earlier
     * signature's block when there is one */
    e = bn >= 22 ? bn - 22 : 0;
    if (bn < 22 || get32(b + e) != 0x06054B50)
        goto damaged;
    count = get16(b + e + 10);
    cdn = get32(b + e + 12);
    cd = files = get32(b + e + 16);
    if (cd + cdn != e || count > 0xFFFD)
        goto damaged;
    if (cd >= 32 && !memcmp(b + cd - 16, MAGIC, 16)) {
        uint64_t size = get32(b + cd - 24) | (uint64_t)get32(b + cd - 20) << 32;
        if (size + 8 > cd)
            goto damaged;
        files = cd - (size_t)size - 8;
    }
    if ((uint64_t)files + dn + cdn > 0x7FFFFFFFu)
        goto damaged;
    put(&zip, b, files);
    put(&dir, b + cd, cdn);
    add(&zip, &dir, RB_APK_MARKER, (const uint8_t *)mark, sizeof mark - 1, 4);
    add(&zip, &dir, DATA_NAME, d, dn, ALIGN);
    put32(&end, 0x06054B50);
    put32(&end, 0);
    put16(&end, count + 2);
    put16(&end, count + 2);
    put32(&end, (uint32_t)dir.n);
    put32(&end, (uint32_t)zip.n);           /* (hashed as if the directory came right behind the files) */
    put16(&end, 0);
    if (zip.bad || dir.bad || end.bad) {
        rb_err(err, errlen, "out of memory");
        goto done;
    }
    part[0] = zip;
    part[1] = dir;
    part[2] = end;
    if (!signing_block(part, &key, &block)) {
        rb_err(err, errlen, "signing the Android app failed");
        goto done;
    }
    set32(end.p + 16, (uint32_t)(zip.n + block.n));
    if ((f = rb_fopen(out, "wb")) != NULL) {
        ok = fwrite(zip.p, 1, zip.n, f) == zip.n && fwrite(block.p, 1, block.n, f) == block.n &&
             fwrite(dir.p, 1, dir.n, f) == dir.n && fwrite(end.p, 1, end.n, f) == end.n;
        ok = fclose(f) == 0 && ok;
    }
    if (!ok)
        rb_err(err, errlen, "cannot write %s", out);
    goto done;
damaged:
    rb_err(err, errlen, "the builder's copy of the Android app is damaged; download the builder again");
done:
    memset(&key, 0, sizeof key);
    free(b);
    free(d);
    free(zip.p);
    free(dir.p);
    free(end.p);
    free(block.p);
    return ok;
}
