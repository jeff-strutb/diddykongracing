/* audiomgr.c: the audio thread. Every retrace it hands the last finished buffer to the audio
 * interface and builds the next one's task; it also brings the samples in from the ROM through
 * fifty small buffers.
 */
#include "game.h"
#include "sched.h"
#include "audio.h"

#define ASSET_AUDIO_TABLE 38
#define ASSET_AUDIO 39
#define AUDIO_COLOUR 0xFFFFFF
#define AUDIO_REVERB 8          /* in the offset table: the reverb's parameters */
#define AUDIO_END 9

#define OUTPUT_RATE 22050
#define CMD_LISTS 2
#define CMD_LIST_SIZE 0xA000
#define OUTPUT_BUFFERS 3
#define OUTPUT_END 0x803FFE00   /* the output buffers end here, above the main memory pool's use */
#define DMA_BUFFERS 50
#define DMA_BUFFER_LENGTH 1024
#define FRAME_LAG 1
#define EXTRA_SAMPLES 96
#define MESSAGES 8
#define STACK_WORDS 0x600
#define THREAD_AUDIO 4
#define M_AUDTASK 2
#define OS_TASK_DP_WAIT 2
#define UCODE_DATA_SIZE 2048
#define MSG_RETRACE 1
#define MSG_PRE_RESET 4
#define MSG_QUIT 10

/* One output buffer and the task that fills it: 0x78 bytes */
typedef struct {
    s16 *data;                  /* 0x00 */
    s16 frameSamples;           /* 0x04 */
    SchedTask task;             /* 0x08 */
} AudioInfo;

typedef struct {
    s16 type;
} AudioMessage;

typedef struct {
    Acmd *cmdLists[CMD_LISTS];          /* 0x000 */
    AudioInfo *info[OUTPUT_BUFFERS];    /* 0x008 */
    OSThread thread;                    /* 0x018 */
    OSMesgQueue frameQ;                 /* 0x1C8 */
    OSMesg frameMessages[MESSAGES];     /* 0x1E0 */
    OSMesgQueue replyQ;                 /* 0x200 */
    OSMesg replyMessages[MESSAGES];     /* 0x218 */
    ALGlobals globals;                  /* 0x238 */
} AudioManager;

typedef struct {
    ALLink node;                /* 0x00 */
    u32 startAddr;              /* 0x08 */
    u32 lastFrame;              /* 0x0C */
    u8 *ptr;                    /* 0x10 */
} DmaBuffer;

typedef struct {
    u8 initialized;             /* 0x00 */
    DmaBuffer *firstUsed;       /* 0x04 */
    DmaBuffer *firstFree;       /* 0x08 */
} DmaState;

extern Scheduler *gAudioScheduler;
extern ALHeap *gAudioManagerHeap;
extern AudioManager gAudioManager;
extern SchedClient gAudioClient;
extern u64 gAudioStack[STACK_WORDS];
extern DmaState gDmaState;
extern DmaBuffer gDmaBuffers[DMA_BUFFERS];
extern u32 gAudioMinFrameSize;
extern u32 gAudioFrameSize;
extern u32 gAudioMaxFrameSize;
extern s32 gAudioCmdCount;
extern s16 gAudioCheckOffset;
extern OSIoMesg gDmaIoMessages[DMA_BUFFERS];
extern OSMesgQueue gDmaQ;
extern OSMesg gDmaMessages[DMA_BUFFERS];
extern s32 gVideoRefreshRate;                  /* retraces a second */
extern u32 gAudioFrame;
extern u32 gDmaNext;
extern u32 gAudioCmdList;
extern s8 gAudioCheckFailed;
extern s32 gAudioCheckSum;
extern s32 gAudioCheckSize;
extern s16 *gAudioLastData;
extern s32 gAudioLastSize;
extern u8 gRspBootStart[];              /* the RSP's boot code */
extern u8 gRspBootEnd[];              /* its end */
extern u8 gAudioMicrocode[];              /* the audio microcode */
extern u8 gAudioMicrocodeData[];                 /* its data */

void *romLoadFile(u32 asset);
s32 romLoadPart(u32 asset, void *dest, s32 offset, s32 size);
void *memAllocSafe(s32 size, u32 colour);
void *memAllocAt(s32 size, u8 *address, u32 colour);
void memFree(void *data);
s32 randomRange(s32 min, s32 max);
void raceUpdatePlaces(s32 ticks);
void schedAddClient(Scheduler *sched, SchedClient *client, OSMesgQueue *msgQ, u8 kind);
OSMesgQueue *schedTaskQueue(Scheduler *sched);
Acmd *synthFrame(Acmd *cmdList, s32 *cmdLen, s16 *outBuf, s32 outLen);

