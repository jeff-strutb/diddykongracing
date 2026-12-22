/* sched.c: the scheduler's thread: starts display and sound lists on the RSP and RDP, lets sound
 * interrupt a display list, and tells its clients of each retrace. A list that hangs for more than
 * ten retraces is thrown away.
 */
#include "sched.h"
#include "gbi.h"

#define VI_PRIORITY 254
#define THREAD_ID 5
#define MSG_SOUND 99
#define MSG_RETRACE 666
#define MSG_RSP_DONE 667
#define MSG_RDP_DONE 668
#define MSG_RESET 669
#define CLIENT_SOUND 1
#define CLIENT_VIDEO 2
#define TYPE_RETRACE 1
#define TYPE_RESET 4
#define HANG_RETRACES 10
#define SP_RESET 0x00AAAA82
#define DP_RESET 0x1D6
#define SOUND_SAMPLES 500

extern OSViMode osViModeTable[];
extern SchedReply gSchedDone;           /* 0, 0 */
extern SchedReply gSchedHung;           /* 0, 8 */
extern f32 gSchedSoundMax;              /* the sound list's share of a frame, in percent */
extern f32 gSchedSoundSum;
extern f32 gSchedSoundAverage;
extern f32 gSchedSoundLast;
extern s32 gSchedRetraces;
extern s32 gSchedRspWait;               /* retraces the running list has taken */
extern s32 gSchedRdpWait;
u64 gSchedRetraceCount;
extern s32 gSchedRspBusy;                  /* set when a retrace finds a list running; nothing reads them */
extern s32 gSchedRdpBusy;
OSTime gSchedYieldTime;
extern u32 gSchedSoundStart;
extern u32 gSchedSoundEnd;

u32 osSetIntMask(u32 mask);
void osDpSetStatus(u32 data);
void osDpSetNextBuffer(void *buffer, u64 size);
void osCreateViManager(OSPri priority);
s32 osSpTaskYielded(OSTask *task);
void *osViGetCurrentFramebuffer(void);
void *osViGetNextFramebuffer(void);
void osSpTaskLoad(OSTask *task);
void osSpTaskYield(void);

void schedMain(void *arg);
void schedSoundReady(Scheduler *sched);
void schedRetrace(Scheduler *sched);
void schedRspDone(Scheduler *sched);
void schedRdpDone(Scheduler *sched);
SchedTask *schedTaskReady(SchedTask *task);
s32 schedReply(Scheduler *sched, SchedTask *task);
void schedQueueTask(Scheduler *sched, SchedTask *task);
void schedRun(Scheduler *sched, SchedTask *rsp, SchedTask *rdp);
void schedYield(Scheduler *sched);
s32 schedChoose(Scheduler *sched, SchedTask **rsp, SchedTask **rdp, s32 available);

/* which processors are free, as SCHED_ bits */
#define AVAILABLE(sched) ((((sched)->rspTask == NULL) << 1) | ((sched)->rdpTask == NULL))

/* @implements 0x80079350 us schedCreate
   WHAT IT DOES: sets the scheduler up and starts its thread
   HOW: also starts the video manager in the given mode, with a black screen
   WAITS: no
   entry: the structure, stack end, priority, video mode, retraces to a message; exit: it runs */
