/* wfcpages.cpp: the pages of the menu of the Nintendo Wi-Fi Connection (WfcScreen) that only show or ask something: a
   message with OK, a question with yes and no, the wait while the card is written, an error of the network, the page to
   begin with, and the main menu's beginning and end. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

#pragma optimize_for_size on

extern "C" {

extern u8 vtWfcQuestion[], vtWfcMessage[];         /* WfcQuestion, WfcMessage */
extern WfcPage wfcMainPage;                          /* the main menu */

BOOL saveCommon(void);                               /* begins to write the card */
BOOL inetIsOnline(void);                               /* the network runs */
void inetStart(void);
void inetGetErrorText(u16 *text, s32 size);                /* the text of the error */
s32 inetRecover(void);                                /* its kind */

/* ---- a message with OK ---- */

/* @implements ov2:020F6EB8 ds wfcMessageDestroy
   when it was never entered the page behind it goes with it */
WfcMessage *wfcMessageDestroy(WfcMessage *self)
{
    *(void **) self = vtWfcMessage;
    if (!self->used) {
        if (!self->next->isFixed() && self->next != NULL) {
            self->next->free();
        }
    }
    return self;
}

/* @implements ov2:020F6EF4 ds wfcMessageDelete */
WfcMessage *wfcMessageDelete(WfcMessage *self)
{
    *(void **) self = vtWfcMessage;
    if (!self->used) {
        if (!self->next->isFixed() && self->next != NULL) {
            self->next->free();
        }
    }
    objectFree(self);
    return self;
}

/* @implements ov2:020F6F38 ds wfcMessageLeave */
void wfcMessageLeave(WfcMessage *self)
{
    menuListClear(&gWfcScreen->list);
}

/* @implements ov2:020F6F50 ds wfcMessageEnter */
BOOL wfcMessageEnter(WfcMessage *self, WfcPage *from)
{
    wfcScreenShowRow(gWfcScreen, -1, 0);
    mpScreenHideBack(gWfcScreen);
    menuListAdd(&gWfcScreen->list, 0xB76, -1, -1, -1);
    wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL);
    self->fresh = 1;
    self->used = 1;
    return FALSE;
}

/* @implements ov2:020F6FB4 ds wfcMessageUpdate */
void wfcMessageUpdate(WfcMessage *self)
{
    if (self->fresh) {
        mpScreenShowText(gWfcScreen, self->text, -1, FALSE);
        self->fresh = 0;
    }
    if (menuListTake(&gWfcScreen->list) != -1) {
        mpScreenSay(gWfcScreen, -1, -1, FALSE);
        soundMenuChoose();
        wfcScreenGoToPage(gWfcScreen, WFC_TURN_BACK, self->next);
    }
}

/* ---- a question ---- */

/* @implements ov2:020F7014 ds wfcQuestionDestroy */
WfcQuestion *wfcQuestionDestroy(WfcQuestion *self)
{
    *(void **) self = vtWfcQuestion;
    if (!self->used) {
        if (!self->yesPage->isFixed() && self->yesPage != NULL) {
            self->yesPage->free();
        }
        if (!self->noPage->isFixed() && self->noPage != NULL) {
            self->noPage->free();
        }
    }
    return self;
}

/* @implements ov2:020F7070 ds wfcQuestionDelete */
WfcQuestion *wfcQuestionDelete(WfcQuestion *self)
{
    *(void **) self = vtWfcQuestion;
    if (!self->used) {
        if (!self->yesPage->isFixed() && self->yesPage != NULL) {
            self->yesPage->free();
        }
        if (!self->noPage->isFixed() && self->noPage != NULL) {
            self->noPage->free();
        }
    }
    objectFree(self);
    return self;
}

/* @implements ov2:020F70D0 ds wfcQuestionLeave */
void wfcQuestionLeave(WfcQuestion *self)
{
    menuLabelPointerRelease(&self->yes);
    menuLabelPointerRelease(&self->no);
    spriteRemoveIn(&self->bar);
    for (s32 i = 0; i < 4; i++) {
        spriteRemoveIn(&self->corners[i]);
    }
}

/* the field to touch, from where the text stands */
static inline void widgetSetFieldRoundText(Widget *widget)
{
    s32 y = widget->sprite->y >> 12;
    s32 x = widget->sprite->x >> 12;

    menuLabelSetAreaTo(widget, x - 0x10, y - 8, x + 0x20, y + 0x10);
}

