/* padnames.c: what the cartridge has no need of: whose game controller is whose. For three seconds
 * after one comes or goes the window's top left corner says each player's by name, over whatever is on.
 */
#include "menucalls.h"
#include "font.h"
#include "dkr_keys.h"

#define FONT_SMALL 1                    /* has every sign a name can have */
#define MARGIN 6
#define LINE_STEP 11
#define STRIP 0xA0                      /* how dark the strip behind a line is */

extern TextWindow *gTextWindows;

/* padNamesDraw: the lines there are now, none most of the time; the picture's last text
   entry: the display list; exit: it extended; the text's font and colours as they were */
void padNamesDraw(Gfx **dlist) {
    char lines[DKR_PADS][DKR_PAD_LINE];
    TextWindow kept;
    s32 count;
    s32 i;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    count = dkr_pads_news(lines);
    if (count == 0) {
        return;
    }
    videoGetEdges(&left, &top, &right, &bottom);
    kept = *gTextWindows;
    rcpStartDrawing(dlist);
    fontSelect(FONT_SMALL);
    fontSetColour(255, 255, 255, 0, 255);
    fontSetBackColour(0, 0, 0, STRIP);
    for (i = 0; i < count; i++) {
        fontDrawAt(dlist, left + MARGIN, top + MARGIN + i * LINE_STEP, lines[i], 0);
    }
    *gTextWindows = kept;
}
