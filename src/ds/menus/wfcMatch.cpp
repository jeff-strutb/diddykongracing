/* wfcMatch.cpp: the two pages where a game over the internet is chosen, with strangers or for friends: how many players
   and which kind of game. The first leads to the page that looks for the players and starts the race with them. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"
#include "wfcscreens.h"

#define KIND_BATTLE 1
#define KIND_3 3                                /* only among friends */

#pragma always_inline on                        /* the small functions, also inside one another */

extern "C" {
typedef struct { u32 b[3]; } FriendDataWords;       /* DWCFriendData, copied as a whole */

extern const u8 wfcPlayerCounts[3];             /* how many players: 2, 4, 6 */
extern const s16 wfcKindPictures[5];            /* the picture of each kind of game, */
extern const s16 wfcKindPalettes[5];            /* and its colours */
extern s32 wfcFriendsPlayers;                      /* players in the game for friends */
extern u8 gGameRules[4];
extern s32 gNetGameKind;                          /* the kind of game */
extern u32 gNetSeed;
extern struct { u8 pad00[0x20]; s32 team; u8 pad24[0x24]; } gameChoices[8];
extern s32 gNetLeft;

void playersPanelShowVehicles(ScreenScene *self);
void playersPanelKeepRows(ScreenScene *self);
void playersPanelDropRows(ScreenScene *self);
void playersPanelSetY(ScreenScene *self, s32 a);
void matchmakingGotCode(WfcMatchmaking *self, FriendCodePacket *packet);

/* the number of players, the name of the game and its picture on both sides */
static inline void optionsShow(WfcOptions *self) {
    textSymbolRemove(&self->playersNumber);
    menuLabelPointerRelease(&self->kindName);
    spriteRemoveIn(&self->pictures[0]);
    spriteRemoveIn(&self->pictures[1]);
    self->playersNumber = spriteListAddNumberAt(gSprites, wfcPlayerCounts[self->players], 2, 0xA3, 0x1F, 1);
    self->kindName = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0x7E000, 0);
    menuLabelSetText(self->kindName, textGet(netGameKindTexts[self->kind], 0), 2, 1);
    self->pictures[0] = spriteListAddAt(gSprites, wfcKindPictures[self->kind], wfcKindPalettes[self->kind], 0x34, 0x7C, 1);
    self->pictures[1] = spriteListAddAt(gSprites, wfcKindPictures[self->kind], wfcKindPalettes[self->kind], 0xC8, 0x7C, 1);
}

static inline void optionsSetRow(WfcOptions *self, s32 row) {
    self->row = row;
    arrowPairSetActive(self->rows[self->row], TRUE);
}

static inline void optionsChangeRow(WfcOptions *self, s32 row) {
    arrowPairSetActive(self->rows[self->row], FALSE);
    optionsSetRow(self, row);
}

static inline BOOL optionsEnter(WfcOptions *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 12, 0);
    mpScreenShowBack(gWfcScreen);
    netScreenSetBottomText(gWfcScreen, 0xF81, 1, -6);
    self->playersTitle = objectListMakeOwn(gObjects, 0x129, 4, 0x54000, 0x24000, 0);
    menuLabelSetText(self->playersTitle, textGet(0xF71, 0), 2, 1);
    self->kindTitle = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0x55000, 0);
    menuLabelSetText(self->kindTitle, textGet(0xF72, 0), 2, 1);
    self->rows[0] = arrowPairNew(0x7E, 10, 0x36);
    self->rows[1] = arrowPairNew(4, 0x63, 0xE0);
    optionsSetRow(self, 0);
    if (self->players == -1)
        self->playersWanted = self->players = 1;
    while (self->kind == KIND_BATTLE && wfcPlayerCounts[self->players] > 4)
        self->players = remainderS32(self->players + 2, 3);
    optionsShow(self);
    self->from = from;
    self->fresh = 1;
    return TRUE;
}

