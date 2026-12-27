/* dstrack.h: the tracks of the Nintendo DS cartridge as levels of this game (dstrack.c). */
#ifndef DSTRACK_H
#define DSTRACK_H
#include "convert.h"

/* how many there are: none when the build has not that cartridge */
s32 dstrack_count(void);
/* a track's name by the language as menuLanguage gives it, in the pack's memory */
const char *dstrack_name(s32 track, s32 language);
struct DsLid;
/* a kind of ground there as LevelTexture.surface names it */
s32 dstrack_surface(s32 kind, s32 track);
/* dsdrive.c: what the wheels and the walls of that game are tried against, for a level made of a track's shape */
void conv_dsground(s32 number, s32 shape, s32 track, const struct DsLid *lids, s32 lidCount, const u8 *water,
                   const struct DsVec *flight, s32 flightCount);
/* the same for a level of this cartridge, from its finished shape */
void conv_dsground_like(s32 number, const struct LevelModel *level);
/* the places of a path that goes round, in a file of that cartridge's places; exit: how many */
s32 conv_ds_path(s32 file, s32 path, f32 (*nodes)[3], s32 most);
/* all their records but the names; after those of this game's own cartridge */
void conv_dstracks(void);

/* the kinds of objects they add to this game's, the scenery and the sky, and the first number they have */
#define DSTRACK_SCENERY 305
s32 dstrack_object_count(void);
/* convert/objects.c: a kind of object that is a flat picture turned to the view, made after another
 * of the cartridge's; its number is the next one. shadow is its shadow's scale */
void conv_scenery(s32 like, s32 sprite, f32 scale, f32 shadow);

/* what a track of that cartridge has besides a header of this one's */
typedef struct BonusLevel {
    s32 number;                         /* from 1 */
    u16 firstRace[3];                   /* the records of a new game, by vehicle */
    u16 firstLap[3];
    f32 skyScale;                       /* as LevelHeader has these */
    FogTable fogTable;
} BonusLevel;

/* convert/tables.c: how many levels the cartridge has, a level's header there, 0xC4 bytes, and the
 * record made from one; bonus: NULL for the cartridge's own */
s32 conv_level_count(void);
const u8 *conv_level_header(s32 number);
void conv_level(const u8 *from, s32 number, const BonusLevel *bonus);

/* the map in the race display: its picture's size, how far it stands from the display's edge, and the
 * length hudPlaceMapMark counts in */
#define MAP_WIDTH 72
#define MAP_HEIGHT 62
#define MAP_MARGIN 10
#define MAP_UNIT 60

#endif
