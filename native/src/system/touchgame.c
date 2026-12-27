/* touchgame.c: what the touch controls have to know of the game (platform/os/touch.c asks before each
 * reading of the controllers): whether player 1 is at the wheel, of what, and with which item.
 */
#include "game.h"
#include "assets.h"
#include "racer.h"
#include "menuselect.h"
#include "files.h"
#include "font.h"
#include "racehud.h"
#include "textures.h"
#include "dkr_touch.h"

#define MODE_RACE 0
#define MODE_MENU 1

#define RACE_HUB 5                      /* levelGetType: the island and the worlds' halls */

#define MENU_TRACK_ENTRY 5
#define MENU_GHOSTS 24
#define VEHICLE_FLYING 2
#define PAK_LIST_UP 2                   /* gPakCheckState */

#define BOOST_TICKS 30                  /* racerStartBoost: A counts so long before the start, and not sooner */

#define LETTERS 2                       /* the large font */
#define NO_GLYPH 255
#define WOOD 1180                       /* of PACK_TEXTURE_2D */

#define STANDS 0.5f                     /* slower than this ahead: the brake becomes the reverse gear */

/* DkrTouchGame.item, by what the item does */
#define ITEM_BOOST 0
#define ITEM_FIRE 1
#define ITEM_DROP 2
#define ITEM_SHIELD 3
#define ITEM_MAGNET 4

/* DkrTouchGame.colour is the balloon's, or this */
#define COLOUR_EGG 5

extern s32 gGameMode;
extern s8 gPaused;
extern s8 gMenuReadsStick;
extern s8 gAfterRace;
extern s32 gMenuId;
extern s32 gPakCheckState;
extern s32 gPakMessage;
extern s32 gFontCount;
extern HudElement gHudStart[];

/* itemKind: what the racer's balloon would do now, -1 without one */
static s32 itemKind(Racer *racer) {
    static const s8 kinds[] = {
        ITEM_FIRE, ITEM_FIRE, ITEM_DROP, ITEM_DROP, ITEM_BOOST, ITEM_MAGNET, ITEM_MAGNET, ITEM_MAGNET,
        ITEM_BOOST, -1, ITEM_DROP, ITEM_DROP, ITEM_SHIELD, ITEM_SHIELD, ITEM_SHIELD, ITEM_BOOST,
    };
    const s8 *items;
    s32 item;

    if (racer->heldObject != NULL) {    /* an egg */
        return ITEM_DROP;
    }
    if (racer->balloonUses <= 0) {
        return -1;
    }
    items = assetGet(ASSET_BALLOON_WEAPONS);
    item = items[racer->balloonKind * 10 + racer->balloonLevel * 2];
    return item >= 0 && item < (s32) sizeof(kinds) ? kinds[item] : -1;
}

/* menuGoesBack: whether B leads out of the open menu */
static s32 menuGoesBack(void) {
    switch (gMenuId) {
        case MENU_CHARACTER_SELECT:
        case MENU_TRACK_ENTRY:
        case MENU_FILE_SELECT:
        case MENU_MAGIC_CODES:
        case MENU_MAGIC_CODES_LIST:
        case MENU_OPTIONS:
        case MENU_AUDIO_OPTIONS:
        case MENU_SAVE_OPTIONS:
        case MENU_TRACK_SELECT:
        case MENU_GAME_SELECT:
        case MENU_GHOSTS:
        case MENU_NETWORK:
            return TRUE;
        case MENU_PAK_CHECK:
            /* the pak's list alone: before it the game's name is up, and a message ends by itself */
            return gPakCheckState == PAK_LIST_UP && gMenuDelay == 0 && gPakMessage == 0;
    }
    return FALSE;
}

/* touchGlyph: a letter of the large font
   entry: the character; exit: where it is */
void touchGlyph(s32 c, struct DkrTouchGlyph *g) {
    const Font *font;
    const FontGlyph *glyph;
    const Texture *texture;
    s32 id;

    font = &((const FontFile *) packFile(PACK_FONTS, 0))->fonts[LETTERS];
    memset(g, 0, sizeof(*g));
    g->advance = font->spaceWidth;
    if (c <= ' ' || c >= ' ' + FONT_GLYPHS) {
        return;
    }
    glyph = &font->glyphs[c - ' '];
    if (glyph->texture == NO_GLYPH) {
        return;
    }
    id = font->textureIds[glyph->texture] & 0xFFFF;
    texture = packFile(id & ID_2D ? PACK_TEXTURE_2D : PACK_TEXTURE_3D, id & ~ID_2D);
    g->image = texture->image;
    g->u = glyph->u;
    g->v = glyph->v;
    g->w = glyph->width;
    g->h = glyph->height;
    g->x = glyph->x;
    g->y = glyph->y;
    g->advance = glyph->advance;
}

/* touchWood: the wood of the world's signs and doors
   entry: nothing; exit: its picture */
const struct DkrImage *touchWood(void) {
    return ((const Texture *) packFile(PACK_TEXTURE_2D, WOOD))->image;
}

/* touchPicture: a picture of the race display, put together from its textures
   entry: TOUCH_ITEM and DkrTouchGame.picture, or TOUCH_USES and how many; where to put it
   exit: its colours and size; 1, or 0 when there is none */
