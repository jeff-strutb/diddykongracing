/* wfcscreens.h: the pages of the Nintendo WFC menu (WfcScreen in frontscreen.h) that follow its main page: connecting,
   the choice of a game with others, the player's friend code, the friends and their records. Most pages are made once and
   for all; those that hold a text or a question are made on the heap and freed when they are left. */
#ifndef DS_WFCSCREENS_H
#define DS_WFCSCREENS_H
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

/* The objects behind the two screens, with the functions of the table that these pages call. */
struct WfcScene {
    virtual void v00();
    virtual void v04();
    virtual void update(s32 a);                 /* +08 */
    virtual void close();                       /* +0C */
    virtual void open();                        /* +10 */
};

/* Makes the connection. */
struct WfcConnect : WfcPage {
    s32 kind;                                   /* 8: 0 as always, 1 the first time, 2 with a new ID */
};

/* Ends it. */
struct WfcDisconnect : WfcPage {
    WfcPage *next;                              /* 8 */
};

/* The kinds of game over the internet, and the friends. */
struct WfcOnline : WfcPage {
    s32 selected;                               /* 8 */
};

/* How many shall play and what: for a game with strangers, or for one opened to friends. */
struct WfcOptions : WfcPage {
    ArrowPair *rows[2];                         /* 08: players, kind */
    s32 players;                                /* 10: into wfcPlayerCounts */
    s32 playersWanted;                          /* 14: the same before a battle cut it down to 4 */
    s32 kind;                                   /* 18: 0 race, 1 battle, ... */
    Widget *playersTitle;                       /* 1C */
    Widget *kindTitle;                          /* 20 */
    Sprite *playersNumber;                      /* 24 */
    Widget *kindName;                           /* 28 */
    u8 pad2C[4];
    WfcPage *from;                              /* 30 */
    s32 row;                                    /* 34 */
    Sprite *pictures[2];                        /* 38 */
};                                              /* 40 */

/* Looks for strangers and starts the game with them. */
struct WfcMatchmaking : WfcPage {
    s32 players;                                /* 08 */
    u8 friends;                                 /* 0C: only among friends; the pages here always say 0 */
    s32 kind;                                   /* 10 */
    s32 time;                                   /* 14: frames in this step */
    s32 step;                                   /* 18 */
};                                              /* 1C */

#define CODE_DIGITS 12
#define FRIENDS_MAX 32

/* The menu of the friends: the player's code, a new code, the names. */
struct WfcFriends : WfcPage {
    s32 selected;                               /* 8 */
    WfcPage *from;                              /* C */
};

/* The player's own friend code. */
struct WfcOwnCode : WfcPage {
    WfcPage *from;                              /* 08 */
    Widget *title;                              /* 0C */
    Widget *digits[CODE_DIGITS];                /* 10 */
    u16 code[CODE_DIGITS + 1];                  /* 40 */
};                                              /* 5C */

/* A friend's code is put in. */
struct WfcFriendCode : WfcPage {
    WfcPage *from;                              /* 08 */
    Widget *digits[CODE_DIGITS];                /* 0C */
    TextButton *keys[10];                       /* 3C */
    TextButton *enter;                          /* 64 */
    TextButton *remove;                         /* 68 */
    u16 code[CODE_DIGITS + 1];                  /* 6C */
    u8 pad86[2];
    s32 friendIndex;                            /* 88: of the new friend */
    Sprite *cursor;                             /* 8C */
    s32 key;                                    /* 90: where the cursor stands: 0 to 9, 10 delete, 11 enter */
};                                              /* 94 */

/* The keyboard, and one of its keys. */
typedef struct {
    u8 pad000[0x1D0];
    u8 done;                                    /* 1D0: the key Enter was taken */
    u8 pad1D1[7];
    u8 embedded;                                /* 1D8: in a page with its own background, without plates */
    u8 pad1D9[0xF];
    s32 key;                                    /* 1E8: 0 to 35 letters, then delete, space and enter */
} NameKeyboard;
typedef struct { s32 text, x, y; } NameKey;

/* A name for the player. */
struct WfcNewName : WfcPage {
    NameKeyboard *keyboard;                     /* 8 */
    Sprite *brackets;                           /* C */
};                                              /* 10 */

/* A name for a friend. */
struct WfcFriendName : WfcPage {
    NameKeyboard *keyboard;                     /* 08 */
    Sprite *brackets;                           /* 0C */
    WfcPage *from;                              /* 10 */
    s32 friendIndex;                            /* 14 */
};                                              /* 18 */

