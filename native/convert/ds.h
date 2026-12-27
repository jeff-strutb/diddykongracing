/* ds.h: the files of the Nintendo DS cartridge of the game, for the tracks the converter takes from
 * it. docs/ds/FORMATS.md describes them. That cartridge is not needed: without it the game is made
 * without its tracks. */
#ifndef DS_H
#define DS_H
#include "convert.h"

/* numbers there have their low byte first, and nothing is where the host wants it */
static inline u16 le16(const u8 *p) { return (u16) (p[0] | p[1] << 8); }
static inline u32 le32(const u8 *p) { return p[0] | (u32) p[1] << 8 | (u32) p[2] << 16 | (u32) p[3] << 24; }

/* An unpacked file of game/assets.bin */
typedef struct DsFile {
    const u8 *bytes;
    u32 size;
    s32 number;
} DsFile;

/* whether the build was given the cartridge (DKR_DSROM names the file); the first call reads it */
s32 ds_present(void);
/* file number, which must be there and of that type; its memory is the converter's own */
#define DS_ANY_TYPE -1
DsFile ds_file(s32 number, s32 type);
/* count records of bytes at an offset, which must lie in the file */
const u8 *ds_part(const DsFile *file, u32 offset, u32 count, u32 bytes);
/* n bytes of the program at their address in the console's memory */
const u8 *ds_program(u32 address, u32 n);
/* the same of a part of it that is loaded when it is needed */
const u8 *ds_overlay(s32 number, u32 address, u32 n);
/* unpacks what was packed twice: count bytes at an offset, that hold runs in which repeats are; free it */
u8 *ds_unpack_twice(const DsFile *file, u32 offset, u32 count, u32 *size);
/* one of the card's own files by its path */
const u8 *ds_card_file(const char *path, u32 *size);
/* n bytes at a place in the program of the console's second processor, which runs the sound */
const u8 *ds_sound_program(u32 at, u32 n);
/* a text by its number, in a language's file of texts, as Latin letters without marks above them */
char *ds_text(s32 file, u32 number);

#endif