/* @implements ov2:020F710C ds wfcQuestionEnter */
BOOL wfcQuestionEnter(WfcQuestion *self, WfcPage *from)
{
    wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL);
    wfcScreenShowRow(gWfcScreen, 1, 0);
    mpScreenHideBack(gWfcScreen);
    self->yes = objectListMakeOwn(gObjects, 0x129, 4, 0x60000, 0x65000, 0);
    menuLabelSetText(self->yes, textGet(0x81F, 0), 2, 1);
    widgetSetFieldRoundText(self->yes);
    self->no = objectListMakeOwn(gObjects, 0x129, 4, 0xA0000, 0x65000, 0);
    menuLabelSetText(self->no, textGet(0x820, 0), 2, 1);
    widgetSetFieldRoundText(self->no);
    self->bar = spriteListAdd(gSprites, 0x1151, 0x114D, 1);
    spriteListSetOrder(gSprites, self->bar, 0x96, objGetPriority());
    if (self->choice != 0) {
        self->bar->moveTo(0x60000, 0x63000);
    } else {
        self->bar->moveTo(0xA0000, 0x63000);
    }
    self->used = 1;
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020F727C ds wfcQuestionUpdate
   the page of the answer that was not given is freed */
void wfcQuestionUpdate(WfcQuestion *self)
{
    BOOL yes, no;
    s32 left, right;

    if (self->fresh) {
        mpScreenShowText(gWfcScreen, self->text, -1, FALSE);
        self->fresh = 0;
    }
    yes = menuButtonTakePress(self->yes);
    no = menuButtonTakePress(self->no);
    if ((yes || (gWfcScreen->menu->pressed & KEY_A)) && self->choice != 0) {
        if (!self->noPage->isFixed() && self->noPage != NULL) {
            self->noPage->free();
        }
        soundMenuChoose();
        mpScreenSay(gWfcScreen, -1, -1, FALSE);
        wfcScreenGoToPage(gWfcScreen, WFC_TURN_BACK, self->yesPage);
    } else if (((no || (gWfcScreen->menu->pressed & KEY_A)) && self->choice == 0)
               || (gWfcScreen->menu->pressed & KEY_B)) {
        if (!self->yesPage->isFixed() && self->yesPage != NULL) {
            self->yesPage->free();
        }
        soundMenuBack();
        mpScreenSay(gWfcScreen, -1, -1, FALSE);
        wfcScreenGoToPage(gWfcScreen, WFC_TURN_BACK, self->noPage);
    }
    if (gPad.pressed & KEYS_PAD) {
        self->choice ^= 1;
        soundMenuMove();
    }
    if (yes) {
        if (self->choice != 1) {
            soundMenuMove();
        }
        self->choice = 1;
    } else if (no) {
        if (self->choice != 0) {
            soundMenuMove();
        }
        self->choice = 0;
    }
    if (self->choice != 0) {
        self->bar->moveTo(0x60000, 0x63000);
    } else {
        self->bar->moveTo(0xA0000, 0x63000);
    }
    if (self->corners[0] == NULL) {
        for (s32 i = 0; i < 4; i++) {
            self->corners[i] = spriteListAddAt(gSprites, 0x786, 0x788, 0x10, 0x10, 1);
            spriteListSetOrder(gSprites, self->corners[i], 0x50, objGetPriority());
        }
        spriteSetFlags(self->corners[1], SPRITE_FLIP_X);
        spriteSetFlags(self->corners[2], SPRITE_FLIP_Y);
        spriteSetFlags(self->corners[3], SPRITE_FLIP_X | SPRITE_FLIP_Y);
    }
    objPaletteRotate(self->corners[0]->palette, 1, 0xF, 1, 1);
    left = 0x89;
    right = 0xB6;
    if (self->choice != 0) {
        left = 0x49;
        right = 0x76;
    }
    self->corners[0]->moveTo(left << 12, 0x5A000);
    self->corners[1]->moveTo(right << 12, 0x5A000);
    self->corners[2]->moveTo(left << 12, 0x6C000);
    self->corners[3]->moveTo(right << 12, 0x6C000);
}

/* ---- the card is written ---- */

/* @implements ov2:020F74C8 ds wfcSavingLeave */
void wfcSavingLeave(WfcSaving *self)
{
}

/* @implements ov2:020F74CC ds wfcSavingEnter */
BOOL wfcSavingEnter(WfcSaving *self, WfcPage *from)
{
    wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL);
    wfcScreenShowRow(gWfcScreen, -1, 0);
    mpScreenHideBack(gWfcScreen);
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020F7508 ds wfcSavingUpdate
   starts to write; when that cannot be, or it is done, the next page comes */