void schedCreate(Scheduler *sched, void *stack, OSPri priority, u8 mode, u8 retraces) {
    sched->rspTask = NULL;
    sched->rdpTask = NULL;
    sched->clients = NULL;
    sched->audioHead = NULL;
    sched->gfxHead = NULL;
    sched->audioTail = NULL;
    sched->gfxTail = NULL;
    sched->frames = 0;
    sched->heldTask = NULL;
    sched->retraceMsg.type = TYPE_RETRACE;
    sched->resetMsg.type = TYPE_RESET;
    osCreateViManager(VI_PRIORITY);
    osViSetMode(&osViModeTable[mode]);
    osViBlack(TRUE);
    osCreateMesgQueue(&sched->eventQueue, sched->eventMsgs, 8);
    osCreateMesgQueue(&sched->taskQueue, sched->taskMsgs, 8);
    osSetEventMesg(OS_EVENT_SP, &sched->eventQueue, (OSMesg) MSG_RSP_DONE);
    osSetEventMesg(OS_EVENT_DP, &sched->eventQueue, (OSMesg) MSG_RDP_DONE);
    osSetEventMesg(OS_EVENT_PRENMI, &sched->eventQueue, (OSMesg) MSG_RESET);
    osViSetEvent(&sched->eventQueue, (OSMesg) MSG_RETRACE, retraces);
    osCreateThread(&sched->thread, THREAD_ID, schedMain, sched, stack, priority);
    osStartThread(&sched->thread);
}

/* @implements 0x80079480 us schedAddClient
   WHAT IT DOES: adds someone who wants to hear of retraces
   HOW: at the list's head, with interrupts off
   WAITS: no
   entry: scheduler, client, its queue, its kind; exit: the list */
void schedAddClient(Scheduler *sched, SchedClient *client, OSMesgQueue *queue, u8 kind) {
    u32 mask;

    mask = osSetIntMask(1);
    client->queue = queue;
    client->next = sched->clients;
    client->kind = kind;
    sched->clients = client;
    osSetIntMask(mask);
}

/* @implements 0x800794E4 us schedRemoveClient
   WHAT IT DOES: takes a client off the list
   HOW: with interrupts off
   WAITS: no
   entry: scheduler, client; exit: the list (unreached) */
void schedRemoveClient(Scheduler *sched, SchedClient *client) {
    SchedClient *other = sched->clients;
    SchedClient *before = NULL;
    u32 mask;

    mask = osSetIntMask(1);
    while (other != NULL) {
        if (other == client) {
            if (before != NULL) {
                before->next = client->next;
            } else {
                sched->clients = client->next;
            }
            break;
        }
        before = other;
        other = other->next;
    }
    osSetIntMask(mask);
}

/* @implements 0x80079574 us schedTaskQueue
   WHAT IT DOES: where to send tasks
   HOW: looked at only at a retrace
   WAITS: no
   entry: scheduler; exit: the queue */
OSMesgQueue *schedTaskQueue(Scheduler *sched) {
    return &sched->taskQueue;
}

/* @implements 0x8007957C us schedEventQueue
   WHAT IT DOES: where the scheduler hears of everything; a task sent here starts at once
   HOW: the thread waits on it
   WAITS: no
   entry: scheduler; exit: the queue */
OSMesgQueue *schedEventQueue(Scheduler *sched) {
    return &sched->eventQueue;
}

/* @implements 0x80079584 us schedSoundLoad
   WHAT IT DOES: how much of a frame the sound lists take
   HOW: as measured by schedRspDone
   WAITS: no
   entry: three places; exit: greatest, average and last share in percent (unreached) */
void schedSoundLoad(f32 *max, f32 *average, f32 *last) {
    *max = gSchedSoundMax;
    *average = gSchedSoundAverage;
    *last = gSchedSoundLast;
}

/* @implements 0x800795AC us schedMain
   WHAT IT DOES: the scheduler's thread: answers retraces, finished lists and new tasks
   HOW: whatever is not one of the numbers is a task's address
   WAITS: for messages, for ever
   entry: scheduler; exit: never */
