/* netscreens.h: the screens a game with others goes through before the race (join, track, vehicle, character), the panel
   that shows its players, and the messages they send each other. Include it inside extern "C", after frontscreen.h. */
#ifndef DS_NETSCREENS_H
#define DS_NETSCREENS_H

#define FRAMES_FOR_EVER (-1)
#define NO_TEXT (-1)
#define TO_ALL 0xFFFF

enum { ROOM_INTERNET, ROOM_RADIO };
enum { SCREEN_MAIN, SCREEN_SUB };

/* What a player who opens a room says about it. */
typedef struct {
    u16 name[11];                               /* 00 */
    u8 options[4];                              /* 16 */
    s16 kind;                                   /* 1A: 0 a race, 1 a battle, 2 a trophy, 3, 4 */
    s16 max;                                    /* 1C: how many may play */
    s32 mode;                                   /* 20: ROOM_ */
    s16 players;                                /* 24: how many are in */
    s16 f26, f28, f2A;
} RoomUser;

/* A room that is heard. */
typedef struct {
    u16 length;                                 /* 00 */
    u16 strength;                               /* 02 */
    u8 address[6];                              /* 04 */
    u16 ssidLength;                             /* 0A */
    struct { u8 b[0x20]; } ssid;                /* 0C */
    u16 capaInfo, rateBasic, rateSupport, beaconPeriod;     /* 2C: as in WMBssDesc of nitro.h */
    u16 dtimPeriod, channel, cfpPeriod, cfpMaxDuration;     /* 34 */
    u16 gameInfoLength, otherElementCount;      /* 3C */
    struct {
        u32 f0[4];                              /* 40 */
        RoomUser user;                          /* 50 */
        u8 pad7C[0x44];
    } offer;
} RoomInfo;                                     /* C0 */

/* Where a touch counts. */
struct TouchArea {
    virtual void v00();
    virtual void setRect(s16 left, s16 top, s16 right, s16 bottom);     /* +04 */
    u8 pad04[0x20];
};

/* One player on the panel. */
struct PanelRow {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void update(BOOL screen);           /* +08 */
    virtual void makeVehicle();                 /* +0C */
    struct PlayersPanel *panel;                 /* 04 */
    s32 slot;                                   /* 08 */
    s32 line;                                   /* 0C */
    u16 name[11];                               /* 10 */
    u8 pad26[2];
    Sprite *number;                             /* 28 */
    Sprite *nameText;                           /* 2C */
    s32 vehicle;                                /* 30: the id of the object that shows it, -1 none */
    Sprite *face;                               /* 34 */
    Sprite *readySign;                          /* 38 */
    Sprite *teamSign;                           /* 3C */
    Sprite *placeSign;                          /* 40 */
    s32 character;                              /* 44 */
    s32 place;                                  /* 48: so far, 3 none */
    u8 ready;                                   /* 4C */
    u8 readyKnown;                              /* 4D */
    u8 pad4E[2];
    s32 y;                                      /* 50: added to its line's */
    u8 closesUp;                                /* 54: its line is that of the players who are there */
    u8 pad55[3];
};                                              /* 58 */

/* The players on one of the screens, and what each has chosen before: his character, his vehicle and its parts. */
struct PlayersPanel {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void update(BOOL screen);           /* +08 */
    virtual void clear();                       /* +0C */
    virtual void readOwn();                     /* +10 */
    virtual void hideVehicles();                /* +14 */
    PanelRow *rows[8];                          /* 04 */
    u8 showsVehicles;                           /* 24 */
    u8 keepsRows;                               /* 25 */
    u8 pad26[2];
    s32 y;                                      /* 28 */
    u8 closesUp;                                /* 2C: no empty line for a player who is missing */
    u8 pad2D[3];
    u32 sentAt;                                 /* 30 */
    u8 character[8];                            /* 34 */
    u8 vehicle[8];                              /* 3C */
    u8 known[8];                                /* 44: his message has come */
};                                              /* 4C */

/* The base of these screens. MpScreen of frontscreen.h is the same thing seen from the helpers of mpscreen.cpp. */
struct NetScreen {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void start(Frontend *menu);         /* +08 */
    virtual void update();                      /* +0C */
    virtual void stop();                        /* +10 */
    virtual void setScreens();                  /* +14 */
    s32 nextScreen;                             /* 04: NEXT_ below, 0 stay */
    s32 nextMode;                               /* 08: the menu ends and this mode of the game begins */
    Frontend *menu;                             /* 0C */
    Background *mainBack;                       /* 10 */
    Background *subBack;                        /* 14 */
    Widget *title;                              /* 18 */
    Widget *bottomText;                         /* 1C */
    Widget *backButton;                         /* 20 */
    Widget *boxes[2];                           /* 24: the text on each screen */
    s32 boxTimes[2];                            /* 2C: frames it still stands, below 0 for ever */
    Sprite *signal;                             /* 34 */
    Sprite *waitSigns[2];                       /* 38 */
    s32 screen;                                 /* 40: the texts go to this one */
    PlayersPanel panel;                         /* 44 */
    u8 inFront;                                 /* 90 */
    u8 mainPlane0;                              /* 91 */
    u8 pad92[2];
    s32 countdown;                              /* 94: frames */
    s32 countShown;                             /* 98 */
    Sprite *countSprite;                        /* 9C */
    u8 hidesSignal;                             /* A0 */
    u8 showsSignal;                             /* A1 */
    u8 backPressed;                             /* A2 */
    u8 padA3;
    u8 fA4[0x47FC];
    void *netStack;                             /* 48A0: lent to the update of the connection */
    u8 camera[0x64];                            /* 48A4 */
};                                              /* 4908 */

