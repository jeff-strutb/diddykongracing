/* interrupts.cpp: what happens when the hardware has drawn a line or a whole picture. The mode that runs gets a call for
   each; the wipe from one mode to the next moves its edge with every line. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define IRQ_HBLANK 2
#define IRQ_CHECK (*(volatile u32 *) ((u32) gListSending + 0x3FF8))       /* the library waits for these bits */

/* the mode of the game, as the interrupts see it */
struct GameMode {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void vBlank();                      /* +14 */
    virtual void v18();
    virtual void hBlank();                      /* +1C */
    s32 wiping;                                 /* 04: 1 while a wipe runs */
    s16 useHBlank;                              /* 08 */
    u8 pad0A[2];
    fx32 wipePart;                              /* 0C */
    s32 wipeFrame;                              /* 10 */
};

typedef struct { u8 pad00[0xF8]; u32 frames; } GameClock;

extern u32 gListSending[];                        /* the fast data memory */
extern u32 gTime;                          /* the time of the race */
extern GameClock gameState;
extern GameMode *gScene;

void rumbleUpdate(void);
void wipeBeginFrame(s32 frame, fx32 part);
void wipeSetLine(s32 line);

#pragma thumb off

/* @implements itcm:01FFF66C ds gameVBlank */
void gameVBlank(void) {
    gTime++;
    gameState.frames++;
    rumbleUpdate();
    if (gScene)
        gScene->vBlank();
    IRQ_CHECK |= 1;
}

/* @implements itcm:01FFF6D8 ds gameHBlank */
void gameHBlank(void) {
    if (gScene)
        gScene->hBlank();
    IRQ_CHECK |= IRQ_HBLANK;
}

/* @implements itcm:01FFF718 ds gameModeBeginPicture
   turns the interrupt of the lines on or off, as the mode wants it */
void gameModeBeginPicture(GameMode *self) {
    if (self->useHBlank) {
        if (self->wiping == 1)
            wipeBeginFrame(self->wipeFrame, self->wipePart);
        OS_EnableIrqMask(IRQ_HBLANK);
        GX_HBlankIntr(TRUE);
    } else {
        OS_DisableIrqMask(IRQ_HBLANK);
        GX_HBlankIntr(FALSE);
    }
}

/* @implements itcm:01FFF76C ds gameModeHBlank
   what a mode does with a line unless it has its own */
void gameModeHBlank(GameMode *self) {
    if (self->wiping == 1)
        wipeSetLine(reg_GX_VCOUNT);
}

#pragma thumb on

}
