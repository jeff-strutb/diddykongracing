/* wfcConnect.cpp: the menu of the Nintendo WFC: its main page chooses between connecting, the friends and the settings;
   then the pages that connect and disconnect, and the menu that is shown while the player is online. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"
#include "wfcscreens.h"

#pragma always_inline on                        /* the small functions, also inside one another */

extern "C" {
void inetStart(void);

#pragma optimize_for_size on
/* @implements ov2:020F7820 ds wfcMainMenuUpdate
   connect after a question that depends on what the card and the console hold, see the friends, or open the settings */
void wfcMainMenuUpdate(WfcMainMenu *self) {
    u16 first[0x200];
    u16 second[0x200];
    u16 third[0x200];
    if (self->fresh)
        self->fresh = 0;
    if (mpScreenWantsBack(gWfcScreen)) {
        if (playersAreMany())
            netSessionClose();
        gOverInternet = 0;
        soundMenuBack();
        wfcSayNothing();
        wfcScreenGoToMode(gWfcScreen, 3, 9);
        return;
    }
    switch (self->selected = menuListTake(&gWfcScreen->list)) {
    case 0:
        soundMenuChoose();
        wfcSayNothing();
        if (inetGetSettings() == 3) {
            inetWriteErrorText(0x14FB, third, 0x400);
            mpScreenShowText(gWfcScreen, third, 0xF0, 0);
            menuListSelect(&gWfcScreen->list, 2);
        } else if (inetHasNoProfile()) {
            inetWriteErrorText(0xC8E, first, 0x400);
            WfcQuestion *question = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
            if (question) {
                WfcConnect *connect = (WfcConnect *) objectNew(sizeof(WfcConnect));
                if (connect)
                    wfcConnectInit(connect, 1);
                wfcQuestionInit(question, first, connect, self, 1);
            }
            wfcGoTo(7, question);
        } else if (inetIsOtherConsole()) {
            inetWriteErrorText(0xC90, third, 0x400);
            inetWriteErrorText(0xC91, first, 0x400);
            inetWriteErrorText(0xC92, second, 0x400);
            WfcMessage *warning = (WfcMessage *) objectNew(sizeof(WfcMessage));
            if (warning) {
                WfcQuestion *question = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
                if (question) {
                    WfcMessage *message = (WfcMessage *) objectNew(sizeof(WfcMessage));
                    if (message) {
                        WfcMessage *message2 = (WfcMessage *) objectNew(sizeof(WfcMessage));
                        if (message2) {
                            WfcQuestion *question2 = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
                            if (question2) {
                                WfcConnect *connect = (WfcConnect *) objectNew(sizeof(WfcConnect));
                                if (connect)
                                    wfcConnectInit(connect, 2);
                                wfcQuestionInit(question2, second, connect, self, 0);
                            }
                            wfcMessageInit(message2, textGet(0x11B3, 0), question2);
                        }
                        wfcMessageInit(message, textGet(0x11A7, 0), message2);
                    }
                    wfcQuestionInit(question, first, message, self, 0);
                }
                wfcMessageInit(warning, third, question);
            }
            wfcGoTo(7, warning);
        } else {
            inetWriteErrorText(0xC8D, first, 0x400);
            WfcQuestion *question = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
            if (question) {
                WfcConnect *connect = (WfcConnect *) objectNew(sizeof(WfcConnect));
                if (connect)
                    wfcConnectInit(connect, 0);
                wfcQuestionInit(question, first, connect, self, 1);
            }
            wfcGoTo(7, question);
        }
        break;
    case 1:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcFriendsPage);
        break;
    case 2:
        soundMenuChoose();
        wfcSayNothing();
        musicStop(30);
        self->cameFrom = &wfcSettingsPage;
        wfcGoTo(5, &wfcSettingsPage);
        break;
    }
}

/* @implements ov2:020F7B7C ds wfcConnectLeave */
void wfcConnectLeave(WfcConnect *self) {
    wfcRemoveWaiting();
}

/* @implements ov2:020F7BA4 ds wfcConnectEnter */
BOOL wfcConnectEnter(WfcConnect *self, WfcPage *from) {
    u8 unused[0x14];
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, -1, 1);
    if (self->kind > 1)
        inetMakeUser();
    gWfcScreen->connecting = 1;
    inetConnect();
    self->fresh = 1;
    tuningInit(unused);
    return FALSE;
}

/* @implements ov2:020F7BF8 ds wfcConnectUpdate
   online: to the menu there, after the card was written if that is needed, or to a new name if the old one was refused */