void schedMain(void *arg) {
    OSMesg msg = NULL;
    Scheduler *sched = arg;
    SchedClient *client;
    s32 state;
    SchedTask *rsp = NULL;
    SchedTask *rdp = NULL;

    while (TRUE) {
        osRecvMesg(&sched->eventQueue, &msg, OS_MESG_BLOCK);
        switch ((s32) msg) {
            case MSG_RETRACE:
                schedRetrace(sched);
                break;
            case MSG_RSP_DONE:
                schedRspDone(sched);
                break;
            case MSG_RDP_DONE:
                schedRdpDone(sched);
                break;
            case MSG_SOUND:
                schedSoundReady(sched);
                break;
            case MSG_RESET:
                for (client = sched->clients; client != NULL; client = client->next) {
                    osSendMesg(client->queue, &sched->resetMsg, OS_MESG_NOBLOCK);
                }
                break;
            default:
                schedQueueTask(sched, (SchedTask *) msg);
                state = AVAILABLE(sched);
                if (schedChoose(sched, &rsp, &rdp, state) != state) {
                    schedRun(sched, rsp, rdp);
                }
                break;
        }
    }
}

/* @implements 0x80079760 us schedSoundReady
   WHAT IT DOES: gets a waiting sound list started
   HOW: asks a running display list to yield; the sound starts when that has happened
   WAITS: no
   entry: scheduler; exit: soundWaits, a list started */
void schedSoundReady(Scheduler *sched) {
    s32 state;
    SchedTask *rsp = NULL;
    SchedTask *rdp = NULL;

    if (sched->audioHead != NULL) {
        sched->soundWaits = TRUE;
    }
    if (sched->soundWaits && sched->rspTask != NULL) {
        schedYield(sched);
    } else {
        state = AVAILABLE(sched);
        if (schedChoose(sched, &rsp, &rdp, state) != state) {
            schedRun(sched, rsp, rdp);
        }
    }
}

/* @implements 0x80079808 us schedEmpty1
   WHAT IT DOES: nothing
   HOW: empty
   WAITS: no
   entry: nothing; exit: nothing (unreached) */
void schedEmpty1(void) {
}

/* @implements 0x80079810 us schedEmpty2
   WHAT IT DOES: nothing
   HOW: empty
   WAITS: no
   entry: nothing; exit: nothing (unreached) */
void schedEmpty2(void) {
}

/* @implements 0x80079818 us schedRetrace
   WHAT IT DOES: a retrace: ends hung lists, takes new tasks, tells the clients
   HOW: a list that ran ten retraces is given up and its processor reset; a finished frame's reply
   is held until its second retrace; sound clients hear of every second one
   WAITS: no
   entry: scheduler; exit: lists started, messages sent */
void schedRetrace(Scheduler *sched) {
    SchedTask *task = NULL;
    s32 state;
    SchedClient *client;
    SchedTask *rsp = NULL;
    SchedTask *rdp = NULL;
    u8 rspHung = FALSE;
    u8 rdpHung = FALSE;
    SchedTask *held;

    if (sched->rspTask != NULL) {
        gSchedRspWait++;
    }
    if (sched->rdpTask != NULL) {
        gSchedRdpWait++;
    }
    if (gSchedRspWait > HANG_RETRACES && sched->rspTask != NULL) {
        gSchedRspWait = 0;
        rspHung = TRUE;
        __osSpSetStatus(SP_RESET);
    } else if (sched->rspTask != NULL) {
        gSchedRspBusy = 1;
    }
    if (gSchedRdpWait > HANG_RETRACES && sched->rdpTask != NULL) {
        if (sched->rdpTask->sendsOwnReply == 0) {
            osSendMesg(sched->rdpTask->replyQueue, &gSchedHung, OS_MESG_BLOCK);
        }
        rdpHung = TRUE;
        sched->frames = 0;
        gSchedRdpWait = 0;
        __osSpSetStatus(SP_RESET);
        osDpSetStatus(DP_RESET);
    } else if (sched->rdpTask != NULL) {
        gSchedRdpBusy = 1;
    }
    if (rspHung) {
        sched->rspTask = NULL;
    }
    if (rdpHung) {
        sched->rdpTask = NULL;
    }
    while (osRecvMesg(&sched->taskQueue, (OSMesg *) &task, OS_MESG_NOBLOCK) != -1) {
        schedQueueTask(sched, task);
    }
    state = AVAILABLE(sched);
    if (schedChoose(sched, &rsp, &rdp, state) != state) {
        schedRun(sched, rsp, rdp);
    }
    gSchedRetraceCount++;
    gSchedRetraces++;
    sched->frames++;
    if (sched->heldTask != NULL && sched->frames >= 2) {
        held = sched->heldTask;
        if (held->replyQueue != NULL) {
            if (held->sendsOwnReply != 0 || held->reply != NULL) {
                osSendMesg(held->replyQueue, held->reply, OS_MESG_BLOCK);
            } else {
                osSendMesg(held->replyQueue, &gSchedDone, OS_MESG_BLOCK);
            }
        }
        sched->frames = 0;
        sched->heldTask = NULL;
    }
    for (client = sched->clients; client != NULL; client = client->next) {
        if (client->kind == CLIENT_SOUND) {
            if (gSchedRetraceCount % 2 == 0) {
                osSendMesg(client->queue, &sched->retraceMsg, OS_MESG_NOBLOCK);
                if (sched->audioHead != NULL) {
                    schedSoundReady(sched);
                }
            }
        } else if (client->kind == CLIENT_VIDEO) {
            osSendMesg(client->queue, &sched->retraceMsg, OS_MESG_NOBLOCK);
        }
    }
}

