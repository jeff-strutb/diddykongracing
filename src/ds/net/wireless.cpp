/* wireless.cpp: play between consoles in the same room. One machine opens a game and says in his beacon who he is and
   what is played; the others look through all channels for such beacons and join one.
   The driver has a state, set by the menus, and a step inside it that goes on when the wireless library calls back.
   Every library call leaves its answer in gWireless.error; any answer but the expected one ends in WIRELESS_FAILED. */
#include "ds.h"
#include "nitro.h"
#include "netmessage.h"
#include "wireless.h"

extern "C" {
#pragma opt_common_subs off

#define ROOMS 12
#define PORT 14
#define HOST_SEND_ROOM 0x200
#define GUEST_SEND_ROOM 0x20

enum { WIRELESS_OFF, WIRELESS_POWER_ON, WIRELESS_IDLE, WIRELESS_RESET, WIRELESS_SCAN, WIRELESS_MEASURE, WIRELESS_HOST,
       WIRELESS_JOIN, WIRELESS_END_HOST, WIRELESS_LEAVE, WIRELESS_POWER_OFF, WIRELESS_FAILED };
enum { STEP_INIT = 1, STEP_ENABLE, STEP_POWER_ON, STEP_SCAN_START, STEP_SCAN_FIRST, STEP_SCAN_NEXT, STEP_SCAN_END,
       STEP_MEASURE, STEP_DESCRIBE, STEP_OPEN, STEP_HOSTING, STEP_CONNECT, STEP_TALK, STEP_JOINED, STEP_END_TALK,
       STEP_CLOSE, STEP_DISCONNECT, STEP_POWER_OFF, STEP_DISABLE, STEP_FINISH };

enum { WM_DONE = 0, WM_FOLLOWS = 2 };           /* what a library call answers */
/* the library's news */
enum { WM_NEWS_PARENT_STARTED = 0, WM_NEWS_BEACON_SENT = 2, WM_NEWS_SCAN_STARTED = 3, WM_NEWS_NOBODY = 4, WM_NEWS_FOUND = 5,
       WM_NEWS_CONNECTED = 7, WM_NEWS_BEACON_LOST = 8, WM_NEWS_GONE = 9, WM_NEWS_TALK_STARTED = 10, WM_NEWS_TALK_ENDED = 11,
       WM_NEWS_TALKED = 12, WM_NEWS_ANSWERED = 13, WM_NEWS_RECEIVED = 21, WM_NEWS_SENT_AWAY = 26 };

enum { ENTRY_CLOSED, ENTRY_OPEN };              /* what the beacon says of one more player */

/* what comes with the news, by the call it answers */
typedef struct { u16 call, error; } WmAnswer;
typedef struct { u16 call, error, news; } WmTalkAnswer;
typedef struct { u16 call, error, pad04[2], news; } WmScanAnswer;
typedef struct { u16 call, error, pad04[2], news, aid; } WmJoinAnswer;
typedef struct { u16 call, error, pad04[2], news, pad0A[3], aid, pad12; u16 name[12]; } WmHostAnswer;
typedef struct { u16 call, error, pad04[2], channel, busy; } WmMeasureAnswer;
typedef struct { u16 call, error, pad04[4], to, pad0E[3]; void *data; u16 size; } WmSendAnswer;
typedef struct { u16 call, error, news, pad06[3]; void *data; u16 size, aid; } WmPortAnswer;

typedef struct {
    u32 driver[8];                              /* 0000: the driver object, its table first */
    s32 state;                                  /* 0020: from here on cleared at the start */
    u8 entered;                                 /* 0024: the state is new */
    s32 next;                                   /* 0028: the state after measuring */
    s32 step;                                   /* 002C */
    u8 stepEntered;                             /* 0030 */
    u8 pad0031[0xF];
    u16 sendRoom[0x100];                        /* 0040 */
    u16 receiveRoom[0x220];                     /* 0240 */
    u8 library[0xF00];                          /* 0680 */
    WMParentParam parent;                       /* 1580 */
    WMBssDesc rooms[ROOMS];                     /* 15C0: the games found */
    WMScanParam scan;                           /* 1EC0: what a scan is told */
    u8 pad1ED0[0x10];
    WMBssDesc host;                             /* 1EE0: the game that is joined */
    s32 found;                                  /* 1FA0 */
    s32 scansLeft;                              /* 1FA4 */
    s32 channel;                                /* 1FA8 */
    s32 bestChannel;                            /* 1FAC */
    s32 bestBusy;                               /* 1FB0 */
    s32 allowed;                                /* 1FB4: a bit for each channel */
    s32 gameId;                                 /* 1FB8 */
    s32 ownAid;                                 /* 1FBC */
    u16 connected;                              /* 1FC0: a bit for each player */
    u16 names[8][11];                           /* 1FC2 */
    u8 pad2072[0xE];
    u16 ownName[16];                            /* 2080 */
    GameInfo info;                              /* 20A0: what the beacon says */
    s32 error;                                  /* 20CC */
    void (*sent)(u16 to, void *data, u16 size, BOOL ok);        /* 20D0 */
    void (*received)(u8 aid, void *data, u16 size);             /* 20D4 */
    void (*left)(u8 aid);                       /* 20D8 */
    u8 entryClosed;                             /* 20DC */
    s32 sending;                                /* 20E0 */
    u8 showErrors;                              /* 20E4 */
    BOOL (*filter)(void *info);                 /* 20E8: which games are shown */
} Wireless;                                     /* 20EC bytes */

#define WIRELESS_CLEARED (sizeof(Wireless) - 0x20)      /* from the state to the end */

Wireless gWireless;

/* WMBssDesc as it is copied: the game's own part goes in words */
typedef struct {
    u16 length, rssi;
    u8 bssid[6];
    u16 ssidLength;
    u8 ssid[32];
    u16 capaInfo, rateBasic, rateSupport, beaconPeriod, dtimPeriod, channel, cfpPeriod, cfpMaxDuration;
    u16 gameInfoLength, otherElementCount;
    struct { u32 w[32]; } gameInfo;
} RoomBlock;
extern u8 vtWireless[];
extern u8 gIsDownloaded;

extern BOOL playersAreMany(void);
extern s32 playersGetLocalSlot(void);
extern s32 netSessionGetKind(void);
extern void netSessionReset(void);
extern void netSessionGetOwnName(u16 *out);
extern void netSessionAddPlayer(s32 slot, u16 *name);
extern void netSessionRemovePlayer(s32 slot);
extern s32 netSessionCountRooms(void);
extern BOOL netSessionRoomsDiffer(void *a, void *b);
extern void textCopy(const u16 *from, u16 *to);
extern void radioFailed(BOOL failed);
extern s32 WM_GetLinkLevel(void);

void wirelessHost(GameInfo *info, s32 channel);
s32 wirelessCountOthers(NetDriver *self);
void wirelessOpenPort(void);
void wirelessSent(void *arg);
void wirelessPowerOnSteps(void);
void wirelessEnabled(void *arg);
void wirelessPoweredOn(void *arg);
void wirelessResetDone(void *arg);
void wirelessMeasureSteps(void);
void wirelessHostSteps(void);
BOOL wirelessNextMeasured(void);
void wirelessMeasured(void *arg);
void wirelessDescribed(void *arg);
void wirelessEntryClosed(void *arg);
void wirelessBeaconSet(void *arg);
void wirelessGuestChanged(void *arg);
void wirelessHostTalked(void *arg);
void wirelessEndHostSteps(void);
void wirelessHostTalkEnded(void *arg);
void wirelessHostEnded(void *arg);
void wirelessScanSteps(void);
void wirelessNextScanned(void);
void wirelessKeepRoom(void);
void wirelessScanned(void *arg);
void wirelessScanEnded(void *arg);
void wirelessJoinSteps(void);
void wirelessJoined(void *arg);
void wirelessGuestTalked(void *arg);
void wirelessLeaveSteps(void);
void wirelessGuestTalkEnded(void *arg);
void wirelessLeft(void *arg);
void wirelessPowerOffSteps(void);
void wirelessPoweredOff(void *arg);
void wirelessDisabled(void *arg);
BOOL wirelessKnowsRoom(WMBssDesc *room);
void wirelessFail(void);
void wirelessSetState(s32 state);
void wirelessSetNext(s32 state);
void wirelessSetStep(s32 step);
void wirelessPortNews(void *arg);

static inline BOOL wirelessScans(void) { return gWireless.state == WIRELESS_SCAN; }

/* the beacon tells how many are in, and whether one more may come */
static inline void wirelessTellPlayers(NetDriver *self) {
    gWireless.info.players = self->countOthers() + 1;
    WM_SetGameInfo(wirelessBeaconSet, (u16 *) &gWireless.info, sizeof(GameInfo), gWireless.parent.ggid, gWireless.gameId,
                   gWireless.entryClosed ? ENTRY_CLOSED : ENTRY_OPEN);
}

/* @implements main:0200B94C ds wirelessStart */
void wirelessStart(void) {
    if (!netSessionGetKind())
        netSessionSet(&gWireless);
    MI_CpuFill8(&gWireless.state, 0, WIRELESS_CLEARED);
    gWireless.channel = 1;
    gWireless.parent.ggid = GAME_GROUP;
    gWireless.gameId = WM_GetNextTgid();
    wirelessSetState(WIRELESS_POWER_ON);
}

/* @implements main:0200B99C ds wirelessGetGameId */
s32 wirelessGetGameId(void) {
    return gWireless.gameId;
}

/* @implements main:0200B9A8 ds wirelessInit */
NetDriver *wirelessInit(NetDriver *self) {
    *(void **) self = vtWireless;
    gWireless.state = WIRELESS_OFF;
    return self;
}

/* @implements main:0200B9BC ds wirelessInit2 */
NetDriver *wirelessInit2(NetDriver *self) {
    *(void **) self = vtWireless;
    gWireless.state = WIRELESS_OFF;
    return self;
}

/* @implements main:0200B9D0 ds wirelessGetKind */
s32 wirelessGetKind(NetDriver *self) {
    return 1;
}

/* @implements main:0200B9D4 ds wirelessClose */
void wirelessClose(NetDriver *self) {
    wirelessSetState(WIRELESS_POWER_OFF);
}

/* @implements main:0200B9E0 ds wirelessOpen
   a game on the quietest channel */
void wirelessOpen(NetDriver *self, GameInfo *info) {
    wirelessHost(info, -1);
}

/* @implements main:0200B9F0 ds wirelessHost
   channel -1: the quietest is looked for first */
void wirelessHost(GameInfo *info, s32 channel) {
    gWireless.info = *info;
    gWireless.info.players = 1;
    gWireless.entryClosed = FALSE;
    wirelessOpenPort();
    if (channel == -1) {
        wirelessSetState(WIRELESS_MEASURE);
        wirelessSetNext(WIRELESS_HOST);
    } else {
        gWireless.channel = channel;
        gWireless.bestChannel = channel;
        wirelessSetState(WIRELESS_HOST);
    }
}

/* @implements main:0200BA88 ds wirelessJoin */
void wirelessJoin(NetDriver *self, WMBssDesc *room) {
    wirelessOpenPort();
    *(RoomBlock *) &gWireless.host = *(RoomBlock *) room;
    wirelessSetState(WIRELESS_JOIN);
}

/* @implements main:0200BB20 ds wirelessFindChannel */
void wirelessFindChannel(void) {
    wirelessSetState(WIRELESS_MEASURE);
    wirelessSetNext(WIRELESS_IDLE);
}

/* @implements main:0200BB30 ds wirelessScan
   looks for games; the filter says which of them count */
void wirelessScan(BOOL (*filter)(void *info)) {
    gWireless.filter = filter;
    wirelessSetState(WIRELESS_SCAN);
}

/* @implements main:0200BB44 ds wirelessCountRooms */
s32 wirelessCountRooms(NetDriver *self) {
    return gWireless.found;
}

/* @implements main:0200BB50 ds wirelessGetRoom */
WMBssDesc *wirelessGetRoom(NetDriver *self, s32 i) {
    return &gWireless.rooms[i];
}

/* @implements main:0200BB60 ds wirelessIsConnected */
BOOL wirelessIsConnected(NetDriver *self, s32 slot) {
    return (gWireless.connected & (1 << slot)) != 0;
}

/* @implements main:0200BB78 ds wirelessGetName */
void wirelessGetName(NetDriver *self, s32 slot, u16 *out) {
    textCopy(gWireless.names[slot], out);
}

/* @implements main:0200BB90 ds wirelessAddPlayer */
void wirelessAddPlayer(NetDriver *self, s32 slot, u16 *name) {
    gWireless.connected |= 1 << slot;
    textCopy(name, gWireless.names[slot]);
    if (self->isHosting() && !gWireless.entryClosed)
        wirelessTellPlayers(self);
}

/* @implements main:0200BC1C ds wirelessRemovePlayer */
void wirelessRemovePlayer(NetDriver *self, s32 slot) {
    gWireless.connected &= ~(1 << slot);
    if (self->isHosting())
        wirelessTellPlayers(self);
}

#pragma optimization_level 2
#pragma opt_common_subs off

/* @implements main:0200BC90 ds wirelessCountOthers
   all who are in but the host */
s32 wirelessCountOthers(NetDriver *self) {
    s32 count = 0;
    u16 who = gWireless.connected & 0xFFFE;
    while (who != 0) {
        if (who & 1)
            count++;
        who >>= 1;
    }
    return count;
}

/* @implements main:0200BCBC ds wirelessGetBestChannel */
s32 wirelessGetBestChannel(void) {
    return gWireless.bestChannel;
}

/* @implements main:0200BCC8 ds wirelessIsActive */
BOOL wirelessIsActive(NetDriver *self) {
    return gWireless.state != WIRELESS_OFF;
}

/* @implements main:0200BCDC ds wirelessIsIdle */
BOOL wirelessIsIdle(NetDriver *self) {
    return gWireless.state == WIRELESS_IDLE;
}

/* @implements main:0200BCF0 ds wirelessIsScanning */
BOOL wirelessIsScanning(void) {
    return gWireless.state == WIRELESS_SCAN;
}

/* @implements main:0200BD04 ds wirelessIsHosting */
BOOL wirelessIsHosting(NetDriver *self) {
    BOOL is = FALSE;
    do {
        if (gWireless.state != WIRELESS_HOST)
            break;
        if (gWireless.step != STEP_HOSTING)
            break;
        is = TRUE;
    } while (0);
    return is;
}

/* @implements main:0200BD1C ds wirelessIsJoined */
BOOL wirelessIsJoined(NetDriver *self) {
    BOOL is = FALSE;
    do {
        if (gWireless.state != WIRELESS_JOIN)
            break;
        if (gWireless.step != STEP_JOINED)
            break;
        is = TRUE;
    } while (0);
    return is;
}

/* @implements main:0200BD34 ds wirelessIsMeasuring */
BOOL wirelessIsMeasuring(void) {
    return gWireless.state == WIRELESS_MEASURE;
}

/* @implements main:0200BD48 ds wirelessGetOwnSlot */
s32 wirelessGetOwnSlot(NetDriver *self) {
    return gWireless.ownAid;
}

/* @implements main:0200BD54 ds wirelessGetConnected
   a bit for each player */
u16 wirelessGetConnected(NetDriver *self) {
    return gWireless.connected;
}

/* @implements main:0200BD60 ds wirelessReset
   out of any game, ready for the next */
void wirelessReset(NetDriver *self) {
    wirelessSetState(WIRELESS_RESET);
    gWireless.connected = 0;
}

/* @implements main:0200BD74 ds wirelessCloseEntry
   nobody more comes in */
void wirelessCloseEntry(NetDriver *self) {
    s32 error;
    error = WM_SetEntry(wirelessEntryClosed, FALSE);
    gWireless.error = error;
    if (error != WM_FOLLOWS)
        wirelessFail();
    gWireless.entryClosed = TRUE;
}

/* @implements main:0200BDA0 ds wirelessIsRoomOpen
   may this game be joined? */
BOOL wirelessIsRoomOpen(NetDriver *self, WMBssDesc *room) {
    if ((room->gameInfo.attribute & 3) != 1)
        return FALSE;
    return wirelessKnowsRoom(room);
}

/* @implements main:0200BDBC ds wirelessOpenPort */
void wirelessOpenPort(void) {
    s32 error;
    error = WM_SetPortCallback(PORT, wirelessPortNews, NULL);
    gWireless.error = error;
    if (error != WM_DONE)
        wirelessFail();
}

/* @implements main:0200BDE0 ds wirelessSend
   the last argument is not looked at: this line loses nothing */
BOOL wirelessSend(NetDriver *self, u32 to, void *data, u32 size, BOOL reliable) {
    if (WM_SetMPDataToPortEx(wirelessSent, NULL, (u16 *) data, size, to, PORT, 0) != WM_FOLLOWS)
        return FALSE;
    gWireless.sending++;
    return TRUE;
}

/* @implements main:0200BE1C ds wirelessSent */
void wirelessSent(void *arg) {
    WmSendAnswer *answer = (WmSendAnswer *) arg;
    s32 error = answer->error;
    if (gWireless.sent)
        gWireless.sent(answer->to, answer->data, answer->size, error == WM_DONE);
}

/* @implements main:0200BE48 ds wirelessSetSent
   what is called when a packet is out */
void wirelessSetSent(NetDriver *self, void (*sent)(u16 to, void *data, u16 size, BOOL ok)) {
    gWireless.sent = sent;
}

/* @implements main:0200BE54 ds wirelessSetReceived */
void wirelessSetReceived(NetDriver *self, void (*received)(u8 aid, void *data, u16 size)) {
    gWireless.received = received;
}

/* @implements main:0200BE60 ds wirelessSetLeft */
void wirelessSetLeft(NetDriver *self, void (*left)(u8 aid)) {
    gWireless.left = left;
}

/* @implements main:0200BE6C ds wirelessGetStrength
   how good the line is: 0 to 3 */
s32 wirelessGetStrength(NetDriver *self) {
    return WM_GetLinkLevel();
}

/* @implements main:0200BE74 ds wirelessShowErrors
   whether a reset shows the screen that says the line is lost */
void wirelessShowErrors(BOOL on) {
    gWireless.showErrors = on;
}

/* @implements main:0200BE80 ds wirelessUpdate
   FALSE when it has failed */
BOOL wirelessUpdate(NetDriver *self) {
    s32 error;
    BOOL entered = gWireless.entered;
    gWireless.entered = FALSE;
    switch (gWireless.state) {
    case WIRELESS_POWER_ON:
        if (entered)
            wirelessSetStep(STEP_INIT);
        wirelessPowerOnSteps();
        break;
    case WIRELESS_IDLE:
        break;
    case WIRELESS_RESET:
        if (entered) {
            if (gIsDownloaded && gWireless.showErrors)
                radioFailed(FALSE);
            error = WM_Reset(wirelessResetDone);
            gWireless.error = error;
            if (error != WM_FOLLOWS && error != WM_DONE)
                wirelessFail();
        }
        break;
    case WIRELESS_SCAN:
        if (entered)
            wirelessSetStep(STEP_SCAN_START);
        wirelessScanSteps();
        break;
    case WIRELESS_MEASURE:
        if (entered) {
            gWireless.channel = 1;
            gWireless.bestChannel = -1;
            wirelessSetStep(STEP_MEASURE);
        }
        wirelessMeasureSteps();
        break;
    case WIRELESS_HOST:
        if (entered)
            wirelessSetStep(STEP_DESCRIBE);
        wirelessHostSteps();
        break;
    case WIRELESS_JOIN:
        if (entered)
            wirelessSetStep(STEP_CONNECT);
        wirelessJoinSteps();
        break;
    case WIRELESS_END_HOST:
        if (entered)
            wirelessSetStep(STEP_END_TALK);
        wirelessEndHostSteps();
        break;
    case WIRELESS_LEAVE:
        if (entered)
            wirelessSetStep(STEP_END_TALK);
        wirelessLeaveSteps();
        break;
    case WIRELESS_POWER_OFF:
        if (entered)
            wirelessSetStep(STEP_POWER_OFF);
        wirelessPowerOffSteps();
        break;
    case WIRELESS_FAILED:
        if (gIsDownloaded)
            radioFailed(TRUE);
        return FALSE;
    }
    return TRUE;
}

/* @implements main:0200BFA4 ds wirelessPowerOnSteps */
void wirelessPowerOnSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    if (entered) {
        switch (gWireless.step) {
        case STEP_INIT:
            error = WM_Init(gWireless.library, 1);
            gWireless.error = error;
            if (error != WM_DONE)
                wirelessFail();
            else
                wirelessSetStep(STEP_ENABLE);
            break;
        case STEP_ENABLE:
            error = WM_Enable(wirelessEnabled);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
            break;
        case STEP_POWER_ON:
            error = WM_PowerOn(wirelessPoweredOn);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
            break;
        }
    }
}

