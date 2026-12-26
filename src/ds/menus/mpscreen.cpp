/* mpscreen.cpp: what the screens of a game with others share: the text in the middle of either screen, the button that
   goes back, the memory and the pictures behind them, the seconds that run down, and the look after lost players. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {

extern Background *gMainBack;                          /* the lower background */
extern Background *gSubBack;                          /* the upper one */
extern s32 gNetError;                                  /* what broke the game with others off */

void mpScreenShowText(MpScreen *self, const u16 *text, s32 time, bool wait);
s32 divideS32(s32 a, s32 b);
void objListsEnd(void);
void boxDraw(s32 left, s32 top, s32 right, s32 bottom, Background *back, s32 a);
void boxClear(Background *back);
BOOL netSessionIsIdle(void);
BOOL netSessionIsHosting(void);
BOOL netSessionIsJoined(void);
s32 netSessionGetFirst(void);
BOOL netSessionCountOthers(void);
BOOL netSessionIsConnected(s32 player);
void playersPanelSetY(ScreenScene *self, s32 row);

#define GX_GetVisiblePlane() ((reg_GX_DISPCNT & 0x1F00) >> 8)
#define GXS_GetVisiblePlane() ((reg_GXS_DB_DISPCNT & 0x1F00) >> 8)
#define GX_GetDispSelect() ((reg_GX_POWCNT & 0x8000) >> 15)

/* @implements ov2:020F0C38 ds mpScreenSay
   the text of a number; 0 and -1 take the text away */
void mpScreenSay(MpScreen *self, s32 text, s32 time, bool wait)
{
    if (text != -1 && text != 0) {
        mpScreenShowText(self, textGet(text, 0), time, wait);
    } else {
        mpScreenShowText(self, NULL, time, wait);
    }
}

/* @implements ov2:020F0C70 ds mpScreenShowText
   in a dark box in the middle of the chosen screen; with "wait" a small picture turns at its corner */
void mpScreenShowText(MpScreen *self, const u16 *text, s32 time, bool wait)
{
    s32 half = 0;

    if (self->boxes[self->screen] != NULL) {
        if (self->screen == 0) {
            boxClear(self->mainBack);
        } else {
            boxClear(self->subBack);
        }
        menuLabelPointerRelease(&self->boxes[self->screen]);
    }
    if (text != NULL) {
        Message *message = (Message *) objectNew(sizeof(Message));

        if (message != NULL) {
            message = gameTextInit(message, text);
        }
        gameTextWrap(message, 0xF0, 2);
        self->boxes[self->screen] = objectListMakeOwn(gObjects, 0x12A, 4, 0x80000, 0x60000, 0);
        self->boxes[self->screen]->layer = 0;
        menuLabelSetText(self->boxes[self->screen], message->chars, 2, self->screen);
        self->boxTimes[self->screen] = time;
        if (self->screen == 0) {
            s32 planes = GX_GetVisiblePlane();

            GX_SetVisiblePlane(planes | 8);
            G2_SetBlendAlpha(8, 7, 6, 10);
        } else {
            s32 planes = GXS_GetVisiblePlane();

            GXS_SetVisiblePlane(planes | 8);
            G2S_SetBlendAlpha(8, 7, 6, 10);
        }
        half = (self->boxes[self->screen]->sprite->height >> 1) + 0x10;
        if (self->screen == 0) {
            boxDraw(8, 0x60 - half, 0xF8, half + 0x60, self->mainBack, 0);
        } else {
            boxDraw(8, 0x60 - half, 0xF8, half + 0x60, self->subBack, 0);
        }
        if (message != NULL) {
            gameTextDestroy(message);
            objectFree(message);
        }
    } else {
        if (self->screen == 0) {
            s32 planes = GX_GetVisiblePlane();

            GX_SetVisiblePlane(planes & ~8);
        } else {
            s32 planes = GXS_GetVisiblePlane();

            GXS_SetVisiblePlane(planes & ~8);
        }
    }
    if (wait && text != NULL) {
        if (self->waitSigns[self->screen] != NULL) {
            self->waitSigns[self->screen]->release();
            self->waitSigns[self->screen] = NULL;
        }
        self->waitSigns[self->screen] = spriteListAdd(gSprites, 0xD60, 0xD61, self->screen);
        spriteSetPriority(self->waitSigns[self->screen], 0);
        self->waitSigns[self->screen]->moveTo(0xEE000, (half + 0x58) << 12);
    } else {
        spriteRemoveIn(&self->waitSigns[self->screen]);
    }
}

