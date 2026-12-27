/* rb.h: the release builder's core, shared by the macOS, Windows and Linux front ends.
 *
 * The builder turns the player's own copies of Diddy Kong Racing and Diddy Kong Racing DS
 * into a build of the native game (native/). The code ships inside the builder, built with
 * none of the cartridges' data in it; the data comes from the player's two ROMs, both
 * needed and both checked by MD5. The builder has them converted once, as it builds, into
 * the game's data (dkrdata.bin), which the game loads as it is. The result needs no ROM.
 *
 * What it builds for:
 *   macOS     the Mac, the iPhone and iPad (an .ipa), Android (an .apk)
 *   Windows   Windows, Android
 *   Linux     Linux, Android
 * Linux and Android each on ARM or x86-64, whatever processor the builder itself runs on.
 *
 * Paths are UTF-8 everywhere. Every long call reports progress through an
 * rb_progress and stops early (with an error) when *cancel becomes nonzero.
 */
#ifndef RB_H
#define RB_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* what the build is for */
enum { RB_MACOS, RB_IOS, RB_WINDOWS, RB_LINUX, RB_LINUX_ARM, RB_ANDROID, RB_ANDROID_X86,
       RB_TARGETS };          /* RB_LINUX: on x86-64; RB_ANDROID: on ARM */

typedef void (*rb_progress)(void *ctx, double fraction, const char *status);

/* the two cartridges it takes the game from */
enum { RB_N64, RB_DS, RB_ROMS };
/* the dumps the builder accepts: No-Intro's of the N64 one, in .z64 byte order, */
#define RB_ROM_MD5  "4f0e07f0eeac7e5d7ce3a75461888d03"
#define RB_ROM_NAME "Diddy Kong Racing (USA) (En,Fr)"
#define RB_ROM_SIZE 0xC00000u
/* and the DS one, as a console reads it (rb_check_rom takes it in its other forms too) */
#define RB_DS_MD5   "46dbee8efb7cb1b1bd7b62c83b5a9e06"
#define RB_DS_NAME  "Diddy Kong Racing DS (USA)"
#define RB_DS_SIZE  0x2000000u
const char *rb_rom_title(int which);          /* what it is called where it is chosen */
const char *rb_rom_md5(int which);            /* the MD5 it should have */
const char *rb_rom_arg(int which);            /* the argument that names it: "--rom", "--dsrom" */
/* the one of them an argument names, -1: none */
int rb_rom_of_arg(const char *arg);

#define RB_PRODUCT "Diddy Kong Racing"
#define RB_BUILDER "Diddy Kong Racing Builder"
const char *rb_target_name(int target);       /* "the Mac", "iPhone and iPad", "Android (ARM)" ...: after "for" */
const char *rb_target_title(int target);      /* the same where it is chosen */
const char *rb_target_what(int target);       /* and what it makes, in a sentence */
/* what this system's builder builds for, the computer it runs on first; how many */
int rb_targets(int out[RB_TARGETS]);
/* the target --target names: "mac", "ios", "windows", "linux-x86_64", "linux-arm64", "android-arm64",
 * "android-x86_64"; "linux" is this computer's processor, "android" ARM. -1: none that this system builds for */
int rb_target_arg(const char *s);
int rb_is_android(int target);
int rb_runs_here(int target);                 /* the build runs on this computer */
/* what the build is called in the destination folder: "Diddy Kong Racing" with .app
 * (Mac), .ipa (iPhone), .apk (Android), or the folder of that name (Windows, Linux). Android's on x86-64 has
 * " (x86)" behind the name, and Linux's for another processor than this computer's " (ARM)" or " (x86-64)" */
const char *rb_output_name(int target);

/* ---- checking what the player provides ---------------------------------------- */
typedef struct rb_check {
    int  ok;                  /* the file is the dump the builder reads */
    char md5[33];             /* the file's MD5, as it is */
    char note[256];           /* why it is not, or how it was taken (another byte order) */
} rb_check;

/* one of the ROMs: the N64 one in any of the three byte orders dumps come in (.z64, .v64, .n64), the DS one
 * whole or without the empty end, its first 2 KB of program as the cartridge scrambles them or not */
int rb_check_rom(int which, const char *path, rb_check *out);

/* ---- building ---------------------------------------------------------------------- */
typedef struct rb_job {
    int         target;       /* RB_MACOS ... RB_ANDROID_X86 */
    const char *rom[RB_ROMS]; /* the cartridges' ROMs */
    const char *dest_dir;     /* the folder the build goes into */
} rb_job;

/* 1 when dest_dir already holds this target's output; *ours is 1 when this
 * builder made it (it then may be replaced) */
int rb_output_exists(const rb_job *job, int *ours);
/* the whole build; 1 on success, else 0 with the reason in err */
int rb_build(const rb_job *job, rb_progress cb, void *ctx, volatile int *cancel, char *err, size_t errlen);
/* where the build went (dest_dir/rb_output_name) */
void rb_output_path(const rb_job *job, char *out, size_t n);

/* the iPhone build's signing: the player's own Xcode signing when this Mac
 * has it (a certificate with a provisioning profile for it): 1 and its
 * description ("Apple Development: Name (ID)") in desc; 0 when the build will
 * be an unsigned .ipa. macOS only. */
int rb_ios_signing(char *desc, size_t n);

/* ---- supplied by each front end -------------------------------------------------- */
/* where a piece shipped inside the builder is; 1 on success:
 *   "game"      the game for this system as it is packaged, without its data (a folder:
 *               the Mac's .app, else what goes into the game's folder); Linux has "linux-x86_64"
 *               and "linux-arm64" in its place
 *   "convert"   the program that converts the cartridges' data (the game, without a window)
 *   "android-arm64", "android-x86_64"   the Android app without its data (an .apk)
 *   "ios-app"   the iPhone app's folder without its data; "ios-sign" ios_sign.sh (macOS) */
int rb_host_payload(const char *name, char *path, size_t n, char *err, size_t errlen);

/* ---- utilities the core shares (md5.c) ------------------------------------------- */
typedef struct rb_md5 { uint32_t a, b, c, d; uint64_t len; uint8_t buf[64]; } rb_md5;
void rb_md5_init(rb_md5 *m);
void rb_md5_update(rb_md5 *m, const void *p, size_t n);
void rb_md5_final(rb_md5 *m, uint8_t out[16]);
void rb_md5_hex(const uint8_t d[16], char out[33]);

#ifdef __cplusplus
}
#endif
#endif