/* has the player opened this kind of game: a battle needs one of the four places for it */
static inline BOOL optionsKindIsOpen(s32 kind) {
    switch (kind) {
    case KIND_BATTLE:
        return progressIsUnlocked(gameProgress, 8) || progressIsUnlocked(gameProgress, 0x10) || progressIsUnlocked(gameProgress, 0x20)
            || progressIsUnlocked(gameProgress, 0x40);
    case KIND_3:
        return progressIsUnlocked(gameProgress, 0x1000);
    case 4:
        return progressIsUnlocked(gameProgress, 4);
    default:
        return TRUE;
    }
}

/* a battle has four players at most; after it the number is again what was wished */
static inline void optionsFitPlayers(WfcOptions *self) {
    if (self->kind == KIND_BATTLE) {
        self->playersWanted = self->players;
        while (wfcPlayerCounts[self->players] > 4)
            self->players--;
    } else {
        self->players = self->playersWanted;
    }
}

static inline void optionsControlRows(WfcOptions *self) {
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0x1127, -1, 0);
        self->fresh = 0;
    }
    for (s32 i = 0; i < 2; i++)
        arrowPairUpdate(self->rows[i]);
    if (gWfcScreen->menu->pressed & (KEY_UP | KEY_DOWN)) {
        arrowPairSetActive(self->rows[self->row], FALSE);
        self->row = remainderS32(self->row + 1, 2);
        arrowPairSetActive(self->rows[self->row], TRUE);
        soundMenuMove();
    }
}

static inline void optionsControlPlayers(WfcOptions *self) {
    BOOL left = arrowPairTakeLeft(self->rows[0]);
    BOOL right = arrowPairTakeRight(self->rows[0]);
    if (left || right) {
        soundMenuMove();
        self->players = fxWrap(self->players + (left ? -1 : 1), 0, 2);
        while (self->kind == KIND_BATTLE && wfcPlayerCounts[self->players] > 4)
            self->players = remainderS32(self->players + 1, 3);
        self->playersWanted = self->players;
        optionsShow(self);
        optionsChangeRow(self, 0);
    }
}

static inline void optionsControlBack(WfcOptions *self) {
    if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcSayNothing();
        wfcGoTo(7, self->from);
    }
}

/* "Start Match", or A */
#define OPTIONS_ARE_TAKEN() \
    (menuButtonTakePress((Widget *) gWfcScreen->bottomItem) || (gWfcScreen->menu->pressed & KEY_A))

/* the page before this one is not needed again */
static inline void optionsForgetFrom(WfcOptions *self) {
    if (!self->from->isFixed()) {
        if (self->from)
            self->from->free();
    }
}

#pragma optimize_for_size on
/* @implements ov2:020F8154 ds matchOptionsLeave */
void matchOptionsLeave(WfcOptions *self) {
    menuLabelPointerRelease(&self->playersTitle);
    menuLabelPointerRelease(&self->kindTitle);
    textSymbolRemove(&self->playersNumber);
    menuLabelPointerRelease(&self->kindName);
    spriteRemoveIn(&self->pictures[0]);
    spriteRemoveIn(&self->pictures[1]);
    netScreenSetBottomText(gWfcScreen, -1, 1, 0);
    for (s32 i = 0; i < 2; i++) {
        ArrowPair *row = self->rows[i];
        if (row) {
            if (row) {
                arrowPairDestroy(row);
                objectFree(row);
            }
            self->rows[i] = NULL;
        }
    }
}

/* @implements ov2:020F81C0 ds matchOptionsEnter
   of the class that both pages come from; they have it again */
BOOL matchOptionsEnter(WfcOptions *self, WfcPage *from) {
    return optionsEnter(self, from);
}

/* @implements ov2:020F83AC ds strangerOptionsEnter */
BOOL strangerOptionsEnter(WfcOptions *self, WfcPage *from) {
    return optionsEnter(self, from);
}

static inline void optionsTurnKind(WfcOptions *self, s32 by) {
    do {
        do {
            self->kind = fxWrap(self->kind + by, 0, 4);
        } while (!optionsKindIsOpen(self->kind));
    } while (self->kind == KIND_3);
}

/* @implements ov2:020F8598 ds strangerOptionsUpdate
   left and right change the players or the kind of game, never to the kind that is only for friends */
