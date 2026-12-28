/* build.c: checking the player's ROMs and assembling the build.
 *
 * Mac: an app bundle, Diddy Kong Racing.app: the builder's copy of the app with the
 *   game's data in it (Contents/Resources/dkrdata.bin), sealed
 * iPhone: Diddy Kong Racing.ipa, the app (Payload/Diddy Kong Racing.app) with dkrdata.bin
 *   inside, signed with the player's Xcode signing when this Mac has it (rb_ios_signing),
 *   else unsigned for the player to sign
 * Android: Diddy Kong Racing.apk with the data inside, signed with a key of the player's own (apk.c)
 * Windows, Linux: a folder, Diddy Kong Racing, with the game, dkrdata.bin and what
 *   native/package_windows.sh and native/package_linux.sh put beside them
 *
 * The apps and folders are those native/package_*.sh make, without the data; only the data is made
 * here. The game's data does not depend on the system it is for (native/link.sh), so one program
 * converts it for all of them: the game itself, built without a window, run with --convert on the
 * part of the N64 ROM that is data and on the DS ROM. The N64 ROM's code is not used: a sum over its
 * bytes, which one of the game's screens counts in, is all that is taken from it.
 *
 * The build is made in a hidden folder beside its destination and renamed into place when
 * complete; an earlier build is replaced only when it carries this builder's marker. */
#include <stdlib.h>
#include <string.h>
#include "rb_int.h"

#ifdef _WIN32
#define EXE ".exe"
#else
#define EXE ""
#endif

#define MARKER ".dkr-builder"
#define IOS_APP RB_PRODUCT ".app"
#define DATA_FILE "dkrdata.bin"
#define DS_FILE "dsrom.nds"
#define ROM_CODE 0x1000u                    /* where the program begins in the ROM */
#define ROM_DATA 0xDCE60u                   /* and its data (native/tools/assets.py) */
#define DS_CODE_AT 0xCu                     /* the DS ROM's name for the game, */
#define DS_CODE "AWDE"
#define DS_SECURE 0x4000u                   /* the 2 KB a cartridge keeps scrambled and dumps have either way, */
#define DS_SECURE_END 0x4800u
#define DS_USED 0x19800C0u                  /* and where what is on it ends */
#define DS_USED_MD5 "c6b8caa926d454b1a900e47681210035"              /* the MD5 of all of it but those 2 KB */

/* the computer the builder runs on */
#ifdef __APPLE__
#define HERE RB_MACOS
#elif defined(_WIN32)
#define HERE RB_WINDOWS
#elif defined(__aarch64__)
#define HERE RB_LINUX_ARM
#else
#define HERE RB_LINUX
#endif

/* in the order of rb.h's: what --target calls it, its name after "for", where it is chosen, what the build is
 * called, its piece of the payload, and what it makes */
static const struct { const char *arg, *name, *title, *output, *payload, *what; } k_target[RB_TARGETS] = {
    { "mac", "the Mac", "Mac", RB_PRODUCT ".app", "game",
      "An app for this Mac (macOS 12 or later, Apple silicon and Intel), for one to four players; a keyboard or game controllers." },
    { "ios", "iPhone and iPad", "iPhone and iPad (an .ipa)", RB_PRODUCT ".ipa", "ios-app",
      "An app for the iPhone and iPad (iOS 15 or later), played by touch or with a game controller." },
    { "windows", "Windows", "Windows", RB_PRODUCT, "game",
      "A program for this PC (Windows 10 or later, 64-bit, with Direct3D 12 or 11), for one to four players, with the keyboard or "
      "game controllers." },
    { "linux-x86_64", "Linux (x86-64)", "Linux on x86-64", RB_PRODUCT " (x86-64)", "linux-x86_64",
      "A program for PCs and the Steam Deck (64-bit x86, glibc 2.31 or later, with Vulkan), for one to four players, with the "
      "keyboard or game controllers." },
    { "linux-arm64", "Linux (ARM)", "Linux on ARM", RB_PRODUCT " (ARM)", "linux-arm64",
      "A program for computers and handhelds with a 64-bit ARM processor (glibc 2.35 or later, with Vulkan), for one to four "
      "players, with the keyboard or game controllers." },
    { "android-arm64", "Android (ARM)", "Android on ARM (an .apk)", RB_PRODUCT ".apk", "android-arm64",
      "An app for nearly every Android phone and tablet (Android 8 or later, 64-bit ARM, with Vulkan), played by touch or with a "
      "game controller." },
    { "android-x86_64", "Android (x86)", "Android on x86 (an .apk)", RB_PRODUCT " (x86).apk", "android-x86_64",
      "The same app for Android devices, PCs and emulators with a 64-bit Intel or AMD processor." },
};

