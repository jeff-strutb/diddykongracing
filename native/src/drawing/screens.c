/* screens.c: whole pictures of 320 by 240. Nothing in the game calls either.
 */
#include "game.h"
#include "textures.h"

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240

extern Gfx gScreenModeDL[];

/* @implements 0x8007F640 us screenLoad
   WHAT IT DOES: finds one of the pictures
   HOW: a wrong number gives the first
   WAITS: no
   entry: number; exit: the picture, NULL when there are none (unreached) */
const DkrImage *screenLoad(s32 screen) {
    if (screen < 0 || screen >= packCount(PACK_SCREEN)) {
        screen = 0;
    }
    return packFile(PACK_SCREEN, screen);
}

/* @implements 0x8007F714 us screenDraw
   WHAT IT DOES: draws a picture over the whole screen
   HOW: one rectangle. The way to draw copies four texels at a time, so the step across is four
   WAITS: no
   entry: display list, picture; exit: the list, longer (unreached) */
void screenDraw(Gfx **dlist, const DkrImage *screen) {
    gSPShortList((*dlist)++, gScreenModeDL, 2);
    gxBindTexture((*dlist)++, 0, screen, 0, 0, GX_TX_CLAMP, GX_TX_CLAMP, 0, 0, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gSPTextureRectangle((*dlist)++, 0, 0, SCREEN_WIDTH << 2, SCREEN_HEIGHT << 2, 0, 0, 0, 4 << 10, 1 << 10);
}
