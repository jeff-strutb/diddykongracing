/* netgame.h: a game over the local network, as the menus see it (src/net/netgame.c, netsearch.c). */
#ifndef NETGAME_H
#define NETGAME_H
#include "machine.h"

#define NET_PLAYERS 4
#define NET_FOUND 6                     /* games that are listed */
#define NET_WAYS 4                      /* addresses under which one is known */

enum {
    NET_OFF,
    NET_SEARCH,                         /* looks for games */
    NET_JOINING,                        /* has asked for a place in one */
    NET_LOBBY,
    NET_STARTING,                       /* a race is to begin: the menu makes room, then netGameLoad */
    NET_LOADING,                        /* it is loaded, not all are there yet */
    NET_RACING
};

/* why the last game was left, or what stands in the way of joining one */
enum {
    NET_WHY_NOTHING,
    NET_WHY_FULL,
    NET_WHY_RACING,                     /* it is asked again until the race is over */
    NET_WHY_OTHER_GAME,                 /* another version of the program */
    NET_WHY_CLOSED,                     /* the host has left */
    NET_WHY_LOST,                       /* nothing is heard of him any more */
    NET_WHY_NO_NETWORK,
    NET_WHY_APART                       /* the machines did not run the same race */
};

/* A game that was found */
typedef struct NetFound {
    NetAddress at[NET_WAYS];            /* a machine with two networks answers from two */
    s32 ways;
    u32 game;
    u64 heard;
    u8 players;
    u8 racing;
    u8 character;                       /* the host's */
    u8 fits;                            /* the same version */
    s16 level;
} NetFound;

/* A player in the lobby */
typedef struct NetPlayer {
    u8 character;
    u8 vehicle;
    u8 place;                           /* in the last race, from 1; 0: none */
    u8 wins;
    u8 gone;                            /* left while a race runs */
    u8 ready;                           /* for the next race; the host is when he begins it */
    u16 ping;                           /* milliseconds there and back; the host's is 0 */
} NetPlayer;

#endif