/* @implements 0x80079B44 us schedRspDone
   WHAT IT DOES: the RSP has stopped: the list is finished or has yielded
   HOW: a yielded display list goes back to the head of its queue; a sound list's time is measured
   WAITS: no
   entry: scheduler; exit: the next lists started */
void schedRspDone(Scheduler *sched) {
    SchedTask *task;
    SchedTask *rsp = NULL;
    SchedTask *rdp = NULL;
    s32 state;

    task = sched->rspTask;
    sched->rspTask = NULL;
    if (task->list.t.type == M_AUDTASK) {
        gSchedSoundEnd = osGetCount();
        gSchedSoundLast = (gSchedSoundEnd - gSchedSoundStart) * 60.0f / 468750.0f;
        gSchedSoundSum += gSchedSoundLast;
        if (gSchedSoundMax < gSchedSoundLast) {
            gSchedSoundMax = gSchedSoundLast;
        }
        if (gSchedRetraces % 1000 == 1 || gSchedRetraces % 1000 == 2) {
            gSchedSoundAverage = gSchedSoundSum / (f32) SOUND_SAMPLES;
            gSchedSoundSum = 0.0f;
            gSchedSoundMax = 0.0f;
        }
    }
    if (task->state & SCHED_YIELD) {
        if (osSpTaskYielded(&task->list)) {
            task->state |= SCHED_YIELDED;
            if ((task->flags & SCHED_KIND) == (SCHED_RSP | SCHED_RDP)) {
                task->next = sched->gfxHead;
                sched->gfxHead = task;
                if (sched->gfxTail == NULL) {
                    sched->gfxTail = task;
                }
            }
        } else {
            task->state &= ~SCHED_RSP;
            state = 0;                  /* set again below before it is read, as the one after it */
        }
        if ((task->flags & SCHED_KIND) != (SCHED_RSP | SCHED_RDP)) {
            state = 0;
        }
    } else {
        task->state &= ~SCHED_RSP;
        schedReply(sched, task);
    }
    state = AVAILABLE(sched);
    if (schedChoose(sched, &rsp, &rdp, state) != state) {
        schedRun(sched, rsp, rdp);
    }
}

/* @implements 0x80079D5C us schedRdpDone
   WHAT IT DOES: the RDP has finished a list
   HOW: replies when the RSP is done with it too
   WAITS: no
   entry: scheduler; exit: the next lists started */
void schedRdpDone(Scheduler *sched) {
    SchedTask *task;
    SchedTask *rsp = NULL;
    SchedTask *rdp = NULL;
    s32 state;

    task = sched->rdpTask;
    sched->rdpTask = NULL;
    task->state &= ~SCHED_RDP;
    schedReply(sched, task);
    state = AVAILABLE(sched);
    if (schedChoose(sched, &rsp, &rdp, state) != state) {
        schedRun(sched, rsp, rdp);
    }
}

