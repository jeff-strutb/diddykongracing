/* stackcheck.c: the thread that does the cartridge's DMA requests one after another. It is the
 * system library's own, compiled with the game so that its stack could be made 256 bytes small.
 */
#include "ultra.h"

#define PI_STACK_WORDS 32
#define PI_MESSAGE 0x22222222

extern OSDevMgr gPiManager;
extern OSThread gPiThread;
extern u64 gPiStack[PI_STACK_WORDS];
extern OSMesgQueue gPiEventQueue;
extern OSMesg gPiEventMsgs[1];
extern OSMesgQueue __osPiAccessQueue;          /* who may use the interface */
extern u32 __osPiAccessQueueEnabled;                  /* whether that queue is made */

void __osPiCreateAccessQueue(void);
s32 osEPiRawStartDma(struct OSPiHandle_s *handle, s32 direction, u32 devAddr, void *dramAddr, u32 size);
void __osDevMgrMain(void *arg);

/* @implements 0x800C6000 us piCreateManager
   WHAT IT DOES: starts the thread that serves DMA requests
   HOW: only the first call does anything; the caller runs at the thread's priority meanwhile
   WAITS: no
   entry: priority, queue for requests, its messages and their number; exit: gPiManager */
void piCreateManager(OSPri priority, OSMesgQueue *queue, OSMesg *messages, s32 count) {
    u32 mask;
    OSPri oldPriority;
    OSPri ownPriority;

    if (!gPiManager.active) {
        osCreateMesgQueue(queue, messages, count);
        osCreateMesgQueue(&gPiEventQueue, gPiEventMsgs, 1);
        if (!__osPiAccessQueueEnabled) {
            __osPiCreateAccessQueue();
        }
        osSetEventMesg(OS_EVENT_PI, &gPiEventQueue, (OSMesg) PI_MESSAGE);
        oldPriority = -1;
        ownPriority = osGetThreadPri(NULL);
        if (ownPriority < priority) {
            oldPriority = ownPriority;
            osSetThreadPri(NULL, priority);
        }
        mask = __osDisableInt();
        gPiManager.active = TRUE;
        gPiManager.thread = &gPiThread;
        gPiManager.cmdQueue = queue;
        gPiManager.evtQueue = &gPiEventQueue;
        gPiManager.acsQueue = &__osPiAccessQueue;
        gPiManager.dma = osPiRawStartDma;
        gPiManager.edma = osEPiRawStartDma;
        osCreateThread(&gPiThread, 0, __osDevMgrMain, &gPiManager, &gPiStack[PI_STACK_WORDS], priority);
        osStartThread(&gPiThread);
        __osRestoreInt(mask);
        if (oldPriority != -1) {
            osSetThreadPri(NULL, oldPriority);
        }
    }
}
