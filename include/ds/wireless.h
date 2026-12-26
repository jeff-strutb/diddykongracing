/* wireless.h: play between consoles in the same room, as the three drivers share it: the plain one (vtWireless), the one
   that sends the program to consoles without a card (vtDownload), and the one of other files (vtNetTransfer). */
#ifndef DS_WIRELESS_H
#define DS_WIRELESS_H
#include "ds.h"
#include "nitro.h"

#define GAME_GROUP 0x400274                     /* what beacons of this game carry */

/* What a host says about his game in his beacon. */
typedef struct {
    u16 name[11];                               /* 00 */
    u8 colour[4];                               /* 16 */
    s16 kind;                                   /* 1A */
    s16 maxPlayers;                             /* 1C */
    s32 mode;                                   /* 20 */
    s16 players;                                /* 24: how many are in, the host too */
    s16 f26, f28, f2A;
} GameInfo;                                     /* 2C bytes */

/* The table of a driver: what the rest of the game asks of it. */
typedef struct NetDriver {
    virtual s32 getKind();                      /* +00 */
    virtual void close();                       /* +04 */
    virtual BOOL update();                      /* +08: FALSE when it has failed */
    virtual void reset();                       /* +0C */
    virtual BOOL isActive();                    /* +10 */
    virtual BOOL isIdle();                      /* +14 */
    virtual BOOL isHosting();                   /* +18 */
    virtual BOOL isJoined();                    /* +1C */
    virtual s32 getOwnSlot();                   /* +20 */
    virtual u16 getConnected();                 /* +24: a bit for each */
    virtual void addPlayer(s32 slot, u16 *name);        /* +28 */
    virtual void removePlayer(s32 slot);        /* +2C */
    virtual s32 countOthers();                  /* +30 */
    virtual void getName(s32 slot, u16 *out);   /* +34 */
    virtual BOOL isConnected(s32 slot);         /* +38 */
    virtual BOOL send(u16 to, void *data, u16 size, BOOL reliable);     /* +3C */
} NetDriver;

typedef struct DownloadWork DownloadWork;
typedef struct Download : NetDriver { DownloadWork *work; } Download;

extern "C" {
extern void netSessionSet(void *driver);        /* this one from now on */

NetDriver *wirelessInit(NetDriver *self);
void wirelessStart(void);
s32 wirelessGetGameId(void);
void wirelessClose(NetDriver *self);
void wirelessFindChannel(void);
s32 wirelessGetBestChannel(void);
BOOL wirelessIsActive(NetDriver *self);
BOOL wirelessIsIdle(NetDriver *self);
BOOL wirelessIsMeasuring(void);
void wirelessReset(NetDriver *self);
BOOL wirelessUpdate(NetDriver *self);
}

#endif
