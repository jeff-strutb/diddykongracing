/* files.h: the game's data as play finds it: native records the build's converter made
 * once (convert/), kept in the pack. Nothing is read, unpacked or byte-swapped in play.
 *
 * What was a file of the cartridge, or one entry of a file that held many, is one record
 * with an id: PACK_ID(kind, number). The record's type belongs to the header of its
 * subject (the comment beside each kind). A record's pointers are native pointers. */
#ifndef FILES_H
#define FILES_H
#include "types.h"

enum {
    PACK_TEXTURE_2D = 1,        /* n: texture number without its 0x8000; Texture[frames] (game.h) */
    PACK_TEXTURE_3D,            /* n: texture number; Texture[frames] */
    PACK_SPRITE,                /* n: sprite number; SpriteHeader (textures.h) */
    PACK_SCREEN,                /* n: company screen; (textures.h) */
    PACK_FONTS,                 /* 0: the fonts (font.h) */
    PACK_LEVEL_HEADER,          /* n: level; LevelHeader (level.h) */
    PACK_LEVEL_NAMES,           /* 0: (level.h) */
    PACK_AI,                    /* n: entry of the computer drivers' table (level.h) */
    PACK_LEVEL_MODEL,           /* n: level model; LevelModel (level.h) */
    PACK_OBJECT_MODEL,          /* n: object model; ObjectModel (model.h) */
    PACK_OBJECT_HEADER,         /* n: kind of object; ObjectHeader (game.h) */
    PACK_OBJECT_KINDS,          /* 0: object number to kind (objectmap.h) */
    PACK_OBJECT_MAP,            /* n: object map; ObjectMap (objectmap.h) */
    PACK_ASSET,                 /* n: what assetGet(n) gives (assets.h) */
    PACK_MENU_TEXT,             /* n: language; the menus' texts (menu.h) */
    PACK_TEXTBOX,               /* n: text number; (menu.h) */
    PACK_PICTURE_LIST,          /* 0: the menus' pictures (menu.h) */
    PACK_HUD_LIST,              /* 0: the race display's pictures (racehud.h) */
    PACK_WEATHER,               /* 0: (weather.h) */
    PACK_PARTICLE,              /* n: ParticleDesc (particle.h) */
    PACK_EMITTER,               /* n: EmitterDesc (particle.h) */
    PACK_PARTICLE_SPRITES,      /* 0: (particle.h) */
    PACK_GHOST,                 /* n: recorded ghost (save.h) */
    PACK_GHOST_COURSES,         /* 0: the table of them (save.h) */
    PACK_SOUND,                 /* n: PACK_SOUND_* of audio.h */
    PACK_FILM,                  /* 0: Film (film.h); only with the DS cartridge */
    PACK_TUNE,                  /* n: Tune (audio.h); only with the DS cartridge */
    PACK_DS_DRIVE,              /* 0: DsTables (dsdrive.h); only with the DS cartridge */
    PACK_DS_GROUND              /* n: level's model, DsGround (dsdrive.h); only with the DS cartridge */
};
#define PACK_ID(kind, n) ((u32) (kind) << 16 | (u16) (n))

/* platform/os/pack.c. The record: const, shared by all; NULL when there is none */
const void *packFile(u32 kind, s32 n);
/* one more than the highest number of a kind that has a record, 0 for none */
s32 packCount(u32 kind);
/* A private copy of a record and of all it points at inside its own file, for the game to
 * write to; its pointers into itself are moved with it. Only those: a pointer to what the
 * converter allocated outside any file (shared by many, const, as the object models' animations),
 * to another file or to a variable stays as it is. Free it with memFree. colour: as for
 * memAlloc. extra bytes, zero, follow it: *more says where (more may be NULL). */
void *packCopy(u32 kind, s32 n, u32 colour, size_t extra, void **more);
/* its size, without the extra */
size_t packSize(u32 kind, s32 n);
#endif