/* @implements ov2:020F0E9C ds mpScreenShowBack
   the button that goes back, on the screen that can be touched */
void mpScreenShowBack(MpScreen *self)
{
    if (self->backButton == NULL) {
        self->backButton = objectListMakeOwn(gObjects, 0x127, 4, 0xF0000, 0x10000, 0);
        if (GX_GetDispSelect() == 1) {
            menuIconSetPicture(self->backButton, 0x14A, 0x149, 1);
        } else {
            menuIconSetPicture(self->backButton, 0x14A, 0x149, 0);
        }
        menuIconSetAreaTo(self->backButton, 0xE4, 6, 0xFC, 0x1E);
    }
}

/* @implements ov2:020F0F0C ds mpScreenHideBack */
void mpScreenHideBack(MpScreen *self)
{
    if (self->backButton != NULL) {
        objectKill(self->backButton);
        self->backButton = NULL;
    }
}

/* @implements ov2:020F0F20 ds mpScreenWantsBack
   true when the way back is open and B or its button was pressed */
BOOL mpScreenWantsBack(MpScreen *self)
{
    if (self->backButton == NULL) {
        return FALSE;
    }
    if (self->menu->pressed & KEY_B) {
        return TRUE;
    }
    return self->backPressed;
}

/* @implements ov2:020F0F44 ds mpScreenSetBacks */
void mpScreenSetBacks(MpScreen *self, Background *mainBack, Background *subBack)
{
    self->mainBack = mainBack;
    self->subBack = subBack;
}

/* @implements ov2:020F0F4C ds mpScreenSetVideo
   gives the video memory out: "swapped" the main screen is the lower one and the banks for the scene go to the other */
void mpScreenSetVideo(MpScreen *self, BOOL swapped, BOOL plane0)
{
    vramEnd();
    vramInit();
    self->mainPlane0 = plane0;
    if (plane0 && !swapped) {
        vramSetBanks(0, 1);
        vramMakeHeap(0, 5);
        vramSetBanks(2, 2);
        vramMakeHeap(2, 5);
        vramSetBanks(3, 4);
        vramMakeHeap(3, 5);
        vramSetBanks(5, 8);
        vramMakeHeap(5, 4);
        vramSetBanks(1, 0x60);
        vramMakeHeap(1, 4);
        vramSetBanks(4, 0x10);
        vramMakeHeap(4, 4);
        GX_SetDispSelect(0x8000);
    } else if (swapped) {
        vramSetBanks(0, 3);
        vramMakeHeap(0, 5);
        vramSetBanks(3, 4);
        vramMakeHeap(3, 5);
        vramSetBanks(2, 8);
        vramMakeHeap(2, 5);
        vramSetBanks(1, 0x10);
        vramMakeHeap(1, 4);
        vramSetBanks(4, 0x20);
        vramMakeHeap(4, 4);
        vramSetBanks(5, 0x100);
        vramMakeHeap(5, 4);
        reg_GX_POWCNT = (u16) (reg_GX_POWCNT & ~0x8000);
    } else {
        vramSetBanks(2, 1);
        vramMakeHeap(2, 5);
        vramSetBanks(4, 2);
        vramMakeHeap(4, 4);
        vramSetBanks(3, 4);
        vramMakeHeap(3, 5);
        vramSetBanks(5, 8);
        vramMakeHeap(5, 4);
        vramSetBanks(8, 0x100);
        vramMakeHeap(8, 9);
        reg_GX_POWCNT |= 0x8000;
    }
    GX_SetGraphicsMode(1, 0, 1);
    GX_SetVisiblePlane(0x17);
    G2_SetBGPriority(reg_G2_BG0CNT, 2);
    GXS_SetGraphicsMode(0);
    GXS_SetVisiblePlane(0x17);
    objListsEnd();
    objListsInit(0);
}

/* @implements ov2:020F1100 ds mpScreenLoadBacks
   flags: 1 the pictures stand in front, 2 the ones of the Nintendo WFC */
void mpScreenLoadBacks(MpScreen *self, s32 flags)
{
    s32 file;
    s32 inFront;

    if (flags & 2) {
        file = 8;
    } else {
        file = 6;
    }
    bgSetLoadNumber(self->mainBack, file, 0);
    bgSetScroll(self->mainBack, 0, 0);
    gSubBack = self->mainBack;
    bgSetLoadNumber(self->subBack, file, 1);
    bgSetScroll(self->subBack, 0, 0);
    gMainBack = self->subBack;
    inFront = flags & 1;
    if (!inFront) {
        boxLoadChars(self->mainBack, 0xFF);
        boxLoadChars(self->subBack, 0xFF);
    }
    self->inFront = inFront ? 1 : 0;
    GX_DispOn();
    GXS_DispOn();
}

