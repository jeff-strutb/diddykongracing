/* netsession.h: a game of more than one machine, over the air or over the internet, as the rest of the game sees it. */
#ifndef NETSESSION_H
#define NETSESSION_H
#include "ds.h"

/* who somebody is and what he offers: sent with the room he opens, kept for every player in it */
typedef struct {
    u16 name[11];                               /* 00 */
    u8 colour[4];                               /* 16 */
    s16 kind;                                   /* 1A: the kind of game */
    s16 max;                                    /* 1C: how many may play */
    s32 mode;                                   /* 20 */
    s16 players;                                /* 24: in the room now */
    s16 closed;                                 /* 26: nobody more comes in */
    s16 unread28, unread2A;                     /* fields and no gap: a copy of the whole goes by them */
} NetUser;                                      /* 2C bytes */

typedef struct { void *fn; s32 adj; } NetCallback;      /* a pointer to a member function */

enum { NET_LOCAL = 3, NET_FRIENDS = 4 };                /* NetSession.getKind */

/* gNetSession: the session under way, nothing when one plays alone. There are four kinds: play between consoles in the same
   room, sending the program to consoles without a card, sending other files, and play over the internet. */
typedef struct NetSession {
    virtual s32 getKind();                      /* +00 */
    virtual void close();                       /* +04 */
    virtual BOOL update();                      /* +08: FALSE when it has failed */
    virtual void reset();                       /* +0C: out of any game, ready for the next */
    virtual BOOL isActive();                    /* +10 */
    virtual BOOL isIdle();                      /* +14 */
    virtual BOOL isHosting();                   /* +18 */
    virtual BOOL isJoined();                    /* +1C */
    virtual s32 getOwnSlot();                   /* +20 */
    virtual u16 getConnected();                 /* +24: a bit for each player */
    virtual void addPlayer(s32 slot, u16 *name);        /* +28 */
    virtual void removePlayer(s32 slot);        /* +2C */
    virtual s32 countOthers();                  /* +30 */
    virtual void getName(s32 slot, u16 *out);   /* +34 */
    virtual BOOL isConnected(s32 slot);         /* +38 */
    virtual BOOL send(u32 to, void *data, u32 size, BOOL reliable);     /* +3C */
    virtual void setSent(void *fn);             /* +40: what is called then */
    virtual void setReceived(void *fn);         /* +44 */
    virtual void setLeft(void *fn);             /* +48 */
    virtual void open(NetUser *user);           /* +4C: a game of one's own */
    virtual void closeEntry();                  /* +50: nobody more comes in */
    virtual s32 countRooms();                   /* +54 */
    virtual void *getRoom(s32 n);               /* +58 */
    virtual BOOL roomsDiffer(void *a, void *b); /* +5C */
    virtual void join(void *room);              /* +60 */
    virtual BOOL isRoomOpen(void *room);        /* +64 */
    virtual s32 getStrength();                  /* +68: of the signal, 0 to 3 */
} NetSession;

#endif