/* @implements 0x80079DE8 us schedTaskReady
   WHAT IT DOES: whether a display list may start
   HOW: not while the last frame still waits to be shown
   WAITS: no
   entry: task or NULL; exit: the task, NULL when it has to wait */
SchedTask *schedTaskReady(SchedTask *task) {
    void *shown;

    if (task != NULL) {
        shown = osViGetCurrentFramebuffer();
        if (osViGetNextFramebuffer() != shown) {
            return NULL;
        }
        return task;
    }
    return NULL;
}

/* @implements 0x80079E40 us schedReply
   WHAT IT DOES: tells a task's owner that it is done
   HOW: a frame's last task is held back until two retraces have passed since the one before
   WAITS: when the owner's queue is full
   entry: scheduler, task; exit: 1 when no processor needs the task any more */
s32 schedReply(Scheduler *sched, SchedTask *task) {
    if ((task->state & (SCHED_RSP | SCHED_RDP)) == 0) {
        if (task->replyQueue != NULL) {
            if (task->flags & SCHED_LAST) {
                if (sched->frames < 2) {
                    sched->heldTask = task;
                    return TRUE;
                }
                if (task->sendsOwnReply != 0 || task->reply != NULL) {
                    osSendMesg(task->replyQueue, task->reply, OS_MESG_BLOCK);
                } else {
                    osSendMesg(task->replyQueue, &gSchedDone, OS_MESG_BLOCK);
                }
                sched->frames = 0;
                return TRUE;
            }
            if (task->sendsOwnReply != 0 || task->reply != NULL) {
                osSendMesg(task->replyQueue, task->reply, OS_MESG_BLOCK);
                return TRUE;
            }
            osSendMesg(task->replyQueue, &gSchedDone, OS_MESG_BLOCK);
        }
        return TRUE;
    }
    return FALSE;
}

/* @implements 0x80079F40 us schedQueueTask
   WHAT IT DOES: puts a new task at the end of its queue
   HOW: one queue for sound, one for display lists
   WAITS: no
   entry: scheduler, task; exit: the queue, the task's state */
void schedQueueTask(Scheduler *sched, SchedTask *task) {
    s32 type;

    type = task->list.t.type;
    if (type == M_AUDTASK) {
        if (sched->audioTail != NULL) {
            sched->audioTail->next = task;
        } else {
            sched->audioHead = task;
        }
        sched->audioTail = task;
    } else {
        if (sched->gfxTail != NULL) {
            sched->gfxTail->next = task;
        } else {
            sched->gfxHead = task;
        }
        sched->gfxTail = task;
    }
    task->next = NULL;
    task->state = task->flags & (SCHED_RSP | SCHED_RDP);
}

/* @implements 0x80079FA8 us schedRun
   WHAT IT DOES: starts the lists schedChoose has picked
   HOW: one that is on both processors is started once, on the RSP
   WAITS: no
   entry: scheduler, task for the RSP and for the RDP or NULL; exit: they run */
void schedRun(Scheduler *sched, SchedTask *rsp, SchedTask *rdp) {
    if (rsp != NULL) {
        if (rsp->list.t.type == M_AUDTASK) {
            osWritebackDCacheAll();
            gSchedSoundStart = osGetCount();
        }
        rsp->state &= ~(SCHED_YIELD | SCHED_YIELDED);
        osSpTaskLoad(&rsp->list);
        osSpTaskStartGo(&rsp->list);
        gSchedRspWait = 0;
        gSchedRdpWait = 0;
        sched->rspTask = rsp;
        if (rsp == rdp) {
            sched->rdpTask = rdp;
        }
    }
    if (rdp != NULL && rdp != rsp) {
        osDpSetNextBuffer(rdp->list.t.output_buff, *rdp->list.t.output_buff_size);
        sched->rdpTask = rdp;
    }
}

