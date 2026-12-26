/* internet.cpp: play over the internet, the part below the driver in the file before it: the list of friends, the steps
   of logging in and out, and what the network library calls back.
   A friend is known by his place in the list, 0 to 31: his key stands in gFriends, his name and the races won and
   lost against him in gFriendNames, whether he is there now in gInet.friends. */
#include "ds.h"
#include "nitro.h"
#include "netmessage.h"

extern "C" {
#pragma opt_common_subs off

#define FRIENDS 32
#define FRIEND_KEY_DIGITS 12
#define PRODUCT 0x2AA6
#define RECEIVE_ROOM 0x1000

/* the states of the driver */
enum { INET_OFF, INET_IDLE, INET_CONNECT, INET_DISCONNECT, INET_READY, INET_MATCH, INET_HOST, INET_PLAY, INET_FAILED };
/* the steps inside a state */
enum { INET_STEP_DIAL, INET_STEP_LOGIN, INET_STEP_FRIENDS, INET_STEP_LOGOUT, INET_STEP_HANG_UP, INET_STEP_PING, INET_STEP_PLAY };
/* what adding a friend came to */
enum { FRIEND_ADDED, FRIEND_INVALID, FRIEND_KNOWN, FRIEND_SELF, FRIEND_LIST_FULL };

typedef struct {
    u16 name[12];                               /* 00 */
    s32 wins[5];                                /* 18 */
    s32 losses[5];                              /* 2C */
} FriendRecord;                                 /* 40 bytes */

typedef struct {
    u8 status;                                  /* 00 */
    u8 unread01;                                /* 01: set to 0xFF and not read */
    s32 index;                                  /* 04 */
    FriendRecord *record;                       /* 08 */
    u8 pad0C[0xC0];
} FriendStatus;                                 /* CC bytes */

typedef struct {
    u8 pad0000[0x20];
    s32 state;                                  /* 0020 */
    u8 entered;                                 /* 0024: the state is new */
    s32 before;                                 /* 0028: the state it came from */
    s32 step;                                   /* 002C */
    u8 stepEntered;                             /* 0030 */
    u8 pad0031[3];
    DWCInetControl line;                        /* 0034 */
    u8 control[0xDF0];                          /* 0040: the library's own */
    void (*received)(u8 aid, void *data, s32 size);     /* 0E30 */
    void (*closed)(s32 aid);                    /* 0E34 */
    s32 ownAid;                                 /* 0E38 */
    u16 connected;                              /* 0E3C: a bit for each player who has said his name */
    u16 matched;                                /* 0E3E: for each who was there when the match was made */
    u16 names[8][11];                           /* 0E40 */
    FriendStatus friends[FRIENDS];              /* 0EF0 */
    s32 cursor;                                 /* 2870: the friend the walk through the list is at */
    s32 asked;                                  /* 2874: the friend whose status is asked for next */
    void *receiveRoom[7];                       /* 2878 */
    void *heap;                                 /* 2894 */
    u32 pingWait;                               /* 2898: a ping at every eighth frame */
    s32 pings;                                  /* 289C */
    u8 pad28A0[0x28];
    u8 entryClosed;                             /* 28C8 */
    u8 matchCancelled;                          /* 28C9 */
    u8 friendsChanged;                          /* 28CA */
    s32 connectedAtStart;                       /* 28CC */
    s32 matchValue;                             /* 28D0: only those who ask for the same are matched */
} Internet;                                     /* 28D4 bytes */

typedef struct { u8 kind; u8 max; s32 time; } MatchOption;

extern Internet gInet;
extern const u8 inetPing;                     /* 0xFF */
extern DWCUserData gameFriends;
extern DWCFriendData gFriends[FRIENDS];
extern FriendRecord gFriendNames[FRIENDS];

extern s32 playersGetLocalSlot(void);
extern void netSessionReset(void);
extern BOOL netSessionIsHosting(void);
extern BOOL netSessionIsJoined(void);
typedef struct { u32 w[3]; } FriendWords;       /* DWCFriendData, copied as one block */

extern void netSessionAddPlayer(s32 slot, u16 *name);
extern void netSessionRemovePlayer(s32 slot);
extern void netSessionGetOwnName(u16 *out);
extern void textCopy(const u16 *from, u16 *to);
extern s32 textLength(const u16 *text);
extern void textFromNumber64(u64 number, u16 *out);
extern void heapFree(void *p);
extern void *heapAllocFromAny(s32 size, s32 align, s32 tag, void **heaps, u32 count);

BOOL inetGetOwnToken(DWCFriendData *out);
s32 inetAddFriend(DWCFriendData *who, u16 *name, s32 *slot);
FriendStatus *inetFindFirstFriend(void);
FriendStatus *inetFindNextFriend(void);
void inetFail(void);
void inetSetState(s32 state);
void inetSetStep(s32 step);
void inetSetReceiveRoom(void);
void inetLoggedIn(int error, int profile, void *param);
void inetConnectionClosed(int error, BOOL isLocal, BOOL isServer, u8 aid, int index, void *param);
void inetFriendsUpdated(int error, BOOL changed, void *param);
void inetSent(int size, u8 aid);
void inetReceived(u8 aid, u8 *data, int size);
void inetTimedOut(u8 aid);
void inetFriendsMet(int index, void *param);

static inline BOOL inetIsOn(void) {
    BOOL is = FALSE;
    do {
        if (gInet.state == INET_OFF)
            break;
        if (gInet.state == INET_IDLE)
            break;
        is = TRUE;
    } while (0);
    return is;
}

static inline BOOL inetIsWell(void) {
    BOOL is = FALSE;
    do {
        if (!inetIsOn())
            break;
        if (gInet.state == INET_FAILED)
            break;
        is = TRUE;
    } while (0);
    return is;
}

static inline BOOL inetIsOnline(void) {
    BOOL is = FALSE;
    do {
        if (!inetIsWell())
            break;
        if (gInet.state == INET_CONNECT)
            break;
        is = TRUE;
    } while (0);
    return is;
}

static inline BOOL inetIsMatching(void) { return gInet.state == INET_MATCH; }

/* @implements main:0200A82C ds inetFormatFriendKey
   the key as twelve digits with noughts before it; FALSE when there is none */
BOOL inetFormatFriendKey(u16 *out, u64 key) {
    if (key != 0) {
        textFromNumber64(key, out);
        s32 length = textLength(out);
        for (s32 i = FRIEND_KEY_DIGITS - 1; i >= 0; i--) {
            if (i < FRIEND_KEY_DIGITS - length)
                out[i] = '0';
            else
                out[i] = out[i - (FRIEND_KEY_DIGITS - length)];
        }
        out[FRIEND_KEY_DIGITS] = 0;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0200A87C ds inetGetOwnToken
   what another machine needs to have this player for a friend */
BOOL inetGetOwnToken(DWCFriendData *out) {
    if (!DWC_CheckUserData(&gameFriends))
        return FALSE;
    DWC_CreateExchangeToken(&gameFriends, out);
    return TRUE;
}

/* @implements main:0200A8A0 ds inetAddFriendByKey */
s32 inetAddFriendByKey(u64 key, u16 *name, s32 *slot) {
    DWCFriendData who;

    if (!DWC_CheckFriendKey(&gameFriends, key))
        return FRIEND_INVALID;
    if (DWC_CreateFriendKey(&gameFriends) == key)
        return FRIEND_SELF;
    DWC_CreateFriendKeyToken(&who, key);
    return inetAddFriend(&who, name, slot);
}

/* @implements main:0200A8F0 ds inetAddFriend
   into the first free place of the list, unless he is in it or it is full */
s32 inetAddFriend(DWCFriendData *who, u16 *name, s32 *slot) {
    DWCFriendData own;

    inetGetOwnToken(&own);
    if (!DWC_IsValidFriendData(who))
        return FRIEND_INVALID;
    if (DWC_GetNumFriend(gFriends, FRIENDS) == FRIENDS)
        return FRIEND_LIST_FULL;
    if (DWC_IsEqualFriendData(who, &own))
        return FRIEND_SELF;
    for (s32 i = 0; i < FRIENDS; i++) {
        if (DWC_IsValidFriendData(&gFriends[i]) && DWC_IsEqualFriendData(who, &gFriends[i]))
            return FRIEND_KNOWN;
    }
    for (s32 i = 0; i < FRIENDS; i++) {
        if (!DWC_IsValidFriendData(&gFriends[i])) {
            *(FriendWords *) &gFriends[i] = *(FriendWords *) who;
            textCopy(name, gFriendNames[i].name);
            if (slot)
                *slot = i;
            return FRIEND_ADDED;
        }
    }
    return FRIEND_LIST_FULL;
}

#pragma optimization_level 2
#pragma opt_common_subs off

/* @implements main:0200A9AC ds inetDeleteFriend
   with the races counted against him; FALSE when the place is free */
BOOL inetDeleteFriend(s32 slot) {
    if (DWC_IsValidFriendData(&gFriends[slot])) {
        DWC_DeleteBuddyFriendData(&gFriends[slot]);
        for (u32 i = 0; i < 5; i++) {
            gFriendNames[slot].losses[i] = 0;
            gFriendNames[slot].wins[i] = 0;
        }
        gFriendNames[slot].name[0] = 0;
        for (s32 i = 0; i < FRIENDS; i++) {
            if (slot == gInet.friends[i].index) {
                gInet.friends[i].index = 0;
                gInet.friends[i].record = NULL;
            }
        }
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0200AA30 ds inetRenameFriend */
BOOL inetRenameFriend(s32 slot, u16 *name) {
    if (DWC_IsValidFriendData(&gFriends[slot])) {
        textCopy(name, gFriendNames[slot].name);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0200AA64 ds inetCountFriends */
s32 inetCountFriends(void) {
    return DWC_GetNumFriend(gFriends, FRIENDS);
}

/* @implements main:0200AA74 ds inetGetFirstFriend
   nothing as long as the line is not up */
FriendStatus *inetGetFirstFriend(void) {
    if (inetIsOnline() == FALSE)
        return NULL;
    else
        return inetFindFirstFriend();
}

/* @implements main:0200AAB8 ds inetFindFirstFriend */
FriendStatus *inetFindFirstFriend(void) {
    for (gInet.cursor = 0; gInet.cursor < FRIENDS; gInet.cursor++) {
        if (DWC_IsValidFriendData(&gFriends[gInet.cursor]))
            return &gInet.friends[gInet.cursor];
    }
    return NULL;
}

/* @implements main:0200AB00 ds inetGetNextFriend
   nothing as long as the line is not up */
FriendStatus *inetGetNextFriend(void) {
    if (inetIsOnline() == FALSE)
        return NULL;
    else
        return inetFindNextFriend();
}

/* @implements main:0200AB44 ds inetGetFriendCursor
   the place in the list of the friend last given out */
s32 inetGetFriendCursor(void) {
    return gInet.cursor;
}

/* @implements main:0200AB50 ds inetFindNextFriend */
FriendStatus *inetFindNextFriend(void) {
    for (gInet.cursor++; gInet.cursor < FRIENDS; gInet.cursor++) {
        if (DWC_IsValidFriendData(&gFriends[gInet.cursor]))
            return &gInet.friends[gInet.cursor];
    }
    return NULL;
}

/* @implements main:0200AB9C ds inetConnectSteps
   the line, the login, then the list of friends at the server */
void inetConnectSteps(void) {
    BOOL entered = gInet.stepEntered;
    gInet.stepEntered = FALSE;
    switch (gInet.step) {
    case INET_STEP_DIAL:
        if (entered) {
            DWC_InitInetEx(&gInet.line, 1, 1, 20);
            DWC_SetAuthServer(2);
            DWC_ConnectInetAsync();
        }
        DWC_ProcessInet();
        if (DWC_CheckInet()) {
            if (DWC_GetInetStatus() == 4)
                inetSetStep(INET_STEP_LOGIN);
            else
                inetFail();
        }
        break;
    case INET_STEP_LOGIN:
        if (entered) {
            u16 name[11];

            DWC_InitFriendsMatch(gInet.control, &gameFriends, PRODUCT, "dkracingds", "VBr5Sm", 0, 0, gFriends, FRIENDS);
            netSessionGetOwnName(name);
            DWC_LoginAsync(name, NULL, inetLoggedIn, NULL);
        }
        DWC_ProcessFriendsMatch();
        break;
    case INET_STEP_FRIENDS:
        if (entered) {
            DWC_SetUserRecvTimeoutCallback(inetTimedOut);
            DWC_SetBuddyFriendCallback(inetFriendsMet, NULL);
            DWC_UpdateServersAsync(NULL, inetFriendsUpdated, NULL, NULL, NULL, NULL, NULL);
        }
        DWC_ProcessFriendsMatch();
        break;
    }
}

/* @implements main:0200AC98 ds inetDisconnectSteps */
void inetDisconnectSteps(void) {
    BOOL entered = gInet.stepEntered;
    gInet.stepEntered = FALSE;
    switch (gInet.step) {
    case INET_STEP_LOGOUT:
        if (entered)
            DWC_ShutdownFriendsMatch();
        inetSetStep(INET_STEP_HANG_UP);
        break;
    case INET_STEP_HANG_UP:
        if (((BOOL (*)(void)) DWC_CleanupInetAsync)())
            inetSetState(INET_IDLE);
        break;
    }
}

/* @implements main:0200ACD8 ds inetPlaySteps
   a guest knocks at the host until he answers, fifty times at most, then says his name */
void inetPlaySteps(void) {
    BOOL entered = gInet.stepEntered;
    gInet.stepEntered = FALSE;
    switch (gInet.step) {
    case INET_STEP_PLAY:
        if (entered) {
            u16 name[11];
            NetNameMessage hello;

            gInet.ownAid = DWC_GetMyAID();
            netSessionGetOwnName(name);
            netSessionAddPlayer(gInet.ownAid, name);
            s32 slot = playersGetLocalSlot();
            hello.kind = NET_NAME;
            hello.kind |= NET_SURE;
            hello.kind |= NET_PASS_ON;
            hello.slot = slot;
            netSessionGetOwnName(hello.name);
            DWC_SendReliableBitmap(1, &hello, sizeof(hello));
        }
        break;
    case INET_STEP_PING:
        if (DWC_GetAIDBitmap() == 0)
            netSessionReset();
        gInet.pingWait = (gInet.pingWait + 1) & 7;
        if (gInet.pingWait == 0) {
            DWC_SendUnreliable(0, &inetPing, 1);
            if (++gInet.pings == 50)
                inetFail();
        }
        break;
    }
}

/* @implements main:0200AD90 ds inetAlloc
   the memory of the network library */
void *inetAlloc(u32 name, u32 size, int align) {
    void *heaps[2] = { NULL, NULL };            /* the second one stays the present heap */

    heaps[0] = gInet.heap;
    return heapAllocFromAny(size, align, 0x24, heaps, 2);
}

/* @implements main:0200ADB8 ds inetFree */
void inetFree(u32 name, void *p, u32 size) {
    heapFree(p);
}

/* @implements main:0200ADC4 ds inetFail */
void inetFail(void) {
    inetSetState(INET_FAILED);
}

/* @implements main:0200ADD0 ds inetSetState */
void inetSetState(s32 state) {
    gInet.before = gInet.state;
    gInet.entered = TRUE;
    gInet.state = state;
}

/* @implements main:0200ADE8 ds inetSetStep */
void inetSetStep(s32 step) {
    gInet.stepEntered = TRUE;
    gInet.step = step;
}

/* @implements main:0200ADFC ds inetSetReceiveRoom
   a buffer for each of the others; one who is silent for eight seconds is gone */
void inetSetReceiveRoom(void) {
    s32 used = 0;
    for (s32 aid = 0; aid < DWC_GetNumConnectionHost(); aid++) {
        if (aid != DWC_GetMyAID()) {
            DWC_SetRecvTimeoutTime(aid, 8000);
            DWC_SetRecvBuffer(aid, gInet.receiveRoom[used], RECEIVE_ROOM);
            used++;
        }
    }
}

/* @implements main:0200AE40 ds inetLoggedIn */
void inetLoggedIn(int error, int profile, void *param) {
    if (error == 0) {
        MatchOption option;

        DWC_SetConnectionClosedCallback(inetConnectionClosed, NULL);
        DWC_SetUserSendCallback(inetSent);
        DWC_SetUserRecvCallback(inetReceived);
        option.kind = 1;
        option.max = 2;
        option.time = 120000;
        DWC_SetMatchingOption(0, &option, sizeof(option));
        inetSetStep(INET_STEP_FRIENDS);
    } else {
        inetFail();
    }
}

/* @implements main:0200AE98 ds inetMatched */
void inetMatched(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void *param) {
    if (inetIsMatching()) {
        if (error == 0) {
            if (cancel)
                return;
            gInet.matchCancelled = TRUE;
        } else {
            inetFail();
        }
    }
}

/* @implements main:0200AECC ds inetConnectionClosed
   a guest whose host is gone leaves the game */
void inetConnectionClosed(int error, BOOL isLocal, BOOL isServer, u8 aid, int index, void *param) {
    s32 who = aid;
    if (error == 0) {
        if (netSessionIsJoined() && who == 0)
            netSessionReset();
        if (gInet.closed)
            gInet.closed(who);
    } else {
        inetFail();
    }
}

/* @implements main:0200AEFC ds inetResetFriends
   nothing is known of any of them */
void inetResetFriends(void) {
    for (s32 i = 0; i < FRIENDS; i++) {
        gInet.friends[i].index = i;
        gInet.friends[i].record = &gFriendNames[i];
        gInet.friends[i].unread01 = 0xFF;
        gInet.friends[i].status = 0;
    }
}

/* @implements main:0200AF40 ds inetFriendsUpdated
   the last step of the way in */
void inetFriendsUpdated(int error, BOOL changed, void *param) {
    if (error == 0) {
        for (s32 i = 0; i < FRIENDS; i++) {
            if (DWC_IsValidFriendData(&gFriends[i])) {
                gInet.friends[i].index = i;
                gInet.friends[i].record = &gFriendNames[i];
                gInet.friends[i].unread01 = 0xFF;
                gInet.friends[i].status = 0;
            }
        }
        inetSetState(INET_READY);
    } else {
        inetFail();
    }
}

#pragma optimization_level 4
#pragma opt_common_subs off

/* @implements main:0200AFA4 ds inetSent */
void inetSent(int size, u8 aid) {
}

/* @implements main:0200AFA8 ds inetReceived
   one byte is a knock: the host gives it back, the guest is in when he hears it */
void inetReceived(u8 aid, u8 *data, int size) {
    if (size == 1) {
        if (netSessionIsHosting() && !gInet.entryClosed)
            DWC_SendUnreliable(aid, &inetPing, 1);
        if (gInet.state == INET_PLAY && gInet.step == INET_STEP_PING)
            inetSetStep(INET_STEP_PLAY);
    } else if (gInet.received) {
        if ((gInet.state == INET_PLAY && gInet.step == INET_STEP_PLAY) || netSessionIsHosting())
            gInet.received(aid, data, size);
    }
}

/* @implements main:0200B020 ds inetServerMatched */
void inetServerMatched(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void *param) {
    if (error == 0) {
        if (!cancel) {
            inetSetReceiveRoom();
            if (self) {
                inetSetState(INET_PLAY);
                inetSetStep(INET_STEP_PING);
            }
        } else if (self) {
            return;
        }
    } else {
        inetFail();
    }
}

/* @implements main:0200B04C ds inetNewClient */
void inetNewClient(int index, void *param) {
}

/* @implements main:0200B050 ds inetEvalPlayer
   how well somebody fits: only one who asks for the same game */
int inetEvalPlayer(int index, void *param) {
    if (gInet.matchValue == DWC_GetMatchIntValue(index, "customValue", -1))
        return 1000;
    return 0;
}

/* @implements main:0200B078 ds inetTimedOut
   somebody has been silent too long: without the host the game is over, of another the rest is told */
void inetTimedOut(u8 aid) {
    s32 who = aid;
    netSessionRemovePlayer(who);
    if (who == 0) {
        netSessionReset();
    } else {
        NetSlotMessage left;

        left.kind = NET_LEFT;
        left.kind |= NET_SURE;
        left.kind |= NET_PASS_ON;
        left.slot = who;
        netMessagesPost(gNet, &left, sizeof(left), NET_TO_ALL);
    }
}

/* @implements main:0200B0C0 ds inetFriendsMet
   the two have each other in their lists now */
void inetFriendsMet(int index, void *param) {
    gInet.friendsChanged = TRUE;
}

}
