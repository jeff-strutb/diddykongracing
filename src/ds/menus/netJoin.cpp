/* netJoin.cpp: the screen JOIN GAME. It lists up to four rooms that are heard, over the air or over the internet, lets
   the player pick one, joins it and shows the players in it until the host closes the room. Then all of them trade their
   friend codes and the pictures they have drawn. A run of numbered states, `state`; `lastState` tells that one is new. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

#pragma optimize_for_size on

extern "C" {
#include "netscreens.h"

/* One room in the list. */
struct JoinRow {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    RoomInfo info;                              /* 04 */
    s32 number;                                 /* C4: 1 to 4 from the top */
    Sprite *numberText;                         /* C8 */
    Sprite *name;                               /* CC */
    Sprite *players;                            /* D0: such as 2/8 */
    Sprite *busySign;                           /* D4 */
    Sprite *kindSign;                           /* D8 */
    TouchArea area;                             /* DC */
    s32 playersShown;                           /* 100 */
};                                              /* 104 */

enum {
    JOIN_START, JOIN_FADE_IN, JOIN_LEAVE, JOIN_WAIT, JOIN_LIST, JOIN_CONNECT, JOIN_TO_PLAYERS, JOIN_PLAYERS, JOIN_TRADE,
    JOIN_DONE, JOIN_TO_LIST, JOIN_BACK, JOIN_FAILED
};

struct JoinScreen : NetScreen {
    u8 goesBack;                                /* 4908 */
    u8 pad4909[3];
    s32 chosen;                                 /* 490C: a row */
    u8 pad4910[4];
    u8 asked;                                   /* 4914: we have asked the room to let us in */
    u8 full;                                    /* 4915: when we asked, it was */
    u8 knowsRoom;                               /* 4916: the host has told us the kind of game */
    u8 pad4917;
    s32 state;                                  /* 4918 */
    s32 lastState;                              /* 491C */
    JoinRow *rows[4];                           /* 4920 */
    PlayersPanel *players;                      /* 4930: once we are in */
    Widget *cursor;                             /* 4934 */
    s32 count;                                  /* 4938: rows in use */
    u32 askedAt;                                /* 493C */
    s32 frames;                                 /* 4940: of the trade */
    s32 error;                                  /* 4944: 1 goes away by itself */
    u8 pictures[8][0x200];                      /* 4948: what each has drawn */
    s32 parts[8];                               /* 5948: the 32 parts of it that have come, a bit for each */
    u32 partsSent;                              /* 5968 */
    void *picture;                              /* 596C: the last one saved */
    MenuList list;                              /* 5970: only OK, under what went wrong */
};                                              /* 59B8 */

extern u8 vtHostRowPart[];                    /* the base of a row */
extern u8 vtJoinRow[];                    /* a row */
extern const s16 gRoomSignPalettes[5];             /* the palette of the sign for each kind of game */
extern const s16 gRoomSignPictures[5];             /* and its picture */
extern u8 gJoinChange[2];                    /* half of the change between list and players is done */
extern struct { u8 pad00[0x34]; u16 pictureFile; } gPictures;
extern s32 gNetSeed;
extern s32 gameSlots[8];                       /* which friend each player is, -1 none */
extern s32 gNetLeft;
extern DWCUserData gameFriends;                  /* the player at this machine */
extern DWCFriendData gFriends[32];            /* his friends */
extern u16 gFriendNames[32][0x20];                /* and their names */
extern u8 gTrophyRace;

