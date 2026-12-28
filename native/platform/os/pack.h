/* pack.h: the cartridge's data made native once, when the game is built (diddykongracing
 * --convert), and carried in it as the pack: the converter's side. The game's is files.h, and
 * packFile, packCount and packSize there answer the converter too, of files that have ended. */
#ifndef DKR_PACK_H
#define DKR_PACK_H
#include <stddef.h>
#include <stdint.h>

extern int dkr_converting;                  /* 1 while --convert runs, 0 in play */

/* convert: n bytes of the pack, zeroed, aligned to 16 */
void *dkr_pack_alloc(size_t n);
/* convert: what is allocated from here to dkr_pack_end is of file id (its PACK_ID, files.h), and
 * root is its record, one of the pieces allocated. What many files share is allocated outside any:
 * packCopy copies what is the file's own, and leaves the pointers to anything else as they are */
void dkr_pack_begin(uint32_t id);
void dkr_pack_end(void *root);
/* the conversion cannot go on, for a reason already said on stderr (os/pack.c) */
void dkr_convert_stop(void) __attribute__((noreturn));
#endif
