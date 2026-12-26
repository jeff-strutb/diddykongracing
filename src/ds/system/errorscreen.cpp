/* errorscreen.cpp: plain text on the upper screen without anything of the game's own drawing, for the messages that come
   when nothing else works any more: no memory, no card, no line. The screen shows one bitmap from video memory; the
   letters are 8 by 8 dots of one bit. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define SCREEN ((u16 *) 0x06800000)
#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 192
#define LINE 9
#define MARGIN 2

typedef struct {
    u16 back, letters;                          /* 0, 2: colours */
    s32 y, x;                                   /* 4, 8: where the next letter goes */
} ErrorScreen;

extern ErrorScreen gErrorScreen;
extern const u8 gErrorFont[][8];                /* from the space on; the lowest bit is the left dot */

void errorPrintOn(const char *text, u16 colour);

/* @implements main:0200E31C ds errorPlot */
void errorPlot(s32 x, s32 y, u16 colour) {
    SCREEN[x + (y << 8)] = colour;
}

#define DOT(i) errorPlot(gErrorScreen.x + (i), gErrorScreen.y + row, dots[row] & (1 << (i)) ? gErrorScreen.letters : gErrorScreen.back)

/* @implements main:0200E32C ds errorPutLetter */
void errorPutLetter(s32 letter) {
    if (gErrorScreen.x >= SCREEN_WIDTH - LINE - MARGIN) {
        gErrorScreen.x = MARGIN;
        gErrorScreen.y += LINE;
    }
    const u8 *dots = gErrorFont[letter - ' '];
    for (s32 row = 0; row < 8; row++) {
        DOT(0);
        DOT(1);
        DOT(2);
        DOT(3);
        DOT(4);
        DOT(5);
        DOT(6);
        DOT(7);
    }
    gErrorScreen.x += LINE;
}

/* @implements main:0200E434 ds errorPrint */
void errorPrint(const char *text, s32 x, s32 y, u16 colour) {
    gErrorScreen.x = x;
    gErrorScreen.y = y;
    errorPrintOn(text, colour);
}

/* @implements main:0200E448 ds errorPrintOn
   where the last text ended; a tab goes down a line but not back to the left */
void errorPrintOn(const char *text, u16 colour) {
    gErrorScreen.letters = colour;
    for (; *text; text++) {
        switch (*text) {
        case '\n':
            gErrorScreen.x = MARGIN;
            gErrorScreen.y += LINE;
            break;
        case '\t':
            gErrorScreen.y += LINE;
            break;
        default:
            errorPutLetter(*text);
            break;
        }
    }
}

/* @implements main:0200E488 ds errorClear */
void errorClear(u16 colour) {
    gErrorScreen.x = MARGIN;
    gErrorScreen.y = MARGIN;
    gErrorScreen.back = colour;
    MIi_CpuClear16(colour, SCREEN, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(u16));
}

/* @implements main:0200E4A8 ds errorOpenScreen
   nothing else runs from here on: interrupts are off */
void errorOpenScreen(void) {
    OS_DisableInterrupts();
    GX_Init();
    GX_DispOn();
    *(volatile u32 *) 0x04001000 |= 0x10000;
    GX_SetBankForLCDC(0xF);
    GX_SetGraphicsMode(2, 0, 0);
    *(volatile u16 *) 0x04000050 = 0;
    *(volatile u16 *) 0x04001050 = 0;
    *(volatile u32 *) 0x04000000 &= ~0xE000;
    *(volatile u32 *) 0x04001000 &= ~0xE000;
}

}