/* @implements main:0200C024 ds wirelessEnabled
   goes on even after an error, so that the failed state keeps the next step */
void wirelessEnabled(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    }
    wirelessSetStep(STEP_POWER_ON);
}

/* @implements main:0200C040 ds wirelessPoweredOn
   an error is forgotten at once: the idle state is set after it */
void wirelessPoweredOn(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    }
    wirelessSetState(WIRELESS_IDLE);
}

/* @implements main:0200C05C ds wirelessResetDone */
void wirelessResetDone(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetState(WIRELESS_IDLE);
    }
}

/* @implements main:0200C07C ds wirelessMeasureSteps
   one channel after the other; when all are through, the quietest is taken */
void wirelessMeasureSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_MEASURE:
        if (entered) {
            if (wirelessNextMeasured()) {
                gWireless.channel = gWireless.bestChannel;
                wirelessSetState(gWireless.next);
            } else {
                error = WM_MeasureChannel(wirelessMeasured, 3, 17, gWireless.channel, 30);
                gWireless.error = error;
                if (error != WM_FOLLOWS)
                    wirelessFail();
            }
        }
        break;
    }
}

/* @implements main:0200C0E4 ds wirelessHostSteps */
void wirelessHostSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_DESCRIBE:
        if (entered) {
            gWireless.gameId++;
            gWireless.ownAid = 0;
            netSessionGetOwnName(gWireless.ownName);
            gWireless.parent.tgid = gWireless.gameId;
            gWireless.parent.channel = gWireless.channel;
            gWireless.parent.beaconPeriod = WM_GetDispersionBeaconPeriod();
            gWireless.parent.parentMaxSize = 0x1E0;
            gWireless.parent.childMaxSize = 0x18;
            gWireless.parent.maxEntry = gWireless.info.maxPlayers - 1;
            gWireless.parent.CS_Flag = 0;
            gWireless.parent.multiBootFlag = 0;
            gWireless.parent.entryFlag = 1;
            gWireless.parent.KS_Flag = 0;
            gWireless.parent.userGameInfo = (u16 *) &gWireless.info;
            gWireless.parent.userGameInfoLength = sizeof(GameInfo);
            error = WM_SetParentParameter(wirelessDescribed, &gWireless.parent);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_OPEN:
        if (entered) {
            u16 name[11];

            error = WM_StartParent(wirelessGuestChanged);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
            netSessionGetOwnName(name);
            netSessionAddPlayer(0, name);
        }
        break;
    case STEP_HOSTING:
        break;
    case STEP_TALK:
        if (entered) {
            error = WM_StartMP(wirelessHostTalked, gWireless.receiveRoom, 0x240, gWireless.sendRoom, HOST_SEND_ROOM, 1);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    }
}