void strangerOptionsUpdate(WfcOptions *self) {
    optionsControlRows(self);
    optionsControlPlayers(self);
    BOOL left = arrowPairTakeLeft(self->rows[1]);
    BOOL right = arrowPairTakeRight(self->rows[1]);
    if (left || right) {
        soundMenuMove();
        optionsTurnKind(self, left ? -1 : 1);
        optionsFitPlayers(self);
        optionsShow(self);
        optionsChangeRow(self, 1);
    }
    optionsControlBack(self);
    if (OPTIONS_ARE_TAKEN()) {
        optionsForgetFrom(self);
        soundMenuChoose();
        wfcSayNothing();
        s32 kind = self->kind;
        wfcFriendNamePageBase.matchmaking.players = wfcPlayerCounts[self->players];
        wfcFriendNamePageBase.matchmaking.friends = 0;
        wfcFriendNamePageBase.matchmaking.kind = kind;
        wfcGoTo(7, &wfcMatchmakingPage);
    }
}

/* @implements ov2:020F89A4 ds matchmakingLeave */
void matchmakingLeave(WfcMatchmaking *self) {
    netScreenSetBottomText(gWfcScreen, -1, 1, 0);
    playersPanelDropRows(&gWfcScreen->scene);
    ((WfcScene *) &gWfcScreen->scene)->close();
    netScreenSetTitle(gWfcScreen, -1, 1);
    if (!netSessionIsHosting() && !netSessionIsJoined())
        gHasStrangers = 0;
    netMessagesUnlisten(gNet, 0x16, (void *) matchmakingGotCode);
}

/* @implements ov2:020F8A10 ds matchmakingEnter */
BOOL matchmakingEnter(WfcMatchmaking *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 6, 1);
    netScreenSetTitle(gWfcScreen, 0x7C7, 1);
    mpScreenShowBack(gWfcScreen);
    playersPanelShowVehicles(&gWfcScreen->scene);
    playersPanelSetY(&gWfcScreen->scene, 0x10);
    self->fresh = 1;
    gNetGameKind = 0;
    gHasStrangers = 1;
    netMessagesListen(gNet, 0x16, (void *) matchmakingGotCode, self);
    return FALSE;
}

/* @implements ov2:020F8A98 ds matchmakingUpdate
   0 looks for players, 1 waits up to four seconds for all of them, 2 sends them the player's friend code, 3 gives theirs
   half a second and writes the card, 4 leaves for the race when that is done */
