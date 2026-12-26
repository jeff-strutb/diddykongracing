/* netFriends.cpp: the session over the internet, as the table of NetSession has it: it connects, looks for others or opens a room for
   friends, and passes on packets. What stands behind it, the list of friends and what the network library calls back, is in
   internet.cpp. */
#include "ds.h"
#include "nitro.h"
#include "netsession.h"

extern "C" {

#define FRIENDS 32
#define FRIEND_IN_ROOM 6                        /* the library's status of a friend who has opened one */
#define PING_WAIT 160                           /* frames without a packet before an empty one is sent */

enum { INET_OFF, INET_IDLE, INET_CONNECT, INET_DISCONNECT, INET_READY, INET_MATCH, INET_HOST, INET_PLAY, INET_FAILED };
enum { INET_STEP_DIAL, INET_STEP_LOGIN, INET_STEP_FRIENDS, INET_STEP_LOGOUT, INET_STEP_HANG_UP, INET_STEP_PING, INET_STEP_PLAY };

/* A friend; his room is kept as a room of the wireless game is, with the friend's number for its channel. */
typedef struct {
    u8 status;                                  /* 00 */
    u8 pad01[3];
    s32 index;                                  /* 04 */
    void *record;                               /* 08 */
    WMBssDesc room;                             /* 0C: a NetUser in gameInfo.userGameInfo, at 5C */
} InetFriend;                                   /* CC bytes */

typedef struct {
    void *vt;                                   /* 0000: it is a NetSession */
    u8 pad0004[0x1C];
    s32 state;                                  /* 0020 */
    u8 entered;                                 /* 0024: the state is new */
    s32 before;                                 /* 0028: the state it goes back to after an error */
    s32 step;                                   /* 002C */
    u8 stepEntered;                             /* 0030 */
    DWCInetControl line;                        /* 0034 */
    u8 control[0xDEC];                          /* 0040: the library's own */
    void *sent;                                 /* 0E2C */
    void *received;                             /* 0E30 */
    void *left;                                 /* 0E34 */
    s32 ownSlot;                                /* 0E38 */
    u16 connected;                              /* 0E3C: a bit for each player who has said his name */
    u16 matched;                                /* 0E3E: for each who was there when the match was made */
    u16 names[8][11];                           /* 0E40 */
    InetFriend friends[FRIENDS];                /* 0EF0 */
    s32 cursor;                                 /* 2870 */
    s32 asked;                                  /* 2874: the friend whose status is asked for next */
    void *receiveRoom[7];                       /* 2878 */
    void *heap;                                 /* 2894 */
    u32 pingWait;                               /* 2898 */
    s32 pings;                                  /* 289C */
    u32 lastSent[8];                            /* 28A0: when a packet last went to each */
    s32 settings;                               /* 28C0: what DWC_Init says of the settings in the console; 3: new ones */
    s32 packets;                                /* 28C4: sent so far */
    u8 entryClosed;                             /* 28C8 */
    u8 matchMade;                               /* 28C9 */
    u8 friendsChanged;                          /* 28CA */
    s32 connectedAtStart;                       /* 28CC */
    s32 matchValue;                             /* 28D0: only those who ask for the same are matched */
    u8 pad28D4[0xC];
    NetUser own;                                /* 28E0: what friends see of this player */
} Inet;

Inet gInet;                                     /* defined here: the ROM reads its fields as this file's own */
extern u8 vtInet[];
extern u32 gTime;                          /* frames since the start */
extern s32 gameRegion;                          /* the region: 1 Europe */
extern s32 gameLanguage;                          /* the language */
extern DWCUserData gameFriends;
extern DWCFriendData gFriends[FRIENDS];
extern const u16 gNetLineBreak[], gNetBlankLine[], gNetSpace[];

s32 remainderS32(s32 a, s32 b);
void netSessionSet(NetSession *session);
s32 netSessionGetFirst(void);
void netSessionGetOwnName(u16 *out);
BOOL netSessionIsHosting(void);
InetFriend *inetGetFirstFriend(void);
InetFriend *inetGetNextFriend(void);
void inetConnectSteps(void);
void inetDisconnectSteps(void);
void inetPlaySteps(void);
void *inetAlloc(u32 name, u32 size, int align);
void inetFree(u32 name, void *p, u32 size);
void inetFail(void);
void inetSetState(s32 state);
void inetSetStep(s32 step);
void inetSetReceiveRoom(void);
void inetMatched(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void *param);
void inetServerMatched(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void *param);
void inetNewClient(int index, void *param);
int inetEvalPlayer(int index, void *param);
void textCopy(const u16 *from, u16 *to);
s32 textLength(const u16 *text);
void textAppend(const u16 *from, u16 *to, s32 size);
void textFromNumber(s32 number, u16 *out);
u16 *textGet(s32 number, s32 a);
void *heapAllocAligned(u32 size, s32 align, s32 tag);
void heapFree(void *p);
void *heapOpen(s32 a, u32 size);
void heapClose(void *heap);
void heapSetSecond(void *heap);
void DWC_CreateUserData(DWCUserData *user, u32 game);
s32 DWC_GetLinkLevel(void);
void DWC_CloseConnectionHard(u8 slot);

static inline BOOL inetIsOn(void) {
    BOOL on = FALSE;
    do {
        if (gInet.state == INET_OFF)
            break;
        if (gInet.state == INET_IDLE)
            break;
        on = TRUE;
    } while (0);
    return on;
}
static inline BOOL inetIsWell(void) {
    BOOL well = FALSE;
    if (inetIsOn() && gInet.state != INET_FAILED)
        well = TRUE;
    return well;
}
static inline BOOL inetIsPlaying(void) {
    BOOL playing = FALSE;
    do {
        if (gInet.state != INET_PLAY)
            break;
        if (gInet.step != INET_STEP_PLAY)
            break;
        playing = TRUE;
    } while (0);
    return playing;
}
static inline BOOL inetIsMatchingNow(void) { return gInet.state == INET_MATCH; }
#define inetFriendGetUser(f) ((NetUser *) (f)->room.gameInfo.userGameInfo)

/* @implements main:02009ADC ds inetCheckSettings */
void inetCheckSettings(void) {
    void *work = heapAllocAligned(0x700, 0x20, 0x24);
    gInet.settings |= DWC_Init(work);
    heapFree(work);
}

/* The ROM's code from here to inetMatch, but for inetCountOthers, is less optimised than the rest of the game. */
#pragma push
#pragma optimization_level 2
#pragma opt_common_subs off
#pragma opt_propagation off

/* @implements main:02009B04 ds inetStart
   takes a heap of its own and becomes the session under way; FALSE when the settings in the console were made anew */
BOOL inetStart(void) {
    gInet.heap = heapOpen(0, 0x57800);
    heapSetSecond(gInet.heap);
    DWC_SetMemFunc(inetAlloc, inetFree);
    netSessionSet((NetSession *) &gInet);
    for (s32 i = 0; i < 7; i++)
        gInet.receiveRoom[i] = inetAlloc(7, 0x1000, 0x20);
    inetSetState(INET_IDLE);
    return gInet.settings != 3;
}

/* @implements main:02009B74 ds inetGetSettings */
s32 inetGetSettings(void) {
    return gInet.settings;
}

/* @implements main:02009B80 ds inetClearSettings */
void inetClearSettings(void) {
    gInet.settings = 0;
}

/* @implements main:02009B8C ds inetInit */
NetSession *inetInit(NetSession *self) {
    *(void **) self = vtInet;
    gInet.state = INET_OFF;
    return self;
}

/* @implements main:02009BA0 ds inetGetKind */
s32 inetGetKind(NetSession *self) {
    return NET_FRIENDS;
}

/* @implements main:02009BA4 ds inetClose */
void inetClose(NetSession *self) {
    for (s32 i = 0; i < 7; i++)
        inetFree(7, gInet.receiveRoom[i], 0x1000);
    heapClose(gInet.heap);
    heapSetSecond(NULL);
    netSessionSet(NULL);
    inetSetState(INET_OFF);
}

/* @implements main:02009BE8 ds inetKeepLines
   an empty packet to everybody who has had none for a while */
void inetKeepLines(NetSession *self) {
    for (s32 i = 0; i < 8; i++) {
        if (i != self->getOwnSlot() && self->isConnected(i) && gTime - gInet.lastSent[i] > PING_WAIT) {
            u8 message[2];
            message[0] = 0;
            DWC_SendUnreliableBitmap(1 << i, message, sizeof(message));
            gInet.lastSent[i] = gTime;
        }
    }
}

/* @implements main:02009C44 ds inetUpdate
   while it is ready, one friend is asked for in every frame whether he has a room */
BOOL inetUpdate(NetSession *self) {
    u8 entered = gInet.entered;
    gInet.entered = FALSE;
    switch (gInet.state) {
    case INET_OFF:
    case INET_IDLE:
        break;
    case INET_CONNECT:
        if (entered)
            inetSetStep(INET_STEP_DIAL);
        inetConnectSteps();
        break;
    case INET_DISCONNECT:
        if (entered)
            inetSetStep(INET_STEP_LOGOUT);
        inetDisconnectSteps();
        break;
    case INET_READY:
        DWC_ProcessFriendsMatch();
        gInet.asked = remainderS32(gInet.asked + 1, FRIENDS);
        if (DWC_IsValidFriendData(&gFriends[gInet.asked])) {
            gInet.friends[gInet.asked].status = DWC_GetFriendStatus(&gFriends[gInet.asked], NULL);
            if (gInet.friends[gInet.asked].status == FRIEND_IN_ROOM) {
                int size;
                u8 players;
                u8 max;
                DWC_GetFriendStatusDataSC(&gFriends[gInet.asked], &max, &players, inetFriendGetUser(&gInet.friends[gInet.asked]), &size);
                gInet.friends[gInet.asked].room.gameInfo.userGameInfoLength = size;
                gInet.friends[gInet.asked].room.channel = gInet.asked;
                NetUser *user = inetFriendGetUser(&gInet.friends[gInet.asked]);
                user->players = players;
            }
        }
        break;
    case INET_MATCH:
        DWC_ProcessFriendsMatch();
        if (gInet.matchMade) {
            u16 name[12];
            gInet.ownSlot = DWC_GetMyAID();
            gInet.matched = DWC_GetAIDBitmap();
            netSessionGetOwnName(name);
            self->addPlayer(gInet.ownSlot, name);
            if (gInet.ownSlot == 0) {
                inetSetState(INET_HOST);
            } else {
                inetSetState(INET_PLAY);
                inetSetStep(INET_STEP_PING);
            }
            inetSetReceiveRoom();
            gInet.matchMade = FALSE;
        }
        break;
    case INET_HOST:
        inetKeepLines(self);
        if (!gInet.entryClosed)
            libDwcClearConnectBlock();
        DWC_ProcessFriendsMatch();
        break;
    case INET_PLAY:
        inetKeepLines(self);
        DWC_ProcessFriendsMatch();
        inetPlaySteps();
        break;
    case INET_FAILED:
        return FALSE;
    }
    return TRUE;
}

/* @implements main:02009DE4 ds inetReset */
void inetReset(NetSession *self) {
    DWC_CloseAllConnectionsHard();
    libDwcStartReporting();
    gInet.connected = 0;
    gInet.own.max = 0;
    DWC_SetOwnStatusData(&gInet.own, sizeof(gInet.own));
    inetSetState(INET_READY);
}

/* @implements main:02009E14 ds inetConnect */
void inetConnect(void) {
    inetSetState(INET_CONNECT);
}

/* @implements main:02009E20 ds inetDisconnect */
void inetDisconnect(void) {
    inetSetState(INET_DISCONNECT);
}

/* @implements main:02009E2C ds inetIsOnline */
BOOL inetIsOnline(void) {
    BOOL online = FALSE;
    if (inetIsWell() && gInet.state != INET_CONNECT)
        online = TRUE;
    return online;
}

/* @implements main:02009E64 ds inetIsActive */
BOOL inetIsActive(NetSession *self) {
    return gInet.state != INET_OFF;
}

/* @implements main:02009E78 ds inetIsIdle */
BOOL inetIsIdle(NetSession *self) {
    return gInet.state == INET_READY;
}

/* @implements main:02009E8C ds inetIsHosting */
BOOL inetIsHosting(NetSession *self) {
    return gInet.state == INET_HOST;
}

/* @implements main:02009EA0 ds inetIsJoined */
BOOL inetIsJoined(NetSession *self) {
    BOOL joined = FALSE;
    if (inetIsPlaying() && netSessionGetFirst() != self->getOwnSlot())
        joined = TRUE;
    return joined;
}

/* @implements main:02009ED8 ds inetGetOwnSlot */
s32 inetGetOwnSlot(NetSession *self) {
    return gInet.ownSlot;
}

/* @implements main:02009EE4 ds inetGetConnected */
u16 inetGetConnected(NetSession *self) {
    if (inetIsMatchingNow())
        return DWC_GetAIDBitmap();
    return gInet.connected;
}

/* @implements main:02009F10 ds inetIsConnected */
BOOL inetIsConnected(NetSession *self, s32 slot) {
    return (self->getConnected() & (1 << slot)) != 0;
}

#pragma push
#pragma optimization_level 4

/* @implements main:02009F2C ds inetCountOthers */
s32 inetCountOthers(NetSession *self) {
    s32 count = 0;
    for (u16 players = self->getConnected(); players; players >>= 1) {
        if (players & 1)
            count++;
    }
    return count - 1;
}

#pragma pop

/* @implements main:02009F50 ds inetGetName */
void inetGetName(NetSession *self, s32 slot, u16 *out) {
    textCopy(gInet.names[slot], out);
}

/* @implements main:02009F68 ds inetAddPlayer */
void inetAddPlayer(NetSession *self, s32 slot, u16 *name) {
    gInet.connected |= 1 << slot;
    textCopy(name, gInet.names[slot]);
}

/* @implements main:02009F90 ds inetRemovePlayer */
void inetRemovePlayer(NetSession *self, s32 slot) {
    gInet.connected &= ~(1 << slot);
    DWC_CloseConnectionHard(slot);
}

/* @implements main:02009FB0 ds inetSend */
BOOL inetSend(NetSession *self, u32 to, void *data, u32 size, _Bool reliable) {
    s32 others = self->getConnected();
    others = (to & others) & ~(1 << self->getOwnSlot());
    s32 i = 0;
    while (others) {
        if (others & 1) {
            gInet.packets++;
            gInet.lastSent[i] = gTime;
        }
        others >>= 1;
        i++;
    }
    if (reliable)
        return DWC_SendReliableBitmap(DWC_GetAIDBitmap() & to, data, size) != 0;
    return DWC_SendUnreliableBitmap(DWC_GetAIDBitmap() & to, data, size) != 0;
}

/* @implements main:0200A050 ds inetMatch
   looks for so many others who ask for the same value and have the same region, friends only or anybody */
void inetMatch(s32 count, BOOL friends, s32 value) {
    gInet.matchValue = value;
    int region = gameRegion;
    DWC_AddMatchKeyString(0, "game_mtype", "DKR");
    DWC_AddMatchKeyInt(0, "customValue", &gInet.matchValue);
    DWC_AddMatchKeyInt(0, "region", &region);
    libDwcStartReporting();
    for (s32 i = 0; i < 8; i++)
        gInet.names[i][0] = 0;
    gInet.connected = 0;
    gInet.matched = 0;
    gInet.entryClosed = FALSE;
    gInet.matchMade = FALSE;
    if (!friends) {
        inetSetState(INET_MATCH);
        if (!DWC_ConnectToAnybodyAsync(count, "game_mtype = 'DKR'", inetMatched, NULL, inetEvalPlayer, NULL))
            inetFail();
    } else {
        inetSetState(INET_MATCH);
        if (!DWC_ConnectToFriendsAsync(NULL, 0, count, TRUE, inetMatched, NULL, inetEvalPlayer, NULL))
            inetFail();
    }
}


#pragma pop

/* @implements main:0200A134 ds inetIsMatchingAny */
BOOL inetIsMatchingAny(void) {
    return gInet.state == INET_MATCH;
}

/* @implements main:0200A148 ds inetIsMatchComplete
   everybody who was matched has said his name */
BOOL inetIsMatchComplete(void) {
    BOOL complete = FALSE;
    if (gInet.matched && gInet.matched == gInet.connected)
        complete = TRUE;
    return complete;
}

/* @implements main:0200A160 ds inetCancelMatch */
BOOL inetCancelMatch(void) {
    if (!libDwcCanCancelMatching())
        return FALSE;
    libDwcCancelMatching();
    inetSetState(INET_READY);
    return TRUE;
}

#pragma push
#pragma opt_common_subs off

/* @implements main:0200A17C ds inetOpen
   a room for friends */
void inetOpen(NetSession *self, NetUser *user) {
    u16 name[12];
    gInet.own = *user;
    gInet.own.players = 1;
    gInet.own.closed = 0;
    DWC_SetOwnStatusData(&gInet.own, sizeof(gInet.own));
    DWC_SetupGameServer(gInet.own.max, inetServerMatched, NULL, inetNewClient, NULL);
    gInet.ownSlot = DWC_GetMyAID();
    gInet.connected = 0;
    gInet.entryClosed = FALSE;
    netSessionGetOwnName(name);
    self->addPlayer(gInet.ownSlot, name);
    inetSetState(INET_HOST);
}

/* @implements main:0200A244 ds inetJoin */
void inetJoin(NetSession *self, WMBssDesc *room) {
    gInet.connected = 0;
    gInet.entryClosed = FALSE;
    gInet.pings = 0;
    DWC_ConnectToGameServerAsync(room->channel, inetServerMatched, NULL, inetNewClient, NULL);
}

/* @implements main:0200A278 ds inetCloseEntry
   friends see the room as closed */
void inetCloseEntry(NetSession *self) {
    if (gInet.own.closed != 1) {
        gInet.own.closed = 1;
        DWC_SetOwnStatusData(&gInet.own, sizeof(gInet.own));
        BOOL closed = TRUE;
        DWC_SetMatchingOption(1, &closed, sizeof(closed));
        gInet.entryClosed = TRUE;
        gInet.connectedAtStart = self->getConnected();
    }
}

#pragma pop

/* @implements main:0200A2C8 ds inetWriteErrorText
   some texts get a second one: in English where to find help, by the region */
u16 *inetWriteErrorText(s32 text, u16 *out, s32 size) {
    switch (text) {
    case 0xC83:
    case 0xC84:
    case 0xC86:
    case 0xC87:
    case 0xC88:
    case 0xC89:
    case 0xC8A:
    case 0xC8B:
    case 0xC8C:
    case 0xCCA:
        textCopy(textGet(text, 0), out);
        if (gameLanguage == 0) {
            textAppend(gNetLineBreak, out, size);
            textAppend(textGet(gameRegion == 1 ? 0xC9B : 0xC9A, 0), out, size);
        }
        break;
    case 0x86F:
    case 0xC85:
    case 0xC8D:
    case 0xC8E:
    case 0xC8F:
    case 0xC90:
    case 0xC91:
    case 0xC92:
    case 0xC93:
    case 0xC94:
    case 0xC95:
    case 0xC97:
    case 0xD26:
    case 0x1434:
    case 0x14FB:
        textCopy(textGet(text, 0), out);
        break;
    }
    return out;
}

int inetGetError(int *code, int *type);

/* @implements main:0200A3A8 ds inetGetErrorText
   what is to be shown for the last error, with its number; NULL when there is none */
u16 *inetGetErrorText(u16 *out, s32 size) {
    int code;
    int type;
    s32 text;
    int error = inetGetError(&code, &type);
    if (type == 0)
        return NULL;
    code = -code;
    if (code == 20100 || (code >= 20102 && code <= 20107) || code == 20109 || (code >= 20111 && code <= 20999)
        || (code >= 52004 && code <= 52098) || (code >= 52104 && code <= 52198) || (code >= 52204 && code <= 52298)
        || (code >= 52300 && code <= 52399) || (code >= 53000 && code <= 53099) || (code >= 53100 && code <= 53199)
        || (code >= 53200 && code <= 53299) || (code >= 60000 && code <= 69999))
        text = 0xC83;
    else if (code == 20108)
        text = 0xC84;
    else if (code == 20110)
        text = 0xC85;
    else if (code == 51099 || (code >= 51100 && code <= 51102) || (code >= 51104 && code <= 51198)
        || (code >= 51300 && code <= 51302) || (code >= 51303 && code <= 51398))
        text = 0xC89;
    else if ((code >= 52000 && code <= 52003) || (code >= 52100 && code <= 52103) || (code >= 52200 && code <= 52203))
        text = 0xC87;
    else if (code == 51103)
        text = 0xC88;
    else if ((code >= 50000 && code <= 50003) || (code >= 50004 && code <= 50098) || code == 50099)
        text = 0xC86;
    else if (code == 20101 || (code >= 23000 && code <= 23999))
        text = 0xC8A;
    else if (code >= 51200 && code <= 51299)
        text = 0xC8B;
    else if (code == 0) {
        if (error == 13)
            text = 0xD26;
        else if (error == 11 || error == 12)
            text = 0x86F;
        else if (error == 8)
            text = 0xC97;
        else
            text = 0xCCA;
    } else if (code == 80430)
        text = 0x1434;
    else
        text = 0xCCA;
    inetWriteErrorText(text, out, size);
    if (code >= 10000) {
        textAppend(gNetBlankLine, out, size);
        textAppend(textGet(0xCC9, 0), out, size);
        textAppend(gNetSpace, out, size);
        textFromNumber(code, out + textLength(out));
    }
    return out;
}

/* @implements main:0200A650 ds inetGetError
   the library's last one; a host who never answered counts as one too */
int inetGetError(int *code, int *type) {
    int lastCode;
    int lastType;
    int error = DWC_GetLastErrorEx(&lastCode, &lastType);
    if (gInet.state == INET_FAILED && gInet.pings >= 50) {
        error = 12;
        lastCode = 0;
        lastType = 1;
        gInet.before = INET_READY;
    }
    if (code)
        *code = lastCode;
    if (type)
        *type = lastType;
    return error;
}

/* @implements main:0200A69C ds inetRecover
   goes on after an error as far as it allows: back to the state before, or offline */
int inetRecover(void) {
    int code;
    int type;
    inetGetError(&code, &type);
    DWC_ClearError();
    if (type != 0) {
        if (type == 6)
            inetSetState(INET_DISCONNECT);
        else if (type != 7) {
            if (type == 1)
                inetSetState(gInet.before);
            else
                inetSetState(INET_DISCONNECT);
        }
    }
    return type;
}

/* @implements main:0200A6E0 ds inetMakeUser */
void inetMakeUser(void) {
    DWC_CreateUserData(&gameFriends, 'AWDE');
}

/* @implements main:0200A6F4 ds inetIsLettingIn
   somebody is just coming into the room */
BOOL inetIsLettingIn(void) {
    if (!netSessionIsHosting())
        return FALSE;
    if (libDwcGetMatchState() >= 11 && libDwcGetMatchState() <= 17)
        return TRUE;
    return FALSE;
}

/* @implements main:0200A71C ds inetSetSent */
void inetSetSent(NetSession *self, void *fn) {
    gInet.sent = fn;
}

/* @implements main:0200A728 ds inetSetReceived */
void inetSetReceived(NetSession *self, void *fn) {
    gInet.received = fn;
}

/* @implements main:0200A734 ds inetSetLeft */
void inetSetLeft(NetSession *self, void *fn) {
    gInet.left = fn;
}

/* @implements main:0200A740 ds inetGetStrength */
s32 inetGetStrength(NetSession *self) {
    return DWC_GetLinkLevel();
}

/* @implements main:0200A748 ds inetHasNoProfile */
BOOL inetHasNoProfile(void) {
    return !DWC_CheckHasProfile(&gameFriends);
}

/* @implements main:0200A760 ds inetIsOtherConsole
   the profile was made on another machine */
BOOL inetIsOtherConsole(void) {
    return !DWC_CheckValidConsole(&gameFriends);
}

/* @implements main:0200A778 ds inetCountRooms */
s32 inetCountRooms(NetSession *self) {
    s32 count = 0;
    for (InetFriend *f = inetGetFirstFriend(); f; f = inetGetNextFriend()) {
        NetUser *user = inetFriendGetUser(f);
        if (f->status == FRIEND_IN_ROOM && user->max > 1 && user->max <= 8 && user->players >= 1 && user->players <= user->max)
            count++;
    }
    return count;
}

/* @implements main:0200A7B4 ds inetGetRoom */
WMBssDesc *inetGetRoom(NetSession *self, s32 n) {
    s32 count = 0;
    for (InetFriend *f = inetGetFirstFriend(); f; f = inetGetNextFriend()) {
        NetUser *user = inetFriendGetUser(f);
        if (f->status == FRIEND_IN_ROOM && user->max > 1 && user->max <= 8 && user->players >= 1 && user->players <= user->max) {
            if (count++ == n)
                return &f->room;
        }
    }
    return NULL;
}

/* @implements main:0200A7FC ds inetRoomsDiffer */
BOOL inetRoomsDiffer(NetSession *self, WMBssDesc *a, WMBssDesc *b) {
    return a->channel != b->channel;
}

/* @implements main:0200A80C ds inetIsRoomOpen */
BOOL inetIsRoomOpen(NetSession *self, WMBssDesc *room) {
    return ((NetUser *) room->gameInfo.userGameInfo)->closed == 0;
}

/* @implements main:0200A81C ds inetGetFriendKey */
u64 inetGetFriendKey(void) {
    return DWC_CreateFriendKey(&gameFriends);
}

}
