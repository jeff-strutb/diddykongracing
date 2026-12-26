/* downloadplay.cpp: the host of a game for consoles without the card. It turns the radio on, looks for the quietest
   channel, then hands the radio to the library that sends the program; each of the seven children is taken in, sent the
   program and started. When the children run, the plain wireless driver goes on with them. */
#include "ds.h"
#include "nitro.h"
#include "wireless.h"

extern "C" {

#define CHILDREN 7

enum { DOWNLOAD_OFF, DOWNLOAD_RADIO, DOWNLOAD_OPEN, DOWNLOAD_HOST, DOWNLOAD_SEND, DOWNLOAD_BOOT, DOWNLOAD_CLOSE,
       DOWNLOAD_RESET, DOWNLOAD_FAILED };
enum { DOWNLOAD_STEP_ON = 1, DOWNLOAD_STEP_MEASURE, DOWNLOAD_STEP_RELEASE };
/* how far a child is */
enum { CHILD_NONE, CHILD_HERE, CHILD_ASKED, CHILD_ACCEPTED, CHILD_SENDING, CHILD_SENT, CHILD_BOOTABLE };
/* what the library tells of a child */
enum { MB_CHILD_CONNECTED = 2, MB_CHILD_GONE, MB_CHILD_SENT = 7, MB_CHILD_BOOTABLE = 9, MB_CHILD_ASKS, MB_CLOSED = 12,
       MB_ERROR, MB_CHILD_WAITS };
/* what a child is answered */
enum { MB_KICK, MB_ACCEPT, MB_SEND, MB_BOOT };

typedef struct { u8 b[6]; } MacAddress;

static inline void macCopy(const u8 *from, u8 *to) {
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
    to[4] = from[4];
    to[5] = from[5];
}

typedef struct {
    MBUserInfo user;                            /* 00 */
    MacAddress mac;                             /* 16 */
    u16 aid;                                    /* 1C */
    u8 connected;                               /* 1E */
    u8 asked;                                   /* 1F */
    u8 accepted;                                /* 20 */
    u8 sending;                                 /* 21 */
    u8 sent;                                    /* 22 */
    u8 bootable;                                /* 23 */
} DownloadChild;                                /* 24 bytes */

struct DownloadWork {
    s32 state;                                  /* 0000 */
    u8 entered;                                 /* 0004: the state is new */
    s32 step;                                   /* 0008 */
    u8 stepEntered;                             /* 000C */
    u8 pad000D[0x13];
    u8 library[0xC000];                         /* 0020 */
    s32 channel;                                /* C020 */
    u8 padC024[4];
    MBUserInfo host;                            /* C028 */
    u8 padC03E[6];
    void *segment;                              /* C044: the program that is sent */
    DownloadChild children[CHILDREN];           /* C048 */
};                                              /* C144 bytes */

/* what the menu of the consoles shows of the program */
typedef struct {
    const char *path;                           /* 00: the program's file, 0 the card's own */
    u16 *title;                                 /* 04 */
    u16 *text;                                  /* 08 */
    const char *icon, *palette;                 /* 0C, 10 */
    u32 group;                                  /* 14 */
    u8 maxPlayers;                              /* 18 */
} DownloadProgram;

/* Download with a getKind of its own, so that its table is not made here; the ROM has it as vtDownload */
typedef struct DownloadDriver : NetDriver {
    virtual s32 getKind();
    DownloadWork *work;
} DownloadDriver;

/* the file defines both itself: the compiler then reads the object and its field through separate pool words */
DownloadDriver gDownload;
extern const char gDownloadIconPath[], gDownloadPalettePath[];
DownloadProgram gDownloadProgram = { NULL, NULL, NULL, gDownloadIconPath, gDownloadPalettePath, GAME_GROUP, 8 };
extern u8 vtDownload[];

extern BOOL netSessionIsIdle(void);
extern void netSessionGetOwnName(u16 *out);
extern u16 *textGet(s32 text, s32 a);
extern u16 letterUpper(u16 letter);
extern void *heapAlloc(u32 size, s32 tag);
extern void *heapAllocAligned(u32 size, s32 align, s32 tag);
extern void heapFree(void *p);

void downloadBootChildren(void);
void downloadStartSteps(void);
void downloadOpen(void);
BOOL downloadLoadProgram(DownloadProgram *program);
void downloadChildChanged(u16 aid, u32 what, void *arg);
s32 downloadGetChildStatus(s32 aid);
void downloadForgetChild(s32 aid);
void downloadDropChild(u16 aid);
void downloadAcceptChild(s32 aid);
void downloadKickChild(u16 aid);
void downloadSendToChild(u16 aid);
void downloadSendToAll(void);
void downloadFail(void);
void downloadSetState(s32 state);
void downloadSetStep(s32 step);

/* @implements main:0200B0CC ds downloadStart */
void downloadStart(s32 maxPlayers) {
    gDownload.work = (DownloadWork *) heapAllocAligned(sizeof(DownloadWork), 0x20, 0x26);
    gDownloadProgram.maxPlayers = maxPlayers;
    netSessionSet(&gDownload);
    downloadSetState(DOWNLOAD_RADIO);
}

/* @implements main:0200B100 ds downloadInit */
Download *downloadInit(Download *self) {
    wirelessInit(self);
    *(void **) self = vtDownload;
    return self;
}

/* @implements main:0200B114 ds downloadGetKind */
s32 downloadGetKind(Download *self) {
    return 2;
}

/* @implements main:0200B118 ds downloadClose */
void downloadClose(Download *self) {
    downloadSetState(DOWNLOAD_CLOSE);
}

/* @implements main:0200B124 ds downloadSend
   the program to all who have asked for it */
void downloadSend(void) {
    downloadSetState(DOWNLOAD_SEND);
}

/* @implements main:0200B130 ds downloadBoot */
void downloadBoot(void) {
    downloadSetState(DOWNLOAD_BOOT);
}

/* @implements main:0200B13C ds downloadIsActive */
BOOL downloadIsActive(Download *self) {
    return gDownload.work != NULL && gDownload.work->state != DOWNLOAD_OFF;
}

/* @implements main:0200B154 ds downloadIsHosting */
BOOL downloadIsHosting(Download *self) {
    return gDownload.work->state == DOWNLOAD_HOST;
}

/* @implements main:0200B16C ds downloadIsJoined */
BOOL downloadIsJoined(Download *self) {
    return FALSE;
}

/* @implements main:0200B170 ds downloadCountSent
   the children who have the whole program */
s32 downloadCountSent(void) {
    s32 count = 0;
    for (s32 aid = 1; aid <= CHILDREN; aid++) {
        if (downloadGetChildStatus(aid) == CHILD_SENT)
            count++;
    }
    return count;
}

/* @implements main:0200B18C ds downloadCountOthers */
s32 downloadCountOthers(Download *self) {
    s32 count = 0;
    for (s32 i = 0; i < CHILDREN; i++) {
        if (gDownload.work->children[i].connected)
            count++;
    }
    return count;
}

/* @implements main:0200B1B4 ds downloadIsConnected */
BOOL downloadIsConnected(Download *self, s32 slot) {
    if (slot == 0 || gDownload.work->children[slot - 1].accepted || gDownload.work->children[slot - 1].sending || gDownload.work->children[slot - 1].sent)
        return TRUE;
    return FALSE;
}

/* @implements main:0200B1F0 ds downloadGetName */
void downloadGetName(Download *self, s32 slot, u16 *out) {
    if (slot == 0) {
        netSessionGetOwnName(out);
    } else {
        MBUserInfo *user = &gDownload.work->children[slot - 1].user;
        s32 i;
        for (i = 0; i < user->nameLength; i++)
            out[i] = user->name[i];
        out[user->nameLength] = 0;
    }
}

/* @implements main:0200B23C ds downloadGetChild */
DownloadChild *downloadGetChild(s32 i) {
    return &gDownload.work->children[i];
}

/* @implements main:0200B254 ds downloadUpdate
   FALSE when it has failed */
BOOL downloadUpdate(Download *self) {
    BOOL entered = gDownload.work->entered;
    gDownload.work->entered = FALSE;
    switch (gDownload.work->state) {
    case DOWNLOAD_OFF:
        break;
    case DOWNLOAD_RADIO:
        if (entered)
            downloadSetStep(DOWNLOAD_STEP_ON);
        downloadStartSteps();
        break;
    case DOWNLOAD_OPEN:
        if (entered)
            downloadOpen();
        break;
    case DOWNLOAD_HOST:
        if (entered) {
            if (MB_StartParent(gDownload.work->channel)) {
                downloadFail();
            } else {
                gDownloadProgram.title = textGet(0x910, 0);
                gDownloadProgram.text = textGet(0x911, 0);
                downloadLoadProgram(&gDownloadProgram);
            }
        }
        break;
    case DOWNLOAD_SEND:
        if (entered)
            downloadSendToAll();
        break;
    case DOWNLOAD_BOOT:
        if (entered)
            downloadBootChildren();
        break;
    case DOWNLOAD_CLOSE:
        if (entered) {
            if (gDownload.work->segment) {
                heapFree(gDownload.work->segment);
                gDownload.work->segment = NULL;
            }
            MB_End();
        }
        break;
    case DOWNLOAD_RESET:
        if (entered && !wirelessIsIdle(self))
            wirelessReset(self);
        if (!wirelessIsActive(self))
            downloadSetState(DOWNLOAD_OFF);
        else
            wirelessUpdate(self);
        break;
    case DOWNLOAD_FAILED:
        return FALSE;
    }
    return TRUE;
}

/* @implements main:0200B35C ds downloadReset */
void downloadReset(Download *self) {
    downloadSetState(DOWNLOAD_RESET);
}

/* @implements main:0200B368 ds downloadBootChildren
   all who have the program start it; with none of them left it has failed */
void downloadBootChildren(void) {
    u16 aid = 1;
    u16 booted = 0;
    for (; aid <= CHILDREN; aid++) {
        if (gDownload.work->children[aid - 1].sent) {
            if (!MB_CommResponseRequest(aid, MB_BOOT))
                downloadDropChild(aid);
            else
                booted |= 1 << aid;
        }
    }
    if (booted == 0)
        downloadFail();
}

/* @implements main:0200B3BC ds downloadStartSteps
   the radio on, the quietest channel found, the radio given back */
void downloadStartSteps(void) {
    BOOL entered = gDownload.work->stepEntered;
    gDownload.work->stepEntered = FALSE;
    switch (gDownload.work->step) {
    case DOWNLOAD_STEP_ON:
        if (entered)
            wirelessStart();
        if (!netSessionIsIdle()) {
            if (!wirelessUpdate(&gDownload))
                downloadFail();
        } else {
            downloadSetStep(DOWNLOAD_STEP_MEASURE);
        }
        break;
    case DOWNLOAD_STEP_MEASURE:
        if (entered)
            wirelessFindChannel();
        if (!wirelessUpdate(&gDownload))
            downloadFail();
        else if (!wirelessIsMeasuring())
            downloadSetStep(DOWNLOAD_STEP_RELEASE);
        break;
    case DOWNLOAD_STEP_RELEASE:
        if (entered) {
            gDownload.work->channel = wirelessGetBestChannel();
            wirelessClose(&gDownload);
        }
        if (wirelessIsActive(&gDownload)) {
            if (!wirelessUpdate(&gDownload))
                downloadFail();
        } else {
            downloadSetState(DOWNLOAD_OPEN);
        }
        break;
    }
}

/* @implements main:0200B470 ds downloadOpen
   the host shows himself with the name and colour of his console */
void downloadOpen(void) {
    OSOwnerInfo owner;

    OS_GetOwnerInfo(&owner);
    gDownload.work->host.favoriteColor = owner.favoriteColor;
    gDownload.work->host.nameLength = owner.nickNameLength;
    gDownload.work->host.playerNo = 0;
    for (s32 i = 0; i < owner.nickNameLength; i++)
        gDownload.work->host.name[i] = letterUpper(owner.nickName[i]);
    DownloadWork *work = gDownload.work;
    MB_Init(work->library, &work->host, GAME_GROUP, wirelessGetGameId() + 1, 1);
    MB_SetParentCommParam(0x100, CHILDREN);
    MB_CommSetParentStateCallback(downloadChildChanged);
    downloadSetState(DOWNLOAD_HOST);
}

/* @implements main:0200B51C ds downloadLoadProgram
   the file of the program, or what the card itself holds, into memory and to the library */
BOOL downloadLoadProgram(DownloadProgram *program) {
    FSFile file;
    FSFile *from;
    BOOL ok = FALSE;

    if (program->path == NULL) {
        from = NULL;
    } else {
        FS_InitFile(&file);
        if (!FS_OpenFile(&file, program->path))
            return ok;
        from = &file;
    }
    u32 size = MB_GetSegmentLength(from);
    if (size != 0) {
        gDownload.work->segment = heapAlloc(size, 0x27);
        if (MB_ReadSegment(from, gDownload.work->segment, size) && MB_RegisterFile(program, gDownload.work->segment))
            ok = TRUE;
        if (!ok)
            heapFree(gDownload.work->segment);
    }
    if (from == &file)
        FS_CloseFile(&file);
    return ok;
}

/* @implements main:0200B5B0 ds downloadChildChanged
   called by the library: what has happened with a child */
void downloadChildChanged(u16 aid, u32 what, void *arg) {
    switch (what) {
    case MB_CHILD_CONNECTED:
        if (gDownload.work->state == DOWNLOAD_HOST) {
            macCopy(((u8 *) arg) + 0xA, gDownload.work->children[aid - 1].mac.b);
            gDownload.work->children[aid - 1].aid = aid;
        }
        break;
    case MB_CHILD_GONE:
        downloadForgetChild(aid);
        break;
    case MB_CHILD_ASKS:
        if (gDownload.work->state != DOWNLOAD_HOST) {
            downloadKickChild(aid);
        } else {
            gDownload.work->children[aid - 1].asked = TRUE;
            gDownload.work->children[aid - 1].connected = TRUE;
            downloadAcceptChild(aid);
            const MBUserInfo *user = MB_CommGetChildUser(aid);
            if (user)
                MI_CpuCopy8(user, &gDownload.work->children[aid - 1].user, sizeof(MBUserInfo));
        }
        break;
    case MB_CHILD_WAITS:
        gDownload.work->children[aid - 1].asked = FALSE;
        gDownload.work->children[aid - 1].accepted = TRUE;
        downloadSendToChild(aid);
        break;
    case MB_CHILD_SENT:
        gDownload.work->children[aid - 1].sending = FALSE;
        gDownload.work->children[aid - 1].sent = TRUE;
        break;
    case MB_CHILD_BOOTABLE:
        gDownload.work->children[aid - 1].sent = FALSE;
        gDownload.work->children[aid - 1].bootable = TRUE;
        break;
    case MB_CLOSED:
        downloadSetState(DOWNLOAD_OFF);
        if (gDownload.work->segment) {
            heapFree(gDownload.work->segment);
            gDownload.work->segment = NULL;
        }
        heapFree(gDownload.work);
        gDownload.work = NULL;
        break;
    case MB_ERROR:
        switch (*(u16 *) arg) {
        case 1:
        case 2:
        case 9:
            downloadFail();
            break;
        case 8:
            break;
        }
        break;
    }
}

/* @implements main:0200B738 ds downloadGetChildStatus
   one of CHILD_ */
s32 downloadGetChildStatus(s32 aid) {
    DownloadChild child;

    OSIntrMode old = OS_DisableInterrupts();
    if (!gDownload.work->children[aid - 1].connected) {
        OS_RestoreInterrupts(old);
        return CHILD_NONE;
    }
    MI_CpuCopy8(&gDownload.work->children[aid - 1], &child, sizeof(child));
    OS_RestoreInterrupts(old);
    if (child.asked)
        return CHILD_ASKED;
    if (child.accepted)
        return CHILD_ACCEPTED;
    if (child.sending)
        return CHILD_SENDING;
    if (child.sent)
        return CHILD_SENT;
    if (child.bootable)
        return CHILD_BOOTABLE;
    return CHILD_HERE;
}

/* @implements main:0200B7C4 ds downloadForgetChild */
void downloadForgetChild(s32 aid) {
    OSIntrMode old = OS_DisableInterrupts();
    gDownload.work->children[aid - 1].connected = FALSE;
    gDownload.work->children[aid - 1].asked = FALSE;
    gDownload.work->children[aid - 1].accepted = FALSE;
    gDownload.work->children[aid - 1].sending = FALSE;
    gDownload.work->children[aid - 1].sent = FALSE;
    gDownload.work->children[aid - 1].bootable = FALSE;
    OS_RestoreInterrupts(old);
}

/* @implements main:0200B818 ds downloadDropChild */
void downloadDropChild(u16 aid) {
    downloadForgetChild(aid);
    MB_DisconnectChild(aid);
}

/* @implements main:0200B828 ds downloadAcceptChild */
void downloadAcceptChild(s32 aid) {
    if (!MB_CommResponseRequest(aid, MB_ACCEPT))
        downloadDropChild(aid);
}

/* @implements main:0200B844 ds downloadKickChild */
void downloadKickChild(u16 aid) {
    if (!MB_CommResponseRequest(aid, MB_KICK)) {
        downloadDropChild(aid);
    } else {
        OSIntrMode old = OS_DisableInterrupts();
        gDownload.work->children[aid - 1].asked = FALSE;
        gDownload.work->children[aid - 1].connected = FALSE;
        OS_RestoreInterrupts(old);
    }
}

/* @implements main:0200B888 ds downloadSendToChild */
void downloadSendToChild(u16 aid) {
    if (!MB_CommResponseRequest(aid, MB_SEND)) {
        downloadDropChild(aid);
    } else {
        OSIntrMode old = OS_DisableInterrupts();
        gDownload.work->children[aid - 1].accepted = FALSE;
        gDownload.work->children[aid - 1].sending = TRUE;
        OS_RestoreInterrupts(old);
    }
}

/* @implements main:0200B8D0 ds downloadSendToAll
   whoever has not asked by now is dropped */
void downloadSendToAll(void) {
    for (s32 aid = 1; aid <= CHILDREN; aid++) {
        if (gDownload.work->children[aid - 1].connected) {
            s32 status = downloadGetChildStatus(aid);
            if (status == CHILD_HERE)
                downloadDropChild(aid);
            else if (status == CHILD_ACCEPTED)
                downloadSendToChild(aid);
        }
    }
}

/* @implements main:0200B918 ds downloadFail */
void downloadFail(void) {
    downloadSetState(DOWNLOAD_FAILED);
}

/* @implements main:0200B924 ds downloadSetState */
void downloadSetState(s32 state) {
    gDownload.work->entered = TRUE;
    gDownload.work->state = state;
}

/* @implements main:0200B938 ds downloadSetStep */
void downloadSetStep(s32 step) {
    gDownload.work->stepEntered = TRUE;
    gDownload.work->step = step;
}

}