s32 remainderS32(s32 a, s32 b);
void *saveDataGetFile(void *data);
s32 netSessionCountRooms(void);                        /* rooms heard */
RoomInfo *netSessionGetRoom(s32 i);
BOOL netSessionRoomsDiffer(RoomInfo *a, RoomInfo *b);   /* are they different */
void netSessionJoin(RoomInfo *room);             /* go in */
BOOL netSessionIsRoomOpen(RoomInfo *room);             /* may one go in */
BOOL inetIsOnline(void);
void inetCancelMatch(void);
void inetGetErrorText(u16 *text, s32 size);        /* what went wrong with the internet */
BOOL inetGetError(s32 *a, s32 *b);             /* did something */
s32 inetRecover(void);
BOOL inetGetOwnToken(DWCFriendData *own);
BOOL inetAddFriend(DWCFriendData *code, const u16 *name, s32 *index);
void wirelessStart(void);                       /* turn the radio on */
void wirelessScan(BOOL (*wanted)(RoomUser *user));     /* listen for rooms */
BOOL wirelessIsScanning(void);                       /* still listening */
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 flip);
void *spriteFileMake(s32 width, s32 height, s32 a, void **pixels);
void touchAddArea(TouchArea *self);
void touchRemoveArea(TouchArea *self);
BOOL touchIsAreaHit(TouchArea *self);            /* the pen came down in it */
void touchBoxInit(TouchArea *self);
s32 bitsRead(void *bits, s32 at, s32 count, BOOL isSigned);
void bitsWrite(void *bits, s32 at, u8 value, s32 count);
void heapFree(void *p);
void gameClearPoints(void);
void gameClearWins(void);
void saveCommon(void);                       /* write the card */
u8 *saveReadFile(s32 kind, s32 id);
void saveBeginFile(s32 kind, void *data, s32 size, u16 id, s32 a);
void netRaceReadNames(void);
void *objectListFindKind(void *objects, s32 kind);   /* the first of a kind */
void *objectListFindNext(void *objects);             /* and the next */

void joinScreenMoveCursor(JoinScreen *self);
void joinScreenRefresh(JoinScreen *self);
BOOL joinScreenIsHeard(JoinScreen *self, JoinRow *row);
BOOL joinScreenIsNew(JoinScreen *self, RoomInfo *info);
BOOL joinScreenWants(RoomUser *user);
void joinScreenGotFriend(JoinScreen *self, FriendMessage *message);
void joinScreenGotPicture(JoinScreen *self, PictureMessage *message);
void joinScreenGotRoom(JoinScreen *self, RoomMessage *message);
RoomInfo *roomInfoCopy(RoomInfo *self, const RoomInfo *from);
JoinRow *joinRowInit(JoinRow *self, RoomInfo *info, s32 number);
void joinRowUpdate(JoinRow *self);

#define ROW_Y(number) (((number) - 1) * 0x25000)

static inline void joinScreenDropRow(JoinScreen *self, s32 i)
{
    JoinRow *row = self->rows[i];

    if (row) {
        if (row) {
            row->free();
        }
        self->rows[i] = NULL;
        self->count--;
    }
}

static inline BOOL joinRowIsBusy(JoinRow *self)
{
    return !netSessionIsRoomOpen(&self->info);
}

static inline BOOL roomIsSame(RoomInfo *a, RoomInfo *b)
{
    return !netSessionRoomsDiffer(a, b);
}

typedef struct { u32 words[3]; } FriendCode;    /* DWCFriendData, copied as a block */
typedef struct { u32 words[32]; } OfferBytes;   /* RoomInfo.offer in the same way */

static inline void friendMessageInit(FriendMessage *self, const DWCFriendData *code, s32 from)
{
    mailMessageInit(&self->kind, NET_KIND_FRIEND, TRUE);
    *(FriendCode *) &self->code = *(const FriendCode *) code;
    self->from = from;
}

static inline void pictureMessageInit(PictureMessage *self, u8 player, u8 part, u8 *data)
{
    mailMessageInit(&self->kind, NET_KIND_PICTURE, TRUE);
    bitsWrite(&self->where, 0, player, 3);
    bitsWrite(&self->where, 3, part, 5);
    MI_CpuCopy8(data, self->data, 16);
}

static inline s32 pictureMessageGetPlayer(PictureMessage *self) { return bitsRead(&self->where, 0, 3, FALSE); }
static inline s32 pictureMessageGetPart(PictureMessage *self) { return bitsRead(&self->where, 3, 5, FALSE); }

/* @implements ov2:020EBCE8 ds joinScreenStart */
void joinScreenStart(JoinScreen *self, Frontend *menu)
{
    netScreenStart(self, menu);
    musicStart(self->menu->level->song, gameOptions, 30);
    mpScreenLoadBacks(self, 4);
    mpScreenShowRows(self, -1, 0, 0, 0);
    for (s32 i = 0; i < 4; i++) {
        self->rows[i] = NULL;
    }
    self->count = 0;
    netMessagesListen(gNet, NET_KIND_FRIEND, (void *) joinScreenGotFriend, self);
    netMessagesListen(gNet, NET_KIND_PICTURE, (void *) joinScreenGotPicture, self);
    netMessagesListen(gNet, NET_KIND_ROOM, (void *) joinScreenGotRoom, self);
    self->cursor = objectListMakeOwn(gObjects, 0x127, 4, 0x14000, 0x14000, 0);
    menuIconSetPicture(self->cursor, 0x786, 0x788, 1);
    {
        Sprite *sprite = self->cursor->sprite;

        spriteListSetOrder(gSprites, sprite, 0x50, objGetPriority());
    }
    spriteSetFlags(self->cursor->sprite, SPRITE_HIDDEN);
    self->state = JOIN_START;
    self->lastState = JOIN_START;
}

