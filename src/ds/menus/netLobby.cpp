/* netLobby.cpp: two pages of the menu for a game with others. The first joins a game over the air: it waits for others,
   sends them the program where they have no card (state 10), and leaves for the race with them. The second gathers
   players who all have the game, over the air or over the internet, and trades their pictures and friend codes before
   the race. Both are a run of numbered states, `state`, with `lastState` to see that one is new. */
#include "ds.h"
#include "nitro.h"
#include "netsession.h"

extern "C" {

/* the fade and the keys of a menu page */
typedef struct {
    u8 pad000[0x2DC];
    u16 pressed;                                /* 2DC: bit 0 the A button, bit 1 the B button */
    u8 pad2DE[0x3C0 - 0x2DE];
    struct { u8 pad[8]; s16 music; } *level;     /* 3C0 */
} LobbyScene;

typedef struct {
    u8 pad00[0x54];
    s32 width;                                  /* 54 */
} LobbySprite;

/* the rows of players on the page */
struct LobbyList {
    virtual void v00();
    virtual void v04();
    virtual void draw(s32 a);                   /* +08 */
    virtual void close();                       /* +0C */
    virtual void open();                        /* +10 */
    u8 pad04[0x28];
    u8 closesUp;                                /* 2C: no empty line for a player who is missing */
    u8 pad2D[0x48C4 - 0x2D];
};

/* what every page of this menu has */
struct LobbyPage {
    virtual void v00();
    virtual void v04();
    virtual void open(s32 a);                   /* +08 */
    virtual void update();                      /* +0C */
    virtual void close();                       /* +10 */
    virtual void show();                        /* +14 */
    s32 next;                                   /* 04: the page to go to, */
    s32 result;                                 /* 08: or how the menu ends */
    LobbyScene *scene;                          /* 0C */
    void *back0;                                /* 10: the pictures behind */
    void *back1;                                /* 14 */
    s32 title;                                  /* 18 */
    void *button;                               /* 1C */
    u8 pad20[0x24];
    LobbyList list;                             /* 44 */
};

struct JoinLobby : LobbyPage {
    s32 count;                                  /* 4908: players before the last look */
    u32 time;                                   /* 490C: when that was */
    void *room;                                 /* 4910 */
    u8 back;                                    /* 4914: left with the B button */
    u8 pad4915[3];
    s32 state;                                  /* 4918 */
    s32 lastState;                              /* 491C */
};

struct FriendLobby : LobbyPage {
    u8 back;                                    /* 4908 */
    u8 pad4909[3];
    s32 state;                                  /* 490C */
    s32 lastState;                              /* 4910 */
    LobbyList *rows;                            /* 4914 */
    LobbySprite *waitSprite;                    /* 4918 */
    s32 searching;                              /* 491C */
    u32 time;                                   /* 4920 */
    s32 frames;                                 /* 4924 */
    u8 picture[8][0x200];                       /* 4928: what each has drawn for himself */
    u32 parts[8];                               /* 5928: which sixteenths of it have come */
    u32 partSent;                               /* 5948 */
    void *shown;                                /* 594C */
};

/* the messages of this page; the first byte is the kind and the flags 40, 80 */
typedef struct { u8 kind; u8 rules[4]; u8 pad05[3]; s32 sum; s32 game; } LobbyHello;            /* 20 */
typedef struct { u8 kind; u8 where; u8 data[16]; } LobbyPart;           /* 23: where is player, 3 bits, and part, 5 */
typedef DWCFriendData FriendCode;
typedef struct { u32 word[3]; } FriendCodeWords;
typedef struct { u8 kind; u8 pad01[3]; FriendCode code; u8 from; u8 pad11[3]; } LobbyCode;      /* 16 */

extern struct { u8 pad00[0xC]; u8 rules[4]; } gOwnChoice;
extern struct { u8 pad00[0x34]; u16 pictureFile; } gPictures;
extern u8 gGameRules[4];
extern s32 gNetGameKind;
extern u32 gNetSeed;
extern s32 gNetError;
extern s32 gameSlots[8];
extern s32 gNetLeft;
extern u8 gameOptions;
extern u8 gameProgress[];
extern DWCUserData gameFriends;
extern FriendCode gFriends[32];
extern u16 gFriendNames[32][0x20];
extern s32 wfcFriendsPlayers;
extern u8 gHostsDownload;
extern u8 gHostsGame;
extern u8 gConnectionLost;
extern u8 gInNetGame;
extern u8 gChooseRacerAgain;
extern u8 gOverInternet;
extern u32 gFrame;
extern u32 gTime;
extern void *gSprites;
extern struct NetMail { u8 pad[0x452C]; u8 waiting; } *gNet;

BOOL playersAreMany(void);
s32 playersGetLocalSlot(void);
void *saveDataGetFile(void *data);
void bgSetClear(void *back);
void netSessionSet(void (*fn)(void));
s32 netSessionGetKind(void);
void netSessionClose(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);
BOOL netSessionIsHosting(void);
u32 netSessionGetConnected(void);
void netSessionRemovePlayer(s32 id);
s32 netSessionCountOthers(void);
void netSessionGetOwnName(NetUser *user);
void netSessionGetName(s32 id, u16 *name);
BOOL netSessionIsConnected(s32 id);
void netSessionOpen(NetUser *user);
void netSessionCloseEntry(void);
void netTransferOpen(void);
BOOL netTransferIsBusy(void);
s32 netTransferCountFinished(void);
s32 inetGetError(s32 a, s32 b);
s32 inetIsLettingIn(void);
BOOL inetGetOwnToken(FriendCode *out);
BOOL inetAddFriend(FriendCode *code, u16 *name, s32 *slot);
void downloadStart(s32 max);
void downloadSend(void);
void downloadBoot(void);
s32 downloadCountSent(void);
u8 *downloadGetChild(s32 i);
void wirelessStart(void);
void wirelessHost(NetUser *user, void *room);
void *wirelessGetBestChannel(void);
void netMessagesPost(struct NetMail *mail, void *message, u32 size, u32 to);
void netBarrierSet(struct NetMail *mail, s32 a);
void netBarrierArrive(struct NetMail *mail);
BOOL netBarrierPass(struct NetMail *mail, s32 a);
BOOL netMessagesListen(struct NetMail *mail, s32 kind, void *fn, void *self);
BOOL netMessagesUnlisten(struct NetMail *mail, s32 kind, void *fn);
void assetsShare(s32 a);
void spriteSetFlags(LobbySprite *self, s32 flags);
void spriteClearFlags(LobbySprite *self, s32 flags);
LobbySprite *spriteListAddTextAt(void *sprites, void *text, s32 a, s32 x, s32 y, s32 b);
s32 objSharedScreens(void);
void textSymbolRemove(LobbySprite **sprite);
void *spriteFileMake(s32 width, s32 height, s32 a, void **data);
void boxDraw(s32 left, s32 top, s32 right, s32 bottom, void *back, s32 palette);
void boxClear(void *back);
void *textGet(s32 text, s32 a);
void bitsWrite(void *p, s32 bit, u8 value, s32 count);
s32 bitsRead(void *p, s32 bit, s32 count, BOOL isSigned);
void musicStart(s16 sound, u8 a, s32 frames);
void musicStop(s32 frames);
BOOL musicIsOver(void);
void heapFree(void *p);
void gameClearPoints(void);
void gameClearWins(void);
s32 progressGetUnlocked(void *record);
BOOL saveIsBusy(void);
void saveCommon(void);
u8 *saveReadFile(s32 kind, s32 id);
void saveBeginFile(s32 kind, void *data, s32 size, u16 id, s32 a);
void gameSceneStartWipe(LobbyScene *scene, s32 a, s32 b, s32 c, s32 d);
void gameSceneMoveWipe(LobbyScene *scene);
BOOL gameSceneIsWiping(LobbyScene *scene);
void soundMenuChoose(void);
void soundMenuBack(void);
BOOL menuButtonTakePress(void *button);
void netRaceReadNames(void);
void netOptionsCopy(u8 *to, u8 *from);
void mailMessageInit(void *message, s32 kind, BOOL b);
void roomMessageInit(LobbyHello *message, s32 game, u8 *rules);
BOOL playersPanelIsComplete(LobbyList *list);
void playersPanelShowVehicles(LobbyList *list);
void playersPanelSetReady(LobbyList *list, s32 row, s32 a);
void netScreenStart(LobbyPage *self, s32 a);
void netScreenUpdate(LobbyPage *self);
void netScreenStop(LobbyPage *self);
void netScreenSetTitle(LobbyPage *self, s32 text, s32 a);
void netScreenSetBottomText(LobbyPage *self, s32 text, s32 a, s32 b);
void mpScreenSay(LobbyPage *self, s32 text, s32 a, s32 b);
void mpScreenShowBack(LobbyPage *self);
void mpScreenHideBack(LobbyPage *self);
BOOL mpScreenWantsBack(LobbyPage *self);
void mpScreenSetVideo(LobbyPage *self, s32 a, s32 b);
void mpScreenLoadBacks(LobbyPage *self, s32 a);
void mpScreenShowRows(LobbyPage *self, s32 a, s32 b, s32 c, s32 d);

#define GX_GetVisiblePlane() ((reg_GX_DISPCNT & 0x1F00) >> 8)

/* one after the other, none read before the last is written */
static inline void lobbyRulesCopy(volatile u8 *to, const volatile u8 *from) {
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
}

static inline void lobbyHelloInit(LobbyHello *self, s32 game, u8 *rules) {
    self->kind = 0x20;
    self->kind |= 0x40;
    self->game = game;
    self->rules[0] = rules[0];
    self->rules[1] = rules[1];
    self->rules[2] = rules[2];
    self->rules[3] = rules[3];
    self->sum = 0;
}

static inline void lobbyCodeInit(LobbyCode *self, const FriendCode *code, s32 from) {
    mailMessageInit(self, 0x16, TRUE);
    *(FriendCodeWords *) &self->code = *(const FriendCodeWords *) code;         /* an array inside is copied in one go */
    self->from = from;
}

static inline void lobbyPartInit(LobbyPart *self, u8 player, u8 part, u8 *data) {
    mailMessageInit(self, 0x23, TRUE);
    bitsWrite(&self->where, 0, player, 3);
    bitsWrite(&self->where, 3, part, 5);
    MI_CpuCopy8(data, self->data, 16);
}

/* NetUser.mode */
typedef enum { ROOM_INTERNET, ROOM_RADIO, ROOM_DOWNLOAD } RoomMode;

static inline RoomMode lobbyGetMode(void) {
    return gOverInternet ? ROOM_INTERNET : ROOM_RADIO;
}

static inline s32 lobbyPartGetPlayer(LobbyPart *self) { return bitsRead(&self->where, 0, 3, FALSE); }
static inline s32 lobbyPartGetNumber(LobbyPart *self) { return bitsRead(&self->where, 3, 5, FALSE); }

/* @implements main:02001000 ds joinLobbySetState */
void joinLobbySetState(JoinLobby *self, s32 state) {
    self->state = state;
}

/* @implements main:0200100C ds joinLobbyOpen */
void joinLobbyOpen(JoinLobby *self, s32 a) {
    lobbyRulesCopy(gGameRules, gOwnChoice.rules);
    netScreenStart(self, a);
    mpScreenLoadBacks(self, 4);
    mpScreenShowRows(self, -1, gNetGameKind == 1 ? 4 : 2, gNetGameKind == 1 ? 2 : 0, 0);
    self->state = 0;
    self->lastState = 0;
    gHostsDownload = 1;
    playersPanelShowVehicles(&self->list);
}

/* @implements main:02001084 ds joinLobbyClose */
void joinLobbyClose(JoinLobby *self) {
    netScreenStop(self);
    netScreenSetTitle(self, -1, 0);
    gHostsDownload = 0;
    bgSetClear(self->back0);
    bgSetClear(self->back1);
}

/* @implements main:020010B0 ds joinLobbyShow */
void joinLobbyShow(JoinLobby *self) {
    mpScreenSetVideo(self, 0, 1);
}

/* @implements main:020010BC ds joinLobbyUpdate
   0 1 fade in, 3 look for others, 4 show who is there until the button, 5 6 7 close the round, 8 9 open a room with
   the same players, 10 send them the program, 11 begin again, 2 leave, 12 the B button */
void joinLobbyUpdate(JoinLobby *self) {
    BOOL fresh = FALSE;
    if (self->state != self->lastState) {
        fresh = TRUE;
        self->lastState = self->state;
    }
    netScreenUpdate(self);
    if (mpScreenWantsBack(self) && self->state != 12) {
        soundMenuBack();
        joinLobbySetState(self, 12);
        return;
    }
    if (gConnectionLost) {
        joinLobbySetState(self, 12);
        return;
    }
    switch (self->state) {
    case 0:
        joinLobbySetState(self, 1);
        break;
    case 1:
        if (fresh)
            gameSceneStartWipe(self->scene, 1, 1, objSharedScreens(), 0);
        gameSceneMoveWipe(self->scene);
        if (!gameSceneIsWiping(self->scene)) {
            G2_SetBlendAlpha(8, 7, 6, 10);
            joinLobbySetState(self, 3);
        }
        break;
    case 2:
        if (fresh) {
            mpScreenHideBack(self);
            mpScreenSay(self, -1, -1, 0);
            gameSceneStartWipe(self->scene, 1, 0, objSharedScreens(), 0);
            musicStop(30);
        }
        gameSceneMoveWipe(self->scene);
        if (!gameSceneIsWiping(self->scene) && musicIsOver()) {
            if (self->back)
                self->result = 9;
            else
                self->result = 10;
        }
        break;
    case 3:
        if (fresh) {
            if (gNetError == 4) {
                mpScreenSay(self, 0x917, 0x78, 0);
                gNetError = 0;
            }
            netScreenSetTitle(self, 0x7C7, 1);
            downloadStart(gNetGameKind == 1 ? 4 : 8);
        } else if (netSessionIsHosting()) {
            mpScreenShowBack(self);
            self->room = wirelessGetBestChannel();
            joinLobbySetState(self, 4);
        }
        break;
    case 4:
        playersPanelSetReady(&self->list, 0, 1);
        for (s32 i = 0; i < 7; i++)
            playersPanelSetReady(&self->list, i + 1, downloadGetChild(i)[0x22]);
        if (netSessionCountOthers() > 0) {
            if (!self->button)
                netScreenSetBottomText(self, 0x7C5, 1, 0);
            if (menuButtonTakePress(self->button) || (self->scene->pressed & 1)) {
                soundMenuChoose();
                joinLobbySetState(self, 5);
            }
        } else if (self->button) {
            netScreenSetBottomText(self, -1, 1, 0);
        }
        self->list.draw(1);
        break;
    case 5:
        if (fresh) {
            downloadSend();
            netScreenSetTitle(self, 0x7C8, 1);
            netScreenSetBottomText(self, -1, 1, 0);
            mpScreenSay(self, 0x767, -1, 1);
            mpScreenHideBack(self);
        }
        for (s32 i = 0; i < 7; i++)
            playersPanelSetReady(&self->list, i + 1, downloadGetChild(i)[0x22]);
        if (downloadCountSent() == netSessionCountOthers()) {
            if (downloadCountSent() == 0)
                joinLobbySetState(self, 11);
            else
                joinLobbySetState(self, 6);
        }
        self->list.draw(1);
        break;
    case 11:
        if (fresh) {
            mpScreenShowBack(self);
            mpScreenSay(self, 0x917, 0x78, 0);
            netSessionReset();
        }
        if (netSessionIsIdle())
            netSessionClose();
        if (!playersAreMany())
            joinLobbySetState(self, 3);
        else
            self->list.draw(1);
        break;
    case 6:
        if (fresh) {
            self->count = downloadCountSent();
            downloadBoot();
        } else if (netSessionCountOthers() == 0) {
            joinLobbySetState(self, 7);
        }
        break;
    case 7:
        if (fresh)
            netSessionClose();
        if (!playersAreMany())
            joinLobbySetState(self, 8);
        break;
    case 8:
        if (fresh) {
            netSessionSet(NULL);
            wirelessStart();
        }
        if (netSessionIsIdle()) {
            NetUser user;
            netSessionGetOwnName(&user);
            user.kind = gNetGameKind;
            user.mode = ROOM_DOWNLOAD;
            user.max = gNetGameKind == 1 ? 4 : 8;
            user.colour[0] = gGameRules[0];
            user.colour[1] = gGameRules[1];
            user.colour[2] = gGameRules[2];
            user.colour[3] = gGameRules[3];
            gNetSeed = 0xABCD1234;
            wirelessHost(&user, self->room);
        } else if (netSessionIsHosting()) {
            joinLobbySetState(self, 9);
        }
        break;
    case 9:
        if (fresh) {
            self->time = gTime;
        } else if (self->count == netSessionCountOthers() || gTime - self->time > 600) {
            if (netSessionCountOthers() > 0)
                joinLobbySetState(self, 10);
            else
                joinLobbySetState(self, 11);
        }
        break;
    case 10:
        if (fresh) {
            netSessionCloseEntry();
            netTransferOpen();
            assetsShare(1);
        } else if (!netTransferIsBusy() && netTransferCountFinished() == 1) {
            assetsShare(3);
        } else if (!netTransferIsBusy() && netTransferCountFinished() == 2) {
            LobbyHello hello;
            netSessionClose();
            lobbyHelloInit(&hello, gNetGameKind, gOwnChoice.rules);
            hello.sum = progressGetUnlocked(gameProgress);
            netMessagesPost(gNet, &hello, sizeof(hello), 0xFFFF);
            gInNetGame = 1;
            joinLobbySetState(self, 2);
        }
        if (netSessionCountOthers() == 0) {
            joinLobbySetState(self, 7);
            if (netSessionGetKind() == NET_LOCAL)
                netSessionClose();
        }
        break;
    case 12:
        if (fresh) {
            self->back = 1;
            if (playersAreMany())
                netSessionClose();
        }
        if (!playersAreMany()) {
            netSessionSet(NULL);
            joinLobbySetState(self, 2);
        }
        break;
    }
}

void friendLobbyGotCode(FriendLobby *self, LobbyCode *message);
void friendLobbyGotPart(FriendLobby *self, LobbyPart *message);

/* @implements main:02001600 ds friendLobbyOpen */
void friendLobbyOpen(FriendLobby *self, s32 a) {
    netOptionsCopy(gGameRules, gOwnChoice.rules);
    netScreenStart(self, a);
    musicStart(self->scene->level->music, gameOptions, 30);
    mpScreenLoadBacks(self, 4);
    mpScreenShowRows(self, -1, gNetGameKind == 1 ? 4 : 2, gNetGameKind == 1 ? 2 : 0, 0);
    self->rows = &self->list;
    self->state = self->lastState = 0;
    playersPanelShowVehicles(self->rows);
    netMessagesListen(gNet, 0x16, (void *) friendLobbyGotCode, self);
    netMessagesListen(gNet, 0x23, (void *) friendLobbyGotPart, self);
    netBarrierSet(gNet, 1);
    self->waitSprite = spriteListAddTextAt(gSprites, textGet(0x10D5, 0), 2, 16, 12, 0);
    spriteSetFlags(self->waitSprite, 0x40);
    {
        u32 planes = GX_GetVisiblePlane();
        GX_SetVisiblePlane(planes & ~8);
    }
    self->list.closesUp = 1;
}

/* @implements main:02001720 ds friendLobbyClose */
void friendLobbyClose(FriendLobby *self) {
    netScreenStop(self);
    textSymbolRemove(&self->waitSprite);
    self->rows->close();
    netScreenSetTitle(self, -1, 0);
    bgSetClear(self->back0);
    bgSetClear(self->back1);
    if (self->shown) {
        heapFree(self->shown);
        self->shown = NULL;
    }
    netMessagesUnlisten(gNet, 0x16, (void *) friendLobbyGotCode);
    netMessagesUnlisten(gNet, 0x23, (void *) friendLobbyGotPart);
}

/* @implements main:02001798 ds friendLobbyShow */
void friendLobbyShow(FriendLobby *self) {
    mpScreenSetVideo(self, 0, 1);
}

#pragma optimize_for_size on

/* @implements main:020017A4 ds friendLobbyUpdate
   0 1 fade in, 3 open a room, 4 wait for players until the button, 5 close the door, 6 trade pictures and friend codes,
   7 2 leave for the race, 8 the B button or an error of the line */
void friendLobbyUpdate(FriendLobby *self) {
    BOOL fresh = FALSE;
    if (self->state != self->lastState) {
        fresh = TRUE;
        self->lastState = self->state;
    }
    netScreenUpdate(self);
    if (gOverInternet && inetGetError(0, 0)) {
        self->back = 1;
        self->state = 2;
    }
    if (mpScreenWantsBack(self)) {
        soundMenuBack();
        self->state = 8;
        return;
    }
    switch (self->state) {
    case 0:
        self->state = 1;
        break;
    case 1:
        if (fresh) {
            netScreenSetTitle(self, 0x7C7, 1);
            gameSceneStartWipe(self->scene, 1, 1, objSharedScreens(), 0);
        }
        gameSceneMoveWipe(self->scene);
        if (!gameSceneIsWiping(self->scene)) {
            G2_SetBlendAlpha(8, 7, 6, 10);
            self->state = 3;
        }
        break;
    case 2:
        if (fresh) {
            mpScreenHideBack(self);
            mpScreenSay(self, -1, -1, 0);
            spriteSetFlags(self->waitSprite, 0x40);
            gameSceneStartWipe(self->scene, 1, 0, objSharedScreens(), 0);
            musicStop(30);
        }
        gameSceneMoveWipe(self->scene);
        if (!gameSceneIsWiping(self->scene) && musicIsOver()) {
            if (self->back) {
                gHostsGame = 0;
                if (gOverInternet)
                    self->next = 7;
                else
                    self->result = 9;
            } else if (gOverInternet) {
                gChooseRacerAgain = 1;
                self->result = 10;
            } else {
                self->next = 4;
            }
        }
        break;
    case 3:
        if (fresh) {
            if (!playersAreMany())
                wirelessStart();
        } else if (netSessionIsIdle()) {
            NetUser user;
            netSessionGetOwnName(&user);
            user.kind = gNetGameKind;
            user.mode = lobbyGetMode();
            netOptionsCopy(user.colour, gGameRules);
            gNetSeed = 0xABCD1234;
            if (gOverInternet)
                user.max = wfcFriendsPlayers;
            else
                user.max = gNetGameKind == 1 ? 4 : 8;
            netSessionOpen(&user);
        }
        if (netSessionIsHosting())
            self->state = 4;
        break;
    case 4:
        if (fresh) {
            mpScreenShowBack(self);
            if (gNetError == 3)
                mpScreenSay(self, 0x916, 0x78, 0);
            else if (gNetError == 4)
                mpScreenSay(self, 0x917, 0x78, 0);
            for (s32 i = 0; i < 8; i++)
                gameSlots[i] = -1;
            gameClearPoints();
            gameClearWins();
            gNetError = 0;
            gNetLeft = 0;
            self->rows->open();
            G2_SetBlendAlpha(8, 7, 6, 10);
        }
        if (netSessionCountOthers() > 0) {
            if (playersPanelIsComplete(&self->list)) {
                if (!self->button)
                    netScreenSetBottomText(self, 0x7C5, 1, 0);
                if (menuButtonTakePress(self->button) || (self->scene->pressed & 1)) {
                    soundMenuChoose();
                    self->state = 5;
                }
            }
        } else if (self->button) {
            netScreenSetBottomText(self, -1, 1, 0);
        }
        self->rows->draw(1);
        if (gOverInternet) {
            s32 searching = inetIsLettingIn();
            if (searching != self->searching) {
                self->searching = searching;
                if (searching) {
                    boxClear(self->back0);
                    boxDraw(0, 0, self->waitSprite->width + 0x20, 0x28, self->back0, 0);
                    {
                        u32 planes = GX_GetVisiblePlane();
                        GX_SetVisiblePlane(planes | 8);
                    }
                    spriteClearFlags(self->waitSprite, 0x40);
                } else {
                    boxClear(self->back0);
                    {
                        u32 planes = GX_GetVisiblePlane();
                        GX_SetVisiblePlane(planes & ~8);
                    }
                    spriteSetFlags(self->waitSprite, 0x40);
                }
            }
        }
        if (gTime - self->time > 60) {
            self->time = gTime;
            if (netSessionGetConnected()) {
                LobbyHello hello;
                roomMessageInit(&hello, gNetGameKind, gGameRules);
                netMessagesPost(gNet, &hello, sizeof(hello), 0xFFFF);
            }
        }
        break;
    case 5:
        if (fresh) {
            spriteSetFlags(self->waitSprite, 0x40);
            boxClear(self->back0);
            netSessionCloseEntry();
            netScreenSetTitle(self, 0x7C8, 1);
            netScreenSetBottomText(self, -1, 1, 0);
            netBarrierArrive(gNet);
            mpScreenHideBack(self);
        }
        for (s32 i = 0; i < 8; i++) {
            u32 bit = 1 << i;
            if ((DWC_GetAIDBitmap() & bit) && (~netSessionGetConnected() & bit))
                netSessionRemovePlayer(i);
        }
        if (gTime - self->time > 60) {
            LobbyHello hello;
            self->time = gTime;
            roomMessageInit(&hello, gNetGameKind, gGameRules);
            netMessagesPost(gNet, &hello, sizeof(hello), 0xFFFF);
        }
        self->rows->draw(1);
        if (netBarrierPass(gNet, 1))
            self->state = 6;
        break;
    case 6:
        if (fresh) {
            FriendCode code;
            self->frames = 0;
            mpScreenSay(self, 0xCC7, -1, 1);
            u8 *file = saveReadFile(1, gPictures.pictureFile);
            if (file) {
                u16 size;
                u8 *head = file + 0xC;
                size = *(u16 *) (head + 4);
                MI_CpuCopy8(head + size, self->picture[playersGetLocalSlot()], 0x200);
                self->partSent = 0;
                heapFree(saveDataGetFile(file));
            } else {
                self->partSent = -1;
            }
            if (inetGetOwnToken(&code)) {
                LobbyCode message;
                lobbyCodeInit(&message, &code, playersGetLocalSlot());
                netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
            }
            netRaceReadNames();
            netBarrierSet(gNet, 10);
        }
        self->frames++;
        for (s32 i = 0; i < 8; i++) {
            u32 bit = 1 << i;
            if ((DWC_GetAIDBitmap() & bit) && (~netSessionGetConnected() & bit))
                netSessionRemovePlayer(i);
        }
        if (!saveIsBusy()) {
            for (s32 i = 0; i < 8; i++) {
                if (self->parts[i] == -1 && gameSlots[i] != -1) {
                    void *data;
                    void *picture;
                    if (self->shown) {
                        heapFree(self->shown);
                        self->shown = NULL;
                    }
                    data = NULL;
                    picture = spriteFileMake(32, 32, 0, &data);
                    MI_CpuCopy8(self->picture[i], data, 0x200);
                    saveBeginFile(1, picture, 0x220, gameSlots[i] + 0xFFE0, 0);
                    self->parts[i] = 0;
                    break;
                }
            }
        }
        if (self->partSent < 32) {
            s32 slot = playersGetLocalSlot();
            if (!gOverInternet || (gFrame & 15) == slot * 2) {
                LobbyPart message;
                lobbyPartInit(&message, playersGetLocalSlot(), self->partSent,
                              self->picture[playersGetLocalSlot()] + self->partSent * 16);
                netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
                self->partSent++;
            }
        }
        {
            BOOL done = TRUE;
            for (s32 i = 0; i < 8; i++) {
                if (!netSessionIsConnected(i))
                    self->parts[i] = 0;
                if (self->parts[i] && gameSlots[i] != -1)
                    done = FALSE;
            }
            if (self->frames < 45)
                done = FALSE;
            if (!saveIsBusy() && self->partSent >= 32 && done && !gNet->waiting) {
                netBarrierArrive(gNet);
                saveCommon();
            }
        }
        if (!saveIsBusy() && netBarrierPass(gNet, 1))
            self->state = 7;
        break;
    case 7:
        if (fresh)
            mpScreenSay(self, -1, -1, 0);
        self->state = 2;
        break;
    case 8:
        if (fresh) {
            mpScreenHideBack(self);
            self->back = 1;
            netSessionReset();
        }
        if (gOverInternet && !netSessionIsHosting())
            self->state = 2;
        else if (!gOverInternet && netSessionIsIdle())
            netSessionClose();
        if (!playersAreMany())
            self->state = 2;
        break;
    }
}

/* @implements main:02001F64 ds friendLobbyGotCode
   another player's friend code: finds him in the list of friends, or puts him there when we play over the air */
void friendLobbyGotCode(FriendLobby *self, LobbyCode *message) {
    u16 name[12];
    netSessionGetName(message->from, name);
    for (s32 i = 0; i < 32; i++) {
        s32 known = DWC_GetGsProfileId(&gameFriends, &gFriends[i]);
        s32 other = DWC_GetGsProfileId(&gameFriends, &message->code);
        if (DWC_IsEqualFriendData(&gFriends[i], &message->code) || (known > 0 && known == other)) {
            gameSlots[message->from] = i;
            netSessionGetName(message->from, gFriendNames[i]);
            return;
        }
    }
    if (!gOverInternet) {
        s32 slot = -1;
        if (!inetAddFriend(&message->code, name, &slot))
            gameSlots[message->from] = slot;
    }
}

/* @implements main:02002004 ds friendLobbyGotPart
   16 bytes of the picture another player has drawn */
void friendLobbyGotPart(FriendLobby *self, LobbyPart *message) {
    MI_CpuCopy8(message->data, &self->picture[lobbyPartGetPlayer(message)][lobbyPartGetNumber(message) * 16], 16);
    self->parts[lobbyPartGetPlayer(message)] |= 1 << lobbyPartGetNumber(message);
}

#pragma optimize_for_size off

}
