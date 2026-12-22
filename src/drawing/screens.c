/* screens.c: whole pictures of 320 by 240 from the ROM. Nothing in the game calls either.
 */
#include "game.h"

/* this file adds the offset as a number, after the cast */
#undef OS_K0_TO_PHYSICAL
#define OS_K0_TO_PHYSICAL(x) ((u32) (x) + 0x80000000)

#define FILE_SCREENS 10
#define FILE_SCREEN_TABLE 11
#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define STRIP 6                         /* lines the texture memory holds at once */
#define CLAMP 2

extern Gfx gScreenModeDL[];

void *romLoadFile(u32 file);
s32 romLoadPart(u32 file, void *data, s32 offset, s32 size);
void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void debugPrintf(const char *format, ...);

/* @implements 0x8007F640 us screenLoad
   WHAT IT DOES: loads one of the pictures
   HOW: a table of starts, ended by -1, says where; a wrong number gives the first; without any
   picture the answer is an address in the middle of memory
   WAITS: for the DMA
   entry: number; exit: the picture, 16 bytes before its texels (unreached) */
u8 *screenLoad(s32 screen) {
    u8 *data;
    s32 count;
    s32 start;
    s32 size;
    s32 *table;

    table = romLoadFile(FILE_SCREEN_TABLE);
    count = 0;
    while (table[count] != -1) {
        count++;
    }
    count--;
    if (count == 0) {
        memFree(table);
        return (u8 *) 0x80100000;
    }
    if (screen < 0 || screen >= count) {
        debugPrintf("SCREEN: No out of range!!\n");
        screen = 0;
    }
    start = table[screen];
    size = table[screen + 1] - start;
    data = memAllocSafe(size, 0x0000FFFF);
    romLoadPart(FILE_SCREENS, data, start, size);
    memFree(table);
    return data;
}

/* @implements 0x8007F714 us screenDraw
   WHAT IT DOES: draws a picture over the whole screen
   HOW: 40 strips of six lines, each loaded as a block of 320 by 6 texels
   and drawn four texels at a time, as copying to the frame buffer goes
   WAITS: no
   entry: display list, picture; exit: the list, longer (unreached) */
void screenDraw(Gfx **dlist, u8 *screen) {
    s32 y;

    gDma1p((*dlist)++, G_DMADL, OS_K0_TO_PHYSICAL(gScreenModeDL), 2 * sizeof(Gfx), 2);
    screen += 16;
    y = 0;
    while (y < SCREEN_HEIGHT) {
        gDPSetTextureImage((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, OS_K0_TO_PHYSICAL(screen));
        gDPSetTile((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, 7, 0, CLAMP, 0, 0, CLAMP, 0, 0);
        gDPLoadSync((*dlist)++);
        gDPLoadBlock((*dlist)++, 7, 0, 0, SCREEN_WIDTH * STRIP - 1, 0);
        gDPPipeSync((*dlist)++);
        gDPSetTile((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH * 2 / 8, 0, 0, 0, CLAMP, 0, 0, CLAMP, 0, 0);
        gDPSetTileSize((*dlist)++, 0, 0, 0, (SCREEN_WIDTH - 1) << 2, (STRIP - 1) << 2);
        gSPTextureRectangle((*dlist)++, 0, y << 2, SCREEN_WIDTH << 2, (y + STRIP) << 2, 0, 0, 0, 4 << 10, 1 << 10);
        screen += SCREEN_WIDTH * STRIP * 2;
        y += STRIP;
    }
}
