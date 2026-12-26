/* screenWipe.cpp: the slanted wipe between the top and the bottom picture. The two screens show their halves through the
   hardware windows, and the edge of the windows is set anew for every line. */
#include "ds.h"
#include "nitro.h"

extern u8 wipeSwapping;                           /* the screens change places on every other frame */
extern u8 wipeOther;                           /* which screen has the right part */
extern fx32 wipePart;                         /* how far it has come, 0 to 1 */

#define WIPE_WAY 0x1C0                          /* 256 dots and the slant of 192 lines */

extern "C" {

fx32 fxClamp(fx32 x, fx32 lo, fx32 hi);
void wipeSetLine(s32 line);

/* @implements main:0201F51C ds wipeSetSwapping */
void wipeSetSwapping(u8 on)
{
    wipeSwapping = on;
}

/* @implements main:0201F528 ds wipeBeginFrame */
void wipeBeginFrame(s32 frame, fx32 part)
{
    wipePart = fxClamp(part, 0, FX_ONE);
    if (wipeSwapping)
        wipeOther = frame & 1;
    else
        wipeOther = 0;
    wipeSetLine(0);
}

static inline void wipeSetOutside(volatile u16 *out, u32 planes, BOOL effect)
{
    u32 value = (*out & ~0x3F) | planes;
    if (effect)
        value |= 0x20;
    *out = value;
}

/* @implements main:0201F568 ds wipeStart
   turns both windows of both screens on: nothing inside the first, all outside. part is 0 or 1 */
void wipeStart(fx32 part)
{
    reg_G2_WININ = reg_G2_WININ & ~0x3F;
    reg_G2_WININ = reg_G2_WININ & ~0x3F00;
    wipeSetOutside(&reg_G2_WINOUT, 0x1F, TRUE);
    reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0xE000) | 0x6000;
    reg_G2S_DB_WININ = reg_G2S_DB_WININ & ~0x3F;
    reg_G2S_DB_WININ = reg_G2S_DB_WININ & ~0x3F00;
    wipeSetOutside(&reg_G2S_DB_WINOUT, 0x1F, TRUE);
    reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0xE000) | 0x6000;
    if (part == FX_ONE) {
        reg_G2_WIN0H = 255;
        reg_G2_WIN0V = 192;
        reg_G2_WIN1H = 255 << 8;
        reg_G2_WIN1V = 192;
        REG16(0x04001040) = 255;
        REG16(0x04001044) = 192;
        REG16(0x04001042) = 255 << 8;
        REG16(0x04001046) = 192;
    } else if (part == 0) {
        reg_G2_WIN0H = 255;
        reg_G2_WIN0V = 192 << 8 | 192;
        reg_G2_WIN1H = 255;
        reg_G2_WIN1V = 192 << 8 | 192;
        REG16(0x04001040) = 255;
        REG16(0x04001044) = 192 << 8 | 192;
        REG16(0x04001042) = 255;
        REG16(0x04001046) = 192 << 8 | 192;
    }
    wipeOther = TRUE;
    wipePart = part;
}

/* @implements main:0201F650 ds wipeEnd
   leaves the picture covered, or takes the windows away */
void wipeEnd(fx32 part)
{
    if (part >= FX_ONE) {
        reg_G2_WIN0H = 255;
        reg_G2_WIN0V = 192;
        reg_G2_WIN1H = 255 << 8;
        reg_G2_WIN1V = 192;
        REG16(0x04001040) = 255;
        REG16(0x04001044) = 192;
        REG16(0x04001042) = 255 << 8;
        REG16(0x04001046) = 192;
    } else {
        reg_GX_DISPCNT = reg_GX_DISPCNT & ~0xE000;
        reg_GXS_DB_DISPCNT = reg_GXS_DB_DISPCNT & ~0xE000;
    }
}

#pragma thumb off

/* @implements main:0201F698 ds wipeSetLine
   called for every line: from its edge to the right on one screen, from the left to its edge on the other */
void wipeSetLine(s32 line)
{
    fx32 part = wipePart;
    BOOL other = wipeOther != 0;
    s32 slant, x;

    if (line >= 192)
        return;
    slant = FX_MUL(line, FX_ONE);
    x = slant + (256 - FX_MUL(part, WIPE_WAY));
    if (x >= 256)
        x = 255;
    else if (x < 0)
        x = 0;
    if (other) {
        REG16(0x04001040) = ((x << 8) & 0xFF00) | 255;
        REG16(0x04001044) = 192;
        REG16(0x04001042) = 255 << 8;
        REG16(0x04001046) = 192;
    } else {
        reg_G2_WIN0H = ((x << 8) & 0xFF00) | 255;
        reg_G2_WIN0V = 192;
        reg_G2_WIN1H = 255 << 8;
        reg_G2_WIN1V = 192;
    }
    x = slant + (256 - FX_MUL(FX_ONE - part, WIPE_WAY));
    if (x >= 256)
        x = 255;
    else if (x < 0)
        x = 0;
    if (other) {
        reg_G2_WIN0H = x & 255;
        reg_G2_WIN0V = 192;
        reg_G2_WIN1H = 255 << 8;
        reg_G2_WIN1V = 192;
    } else {
        REG16(0x04001040) = x & 255;
        REG16(0x04001044) = 192;
        REG16(0x04001042) = 255 << 8;
        REG16(0x04001046) = 192;
    }
}

#pragma thumb on

}