/* @implements 0x8007A080 us schedYield
   WHAT IT DOES: asks the running display list to stop so that sound can run
   HOW: a sound list is left alone
   WAITS: no
   entry: scheduler; exit: the task marked */
void schedYield(Scheduler *sched) {
    if (sched->rspTask->list.t.type == M_GFXTASK) {
        sched->rspTask->state |= SCHED_YIELD;
        gSchedYieldTime = osGetTime();
        osSpTaskYield();
    }
}

/* @implements 0x8007A0D4 us schedChoose
   WHAT IT DOES: picks what the free processors do next
   HOW: waiting sound first, then the oldest display list if it is ready; again until nothing
   more fits
   WAITS: no
   entry: scheduler, two places, the free processors; exit: the tasks picked, what stays free */
s32 schedChoose(Scheduler *sched, SchedTask **rsp, SchedTask **rdp, s32 available) {
    s32 left = available;
    SchedTask *gfx = sched->gfxHead;
    SchedTask *audio = sched->audioHead;

    if (sched->soundWaits && (available & SCHED_RSP)) {
        if (gfx != NULL && (gfx->flags & SCHED_PARALLEL)) {
            *rsp = gfx;
            left &= ~SCHED_RSP;
        } else {
            *rsp = audio;
            left &= ~SCHED_RSP;
            sched->soundWaits = FALSE;
            sched->audioHead = sched->audioHead->next;
            if (sched->audioHead == NULL) {
                sched->audioTail = NULL;
            }
        }
    } else if (schedTaskReady(gfx) != NULL) {
        switch (gfx->flags & SCHED_KIND) {
            case SCHED_RSP | SCHED_RDP:
                if (gfx->state & SCHED_YIELDED) {
                    if (available & SCHED_RSP) {
                        *rsp = gfx;
                        left &= ~SCHED_RSP;
                        if (gfx->state & SCHED_RDP) {
                            *rdp = gfx;
                            left &= ~SCHED_RDP;
                        }
                        sched->gfxHead = sched->gfxHead->next;
                        if (sched->gfxHead == NULL) {
                            sched->gfxTail = NULL;
                        }
                    }
                } else {
                    if (available == (SCHED_RSP | SCHED_RDP)) {
                        *rsp = *rdp = gfx;
                        left &= ~(SCHED_RSP | SCHED_RDP);
                        sched->gfxHead = sched->gfxHead->next;
                        if (sched->gfxHead == NULL) {
                            sched->gfxTail = NULL;
                        }
                    }
                }
                break;
            case SCHED_RSP:
            case SCHED_RSP | SCHED_DRAM:
            case SCHED_RSP | SCHED_RDP | SCHED_DRAM:
                if (gfx->state & SCHED_RSP) {
                    if (available & SCHED_RSP) {
                        *rsp = gfx;
                        left &= ~SCHED_RSP;
                    }
                }
                if (gfx->state & SCHED_RDP) {
                    if (left & SCHED_RDP) {
                        *rdp = gfx;
                        left &= ~SCHED_RDP;
                        sched->gfxHead = sched->gfxHead->next;
                        if (sched->gfxHead == NULL) {
                            sched->gfxTail = NULL;
                        }
                    }
                }
                break;
            case SCHED_RDP:
            case SCHED_RDP | SCHED_DRAM:
            default:
                break;
        }
    }
    if (left != available) {
        left = schedChoose(sched, rsp, rdp, left);
    }
    return left;
}

/* @implements 0x8007A2D0 us schedSetSegment
   WHAT IT DOES: says in a display list where a segment begins
   HOW: one moveword command
   WAITS: no
   entry: display list, segment, address; exit: the list one command on */
void schedSetSegment(Gfx **dlist, s32 segment, u32 address) {
    gMoveWd((*dlist)++, 6, segment * 4, OS_K0_TO_PHYSICAL(address));
}
