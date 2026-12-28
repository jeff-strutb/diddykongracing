/* packrt.h: the pack's own machinery (os/pack.c, os/lift.c, os/romdata.c, os/packos.c);
 * what the game and the converter use of it is pack.h. */
#ifndef DKR_PACKRT_H
#define DKR_PACKRT_H
#include <stddef.h>
#include <stdint.h>

#define DKR_PACK_NAME "dkrdata.bin"         /* beside the game (host_resource_dir), when it is not inside it */
#define DKR_PACK_ENV  "DKR_DATA"            /* names another file */

/* diddykongracing --convert OUT (OUT a file, or a folder the pack is made in), and its
 * second run, --convert-pass2 TMP; 0 when done */
int dkr_convert(const char *out, int pass2);
void dkr_convert_stop(void) __attribute__((noreturn));      /* (also in pack.h) */
/* play: the pack in place, its objects and files; 1 when it is */
int dkr_pack_load(void);

#ifdef DKR_FIRST_LAUNCH
/* the conversion in this process and in one run, as a release makes it (setup/setup.c): rom is romdata.bin's bytes,
 * ds the DS cartridge's; the pack and its size, or NULL. The program can go on to play; it converts once at the most */
uint8_t *dkr_convert_here(const uint8_t *rom, size_t rom_size, const uint8_t *ds, size_t ds_size, size_t *size);
/* the pack that dkr_pack_load is to take, malloc'd: it frees it */
void dkr_pack_give(uint8_t *p, size_t n);
/* what is known of the pack since the release was built (tools/sites.py): the places of its pointers, its MD5, its size */
extern const uint64_t dkr_pack_sites[], dkr_pack_nsites, dkr_pack_size;
extern const char dkr_pack_md5[33];
void ds_use(const uint8_t *p, size_t n);        /* convert/ds.c: the DS cartridge, already read */
#endif

/* convert: the cartridge's data (os/romdata.c), from its file or given; 1 when it is there */
int dkr_romdata_load(void);
int dkr_romdata_use(const uint8_t *p, size_t n);
/* convert: the program's initialised data into the game's objects (os/lift.c) */
void dkr_lift(void);

/* the operating system's side (os/packos.c, compiled with the system's headers) */
void *pkos_reserve(size_t n, uintptr_t hint);       /* n bytes of address space, zeroed, committed by pkos_commit; NULL */
void  pkos_release(void *base, size_t n);
int   pkos_commit(void *base, size_t from, size_t to);
int   pkos_exe_path(char *path, size_t n);          /* this program's file; 0 when unknown */
int   pkos_is_dir(const char *path);
void  pkos_setenv(const char *name, const char *value);
intptr_t pkos_spawn(const char *exe, const char *const *argv);   /* a process running (0: could not start) */
int   pkos_wait(intptr_t proc);                     /* its exit status (-1: it did not exit) */
#endif
