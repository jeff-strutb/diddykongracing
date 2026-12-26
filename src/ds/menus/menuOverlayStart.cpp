/* menuOverlayStart.cpp: what runs when the overlay of the menus is loaded. The makers of its screens are entered in the
   list of levels, and the pages of the Nintendo WFC menu get their tables; for each thing the compiler's library is
   told how to end it. */
#include "ds.h"
#include "nitro.h"

extern "C" {
typedef struct { const void *vt; void *prev, *next, *level; } ScreenMaker;              /* 0x10 */
typedef struct { NitroDtorLink link; ScreenMaker maker; } ScreenMakerStatics;

/* the makers of the screens with several players */
typedef struct {
    NitroDtorLink wfcLink, joinLink, downloadLink, hostLink, wirelessLink;              /* 00 */
    ScreenMaker download;                       /* 3C */
    ScreenMaker wfc;                            /* 4C */
    ScreenMaker host;                           /* 5C */
    ScreenMaker join;                           /* 6C */
    ScreenMaker wireless;                       /* 7C */
} MpMakerStatics;

void *sceneMakerInit(void *maker, const void *level);
void *trackMenuMakerInit(void *maker, const void *level);
void *trackMenuMakerDestroy(void *maker);
void *resultsMakerInit(void *maker, const void *level);
void *startScreenMakerDestroy(void *maker);
void *resultsMakerDestroy(void *maker);
void *mpMenuMakerDestroy(void *maker);
void *editorMakerDestroy(void *maker);
void *frontMenuMakerDestroy(void *maker);
void *wfcStartDestroy(void *page);
void *wfcMainMenuDestroy(void *page);
void *wfcOnlineDestroy(void *page);
void *strangerOptionsDestroy(void *page);
void *matchmakingDestroy(void *page);
void *friendOptionsDestroy(void *page);
void *wfcDisconnectDestroy(void *page);
void *wfcFriendsDestroy(void *page);
void *ownCodeDestroy(void *page);
void *friendCodeDestroy(void *page);
void *newNameDestroy(void *page);
void *friendNameDestroy(void *page);
void *rosterDestroy(void *page);
void *wfcSettingsDestroy(void *page);

extern u8 vtStartScreenRegister[], vtMpMenuRegister[], vtWishShopRegister[], vtFrontMenuRegister[];
extern u8 vtWfcGameOptions[], vtWfcOnlinePage[], vtWfcRosterPage[], vtWfcFriendNamePage[], vtWfcMainPage[];
extern u8 vtWfcNewNamePage[], vtWfcStartPage[], vtWfcFriendCodePage[], vtWfcSettingsPage[], vtWfcOwnCodePage[];
extern u8 vtWfcPage[], vtWfcFriendsPage[], vtWfcDisconnectPage[], vtWfcPagesStart[], vtWfcPagesStartPart[], vtWfcMatchmakingPage[];
extern const u8 startScreenLevel[], trackMenuLevel[], resultsLevel[], mpHostLevel[], mpWfcLevel[];
extern const u8 mpWirelessLevel[], mpDownloadLevel[], mpJoinLevel[], trackEditorLevel[], frontMenuLevel[];

extern ScreenMakerStatics startScreenStatics, wishShopStatics;
extern NitroDtorLink startScreenLink, mpMenuLink, wishShopLink;
extern ScreenMaker startScreenMaker, trackMenuMakerObject, resultsMakerObject, trackEditorMaker, frontMenuMaker;
extern NitroDtorLink trackMenuLink, resultsLink;
extern MpMakerStatics mpMenuStatics;
extern ScreenMaker mpDownloadMaker, mpWfcMaker, mpHostMaker, mpJoinMaker, mpWirelessMaker;
extern NitroDtorLink mpJoinLink, mpDownloadLink, mpHostLink, mpWirelessLink;
extern struct { u8 gameExists; u8 pad01[3]; ScreenMakerStatics screen; } gGameExists;
extern NitroDtorLink frontMenuLink;

/* The pages of the Nintendo WFC menu, each with its own fields; the memory is cut in pieces of 0x80 bytes. */
extern struct { void *menu; const void *start; u8 pad08[0x40]; const void *settings; } gWfcScreen;
extern struct {
    u8 pad00[0x1C];
    const void *disconnect;                     /* 1C */
    u8 pad20[0x20];
    const void *online;                         /* 40 */
    u8 pad44[0x14];
    const void *newName;                        /* 58 */
    u8 pad5C[0xC];
    const void *friends;                        /* 68 */
    u8 pad6C[0xC];
    const void *mainMenu;                       /* 78 */
} wfcSettingsBase;
extern struct {
    u8 pad00[8];
    const void *friendName;                     /* 08 */
    u8 pad0C[0x14];
    const void *matchmaking;                    /* 20 */
    u8 pad24[0x18];
    const void *strangerOptions;                /* 3C */
    u8 pad40[0xC];
    s32 strangerCursor;                         /* 4C */
    u8 pad50[0x2C];
    const void *friendOptions;                  /* 7C */
} wfcFriendNamePageBase;
extern struct { u8 pad00[0xC]; s32 friendCursor; u8 pad10[0x2C]; const void *ownCode; } wfcOwnCodePageBase;
extern struct { u8 pad00[0x18]; const void *friendCode; } wfcFriendCodePageBase;
extern struct { u8 pad00[0x2C]; const void *roster; } wfcRosterPageBase;
extern u8 wfcStartPage[], wfcSettingsPage[], wfcDisconnectPage[], wfcOnlinePage[], wfcNewNamePage[], wfcFriendsPage[];
extern u8 wfcMainPage[], wfcFriendNamePage[], wfcMatchmakingPage[], wfcStrangerGamePage[], wfcFriendGamePage[], wfcOwnCodePage[];
extern u8 wfcFriendCodePage[], wfcRosterPage[];
extern NitroDtorLink wfcRosterLink, wfcOnlineLink, wfcNewNameLink, wfcFriendsLink, wfcStartLink, wfcOwnCodeLink;
extern NitroDtorLink wfcSettingsLink, wfcFriendGameLink, wfcMatchmakingLink, wfcStrangerGameLink, wfcFriendCodeLink, wfcFriendNameLink;
extern NitroDtorLink wfcMainLink, wfcDisconnectLink;

/* a page is a WfcPage first, then what it is */
static inline void pageSetTable(const void *table, const void **page) {
    *page = vtWfcPage;
    *page = table;
}

/* @implements ov2:020FEF74 ds startScreenRegister */
void startScreenRegister(void) {
    sceneMakerInit(&startScreenMaker, startScreenLevel);
    startScreenStatics.maker.vt = vtStartScreenRegister;
    __register_global_object(&startScreenMaker, startScreenMakerDestroy, &startScreenLink);
}

/* @implements ov2:020FEFA8 ds trackMenuRegister */
void trackMenuRegister(void) {
    trackMenuMakerInit(&trackMenuMakerObject, trackMenuLevel);
    __register_global_object(&trackMenuMakerObject, trackMenuMakerDestroy, &trackMenuLink);
}

/* @implements ov2:020FEFD0 ds worldMenuRegister */
void worldMenuRegister(void) {
    resultsMakerInit(&resultsMakerObject, resultsLevel);
    __register_global_object(&resultsMakerObject, resultsMakerDestroy, &resultsLink);
}

/* @implements ov2:020FEFF8 ds mpMenuRegister
   one menu serves five screens */
void mpMenuRegister(void) {
    sceneMakerInit(&mpWirelessMaker, mpWirelessLevel);
    mpMenuStatics.wireless.vt = vtMpMenuRegister;
    __register_global_object(&mpWirelessMaker, mpMenuMakerDestroy, &mpWirelessLink);
    sceneMakerInit(&mpDownloadMaker, mpDownloadLevel);
    mpMenuStatics.download.vt = vtMpMenuRegister;
    __register_global_object(&mpDownloadMaker, mpMenuMakerDestroy, &mpDownloadLink);
    sceneMakerInit(&mpJoinMaker, mpJoinLevel);
    mpMenuStatics.join.vt = vtMpMenuRegister;
    __register_global_object(&mpJoinMaker, mpMenuMakerDestroy, &mpJoinLink);
    sceneMakerInit(&mpWfcMaker, mpWfcLevel);
    mpMenuStatics.wfc.vt = vtMpMenuRegister;
    __register_global_object(&mpWfcMaker, mpMenuMakerDestroy, &mpMenuLink);
    sceneMakerInit(&mpHostMaker, mpHostLevel);
    mpMenuStatics.host.vt = vtMpMenuRegister;
    __register_global_object(&mpHostMaker, mpMenuMakerDestroy, &mpHostLink);
}

/* @implements ov2:020FF0BC ds wishShopRegister */
void wishShopRegister(void) {
    sceneMakerInit(&trackEditorMaker, trackEditorLevel);
    wishShopStatics.maker.vt = vtWishShopRegister;
    __register_global_object(&trackEditorMaker, editorMakerDestroy, &wishShopLink);
}

/* @implements ov2:020FF0F0 ds wfcPagesStart
   the two pages of options begin as one and the same thing, with no cursor */
void wfcPagesStart(void) {
    pageSetTable(vtWfcOnlinePage, &wfcSettingsBase.online);
    __register_global_object(wfcOnlinePage, wfcOnlineDestroy, &wfcOnlineLink);
    pageSetTable(vtWfcDisconnectPage, &wfcSettingsBase.disconnect);
    __register_global_object(wfcDisconnectPage, wfcDisconnectDestroy, &wfcDisconnectLink);
    pageSetTable(vtWfcFriendCodePage, &wfcFriendCodePageBase.friendCode);
    __register_global_object(wfcFriendCodePage, friendCodeDestroy, &wfcFriendCodeLink);
    pageSetTable(vtWfcFriendNamePage, &wfcFriendNamePageBase.friendName);
    __register_global_object(wfcFriendNamePage, friendNameDestroy, &wfcFriendNameLink);
    pageSetTable(vtWfcNewNamePage, &wfcSettingsBase.newName);
    __register_global_object(wfcNewNamePage, newNameDestroy, &wfcNewNameLink);
    pageSetTable(vtWfcFriendsPage, &wfcSettingsBase.friends);
    __register_global_object(wfcFriendsPage, wfcFriendsDestroy, &wfcFriendsLink);
    pageSetTable(vtWfcRosterPage, &wfcRosterPageBase.roster);
    __register_global_object(wfcRosterPage, rosterDestroy, &wfcRosterLink);
    pageSetTable(vtWfcGameOptions, &wfcFriendNamePageBase.strangerOptions);
    wfcFriendNamePageBase.strangerCursor = -1;
    wfcFriendNamePageBase.strangerOptions = vtWfcPagesStart;
    __register_global_object(wfcStrangerGamePage, strangerOptionsDestroy, &wfcStrangerGameLink);
    pageSetTable(vtWfcGameOptions, &wfcFriendNamePageBase.friendOptions);
    wfcOwnCodePageBase.friendCursor = -1;
    wfcFriendNamePageBase.friendOptions = vtWfcPagesStartPart;
    __register_global_object(wfcFriendGamePage, friendOptionsDestroy, &wfcFriendGameLink);
    pageSetTable(vtWfcStartPage, &gWfcScreen.start);
    __register_global_object(wfcStartPage, wfcStartDestroy, &wfcStartLink);
    pageSetTable(vtWfcMainPage, &wfcSettingsBase.mainMenu);
    __register_global_object(wfcMainPage, wfcMainMenuDestroy, &wfcMainLink);
    pageSetTable(vtWfcMatchmakingPage, &wfcFriendNamePageBase.matchmaking);
    __register_global_object(wfcMatchmakingPage, matchmakingDestroy, &wfcMatchmakingLink);
    pageSetTable(vtWfcOwnCodePage, &wfcOwnCodePageBase.ownCode);
    __register_global_object(wfcOwnCodePage, ownCodeDestroy, &wfcOwnCodeLink);
    pageSetTable(vtWfcSettingsPage, &gWfcScreen.settings);
    __register_global_object(wfcSettingsPage, wfcSettingsDestroy, &wfcSettingsLink);
}

/* @implements ov2:020FF2E8 ds frontMenuRegister */
void frontMenuRegister(void) {
    sceneMakerInit(&frontMenuMaker, frontMenuLevel);
    gGameExists.screen.maker.vt = vtFrontMenuRegister;
    __register_global_object(&frontMenuMaker, frontMenuMakerDestroy, &frontMenuLink);
}
}
