/* convert.h: the build's converter: the cartridge's data made into the game's own
 * native records, once, when the game is built (diddykongracing --convert). Nothing
 * here is part of play.
 *
 * A file's record and all it points at are allocated from the pack between
 * dkr_pack_begin(file) and dkr_pack_end(record), file being its PACK_ID (files.h). */
#ifndef CONVERT_H
#define CONVERT_H
#include "game.h"
#include "dkr_core.h"
#include "dkr_image.h"
#include "pack.h"

/* convert/files.c: file n (0..49) of the cartridge's table as it lies there, and how many
 * bytes; kept for the converter's whole run */
const u8 *conv_file(s32 file, u32 *size);
/* the build ends here: the cartridge holds something the converter does not know */
void conv_stop(const char *format, ...) __attribute__((noreturn, format(printf, 1, 2)));

/* convert/unpack.c: packed bytes as they are unpacked; the memory is the converter's own */
u8 *conv_unpack(const u8 *packed, u32 packed_size, u32 *size);

/* Each makes all the records of its kinds (PACK_... of files.h), in this order. Between them
 * dkr_lift fills the program's data */
void conv_textures(void);       /* textures.c: textures, sprites, screens, fonts */
void conv_models(void);         /* models.c: level models, object models and their motions */
void conv_objects(void);        /* objects.c: object headers, kinds and maps */
void conv_tables(void);         /* tables.c: every other table: level headers, names, texts, assets,
                                   lists, weather, particles, ghosts */
void conv_sounds(void);         /* sounds.c: banks, sequences, sound tables; samples as PCM */
void conv_program(void);        /* program.c: what is CONVERTED and of no file: the cartridge's sum */
void conv_check(void);          /* program.c: whether every CONVERTED variable has been set */

/* big-endian reads from a file's bytes */
static inline u16 be16(const u8 *p) { return (u16) (p[0] << 8 | p[1]); }
static inline u32 be32(const u8 *p) { return (u32) p[0] << 24 | (u32) p[1] << 16 | (u32) p[2] << 8 | p[3]; }
static inline f32 bef32(const u8 *p) { u32 v = be32(p); f32 f; memcpy(&f, &v, 4); return f; }

/* convert/program.c: the display list command at an address of the program's data, two words
 * there, made native (os/lift.c calls it for every Gfx the program declares) */
void conv_command(Gfx *to, u32 address);

#endif