/* @implements ov2:020EBDF0 ds joinScreenStop */
void joinScreenStop(JoinScreen *self)
{
    netScreenStop(self);
    netScreenSetTitle(self, NO_TEXT, 1);
    netScreenSetBottomText(self, NO_TEXT, 1, 0);
    for (s32 i = 0; i < 4; i++) {
        joinScreenDropRow(self, i);
    }
    if (self->players) {
        self->players->clear();
    }
    objectKill(self->cursor);
    bgSetClear(self->mainBack);
    bgSetClear(self->subBack);
    if (self->picture) {
        heapFree(self->picture);
        self->picture = NULL;
    }
    netMessagesUnlisten(gNet, NET_KIND_FRIEND, (void *) joinScreenGotFriend);
    netMessagesUnlisten(gNet, NET_KIND_PICTURE, (void *) joinScreenGotPicture);
    netMessagesUnlisten(gNet, NET_KIND_ROOM, (void *) joinScreenGotRoom);
    gTrophyRace = 0;
}

/* @implements ov2:020EBEC4 ds joinScreenSetScreens */
void joinScreenSetScreens(JoinScreen *self)
{
    mpScreenSetVideo(self, FALSE, TRUE);
}

/* @implements ov2:020EBED0 ds joinScreenUpdate */
void joinScreenUpdate(JoinScreen *self)
{
    BOOL fresh = FALSE;

    if (self->state != self->lastState) {
        fresh = TRUE;
        self->lastState = self->state;
    }
    netScreenUpdate(self);
    if (gOverInternet && inetGetError(NULL, NULL) && self->state != JOIN_CONNECT && self->state != JOIN_FAILED) {
        self->goesBack = 1;
        self->state = JOIN_LEAVE;
    }
    menuListUpdate(&self->list, TRUE);
    if (mpScreenWantsBack(self) && self->state != JOIN_CONNECT) {
        soundMenuBack();
        if (self->state == JOIN_PLAYERS) {
            self->state = JOIN_TO_LIST;
        } else {
            self->state = JOIN_BACK;
        }
        return;
    }
    switch (self->state) {
    case JOIN_START:
        self->state = JOIN_FADE_IN;
        break;
    case JOIN_FADE_IN:
        if (fresh) {
            netScreenSetTitle(self, 0x764, 1);
            gameSceneStartWipe(self->menu, 1, TRUE, objSharedScreens(), 0);
        }
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu)) {
            G2_SetBlendAlpha(8, 7, 6, 10);
            self->state = JOIN_WAIT;
        }
        break;
    case JOIN_LEAVE:
        if (fresh) {
            mpScreenHideBack(self);
            mpScreenSay(self, NO_TEXT, FRAMES_FOR_EVER, FALSE);
            gameSceneStartWipe(self->menu, 1, FALSE, objSharedScreens(), 0);
            musicStop(30);
            spriteSetFlags(self->cursor->sprite, SPRITE_HIDDEN);
        }
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu) && musicIsOver()) {
            if (self->goesBack) {
                if (gOverInternet) {
                    self->nextScreen = NEXT_WFC;
                } else {
                    self->nextMode = 9;
                }
            } else if (gOverInternet) {
                gChooseRacerAgain = 1;
                self->nextMode = 10;
            } else {
                self->nextScreen = NEXT_CHARACTER;
            }
        }
        break;
    case JOIN_WAIT:
        if (fresh && !playersAreMany()) {
            wirelessStart();
        }
        if (netSessionIsIdle()) {
            mpScreenShowBack(self);
            self->state = JOIN_LIST;
        }
        break;
    case JOIN_LIST:
        if (fresh) {
            if (gNetError == 3) {
                mpScreenSay(self, 0x916, 120, FALSE);
            }
            gNetError = 0;
            netScreenSetTitle(self, 0x764, 1);
            mpScreenShowBack(self);
            if (!gOverInternet) {
                wirelessScan(joinScreenWants);
            }
            spriteClearFlags(self->cursor->sprite, SPRITE_HIDDEN);
        }
        if (!self->boxes[self->screen]) {
            mpScreenSay(self, 0x913, FRAMES_FOR_EVER, FALSE);
        }
        for (s32 i = 0; i < 4; i++) {
            JoinRow *row = self->rows[i];

            if (row && touchIsPressed() && touchIsAreaHit(&row->area)) {
                if (i != self->chosen) {
                    soundMenuMove();
                    self->chosen = i;
                } else if (joinRowIsBusy(self->rows[i])) {
                    mpScreenSay(self, 0x1442, 120, FALSE);
                    soundMenuDenied();
                } else {
                    self->chosen = i;
                    soundMenuChoose();
                    self->state = JOIN_CONNECT;
                }
            }
        }
        if (self->menu->pressed & KEY_A) {
            JoinRow *row = self->rows[self->chosen];

            if (row) {
                if (joinRowIsBusy(row)) {
                    mpScreenSay(self, 0x1442, 120, FALSE);
                    soundMenuDenied();
                } else {
                    soundMenuChoose();
                    self->state = JOIN_CONNECT;
                }
            }
        }
        if ((self->menu->pressed & KEY_UP) && self->count) {
            soundMenuMove();
            self->chosen = remainderS32(self->chosen + 3, 4);
            while (!self->rows[self->chosen]) {
                self->chosen = remainderS32(self->chosen + 3, 4);
            }
        }
        if ((self->menu->pressed & KEY_DOWN) && self->count) {
            soundMenuMove();
            self->chosen = remainderS32(self->chosen + 1, 4);
            while (!self->rows[self->chosen]) {
                self->chosen = remainderS32(self->chosen + 1, 4);
            }
        }
        if (gOverInternet) {
            joinScreenRefresh(self);
        } else if (!wirelessIsScanning()) {
            s32 before = self->count;

            joinScreenRefresh(self);
            if (before == 0 && self->count && self->rows[self->chosen] && joinRowIsBusy(self->rows[self->chosen])) {
                for (s32 i = 0; i < 4; i++) {
                    if (self->rows[i] && !joinRowIsBusy(self->rows[i])) {
                        self->chosen = i;
                        break;
                    }
                }
            }
            wirelessScan(joinScreenWants);
        }
        joinScreenMoveCursor(self);
        break;
    case JOIN_CONNECT:
        if (fresh) {
            if (!gOverInternet) {
                mpScreenHideBack(self);
            }
            if (!gOverInternet && wirelessIsScanning()) {
                netSessionReset();
            }
            mpScreenSay(self, 0x7C6, FRAMES_FOR_EVER, TRUE);
            self->asked = 0;
            spriteSetFlags(self->cursor->sprite, SPRITE_HIDDEN);
            netBarrierSet(gNet, 1);
            self->askedAt = gTime;
        }
        if (mpScreenWantsBack(self) && gOverInternet) {
            soundMenuBack();
            inetCancelMatch();
            netSessionReset();
            mpScreenSay(self, NO_TEXT, FRAMES_FOR_EVER, FALSE);
            self->state = JOIN_LIST;
        }
        if (!gOverInternet && netSessionIsIdle() && self->asked) {
            self->state = JOIN_FAILED;
        } else if (gOverInternet && inetGetError(NULL, NULL)) {
            self->state = JOIN_FAILED;
        } else if (gOverInternet && gTime - self->askedAt > 3600) {
            netSessionReset();
            self->state = JOIN_FAILED;
        }
        if (netSessionIsIdle() && !self->asked) {
            RoomUser *user = &self->rows[self->chosen]->info.offer.user;

            if (!user) {
                self->state = JOIN_FAILED;
            } else {
                gNetGameKind = user->kind;
                netOptionsCopy(gGameRules, user->options);
                gNetSeed = 0xABCD1234;
                netScreenMakeCamera(self);
                netSessionJoin(&self->rows[self->chosen]->info);
                self->asked = 1;
                self->knowsRoom = 0;
                self->full = user->players >= user->max;
            }
        }
        if (netSessionIsJoined()) {
            self->players = &self->panel;
            self->players->closesUp = 1;
            playersPanelShowVehicles(self->players);
            self->players->readOwn();
            mpScreenHideBack(self);
            self->state = JOIN_TO_PLAYERS;
        }
        break;
    case JOIN_TO_PLAYERS:
        if (fresh) {
            mpScreenSay(self, NO_TEXT, FRAMES_FOR_EVER, FALSE);
            menuFadeOutMain(self->menu);
            menuFadeOutSub(self->menu);
            gJoinChange[0] = 0;
        }
        if (gameSceneIsFading(self->menu)) {
            break;
        }
        if (gJoinChange[0]) {
            G2_SetBlendAlpha(8, 7, 6, 10);
            self->state = JOIN_PLAYERS;
        } else {
            mpScreenShowRows(self, -1, gNetGameKind == 1 ? 3 : 1, gNetGameKind == 1 ? 2 : 0, 0);
            menuFadeInMain(self->menu);
            menuFadeInSub(self->menu);
            for (s32 i = 0; i < 4; i++) {
                joinScreenDropRow(self, i);
            }
            netScreenSetTitle(self, 0x7C7, 1);
            gJoinChange[0] = 1;
        }
        break;
    case JOIN_PLAYERS:
        if (fresh) {
            gameClearPoints();
            gameClearWins();
            gNetError = 0;
            for (s32 i = 0; i < 8; i++) {
                gameSlots[i] = -1;
            }
            gNetLeft = 0;
            mpScreenShowBack(self);
        }
        if (self->knowsRoom && playersPanelIsComplete(&self->panel) && !gNet->waiting) {
            netBarrierArrive(gNet);
        }
        self->players->update(TRUE);
        if (mpScreenLostPlayers(self)) {
            self->state = JOIN_TO_LIST;
        } else if (netBarrierPass(gNet, 0)) {
            self->state = JOIN_TRADE;
        }
        break;
    case JOIN_TRADE:
        if (fresh) {
            DWCFriendData code;
            u8 *file;

            self->frames = 0;
            mpScreenHideBack(self);
            netScreenSetTitle(self, 0x7C8, 1);
            mpScreenSay(self, 0xCC7, FRAMES_FOR_EVER, TRUE);
            file = saveReadFile(1, gPictures.pictureFile);
            if (file) {
                u16 size;
                u8 *head = file + 0xC;

                size = *(u16 *) (head + 4);
                MI_CpuCopy8(head + size, self->pictures[playersGetLocalSlot()], 0x200);
                self->partsSent = 0;
                heapFree(saveDataGetFile(file));
            } else {
                self->partsSent = -1;
            }
            if (inetGetOwnToken(&code)) {
                FriendMessage message;

                friendMessageInit(&message, &code, playersGetLocalSlot());
                netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            }
            netBarrierSet(gNet, 10);
            netRaceReadNames();
        }
        self->frames++;
        if (!saveIsBusy()) {
            for (s32 i = 0; i < 8; i++) {
                if (self->parts[i] == -1 && gameSlots[i] != -1) {
                    void *pixels;
                    void *picture;

                    if (self->picture) {
                        heapFree(self->picture);
                        self->picture = NULL;
                    }
                    pixels = NULL;
                    picture = spriteFileMake(32, 32, 0, &pixels);
                    MI_CpuCopy8(self->pictures[i], pixels, 0x200);
                    saveBeginFile(1, picture, 0x220, gameSlots[i] + 0xFFE0, 0);
                    self->parts[i] = 0;
                    break;
                }
            }
        }
        if (self->partsSent < 32) {
            s32 slot = playersGetLocalSlot();

            if (!gOverInternet || (gFrame & 15) == slot * 2) {
                PictureMessage message;
                s32 part = self->partsSent;

                pictureMessageInit(&message, slot, part, self->pictures[slot] + part * 16);
                netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
                self->partsSent++;
            }
        }
        {
            BOOL done = TRUE;

            for (s32 i = 0; i < 8; i++) {
                if (!netSessionIsConnected(i)) {
                    self->parts[i] = 0;
                }
                if (self->parts[i] && gameSlots[i] != -1) {
                    done = FALSE;
                }
            }
            if (self->frames < 45) {
                done = FALSE;
            }
            if (!saveIsBusy() && self->partsSent >= 32 && done && !gNet->waiting) {
                netBarrierArrive(gNet);
                saveCommon();
            }
        }
        if (!saveIsBusy() && netBarrierPass(gNet, 1)) {
            self->state = JOIN_DONE;
        }
        break;
    case JOIN_DONE:
        if (fresh) {
            mpScreenSay(self, NO_TEXT, FRAMES_FOR_EVER, FALSE);
        }
        self->state = JOIN_LEAVE;
        break;
    case JOIN_TO_LIST:
        if (fresh) {
            mpScreenHideBack(self);
            netScreenSetTitle(self, NO_TEXT, 1);
            self->players->clear();
            netSessionReset();
            menuFadeOutMain(self->menu);
            menuFadeOutSub(self->menu);
            gJoinChange[1] = 0;
        }
        if (gameSceneIsFading(self->menu)) {
            break;
        }
        if (gJoinChange[1] && netSessionIsIdle()) {
            G2_SetBlendAlpha(8, 7, 6, 10);
            self->state = JOIN_LIST;
        } else {
            void *vehicle;

            mpScreenShowRows(self, -1, 0, 0, 0);
            for (vehicle = objectListFindKind(gObjects, 0x12D); vehicle; vehicle = objectListFindNext(gObjects)) {
                objectKill(vehicle);
            }
            menuFadeInMain(self->menu);
            menuFadeInSub(self->menu);
            gJoinChange[1] = 1;
        }
        break;
    case JOIN_FAILED:
        if (fresh) {
            if (gOverInternet && inetGetError(NULL, NULL)) {
                u16 text[0x200];

                inetGetErrorText(text, sizeof(text));
                self->error = inetRecover();
                mpScreenShowText(self, text, self->error == 1 ? 120 : FRAMES_FOR_EVER, FALSE);
                if (self->error != 1) {
                    netScreenSetTitle(self, NO_TEXT, 1);
                    menuListAdd(&self->list, 0xB76, -1, -1, -1);
                }
                if (self->error != 1) {
                    s32 planes = GXS_GetVisiblePlane();

                    GXS_SetVisiblePlane(planes & ~2);
                }
            } else {
                mpScreenSay(self, self->full ? 0x14EE : 0x86F, 120, FALSE);
                self->error = 1;
                netSessionReset();
            }
            for (s32 i = 0; i < 4; i++) {
                joinScreenDropRow(self, i);
            }
        }
        if (gOverInternet && self->error != 1) {
            if (menuListTake(&self->list) != -1) {
                self->state = JOIN_BACK;
                menuListClear(&self->list);
            }
        } else if (!self->boxes[self->screen]) {
            self->state = JOIN_LIST;
        }
        break;
    case JOIN_BACK:
        if (fresh) {
            self->goesBack = 1;
            if (playersAreMany() && (gOverInternet ? inetIsOnline() : TRUE)) {
                netSessionReset();
            }
        }
        if (gOverInternet && !netSessionIsHosting()) {
            self->state = JOIN_LEAVE;
        } else if (!gOverInternet && netSessionIsIdle()) {
            netSessionClose();
        }
        if (!playersAreMany()) {
            self->state = JOIN_LEAVE;
        }
        break;
    }
}