typedef enum { PLANE_NONE = 0, PLANE_BG0 = 1, PLANE_BG1 = 2, PLANE_BG2 = 4, PLANE_BG3 = 8, PLANE_OBJ = 0x10 } PlaneMask;

/* the second background and the sprites of the main screen, and `more`. The parameter is an enum: the compiler keeps it */
static inline void mpScreenShowMainPlanes(PlaneMask more)
{
    GX_SetVisiblePlane(more | (PLANE_BG2 | PLANE_OBJ));
}

/* @implements ov2:020F118C ds mpScreenShowRows
   which row of its tall pictures each background shows, two planes to a screen; -1 hides the first plane. The scene is
   moved to fit the page */
void mpScreenShowRows(MpScreen *self, s32 mainRow, s32 subRow, s32 mainRow2, s32 subRow2)
{
    s32 mainY = 0;
    s32 subY = 0;
    s32 mainY2 = mainRow2 * 0xC0;
    s32 subY2 = subRow2 * 0xC0;

    if (mainRow != -1) {
        mainY = mainRow * 0xC0;
        GX_SetVisiblePlane(0x17);
    } else {
        mpScreenShowMainPlanes((PlaneMask) self->mainPlane0);
    }
    if (subRow != -1) {
        subY = subRow * 0xC0;
        GXS_SetVisiblePlane(0x16);
    } else {
        GXS_SetVisiblePlane(0x14);
    }
    if (mainRow == 2 || subRow == 2) {
        playersPanelSetY(&self->scene, 0);
    } else if (mainRow == 1 || subRow == 1) {
        playersPanelSetY(&self->scene, 0x10);
    } else if (mainRow == 3 || subRow == 3 || mainRow == 4 || subRow == 4) {
        playersPanelSetY(&self->scene, 0x28);
    }
    if (bgSetGet(self->mainBack, 1) != NULL) {
        bgSetOffset(bgSetGet(self->mainBack, 1), 0, mainY);
    }
    bgSetOffset(bgSetGet(self->mainBack, 2), 0, mainY2);
    bgSetUpdate(self->mainBack);
    if (bgSetGet(self->subBack, 1) != NULL) {
        bgSetOffset(bgSetGet(self->subBack, 1), 0, subY);
    }
    bgSetOffset(bgSetGet(self->subBack, 2), 0, subY2);
    bgSetUpdate(self->subBack);
}

/* @implements ov2:020F12C8 ds mpScreenStartCountdown */
void mpScreenStartCountdown(MpScreen *self, s32 seconds)
{
    self->countdown = seconds * 30;
    self->countShown = -1;
    self->countSprite = NULL;
}

/* @implements ov2:020F12E4 ds mpScreenCountdownIsOver */
BOOL mpScreenCountdownIsOver(MpScreen *self)
{
    return self->countdown == 0 ? TRUE : FALSE;
}

/* @implements ov2:020F12F4 ds mpScreenDrawCountdown
   the seconds left; they blink in the last eleven. The game never notes the number shown, so the sprite is made anew
   in each frame */
void mpScreenDrawCountdown(MpScreen *self)
{
    s32 seconds = divideS32(self->countdown, 30);

    if (seconds != self->countShown) {
        textSymbolRemove(&self->countSprite);
    }
    if (self->countSprite == NULL) {
        self->countSprite = spriteListAddNumber(gSprites, seconds, 2, self->inFront ? 1 : 0);
        self->countSprite->moveTo(0x14000 - (self->countSprite->width << 12) / 2,
                                  0x14000 - (self->countSprite->height << 12) / 2);
        self->countSprite->finish();
    }
    if ((self->countdown & 4) && self->countdown < 0x14A) {
        spriteSetFlags(self->countSprite, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->countSprite, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020F13A8 ds mpScreenLostPlayers
   true when the game with others is broken off, and says why in a global */
BOOL mpScreenLostPlayers(void)
{
    if (netSessionIsHosting() && !netSessionCountOthers()) {
        gNetError = 4;
        return TRUE;
    }
    if (netSessionIsJoined() && !netSessionIsConnected(netSessionGetFirst())) {
        gNetError = 3;
        return TRUE;
    }
    if (netSessionIsIdle()) {
        gNetError = 3;
        return TRUE;
    }
    return FALSE;
}

}
