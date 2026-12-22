/* framecopy.c: the black bars between the parts of a divided screen, for two to four players.
 */
#include "game.h"
#include "level.h"

#define VIEW_TWO 1                      /* one above the other */
#define VIEW_THREE 2
#define VIEW_FOUR 3
#define RACE_CHALLENGE 0x40
#define FILL_BLACK GPACK_RGBA5551(0, 0, 0, 1)
#define G_RM_XLU_SURF 0x00404240
#define COMBINE_PRIM_0 0xFFFFFF
#define COMBINE_PRIM_1 0xFFFDF6FB

u32 videoGetSize(void);
s32 cameraGetLayout(void);
LevelHeader *levelGetHeader(void);
s8 hudGetMapMode(void);

/* @implements 0x80077050 us viewDrawBars
   WHAT IT DOES: draws the bars between the players' views
   HOW: filled rectangles; with three players the fourth quarter is blacked out when it holds no
   view
   WAITS: no
   entry: display list; exit: the same, longer */
void viewDrawBars(Gfx **dlist) {
    u32 size;
    u32 width;
    u32 height;
    u32 x;
    u32 y;
    u32 barWidth;
    u32 barHeight;
    LevelHeader *level;

    size = videoGetSize();
    height = size >> 16;
    width = size & 0xFFFF;
    barWidth = width >> 8;
    barHeight = height >> 7;
    gDPSetCycleType((*dlist)++, G_CYC_FILL);
    gDPSetFillColor((*dlist)++, FILL_BLACK << 16 | FILL_BLACK);
    switch (cameraGetLayout()) {
        case VIEW_TWO:
            y = (height >> 1) - barHeight;
            gDPFillRectangle((*dlist)++, 0, y, width, y + barHeight);
            break;
        case VIEW_THREE:
            level = levelGetHeader();
            if (hudGetMapMode() != 0 || (level->raceType & RACE_CHALLENGE)) {
                gDPFillRectangle((*dlist)++, width >> 1, height >> 1, width, height);
            }
        case VIEW_FOUR:
            y = (height >> 1) - barHeight;
            gDPFillRectangle((*dlist)++, 0, y, width, y + barHeight);
            x = (width >> 1) - barWidth;
            gDPFillRectangle((*dlist)++, x, 0, x + barWidth, height);
            break;
    }
}

/* @implements 0x80077268 us viewDrawWideBars
   WHAT IT DOES: draws wider bars between the players' views, in a colour of no opacity
   HOW: like viewDrawBars, four times as wide and through the blender
   WAITS: no
   entry: display list; exit: the same, longer */
void viewDrawWideBars(Gfx **dlist) {
    u32 size;
    u32 width;
    u32 height;
    u32 barHeight;
    u32 barWidth;
    u32 y;
    u32 x;

    size = videoGetSize();
    height = size >> 16;
    width = size & 0xFFFF;
    barHeight = ((height >> 7) << 1) * 2;
    barWidth = ((width >> 8) << 1) * 2;
    gDPSetCycleType((*dlist)++, G_CYC_1CYCLE);
    gDPSetCombine((*dlist)++, COMBINE_PRIM_0, COMBINE_PRIM_1);
    gDPSetRenderMode((*dlist)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetPrimColor((*dlist)++, 0, 0, 0, 0, 0, 0);
    switch (cameraGetLayout()) {
        case VIEW_TWO:
            y = (height >> 1) - (barHeight >> 1);
            gDPFillRectangle((*dlist)++, 0, y, width, y + barHeight);
            break;
        case VIEW_THREE:
        case VIEW_FOUR:
            y = (height >> 1) - (barHeight >> 1);
            gDPFillRectangle((*dlist)++, 0, y, width, y + barHeight);
            x = (width >> 1) - (barWidth >> 1);
            gDPFillRectangle((*dlist)++, x, 0, x + barWidth, height);
            break;
    }
}