void wfcConnectUpdate(WfcConnect *self) {
    u16 text[0x200];
    if (self->fresh) {
        inetWriteErrorText(0xC93, text, 0x400);
        mpScreenShowText(gWfcScreen, text, -1, 1);
        self->fresh = 0;
    }
    if (inetIsOnline()) {
        gNetError = 0;
        wfcSayNothing();
        if (libDwcGetLoginResultWord() == 2) {
            wfcSettingsBase.disconnectNext = &wfcNewNamePage;
            wfcShowText(10, 0x14F9, &wfcDisconnectPage);
        } else if (self->kind) {
            inetWriteErrorText(0xC8F, text, 0x400);
            WfcMessage *message;
            WfcSaving *saving = (WfcSaving *) objectNew(sizeof(WfcSaving));
            if (saving) {
                message = (WfcMessage *) objectNew(sizeof(WfcMessage));
                if (message)
                    wfcMessageInit(message, text, &wfcOnlinePage);
                wfcSavingInit(saving, message);
            }
            wfcGoTo(10, saving);
        } else {
            saveCommon();
            wfcGoTo(7, &wfcOnlinePage);
        }
    }
}

/* @implements ov2:020F7D24 ds wfcDisconnectLeave */
void wfcDisconnectLeave(WfcDisconnect *self) {
}

/* @implements ov2:020F7D28 ds wfcDisconnectEnter */
BOOL wfcDisconnectEnter(WfcDisconnect *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, -1, 1);
    inetDisconnect();
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020F7D60 ds wfcDisconnectUpdate */
void wfcDisconnectUpdate(WfcDisconnect *self) {
    u16 text[0x200];
    if (self->fresh) {
        inetWriteErrorText(0xC95, text, 0x400);
        mpScreenShowText(gWfcScreen, text, -1, 1);
        self->fresh = 0;
    }
    if (!inetIsOnline()) {
        wfcSayNothing();
        gWfcScreen->hidesSignal = 1;
        inetWriteErrorText(0xC97, text, 0x400);
        WfcMessage *message;
        WfcSaving *saving = (WfcSaving *) objectNew(sizeof(WfcSaving));
        if (saving) {
            message = (WfcMessage *) objectNew(sizeof(WfcMessage));
            if (message)
                wfcMessageInit(message, text, self->next);
            wfcSavingInit(saving, message);
        }
        wfcGoTo(10, saving);
    }
}

/* @implements ov2:020F7E1C ds wfcOnlineLeave */
void wfcOnlineLeave(WfcOnline *self) {
    menuListClear(&gWfcScreen->list);
}

/* @implements ov2:020F7E34 ds wfcOnlineEnter
   a game with strangers, one opened to friends, one that a friend opened, and the friends */
BOOL wfcOnlineEnter(WfcOnline *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 4, 0);
    mpScreenShowBack(gWfcScreen);
    menuListAdd(&gWfcScreen->list, 0xF60, 0x11B6, -1, -1);
    menuListAdd(&gWfcScreen->list, 0xF61, 0x11B7, -1, -1);
    menuListAdd(&gWfcScreen->list, 0xF62, 0x11B8, 0xD50, 0xD5F);
    menuListAdd(&gWfcScreen->list, 0xF63, 0x11B9, 0xD50, 0xD5F);
    menuListItemHideIcon(menuListItem(&gWfcScreen->list, 2));
    menuListItemHideIcon(menuListItem(&gWfcScreen->list, 3));
    if (self->selected == -1)
        self->selected = 0;
    menuListSelect(&gWfcScreen->list, self->selected);
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020F7F30 ds wfcOnlineUpdate
   a sign stands beside the friends when one of them is there, and beside the third line when a game is open */
void wfcOnlineUpdate(WfcOnline *self) {
    u16 text[0x200];
    if (self->fresh) {
        if (gNetError == 3)
            mpScreenSay(gWfcScreen, 0x916, 120, 0);
        else if (gNetError == 4)
            mpScreenSay(gWfcScreen, 0x917, 120, 0);
        gNetError = 0;
        self->fresh = 0;
    }
    FriendStatus *status = inetGetFirstFriend();
    _Bool here = FALSE;
    for (; status; status = inetGetNextFriend())
        here |= status->state != 0;
    if (here)
        menuListItemShowIcon(menuListItem(&gWfcScreen->list, 3));
    else
        menuListItemHideIcon(menuListItem(&gWfcScreen->list, 3));
    if (netSessionCountRooms())
        menuListItemShowIcon(menuListItem(&gWfcScreen->list, 2));
    else
        menuListItemHideIcon(menuListItem(&gWfcScreen->list, 2));
    if (mpScreenWantsBack(gWfcScreen)) {
        inetWriteErrorText(0xC94, text, 0x400);
        soundMenuBack();
        wfcSayNothing();
        wfcSettingsBase.disconnectNext = &wfcMainPage;
        WfcQuestion *question = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
        if (question)
            wfcQuestionInit(question, text, &wfcDisconnectPage, self, 1);
        wfcGoTo(7, question);
        return;
    }
    switch (self->selected = menuListTake(&gWfcScreen->list)) {
    case 0:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcStrangerGamePage);
        break;
    case 1:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcFriendGamePage);
        break;
    case 2:
        soundMenuChoose();
        wfcSayNothing();
        wfcScreenGoToScreen(gWfcScreen, 3, 3);
        break;
    case 3:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcRosterPage);
        break;
    }
}
#pragma optimize_for_size off
}
