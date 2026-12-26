/* mpmenu.cpp: the menu for games with others. It holds one of seven screens (MpScreen) at a time and swaps it for the
   next one when the screen asks for that; the fonts, the two backgrounds and the ground stay. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {

extern u8 vtMpMenu[];                            /* MpMenu */
extern u8 vtJoinLobby[], vtFriendLobby[], vtJoinScreen[], vtCharacterScreen[];
extern u8 vtTrackScreen[], vtVehicleScreen[], vtWfcScreen[];
extern const Method mpMenuUpdateMethod;                 /* the menu's own update, +30 */
extern u8 gChooseTrackAgain, gChooseRacerAgain, gOverInternet, gHostsGame, gInNetGame, gIsDownloaded, gConnectionLost;
extern s32 gLevel;                                  /* the mode of the game */
extern u16 gOwnName[];                                /* the player's name */
extern struct { u8 pad00[0x20]; s32 team; u8 pad24[0x24]; } gameChoices[8]; /* what each player has chosen */
extern void *gGround;                                /* the ground of the menu that runs */

MpScreen *netScreenInit(MpScreen *self);
void netSessionSetOwnName(const u16 *name);
void *sceneMakerDestroy(void *self);

void mpMenuMakeScreen(MpMenu *self, s32 kind);

/* @implements ov2:020F2814 ds mpMenuInit
   which screen comes first follows from what is under way with the network */
MpMenu *mpMenuInit(MpMenu *self)
{
    s32 kind;

    menuPageInit(self);
    *(void **) self = vtMpMenu;
    bgSetInit(&self->mainBack);
    bgSetInit(&self->subBack);
    mainSceneInit(self->ground);
    for (s32 i = 0; i < 8; i++) {
        gameChoices[i].team = i & 3;
    }
    if (gChooseTrackAgain) {
        kind = 5;
    } else if (gChooseRacerAgain) {
        kind = 4;
    } else if (gLevel == 0xD) {
        gOverInternet = 1;
        kind = 7;
    } else if (gLevel == 0xB) {
        kind = 1;
    } else if (gHostsGame && !gInNetGame) {
        kind = 2;
    } else if (gInNetGame || gIsDownloaded) {
        kind = 4;
    } else if (gConnectionLost) {
        kind = 2;
    } else {
        kind = 3;
    }
    if (!gIsDownloaded) {
        netSessionSetOwnName(gOwnName);
    }
    self->screen = NULL;
    self->lastKind = 0;
    mpMenuMakeScreen(self, kind);
    menuPageSetScene(self, self->ground);
    gGround = self->ground;
    return self;
}

static inline void mpMenuDestroyInline(MpMenu *self)
{
    *(void **) self = vtMpMenu;
    bgSetClear(&self->mainBack);
    bgSetClear(&self->subBack);
    mainSceneDestroy(self->ground);
    bgSetDestroy(&self->subBack);
    bgSetDestroy(&self->mainBack);
    menuPageDestroyBase(self);
}

/* @implements ov2:020F2928 ds mpMenuDestroy */
MpMenu *mpMenuDestroy(MpMenu *self)
{
    mpMenuDestroyInline(self);
    return self;
}