/* @implements main:0200C200 ds wirelessNextMeasured
   on to the next channel that may be used here; TRUE when there is none, or the radio is of no use */
BOOL wirelessNextMeasured(void) {
    s32 allowed = WM_GetAllowedChannel();
    if (allowed == 0x8000) {
        wirelessFail();
        return TRUE;
    }
    if (allowed == 0) {
        wirelessFail();
        return TRUE;
    }
    while (gWireless.channel < 15) {
        gWireless.channel++;
        if ((1 << (gWireless.channel - 1)) & allowed)
            return FALSE;
    }
    return TRUE;
}

/* @implements main:0200C24C ds wirelessMeasured */
void wirelessMeasured(void *arg) {
    WmMeasureAnswer *answer = (WmMeasureAnswer *) arg;
    s32 error = answer->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        if (gWireless.bestChannel == -1 || gWireless.bestBusy > answer->busy) {
            gWireless.bestChannel = gWireless.channel;
            gWireless.bestBusy = answer->busy;
        }
        gWireless.channel++;
        wirelessSetStep(STEP_MEASURE);
    }
}

/* @implements main:0200C294 ds wirelessDescribed */
void wirelessDescribed(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetStep(STEP_OPEN);
    }
}

/* @implements main:0200C2B4 ds wirelessEntryClosed */
void wirelessEntryClosed(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    }
}