/* The settings of the wireless service, which are a program of their own. */
struct WfcSettings : WfcPage {
    WfcPage *from;                              /* 8 */
};

/* Files of one kind on the card. */
typedef struct { u8 pad00[8]; u16 id; } FileHead;
typedef struct { u32 address; FileHead *head; u8 pad08[0x18]; } FileEntry;                  /* 20 */
typedef struct { u8 pad00[8]; u32 count; FileEntry *entries; } FileList;

/* Takes a friend's picture off the card. */
struct WfcEraseFriend : WfcPage {
    WfcPage *next;                              /* 08 */
    s32 friendIndex;                            /* 0C */
    FileList *files;                            /* 10 */
    void *file;                                 /* 14: the picture while it is taken away */
};                                              /* 18 */

/* What is kept of a friend on the card. */
typedef struct {
    u16 name[12];                               /* 00 */
    s32 wins[5];                                /* 18: by the kind of game */
    s32 losses[5];                              /* 2C */
} SavedFriend;                                  /* 40 */

/* What is known of a friend while the menu runs. */
typedef struct {
    u8 state;                                   /* 00: away, ... */
    u8 shownState;                              /* 01 */
    s32 index;                                  /* 04 */
    SavedFriend *saved;                         /* 08 */
    u8 pad0C[0xC0];
} FriendStatus;                                 /* CC */

/* The player's own account, his friends' codes and what is kept of each: one block of the card. */
typedef struct {
    DWCUserData user;                           /* 000 */
    DWCFriendData codes[FRIENDS_MAX];           /* 040 */
    SavedFriend saved[FRIENDS_MAX];             /* 1C0 */
} FriendFile;                                   /* 9C0 */

/* the part of a widget's table that makes its picture the place to touch */
struct TouchWidget {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20();
    virtual void setArea();                     /* +24 */
};
typedef struct { u8 pad00[0x3C]; s32 flags; } SpriteFlags;      /* SPRITE_HIDDEN and others */

#define ROSTER_ROWS 5

/* The friends, five to a page, with the record of the chosen one. */
struct WfcRoster : WfcPage {
    Widget *names[ROSTER_ROWS];                 /* 08 */
    SavedFriend *saved[ROSTER_ROWS];            /* 1C */
    Widget *states[ROSTER_ROWS];                /* 30 */
    FriendStatus *friends[ROSTER_ROWS];         /* 44 */
    Widget *title;                              /* 58 */
    Widget *code;                               /* 5C */
    Sprite *photo;                              /* 60 */
    Widget *won;                                /* 64: the letter over the wins */
    Widget *lost;                               /* 68 */
    Widget *kinds[5];                           /* 6C: the kinds of game */
    Widget *wins[5];                            /* 80 */
    Widget *losses[5];                          /* 94 */
    Widget *remove;                             /* A8: "erase" */
    ArrowPair *pages;                           /* AC */
    Sprite *cursorSprite;                       /* B0 */
    void *photoFile;                            /* B4 */
    s32 cursor;                                 /* B8: a row, or 5 for the button */
    s32 page;                                   /* BC */
    s32 scroll;                                 /* C0: the way the page moves, 0 still */
    s32 scrollTime;                             /* C4 */
    u8 erasing;                                 /* C8 */
};                                              /* CC */

typedef struct { u8 kind; u8 pad01[3]; DWCFriendData code; u8 from; u8 pad11[3]; } FriendCodePacket;  /* 0x16 */
typedef struct { u8 pad00[8]; s32 max; } NetMail;

