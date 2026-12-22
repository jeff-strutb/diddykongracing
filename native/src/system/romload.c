/* romload.c: the small tables of the game (assets), each a record of its own: assets.h says what
 * each one is. Everything else that was a file of the cartridge is asked for with packFile and
 * packCopy (files.h) where it is used.
 */
#include "assets.h"

#define COLOUR_ASSETS 0x7F7F7FFF        /* who asked for the memory */

static void *gOwnAssets[ASSET_COUNT];   /* the copies play writes to */

/* a number that does not exist stands for the first */
static s32 assetNumber(s32 index) {
    if (index < 0 || index >= ASSET_COUNT) {
        return 0;
    }
    return index;
}

/* @implements 0x8001E29C us assetGet
   WHAT IT DOES: gives one of the small tables, to be read only
   HOW: by its number; a number that does not exist gives the first
   WAITS: no
   entry: the number; exit: the table */
const void *assetGet(s32 index) {
    return packFile(PACK_ASSET, assetNumber(index));
}

/* WHAT IT DOES: gives the one copy of a small table that play writes to
   HOW: made when it is first asked for and kept for the whole run, so all who ask for a number
   get the same one, with what was written into it before
   WAITS: no
   entry: the number; exit: the table */
void *assetOwn(s32 index) {
    index = assetNumber(index);
    if (gOwnAssets[index] == NULL) {
        gOwnAssets[index] = packCopy(PACK_ASSET, index, COLOUR_ASSETS, 0, NULL);
    }
    return gOwnAssets[index];
}
