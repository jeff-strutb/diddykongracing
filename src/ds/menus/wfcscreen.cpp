/* wfcscreen.cpp: the menu of the Nintendo Wi-Fi Connection. WfcScreen is one of the screens of the menu for games with
   others; it runs one page (WfcPage) at a time and fades from page to page. The pages are in wfcpages.cpp and further on.
   A page made for one use is freed after the fade, a fixed one (isFixed) never. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {

extern u8 vtWfcError[];                            /* WfcError */
extern WfcPage wfcStartPage;                          /* the page to begin with when there are settings */
extern WfcPage wfcOnlinePage;                          /* and when the network runs already */
extern NNSSndArc gSoundArchive;                            /* gSound.arc */
extern u8 gameOptions;

s32 objSharedScreens(void);
void gameSceneStartWipe(Frontend *self, s32 a, s32 b, s32 c, s32 d);
void gameSceneMoveWipe(Frontend *self);
BOOL gameSceneIsWiping(Frontend *self);
void musicStart(s16 song, s32 volume, s32 frames);
void gameLeaveNet(void);
BOOL inetIsOnline(void);
BOOL inetGetError(s32 *a, s32 *b);                     /* an error of the network waits to be shown */
void netScreenStart(MpScreen *self, Frontend *menu);
void netScreenUpdate(MpScreen *self);
void netScreenStop(MpScreen *self);
MpScreen *netScreenDestroy2(MpScreen *self);

void wfcScreenTurnPage(WfcScreen *self);
void wfcScreenUpdateFade(WfcScreen *self);

static inline WfcPage *wfcErrorNew(void)
{
    WfcPage *page = (WfcPage *) objectNew(0x414);

    if (page != NULL) {
        *(void **) page = vtWfcError;
    }
    return page;
}

/* @implements ov2:020F13FC ds wfcScreenStart */
void wfcScreenStart(WfcScreen *self, Frontend *menu)
{
    netScreenStart(self, menu);
    mpScreenLoadBacks(self, 2);
    musicStart(self->menu->level->song, gameOptions, 0x1E);
    self->fade = WFC_FADE_3;
    self->lastFade = WFC_NONE;
    gWfcScreen = self;
    self->page = NULL;
    if (inetGetError(NULL, NULL)) {
        self->nextPage = wfcErrorNew();
    } else if (inetIsOnline()) {
        self->nextPage = &wfcOnlinePage;
    } else {
        self->nextPage = &wfcStartPage;
    }
    self->modeAfter = 0;
    gameLeaveNet();
    wfcScreenTurnPage(self);
}

/* @implements ov2:020F14A0 ds wfcScreenStop */
void wfcScreenStop(WfcScreen *self)
{
    netScreenStop(self);
    bgSetClear(self->subBack);
    bgSetClear(self->mainBack);
}

/* @implements ov2:020F14B8 ds wfcScreenSetScreens */
void wfcScreenSetScreens(WfcScreen *self)
{
    mpScreenSetVideo(self, FALSE, TRUE);
}

/* @implements ov2:020F14C4 ds wfcScreenUpdate
   an error of the network breaks in on the page that runs */
void wfcScreenUpdate(WfcScreen *self)
{
    netScreenUpdate(self);
    if (inetGetError(NULL, NULL) && self->fade == WFC_NONE && !self->showsError) {
        wfcScreenGoToPage(self, WFC_NONE, wfcErrorNew());
    }
    wfcScreenUpdateFade(self);
    menuListUpdate(&self->list, self->fade == WFC_NONE ? TRUE : FALSE);
    if (self->fade == WFC_NONE && self->page != NULL) {
        self->page->update();
    }
}

/* @implements ov2:020F1544 ds wfcScreenGoToMode
   the menu ends when the fade is over */
void wfcScreenGoToMode(WfcScreen *self, s32 fade, s32 mode)
{
    self->nextPage = NULL;
    self->screenAfter = 0;
    self->modeAfter = mode;
    wfcScreenStartFade(self, fade);
}