/* @implements main:0200C2CC ds wirelessBeaconSet */
void wirelessBeaconSet(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    }
}

/* @implements main:0200C2E4 ds wirelessGuestChanged
   somebody has come to the host's game, or has gone */
void wirelessGuestChanged(void *arg) {
    WmHostAnswer *answer = (WmHostAnswer *) arg;
    s32 error = answer->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
        return;
    }
    switch (answer->news) {
    case WM_NEWS_CONNECTED:
        netSessionAddPlayer(answer->aid, answer->name);
        break;
    case WM_NEWS_GONE:
        netSessionRemovePlayer(answer->aid);
        break;
    case WM_NEWS_PARENT_STARTED:
        wirelessSetStep(STEP_TALK);
        break;
    case WM_NEWS_BEACON_SENT:
        break;
    case WM_NEWS_SENT_AWAY:
        break;
    }
}

/* @implements main:0200C338 ds wirelessHostTalked */
void wirelessHostTalked(void *arg) {
    WmTalkAnswer *answer = (WmTalkAnswer *) arg;
    s32 error = answer->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
        return;
    }
    switch (answer->news) {
    case WM_NEWS_TALK_STARTED:
        wirelessSetStep(STEP_HOSTING);
        break;
    case WM_NEWS_TALK_ENDED:
    case WM_NEWS_TALKED:
    case WM_NEWS_ANSWERED:
        break;
    }
}

