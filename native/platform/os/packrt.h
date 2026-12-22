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
/* play: the pack in place, its objects and files; 1 when it is */
int dkr_pack_load(void);

/* convert: the cartridge's data (os/romdata.c); 1 when it is there */
int dkr_romdata_load(void);
/* convert: the program's initialised data into the game's objects (os/lift.c) */
void dkr_lift(void);

/* the operating system's side (os/packos.c, compiled with the system's headers) */
void *pkos_reserve(size_t n, uintptr_t hint);       /* n bytes of address space, zeroed, committed by pkos_commit; NULL */
int   pkos_commit(void *base, size_t from, size_t to);
int   pkos_exe_path(char *path, size_t n);          /* this program's file; 0 when unknown */
int   pkos_is_dir(const char *path);
void  pkos_setenv(const char *name, const char *value);
intptr_t pkos_spawn(const char *exe, const char *const *argv);   /* a process running (0: could not start) */
int   pkos_wait(intptr_t proc);                     /* its exit status (-1: it did not exit) */
#endif