void matchmakingUpdate(WfcMatchmaking *self) {
    if (self->fresh) {
        self->fresh = 0;
        mpScreenSay(gWfcScreen, 0x103F, -1, 1);
        inetMatch(self->players, self->friends, self->kind);
        netBarrierSet(gNet, 7);
        self->time = 0;
        self->step = 0;
        for (s32 i = 0; i < 8; i++)
            gameSlots[i] = -1;
        return;
    }
    if (self->step == 0 && !inetIsMatchingAny()) {
        playersPanelKeepRows(&gWfcScreen->scene);
        if (netSessionIsHosting() || netSessionIsJoined()) {
            ((WfcScene *) &gWfcScreen->scene)->open();
            wfcSayNothing();
            self->step = 1;
            self->time = 0;
        }
    }
    ((WfcScene *) &gWfcScreen->scene)->update(1);
    if (self->step == 1) {
        if (++self->time > 240 || inetIsMatchComplete()) {
            self->step = 2;
            netBarrierArrive(gNet);
        }
    }
    if (self->step == 2 && netBarrierPass(gNet, 1)) {
        playersPanelDropRows(&gWfcScreen->scene);
        DWCFriendData code;
        if (inetGetOwnToken(&code)) {
            FriendCodePacket packet;
            s32 from = playersGetLocalSlot();
            packet.kind = 0x16;
            packet.kind |= 0x40;
            packet.kind |= 0x80;
            *(FriendDataWords *) &packet.code = *(FriendDataWords *) &code;
            packet.from = from;
            netMessagesPost(gNet, &packet, sizeof(packet), 0xFFFF);
        }
        self->step = 3;
        self->time = 0;
    }
    if (self->step == 3 && ++self->time > 30) {
        gChooseRacerAgain = 1;
        gNetGameKind = self->kind;
        gGameRules[2] = 0;
        gGameRules[1] = 0;
        gGameRules[3] = 0;
        gGameRules[0] = 1;
        gNetSeed = 0xABCD1234;
        for (s32 i = 0; i < 8; i++)
            gameChoices[i].team = i & 3;
        gNetLeft = 0;
        netRaceReadNames();
        mpScreenHideBack(gWfcScreen);
        saveCommon();
        mpScreenSay(gWfcScreen, 0xCC7, -1, 1);
        self->step = 4;
    }
    if (self->step == 4 && !saveIsBusy()) {
        wfcSayNothing();
        if (netSessionIsJoined() || netSessionIsHosting()) {
            mpScreenHideBack(gWfcScreen);
            wfcScreenGoToMode(gWfcScreen, 3, 10);
        } else {
            playersPanelDropRows(&gWfcScreen->scene);
            self->fresh = 1;
        }
        self->step = 5;
    }
    if (mpScreenWantsBack(gWfcScreen)) {
        if (inetIsMatchingAny())
            inetCancelMatch();
        else
            netSessionReset();
        ((WfcScene *) &gWfcScreen->scene)->close();
        wfcSayNothing();
        wfcGoTo(7, &wfcOnlinePage);
        soundMenuBack();
        wfcRemoveWaiting();
    }
    if (!inetIsMatchingAny() && netSessionIsIdle()) {
        playersPanelDropRows(&gWfcScreen->scene);
        self->fresh = 1;
    }
}

/* @implements ov2:020F8D54 ds matchmakingGotCode
   another player's friend code: one the player knows is shown under the name kept for him, a new one is added to the friends */
void matchmakingGotCode(WfcMatchmaking *self, FriendCodePacket *packet) {
    u16 name[12];
    s32 index;
    netSessionGetName(packet->from, name);
    for (s32 i = 0; i < FRIENDS_MAX; i++) {
        s32 known = DWC_GetGsProfileId(&gameFriends.user, &gFriends[i]);
        s32 other = DWC_GetGsProfileId(&gameFriends.user, &packet->code);
        if (DWC_IsEqualFriendData(&gFriends[i], &packet->code) || (known > 0 && known == other)) {
            gameSlots[packet->from] = i;
            netSessionGetName(packet->from, gFriendNames[i].name);
            return;
        }
    }
    if (!gOverInternet) {
        index = -1;
        if (!inetAddFriend(&packet->code, name, &index))
            gameSlots[packet->from] = index;
    }
}

/* @implements ov2:020F8DF4 ds friendOptionsEnter
   six players at first */
BOOL friendOptionsEnter(WfcOptions *self, WfcPage *from) {
    if (self->players == -1)
        self->playersWanted = self->players = 2;
    return optionsEnter(self, from);
}

/* @implements ov2:020F8FF0 ds friendOptionsUpdate */
void friendOptionsUpdate(WfcOptions *self) {
    optionsControlRows(self);
    optionsControlPlayers(self);
    BOOL left = arrowPairTakeLeft(self->rows[1]);
    BOOL right = arrowPairTakeRight(self->rows[1]);
    if (left || right) {
        soundMenuMove();
        do {
            self->kind = fxWrap(self->kind + (left ? -1 : 1), 0, 4);
        } while (!optionsKindIsOpen(self->kind));
        optionsFitPlayers(self);
        optionsShow(self);
        optionsChangeRow(self, 1);
    }
    optionsControlBack(self);
    if (OPTIONS_ARE_TAKEN()) {
        optionsForgetFrom(self);
        gHostsGame = 1;
        gNetGameKind = self->kind;
        wfcFriendsPlayers = wfcPlayerCounts[self->players];
        soundMenuChoose();
        wfcSayNothing();
        wfcScreenGoToScreen(gWfcScreen, 3, 2);
    }
}
#pragma optimize_for_size off
}