/* @implements ov2:020F1560 ds wfcScreenGoToScreen */
void wfcScreenGoToScreen(WfcScreen *self, s32 fade, s32 screen)
{
    self->nextPage = NULL;
    self->modeAfter = 0;
    self->screenAfter = screen;
    wfcScreenStartFade(self, fade);
}

/* @implements ov2:020F157C ds wfcScreenGoToPage
   with no page only the fade runs */
void wfcScreenGoToPage(WfcScreen *self, s32 fade, WfcPage *page)
{
    self->screenAfter = 0;
    self->modeAfter = 0;
    self->nextPage = page;
    wfcScreenStartFade(self, fade);
}

#define FADE_ALL 0xCD                                    /* the planes that fade: all but the pictures of the menu */

static inline void screenFade(void (*fade)(Frontend *, s32), Frontend *menu, s32 screen)
{
    menu->fadePlanes = FADE_ALL;
    fade(menu, screen);
}

/* @implements ov2:020F1598 ds wfcScreenStartFade */
void wfcScreenStartFade(WfcScreen *self, s32 fade)
{
    self->fade = fade;
    switch (fade) {
    case WFC_FADE_2:
        gameSceneStartWipe(self->menu, 1, 1, objSharedScreens(), 0);
        break;
    case WFC_FADE_3:
        gameSceneStartWipe(self->menu, 1, 0, objSharedScreens(), 0);
        break;
    case WFC_TURN:
        self->turnPending = 1;
        break;
    case WFC_TURN_BACK:
        screenFade(gameSceneFadeOutMain, self->menu, 0);
        screenFade(gameSceneFadeOutSub, self->menu, 0);
        break;
    case WFC_CLOSE_SUB:
        screenFade(gameSceneFadeInMain, self->menu, 1);
        screenFade(gameSceneFadeInSub, self->menu, 1);
        break;
    case WFC_CLOSE_SUB_2:
        screenFade(gameSceneFadeOutMain, self->menu, 1);
        screenFade(gameSceneFadeOutSub, self->menu, 1);
        break;
    case 0:
    case 1:
    case WFC_CUT:
    case WFC_CUT_9:
    case WFC_NONE:
    case WFC_CUT_11:
        break;
    }
}

/* @implements ov2:020F165C ds wfcScreenFadeIn
   the fade that belongs to the one the last page went out with */
s32 wfcScreenFadeIn(WfcScreen *self)
{
    switch (self->lastFade) {
    case WFC_NONE:
        return WFC_NONE;
    case 0:
        return 1;
    case 1:
        return 0;
    case WFC_FADE_2:
        return WFC_FADE_3;
    case WFC_FADE_3:
    case WFC_CUT:
        return WFC_FADE_2;
    case WFC_CLOSE_SUB:
        return WFC_CLOSE_SUB_2;
    case WFC_CLOSE_SUB_2:
        return WFC_CLOSE_SUB;
    case WFC_TURN:
        return WFC_TURN_BACK;
    case WFC_TURN_BACK:
    case WFC_CUT_9:
        return WFC_TURN;
    case WFC_CUT_11:
        return WFC_CUT_11;
    }
    return WFC_NONE;
}

/* @implements ov2:020F16B8 ds wfcScreenUpdateFade */
void wfcScreenUpdateFade(WfcScreen *self)
{
    switch (self->fade) {
    case WFC_CUT:
    case WFC_CUT_9:
    case WFC_NONE:
    case WFC_CUT_11:
        wfcScreenTurnPage(self);
        break;
    case WFC_FADE_2:
    case WFC_FADE_3:
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu)) {
            wfcScreenTurnPage(self);
        }
        break;
    case WFC_TURN:
        if (self->turnPending) {
            screenFade(gameSceneFadeInMain, self->menu, 0);
            screenFade(gameSceneFadeInSub, self->menu, 0);
            self->turnPending = 0;
        } else if (!gameSceneIsFading(self->menu)) {
            wfcScreenTurnPage(self);
        }
        break;
    case WFC_CLOSE_SUB:
    case WFC_CLOSE_SUB_2:
    case WFC_TURN_BACK:
        if (!gameSceneIsFading(self->menu)) {
            wfcScreenTurnPage(self);
        }
        break;
    case 0:
    case 1:
        break;
    }
}

