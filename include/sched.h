/* sched.h: the task scheduler: one thread that hands display and sound lists to the RSP and RDP
 * and passes the retrace on. Offsets are the ROM's.
 */
#ifndef SCHED_H
#define SCHED_H

#include "ultra.h"

/* a task's needs, in flags; the low two bits are copied to state when it is queued */
#define SCHED_RDP 0x01              /* needs, or still runs on, the RDP */
#define SCHED_RSP 0x02
#define SCHED_DRAM 0x04
#define SCHED_KIND 0x07             /* the three above: how the task is handed out */
#define SCHED_PARALLEL 0x10         /* flags: may run while sound waits */
#define SCHED_LAST 0x20             /* flags: the frame is done after it */
#define SCHED_YIELD 0x10            /* state: asked to make room for sound */
#define SCHED_YIELDED 0x20          /* state: has done so */

/* what the scheduler sends when a client gave no message of its own */
typedef struct SchedReply {
    s32 unk_0;                      /* 0x00 */
    s32 result;                     /* 0x04  0: done, 8: the RDP hung */
} SchedReply;

typedef struct SchedTask {
    struct SchedTask *next;         /* 0x00 */
    u32 state;                      /* 0x04 */
    u32 flags;                      /* 0x08 */
    void *framebuffer;              /* 0x0C */
    OSTask list;                    /* 0x10 */
    OSMesgQueue *replyQueue;        /* 0x50 */
    OSMesg reply;                   /* 0x54 */
    u32 colourA;                    /* 0x58  colours and levels, for a debug bar */
    u32 colourB;                    /* 0x5C */
    s32 levelA;                    /* 0x60 */
    s32 levelB;                    /* 0x64 */
    s32 sendsOwnReply;                    /* 0x68  not 0: always send the task's own reply */
    s32 unread;                 /* 0x6C  set to 1 by the sound, never read */
} SchedTask;

/* who wants to hear of retraces */
typedef struct SchedClient {
    u8 kind;                        /* 0x00  1: every second retrace (sound), 2: each */
    struct SchedClient *next;       /* 0x04 */
    OSMesgQueue *queue;             /* 0x08 */
} SchedClient;

typedef struct {
    s16 type;                       /* 0x00 */
    u8 misc[30];                    /* 0x02 */
} SchedMessage;

typedef struct Scheduler {
    SchedMessage retraceMsg;        /* 0x000 */
    SchedMessage resetMsg;          /* 0x020 */
    OSMesgQueue eventQueue;         /* 0x040 */
    OSMesg eventMsgs[8];            /* 0x058 */
    OSMesgQueue taskQueue;          /* 0x078 */
    OSMesg taskMsgs[8];             /* 0x090 */
    OSThread thread;                /* 0x0B0 */
    SchedClient *clients;           /* 0x260 */
    SchedTask *audioHead;           /* 0x264 */
    SchedTask *gfxHead;             /* 0x268 */
    SchedTask *audioTail;           /* 0x26C */
    SchedTask *gfxTail;             /* 0x270 */
    SchedTask *rspTask;             /* 0x274 */
    SchedTask *rdpTask;             /* 0x278 */
    SchedTask *heldTask;            /* 0x27C  done, its reply waits for the second retrace */
    u32 frames;                     /* 0x280  retraces since the last reply */
    s32 soundWaits;                 /* 0x284 */
} Scheduler;

#endif