/* @implements main:0200C374 ds wirelessEndHostSteps */
void wirelessEndHostSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_END_TALK:
        if (entered) {
            error = WM_EndMP(wirelessHostTalkEnded);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_CLOSE:
        if (entered) {
            error = WM_EndParent(wirelessHostEnded);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    }
}

/* @implements main:0200C3D0 ds wirelessHostTalkEnded */
void wirelessHostTalkEnded(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetStep(STEP_CLOSE);
    }
}

/* @implements main:0200C3F0 ds wirelessHostEnded */
void wirelessHostEnded(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetState(WIRELESS_IDLE);
    }
}

/* @implements main:0200C410 ds wirelessScanSteps
   every channel is listened to twenty times */
void wirelessScanSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_SCAN_START: {
        gWireless.found = 0;
        gWireless.scan.channel = 1;
        ((u16 *) gWireless.scan.bssid)[2] = 0xFFFF;
        ((u16 *) gWireless.scan.bssid)[1] = 0xFFFF;
        ((u16 *) gWireless.scan.bssid)[0] = 0xFFFF;
        s32 allowed = WM_GetAllowedChannel() & 0x7FFE;
        gWireless.allowed = allowed;
        gWireless.scansLeft = 0;
        while (allowed != 0) {
            gWireless.scansLeft += allowed & 1;
            allowed >>= 1;
        }
        gWireless.scansLeft *= 20;
        wirelessSetStep(STEP_SCAN_FIRST);
        break;
    }
    case STEP_SCAN_FIRST:
        if (entered) {
            wirelessNextScanned();
            error = WM_StartScan(wirelessScanned, &gWireless.scan);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
            gWireless.scansLeft--;
        }
        break;
    case STEP_SCAN_NEXT:
        if (entered) {
            if (gWireless.scansLeft != 0) {
                wirelessNextScanned();
                error = WM_StartScan(wirelessScanned, &gWireless.scan);
                gWireless.error = error;
                if (error != WM_FOLLOWS)
                    wirelessFail();
                gWireless.scansLeft--;
            } else {
                wirelessSetStep(STEP_SCAN_END);
            }
        }
        break;
    case STEP_SCAN_END:
        if (entered) {
            error = WM_EndScan(wirelessScanEnded);
            gWireless.error = error;
            if (error != WM_FOLLOWS && error != WM_DONE)
                wirelessFail();
        }
        break;
    }
}