void wfcSavingUpdate(WfcSaving *self)
{
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0xCC7, -1, TRUE);
        if (saveIsBusy() || !saveCommon()) {
            wfcScreenGoToPage(gWfcScreen, WFC_NONE, self->next);
            return;
        }
        self->fresh = 0;
    }
    if (!saveIsBusy()) {
        mpScreenSay(gWfcScreen, -1, -1, FALSE);
        wfcScreenGoToPage(gWfcScreen, WFC_NONE, self->next);
    }
}

/* ---- an error of the network ---- */

/* @implements ov2:020F7574 ds wfcErrorLeave */
void wfcErrorLeave(WfcError *self)
{
    menuListClear(&gWfcScreen->list);
    gWfcScreen->showsError = 0;
}

/* @implements ov2:020F759C ds wfcErrorEnter
   a small error goes back to the page it came from, any other to the main menu */
BOOL wfcErrorEnter(WfcError *self, WfcPage *from)
{
    wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL);
    wfcScreenShowRow(gWfcScreen, -1, 0);
    mpScreenHideBack(gWfcScreen);
    inetGetErrorText(self->text, 0x400);
    self->kind = inetRecover();
    self->fresh = 1;
    gWfcScreen->showsError = 1;
    if (self->kind == 1) {
        self->next = from;
        return TRUE;
    }
    self->next = &wfcMainPage;
    return FALSE;
}

/* @implements ov2:020F7610 ds wfcErrorUpdate
   the OK comes when the network is closed; after the worst error there is none */
void wfcErrorUpdate(WfcError *self)
{
    if (self->fresh) {
        mpScreenShowText(gWfcScreen, self->text, -1, FALSE);
        if (self->kind == 7) {
            gWfcScreen->screen = 1;
            mpScreenSay(gWfcScreen, 0x1255, -1, FALSE);
        }
        self->fresh = 0;
    }
    if ((!inetIsOnline() || self->kind == 1) && self->kind != 7) {
        if (gWfcScreen->list.count == 0) {
            menuListAdd(&gWfcScreen->list, 0xB76, -1, -1, -1);
            menuListUpdate(&gWfcScreen->list, FALSE);
        }
        if (menuListTake(&gWfcScreen->list) != -1) {
            mpScreenSay(gWfcScreen, -1, -1, FALSE);
            soundMenuChoose();
            wfcScreenGoToPage(gWfcScreen, WFC_TURN_BACK, self->next);
        }
    }
}

/* ---- the first page: closes what is left of a game before ---- */

/* @implements ov2:020F76DC ds wfcFirstLeave */
void wfcFirstLeave(WfcPage *self)
{
    gWfcScreen->hidesSignal = 1;
}

/* @implements ov2:020F76EC ds wfcFirstEnter */
BOOL wfcFirstEnter(WfcPage *self, WfcPage *from)
{
    wfcScreenGoToPage(gWfcScreen, WFC_NONE, NULL);
    return FALSE;
}

/* @implements ov2:020F7704 ds wfcFirstUpdate */
void wfcFirstUpdate(WfcPage *self)
{
    if (!playersAreMany()) {
        inetStart();
    }
    wfcScreenGoToPage(gWfcScreen, WFC_CUT, &wfcMainPage);
}

/* ---- connect, friends, settings ---- */

/* @implements ov2:020F7728 ds wfcMainMenuLeave */
void wfcMainMenuLeave(WfcMainMenu *self)
{
    menuListClear(&gWfcScreen->list);
}

/* @implements ov2:020F7740 ds wfcMainMenuEnter
   the line chosen last is chosen again */
BOOL wfcMainMenuEnter(WfcMainMenu *self, WfcPage *from)
{
    if (from == self->cameFrom && from != NULL) {
        wfcScreenGoToPage(gWfcScreen, WFC_CLOSE_SUB, NULL);
        self->cameFrom = NULL;
    } else {
        wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL);
    }
    wfcScreenShowRow(gWfcScreen, 3, 0);
    mpScreenShowBack(gWfcScreen);
    gWfcScreen->hidesSignal = 1;
    menuListAdd(&gWfcScreen->list, 0xCBC, 0x1123, 0xF00, 0xEFE);
    menuListAdd(&gWfcScreen->list, 0xCBD, 0x1124, -1, -1);
    menuListAdd(&gWfcScreen->list, 0xCBE, 0x1125, 0xF00, 0xEFE);
    if (self->selected == -1) {
        self->selected = 0;
    }
    menuListSelect(&gWfcScreen->list, self->selected);
    self->fresh = 1;
    return FALSE;
}

}
