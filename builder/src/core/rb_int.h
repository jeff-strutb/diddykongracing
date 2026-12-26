/* rb_int.h: what the core's files share. */
#ifndef RB_INT_H
#define RB_INT_H

#include <stdio.h>
#include "rb.h"

#ifdef _WIN32
#define RB_SEP '\\'
#else
#define RB_SEP '/'
#endif

#ifndef RB_VERSION
#define RB_VERSION "0.0"
#endif

/* ---- files (util.c): UTF-8 paths on every system ---------------------------------- */
FILE    *rb_fopen(const char *path, const char *mode);
uint64_t rb_file_size(const char *path);              /* 0 when missing */
int      rb_is_dir(const char *path);
int      rb_exists(const char *path);
int      rb_mkdirs(const char *path);                 /* mkdir -p; 1 on success */
int      rb_rmtree(const char *path);                 /* rm -rf; 1 on success */
int      rb_rename(const char *from, const char *to);
int      rb_write_file(const char *path, const void *p, size_t n);
int      rb_write_private(const char *path, const void *p, size_t n);   /* a new file only this user can read, there whole or
                                                       * not at all; 0 also when there is one already */
void    *rb_read_file(const char *path, size_t *n);   /* malloc'd; NULL when unreadable */
void     rb_join(char *out, size_t n, const char *a, const char *b);
void     rb_dirname(char *out, size_t n, const char *path);
int      rb_set_exec(const char *path);               /* chmod 755 (POSIX) */
int      rb_copy_file(const char *from, const char *to);
int      rb_copy_tree(const char *from, const char *to);   /* cp -R of a folder, or a file */
/* where the builder keeps what is its own (the Android signing key), made when it is not there */
int      rb_config_dir(char *out, size_t n);
int      rb_random(uint8_t *p, size_t n);             /* the system's random bytes; 1 on success */
/* a program run to its end: exe with argv (NULL-ended, argv[0] the exe's name) in the folder cwd (NULL: ours),
 * `NAME=value` strings of env (NULL-ended, or NULL) added to its environment, what it printed (both streams;
 * the last n-1 bytes) in out; its exit status, -1 when it could not run or did not exit */
int      rb_run(const char *exe, const char *const argv[], const char *cwd, const char *const env[], char *out, size_t n);

/* ---- the Android app (apk.c) ------------------------------------------------------- */
/* the marker's name in the .apk */
#define RB_APK_MARKER "assets/dkr-builder.txt"
/* base (the app without its data) with the data as assets/dkrdata.bin and the marker, signed with
 * this player's own key (sign.c), written to out; 1, or 0 with the reason in err */
int rb_apk_make(const char *base, const char *data, const char *out, char *err, size_t errlen);

/* ---- signing (sign.c): SHA-256, and ECDSA on the curve P-256 ------------------------- */
typedef struct rb_sha256 { uint32_t h[8]; uint64_t len; uint8_t buf[64]; } rb_sha256;
void rb_sha256_init(rb_sha256 *s);
void rb_sha256_update(rb_sha256 *s, const void *p, size_t n);
void rb_sha256_final(rb_sha256 *s, uint8_t out[32]);

typedef struct rb_key {
    uint8_t d[32];                      /* the private key */
    uint8_t spki[91];                   /* the public key, DER (SubjectPublicKeyInfo) */
    uint8_t cert[512];                  /* its certificate, DER, signed by itself */
    size_t  cert_n;
} rb_key;
/* the player's key: the one kept from the first Android build on (rb_config_dir), made and kept
 * when there is none yet; 1, or 0 with the reason in err */
int rb_key_get(rb_key *k, char *err, size_t errlen);
/* the signature of a SHA-256, DER (72 bytes at most), its length; 0 when it could not be made */
size_t rb_key_sign(const rb_key *k, const uint8_t hash[32], uint8_t out[72]);

void rb_err(char *err, size_t errlen, const char *fmt, ...);

#endif