/* @implements main:0200C528 ds wirelessNextScanned
   on to the next allowed channel, round and round; what is heard goes to the first free room */
void wirelessNextScanned(void) {
    if (gWireless.allowed == 0x8000)
        wirelessFail();
    if (gWireless.allowed == 0)
        wirelessFail();
    do {
        gWireless.scan.channel++;
        if (gWireless.scan.channel > 14)
            gWireless.scan.channel = 1;
    } while (!(gWireless.allowed & (1 << (gWireless.scan.channel - 1))));
    gWireless.scan.maxChannelTime = WM_GetDispersionScanPeriod();
    gWireless.scan.scanBuf = &gWireless.rooms[netSessionCountRooms()];
}

/* @implements main:0200C594 ds wirelessKeepRoom
   the game just heard counts unless it is known already */
void wirelessKeepRoom(void) {
    for (s32 i = 0; i < netSessionCountRooms(); i++) {
        if (!netSessionRoomsDiffer(&gWireless.rooms[i], &gWireless.rooms[netSessionCountRooms()]))
            return;
    }
    gWireless.found++;
}

#pragma optimization_level 4
#pragma opt_common_subs off

/* @implements main:0200C5D8 ds wirelessRoomsDiffer */
BOOL wirelessRoomsDiffer(NetDriver *self, WMBssDesc *a, WMBssDesc *b) {
    u8 *x = a->bssid, *y = b->bssid;
    for (s32 i = 0; i < 12; i++) {
        if (*x++ != *y++)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:0200C600 ds wirelessScanned */
void wirelessScanned(void *arg) {
    WmScanAnswer *answer = (WmScanAnswer *) arg;
    if (gWireless.step != STEP_SCAN_END && wirelessScans()) {
        s32 error = answer->error;
        if (error != WM_DONE) {
            gWireless.error = error;
            wirelessFail();
            return;
        }
        switch (answer->news) {
        case WM_NEWS_SCAN_STARTED:
            return;
        case WM_NEWS_NOBODY:
            break;
        case WM_NEWS_FOUND:
            if (wirelessKnowsRoom(&gWireless.rooms[netSessionCountRooms()]))
                wirelessKeepRoom();
            if (netSessionCountRooms() == ROOMS)
                wirelessSetState(WIRELESS_IDLE);
            break;
        }
        wirelessSetStep(STEP_SCAN_NEXT);
    }
}

/* @implements main:0200C674 ds wirelessScanEnded */
void wirelessScanEnded(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetState(WIRELESS_IDLE);
    }
}

/* @implements main:0200C694 ds wirelessJoinSteps
   a guest who is in greets the host */
void wirelessJoinSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_CONNECT:
        if (entered) {
            u16 name[11];

            netSessionGetOwnName(name);
            error = WM_StartConnectEx(wirelessJoined, &gWireless.host, (u8 *) name, TRUE, 0);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_TALK:
        if (entered) {
            error = WM_StartMP(wirelessGuestTalked, gWireless.receiveRoom, 0x440, gWireless.sendRoom, GUEST_SEND_ROOM, 1);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_JOINED:
        if (entered) {
            NetSlotMessage hello;

            s32 slot = playersGetLocalSlot();
            hello.kind = NET_HELLO;
            hello.kind |= NET_SURE;
            hello.slot = slot;
            netMessagesPost(gNet, &hello, sizeof(hello), NET_TO_ALL);
        }
        break;
    }
}

/* @implements main:0200C760 ds wirelessJoined
   a host who does not answer, is full or takes nobody more is not an error */
void wirelessJoined(void *arg) {
    WmJoinAnswer *answer = (WmJoinAnswer *) arg;
    s32 error = answer->error;
    if (error != WM_DONE) {
        if (error == 12) {
            netSessionReset();
        } else if (error == 11) {
            netSessionReset();
        } else if (error == 1) {
            netSessionReset();
        } else {
            gWireless.error = error;
            wirelessFail();
        }
        return;
    }
    switch (answer->news) {
    case WM_NEWS_CONNECTED: {
        u16 name[11];

        gWireless.ownAid = answer->aid;
        netSessionGetOwnName(name);
        netSessionAddPlayer(answer->aid, name);
        netSessionAddPlayer(0, gWireless.host.gameInfo.userGameInfo);
        wirelessSetStep(STEP_TALK);
        break;
    }
    case WM_NEWS_GONE:
        netSessionReset();
        break;
    case WM_NEWS_PARENT_STARTED:
    case WM_NEWS_BEACON_LOST:
    case WM_NEWS_SENT_AWAY:
        break;
    }
}

/* @implements main:0200C808 ds wirelessGuestTalked */
void wirelessGuestTalked(void *arg) {
    WmTalkAnswer *answer = (WmTalkAnswer *) arg;
    s32 error = answer->error;
    if (error != WM_DONE) {
        if (error != 15 && error != 9 && error != 13) {
            gWireless.error = error;
            wirelessFail();
        }
        return;
    }
    switch (answer->news) {
    case WM_NEWS_TALK_STARTED:
        wirelessSetStep(STEP_JOINED);
        break;
    case WM_NEWS_TALK_ENDED:
    case WM_NEWS_TALKED:
    case WM_NEWS_ANSWERED:
        break;
    }
}

/* @implements main:0200C850 ds wirelessLeaveSteps */
void wirelessLeaveSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_END_TALK:
        if (entered) {
            error = WM_EndMP(wirelessGuestTalkEnded);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_DISCONNECT:
        if (entered) {
            error = WM_Disconnect(wirelessLeft, 0);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    }
}

/* @implements main:0200C8AC ds wirelessGuestTalkEnded */
void wirelessGuestTalkEnded(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetStep(STEP_DISCONNECT);
    }
}

