/* messages.cpp: the messages of a race for more than one. What a machine has to say waits in a queue; once a frame the
   queue is packed into packets of one receiver each and handed to the driver. What comes in waits in a second queue and
   goes to the function that has asked for its kind.
   The driver tells which packet is out; only then is a message done with. The host passes on what is marked so.
   A barrier is a place in the game where all wait for each other. */
#include "ds.h"
#include "nitro.h"
#include "netmessage.h"

extern "C" {

#define QUEUE_ROOM 196
#define PACKETS 16
#define PACKET_MESSAGES 16
#define PLAYERS 8
#define NOTHING (-1)

typedef struct {
    NetMessage messages[QUEUE_ROOM];            /* 0000 */
    s32 count;                                  /* 21B0 */
    s32 cursor;                                 /* 21B4: where a walk through it is */
} NetQueue;                                     /* 21B8 bytes */

typedef struct {
    u8 data[0x1C0];                             /* 000 */
    s32 numbers[PACKET_MESSAGES];               /* 1C0: of the messages in it */
    u16 count;                                  /* 200 */
    u8 used;                                    /* 202 */
    u8 sent;                                    /* 203: with the driver */
    u8 sure;                                    /* 204 */
    u8 pad205;
    u16 to;                                     /* 206 */
    u16 size;                                   /* 208 */
    u8 pad20A[2];
} NetPacket;                                    /* 20C bytes */

typedef struct {
    NetPacket *packets;                         /* 0 */
    s32 reading, at;                            /* 4, 8: a walk through the numbers of one packet */
} NetPackets;

typedef void (*NetHandlerFn)(void *owner, NetMessage *message);
typedef struct { void *owner; NetHandlerFn fn; } NetHandler;

struct NetMessages {
    NetPackets packets;                         /* 0000 */
    NetQueue in;                                /* 000C */
    NetQueue out;                               /* 21C4 */
    NetHandler handlers[47];                    /* 437C: by kind */
    u32 nextSure;                               /* 44F4: the number of the next message, of each line */
    u32 nextOther;                              /* 44F8 */
    u8 pad44FC[0x14];
    s32 clockCleared;                           /* 4510: set to 0 when the clock is started, not read */
    s32 clockWait;                              /* 4514: frames to the next question for the time */
    u8 clockOn;                                 /* 4518: the clock is still to be set */
    s32 sent, received;                         /* 451C, 4520: bytes of this frame */
    s32 sentLast, receivedLast;                 /* 4524, 4528: of the frame before */
    u8 waiting;                                 /* 452C: this machine stands at the barrier */
    u16 arrived;                                /* 452E: who else does */
    s32 tick;                                   /* 4530 */
    s32 barrier;                                /* 4534: which one */
};                                              /* 4538 bytes */

extern u8 gOverInternet;                           /* over the internet */
extern s32 gTime;                          /* the clock the machines share */
extern Random gRandom;
extern const u8 gNetMessageSizes[];             /* by kind */

extern BOOL playersAreMany(void);
extern s32 playersGetLocalSlot(void);
extern BOOL netSessionIsHosting(void);
extern BOOL netSessionIsJoined(void);
extern u16 netSessionGetConnected(void);
extern BOOL netSessionAreAll(u16 players);
extern s32 netSessionGetFirst(void);
extern void netSessionAddPlayer(s32 slot, u16 *name);
extern void netSessionRemovePlayer(s32 slot);
extern s32 netSessionCountOthers(void);
extern void netSessionGetName(s32 slot, u16 *out);
extern BOOL netSessionIsConnected(s32 slot);
extern BOOL netSessionSend(u16 to, void *data, u16 size, BOOL reliable);
extern void netSessionSetSent(void *fn);
extern void netSessionSetReceived(void *fn);
extern void netSessionSetLeft(void *fn);
extern void *heapAllocAligned(u32 size, s32 align, s32 tag);
extern void heapFree(void *p);
extern void heapKeep(void *p);
extern void heapLetGo(void *p);

void netMessageSetNumber(NetMessage *self, u32 number);
void netPacketsSent(u16 to, void *data, u16 size, BOOL ok);
void netMessagesPacketIn(u8 from, u8 *data, s32 size);
void netMessagesPlayerLeft(u8 who);
void netMessagesOnName(NetMessages *self, NetMessage *message);
void netMessagesOnHello(NetMessages *self, NetMessage *message);
void netMessagesOnLeft(NetMessages *self, NetMessage *message);
void netMessagesOnClock(NetMessages *self, NetMessage *message);
void netMessagesOnBarrier(NetMessages *self, NetMessage *message);
s32 netMessagesPost(NetMessages *self, void *message, s32 size, u16 to);
void netBarrierArrive(NetMessages *self);
BOOL netMessagesListen(NetMessages *self, s32 kind, NetHandlerFn fn, void *owner);
BOOL netMessagesUnlisten(NetMessages *self, s32 kind, NetHandlerFn fn);

static inline u16 netMessageGetTo(NetMessage *self) { return self->to; }
static inline u32 netMessageGetNumber(NetMessage *self) { return self->number; }
static inline void netMessageSetWait(NetMessage *self, s32 wait) { self->wait = wait; }
static inline u16 netMessageGetSize(NetMessage *self) { return self->size; }
static inline BOOL netIsSure(void *message) { return (*(u8 *) message >> 6) & 1; }
static inline BOOL netIsPassedOn(void *message) { return (*(u8 *) message >> 7) & 1; }

static inline void netNameMessageInit(NetNameMessage *self, s32 slot) {
    self->kind = NET_NAME;
    self->kind |= NET_SURE;
    self->kind |= NET_PASS_ON;
    self->slot = slot;
}

static inline void netBarrierMessageInit(NetBarrierMessage *self, s32 slot, s32 id) {
    self->kind = NET_BARRIER;
    self->kind |= NET_SURE;
    self->slot = slot;
    self->id = id;
}

/* @implements main:0200CA70 ds netGetPacketRoom
   how much one packet may hold: a guest in the same room has very little */
s32 netGetPacketRoom(void) {
    if (!gOverInternet) {
        if (netSessionIsHosting())
            return 0x1E0;
        return 0x18;
    }
    return 0x1C0;
}

/* @implements main:0200CA98 ds netMessageClear */
NetMessage *netMessageClear(NetMessage *self) {
    self->used = FALSE;
    self->sending = FALSE;
    return self;
}

/* @implements main:0200CAA8 ds netMessageInit */
NetMessage *netMessageInit(NetMessage *self, void *data, s32 size, u16 to, u32 number) {
    MI_CpuCopy8(data, self, size);
    self->to = to;
    self->size = size;
    self->wait = 0;
    self->done = 0;
    self->used = FALSE;
    self->sending = FALSE;
    self->wanted = TRUE;
    netMessageSetNumber(self, number);
    return self;
}

/* @implements main:0200CAE4 ds netMessageSetNumber */
void netMessageSetNumber(NetMessage *self, u32 number) {
    self->number = number;
}

/* @implements main:0200CAE8 ds netQueueInit */
NetQueue *netQueueInit(NetQueue *self) {
    NetMessage *end = self->messages + QUEUE_ROOM;
    NetMessage *p = self->messages;
    do {
        netMessageClear(p);
        p++;
    } while (p < end);
    MI_CpuFill8(self->messages, 0, sizeof(self->messages));
    self->count = 0;
    self->cursor = 0;
    return self;
}

/* @implements main:0200CB1C ds netQueueAdd
   in a full queue a message that must arrive takes the place of one that need not */
NetMessage *netQueueAdd(NetQueue *self, NetMessage *message) {
    BOOL full = FALSE;

    if (self->count == QUEUE_ROOM) {
        if (!netIsSure(message))
            return NULL;
        full = TRUE;
    }
    for (s32 i = 0; i < QUEUE_ROOM; i++) {
        if (!self->messages[i].used || (full == TRUE && !netIsSure(&self->messages[i]))) {
            if (full == TRUE)
                self->count--;
            self->messages[i] = *message;
            self->messages[i].used = TRUE;
            self->count++;
            return &self->messages[i];
        }
    }
    return NULL;
}

/* @implements main:0200CBD8 ds netQueueRemove */
void netQueueRemove(NetQueue *self, NetMessage *message) {
    message->used = FALSE;
    self->count--;
}

/* @implements main:0200CBEC ds netQueueFind
   the message of that number */
NetMessage *netQueueFind(NetQueue *self, u32 number) {
    for (NetMessage *p = self->messages; p < self->messages + QUEUE_ROOM; p++) {
        if (p->used && number == p->number)
            return p;
    }
    return NULL;
}

/* @implements main:0200CC14 ds netQueueGetFirst */
NetMessage *netQueueGetFirst(NetQueue *self) {
    for (self->cursor = 0; self->cursor < QUEUE_ROOM; self->cursor++) {
        if (self->messages[self->cursor].used)
            return &self->messages[self->cursor];
    }
    return NULL;
}

/* @implements main:0200CC50 ds netQueueGetNext */
NetMessage *netQueueGetNext(NetQueue *self) {
    for (self->cursor++; self->cursor < QUEUE_ROOM; self->cursor++) {
        if (self->messages[self->cursor].used)
            return &self->messages[self->cursor];
    }
    return NULL;
}

/* @implements main:0200CC90 ds netPacketsInit */
NetPackets *netPacketsInit(NetPackets *self) {
    self->packets = (NetPacket *) heapAllocAligned(PACKETS * sizeof(NetPacket), 0x20, 0x28);
    heapKeep(self->packets);
    MI_CpuFill8(self->packets, 0, PACKETS * sizeof(NetPacket));
    return self;
}

/* @implements main:0200CCB8 ds netPacketsDestroy */
NetPackets *netPacketsDestroy(NetPackets *self) {
    heapLetGo(self->packets);
    heapFree(self->packets);
    return self;
}

/* @implements main:0200CCCC ds netPacketsGetFirstNumber
   of the packet with that data, the number of its first message, or NOTHING */
s32 netPacketsGetFirstNumber(NetPackets *self, void *data) {
    for (s32 i = 0; i < PACKETS; i++) {
        if (self->packets[i].used && data == &self->packets[i] && self->packets[i].count != 0) {
            self->reading = i;
            self->at = 0;
            return self->packets[self->reading].numbers[self->at++];
        }
    }
    return NOTHING;
}

/* @implements main:0200CD2C ds netPacketsGetNextNumber */
s32 netPacketsGetNextNumber(NetPackets *self) {
    if (self->at >= self->packets[self->reading].count)
        return NOTHING;
    return self->packets[self->reading].numbers[self->at++];
}

/* @implements main:0200CD6C ds netPacketsFree
   the packet with that data */
void netPacketsFree(NetPackets *self, void *data) {
    for (s32 i = 0; i < PACKETS; i++) {
        if (self->packets[i].used && data == &self->packets[i] && self->packets[i].count != 0) {
            self->packets[i].used = FALSE;
            return;
        }
    }
}

/* @implements main:0200CDB4 ds netPacketsAdd
   into a packet begun for the same receivers and line, or a fresh one; FALSE when all are full */
BOOL netPacketsAdd(NetPackets *self, NetMessage *message) {
    s32 into = NOTHING;
    BOOL sure = netIsSure(message) != 0;

    for (s32 i = 0; i < PACKETS; i++) {
        if (self->packets[i].used && self->packets[i].sure == sure && self->packets[i].to == netMessageGetTo(message) && !self->packets[i].sent
            && self->packets[i].count < PACKET_MESSAGES && self->packets[i].size < netGetPacketRoom() - netMessageGetSize(message)) {
            into = i;
            break;
        }
    }
    if (into == NOTHING) {
        for (s32 i = 0; i < PACKETS; i++) {
            if (!self->packets[i].used) {
                self->packets[i].used = TRUE;
                self->packets[i].sent = FALSE;
                self->packets[i].size = 0;
                self->packets[i].count = 0;
                self->packets[i].to = netMessageGetTo(message);
                self->packets[i].sure = sure;
                into = i;
                break;
            }
        }
    }
    if (into == NOTHING)
        return FALSE;
    MI_CpuCopy8(message, self->packets[into].data + self->packets[into].size, message->size);
    self->packets[into].size += message->size;
    self->packets[into].numbers[self->packets[into].count++] = netMessageGetNumber(message);
    return TRUE;
}

/* @implements main:0200CF0C ds netPacketsSend
   hands the packets to the driver; without a game they are thrown away */
void netPacketsSend(NetPackets *self) {
    if (!netSessionIsJoined() && !netSessionIsHosting()) {
        for (s32 i = 0; i < PACKETS; i++)
            self->packets[i].used = FALSE;
    }
    for (s32 i = 0; i < PACKETS; i++) {
        if (self->packets[i].used && !self->packets[i].sent) {
            if (netSessionSend(self->packets[i].to, &self->packets[i], self->packets[i].size, self->packets[i].sure)) {
                if (gOverInternet)
                    netPacketsSent(self->packets[i].to, &self->packets[i], self->packets[i].size, TRUE);
                else
                    self->packets[i].sent = TRUE;
            }
        }
    }
}

/* @implements main:0200CFB0 ds netMessagesInit
   and the driver's own kinds get their functions */
NetMessages *netMessagesInit(NetMessages *self) {
    netPacketsInit(&self->packets);
    netQueueInit(&self->in);
    netQueueInit(&self->out);
    MI_CpuFill8(self->handlers, 0, sizeof(self->handlers));
    self->nextSure = 0;
    self->nextOther = 0x80000000;
    self->clockWait = 0;
    self->clockOn = FALSE;
    gNet = self;
    netMessagesListen(self, NET_CLOCK, (NetHandlerFn) netMessagesOnClock, self);
    netMessagesListen(self, NET_HELLO, (NetHandlerFn) netMessagesOnHello, self);
    netMessagesListen(self, NET_NAME, (NetHandlerFn) netMessagesOnName, self);
    netMessagesListen(self, NET_LEFT, (NetHandlerFn) netMessagesOnLeft, self);
    netMessagesListen(self, NET_BARRIER, (NetHandlerFn) netMessagesOnBarrier, self);
    return self;
}

/* @implements main:0200D058 ds netMessagesDestroy */
NetMessages *netMessagesDestroy(NetMessages *self) {
    gNet = NULL;
    netMessagesUnlisten(self, NET_CLOCK, (NetHandlerFn) netMessagesOnClock);
    netMessagesUnlisten(self, NET_HELLO, (NetHandlerFn) netMessagesOnHello);
    netMessagesUnlisten(self, NET_NAME, (NetHandlerFn) netMessagesOnName);
    netMessagesUnlisten(self, NET_LEFT, (NetHandlerFn) netMessagesOnLeft);
    netMessagesUnlisten(self, NET_BARRIER, (NetHandlerFn) netMessagesOnBarrier);
    netPacketsDestroy(&self->packets);
    return self;
}

/* @implements main:0200D0B4 ds netMessagesReceive
   once a frame: what has come in goes to those who have asked for it, and by the host to the others */
void netMessagesReceive(NetMessages *self) {
    if (!playersAreMany())
        return;
    self->receivedLast = self->received;
    self->received = 0;
    netSessionSetReceived((void *) netMessagesPacketIn);
    netSessionSetSent((void *) netPacketsSent);
    netSessionSetLeft((void *) netMessagesPlayerLeft);
    for (NetMessage *message = netQueueGetFirst(&self->in); message; message = netQueueGetNext(&self->in)) {
        s32 wait = message->wait;
        if (wait <= 0) {
            if (netIsPassedOn(message) && netSessionIsHosting() && !gOverInternet)
                netMessagesPost(self, message, netMessageGetSize(message), netMessageGetTo(message) ^ netSessionGetConnected());
            if (self->handlers[NET_KIND(message)].fn)
                self->handlers[NET_KIND(message)].fn(self->handlers[NET_KIND(message)].owner, message);
            self->received += message->size;
            netQueueRemove(&self->in, message);
        } else {
            message->wait = wait - 1;
        }
    }
}

/* @implements main:0200D184 ds netMessagesSend
   once a frame: what waits goes out, a guest asks for the time, and who stands at a barrier says so again */
void netMessagesSend(NetMessages *self) {
    if (!playersAreMany())
        return;
    self->sentLast = self->sent;
    self->sent = 0;
    netSessionSetReceived((void *) netMessagesPacketIn);
    netSessionSetSent((void *) netPacketsSent);
    netSessionSetLeft((void *) netMessagesPlayerLeft);
    for (NetMessage *message = netQueueGetFirst(&self->out); message; message = netQueueGetNext(&self->out)) {
        if (!(netMessageGetTo(message) & netSessionGetConnected()) && !message->sending) {
            netQueueRemove(&self->out, message);
        } else {
            if (message->wanted && !message->sending && message->wait <= 0 && netPacketsAdd(&self->packets, message)) {
                message->sending = TRUE;
                message->wait = 20;
            }
            if (!message->wanted && !message->sending)
                netQueueRemove(&self->out, message);
            message->wait--;
        }
    }
    netPacketsSend(&self->packets);
    self->clockWait--;
    if (self->clockWait == -1) {
        if (netSessionIsJoined() && self->clockOn) {
            NetClockMessage ask;

            ask.kind = NET_CLOCK;
            ask.kind |= NET_SURE;
            ask.sentAt = gTime;
            netMessagesPost(self, &ask, sizeof(ask), 1 << netSessionGetFirst());
        }
        self->clockWait = 10;
    }
    self->tick = (self->tick + 1) & 0x1F;
    if (self->waiting && self->tick == playersGetLocalSlot() * 4)
        netBarrierArrive(self);
}

/* @implements main:0200D2EC ds netMessagesPost
   the message's number, or -1 when one plays alone */
s32 netMessagesPost(NetMessages *self, void *data, s32 size, u16 to) {
    if (playersAreMany()) {
        u32 *number = netIsSure(data) ? &self->nextSure : &self->nextOther;
        NetMessage message;

        netMessageInit(&message, data, size, to, *number);
        netQueueAdd(&self->out, &message);
        self->sent += size;
        return (*number)++;
    }
    return NOTHING;
}

/* @implements main:0200D358 ds netBarrierSet
   the place where all wait next */
void netBarrierSet(NetMessages *self, s32 id) {
    self->barrier = id;
    self->arrived = 0;
    self->waiting = FALSE;
}

/* @implements main:0200D36C ds netBarrierArrive
   a guest tells the host that he is there; the host, when all are, tells everybody */
void netBarrierArrive(NetMessages *self) {
    self->waiting = TRUE;
    self->arrived |= 1 << playersGetLocalSlot();
    if (netSessionIsJoined()) {
        NetBarrierMessage here;

        netBarrierMessageInit(&here, playersGetLocalSlot(), self->barrier);
        netMessagesPost(self, &here, sizeof(here), 1 << netSessionGetFirst());
    } else if (netSessionIsHosting() && netSessionAreAll(self->arrived)) {
        NetBarrierMessage all;

        netBarrierMessageInit(&all, playersGetLocalSlot(), self->barrier);
        netMessagesPost(gNet, &all, sizeof(all), NET_TO_ALL);
    }
}

/* @implements main:0200D420 ds netBarrierPass
   TRUE, once, when all have come; with alone also when nobody else is left */
BOOL netBarrierPass(NetMessages *self, BOOL alone) {
    if (self->waiting && netSessionCountOthers() > 0 && netSessionAreAll(self->arrived)
        && (netSessionGetConnected() & (1 << netSessionGetFirst()))) {
        if (netSessionIsHosting())
            netBarrierArrive(self);
        self->waiting = FALSE;
        self->arrived = 0;
        return TRUE;
    }
    if (self->waiting && alone) {
        u16 others = netSessionGetConnected() & ~(1 << playersGetLocalSlot());
        if (others == 0) {
            self->waiting = FALSE;
            self->arrived = 0;
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements main:0200D4B4 ds netMessagesListen
   FALSE when somebody else has asked for the kind */
BOOL netMessagesListen(NetMessages *self, s32 kind, NetHandlerFn fn, void *owner) {
    if (self->handlers[kind].fn)
        return FALSE;
    self->handlers[kind].fn = fn;
    self->handlers[kind].owner = owner;
    return TRUE;
}

/* @implements main:0200D4DC ds netMessagesUnlisten */
BOOL netMessagesUnlisten(NetMessages *self, s32 kind, NetHandlerFn fn) {
    if (self->handlers[kind].fn != fn)
        return FALSE;
    self->handlers[kind].fn = NULL;
    return TRUE;
}

/* a number from 0 to max - 1 */
static inline u32 randomBelow(Random *r, u32 max) {
    r->x = (s64) r->mul * (s64) r->x + r->add;
    u64 x = r->x >> 32;
    if (max == 0)
        return (u32) x;
    return (u32) (x * max >> 32);
}

/* @implements main:0200D4F8 ds netMessagesPacketIn
   called by the driver: the messages of a packet go into the queue. One random number is thrown away and the wait is
   one below 1, so always 0: left of a test with lost and late packets */
void netMessagesPacketIn(u8 from, u8 *data, s32 size) {
    NetMessages *self = gNet;
    if (self) {
        for (s32 at = 0; at + 1 < size; at += gNetMessageSizes[NET_KIND(data + at)]) {
            NetMessage message;

            randomBelow(&gRandom, 100);
            s32 kind = NET_KIND(data + at);
            netMessageInit(&message, data + at, gNetMessageSizes[kind], 1 << from, self->nextOther++);
            NetMessage *kept = netQueueAdd(&self->in, &message);
            if (kept) {
                netMessageSetWait(kept, randomBelow(&gRandom, 1));
            }
        }
    }
}

/* @implements main:0200D5C0 ds netPacketsSent
   called by the driver: a packet is out, or lost; then its messages go into another */
void netPacketsSent(u16 to, void *data, u16 size, BOOL ok) {
    NetMessages *self = gNet;
    if (self) {
        for (s32 number = netPacketsGetFirstNumber(&self->packets, data); number != NOTHING;
             number = netPacketsGetNextNumber(&self->packets)) {
            NetMessage *message = netQueueFind(&self->out, number);
            if (ok && message)
                message->wanted = FALSE;
            if (message)
                message->sending = FALSE;
        }
        netPacketsFree(&self->packets, data);
    }
}

/* @implements main:0200D624 ds netMessagesPlayerLeft
   called by the driver: as if he had said so himself */
void netMessagesPlayerLeft(u8 who) {
    NetMessages *self = gNet;
    if (self) {
        NetMessage message;
        NetSlotMessage left;

        left.kind = NET_LEFT;
        left.kind |= NET_SURE;
        left.kind |= NET_PASS_ON;
        left.slot = who;
        netMessageInit(&message, &left, sizeof(left), 1 << who, who + 0x40000000);
        netQueueAdd(&self->in, &message);
    }
}

/* @implements main:0200D674 ds netMessagesOnName
   somebody says his name: the host gives him the names of the others, and the others his */
void netMessagesOnName(NetMessages *self, NetMessage *message) {
    NetNameMessage *name = (NetNameMessage *) message;
    if (gNet) {
        netSessionAddPlayer(name->slot, name->name);
        if (netSessionIsHosting()) {
            for (s32 i = 0; i < PLAYERS; i++) {
                if (i != name->slot && netSessionIsConnected(i)) {
                    NetNameMessage other;

                    netNameMessageInit(&other, i);
                    netSessionGetName(i, other.name);
                    netMessagesPost(self, &other, sizeof(other), 1 << name->slot);
                }
            }
            NetNameMessage his;

            netNameMessageInit(&his, name->slot);
            netSessionGetName(name->slot, his.name);
            netMessagesPost(self, &his, sizeof(his), NET_TO_ALL);
        }
    }
}

/* @implements main:0200D724 ds netMessagesOnHello
   the same for one who has come over the air; his name is known from the beacon */
void netMessagesOnHello(NetMessages *self, NetMessage *message) {
    NetSlotMessage *hello = (NetSlotMessage *) message;
    if (gNet && netSessionIsHosting() && netSessionIsConnected(hello->slot)) {
        for (s32 i = 0; i < PLAYERS; i++) {
            if (i != hello->slot && netSessionIsConnected(i)) {
                NetNameMessage other;

                netNameMessageInit(&other, i);
                netSessionGetName(i, other.name);
                netMessagesPost(self, &other, sizeof(other), 1 << hello->slot);
            }
        }
        NetNameMessage his;

        netNameMessageInit(&his, hello->slot);
        netSessionGetName(hello->slot, his.name);
        netMessagesPost(self, &his, sizeof(his), NET_TO_ALL);
    }
}

/* @implements main:0200D7D4 ds netMessagesOnLeft */
void netMessagesOnLeft(NetMessages *self, NetMessage *message) {
    if (gNet)
        netSessionRemovePlayer(((NetSlotMessage *) message)->slot);
}

/* @implements main:0200D7EC ds netClockStart
   from now on a guest asks the host for the time until he has it */
void netClockStart(NetMessages *self) {
    self->clockOn = TRUE;
    self->clockCleared = 0;
}

/* @implements main:0200D800 ds netMessagesOnClock
   the host writes his time into the question and sends it back; the guest adds half the way there and back. A time that
   cannot be is not believed, and is asked for again */
void netMessagesOnClock(NetMessages *self, NetMessage *message) {
    NetClockMessage *time = (NetClockMessage *) message;
    if (gNet) {
        if (netSessionIsHosting()) {
            time->clock = gTime;
            netMessagesPost(gNet, message, sizeof(NetClockMessage), message->to);
        } else {
            BOOL again = FALSE;
            s32 clock = (u32) (gTime - time->sentAt) >> 1;
            if (clock < 0 || clock > 3600) {
                clock = 0;
                again = TRUE;
            }
            clock += time->clock;
            if (clock < 0 || clock > 36288000) {
                clock = 0;
                again = TRUE;
            }
            gTime = clock;
            self->clockOn = again;
        }
    }
}

/* @implements main:0200D870 ds netMessagesOnBarrier
   for a guest the host's word means that all have come */
void netMessagesOnBarrier(NetMessages *self, NetMessage *message) {
    NetBarrierMessage *here = (NetBarrierMessage *) message;
    if (gNet) {
        if (self->barrier == here->id)
            self->arrived |= 1 << here->slot;
        if (netSessionIsJoined() && self->barrier == here->id)
            self->arrived = netSessionGetConnected();
    }
}

}