/* @implements ov2:020F1758 ds wfcScreenTurnPage
   after a fade: out of the menu, or the next page in place of this one */
void wfcScreenTurnPage(WfcScreen *self)
{
    if (self->page != self->nextPage) {
        self->lastFade = self->fade;
        self->fade = WFC_NONE;
        if (self->modeAfter != 0) {
            self->page->leave();
            if (!self->page->isFixed() && self->page != NULL) {
                self->page->free();
            }
            self->page = NULL;
            self->nextMode = self->modeAfter;
        } else if (self->screenAfter != 0) {
            self->page->leave();
            if (!self->page->isFixed() && self->page != NULL) {
                self->page->free();
            }
            self->page = NULL;
            self->nextScreen = self->screenAfter;
        } else if (self->nextPage != NULL) {
            WfcPage *last = self->page;

            self->page = self->nextPage;
            if (last != NULL) {
                last->leave();
            }
            if (!self->page->enter(last) && last != NULL && !last->isFixed() && last != NULL) {
                last->free();
            }
        } else {
            self->nextPage = self->page;
        }
    }
}

/* @implements ov2:020F1848 ds wfcPlainDelete */
void *wfcPlainDelete(void *self)
{
    objectFree(self);
    return self;
}

/* @implements ov2:020F1854 ds wfcScreenComeBack
   takes the two screens again after the setup of the network */
void wfcScreenComeBack(WfcScreen *self)
{
    G2S_SetBlendBrightness(0x1F, 0x10);
    G2_SetBlendBrightness(0x1F, 0x10);
    self->setScreens();
    mpScreenLoadBacks(self, 2);
    NNS_SndArcSetCurrent(&gSoundArchive);
}

static inline void wfcScreenDropAll(WfcScreen *self)
{
    mpScreenHideBack(self);
    spriteRemoveIn(&self->signal);
    textSymbolRemove(&self->countSprite);
    bgSetClear(self->subBack);
    bgSetClear(self->mainBack);
    objectListEmpty(gObjects);
    spriteListRemoveAll(gSprites, 1);
}

/* @implements ov2:020F1890 ds wfcScreenGoAway
   leaves the two screens to the setup of the network */
void wfcScreenGoAway(WfcScreen *self)
{
    self->scene.close();
    wfcScreenDropAll(self);
}

/* @implements ov2:020F18DC ds wfcScreenShowRow
   the row of the lower background that belongs to the page, -1 none. The first time everything is set up anew */
void wfcScreenShowRow(WfcScreen *self, s32 row, s32 a)
{
    if (self->screensSet != 1) {
        self->screensSet = 1;
        wfcScreenDropAll(self);
        mpScreenSetVideo(self, FALSE, TRUE);
        mpScreenLoadBacks(self, 2);
    }
    GX_SetVisiblePlane(0x1D);
    if (row == -1) {
        GXS_SetVisiblePlane(0x14);
    } else {
        GXS_SetVisiblePlane(0x16);
    }
    bgSetOffset(bgSetGet(self->subBack, 1), 0, row * 0xC0);
    bgSetOffset(bgSetGet(self->subBack, 2), 0, 0);
}

/* @implements ov2:020F2240 ds wfcPageIsNotFixed */
BOOL wfcPageIsNotFixed(void)
{
    return FALSE;
}

/* @implements ov2:020F2244 ds wfcPlainDestroy */
void wfcPlainDestroy(void *self)
{
}

/* @implements ov2:020F2248 ds wfcScreenDestroy */
WfcScreen *wfcScreenDestroy(WfcScreen *self)
{
    menuListDestroy(&self->list);
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020F2264 ds wfcScreenDelete */
WfcScreen *wfcScreenDelete(WfcScreen *self)
{
    menuListDestroy(&self->list);
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020F2284 ds wfcSpareDestroy */
void wfcSpareDestroy(void *self)
{
}

/* @implements ov2:020F2288 ds wfcSpareDelete */
void *wfcSpareDelete(void *self)
{
    objectFree(self);
    return self;
}

}
