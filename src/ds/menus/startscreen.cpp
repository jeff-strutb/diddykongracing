/* startscreen.cpp: the first screen of the game. It shows its two pictures, reads the saved games behind them, and opens
   the next screen after two seconds. */
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

extern "C" {

struct StartScreen : MenuPage {
    Backdrop pictures[2];                       /* 3C4 */
    u32 since;                                  /* 3FC: the frame it opened in */
    u8 savesRead;                               /* 400 */
    u8 pad401[3];
};

extern u8 vtStartScreen[];
extern const MenuState startScreenDoneFadeOut;          /* fadeOut */
extern u32 gTime;

void *sceneMakerDestroy(void *self);
void saveChipRepair(void);
void saveLoadCommon(void);
BOOL saveCommonIsOk(void);
void savesErase(void);
void saveChipReset(void);
void savesOpen(void);
void gameInitOptions(void);
void gameInit(void);
void saveCommonNow(void);
void vramInit(void);
void vramSetLayout(s32 mode);
void objListsInit(s32 a);

/* @implements ov2:020E2200 ds startScreenMakerDestroy
   what opens the screen by its number */
void *startScreenMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020E220C ds startScreenMake */
StartScreen *startScreenMake(void)
{
    StartScreen *self = (StartScreen *) objectNew(sizeof(StartScreen));
    if (self) {
        menuPageInit(self);
        *(void **) self = vtStartScreen;
        bgSetInit(&self->pictures[0]);
        bgSetInit(&self->pictures[1]);
    }
    return self;
}

/* @implements ov2:020E2240 ds startScreenUpdate
   once the pictures have faded in the saves are read, or made anew when there are none; screen 0x90 follows */
void startScreenUpdate(StartScreen *self)
{
    gameSceneFade(self);
    if (!gameSceneIsFading(self) && !self->savesRead) {
        saveChipRepair();
        saveLoadCommon();
        if (!saveCommonIsOk()) {
            savesErase();
            saveChipReset();
            savesOpen();
            gameInitOptions();
            gameInit();
            saveCommonNow();
            saveLoadCommon();
        }
        self->savesRead = TRUE;
    }
    if (self->savesRead && gTime - self->since >= 0x78) {
        self->next = 0x90;
        menuPageSetState(self, startScreenDoneFadeOut);
    }
}

/* @implements ov2:020E22C0 ds startScreenClose */
void startScreenClose(StartScreen *self)
{
    bgSetClear(&self->pictures[0]);
    bgSetClear(&self->pictures[1]);
}

/* @implements ov2:020E22DC ds startScreenStart
   both screens show halves of one picture, the lower one starts 256 lines down */
void startScreenStart(StartScreen *self)
{
    menuPageStart(self);
    bgSetLoadNumber(&self->pictures[0], 0x59, 0);
    bgSetScroll(&self->pictures[0], 0, 0);
    bgSetFlush(&self->pictures[0]);
    bgSetLoadNumber(&self->pictures[1], 0x59, 1);
    bgSetScroll(&self->pictures[1], 0, 0x100);
    bgSetFlush(&self->pictures[1]);
    self->since = gTime;
    self->savesRead = FALSE;
    self->smoothFade = TRUE;
}

/* @implements ov2:020E2350 ds startScreenSetScreens
   background mode 5 on both, background 0 and the sprites shown, no windows */
void startScreenSetScreens(StartScreen *self)
{
    reg_GX_POWCNT |= 0x8000;
    GX_DispOn();
    GX_SetGraphicsMode(1, 5, 0);
    reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0x1F00) | 0x1100;
    reg_GX_DISPCNT &= ~0xE000;
    reg_GXS_DB_DISPCNT |= 0x10000;
    GXS_SetGraphicsMode(5);
    reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x1F00) | 0x1100;
    reg_GXS_DB_DISPCNT &= ~0xE000;
    vramInit();
    vramSetLayout(2);
    objListsInit(0);
}

/* @implements ov2:020E23D0 ds startScreenDestroy */
StartScreen *startScreenDestroy(StartScreen *self)
{
    bgSetDestroy(&self->pictures[1]);
    bgSetDestroy(&self->pictures[0]);
    menuPageDestroyBase(self);
    return self;
}

/* @implements ov2:020E23F4 ds startScreenDelete */
StartScreen *startScreenDelete(StartScreen *self)
{
    bgSetDestroy(&self->pictures[1]);
    bgSetDestroy(&self->pictures[0]);
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

}