const char *rb_target_name(int t) { return k_target[t].name; }
const char *rb_target_title(int t) { return k_target[t].title; }
const char *rb_target_what(int t) { return k_target[t].what; }
int rb_is_android(int t) { return t == RB_ANDROID || t == RB_ANDROID_X86; }
int rb_runs_here(int t) { return t == HERE; }

int rb_targets(int out[RB_TARGETS])
{
    int n = 0;
    out[n++] = HERE;
    if (HERE == RB_MACOS)
        out[n++] = RB_IOS;
    if (HERE == RB_LINUX || HERE == RB_LINUX_ARM)
        out[n++] = HERE == RB_LINUX ? RB_LINUX_ARM : RB_LINUX;
    out[n++] = RB_ANDROID;
    out[n++] = RB_ANDROID_X86;
    return n;
}

int rb_target_arg(const char *s)
{
    int t[RB_TARGETS], n = rb_targets(t), i;
    if (!strcmp(s, "android"))
        return RB_ANDROID;
    if (!strcmp(s, "linux"))
        s = k_target[HERE == RB_LINUX_ARM ? RB_LINUX_ARM : RB_LINUX].arg;
    for (i = 0; i < n; i++)
        if (!strcmp(s, k_target[t[i]].arg))
            return t[i];
    return -1;
}

const char *rb_output_name(int t)
{
    return (t == RB_LINUX || t == RB_LINUX_ARM) && rb_runs_here(t) ? RB_PRODUCT : k_target[t].output;
}

void rb_output_path(const rb_job *job, char *out, size_t n)
{
    rb_join(out, n, job->dest_dir, rb_output_name(job->target));
}

/* ---- checks --------------------------------------------------------------------------- */
static const struct { const char *title, *md5, *arg; } k_rom[RB_ROMS] = {
    { "Diddy Kong Racing: Nintendo 64 ROM", RB_ROM_MD5, "--rom" },
    { "Diddy Kong Racing DS: Nintendo DS ROM", RB_DS_MD5, "--dsrom" },
};

const char *rb_rom_title(int which) { return k_rom[which].title; }
const char *rb_rom_md5(int which) { return k_rom[which].md5; }
const char *rb_rom_arg(int which) { return k_rom[which].arg; }

int rb_rom_of_arg(const char *arg)
{
    int i;
    for (i = 0; i < RB_ROMS; i++)
        if (!strcmp(arg, k_rom[i].arg))
            return i;
    return -1;
}