enum { NEXT_JOIN = 2, NEXT_CHARACTER = 4, NEXT_TRACK = 5, NEXT_VEHICLE = 6, NEXT_WFC = 7 };

/* the messages; the first byte is the kind and NET_SURE and NET_PASS_ON */
enum {
    NET_KIND_BACK = 7, NET_KIND_TRACK = 0xD, NET_KIND_CHARACTER = 0xE, NET_KIND_VEHICLE = 0xF,
    NET_KIND_FRIEND = 0x16, NET_KIND_ROOM = 0x20, NET_KIND_PLAYER = 0x22, NET_KIND_PICTURE = 0x23
};
#define NET_SURE 0x40                           /* goes over the line that loses nothing */
#define NET_PASS_ON 0x80                        /* the host sends it to the others too */

typedef struct { u8 kind; u8 options[4]; u8 pad05[3]; s32 unused08; s32 game; } RoomMessage;         /* 20: 10 bytes */
typedef struct { u8 kind; u8 pad01[3]; DWCFriendData code; u8 from; u8 pad11[3]; } FriendMessage;       /* 16: 14 bytes */
typedef struct { u8 kind; u8 where; u8 data[16]; } PictureMessage;      /* 23: where is the player, 3 bits, and the part, 5 */

typedef struct { u8 kind; u8 way; } BackMessage;                        /* 7: how the host left the screen */
typedef struct { u8 kind; u8 track, locked, chosen; } TrackMessage;     /* D: chosen when it is the last word */
typedef struct { u8 kind; u8 vehicle, chosen; } VehicleMessage;         /* F */

/* Who sent a message that has come: the queue keeps it behind the bytes. */
static inline s32 messageGetSender(void *message)
{
    return libLowestBitIndex(*(u16 *) ((u8 *) message + 0x1E));
}

typedef struct NetMail { u8 pad[0x452C]; u8 waiting; } NetMail;         /* waiting: we have said that we are ready */

/* what a player has chosen for the race */
typedef struct {
    u8 pad00[0x1C];
    u8 computer;                                /* 1C: the game drives for it */
    u8 pad1D[3];
    s32 team;                                   /* 20 */
    s32 character;                              /* 24 */
    u8 pad28[0x20];
} PlayerChoice;                                 /* 48 */

extern Random gRandom;
extern PlayerChoice gameChoices[8];
extern u8 gLastListTrack;                           /* the track */
extern s32 gNetMode;                          /* the mode of the game that runs it */
extern s32 gVehicle;                          /* the vehicle: 0 the car, 1 the hovercraft, 2 the plane */
extern u8 gInNetGame;                           /* the game was sent over the air */
extern u8 gChooseRacerAgain;
extern u8 gIsDownloaded;                           /* no way back */
extern NetMail *gNet;
#ifndef DS_OWN_OPTIONS                          /* a source that reads more of them declares them itself */
extern u8 gameOptions;                           /* the volume of the music */
#endif
extern s32 gNetGameKind;                          /* the kind of game: 0 a race, 1 a battle, 2 a trophy, 3, 4 */
extern u8 gGameRules[4];                        /* its options */
extern s32 gNetError;                          /* what broke the game with others off */
extern u8 gOverInternet;                           /* it goes over the internet */
extern u8 gHasStrangers;                           /* every player chooses, not the host alone */
extern u32 gFrame;                          /* frames of the menu */
extern u32 gTime;                          /* frames since the start */

/* the session */
void netSessionClose(void);                       /* begin again */
void netSessionReset(void);                       /* leave */
BOOL netSessionIsIdle(void);                       /* nothing goes on */
BOOL netSessionIsHosting(void);                       /* this is the host */
BOOL netSessionIsJoined(void);                       /* this has joined one */
u32 netSessionGetConnected(void);                        /* a bit for each that is connected */
s32 netSessionCountOthers(void);                        /* how many others */
void netSessionGetName(s32 slot, u16 *name);
BOOL netSessionIsConnected(s32 slot);                   /* is he there */
s32 playersGetLocalSlot(void);

/* messages */
void netMessagesPost(NetMail *self, void *message, s32 size, u16 to);
void netBarrierSet(NetMail *self, s32 barrier);         /* a new one that all must reach */
void netBarrierArrive(NetMail *self);              /* we have */
BOOL netBarrierPass(NetMail *self, s32 a);       /* all have */
void netMessagesListen(NetMail *self, s32 kind, void *receive, void *owner);
void netMessagesUnlisten(NetMail *self, s32 kind, void *receive);
void netOptionsCopy(u8 *to, const u8 *from);
void mailMessageInit(u8 *self, u8 kind, BOOL passOn);

