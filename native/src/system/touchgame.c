/* touchgame.c: what the touch controls have to know of the game (platform/os/touch.c asks before each
 * reading of the controllers): whether player 1 is at the wheel, of what, and with which item.
 */
#include "game.h"
#include "assets.h"
#include "racer.h"
#include "menuselect.h"
#include "dkr_touch.h"

#define MODE_RACE 0
#define MODE_MENU 1

#define RACE_HUB 5                      /* levelGetType: the island and the worlds' halls */

#define MENU_TRACK_ENTRY 5
#define MENU_GHOSTS 24
#define VEHICLE_FLYING 2
#define PAK_LIST_UP 2                   /* gPakCheckState */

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
extern s8 gAfterRace;
extern s32 gMenuId;
extern s32 gPakCheckState;
extern s32 gPakMessage;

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
        case MENU_KEYS:
            return TRUE;
        case MENU_PAK_CHECK:
            /* the pak's list alone: before it the game's name is up, and a message ends by itself */
            return gPakCheckState == PAK_LIST_UP && gMenuDelay == 0 && gPakMessage == 0;
    }
    return FALSE;
}

/* touchGame: see DkrTouchGame
   entry: where to put it, all 0; exit: it is filled */
void touchGame(struct DkrTouchGame *g) {
    Object *obj;
    Racer *racer;

    g->item = -1;
    g->colour = -1;
    g->race = gGameMode == MODE_RACE;
    if (!g->race) {
        g->back = gGameMode == MODE_MENU && menuGoesBack();
        return;
    }
    if (gPaused || gAfterRace || (cameraInCutscene() && !raceCountdown())) {
        return;
    }
    obj = racerGetByPlayer(0);
    if (obj == NULL || obj->data.racer == NULL) {
        return;
    }
    racer = obj->data.racer;
    if (racer->playerIndex == -1 || racer->finished || racer->door != NULL) {
        return;
    }
    g->drive = TRUE;
    g->plane = racer->vehicle == VEHICLE_FLYING;
    g->slow = racer->forwardSpeed > -STANDS;
    g->item = itemKind(racer);
    if (g->item >= 0) {
        g->colour = racer->heldObject != NULL ? COLOUR_EGG : racer->balloonKind;
    }
    g->horn = levelGetType() == RACE_HUB;
}