void audioManagerMain(void *arg);
void audioBuildFrame(AudioInfo *info, AudioInfo *lastInfo);
void audioFrameDone(AudioInfo *info);
s32 audioDma(s32 addr, s32 len, void *state);
ALDMAproc audioDmaNew(DmaState **state);
void audioDmaAge(void);

/* @implements 0x80002660 us audioManagerInit
   WHAT IT DOES: makes the synthesizer, the buffers and the audio thread
   HOW: samples in a frame from the output rate and the retraces, rounded up to 16; adds the bytes
        of raceUpdatePlaces up and compares: a changed program detunes the output
   WAITS: no
   entry: the synthesizer's configuration, the thread's priority, the scheduler; exit: the thread is not started */
void audioManagerInit(ALSynConfig *c, OSPri pri, Scheduler *sched) {
    f32 frameSize;
    s32 *table;
    u8 *output;
    s32 size;
    u8 *params;
    s32 i;
    s32 sum;
    u8 *code;

    gAudioScheduler = sched;
    gAudioManagerHeap = c->heap;
    c->dmaproc = audioDmaNew;
    c->outputRate = osAiSetFrequency(OUTPUT_RATE);
    frameSize = (f32) c->outputRate * 2 / gVideoRefreshRate;
    gAudioFrameSize = (s32) frameSize;
    if (gAudioFrameSize < frameSize) {
        gAudioFrameSize++;
    }
    if (gAudioFrameSize & 0xF) {
        gAudioFrameSize = (gAudioFrameSize & ~0xF) + 16;
    }
    gAudioMinFrameSize = gAudioFrameSize - 16;
    gAudioMaxFrameSize = gAudioFrameSize + EXTRA_SAMPLES + 16;
    if (c->fxType[0] == AL_FX_CUSTOM) {
        table = romLoadFile(ASSET_AUDIO_TABLE);
        size = table[AUDIO_END] - table[AUDIO_REVERB];
        params = memAllocSafe(size, AUDIO_COLOUR);
        romLoadPart(ASSET_AUDIO, params, table[AUDIO_REVERB], size);
        c->params[0] = (s32 *) params;
        c->params[1] = NULL;
        alInit(&gAudioManager.globals, c);
        memFree(params);
    } else {
        alInit(&gAudioManager.globals, c);
    }
    gDmaBuffers[0].node.prev = NULL;
    gDmaBuffers[0].node.next = NULL;
    for (i = 0; i < DMA_BUFFERS - 1; i++) {
        alLink(&gDmaBuffers[i + 1].node, &gDmaBuffers[i].node);
        gDmaBuffers[i].ptr = alHeapAlloc(c->heap, 1, DMA_BUFFER_LENGTH);
    }
    gDmaBuffers[i].ptr = alHeapAlloc(c->heap, 1, DMA_BUFFER_LENGTH);
    gAudioCheckOffset = 1024;
    sum = (s32) raceUpdatePlaces - gAudioCheckOffset;
    gAudioCheckFailed = FALSE;
    code = (u8 *) (gAudioCheckOffset + sum);
    i = 0;
    sum = 0;
    for (; i < gAudioCheckSize; i++) {
        sum += code[i];
        gAudioCheckOffset++;
    }
    if (sum != gAudioCheckSum) {
        gAudioCheckFailed = TRUE;
    }
    for (i = 0; i < CMD_LISTS; i++) {
        gAudioManager.cmdLists[i] = alHeapAlloc(c->heap, 1, CMD_LIST_SIZE);
    }
    output = memAllocAt(gAudioMaxFrameSize * 4 * OUTPUT_BUFFERS,
                        (u8 *) (OUTPUT_END - gAudioMaxFrameSize * 4 * OUTPUT_BUFFERS), AUDIO_COLOUR);
    for (i = 0; i < OUTPUT_BUFFERS; i++) {
        gAudioManager.info[i] = alHeapAlloc(c->heap, 1, sizeof(AudioInfo));
        gAudioManager.info[i]->data = (s16 *) output;
        output += gAudioMaxFrameSize * 4;
    }
    osCreateMesgQueue(&gAudioManager.replyQ, gAudioManager.replyMessages, MESSAGES);
    osCreateMesgQueue(&gAudioManager.frameQ, gAudioManager.frameMessages, MESSAGES);
    osCreateMesgQueue(&gDmaQ, gDmaMessages, DMA_BUFFERS);
    osCreateThread(&gAudioManager.thread, THREAD_AUDIO, audioManagerMain, NULL, &gAudioStack[STACK_WORDS], pri);
}

/* @implements 0x80002A50 us audioManagerStart
   WHAT IT DOES: starts the audio thread
   HOW: with the system
   WAITS: no
   entry: nothing; exit: nothing */