void musicStart(s16 song, u8 volume, s32 frames);
void musicStop(s32 frames);
BOOL musicIsOver(void);                       /* the music has faded */

/* the fade of the whole menu */
s32 objSharedScreens(void);
void gameSceneStartWipe(Frontend *self, s32 a, BOOL in, s32 screens, s32 b);
void gameSceneMoveWipe(Frontend *self);
BOOL gameSceneIsWiping(Frontend *self);

/* the base */
#ifdef DS_FRONTSCREEN_H                          /* there they take an MpScreen, the same object */
extern "C++" {
static inline void mpScreenSay(NetScreen *self, s32 text, s32 frames, bool wait) { mpScreenSay((MpScreen *) self, text, frames, wait); }
static inline void mpScreenShowText(NetScreen *self, const u16 *text, s32 frames, bool wait) { mpScreenShowText((MpScreen *) self, text, frames, wait); }
static inline void mpScreenShowBack(NetScreen *self) { mpScreenShowBack((MpScreen *) self); }
static inline void mpScreenHideBack(NetScreen *self) { mpScreenHideBack((MpScreen *) self); }
static inline void mpScreenSetVideo(NetScreen *self, BOOL swapped, BOOL plane0) { mpScreenSetVideo((MpScreen *) self, swapped, plane0); }
static inline void mpScreenLoadBacks(NetScreen *self, s32 flags) { mpScreenLoadBacks((MpScreen *) self, flags); }
}
#else
void mpScreenSay(NetScreen *self, s32 text, s32 frames, bool wait);
void mpScreenShowText(NetScreen *self, const u16 *text, s32 frames, bool wait);
void mpScreenShowBack(NetScreen *self);
void mpScreenHideBack(NetScreen *self);
void mpScreenSetVideo(NetScreen *self, BOOL swapped, BOOL plane0);
void mpScreenLoadBacks(NetScreen *self, s32 flags);
#endif
BOOL mpScreenWantsBack(NetScreen *self);
void mpScreenShowRows(NetScreen *self, s32 mainRow, s32 subRow, s32 mainRow2, s32 subRow2);
void mpScreenStartCountdown(NetScreen *self, s32 seconds);
BOOL mpScreenCountdownIsOver(NetScreen *self);
void mpScreenDrawCountdown(NetScreen *self);
BOOL mpScreenLostPlayers(NetScreen *self);
NetScreen *netScreenDestroy2(NetScreen *self);
s32 mostChosen(s32 *votes, s32 count, s32 max, Random *random);      /* one of the votes, by chance */
s32 fxWrap(s32 value, s32 low, s32 high);        /* brought back to the other end when it runs over */
void gameLeaveNet(void);
void gameClearModes(void);
s32 trackGetFirstVehicle(s32 track);                   /* the first vehicle that may be driven on it */
BOOL trackHasVehicle(s32 track, s32 vehicle);     /* may this one */
void netScreenStart(NetScreen *self, Frontend *menu);
void netScreenMakeCamera(NetScreen *self);
void netScreenUpdate(NetScreen *self);
void netScreenStop(NetScreen *self);
void netScreenSetTitle(NetScreen *self, s32 text, s32 screen);
void netScreenSetBottomText(NetScreen *self, s32 text, s32 screen, s32 down);

/* the panel */
BOOL playersPanelIsComplete(PlayersPanel *self);
void playersPanelShowVehicles(PlayersPanel *self);
void playersPanelSetReady(PlayersPanel *self, s32 slot, BOOL ready);
void playersPanelSetCharacter(PlayersPanel *self, s32 slot, s32 character);
void playersPanelSetY(PlayersPanel *self, s32 y);

static inline void backMessageInit(BackMessage *self, s32 way)
{
    self->kind = NET_KIND_BACK;
    self->kind |= NET_SURE;
    self->way = way;
}

#define GX_GetDispSelect() ((reg_GX_POWCNT & 0x8000) >> 15)
#define GX_GetVisiblePlane() ((reg_GX_DISPCNT & 0x1F00) >> 8)
#define GXS_GetVisiblePlane() ((reg_GXS_DB_DISPCNT & 0x1F00) >> 8)

static inline void menuFadeOutMain(Frontend *menu) { menu->fadePlanes = 0xCD; gameSceneFadeOutMain(menu, 0); }
static inline void menuFadeOutSub(Frontend *menu) { menu->fadePlanes = 0xCD; gameSceneFadeOutSub(menu, 0); }
static inline void menuFadeInMain(Frontend *menu) { menu->fadePlanes = 0xCD; gameSceneFadeInMain(menu, 0); }
static inline void menuFadeInSub(Frontend *menu) { menu->fadePlanes = 0xCD; gameSceneFadeInSub(menu, 0); }

#endif