/* @implements main:0200C8CC ds wirelessLeft */
void wirelessLeft(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetState(WIRELESS_IDLE);
    }
}

/* @implements main:0200C8EC ds wirelessPowerOffSteps
   when the radio is off the plain driver is no longer the one in use */
void wirelessPowerOffSteps(void) {
    s32 error;
    BOOL entered = gWireless.stepEntered;
    gWireless.stepEntered = FALSE;
    switch (gWireless.step) {
    case STEP_POWER_OFF:
        if (entered) {
            error = WM_PowerOff(wirelessPoweredOff);
            gWireless.error = error;
            if (error != WM_FOLLOWS)
                wirelessFail();
        }
        break;
    case STEP_DISABLE:
        error = WM_Disable(wirelessDisabled);
        gWireless.error = error;
        if (error != WM_FOLLOWS)
            wirelessFail();
        break;
    case STEP_FINISH:
        error = WM_Finish();
        gWireless.error = error;
        if (error != WM_DONE) {
            wirelessFail();
        } else {
            if (netSessionGetKind() == 1)
                netSessionSet(NULL);
            wirelessSetState(WIRELESS_OFF);
        }
        break;
    }
}

/* @implements main:0200C970 ds wirelessPoweredOff */
void wirelessPoweredOff(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetStep(STEP_DISABLE);
    }
}