void audioManagerStart(void) {
    osStartThread(&gAudioManager.thread);
}

/* @implements 0x80002A74 us audioManagerStop
   WHAT IT DOES: stops the audio thread
   HOW: with the system
   WAITS: no
   entry: nothing; exit: nothing */
void audioManagerStop(void) {
    osStopThread(&gAudioManager.thread);
}

/* @implements 0x80002A98 us audioManagerMain
   WHAT IT DOES: the audio thread
   HOW: a frame for each retrace: builds it, waits for the task, looks after the DMA
   WAITS: for the scheduler's messages
   entry: nothing; exit: at the quit message, after closing the library */
void audioManagerMain(void *arg) {
    s32 done;
    AudioMessage *msg;
    AudioInfo *lastInfo;

    done = FALSE;
    msg = NULL;
    lastInfo = NULL;
    schedAddClient(gAudioScheduler, &gAudioClient, &gAudioManager.frameQ, 1);
    while (!done) {
        osRecvMesg(&gAudioManager.frameQ, (OSMesg *) &msg, OS_MESG_BLOCK);
        switch (msg->type) {
            case MSG_RETRACE:
                audioBuildFrame(gAudioManager.info[gAudioFrame % OUTPUT_BUFFERS], lastInfo);
                osRecvMesg(&gAudioManager.replyQ, (OSMesg *) &lastInfo, OS_MESG_BLOCK);
                audioFrameDone(lastInfo);
                break;
            case MSG_PRE_RESET:
                break;
            case MSG_QUIT:
                done = TRUE;
                break;
        }
    }
    alClose(&gAudioManager.globals);
}

/* @implements 0x80002C00 us audioBuildFrame
   WHAT IT DOES: plays the last buffer and sends the task for the next to the scheduler
   HOW: makes as many samples as keep the interface a little ahead; a failed check gives a random
        output rate each frame
   WAITS: no
   entry: the buffer to fill, the filled one or NULL; exit: the command list is swapped */
void audioBuildFrame(AudioInfo *info, AudioInfo *lastInfo) {
    s16 *output;
    Acmd *end;
    SchedTask *task;
    u32 samplesLeft;
    s16 *data;
    s32 bytes;

    audioDmaAge();
    output = (s16 *) osVirtualToPhysical(info->data);
    if (lastInfo != NULL) {
        data = lastInfo->data;
        gAudioLastData = data;
        bytes = lastInfo->frameSamples << 2;
        gAudioLastSize = bytes;
        osAiSetNextBuffer(data, bytes);
        if (gAudioCheckFailed) {
            osAiSetFrequency(randomRange(0, 10000) + OUTPUT_RATE);
        }
    }
    samplesLeft = osAiGetLength() >> 2;
    info->frameSamples = (gAudioFrameSize - samplesLeft + EXTRA_SAMPLES + 16) & ~0xF;
    if (info->frameSamples < gAudioMinFrameSize) {
        info->frameSamples = gAudioMinFrameSize;
    }
    end = synthFrame(gAudioManager.cmdLists[gAudioCmdList], &gAudioCmdCount, output, info->frameSamples);
    task = &info->task;
    task->next = NULL;
    task->replyQueue = &gAudioManager.replyQ;
    task->reply = info;
    task->flags = SCHED_RSP;
    task->colourA = -1;
    task->levelA = 255;
    task->colourB = 0;
    task->levelB = 0;
    task->list.t.data_ptr = (u64 *) gAudioManager.cmdLists[gAudioCmdList];
    task->list.t.data_size = (end - gAudioManager.cmdLists[gAudioCmdList]) * sizeof(Acmd);
    task->list.t.type = M_AUDTASK;
    task->list.t.ucode_boot = (u64 *) gRspBootStart;
    task->list.t.ucode_boot_size = gRspBootEnd - gRspBootStart;
    task->list.t.flags = OS_TASK_DP_WAIT;
    task->list.t.ucode = (u64 *) gAudioMicrocode;
    task->list.t.ucode_data = (u64 *) gAudioMicrocodeData;
    task->list.t.ucode_data_size = UCODE_DATA_SIZE;
    task->list.t.yield_data_ptr = NULL;
    task->list.t.yield_data_size = 0;
    task->task_6C = 1;
    osSendMesg(schedTaskQueue(gAudioScheduler), task, OS_MESG_NOBLOCK);
    gAudioCmdList ^= 1;
}

/* @implements 0x80002DF8 us audioFrameDone
   WHAT IT DOES: looks whether the interface ran dry
   HOW: nothing is done about it; the first frames do not count
   WAITS: no
   entry: the finished buffer; exit: nothing */