extern "C" {
extern WfcScreen *gWfcScreen;               /* the menu */
extern const u16 codeDigitTexts[10][2];         /* the digits as texts */
extern const s16 netGameKindTexts[5];             /* the names of the kinds of game */
extern u8 vtWfcQuestion[], vtWfcMessage[], vtWfcConnect[], vtWfcSaving[], vtWfcSettingsUpdate[];

/* the pages that are always there */
extern WfcSettings wfcSettingsPage;
extern WfcDisconnect wfcDisconnectPage;
extern WfcOnline wfcOnlinePage;
extern WfcNewName wfcNewNamePage;
extern WfcFriends wfcFriendsPage;
extern WfcMainMenu wfcMainPage;
extern WfcFriendName wfcFriendNamePage;
extern WfcMatchmaking wfcMatchmakingPage;
extern WfcOptions wfcStrangerGamePage;               /* a game with strangers */
extern WfcOptions wfcFriendGamePage;               /* a game for friends */
extern WfcOwnCode wfcOwnCodePage;
extern WfcFriendCode wfcFriendCodePage;
extern WfcRoster wfcRosterPage;

/* The compiler reached some of their fields from places a little before them. */
extern struct { u8 pad00[0x24]; WfcPage *disconnectNext; } wfcSettingsBase;
extern struct { u8 pad00[0x18]; WfcPage *nameFrom; s32 nameIndex; WfcMatchmaking matchmaking; } wfcFriendNamePageBase;

extern s32 gNetError;
extern s32 gameRegion;                          /* the console's region */
extern s32 gameLanguage;                          /* the language */
extern s32 gameSlots[8];                       /* which friend each player is, -1 none */
extern u8 gameProgress[];                         /* the progress of the game */
extern FriendFile gameFriends;
extern DWCFriendData gFriends[FRIENDS_MAX];
extern SavedFriend gFriendNames[FRIENDS_MAX];
extern NetMail *gNet;
extern s32 gFrame;                          /* frames */
extern u8 gHostsGame, gChooseRacerAgain, gOverInternet, gHasStrangers;

/* the menu */
void netScreenSetTitle(MpScreen *self, s32 text, BOOL wait);
void netScreenSetBottomText(MpScreen *self, s32 text, s32 screen, s32 y);
void mpScreenSay(MpScreen *self, s32 text, s32 time, bool wait);
void mpScreenShowText(MpScreen *self, const u16 *text, s32 time, bool wait);
void mpScreenShowBack(MpScreen *self);
void mpScreenHideBack(MpScreen *self);
BOOL mpScreenWantsBack(MpScreen *self);         /* was the button that goes back pressed */
void wfcScreenGoToMode(WfcScreen *self, s32 fade, s32 mode);
void wfcScreenGoToScreen(WfcScreen *self, s32 fade, s32 screen);
void wfcScreenGoToPage(WfcScreen *self, s32 fade, WfcPage *next);
s32 wfcScreenFadeIn(WfcScreen *self);
void wfcScreenComeBack(WfcScreen *self);
void wfcScreenGoAway(WfcScreen *self);
void wfcScreenShowRow(WfcScreen *self, s32 ground, BOOL both);

/* its list, arrows and buttons */
void menuListItemShowIcon(MenuListItem *self);     /* show the icon */
void menuListItemHideIcon(MenuListItem *self);     /* hide it */
void menuListAdd(MenuList *self, s32 text, s32 help, s32 icon, s32 palette);
void menuListClear(MenuList *self);
MenuListItem *menuListItem(MenuList *self, s32 i);
void menuListSelect(MenuList *self, s32 i);
s32 menuListTake(MenuList *self);
ArrowPair *arrowPairInit(ArrowPair *self, s32 x, s32 y, s32 width);
ArrowPair *arrowPairDestroy(ArrowPair *self);
void arrowPairUpdate(ArrowPair *self);
void arrowPairSetActive(ArrowPair *self, BOOL active);
void arrowPairShowLeft(ArrowPair *self, BOOL on);
void arrowPairShowRight(ArrowPair *self, BOOL on);
BOOL arrowPairTakeLeft(ArrowPair *self);
BOOL arrowPairTakeRight(ArrowPair *self);
TextButton *textButtonInit(TextButton *self, s32 x, s32 y, const u16 *text, s32 width);
void textButtonDelete(TextButton **self);
BOOL textButtonIsPressed(TextButton *self);
void textButtonShow(TextButton *self, BOOL on);

/* the service */
void netSessionClose(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);
BOOL netSessionIsHosting(void);
BOOL netSessionIsJoined(void);
void netSessionGetName(s32 player, u16 *name);
s32 inetGetSettings(void);
void inetConnect(void);
void inetDisconnect(void);
BOOL inetIsOnline(void);                       /* online */
void inetMatch(s32 players, u8 friends, s32 kind);
BOOL inetIsMatchingAny(void);
BOOL inetIsMatchComplete(void);
void inetCancelMatch(void);
void inetWriteErrorText(s32 text, u16 *buffer, s32 size);
void inetMakeUser(void);
BOOL inetHasNoProfile(void);
BOOL inetIsOtherConsole(void);
BOOL inetGetOwnToken(DWCFriendData *own);
s32 inetAddFriendByKey(u64 code, const u16 *name, s32 *index);
s32 inetAddFriend(DWCFriendData *code, const u16 *name, s32 *index);
FriendStatus *inetGetFirstFriend(void);              /* the first friend when online, */
FriendStatus *inetGetNextFriend(void);              /* and the next */
s32 inetCountFriends(void);
FriendStatus *inetFindFirstFriend(void);              /* the same at any time */
FriendStatus *inetFindNextFriend(void);
s32 inetGetFriendCursor(void);
void inetResetFriends(void);
BOOL netSessionCountRooms(void);
s32 playersGetLocalSlot(void);

/* messages between the consoles */
void netMessagesPost(NetMail *mail, void *packet, s32 size, u16 to);
void netBarrierSet(NetMail *mail, s32 max);
void netBarrierArrive(NetMail *mail);
BOOL netBarrierPass(NetMail *mail, s32 a);
void netMessagesListen(NetMail *mail, s32 kind, void *function, void *self);
void netMessagesUnlisten(NetMail *mail, s32 kind, void *function);

/* the rest of the game */
void *objectListFindKind(void *objects, s32 kind);   /* the first of this kind, */
void *objectListFindNext(void *objects);             /* and the next */
s32 fxWrap(s32 value, s32 low, s32 high);        /* once round */
Sprite *spriteListAddNumberAt(void *sprites, s32 number, s32 font, s32 x, s32 y, s32 screen);
u64 inetGetFriendKey(void);                       /* the player's own friend code, 0 none */
void inetFormatFriendKey(u16 *text, u64 code);
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 corner);
void textCopy(const u16 *text, u16 *to);
s32 textLength(const u16 *text);
void musicStop(s32 frames);                 /* the music fades out */
BOOL progressIsUnlocked(void *progress, u32 flags);
void saveCommon(void);                       /* write the card */
void netRaceReadNames(void);
void tuningInit(void *self);

