/* wfcPageEnds.cpp: how the pages of the Nintendo WFC menu end. None of them owns anything, so the first function of each
   pair does nothing and the second only gives the memory back. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"
#include "wfcscreens.h"

extern "C" {
/* @implements ov2:020FC4A0 ds wfcPageIsFixed
   the pages that are always there; those of the heap have another */
BOOL wfcPageIsFixed(WfcPage *self) {
    return TRUE;
}

/* @implements ov2:020FC4A4 ds wfcPageDestroy
   the empty page itself; its table is set by nobody */
void wfcPageDestroy(WfcPage *self) {
}

/* @implements ov2:020FC4A8 ds wfcPageDelete */
WfcPage *wfcPageDelete(WfcPage *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC4B4 ds wfcSavingDestroy */
void wfcSavingDestroy(WfcSaving *self) {
}

/* @implements ov2:020FC4B8 ds wfcSavingDelete */
WfcSaving *wfcSavingDelete(WfcSaving *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC4C4 ds wfcErrorDestroy */
void wfcErrorDestroy(WfcError *self) {
}

/* @implements ov2:020FC4C8 ds wfcErrorDelete */
WfcError *wfcErrorDelete(WfcError *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC4D4 ds wfcConnectDestroy */
void wfcConnectDestroy(WfcConnect *self) {
}

/* @implements ov2:020FC4D8 ds wfcConnectDelete */
WfcConnect *wfcConnectDelete(WfcConnect *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC4E4 ds wfcStartDestroy
   the page the menu begins with */
void wfcStartDestroy(WfcPage *self) {
}

/* @implements ov2:020FC4E8 ds wfcStartDelete */
WfcPage *wfcStartDelete(WfcPage *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC4F4 ds wfcMainMenuDestroy */
void wfcMainMenuDestroy(WfcMainMenu *self) {
}

/* @implements ov2:020FC4F8 ds wfcMainMenuDelete */
WfcMainMenu *wfcMainMenuDelete(WfcMainMenu *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC504 ds wfcOnlineDestroy */
void wfcOnlineDestroy(WfcOnline *self) {
}

/* @implements ov2:020FC508 ds wfcOnlineDelete */
WfcOnline *wfcOnlineDelete(WfcOnline *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC514 ds matchOptionsDestroy */
void matchOptionsDestroy(WfcOptions *self) {
}

/* @implements ov2:020FC518 ds matchOptionsDelete */
WfcOptions *matchOptionsDelete(WfcOptions *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC524 ds strangerOptionsDestroy */
void strangerOptionsDestroy(WfcOptions *self) {
}

/* @implements ov2:020FC528 ds strangerOptionsDelete */
WfcOptions *strangerOptionsDelete(WfcOptions *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC534 ds matchmakingDestroy */
void matchmakingDestroy(WfcMatchmaking *self) {
}

/* @implements ov2:020FC538 ds matchmakingDelete */
WfcMatchmaking *matchmakingDelete(WfcMatchmaking *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC544 ds friendOptionsDestroy */
void friendOptionsDestroy(WfcOptions *self) {
}

/* @implements ov2:020FC548 ds friendOptionsDelete */
WfcOptions *friendOptionsDelete(WfcOptions *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC554 ds wfcDisconnectDestroy */
void wfcDisconnectDestroy(WfcDisconnect *self) {
}

/* @implements ov2:020FC558 ds wfcDisconnectDelete */
WfcDisconnect *wfcDisconnectDelete(WfcDisconnect *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC564 ds wfcFriendsDestroy */
void wfcFriendsDestroy(WfcFriends *self) {
}

/* @implements ov2:020FC568 ds wfcFriendsDelete */
WfcFriends *wfcFriendsDelete(WfcFriends *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC574 ds ownCodeDestroy */
void ownCodeDestroy(WfcOwnCode *self) {
}

/* @implements ov2:020FC578 ds ownCodeDelete */
WfcOwnCode *ownCodeDelete(WfcOwnCode *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC584 ds friendCodeDestroy */
void friendCodeDestroy(WfcFriendCode *self) {
}

/* @implements ov2:020FC588 ds friendCodeDelete */
WfcFriendCode *friendCodeDelete(WfcFriendCode *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC594 ds wfcNameDestroy */
void wfcNameDestroy(WfcNewName *self) {
}

/* @implements ov2:020FC598 ds wfcNameDelete */
WfcNewName *wfcNameDelete(WfcNewName *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC5A4 ds newNameDestroy */
void newNameDestroy(WfcNewName *self) {
}

/* @implements ov2:020FC5A8 ds newNameDelete */
WfcNewName *newNameDelete(WfcNewName *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC5B4 ds friendNameDestroy */
void friendNameDestroy(WfcFriendName *self) {
}

/* @implements ov2:020FC5B8 ds friendNameDelete */
WfcFriendName *friendNameDelete(WfcFriendName *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC5C4 ds rosterDestroy */
void rosterDestroy(WfcRoster *self) {
}

/* @implements ov2:020FC5C8 ds rosterDelete */
WfcRoster *rosterDelete(WfcRoster *self) {
    objectFree(self);
    return self;
}

/* @implements ov2:020FC5D4 ds wfcSettingsDestroy */
void wfcSettingsDestroy(WfcSettings *self) {
}

/* @implements ov2:020FC5D8 ds wfcSettingsDelete */
WfcSettings *wfcSettingsDelete(WfcSettings *self) {
    objectFree(self);
    return self;
}
}
