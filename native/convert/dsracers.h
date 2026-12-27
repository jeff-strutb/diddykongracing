/* dsracers.h: what the converter's other files have to do for the racers of the DS cartridge (dsracers.c). */
#ifndef DSRACERS_H
#define DSRACERS_H
#include "types.h"
#include "actor.h"
#include "game.h"
#include "objectmap.h"
#include "racers.h"

/* objects.c: a header like one of this cartridge's for a model of its own, which is there models times: the
 * headers are made in the order of their objects' numbers (racers.h) */
void conv_header_like(s32 like, s32 model, s32 models, f32 scale);

/* objects.c: a header like that of one of this cartridge's vehicles, without its parts, for a racer with some
 * of this cartridge's large models and the shadow of the header body (src/objects/bigracer.c) */
#define BIG_RADIUS 300
void conv_header_big(s32 like, s32 body, const s32 *models, s32 count, f32 scale);

/* dsracers.c: a sky of the DS cartridge: its model and a header like one of this cartridge's, whose number
 * comes back */
s32 conv_dssky(s32 file, s32 like);

/* objects.c: the number and the scale of a model a header of this cartridge names, and how many it does */
s32 conv_header_model(s32 header, s32 which, f32 *scale, s32 *count);

/* objects.c: the new ones take their places among the others where they are chosen. The map has so much room
 * behind its so many bytes of entries */
#define SELECT_STEPS (NEW_RACERS - NEW_RACERS_FREE + 1) /* how far the new ones can be won */
#define CONV_SELECT_MORE(entries) ((SELECT_STEPS - 1) * (s32) (entries) \
                                   + SELECT_STEPS * SELECT_SETS * NEW_RACERS * (s32) sizeof(ActorKey))
void conv_select_places(ObjectMap *map);

/* What models.c leaves room for in a model of this cartridge: nothing but for a racer's vehicle, which gets
 * what the DS cartridge bolts on to its own. Made before the model's record is begun, and put in before its
 * end */
typedef struct ModelMore {
    s32 textures;
    s32 vertices;
    s32 triangles;
    s32 batches;
} ModelMore;
void conv_dsparts_make(s32 model, ModelMore *more);
void conv_dsparts_add(ObjectModel *model);

/* a new one as he stands to be chosen: his row of that cartridge's table */
#define SELECT_MODEL 0x00
#define SELECT_IDLE 0x02
#define SELECT_CHOSEN 0x04
#define SELECT_SIZE 0x20                /* 0x1000: as large as it is made */
#define SELECT_VOICE 0x18               /* what he says when he is chosen */
const u8 *conv_select_row(s32 racer);
s32 conv_racer_number(s32 racer);       /* his number on that cartridge */

/* dstunes.c: what the new ones say, NEW_VOICES of each (racers.h) */
typedef struct DsVoice {
    const s16 *samples;
    s32 count;
    f32 rate;                           /* samples a second */
} DsVoice;
s32 conv_dsvoices(DsVoice *voices);     /* how many: 0 without that cartridge */

/* dsportraits.c: the number of the texture that is his portrait, -1: there is no such cartridge */
s32 conv_portrait(s32 racer);
/* tables.c: the number of the texture that is one of the menus' pictures */
s32 conv_menu_picture(s32 picture);

#endif