void audioFrameDone(AudioInfo *info) {
    static s32 gAudioFirstTime = 1; /* at 0x800DC6A0 */
    u32 samplesLeft;

    samplesLeft = osAiGetLength() >> 2;
    if (samplesLeft == 0 && !gAudioFirstTime) {
        gAudioFirstTime = FALSE;
    }
}

/* @implements 0x80002E38 us audioDma
   WHAT IT DOES: gives the address of samples, bringing them in from the ROM if need be
   HOW: looks through the buffers in use, in the order of their addresses; takes a free one if
        none holds the samples
   WAITS: no: the samples arrive before the RSP reads them
   entry: the ROM address and length; exit: the physical address.
   The original's fault: with no free buffer it gives an old one, whatever it holds. */
s32 audioDma(s32 addr, s32 len, void *state) {
    void *found;
    s32 delta;
    s32 addrEnd;
    s32 buffEnd;
    DmaBuffer *buffer;
    DmaBuffer *last;
    s32 unused;

    last = NULL;
    delta = addr & 1;
    buffer = gDmaState.firstUsed;
    while (buffer != NULL) {
        addrEnd = addr + len;
        buffEnd = buffer->startAddr + DMA_BUFFER_LENGTH;
        if (buffer->startAddr > (u32) addr) {
            break;
        } else if (addrEnd <= buffEnd) {
            buffer->lastFrame = gAudioFrame;
            found = buffer->ptr + addr - buffer->startAddr;
            return osVirtualToPhysical(found);
        }
        last = buffer;
        buffer = (DmaBuffer *) buffer->node.next;
    }
    buffer = gDmaState.firstFree;
    if (buffer == NULL && last == NULL) {
        last = gDmaState.firstUsed;
    }
    if (buffer == NULL) {
        return osVirtualToPhysical(last->ptr) + delta;
    }
    gDmaState.firstFree = (DmaBuffer *) buffer->node.next;
    alUnlink(&buffer->node);
    if (last != NULL) {
        alLink(&buffer->node, &last->node);
    } else if (gDmaState.firstUsed != NULL) {
        last = gDmaState.firstUsed;
        gDmaState.firstUsed = buffer;
        buffer->node.next = &last->node;
        buffer->node.prev = NULL;
        last->node.prev = &buffer->node;
    } else {
        gDmaState.firstUsed = buffer;
        buffer->node.next = NULL;
        buffer->node.prev = NULL;
    }
    found = buffer->ptr;
    addr -= delta;
    buffer->startAddr = addr;
    buffer->lastFrame = gAudioFrame;
    osPiStartDma(&gDmaIoMessages[gDmaNext++], OS_MESG_PRI_HIGH, OS_READ, addr, found, DMA_BUFFER_LENGTH, &gDmaQ);
    return osVirtualToPhysical(found) + delta;
}

/* @implements 0x80003008 us audioDmaNew
   WHAT IT DOES: gives the synthesizer its way to the samples
   HOW: all voices share one set of buffers, made ready at the first call
   WAITS: no
   entry: where the state goes; exit: audioDma */
ALDMAproc audioDmaNew(DmaState **state) {
    if (!gDmaState.initialized) {
        gDmaState.firstUsed = NULL;
        gDmaState.firstFree = &gDmaBuffers[0];
        gDmaState.initialized = TRUE;
    }
    *state = &gDmaState;
    return audioDma;
}

/* @implements 0x80003040 us audioDmaAge
   WHAT IT DOES: takes the DMA's messages and frees the buffers not used in the last frame
   HOW: the frame each was last wanted in
   WAITS: no
   entry: nothing; exit: the next frame's number */
void audioDmaAge(void) {
    u32 i;
    OSIoMesg *message;
    DmaBuffer *buffer;
    DmaBuffer *next;

    message = NULL;
    for (i = 0; i < gDmaNext; i++) {
        osRecvMesg(&gDmaQ, (OSMesg *) &message, OS_MESG_NOBLOCK);
    }
    buffer = gDmaState.firstUsed;
    while (buffer != NULL) {
        next = (DmaBuffer *) buffer->node.next;
        if (buffer->lastFrame + FRAME_LAG < gAudioFrame) {
            if (gDmaState.firstUsed == buffer) {
                gDmaState.firstUsed = (DmaBuffer *) buffer->node.next;
            }
            alUnlink(&buffer->node);
            if (gDmaState.firstFree != NULL) {
                alLink(&buffer->node, &gDmaState.firstFree->node);
            } else {
                gDmaState.firstFree = buffer;
                buffer->node.next = NULL;
                buffer->node.prev = NULL;
            }
        }
        buffer = next;
    }
    gDmaNext = 0;
    gAudioFrame++;
}
