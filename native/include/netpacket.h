/* netpacket.h: what goes over the network, byte by byte, the low one first (src/net/netpacket.c). */
#ifndef NETPACKET_H
#define NETPACKET_H
#include "game.h"
#include "netgame.h"

#define NET_VERSION 2                   /* of what follows, and of the race itself: up with any change to how a race runs */

enum {
    PACKET_ASK,                         /* is there a game? */
    PACKET_ANSWER,                      /* here is one */
    PACKET_JOIN,                        /* may I come in? */
    PACKET_REFUSE,                      /* no */
    PACKET_LOBBY,                       /* the host tells a player how the game stands: also the yes */
    PACKET_HERE,                        /* a player tells the host what he wants */
    PACKET_RACE,                        /* the inputs, both ways */
    PACKET_LEAVE                        /* a player, or with the host the game */
};

typedef struct NetPacket {
    s32 size;
    s32 at;                             /* when it is read */
    s32 bad;                            /* it ended too soon */
    u8 bytes[NET_PACKET];
} NetPacket;

#endif