/* @implements ov2:020ECBBC ds netOptionsCopy */
void netOptionsCopy(u8 *to, const u8 *from)
{
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
}

/* @implements ov2:020ECBD0 ds mailMessageInit
   the first byte of a message that must arrive */
void mailMessageInit(u8 *self, u8 kind, BOOL passOn)
{
    *self = kind;
    *self |= NET_SURE;
    if (passOn) {
        *self |= NET_PASS_ON;
    }
}

/* @implements ov2:020ECBE8 ds joinScreenMoveCursor
   to the chosen row, or the next one in use; its picture is one corner, drawn four times */
void joinScreenMoveCursor(JoinScreen *self)
{
    Sprite *sprite = self->cursor->sprite;

    if (self->count) {
        while (!self->rows[self->chosen]) {
            self->chosen = remainderS32(self->chosen + 1, 4);
        }
        spriteClearFlags(self->cursor->sprite, SPRITE_HIDDEN);
        placedSetPos(self->cursor, 0x10000, self->chosen * 0x25000 + 0x2B000, 0);
        menuIconPlace(self->cursor);
        spriteDrawAt(sprite, (sprite->x >> 12) + 0xE2, sprite->y >> 12, 1);
        spriteDrawAt(sprite, sprite->x >> 12, (sprite->y >> 12) + 0x1B, 2);
        spriteDrawAt(sprite, (sprite->x >> 12) + 0xE2, (sprite->y >> 12) + 0x1B, 3);
        objPaletteRotate(sprite->palette, 1, 15, 1, 1);
    } else {
        spriteSetFlags(sprite, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020ECCB0 ds joinScreenRefresh
   takes away the rooms that are gone and puts new ones in. When all rows are in use, a new room that lets us in takes the
   place of one that does not */
void joinScreenRefresh(JoinScreen *self)
{
    for (s32 i = 0; i < 4; i++) {
        if (self->rows[i] && !joinScreenIsHeard(self, self->rows[i])) {
            if (self->rows[i]) {
                self->rows[i]->free();
            }
            self->rows[i] = NULL;
            self->count--;
        }
    }
    for (s32 i = 0; i < netSessionCountRooms(); i++) {
        RoomInfo *info = netSessionGetRoom(i);
        BOOL isFull = self->count == 4 ? TRUE : FALSE;

        if (joinScreenIsNew(self, info) && (!isFull || netSessionIsRoomOpen(info))) {
            for (s32 j = 0; j < 4; j++) {
                if (!self->rows[j] || (isFull && joinRowIsBusy(self->rows[j]))) {
                    JoinRow *row;

                    joinScreenDropRow(self, j);
                    row = (JoinRow *) objectNew(sizeof(JoinRow));
                    if (row) {
                        row = joinRowInit(row, info, j + 1);
                    }
                    self->rows[j] = row;
                    self->count++;
                    break;
                }
            }
        }
    }
    for (s32 i = 0; i < 4; i++) {
        if (self->rows[i]) {
            for (s32 j = 0; j < netSessionCountRooms(); j++) {
                RoomInfo *info = netSessionGetRoom(j);

                if (roomIsSame(info, &self->rows[i]->info)) {
                    roomInfoCopy(&self->rows[i]->info, info);
                    break;
                }
            }
            joinRowUpdate(self->rows[i]);
        }
    }
}

/* @implements ov2:020ECE0C ds joinScreenIsHeard
   is the room of this row still among those the radio hears */
BOOL joinScreenIsHeard(JoinScreen *self, JoinRow *row)
{
    for (s32 i = 0; i < netSessionCountRooms(); i++) {
        if (roomIsSame(netSessionGetRoom(i), &row->info)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements ov2:020ECE44 ds joinScreenIsNew
   is there no row for this room yet */
BOOL joinScreenIsNew(JoinScreen *self, RoomInfo *info)
{
    for (s32 i = 0; i < 4; i++) {
        if (self->rows[i] && roomIsSame(info, &self->rows[i]->info)) {
            return FALSE;
        }
    }
    return TRUE;
}

/* @implements ov2:020ECE84 ds joinScreenWants
   the rooms the radio is to report */
BOOL joinScreenWants(RoomUser *user)
{
    return user->kind >= 0 && user->kind < 5 && user->max > 2
        && user->mode == (gOverInternet ? ROOM_INTERNET : ROOM_RADIO);
}

/* @implements ov2:020ECECC ds joinScreenGotFriend
   another player's friend code: finds him in the list of friends, or puts him there when we play over the air */
void joinScreenGotFriend(JoinScreen *self, FriendMessage *message)
{
    u16 name[12];
    s32 index;

    if (!netSessionIsConnected(message->from)) {
        return;
    }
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
        index = -1;
        if (!inetAddFriend(&message->code, name, &index)) {
            gameSlots[message->from] = index;
        }
    }
}

/* @implements ov2:020ECF78 ds joinScreenGotPicture
   16 bytes of the picture another player has drawn */
void joinScreenGotPicture(JoinScreen *self, PictureMessage *message)
{
    MI_CpuCopy8(message->data, &self->pictures[pictureMessageGetPlayer(message)][pictureMessageGetPart(message) * 16], 16);
    self->parts[pictureMessageGetPlayer(message)] |= 1 << pictureMessageGetPart(message);
}

/* @implements ov2:020ECFE4 ds joinScreenGotRoom
   the host tells what game it will be */
void joinScreenGotRoom(JoinScreen *self, RoomMessage *message)
{
    gNetGameKind = message->game;
    netOptionsCopy(gGameRules, message->options);
    self->knowsRoom = 1;
}

#pragma optimize_for_size off
/* @implements ov2:020ED00C ds roomInfoCopy */
RoomInfo *roomInfoCopy(RoomInfo *self, const RoomInfo *from)
{
    self->length = from->length;
    self->strength = from->strength;
    self->address[0] = from->address[0];
    self->address[1] = from->address[1];
    self->address[2] = from->address[2];
    self->address[3] = from->address[3];
    self->address[4] = from->address[4];
    self->address[5] = from->address[5];
    self->ssidLength = from->ssidLength;
    self->ssid = from->ssid;
    self->capaInfo = from->capaInfo;
    self->rateBasic = from->rateBasic;
    self->rateSupport = from->rateSupport;
    self->beaconPeriod = from->beaconPeriod;
    self->dtimPeriod = from->dtimPeriod;
    self->channel = from->channel;
    self->cfpPeriod = from->cfpPeriod;
    self->cfpMaxDuration = from->cfpMaxDuration;
    self->gameInfoLength = from->gameInfoLength;
    self->otherElementCount = from->otherElementCount;
    *(OfferBytes *) &self->offer = *(const OfferBytes *) &from->offer;
    return self;
}

#pragma optimize_for_size on
/* @implements ov2:020ED08C ds joinRowInit */
JoinRow *joinRowInit(JoinRow *self, RoomInfo *info, s32 number)
{
    RoomUser *user;
    Sprite *name;
    fx32 y;

    *(void **) self = vtHostRowPart;
    roomInfoCopy(&self->info, info);
    self->number = number;
    *(void **) self = vtJoinRow;
    touchBoxInit(&self->area);
    user = &info->offer.user;
    self->name = spriteListAddText(gSprites, user->name, 0x202, 1);
    name = self->name;
    y = ROW_Y(number) + 0x31000;
    textSpriteCentreAt(name, 100, (y >> 12) + (name->height >> 1));
    self->numberText = spriteListAddNumber(gSprites, number, 2, 1);
    self->numberText->moveTo(0x14000, y);
    self->kindSign = spriteListAdd(gSprites, gRoomSignPictures[user->kind], gRoomSignPalettes[user->kind], 1);
    self->kindSign->moveTo(0xDC000, ROW_Y(self->number) + 0x38000);
    self->busySign = spriteListAddAt(gSprites, 0x886, 0x887, 0, 0, 1);
    self->busySign->moveTo(0x26000, ROW_Y(self->number) + 0x37000);
    spriteSetFlags(self->busySign, SPRITE_HIDDEN);
    self->area.setRect(0x10, (number - 1) * 32 + 0x32, 0xF0, (number - 1) * 32 + 0x4A);
    touchAddArea(&self->area);
    self->playersShown = -1;
    return self;
}

/* @implements ov2:020ED1F8 ds joinRowDestroy */
JoinRow *joinRowDestroy(JoinRow *self)
{
    *(void **) self = vtJoinRow;
    textSymbolRemove(&self->name);
    textSymbolRemove(&self->numberText);
    spriteRemoveIn(&self->busySign);
    spriteRemoveIn(&self->kindSign);
    spriteRemoveIn(&self->busySign);
    textSymbolRemove(&self->players);
    touchRemoveArea(&self->area);
    return self;
}

/* @implements ov2:020ED240 ds joinRowDelete */
JoinRow *joinRowDelete(JoinRow *self)
{
    *(void **) self = vtJoinRow;
    textSymbolRemove(&self->name);
    textSymbolRemove(&self->numberText);
    spriteRemoveIn(&self->busySign);
    spriteRemoveIn(&self->kindSign);
    spriteRemoveIn(&self->busySign);
    textSymbolRemove(&self->players);
    touchRemoveArea(&self->area);
    objectFree(self);
    return self;
}

/* @implements ov2:020ED290 ds joinRowUpdate
   how many are in the room, and the sign of one that lets nobody in */
void joinRowUpdate(JoinRow *self)
{
    RoomUser *user = &self->info.offer.user;

    if (self->playersShown != user->players) {
        u16 text[4];

        text[0] = user->players + '0';
        text[1] = '/';
        text[2] = user->max + '0';
        text[3] = 0;
        if (self->players) {
            self->players->release();
            self->players = NULL;
        }
        self->players = spriteListAddText(gSprites, text, 2, 1);
        self->players->moveTo(0xAA000, ROW_Y(self->number) + 0x31000);
        self->playersShown = user->players;
    }
    if (!joinRowIsBusy(self)) {
        spriteSetFlags(self->busySign, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->busySign, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020ED348 ds joinRowIs */
BOOL joinRowIs(JoinRow *self, RoomInfo *info)
{
    return roomIsSame(info, &self->info);
}

/* @implements ov2:020ED360 ds joinRowSetInfo */
void joinRowSetInfo(JoinRow *self, RoomInfo *info)
{
    roomInfoCopy(&self->info, info);
}

/* @implements ov2:020ED36C ds joinScreenDestroy */
JoinScreen *joinScreenDestroy(JoinScreen *self)
{
    menuListDestroy(&self->list);
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020ED388 ds joinScreenDelete */
JoinScreen *joinScreenDelete(JoinScreen *self)
{
    menuListDestroy(&self->list);
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

}
