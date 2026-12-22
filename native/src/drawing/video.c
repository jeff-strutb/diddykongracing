/* video.c: the picture's size as the game counts it. What it is shown at, how large the window is and
 * when a picture is shown are the platform's (machine.h).
 */
#include "game.h"

#define PICTURE_WIDTH 320
#define PICTURE_HEIGHT 240

extern s32 gVideoRefreshRate;           /* ticks a second */
extern f32 gVideoAspect;                /* the width of the 320 by 240 for its height */

/* @implements 0x8007A310 us videoInit
   WHAT IT DOES: sets the numbers others count by
   HOW: those of an NTSC television
   WAITS: no
   entry: nothing; exit: gVideoRefreshRate, gVideoAspect */
void videoInit(void) {
    gVideoRefreshRate = 60;
    gVideoAspect = 1.33333334f;
}

/* @implements 0x8007A520 us videoGetSize
   WHAT IT DOES: the size of the picture the game counts in, which lies in the window's middle
   HOW: both halves in one word
   WAITS: no
   entry: nothing; exit: height << 16 | width */
u32 videoGetSize(void) {
    return PICTURE_HEIGHT << 16 | PICTURE_WIDTH;
}

/* What the window shows, counted in the same pixels: from left and top, which are 0 or less, to right
 * and bottom, which are 320 and 240 or more. Whole pixels, the last ones in part outside. */
void videoGetEdges(s32 *left, s32 *top, s32 *right, s32 *bottom) {
    f32 wide;
    f32 tall;
    s32 more;

    MachineView(&wide, &tall);
    more = ceilf((wide - 1.0f) * (PICTURE_WIDTH / 2));
    *left = -more;
    *right = PICTURE_WIDTH + more;
    more = ceilf((tall - 1.0f) * (PICTURE_HEIGHT / 2));
    *top = -more;
    *bottom = PICTURE_HEIGHT + more;
}
