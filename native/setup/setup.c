/* setup.c: the player's ROMs made into the game's data folder, and that folder found again (setup.h).
 *
 * The folder is made beside its place (data.new) and renamed when it is whole, so a setup that stops partway, or an
 * app closed in the middle of one, leaves the old data or none. */
#include <stdlib.h>
#include <string.h>
#include "setup.h"
#include "packrt.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#define DATA "dkrdata.bin"
#define KEPT_N64 "romdata.bin"
#define KEPT_DS "dsdata.bin"
#define DONE "setup.txt"
#define N64_SIZE 0xC00000u
#define N64_MD5 "4f0e07f0eeac7e5d7ce3a75461888d03"      /* No-Intro's, in the cartridge's byte order */
#define ROM_CODE 0x1000u                    /* where the program begins in the ROM */
#define ROM_DATA 0xDCE60u                   /* and its data (native/tools/assets.py) */
#define KEPT_N64_SIZE (N64_SIZE - ROM_DATA + 4)
#define KEPT_N64_MD5 "30ffecc2ad2d21811d324f82366b91b2"
#define DS_SIZE 0x2000000u
#define DS_MD5 "46dbee8efb7cb1b1bd7b62c83b5a9e06"
#define DS_CODE_AT 0xCu                     /* the DS ROM's name for the game, */
#define DS_CODE "AWDE"
#define DS_SECURE 0x4000u                   /* the 2 KB a cartridge keeps scrambled and dumps have either way, */
#define DS_SECURE_END 0x4800u
#define DS_USED 0x19800C0u                  /* and where what is on it ends */
#define DS_USED_MD5 "c6b8caa926d454b1a900e47681210035"  /* the MD5 of all of it but those 2 KB */

/* ---- the ROMs ---------------------------------------------------------------------------- */
const char *const setup_rom_title[SETUP_ROMS] = { "Diddy Kong Racing: Nintendo 64 ROM", "Diddy Kong Racing DS: Nintendo DS ROM" };
const char *const setup_rom_md5[SETUP_ROMS] = { N64_MD5, DS_MD5 };

static void md5_hex(const uint8_t *p, size_t n, char hex[33])
{
    setup_md5 m;
    uint8_t d[16];
    setup_md5_init(&m);
    setup_md5_update(&m, p, n);
    setup_md5_final(&m, d);
    setup_md5_hex(d, hex);
}

/* the cartridge's own byte order (.z64): a .v64 has the bytes of each half swapped, a .n64
 * those of each word. The order it was in: "" for the cartridge's */
static const char *to_z64(uint8_t *r, size_t n)
{
    static const uint8_t v64[4] = { 0x37, 0x80, 0x40, 0x12 }, n64[4] = { 0x40, 0x12, 0x37, 0x80 };
    size_t i;
    uint8_t t;
    if (n < 4 || n % 4)
        return "";
    if (!memcmp(r, v64, 4)) {
        for (i = 0; i < n; i += 2)
            t = r[i], r[i] = r[i + 1], r[i + 1] = t;
        return ".v64";
    }
    if (!memcmp(r, n64, 4)) {
        for (i = 0; i < n; i += 4) {
            t = r[i], r[i] = r[i + 3], r[i + 3] = t;
            t = r[i + 1], r[i + 1] = r[i + 2], r[i + 2] = t;
        }
        return ".n64";
    }
    return "";
}

static int is_zip(const uint8_t *r, size_t n)
{
    return n > 4 && r[0] == 'P' && r[1] == 'K' && r[2] == 3;
}

static int is_ds(const uint8_t *r, size_t n)
{
    return n > DS_SECURE_END && !memcmp(r + DS_CODE_AT, DS_CODE, 3);     /* (the fourth letter is the region) */
}