/* @implements main:0200C990 ds wirelessDisabled */
void wirelessDisabled(void *arg) {
    s32 error = ((WmAnswer *) arg)->error;
    if (error != WM_DONE) {
        gWireless.error = error;
        wirelessFail();
    } else {
        wirelessSetStep(STEP_FINISH);
    }
}

/* @implements main:0200C9B0 ds wirelessKnowsRoom
   is it a game of this kind, and one the filter lets through? */
BOOL wirelessKnowsRoom(WMBssDesc *room) {
    if (room->gameInfo.userGameInfoLength != sizeof(GameInfo) || room->gameInfo.ggid != gWireless.parent.ggid)
        return FALSE;
    if (gWireless.filter)
        return gWireless.filter(room->gameInfo.userGameInfo);
    return TRUE;
}

/* @implements main:0200C9E4 ds wirelessFail */
void wirelessFail(void) {
    wirelessSetState(WIRELESS_FAILED);
}

/* @implements main:0200C9F0 ds wirelessSetState */
void wirelessSetState(s32 state) {
    gWireless.entered = TRUE;
    gWireless.state = state;
}

/* @implements main:0200CA04 ds wirelessSetNext
   the state that follows when the channels are measured */
void wirelessSetNext(s32 state) {
    gWireless.next = state;
}

/* @implements main:0200CA10 ds wirelessSetStep */
void wirelessSetStep(s32 step) {
    gWireless.stepEntered = TRUE;
    gWireless.step = step;
}

/* @implements main:0200CA24 ds wirelessPortNews
   a packet has come, or a player has gone */
void wirelessPortNews(void *arg) {
    WmPortAnswer *answer = (WmPortAnswer *) arg;
    if (playersAreMany() && answer->error == WM_DONE) {
        switch (answer->news) {
        case WM_NEWS_CONNECTED:
            break;
        case WM_NEWS_RECEIVED:
            if (gWireless.received)
                gWireless.received(answer->aid, answer->data, answer->size);
            break;
        case WM_NEWS_GONE:
            if (gWireless.left)
                gWireless.left(answer->aid);
            break;
        }
    }
}

}
