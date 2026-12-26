/* backdropinfo.cpp: the backgrounds of maps and menus by number: a palette and up to four layers of tiles, whose files
   are loaded here for whoever shows them. */
#include "ds.h"
#include "nitro.h"
#include "coursemap.h"

extern "C" {

#define LAYER_USED 1
#define BACKDROPS_END 0x5C

typedef struct {
    u8 flags, priority;
    s16 screenFile, tilesFile, mapFile;          /* 2, 4, 6: 0 for none; the blocks, the characters, the map of blocks */
    s32 speed;
    s16 x, y;
} BackdropSourceLayer;                          /* 10 */
typedef struct { u16 id; s16 paletteFile; BackdropSourceLayer layers[4]; } BackdropSource;     /* 44 */

extern BackdropSource backdropSources[];

void *assetGet(s32 file);

/* @implements main:0205A524 ds backdropLayer */
BackdropLayer *backdropLayer(BackdropInfo *self, s32 layer)
{
    return &self->layers[layer];
}

/* @draft main:0205A530 ds backdropFind */
BackdropSource *backdropFind(s32 id)
{
    u16 found = backdropSources[0].id;
    BackdropSource *source = backdropSources;

    while (found != BACKDROPS_END) {
        if (found == id)
            return source;
        source++;
        found = source->id;
    }
    return NULL;
}

/* @implements main:0205A558 ds backdropLoad */
void backdropLoad(s32 id, BackdropInfo *out)
{
    BackdropSource *source = backdropFind(id);

    out->id = id;
    out->palette = NULL;
    if (source->paletteFile != 0)
        out->palette = assetGet(source->paletteFile);
    for (s32 i = 0; i < 4; i++) {
        BackdropSourceLayer *from = &source->layers[i];
        BackdropLayer *layer = &out->layers[i];

        layer->flags = 0;
        if (from->flags & LAYER_USED) {
            layer->flags = from->flags;
            layer->priority = from->priority;
            layer->speed = from->speed;
            layer->x = from->x;
            layer->y = from->y;
            layer->screen = NULL;
            if (from->screenFile != 0)
                layer->screen = assetGet(from->screenFile);
            layer->tiles = NULL;
            if (from->tilesFile != 0)
                layer->tiles = assetGet(from->tilesFile);
            layer->map = NULL;
            if (from->mapFile != 0)
                layer->map = assetGet(from->mapFile);
        }
    }
}

}