static void md5_hex(const uint8_t *p, size_t n, char hex[33])
{
    rb_md5 m;
    uint8_t d[16];
    rb_md5_init(&m);
    rb_md5_update(&m, p, n);
    rb_md5_final(&m, d);
    rb_md5_hex(d, hex);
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

/* the DS ROM, read, when it is the one the builder is for; else NULL, with what it is in out */
static uint8_t *load_ds(const char *path, rb_check *out, size_t *size)
{
    size_t n;
    uint8_t *r, d[16];
    char md5[33];
    rb_md5 m;
    memset(out, 0, sizeof *out);
    if (rb_file_size(path) > 2 * (uint64_t)RB_DS_SIZE) {      /* (not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " RB_DS_NAME " (a 32 MB DS ROM).");
        return NULL;
    }
    if (!(r = rb_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    *size = n;
    md5_hex(r, n, out->md5);
    if (!strcmp(out->md5, RB_DS_MD5)) {
        out->ok = 1;
        snprintf(out->note, sizeof out->note, RB_DS_NAME ".");
        return r;
    }
    if (n >= DS_USED) {
        rb_md5_init(&m);
        rb_md5_update(&m, r, DS_SECURE);
        rb_md5_update(&m, r + DS_SECURE_END, DS_USED - DS_SECURE_END);
        rb_md5_final(&m, d);
        rb_md5_hex(d, md5);
        if (!strcmp(md5, DS_USED_MD5)) {
            out->ok = 1;
            snprintf(out->note, sizeof out->note, RB_DS_NAME ", %s: all that the builder takes from it is the same.",
                     n < RB_DS_SIZE ? "without the empty end of the cartridge" : "another dump of it");
            return r;
        }
    }
    if (is_zip(r, n))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n >= 4 && (!memcmp(r, "\x80\x37\x12\x40", 4) || to_z64(r, n)[0]))
        snprintf(out->note, sizeof out->note, "This is a Nintendo 64 ROM. The one needed here is " RB_DS_NAME ".");
    else if (is_ds(r, n))
        snprintf(out->note, sizeof out->note, "This is another version of Diddy Kong Racing DS, or a changed copy: only " RB_DS_NAME
                 " is supported.");
    else
        snprintf(out->note, sizeof out->note, "This is not " RB_DS_NAME " (a 32 MB DS ROM).");
    free(r);
    return NULL;
}

/* the N64 ROM, read, in .z64 order, when it is the dump the builder is for; else NULL, with what it is
 * in out */
static uint8_t *load_n64(const char *path, rb_check *out)
{
    size_t n;
    uint8_t *r;
    char md5[33];
    const char *order;
    memset(out, 0, sizeof *out);
    if (rb_file_size(path) > 4 * (uint64_t)RB_ROM_SIZE) {     /* (no N64 ROM: not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " RB_ROM_NAME " (a 12 MB N64 ROM).");
        return NULL;
    }
    if (!(r = rb_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    md5_hex(r, n, out->md5);
    order = to_z64(r, n);
    md5_hex(r, n, md5);
    if (n == RB_ROM_SIZE && !strcmp(md5, RB_ROM_MD5)) {
        out->ok = 1;
        if (order[0])
            snprintf(out->note, sizeof out->note, RB_ROM_NAME ", a %s dump: in .z64 byte order its MD5 is %s.", order, md5);
        else
            snprintf(out->note, sizeof out->note, RB_ROM_NAME ".");
        return r;
    }
    if (is_zip(r, n))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n == RB_ROM_SIZE && !memcmp(r + 0x3B, "NDY", 3))
        snprintf(out->note, sizeof out->note, "This is another version of Diddy Kong Racing, or a changed copy: only "
                 RB_ROM_NAME " is supported.");
    else if (is_ds(r, n))
        snprintf(out->note, sizeof out->note, "This is a Nintendo DS ROM. The one needed here is " RB_ROM_NAME ", for the N64.");
    else
        snprintf(out->note, sizeof out->note, "This is not " RB_ROM_NAME " (a 12 MB N64 ROM).");
    free(r);
    return NULL;
}

int rb_check_rom(int which, const char *path, rb_check *out)
{
    size_t n;
    free(which == RB_DS ? load_ds(path, out, &n) : load_n64(path, out));
    return out->ok;
}

#ifdef __APPLE__
int rb_ios_signing(char *desc, size_t n)
{
    char sh[2048], err[256], line[2048] = "";
    const char *argv[] = { "sh", sh, "check", NULL };
    if (!rb_host_payload("ios-sign", sh, sizeof sh, err, sizeof err) ||
        rb_run("/bin/sh", argv, NULL, NULL, line, sizeof line) != 0 || !line[0])
        return 0;
    line[strcspn(line, "\t")] = 0;                    /* the certificate's name */
    snprintf(desc, n, "%s", line);
    return 1;
}
#else
int rb_ios_signing(char *desc, size_t n)
{
    (void)desc, (void)n;
    return 0;
}
#endif

/* ---- the output ------------------------------------------------------------------------- */
/* whether a zip (the .ipa, the .apk) has a file of this name: whether it is this builder's */
static int zip_has(const char *path, const char *name)
{
    size_t n, i, k = strlen(name);
    char *d = rb_read_file(path, &n);
    int has = 0;
    for (i = 0; d && !has && i + k <= n; i++)
        has = d[i] == name[0] && !memcmp(d + i, name, k);
    free(d);
    return has;
}

int rb_output_exists(const rb_job *job, int *ours)
{
    char out[2048], dir[2048], mk[2048];
    rb_output_path(job, out, sizeof out);
    if (!rb_exists(out))
        return 0;
    if (ours) {
        if (job->target == RB_IOS) {
            *ours = zip_has(out, "Payload/" IOS_APP "/" MARKER);
        } else if (rb_is_android(job->target)) {
            *ours = zip_has(out, RB_APK_MARKER);
        } else {
            snprintf(dir, sizeof dir, "%s", out);
            if (job->target == RB_MACOS)
                rb_join(dir, sizeof dir, out, "Contents/Resources");
            rb_join(mk, sizeof mk, dir, MARKER);
            *ours = rb_exists(mk);
        }
    }
    return 1;
}

typedef struct ctx {
    const rb_job *job;
    rb_progress cb;
    void *cctx;
    volatile int *cancel;
    char *err;
    size_t errlen;
    char root[2048];           /* the hidden folder the build is made in */
    char made[2048];           /* the build itself: the app, the .ipa, the .apk or the folder */
    char res[2048];            /* where the data goes in it (not Android's) */
    char data[2048];           /* the converted data */
} ctx;

static void say(ctx *c, double f, const char *s)
{
    if (c->cb)
        c->cb(c->cctx, f, s);
}

static int cancelled(ctx *c)
{
    if (c->cancel && *c->cancel) {
        rb_err(c->err, c->errlen, "the build was cancelled");
        return 1;
    }
    return 0;
}

/* a piece of the payload copied to `to` */
static int payload(ctx *c, const char *name, const char *to)
{
    char src[2048];
    if (!rb_host_payload(name, src, sizeof src, c->err, c->errlen))
        return 0;
    if (!rb_copy_tree(src, to)) {
        rb_err(c->err, c->errlen, "cannot copy the game to %s (is the disk full?)", to);
        return 0;
    }
    return 1;
}

/* the hidden folder, and the game in it without its data */
static int stage(ctx *c)
{
    char name[256], dir[2048];
    int t = c->job->target;
    snprintf(name, sizeof name, ".%s.building", rb_output_name(t));
    rb_join(c->root, sizeof c->root, c->job->dest_dir, name);
    if (rb_exists(c->root) && !rb_rmtree(c->root)) {        /* a build that stopped partway */
        rb_err(c->err, c->errlen, "cannot clear %s", c->root);
        return 0;
    }
    if (!rb_mkdirs(c->root)) {
        rb_err(c->err, c->errlen, "cannot make folders in %s (is it writable?)", c->job->dest_dir);
        return 0;
    }
    rb_join(c->made, sizeof c->made, c->root, rb_output_name(t));
    if (rb_is_android(t))
        return 1;
    if (t == RB_IOS) {
        rb_join(dir, sizeof dir, c->root, "Payload");
        if (!rb_mkdirs(dir)) {
            rb_err(c->err, c->errlen, "cannot make %s", dir);
            return 0;
        }
        rb_join(c->res, sizeof c->res, dir, IOS_APP);
        return payload(c, k_target[t].payload, c->res);
    }
    snprintf(c->res, sizeof c->res, "%s", c->made);
    if (t == RB_MACOS)
        rb_join(c->res, sizeof c->res, c->made, "Contents/Resources");
    return payload(c, k_target[t].payload, c->made);
}

/* what the conversion reads (native/platform/os/romdata.c): the ROM from its data on, then the sum
 * of the code's bytes, highest byte first */
static int write_romdata(const uint8_t *rom, const char *path)
{
    uint32_t sum = 0, i;
    uint8_t *d = malloc(RB_ROM_SIZE - ROM_DATA + 4);
    int ok;
    if (!d)
        return 0;
    for (i = ROM_CODE; i < ROM_DATA; i++)
        sum += rom[i];
    memcpy(d, rom + ROM_DATA, RB_ROM_SIZE - ROM_DATA);
    for (i = 0; i < 4; i++)
        d[RB_ROM_SIZE - ROM_DATA + i] = (uint8_t)(sum >> (24 - 8 * i));
    ok = rb_write_file(path, d, RB_ROM_SIZE - ROM_DATA + 4);
    free(d);
    return ok;
}

/* the game's data, from the ROMs. The converter is copied into the work folder and run there, and is
 * given plain names only: no path goes through the system's narrow strings */
static int convert(ctx *c)
{
    static const char *const argv[] = { "convert", "--convert", ".", NULL };
    static const char *const env[] = { "DKR_ROMDATA=romdata.bin", "DKR_DSROM=" DS_FILE, NULL };
    char work[2048], path[2048], ds_path[2048], exe[2048], out[2048];
    rb_check ck;
    uint8_t *rom, *ds;
    size_t ds_size;
    int st, ok, i;
    for (i = 0; i < RB_ROMS; i++)
        if (!c->job->rom[i] || !c->job->rom[i][0]) {
            rb_err(c->err, c->errlen, "no ROM of %s was given (%s)", i == RB_DS ? RB_DS_NAME : RB_ROM_NAME, rb_rom_arg(i));
            return 0;
        }
    say(c, 0.2, "Reading the ROMs");
    if (!(rom = load_n64(c->job->rom[RB_N64], &ck))) {
        rb_err(c->err, c->errlen, "%s: %s", c->job->rom[RB_N64], ck.note);
        return 0;
    }
    if (!(ds = load_ds(c->job->rom[RB_DS], &ck, &ds_size))) {
        rb_err(c->err, c->errlen, "%s: %s", c->job->rom[RB_DS], ck.note);
        free(rom);
        return 0;
    }
    say(c, 0.35, "Converting the game's data from the ROMs");
    rb_join(work, sizeof work, c->root, "work");
    rb_join(path, sizeof path, work, "romdata.bin");
    rb_join(ds_path, sizeof ds_path, work, DS_FILE);
    rb_join(exe, sizeof exe, work, "convert" EXE);
    rb_join(c->data, sizeof c->data, work, DATA_FILE);
    ok = rb_mkdirs(work) && write_romdata(rom, path) && rb_write_file(ds_path, ds, ds_size);
    free(rom);
    free(ds);
    if (!ok) {
        rb_err(c->err, c->errlen, "cannot write in %s (is the disk full?)", work);
        return 0;
    }
    if (cancelled(c) || !payload(c, "convert", exe))
        return 0;
    rb_set_exec(exe);
    st = rb_run(exe, argv, work, env, out, sizeof out);
    rb_rmtree(path);
    rb_rmtree(ds_path);
#ifdef RB_DATA_MD5
    if (st == 0) {                                     /* the same bytes on every system: these are the ones (build.sh) */
        size_t n = 0;
        uint8_t *d = rb_read_file(c->data, &n);
        char md5[33] = "";
        if (d)
            md5_hex(d, n, md5);
        free(d);
        if (strcmp(md5, RB_DATA_MD5)) {
            rb_err(c->err, c->errlen, "the converted data is not what it should be (%s, not " RB_DATA_MD5 ")", md5[0] ? md5 : "unreadable");
            return 0;
        }
    }
#endif
    if (st != 0 || !rb_file_size(c->data)) {
        size_t k = strlen(out);
        rb_err(c->err, c->errlen, "converting the game's data failed (%d)%s%s", st, out[0] ? ": " : "", k > 600 ? out + k - 600 : out);
        return 0;
    }
    return !cancelled(c);
}

/* the data put into the build, and the build sealed */
static int seal(ctx *c)
{
    char path[2048];
    int t = c->job->target;
    if (rb_is_android(t)) {
        char base[2048];
        say(c, 0.6, "Packing and signing the .apk");
        return rb_host_payload(k_target[t].payload, base, sizeof base, c->err, c->errlen) &&
               rb_apk_make(base, c->data, c->made, c->err, c->errlen);
    }
    say(c, 0.6, "Putting the data into the game");
    rb_join(path, sizeof path, c->res, DATA_FILE);
    if (!rb_rename(c->data, path)) {
        rb_err(c->err, c->errlen, "cannot write %s", path);
        return 0;
    }
    rb_join(path, sizeof path, c->res, MARKER);
    if (!rb_write_file(path, RB_VERSION "\n", strlen(RB_VERSION "\n"))) {
        rb_err(c->err, c->errlen, "cannot write %s", path);
        return 0;
    }
#ifdef __APPLE__
    if (t == RB_MACOS) {       /* the bundle signed as a whole (ad hoc), so its parts are sealed together */
        const char *argv[] = { "codesign", "--force", "--sign", "-", c->made, NULL };
        char out[1024];
        say(c, 0.8, "Signing the app");
        if (rb_run("/usr/bin/codesign", argv, NULL, NULL, out, sizeof out) != 0) {
            rb_err(c->err, c->errlen, "signing the app failed: %s", out);
            return 0;
        }
    } else if (t == RB_IOS) {
        char sh[2048], dir[2048], who[256], out[1024];
        const char *sign[] = { "sh", sh, "sign", c->res, NULL };
        const char *zip[] = { "ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", dir, c->made, NULL };
        if (rb_ios_signing(who, sizeof who)) {
            say(c, 0.75, "Signing the app with your Xcode signing");
            if (!rb_host_payload("ios-sign", sh, sizeof sh, c->err, c->errlen))
                return 0;
            if (rb_run("/bin/sh", sign, NULL, NULL, out, sizeof out) != 0) {
                rb_err(c->err, c->errlen, "signing the iPhone app failed; check your certificate in Xcode. %s", out);
                return 0;
            }
        }
        say(c, 0.85, "Packing the .ipa");
        rb_join(dir, sizeof dir, c->root, "Payload");
        if (rb_run("/usr/bin/ditto", zip, NULL, NULL, out, sizeof out) != 0) {
            rb_err(c->err, c->errlen, "cannot pack the .ipa: %s", out);
            return 0;
        }
    }
#endif
    return 1;
}

/* moved into place. An earlier build is set aside first, whole, and comes back when the new one
 * cannot take its place: one that is running cannot be moved on Windows */
static int place(ctx *c)
{
    char out[2048], old[2048];
    int ours = 0, was;
    say(c, 0.95, "Moving the build into place");
    if (cancelled(c))
        return 0;
    rb_output_path(c->job, out, sizeof out);
    was = rb_output_exists(c->job, &ours);
    if (was && !ours) {
        rb_err(c->err, c->errlen, "%s already exists and was not made by this builder; move it away or pick another folder", out);
        return 0;
    }
    rb_join(old, sizeof old, c->root, "earlier");
    if (was && !rb_rename(out, old)) {
        rb_err(c->err, c->errlen, "cannot replace the earlier build at %s: if the game is running, quit it and build again", out);
        return 0;
    }
    if (!rb_rename(c->made, out)) {
        if (was)
            rb_rename(old, out);
        rb_err(c->err, c->errlen, "cannot move the build into place at %s", out);
        return 0;
    }
    return 1;
}

int rb_build(const rb_job *job, rb_progress cb, void *cctx, volatile int *cancel, char *err, size_t errlen)
{
    ctx c;
    int ok;
    memset(&c, 0, sizeof c);
    c.job = job;
    c.cb = cb;
    c.cctx = cctx;
    c.cancel = cancel;
    c.err = err;
    c.errlen = errlen;
    if (err && errlen)
        err[0] = 0;
    say(&c, 0, "Preparing");
    if (!rb_is_dir(job->dest_dir) && !rb_mkdirs(job->dest_dir)) {
        rb_err(err, errlen, "cannot make the folder %s", job->dest_dir);
        return 0;
    }
    ok = stage(&c) && !cancelled(&c) && convert(&c) && seal(&c) && place(&c);
    if (c.root[0])
        rb_rmtree(c.root);                             /* nothing half-made is left behind */
    if (!ok && err && errlen && !err[0])
        rb_err(err, errlen, "the build failed");
    if (ok)
        say(&c, 1.0, "Done");
    return ok;
}
