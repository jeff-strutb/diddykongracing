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
void conv_dsportraits(void);    /* dsportraits.c: the portraits of the racers only the DS cartridge has */
void conv_objects(void);        /* objects.c: object headers, kinds and maps */
void conv_tables(void);         /* tables.c: every other table: level headers, names, texts, assets,
                                   lists, weather, particles, ghosts */
/* dslevels.c: makes a level's model with the shape the DS cartridge has for it; FALSE: it has none, or
 * there is no such cartridge */
s32 conv_dslevel(s32 number);
/* models.c: a level's model as the cartridge has it, unpacked */
const u8 *conv_level_model(s32 number, u32 *size);
/* an object that moves the texture of one batch: where it stands, the batch in the block there */
typedef struct LevelMover {
    s16 x;
    s16 y;
    s16 z;
    s16 batch;
} LevelMover;
#define MOVERS 8                        /* the most a level has */
/* objects.c: which of a level model's textures are moved by an object of one of its levels, and the batches
 * that are, whose number comes back */
s32 conv_moved(s32 model, u8 *moved, s32 count, LevelMover *movers);
/* dslevels.c: the texture of a batch that is moved, in the shape of the DS cartridge; -1: the level's model
 * has its own shape */
s32 conv_dslevel_moved(s32 model, const LevelMover *mover);
/* dslevels.c: where an object of a level stands when the level's model has the DS cartridge's shape; hangs:
 * it keeps its height */
void conv_dslevel_place(s32 model, s32 hangs, s32 size, s32 turn, s16 *place);
/* dslevels.c: the ground under a place of an animal's way, in that shape; FALSE: there is none */
s32 conv_dslevel_ground(s32 model, f32 x, f32 y, f32 z, f32 *height);
/* dsways.c: leads what goes a way of its own past that shape's walls, in the object map with this number; behaviours:
 * of all objects. conv_dsways_room: the bytes such a map may need more */
struct ObjectMap;
void conv_dsways(struct ObjectMap *map, const s8 *behaviours, s32 number, s32 model);
u32 conv_dsways_room(s32 number);
/* puts a plant or a fish that would be in the rock elsewhere; FALSE: it is not one of those */
s32 conv_dsways_place(s32 number, s32 model, s16 *place);
/* dslevels.c: what a level's header says of its model, when that has the DS cartridge's shape: the grid the
 * moving water lies on, and a sky where a roof is gone */
struct LevelHeader;
void conv_dslevel_header(s32 model, struct LevelHeader *level);
void conv_dsdrive(void);        /* dsdrive.c: how the racers of the DS cartridge drive */
void conv_dstracks(void);       /* dstrack.c: the tracks of the DS cartridge, if there is one */
void conv_dsracers(void);       /* dsracers.c: the racers only the DS cartridge has */
void conv_dsfilm(void);         /* dsfilm.c: the film the DS cartridge's story begins with */
void conv_dstunes(void);        /* dstunes.c: the tunes of those tracks and that film */
s32 conv_tune_count(void);      /* sounds.c: how many tunes this game's cartridge has; the DS one's come after */
void conv_sounds(void);         /* sounds.c: banks, sequences, sound tables; samples as PCM */
void conv_program(void);        /* program.c: what is CONVERTED and of no file: the cartridge's sum */
void conv_check(void);          /* program.c: whether every CONVERTED variable has been set */

/* A thing's looks: how far it reaches from its place, in its own units: left, right, bottom, top. Of a sprite what is
 * not clear counts, in all its frames */
void conv_sprite_box(s32 sprite, f32 *box);     /* textures.c */
void conv_object_box(s32 model, f32 *box);      /* models.c: of an object's model */
s32 conv_kind_header(s32 object);               /* objects.c: the header of a kind of object */

/* big-endian reads from a file's bytes */
static inline u16 be16(const u8 *p) { return (u16) (p[0] << 8 | p[1]); }
static inline u32 be32(const u8 *p) { return (u32) p[0] << 24 | (u32) p[1] << 16 | (u32) p[2] << 8 | p[3]; }
static inline f32 bef32(const u8 *p) { u32 v = be32(p); f32 f; memcpy(&f, &v, 4); return f; }

/* convert/program.c: the display list command at an address of the program's data, two words
 * there, made native (os/lift.c calls it for every Gfx the program declares) */
void conv_command(Gfx *to, u32 address);

#endif