s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);

static inline BOOL spriteIsHidden(Sprite *self) { return (((SpriteFlags *) self)->flags & SPRITE_HIDDEN) != 0; }
static inline void spriteMove(Sprite *self, s32 x, s32 y) { self->moveTo(x << 12, y << 12); }
static inline void widgetSetArea(Widget *self) { ((TouchWidget *) self)->setArea(); }

/* makes a text page in memory just taken */
static inline void wfcMessageInit(WfcMessage *self, const u16 *text, WfcPage *next) {
    *(void **) self = vtWfcMessage;
    self->next = next;
    self->used = 0;
    textCopy(text, self->text);
}

static inline void wfcQuestionInit(WfcQuestion *self, const u16 *text, WfcPage *yes, WfcPage *no, s32 choice) {
    *(void **) self = vtWfcQuestion;
    self->yesPage = yes;
    self->noPage = no;
    self->choice = choice;
    self->used = 0;
    textCopy(text, self->text);
}

static inline void wfcSavingInit(WfcSaving *self, WfcPage *next) {
    *(void **) self = vtWfcSaving;
    self->next = next;
}

static inline void wfcConnectInit(WfcConnect *self, s32 kind) {
    *(void **) self = vtWfcConnect;
    self->kind = kind;
}

static inline void wfcEraseFriendInit(WfcEraseFriend *self, WfcPage *next, s32 friendIndex) {
    *(void **) self = vtWfcSettingsUpdate;
    self->next = next;
    self->friendIndex = friendIndex;
}

static inline ArrowPair *arrowPairNew(s32 x, s32 y, s32 width) {
    ArrowPair *self = (ArrowPair *) objectNew(sizeof(ArrowPair));
    if (self)
        self = arrowPairInit(self, x, y, width);
    return self;
}

/* no text on the other screen */
static inline void wfcSayNothing(void) { mpScreenSay(gWfcScreen, -1, -1, 0); }

/* the page comes in the way that belongs to how the one before it left */
static inline void wfcTurnIn(void) { wfcScreenGoToPage(gWfcScreen, wfcScreenFadeIn(gWfcScreen), NULL); }
static inline void wfcGoTo(s32 fade, WfcPage *next) { wfcScreenGoToPage(gWfcScreen, fade, next); }

/* says one of the game's texts and goes on to the next page after OK */
static inline void wfcShowText(s32 fade, s32 text, WfcPage *next) {
    WfcMessage *message = (WfcMessage *) objectNew(sizeof(WfcMessage));
    if (message)
        wfcMessageInit(message, textGet(text, 0), next);
    wfcGoTo(fade, message);
}

/* the wheels that turn while something is under way */
static inline void wfcRemoveWaiting(void) {
    for (void *sign = objectListFindKind(gObjects, 0x12D); sign; sign = objectListFindNext(gObjects))
        objectKill(sign);
}
}

#endif
