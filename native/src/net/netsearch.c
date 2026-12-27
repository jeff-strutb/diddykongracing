/* netsearch.c: finds the games on the local network, and those of phones close by (host/near).
 *
 * A host only answers; who looks for games asks. He asks all at once where that is allowed (a broadcast),
 * and also every address of his network one by one, for a phone must not always broadcast, and does not
 * always hear one. So nothing has to be set up on any system.
 */
#include "netpacket.h"
#include "racers.h"

#define ROUND 2500000                   /* microseconds from one search to the next */
#define FORGET 7000000                  /* a game that has not answered for so long is gone */
#define A_TICK 12                       /* addresses that are asked in one tick */
#define MOST_HOSTS 1024                 /* of a larger network only the part around this machine */
#define LOOP 0x7F000001                 /* this machine: two games on one */
#define EVERYBODY 0xFFFFFFFF

static NetFound sFound[NET_FOUND];
static s32 sFoundCount;
static u64 sRound;                      /* when this round began */
static s32 sNetwork;                    /* the network that is gone through, and the next address in it */
static u32 sNext;
static u32 sLast;
static u32 sOwn;

static void ask(u32 ip, u16 port) {
    NetPacket packet;
    NetAddress to;

    packetStart(&packet, PACKET_ASK);
    packetPut32(&packet, MachineNetBuild());
    to.ip = ip;
    to.port = port;
    packetSend(&packet, to);
}

/* the addresses of the next of this machine's networks; FALSE after the last */
static s32 searchNetwork(void) {
    u32 ip;
    u32 mask;
    s32 i;

    if (!MachineNetNetwork(sNetwork++, &ip, &mask)) {
        return FALSE;
    }
    for (i = 0; i < NET_PORTS; i++) {
        ask(ip | ~mask, NET_PORT + i);
    }
    if (~mask >= MOST_HOSTS) {
        mask = ~(u32) (MOST_HOSTS / 4 - 1);
    }
    sOwn = ip;
    sNext = (ip & mask) + 1;
    sLast = (ip | ~mask) - 1;
    return TRUE;
}

/* whoever is at that address is asked; a host answers also in a race */
void searchAsk(NetAddress at) {
    ask(at.ip, at.port);
}

/* begins to look for games: none are known */
void searchStart(void) {
    sFoundCount = 0;
    sRound = 0;
    sNetwork = 0;
    sNext = 1;
    sLast = 0;
}

/* a tick of it */
void searchTick(void) {
    u64 now;
    s32 i;

    now = MachineTime();
    if (sRound == 0 || now - sRound > ROUND) {
        sRound = now;
        sNetwork = 0;
        sNext = 1;
        sLast = 0;
        for (i = 0; i < NET_PORTS; i++) {
            ask(LOOP, NET_PORT + i);
            ask(EVERYBODY, NET_PORT + i);
        }
        searchNetwork();
    }
    for (i = 0; i < A_TICK; i++) {
        while (sNext > sLast) {
            if (!searchNetwork()) {
                i = A_TICK;
                break;
            }
        }
        if (i < A_TICK) {
            if (sNext != sOwn) {
                ask(sNext, NET_PORT);
            }
            sNext++;
        }
    }
    for (i = 0; i < sFoundCount; i++) {
        if (now - sFound[i].heard > FORGET) {
            sFoundCount--;
            for (; i < sFoundCount; i++) {
                sFound[i] = sFound[i + 1];
            }
        }
    }
}

/* a host's answer; exit: it is in the list */
void searchTake(NetPacket *packet, NetAddress from, s32 version) {
    NetFound found;
    s32 i;
    s32 j;

    memset(&found, 0, sizeof(found));
    found.at[0] = from;
    found.ways = 1;
    found.heard = MachineTime();
    found.fits = packetGet32(packet) == MachineNetBuild() && version == NET_VERSION;
    found.game = packetGet32(packet);
    found.players = packetGet8(packet);
    found.racing = packetGet8(packet);
    found.character = packetGet8(packet);
    found.level = packetGet8(packet);
    if (packet->bad || found.players > NET_PLAYERS || found.character >= CHARACTERS) {
        return;
    }
    for (i = 0; i < sFoundCount; i++) {
        if (sFound[i].game == found.game) {
            memcpy(found.at, sFound[i].at, sizeof(found.at));
            found.ways = sFound[i].ways;
            for (j = 0; j < found.ways && (found.at[j].ip != from.ip || found.at[j].port != from.port); j++) {}
            if (j == found.ways && j < NET_WAYS) {
                for (; j > 0 && MachineNetRank(from) > MachineNetRank(found.at[j - 1]); j--) {
                    found.at[j] = found.at[j - 1];      /* (the best is asked first) */
                }
                found.at[j] = from;
                found.ways++;
            }
            sFound[i] = found;
            return;
        }
    }
    if (sFoundCount < NET_FOUND) {
        sFound[sFoundCount++] = found;
    }
}

s32 searchCount(void) {
    return sFoundCount;
}

const NetFound *searchGet(s32 i) {
    return i >= 0 && i < sFoundCount ? &sFound[i] : NULL;
}
