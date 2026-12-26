/* netTransfer.cpp: the session that sends a file from the host to all others in the room, a ghost or a whole track. The host offers
   it until everybody has answered, says that it begins, and then sends it piece by piece; each guest finds room for it by its
   kind and is told when it is there. */
#include "ds.h"
#include "nitro.h"
#include "netsession.h"

extern "C" {

enum { TRANSFER_OFF, TRANSFER_IDLE, TRANSFER_OFFER, TRANSFER_START, TRANSFER_SEND, TRANSFER_FAILED };
enum { TRANSFER_KINDS = 10, TRANSFER_PIECE = 0x1E0, TRANSFER_BUFFER = 0x200, TRANSFER_BUFFERS = 16, TRANSFER_PORT = 10 };

/* what goes to and fro before the file: 12 bytes */
typedef struct {
    s32 begins;                                 /* 0: the offer, and the guest's answer; 1: the file follows */
    s32 kind;
    s32 size;
} TransferOffer;

typedef void (*TransferReceived)(s32 kind, s32 size, void *data);
typedef void *(*TransferAllocate)(s32 kind, s32 size);

typedef struct {
    u8 *buffers;                                /* 00: the pieces under way */
    void *session;                              /* 04: the object itself, a NetSession */
    s32 state;                                  /* 08 */
    u8 entered;                                 /* 0C: the state is new */
    s32 kind;                                   /* 10: -1 none */
    u8 *data;                                   /* 14 */
    s32 size;                                   /* 18 */
    s32 done;                                   /* 1C */
    u16 ready;                                  /* 20: a bit for each guest that has answered */
    s32 finished;                               /* 24: files sent or received */
    s32 underWay;                               /* 28: pieces the hardware has not sent yet */
    s32 next;                                   /* 2C: the next buffer */
    TransferReceived received[TRANSFER_KINDS];  /* 30: what is called with a file of each kind, */
    TransferAllocate allocate[TRANSFER_KINDS];  /* 58: and what finds room for it */
} NetTransfer;

typedef struct { u16 call, error, news; u8 pad06[6]; void *data; u16 size, slot; } TransferNews;
typedef struct { u16 call, error; u8 pad04[0x14]; u16 size; } TransferSent;
enum { NEWS_CONNECTED = 7, NEWS_GONE = 9, NEWS_RECEIVED = 21, NEWS_CONNECTED_HOST = 25 };

extern NetTransfer gNetTransfer;
/* the lists of gNetTransfer once more, as netTransferOpen clears them */
extern struct { u8 pad00[0x28]; TransferReceived received[TRANSFER_KINDS]; TransferAllocate allocate[TRANSFER_KINDS]; } gNetTransferLists;
extern NetSession gNetTransferSession;                   /* gNetTransfer.session */
extern NetSession *gSessionBeforeTransfer;                  /* the session before this one */
extern u8 vtNetTransfer[];

NetSession *netSessionGet(void);
void netSessionSet(NetSession *session);
BOOL netSessionIsHosting(void);
BOOL netSessionAreAll(u16 players);
s32 netSessionCountOthers(void);
u16 netSessionGetConnected(void);
NetSession *wirelessInit(NetSession *self);
BOOL wirelessUpdate(NetSession *self);
void *heapAllocAligned(u32 size, s32 align, s32 tag);
void heapFree(void *p);

void netTransferSetState(s32 state);
void netTransferFail(void);
BOOL netTransferSendPiece(void *data, s32 size);
void netTransferNews(void *arg);

/* @implements main:020095F4 ds netTransferOpen
   takes the place of the session under way */
void netTransferOpen(void) {
    gSessionBeforeTransfer = netSessionGet();
    netSessionSet(&gNetTransferSession);
    netTransferSetState(TRANSFER_IDLE);
    gNetTransfer.kind = -1;
    gNetTransfer.data = NULL;
    gNetTransfer.size = 0;
    gNetTransfer.done = 0;
    gNetTransfer.ready = 0;
    gNetTransfer.finished = 0;
    gNetTransfer.underWay = 0;
    gNetTransfer.next = 0;
    for (s32 i = 0; i < TRANSFER_KINDS; i++) {
        gNetTransferLists.received[i] = NULL;
        gNetTransferLists.allocate[i] = NULL;
    }
    WM_SetPortCallback(TRANSFER_PORT, netTransferNews, NULL);
    if (netSessionIsHosting())
        WM_SetMPFrequency(NULL, 0);
    gNetTransfer.buffers = (u8 *) heapAllocAligned(TRANSFER_BUFFERS * TRANSFER_BUFFER, 0x20, 0x24);
}

/* @implements main:02009670 ds netTransferInit */
NetSession *netTransferInit(NetSession *self) {
    wirelessInit(self);
    *(void **) self = vtNetTransfer;
    gNetTransfer.state = TRANSFER_OFF;
    return self;
}

/* @implements main:02009690 ds netTransferGetKind */
s32 netTransferGetKind(NetSession *self) {
    return 3;
}

/* @implements main:02009694 ds netTransferClose
   the session before it goes on */
void netTransferClose(NetSession *self) {
    if (gNetTransfer.state) {
        WM_SetPortCallback(TRANSFER_PORT, NULL, NULL);
        netSessionSet(gSessionBeforeTransfer);
        netTransferSetState(TRANSFER_OFF);
        heapFree(gNetTransfer.buffers);
    }
    if (self->isHosting())
        WM_SetMPFrequency(NULL, 1);
}

/* @implements main:020096E0 ds netTransferIsBusy */
BOOL netTransferIsBusy(void) {
    if (gNetTransfer.state == TRANSFER_OFFER || gNetTransfer.state == TRANSFER_START || gNetTransfer.state == TRANSFER_SEND)
        return TRUE;
    return FALSE;
}

/* @implements main:020096F8 ds netTransferGetSize */
s32 netTransferGetSize(void) {
    return gNetTransfer.size;
}

/* @implements main:02009704 ds netTransferGetDone */
s32 netTransferGetDone(void) {
    return gNetTransfer.done;
}

/* @implements main:02009710 ds netTransferCountFinished */
s32 netTransferCountFinished(void) {
    return gNetTransfer.finished;
}

/* @implements main:0200971C ds netTransferClearFinished */
void netTransferClearFinished(void) {
    gNetTransfer.finished = 0;
}

/* @implements main:02009728 ds netTransferSend
   a file to all others; FALSE while another is under way or nobody is there */
BOOL netTransferSend(void *data, s32 size, s32 kind) {
    if (gNetTransfer.state != TRANSFER_IDLE || netSessionCountOthers() == 0)
        return FALSE;
    gNetTransfer.kind = kind;
    gNetTransfer.data = (u8 *) data;
    gNetTransfer.size = size;
    gNetTransfer.done = 0;
    gNetTransfer.ready = 0;
    netTransferSetState(TRANSFER_OFFER);
    return TRUE;
}

/* @implements main:02009760 ds netTransferUpdate */
BOOL netTransferUpdate(NetSession *self) {
    u8 entered = gNetTransfer.entered;
    gNetTransfer.entered = FALSE;
    wirelessUpdate(&gNetTransferSession);
    switch (gNetTransfer.state) {
    case TRANSFER_OFF:
    case TRANSFER_IDLE:
        break;
    case TRANSFER_OFFER:
        if (self->isHosting()) {
            if (netSessionAreAll(gNetTransfer.ready | (1 << self->getOwnSlot()))) {
                if (gNetTransfer.underWay < TRANSFER_BUFFERS) {
                    TransferOffer offer;
                    offer.begins = TRUE;
                    offer.kind = gNetTransfer.kind;
                    offer.size = gNetTransfer.size;
                    netTransferSendPiece(&offer, sizeof(offer));
                    netTransferSetState(TRANSFER_START);
                }
            } else {
                if (gNetTransfer.underWay < TRANSFER_BUFFERS) {
                    TransferOffer offer;
                    offer.begins = FALSE;
                    offer.kind = gNetTransfer.kind;
                    offer.size = gNetTransfer.size;
                    netTransferSendPiece(&offer, sizeof(offer));
                }
            }
            break;
        }
        if (entered)
            gNetTransfer.data = (u8 *) gNetTransfer.allocate[gNetTransfer.kind](gNetTransfer.kind, gNetTransfer.size);
        if (gNetTransfer.underWay < TRANSFER_BUFFERS) {
            TransferOffer offer;
            offer.begins = FALSE;
            offer.kind = gNetTransfer.kind;
            offer.size = gNetTransfer.size;
            netTransferSendPiece(&offer, sizeof(offer));
        }
        /* and on, in case the file is there already */
    case TRANSFER_SEND:
        if (self->isHosting() && entered) {
            s32 size = gNetTransfer.size - gNetTransfer.done;
            if (size >= TRANSFER_PIECE)
                size = TRANSFER_PIECE;
            netTransferSendPiece(gNetTransfer.data + gNetTransfer.done, size);
        }
        if (gNetTransfer.done == gNetTransfer.size) {
            if (gNetTransfer.received[gNetTransfer.kind])
                gNetTransfer.received[gNetTransfer.kind](gNetTransfer.kind, gNetTransfer.size, gNetTransfer.data);
            gNetTransfer.kind = -1;
            gNetTransfer.data = NULL;
            gNetTransfer.size = 0;
            gNetTransfer.done = 0;
            gNetTransfer.ready = 0;
            gNetTransfer.finished++;
            netTransferSetState(TRANSFER_IDLE);
        }
        break;
    case TRANSFER_START:
        return TRUE;
    case TRANSFER_FAILED:
        return FALSE;
    }
    return TRUE;
}

/* @implements main:020098C0 ds netTransferNews
   what comes in at the port */
void netTransferNews(void *arg) {
    TransferNews *news = (TransferNews *) arg;
    TransferOffer offer;
    if (gNetTransfer.state) {
        if (news->error == 0) {
            switch (news->news) {
            case NEWS_CONNECTED:
                break;
            case NEWS_GONE:
                gNetTransfer.ready &= ~(1 << news->slot);
                break;
            case NEWS_RECEIVED:
                if (netSessionIsHosting()) {
                    if (gNetTransfer.state == TRANSFER_OFFER && news->size == sizeof(offer)) {
                        MI_CpuCopy8(news->data, &offer, news->size);
                        if (offer.begins == FALSE)
                            gNetTransfer.ready |= 1 << news->slot;
                    }
                } else if (gNetTransfer.state == TRANSFER_SEND) {
                    if (gNetTransfer.done + news->size <= gNetTransfer.size) {
                        MI_CpuCopy8(news->data, gNetTransfer.data + gNetTransfer.done, news->size);
                        gNetTransfer.done += news->size;
                    }
                } else if (gNetTransfer.state == TRANSFER_OFFER && news->size == sizeof(offer)) {
                    MI_CpuCopy8(news->data, &offer, news->size);
                    if (offer.begins == TRUE)
                        netTransferSetState(TRANSFER_SEND);
                } else if (gNetTransfer.state == TRANSFER_IDLE && news->size == sizeof(offer)) {
                    MI_CpuCopy8(news->data, &offer, news->size);
                    if (offer.begins == FALSE) {
                        gNetTransfer.kind = offer.kind;
                        gNetTransfer.size = offer.size;
                        netTransferSetState(TRANSFER_OFFER);
                    }
                }
                break;
            case NEWS_CONNECTED_HOST:
                break;
            }
        } else {
            netTransferFail();
        }
    }
}

/* @implements main:020099C4 ds netTransferSent
   a piece is out; the next one follows */
void netTransferSent(void *arg) {
    TransferSent *sent = (TransferSent *) arg;
    gNetTransfer.underWay--;
    if (sent->error == 0) {
        switch (gNetTransfer.state) {
        case TRANSFER_START:
            netTransferSetState(TRANSFER_SEND);
            break;
        case TRANSFER_SEND:
            if (netSessionIsHosting()) {
                if (sent->size != sizeof(TransferOffer) || sent->size == gNetTransfer.size - gNetTransfer.done) {
                    gNetTransfer.done += sent->size;
                    if (gNetTransfer.done < gNetTransfer.size) {
                        s32 size = gNetTransfer.size - gNetTransfer.done;
                        if (size >= TRANSFER_PIECE)
                            size = TRANSFER_PIECE;
                        netTransferSendPiece(gNetTransfer.data + gNetTransfer.done, size);
                    }
                }
            }
            break;
        }
    } else if (sent->error != 10) {
        netTransferFail();
    }
}

/* @implements main:02009A38 ds netTransferSetReceived
   what is called when a file of this kind is there, or is sent */
void netTransferSetReceived(s32 kind, TransferReceived received) {
    gNetTransfer.received[kind] = received;
}

/* @implements main:02009A44 ds netTransferSetAllocate
   what finds room for a file of this kind */
void netTransferSetAllocate(s32 kind, TransferAllocate allocate) {
    gNetTransfer.allocate[kind] = allocate;
}

/* @implements main:02009A50 ds netTransferFail */
void netTransferFail(void) {
    netTransferSetState(TRANSFER_FAILED);
}

/* @implements main:02009A5C ds netTransferSetState */
void netTransferSetState(s32 state) {
    gNetTransfer.entered = TRUE;
    gNetTransfer.state = state;
}

/* @implements main:02009A6C ds netTransferSendPiece */
BOOL netTransferSendPiece(void *data, s32 size) {
    gNetTransfer.underWay++;
    MI_CpuCopy8(data, gNetTransfer.buffers + gNetTransfer.next * TRANSFER_BUFFER, size);
    if (WM_SetMPDataToPortEx(netTransferSent, NULL, (u16 *) (gNetTransfer.buffers + gNetTransfer.next * TRANSFER_BUFFER), size,
                             netSessionGetConnected(), TRANSFER_PORT, 3) != 2) {
        netTransferFail();
        return FALSE;
    }
    gNetTransfer.next = (gNetTransfer.next + 1) % TRANSFER_BUFFERS;
    return TRUE;
}

}