/* the DS ROM, read, when it is the one the game is made from; else NULL, with what it is in out */
static uint8_t *load_ds(const char *path, setup_check *out, size_t *size)
{
    size_t n;
    uint8_t *r, d[16];
    char md5[33];
    setup_md5 m;
    memset(out, 0, sizeof *out);
    if (setup_file_size(path) > 2 * (uint64_t)DS_SIZE) {      /* (not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " SETUP_DS_NAME " (a 32 MB DS ROM).");
        return NULL;
    }
    if (!(r = setup_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    *size = n;
    md5_hex(r, n, out->md5);
    if (!strcmp(out->md5, DS_MD5)) {
        out->ok = 1;
        snprintf(out->note, sizeof out->note, SETUP_DS_NAME ".");
        return r;
    }
    if (n >= DS_USED) {
        setup_md5_init(&m);
        setup_md5_update(&m, r, DS_SECURE);
        setup_md5_update(&m, r + DS_SECURE_END, DS_USED - DS_SECURE_END);
        setup_md5_final(&m, d);
        setup_md5_hex(d, md5);
        if (!strcmp(md5, DS_USED_MD5)) {
            out->ok = 1;
            snprintf(out->note, sizeof out->note, SETUP_DS_NAME ", %s: all that the game takes from it is the same.",
                     n < DS_SIZE ? "without the empty end of the cartridge" : "another dump of it");
            return r;
        }
    }
    if (is_zip(r, n))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n >= 4 && (!memcmp(r, "\x80\x37\x12\x40", 4) || to_z64(r, n)[0]))
        snprintf(out->note, sizeof out->note, "This is a Nintendo 64 ROM. The one needed here is " SETUP_DS_NAME ".");
    else if (is_ds(r, n))
        snprintf(out->note, sizeof out->note, "This is another version of Diddy Kong Racing DS, or a changed copy: only " SETUP_DS_NAME
                 " is supported.");
    else
        snprintf(out->note, sizeof out->note, "This is not " SETUP_DS_NAME " (a 32 MB DS ROM).");
    free(r);
    return NULL;
}

/* the N64 ROM, read, in .z64 order, when it is the dump the game is made from; else NULL, with what it is
 * in out */
static uint8_t *load_n64(const char *path, setup_check *out)
{
    size_t n;
    uint8_t *r;
    char md5[33];
    const char *order;
    memset(out, 0, sizeof *out);
    if (setup_file_size(path) > 4 * (uint64_t)N64_SIZE) {     /* (no N64 ROM: not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " SETUP_N64_NAME " (a 12 MB N64 ROM).");
        return NULL;
    }
    if (!(r = setup_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    md5_hex(r, n, out->md5);
    order = to_z64(r, n);
    md5_hex(r, n, md5);
    if (n == N64_SIZE && !strcmp(md5, N64_MD5)) {
        out->ok = 1;
        if (order[0])
            snprintf(out->note, sizeof out->note, SETUP_N64_NAME ", a %s dump: in .z64 byte order its MD5 is %s.", order, md5);
        else
            snprintf(out->note, sizeof out->note, SETUP_N64_NAME ".");
        return r;
    }
    if (is_zip(r, n))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n == N64_SIZE && !memcmp(r + 0x3B, "NDY", 3))
        snprintf(out->note, sizeof out->note, "This is another version of Diddy Kong Racing, or a changed copy: only "
                 SETUP_N64_NAME " is supported.");
    else if (is_ds(r, n))
        snprintf(out->note, sizeof out->note, "This is a Nintendo DS ROM. The one needed here is " SETUP_N64_NAME ", for the N64.");
    else
        snprintf(out->note, sizeof out->note, "This is not " SETUP_N64_NAME " (a 12 MB N64 ROM).");
    free(r);
    return NULL;
}

int setup_check_rom(int which, const char *path, setup_check *out)
{
    size_t n;
    free(which == SETUP_DS ? load_ds(path, out, &n) : load_n64(path, out));
    return out->ok;
}

/* ---- the folder -------------------------------------------------------------------------- */
enum { NONE, OLD, READY };                  /* no data; another version of the game converted it; play */
static char s_dir[2048];                    /* the data folder */
static char s_from[2048];                   /* another copy's, to be taken */
static uint8_t *s_pack;                     /* converted in this run of the program: the same for any player */
static size_t s_pack_n;

const char *setup_data_dir(void) { return s_dir; }

static uint64_t size_in(const char *dir, const char *name)
{
    char p[2300];
    setup_join(p, sizeof p, dir, name);
    return setup_file_size(p);
}

static int state(const char *dir)
{
    char p[2300], *t;
    size_t n = 0;
    int same;
    setup_join(p, sizeof p, dir, DONE);
    if (!(t = setup_read_file(p, &n)) || size_in(dir, KEPT_N64) != KEPT_N64_SIZE || size_in(dir, KEPT_DS) != DS_USED) {
        free(t);
        return size_in(dir, KEPT_N64) == KEPT_N64_SIZE && size_in(dir, KEPT_DS) == DS_USED ? OLD : NONE;
    }
    same = n >= 6 + 32 && !memcmp(t, "build=", 6) && !memcmp(t + 6, dkr_pack_md5, 32);
    free(t);
    return same && size_in(dir, DATA) == dkr_pack_size ? READY : OLD;
}

static int can_write(const char *dir)
{
    char p[2300];
    int ok;
    setup_join(p, sizeof p, dir, ".diddykongracing-write");
    ok = setup_mkdirs(dir) && setup_write_file(p, "x", 1);
    setup_rmtree(p);
    return ok;
}

/* the player's own note of the folder played from last */
static int note_path(char *out, size_t n)
{
    if (!setup_beside() || !setup_home())
        return 0;
    setup_join(out, n, setup_home(), "data-folder.txt");
    return 1;
}

static int noted(char *out, size_t n)
{
    char p[2300], *t;
    size_t k = 0;
    if (!note_path(p, sizeof p) || !(t = setup_read_file(p, &k)))
        return 0;
    if (k >= n)
        k = 0;
    memcpy(out, t, k);
    out[k] = 0;
    free(t);
    return k > 0;
}

static void note(void)
{
    char p[2300], was[2048];
    if (!note_path(p, sizeof p) || (noted(was, sizeof was) && !strcmp(was, s_dir)))
        return;
    if (setup_mkdirs(setup_home()))
        setup_write_file(p, s_dir, strlen(s_dir));
}

static void find(void)
{
    const char *e = getenv("DKR_DATADIR"), *beside = setup_beside(), *home = setup_home();
    char own[2048] = "";
    if (e && e[0]) {
        snprintf(s_dir, sizeof s_dir, "%s", e);
        return;
    }
    if (home)
        setup_join(own, sizeof own, home, "data");
    if (!beside) {
        snprintf(s_dir, sizeof s_dir, "%s", own);
        return;
    }
    setup_join(s_dir, sizeof s_dir, beside, "data");
    /* (data that is in the player's own folder comes to the game's as soon as that can be written) */
    if (state(s_dir) == NONE && own[0] && (!can_write(beside) || (state(own) != NONE && !setup_rename(own, s_dir))))
        snprintf(s_dir, sizeof s_dir, "%s", own);
}

/* ---- the work ----------------------------------------------------------------------------- */
typedef struct job {
    setup_progress cb;
    void *ctx;
    volatile int *cancel;
    char *err;
    size_t n;
} job;

static void say(job *j, double f, const char *s)
{
    if (j->cb)
        j->cb(j->ctx, f, s);
}

static int go_on(job *j)
{
    if (!j->cancel || !*j->cancel)
        return 1;
    setup_error(j->err, j->n, "the setup was stopped");
    return 0;
}

static int put(job *j, const char *dir, const char *name, const void *p, size_t n)
{
    char path[2300];
    setup_join(path, sizeof path, dir, name);
    if (setup_write_file(path, p, n))
        return 1;
    setup_error(j->err, j->n, "%s could not be written. Is there enough free space? The game's data takes about 110 MB.", path);
    return 0;
}

/* romdata.bin and dsdata.bin made into the pack, s_pack, which is always the same one. rom and ds are freed */
static int convert(job *j, uint8_t *rom, uint8_t *ds)
{
    char md5[33];
    say(j, 0.3, "Converting the game's data. This takes a moment");
    if (!s_pack)
        s_pack = dkr_convert_here(rom, KEPT_N64_SIZE, ds, DS_USED, &s_pack_n);
    free(rom);
    free(ds);
    if (!s_pack) {
        setup_error(j->err, j->n, "The game's data could not be converted. Close the game, start it again and try once more.");
        return 0;
    }
    md5_hex(s_pack, s_pack_n, md5);
    if (s_pack_n != dkr_pack_size || strcmp(md5, dkr_pack_md5)) {
        setup_error(j->err, j->n, "The converted data is not what it should be (%s, not %s).", md5, dkr_pack_md5);
        return 0;
    }
    return go_on(j);
}

/* the pack and, last of all, setup.txt */
static int put_pack(job *j, const char *dir)
{
    char p[2300], t[64];
    setup_join(p, sizeof p, dir, DONE);
    setup_rmtree(p);
    snprintf(t, sizeof t, "build=%s\n", dkr_pack_md5);
    say(j, 0.85, "Writing the game's data");
    return put(j, dir, DATA, s_pack, s_pack_n) && put(j, dir, DONE, t, strlen(t));
}

/* what is data on the N64 cartridge, as the conversion reads it (platform/os/romdata.c): the ROM from there on, then
 * the sum of the code's bytes, highest byte first */
static uint8_t *n64_data(const uint8_t *rom)
{
    uint32_t sum = 0, i;
    uint8_t *d = malloc(KEPT_N64_SIZE);
    if (!d)
        return NULL;
    for (i = ROM_CODE; i < ROM_DATA; i++)
        sum += rom[i];
    memcpy(d, rom + ROM_DATA, N64_SIZE - ROM_DATA);
    for (i = 0; i < 4; i++)
        d[N64_SIZE - ROM_DATA + i] = (uint8_t)(sum >> (24 - 8 * i));
    return d;
}

/* the new folder into its place; the old one stays until it is there */
static int place(job *j, const char *made)
{
    char old[2100];
    snprintf(old, sizeof old, "%s.old", s_dir);
    setup_rmtree(old);
    if (setup_exists(s_dir) && !setup_rename(s_dir, old)) {
        setup_error(j->err, j->n, "%s could not be replaced. Is a file in it open?", s_dir);
        return 0;
    }
    if (!setup_rename(made, s_dir)) {
        setup_rename(old, s_dir);
        setup_error(j->err, j->n, "%s could not be written.", s_dir);
        return 0;
    }
    setup_rmtree(old);
    return 1;
}

static int make(job *j, const char *const rom[SETUP_ROMS])
{
    char made[2100];
    setup_check c;
    uint8_t *n64, *data, *ds;
    size_t ds_size;
    int ok;
    say(j, 0.02, "Reading the ROMs");
    if (!(n64 = load_n64(rom[SETUP_N64], &c))) {
        setup_error(j->err, j->n, "%s", c.note);
        return 0;
    }
    data = n64_data(n64);
    free(n64);
    if (!(ds = load_ds(rom[SETUP_DS], &c, &ds_size)))
        setup_error(j->err, j->n, "%s", c.note);
    else if (!data)
        setup_error(j->err, j->n, "There is not enough memory.");
    if (!ds || !data || !go_on(j)) {
        free(data);
        free(ds);
        return 0;
    }
    snprintf(made, sizeof made, "%s.new", s_dir);
    setup_rmtree(made);
    if (!setup_mkdirs(made)) {
        setup_error(j->err, j->n, "The folder %s could not be made.", made);
        free(data);
        free(ds);
        return 0;
    }
    say(j, 0.2, "Writing the game's data");
    ok = put(j, made, KEPT_N64, data, KEPT_N64_SIZE) && put(j, made, KEPT_DS, ds, DS_USED) && go_on(j);
    if (!ok) {
        free(data);
        free(ds);
    }
    ok = ok && convert(j, data, ds) && put_pack(j, made) && go_on(j) && place(j, made);
    if (!ok)
        setup_rmtree(made);
    return ok;
}

/* the data converted again for this version, from what is kept in the folder */
static int update(job *j)
{
    char p[2300], md5[33];
    size_t n = 0, dn = 0;
    uint8_t *rom, *ds;
    setup_check c;
    say(j, 0.05, "Reading the game's data");
    setup_join(p, sizeof p, s_dir, KEPT_N64);
    rom = setup_read_file(p, &n);
    if (rom)
        md5_hex(rom, n, md5);
    setup_join(p, sizeof p, s_dir, KEPT_DS);
    ds = load_ds(p, &c, &dn);
    if (!rom || strcmp(md5, KEPT_N64_MD5) || !ds) {
        free(rom);
        free(ds);
        setup_error(j->err, j->n, "The game's data is damaged. It has to be made from your ROMs again.");
        return 0;
    }
    return convert(j, rom, ds) && put_pack(j, s_dir);
}

/* the data of the copy played before this one, which keeps its own */
static int take(job *j)
{
    static const char *const names[] = { KEPT_N64, KEPT_DS, DATA, DONE };
    char made[2100], p[2300];
    int i, ok, all = state(s_from) == READY;
    snprintf(made, sizeof made, "%s.new", s_dir);
    setup_rmtree(made);
    ok = setup_mkdirs(made);
    if (!ok)
        setup_error(j->err, j->n, "The folder %s could not be made.", made);
    for (i = 0; ok && i < (all ? 4 : 2); i++) {
        size_t n = 0;
        void *d;
        say(j, 0.05 + 0.05 * i, "Bringing the game's data from the version you had");
        setup_join(p, sizeof p, s_from, names[i]);
        if (!(d = setup_read_file(p, &n)))
            setup_error(j->err, j->n, "%s could not be read.", p);
        ok = d && put(j, made, names[i], d, n) && go_on(j);
        free(d);
    }
    ok = ok && place(j, made);
    if (!ok) {
        setup_rmtree(made);
        return 0;
    }
    return state(s_dir) == READY || update(j);
}

int setup_work(int why, const char *const rom[SETUP_ROMS], setup_progress cb, void *ctx, volatile int *cancel, char *err, size_t n)
{
    job j = { cb, ctx, cancel, err, n };
    int ok;
    if (err && n)
        err[0] = 0;
    say(&j, 0, "Starting");
    ok = why == SETUP_UPDATE ? update(&j) : why == SETUP_TAKE ? take(&j) : make(&j, rom);
    if (ok)
        say(&j, 1, "Done");
    return ok;
}

const char *setup_given[SETUP_ROMS];
int setup_go;

/* ---- a scripted run (--go): no window, what it does is said on stderr ------------------------ */
static int s_plain_why, s_plain_ok;

static void told(void *ctx, double f, const char *what)
{
    (void)ctx;
    if (what)
        fprintf(stderr, "setup: %3d%%  %s\n", (int)(f * 100), what);
}

#ifdef _WIN32
static DWORD WINAPI plain_main(LPVOID p)
#else
static void *plain_main(void *p)
#endif
{
    char err[1024];
    (void)p;
    s_plain_ok = setup_work(s_plain_why, setup_given, told, NULL, NULL, err, sizeof err);
    if (!s_plain_ok)
        fprintf(stderr, "setup: %s\n", err);
    return 0;
}

int setup_plain(int why)
{
    s_plain_why = why;
    if (why == SETUP_ASK && (!setup_given[SETUP_N64] || !setup_given[SETUP_DS])) {
        fprintf(stderr, "setup: --go needs --rom FILE and --dsrom FILE\n");
        return 0;
    }
#ifdef _WIN32
    {
        HANDLE h = CreateThread(NULL, SETUP_STACK, plain_main, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        if (h) {
            WaitForSingleObject(h, INFINITE);
            CloseHandle(h);
        }
    }
#else
    {
        pthread_attr_t a;
        pthread_t t;
        pthread_attr_init(&a);
        pthread_attr_setstacksize(&a, SETUP_STACK);
        if (pthread_create(&t, &a, plain_main, NULL) == 0)
            pthread_join(t, NULL);
        pthread_attr_destroy(&a);
    }
#endif
    return s_plain_ok;
}

/* ---- the start ---------------------------------------------------------------------------- */
int setup_look(void)
{
    int now;
    find();
    now = state(s_dir);
    if (now == READY)
        return SETUP_READY;
    if (now == OLD)
        return SETUP_UPDATE;
    return noted(s_from, sizeof s_from) && strcmp(s_from, s_dir) && state(s_from) != NONE ? SETUP_TAKE : SETUP_ASK;
}

int setup_first_launch(void)
{
    char p[2300];
    int why = setup_look();
    if (why != SETUP_READY && (!(setup_go ? setup_plain(why) : host_setup(why)) || state(s_dir) != READY))
        return 0;
    note();
    if (!s_pack) {                              /* (else it was made just now) */
        setup_join(p, sizeof p, s_dir, DATA);
        s_pack = setup_read_file(p, &s_pack_n);
    }
    dkr_pack_give(s_pack, s_pack_n);
    s_pack = NULL;
    return 1;
}

void setup_forget(void)
{
    char p[2300];
    setup_join(p, sizeof p, s_dir, DONE);
    setup_rmtree(p);
}