s32 touchPicture(s32 what, s32 n, u32 *rgba, s32 *w, s32 *h) {
    const s16 *list;
    const SpriteHeader *header;
    const Texture *texture;
    const DkrImage *image;
    s32 element;
    s32 left, top, right, bottom;
    s32 first, last;
    s32 i, x, y;

    element = what == TOUCH_USES ? HUD_ITEM_COUNT : n == TOUCH_EGG ? HUD_EGG : HUD_ITEM;
    n = what == TOUCH_USES ? n - 1 : n == TOUCH_EGG ? 0 : n;
    list = packFile(PACK_HUD_LIST, 0);
    i = list[gHudStart[element].asset];
    if ((i & HUD_KIND) == HUD_IS_TEXTURE) {
        texture = packFile(PACK_TEXTURE_3D, i & HUD_NUMBER);
        if (texture == NULL || n < 0 || n >= TEXTURE_FRAMES(texture)) {
            return FALSE;
        }
        image = texture[n].image;
        if (image->w > TOUCH_PICTURE || image->h > TOUCH_PICTURE) {
            return FALSE;
        }
        *w = image->w;
        *h = image->h;
        memcpy(rgba, image->rgba, image->w * image->h * sizeof(u32));
        return TRUE;
    }
    header = (i & HUD_KIND) == HUD_IS_SPRITE ? packFile(PACK_SPRITE, i & HUD_NUMBER) : NULL;
    if (header == NULL || n < 0 || n >= header->frames) {
        return FALSE;
    }
    first = header->baseTexture + header->starts[n];
    last = header->baseTexture + header->starts[n + 1];
    left = top = 0x7FFF;
    right = bottom = -0x7FFF;
    for (i = first; i < last; i++) {
        texture = packFile(PACK_TEXTURE_3D, i);
        left = MIN(left, texture->spriteX);
        top = MIN(top, texture->spriteY);
        right = MAX(right, texture->spriteX + texture->image->w);
        bottom = MAX(bottom, texture->spriteY + texture->image->h);
    }
    *w = right - left;
    *h = bottom - top;
    if (first >= last || *w > TOUCH_PICTURE || *h > TOUCH_PICTURE) {
        return FALSE;
    }
    memset(rgba, 0, *w * *h * sizeof(u32));
    for (i = first; i < last; i++) {
        texture = packFile(PACK_TEXTURE_3D, i);
        image = texture->image;
        for (y = 0; y < image->h; y++) {
            for (x = 0; x < image->w; x++) {
                if (dkr_rgba_a(image->rgba[y * image->w + x]) != 0) {
                    rgba[(texture->spriteY - top + y) * *w + texture->spriteX - left + x] = image->rgba[y * image->w + x];
                }
            }
        }
    }
    return TRUE;
}

/* raceIsOpen: whether a race is on, with nothing over it */
static s32 raceIsOpen(void) {
    return gGameMode == MODE_RACE && !gPaused && !netOverlayIsOpen() && !gAfterRace && (!cameraInCutscene() || raceCountdown());
}

/* playerAtWheel: the racer a player drives himself now, or NULL */
static Racer *playerAtWheel(s32 player) {
    Object *obj;
    Racer *racer;

    obj = racerGetByPlayer(player);
    if (obj == NULL || obj->data.racer == NULL) {
        return NULL;
    }
    racer = obj->data.racer;
    return racer->playerIndex == -1 || racer->finished || racer->door != NULL ? NULL : racer;
}

/* touchDrives: whether anybody is at the wheel, and no menu or talk takes the sticks for its cursor */
s32 touchDrives(void) {
    s32 reads;
    s32 i;

    reads = gMenuReadsStick;
    gMenuReadsStick = FALSE;
    if (!reads && raceIsOpen()) {
        for (i = 0; i < 4; i++) {
            if (playerAtWheel(i) != NULL) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* touchGame: see DkrTouchGame
   entry: where to put it, all 0; exit: it is filled */
void touchGame(struct DkrTouchGame *g) {
    Racer *racer;

    g->ready = gFontCount > 0;
    g->language = g->ready ? menuLanguage() : 0;
    g->picture = -1;
    g->item = -1;
    g->colour = -1;
    g->race = gGameMode == MODE_RACE;
    if (!g->race) {
        g->back = gGameMode == MODE_MENU && menuGoesBack();
        return;
    }
    racer = raceIsOpen() ? playerAtWheel(0) : NULL;
    if (racer == NULL) {
        return;
    }
    g->drive = TRUE;
    if (raceCountdown() != 0) {
        if (racer->startPressed || !hudIsInPlace()) {
            g->start = 3;
        } else {
            g->start = raceCountdown() < BOOST_TICKS ? 2 : 1;
        }
    }
    g->plane = racer->vehicle == VEHICLE_FLYING;
    g->slow = racer->forwardSpeed > -STANDS;
    g->item = itemKind(racer);
    if (g->item >= 0) {
        g->colour = racer->heldObject != NULL ? COLOUR_EGG : racer->balloonKind;
        g->picture = racer->heldObject != NULL ? TOUCH_EGG : racer->balloonKind * 3 + racer->balloonLevel;
        g->uses = racer->heldObject != NULL ? 1 : racer->balloonUses;
    }
    g->horn = levelGetType() == RACE_HUB;
}
