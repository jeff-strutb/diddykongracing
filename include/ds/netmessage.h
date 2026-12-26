/* netmessage.h: the small messages the machines of a race send each other, and the queues that carry them. */
#ifndef DS_NETMESSAGE_H
#define DS_NETMESSAGE_H
#include "ds.h"

/* The first byte of every message: what it is, and how it goes. */
#define NET_KIND_MASK 0x3F
#define NET_SURE 0x40                           /* goes over the line that loses nothing */
#define NET_PASS_ON 0x80                        /* the host sends it to the others too */
#define NET_TO_ALL 0xFFFF

enum { NET_HELLO = 1, NET_NAME, NET_LEFT, NET_CLOCK = 5, NET_BARRIER };

typedef struct { u8 kind; u8 slot; } NetSlotMessage;                    /* 2 bytes: hello and left */
typedef struct { u8 kind; u8 pad1; u16 name[11]; u8 slot; } NetNameMessage;             /* 0x1A */
typedef struct { u8 kind; u8 pad1[3]; s32 sentAt, clock; } NetClockMessage;             /* 0xC */
typedef struct { u8 kind; u8 slot; u8 id; } NetBarrierMessage;          /* 3 */

typedef struct NetMessage {
    u8 body[0x1C];                              /* 00: one of the messages above, or one of a race's own */
    u16 size;                                   /* 1C */
    u16 to;                                     /* 1E: a bit for each player */
    u16 done;                                   /* 20 */
    u8 wanted;                                  /* 22 */
    u8 sending;                                 /* 23 */
    u8 used;                                    /* 24 */
    s16 wait;                                   /* 26 */
    u32 number;                                 /* 28 */
} NetMessage;                                   /* 2C bytes */

typedef struct NetMessages NetMessages;

#define NET_KIND(message) (((u8 *) (message))[0] & NET_KIND_MASK)

extern "C" {
extern NetMessages *gNet;                 /* the one there is */
extern s32 netMessagesPost(NetMessages *self, void *message, s32 size, u16 to);
}

#endif