/* @implements ov2:020F2970 ds mpMenuDelete */
MpMenu *mpMenuDelete(MpMenu *self)
{
    mpMenuDestroyInline(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020F29C0 ds mpMenuStart */
void mpMenuStart(MpMenu *self)
{
    G2S_SetBlendBrightness(0x1F, -0x10);
    G2_SetBlendBrightness(0x1F, -0x10);
    menuPageStart(self);
    mpScreenSetBacks(self->screen, &self->mainBack, &self->subBack);
    self->screen->start(self);
    menuPageSetState(self, mpMenuUpdateMethod);
}

static inline void mpMenuDropScreen(MpMenu *self)
{
    self->screen->stop();
    if (self->screen != NULL) {
        self->screen->free();
    }
    self->screen = NULL;
    objectListEmpty(gObjects);
    spriteListRemoveAll(self->sprites, 1);
}

/* @implements ov2:020F2A1C ds mpMenuUpdate
   runs the screen, then puts the next one in its place or ends the menu, as the screen has asked */
void mpMenuUpdate(MpMenu *self)
{
    s32 next;

    self->screen->update();
    bgSetUpdate(&self->mainBack);
    bgSetUpdate(&self->subBack);
    next = self->screen->nextScreen;
    if (next != 0) {
        mpMenuDropScreen(self);
        mpMenuMakeScreen(self, next);
        G2S_SetBlendBrightness(0x1F, -0x10);
        G2_SetBlendBrightness(0x1F, -0x10);
        mpScreenSetBacks(self->screen, &self->mainBack, &self->subBack);
        self->screen->setScreens();
        self->screen->start(self);
    } else {
        next = self->screen->nextMode;
        if (next != 0) {
            mpMenuDropScreen(self);
            vramEnd();
            gameSetNextScene(next);
        }
    }
}

/* @implements ov2:020F2B0C ds mpMenuSetScreens */
void mpMenuSetScreens(MpMenu *self)
{
    G2S_SetBlendBrightness(0x1F, -0x10);
    G2_SetBlendBrightness(0x1F, -0x10);
    G3X_SetShading(0);
    G3X_AntiAlias(TRUE);
    G3X_AlphaBlend(TRUE);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, FALSE);
    G3_ViewPort(0, 0, 0xFF, 0xBF);
    self->screen->setScreens();
    objSetPriority(0);
}

/* @implements ov2:020F2B90 ds mpMenuVBlank */
void mpMenuVBlank(MpMenu *self)
{
    bgSetFlush(&self->mainBack);
    bgSetFlush(&self->subBack);
}

static inline MpScreen *mpScreenNew(u32 size, void *table)
{
    MpScreen *screen = (MpScreen *) objectNew(size);

    if (screen != NULL) {
        netScreenInit(screen);
        *(void **) screen = table;
    }
    return screen;
}

/* a screen that has a list of lines, "list" bytes from its beginning */
static inline MpScreen *mpScreenNewWithList(u32 size, void *table, s32 list)
{
    MpScreen *screen = (MpScreen *) objectNew(size);

    if (screen != NULL) {
        netScreenInit(screen);
        *(void **) screen = table;
        menuListInit((MenuList *) ((u8 *) screen + list), screen);
    }
    return screen;
}

/* @implements ov2:020F2BAC ds mpMenuMakeScreen */
void mpMenuMakeScreen(MpMenu *self, s32 kind)
{
    switch (kind) {
    case 0:
        break;
    case 1:
        self->screen = mpScreenNew(0x4920, vtJoinLobby);
        break;
    case 4:
        self->screen = mpScreenNew(0x49B0, vtCharacterScreen);
        break;
    case 5:
        self->screen = mpScreenNew(0x4970, vtTrackScreen);
        break;
    case 2:
        self->screen = mpScreenNew(0x5950, vtFriendLobby);
        break;
    case 3:
        self->screen = mpScreenNewWithList(0x59B8, vtJoinScreen, 0x5970);
        break;
    case 6:
        self->screen = mpScreenNew(0x4954, vtVehicleScreen);
        break;
    case 7:
        self->screen = mpScreenNewWithList(sizeof(WfcScreen), vtWfcScreen, 0x4924);
        break;
    }
    self->lastKind = self->kind;
    self->kind = kind;
}

/* @implements ov2:020F2CDC ds mpMenuMakerDestroy
   of the object that makes the menu when its mode begins */
void *mpMenuMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020F2CE8 ds mpMenuMake */
MpMenu *mpMenuMake(void)
{
    MpMenu *menu = (MpMenu *) objectNew(sizeof(MpMenu));

    if (menu != NULL) {
        menu = mpMenuInit(menu);
    }
    return menu;
}

}
