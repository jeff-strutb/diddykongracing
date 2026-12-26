/* displayList.cpp: how display lists reach the geometry engine. While a frame is made, each piece of it writes a list
   and hands it to a queue; at the end of the frame the queue is closed, and at the next picture the hardware gets one list
   after the other by DMA, each started by the end of the one before. There are two queues and two stores of 0xF200 bytes,
   one filled while the other is drawn. A queue holds two rows, one from its start and one from its end: a scene over both
   screens draws one half of the lists for each. Lists that stay the same are kept on the heap and freed when they were not
   used for two frames. */
#include "ds.h"
#include "nitro.h"
#include "texture.h"

extern "C" {

#define QUEUE_LISTS 220
#define KEPT_LISTS 110
#define UPLOADS 350
#define FRAME_BYTES 0xF200
#define DMA_ASYNC_BYTES 180                                     /* shorter lists are not worth an interrupt */
#define LIST_DMA 2
#define SENDING 3
#define SENT 6

typedef struct { u16 high, low; u16 words; } QueueItem;         /* the address in two halves */
typedef struct {
    s16 head, tail;                                             /* 00: the next free ones of the two rows */
    s16 headSent, tailSent;                                     /* 04 */
    QueueItem item[QUEUE_LISTS];                                /* 08 */
} ListQueue;                                                    /* 530 */
typedef struct {
    ListQueue queue[2];                                         /* 000 */
    ListQueue *sending;                                         /* A60 */
    u8 shown;                                                   /* A64: number of the queue that is drawn */
    u8 ready;                                                   /* A65: the other one is closed */
    u8 rows;                                                    /* A66: 1 lists go to the head row, 2 to the tail row */
    u8 padA67;
    void *heap;                                                 /* A68 */
} DrawLists;
extern DrawLists gDrawLists;

typedef struct { u8 data[FRAME_BYTES]; s32 used; s32 unused; } FrameList;
extern FrameList gFrameLists[2];

typedef struct {
    void *data;                                                 /* 00 */
    s16 *owner;                                                 /* 04: where its number is kept; -1 is written there */
    u16 words;                                                  /* 08 */
    s16 next;                                                   /* 0A: the next free one */
} KeptList;                                                     /* 0C */
typedef struct {
    KeptList list[KEPT_LISTS];                                  /* 000 */
    s8 age[KEPT_LISTS];                                         /* 528: frames since each was drawn */
    s16 free;                                                   /* 596: the first free one; -1 none */
} KeptLists;                                                    /* 598 */
extern KeptLists gKeptLists;

typedef struct {
    const void *src;                                            /* 00 */
    u16 dest, size;                                             /* 04: in 16 bytes */
    u8 wait;                                                    /* 08: frames before it goes */
    u8 kind;                                                    /* 09: 0 texture, 1 palette */
} Upload;                                                       /* 0C */
extern Upload gUploadRing[UPLOADS];
extern struct { s16 first, palettes, textures, last; } gUploads;     /* the ring; between them what texture.cpp counts */

extern volatile s32 gListSending;                               /* SENDING or SENT; its first byte alone is looked at */
#define LIST_SENDING_BYTE (*(volatile u8 *) &gListSending)

typedef void (*UploadLoader)(const void *src, u32 dest, u32 size);
extern const UploadLoader gUploadLoaders[2];                    /* GX_LoadTex, GX_LoadTexPltt */
s32 fxWrap(s32 x, s32 low, s32 high);                    /* turned round between */
void *heapAllocFull(u32 size, s32 align, s32 tag, void *heap);
void heapFree(void *p);

void drawListsSendHead(void *arg);
void drawListsSendTail(void *arg);
void queueAdd(const void *data, s32 words);
void keptListFree(s16 id);

/* @implements itcm:01FFC6E8 ds texturesUpload
   loads what waits for video memory, in order, up to the first that has to wait; each after that waits a frame less */
void texturesUpload(void) {
    const UploadLoader load[2] = { gUploadLoaders[0], gUploadLoaders[1] };
    s32 count = fxWrap(gUploads.last - gUploads.first, 0, UPLOADS - 1);
    u32 oldDma;
    s32 i;

    GX_BeginLoadTex();
    GX_BeginLoadTexPltt();
    oldDma = GXi_DmaId;
    GX_SetDefaultDMA(LIST_DMA);
    i = gUploads.first;
    while (count != 0) {
        Upload *upload = &gUploadRing[i];
        if (upload->wait != 0)
            break;
        load[upload->kind](upload->src, upload->dest << 4, upload->size << 4);
        i++;
        while (i > UPLOADS - 1)
            i -= UPLOADS;
        count--;
    }
    GX_SetDefaultDMA(oldDma);
    GX_EndLoadTex();
    GX_EndLoadTexPltt();
    gUploads.first = i;
    while (count != 0) {
        gUploadRing[i].wait--;
        i++;
        while (i > UPLOADS - 1)
            i -= UPLOADS;
        count--;
    }
}

/* @implements itcm:01FFC7C4 ds drawListBegin
   a display list for this frame alone */
void drawListBegin(GXDLInfo *list) {
    s32 n = gDrawLists.shown ^ 1;

    G3_BeginMakeDL(list, gFrameLists[n].data + gFrameLists[n].used, 0xF000 - gFrameLists[n].used);
}

/* @implements itcm:01FFC7FC ds drawListEnd
   it will be drawn after those before it */
void drawListEnd(GXDLInfo *list) {
    FrameList *frame = &gFrameLists[gDrawLists.shown ^ 1];
    s32 size = G3_EndMakeDL(list);

    queueAdd(frame->data + frame->used, size >> 2);
    frame->used += size;
}

/* @implements itcm:01FFC83C ds keptListBegin
   a display list that is kept while it is drawn; id gets its number, or -1 when there is no room. A mistake of the game: when
   the heap is full the number is lost for good */
void keptListBegin(s32 size, s16 *id, GXDLInfo *list) {
    s16 *first = &gKeptLists.free;
    s32 n = *first;

    if (n != -1) {
        *first = gKeptLists.list[n].next;
        gKeptLists.list[n].data = heapAllocFull(size, 0x20, 0x16, gDrawLists.heap);
        if (gKeptLists.list[n].data != NULL) {
            gKeptLists.list[n].words = size >> 2;
            gKeptLists.list[n].owner = id;
            *id = n;
            G3_BeginMakeDL(list, gKeptLists.list[n].data, size);
        } else {
            *id = -1;
        }
    } else {
        *id = -1;
    }
}

/* @implements itcm:01FFC8B4 ds keptListForget
   its owner goes: nothing is written to him when the list is freed */
void keptListForget(s32 id) {
    gKeptLists.list[id].owner = NULL;
}

/* @implements itcm:01FFC8C4 ds keptListDraw */
void keptListDraw(s32 id) {
    KeptList *list = &gKeptLists.list[id];

    gKeptLists.age[id] = 0;
    queueAdd(list->data, list->words);
}

/* @implements itcm:01FFC8E8 ds keptListKeep
   as if it had been drawn */
void keptListKeep(s32 id) {
    if (id != -1)
        gKeptLists.age[id] = 0;
}

/* @implements itcm:01FFC8FC ds keptListEnd */
void keptListEnd(s32 id, GXDLInfo *list) {
    gKeptLists.list[id].words = G3_EndMakeDL(list) >> 2;
}

/* @implements itcm:01FFC918 ds drawListsSetRows
   which halves of a tall scene the lists that follow belong to: 1 the first, 2 the second, or both */
void drawListsSetRows(s32 rows) {
    gDrawLists.rows = rows;
}

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements itcm:01FFC924 ds drawListsSendHead
   sends the lists of the head row: short ones at once, a long one by a DMA whose end calls this again */
asm void drawListsSendHead(void *arg) {
    stmdb sp!, {r4, r5, r6, lr}
    ldr r1, =gListSending
    ldr r5, =gDrawLists
    mov r0, #SENDING
    ldr r5, [r5, #0xA60]
    str r0, [r1]
    ldrh r4, [r5]
    ldr r6, =MI_SendGXCommand
next:
    ldrh r1, [r5, #4]
    mov r0, #6
    cmp r1, r4
    bge done
    add r2, r5, #8
    smlabb r3, r1, r0, r2
    add r1, r1, #1
    strh r1, [r5, #4]
    ldrh r0, [r3, #2]
    ldrh r2, [r3, #4]
    ldrh r3, [r3]
    mov r2, r2, lsl #2
    orr r1, r0, r3, lsl #16
    cmp r2, #DMA_ASYNC_BYTES
    mov r0, #LIST_DMA
    ble short_list
    ldr r6, =MI_SendGXCommandAsync
    ldr r3, =drawListsSendHead
    blx r6
    ldmia sp!, {r4, r5, r6, pc}
short_list:
    blx r6
    b next
done:
    ldr r1, =gListSending
    mov r0, #SENT
    str r0, [r1]
    ldmia sp!, {r4, r5, r6, pc}
}

#else

/* the ROM leaves the fifth argument, what the callback is given, as it finds it: the callback does not look at it */
typedef void (*SendShort)(u32 dma, const void *data, u32 size, MIDmaCallback callback);

void drawListsSendHead(void *arg) {
    ListQueue *queue = gDrawLists.sending;
    s32 count;

    gListSending = SENDING;
    count = (u16) queue->head;                                  /* read once, both without a sign */
    while ((u16) queue->headSent < count) {
        QueueItem *item = &queue->item[queue->headSent++];
        const void *data = (const void *) (item->high << 16 | item->low);
        u32 size = item->words << 2;
        if (size > DMA_ASYNC_BYTES) {
            ((SendShort) MI_SendGXCommandAsync)(LIST_DMA, data, size, drawListsSendHead);
            return;
        }
        MI_SendGXCommand(LIST_DMA, data, size);
    }
    gListSending = SENT;
}

#endif

/* @implements itcm:01FFC9C0 ds drawListsSendTail
   the same for the tail row, which runs down */
void drawListsSendTail(void *arg) {
    ListQueue *queue = gDrawLists.sending;

    while (queue->tailSent > queue->tail) {
        QueueItem *item = &queue->item[queue->tailSent];
        queue->tailSent--;
        u32 words = item->words;
        const void *data = (const void *) (item->high << 16 | item->low);
        u32 size = words << 2;
        LIST_SENDING_BYTE = SENDING;
        if (size > DMA_ASYNC_BYTES) {
            MI_SendGXCommandAsync(LIST_DMA, data, size, drawListsSendTail, NULL);
            return;
        }
        MI_SendGXCommand(LIST_DMA, data, size);
    }
    LIST_SENDING_BYTE = SENT;
}

#pragma thumb on

/* @implements itcm:01FFCA70 ds drawListsSend
   once for each picture. 1: load textures and send the head row, else the tail row; 2: take the queue that was
   closed last, if there is one */
void drawListsSend(s32 what) {
    s32 head;

    if (LIST_SENDING_BYTE == SENDING)
        return;
    LIST_SENDING_BYTE = SENDING;
    head = what & 1;
    if (head)
        texturesUpload();
    if ((what & 2) && gDrawLists.ready) {
        gDrawLists.shown ^= 1;
        gDrawLists.sending = &gDrawLists.queue[gDrawLists.shown];
        gDrawLists.ready = FALSE;
    }
    if (head) {
        gDrawLists.sending->headSent = 0;
        drawListsSendHead(NULL);
    } else {
        gDrawLists.sending->tailSent = QUEUE_LISTS - 1;
        drawListsSendTail(NULL);
    }
}

/* @implements itcm:01FFCAE8 ds drawListsOpen
   begins a frame; FALSE when the last one was not taken yet. Kept lists not drawn for two frames go */
BOOL drawListsOpen(void) {
    ListQueue *queue;
    s8 *kept;

    if (gDrawLists.ready)
        return FALSE;
    kept = gKeptLists.age;
    for (s32 i = 0; i < KEPT_LISTS; i++) {
        s32 age = *kept;
        if (age < 2) {
            age++;
            *kept = age;
            if (age == 2)
                keptListFree(i);
        }
        kept++;
    }
    queue = &gDrawLists.queue[gDrawLists.shown ^ 1];
    queue->head = 0;
    queue->tail = QUEUE_LISTS - 1;
    gDrawLists.rows = 0xFF;
    gFrameLists[gDrawLists.shown ^ 1].used = 0;
    return TRUE;
}

/* @implements itcm:01FFCB64 ds drawListsClose */
void drawListsClose(void) {
    DC_StoreAll();
    gDrawLists.ready = TRUE;
}

/* @implements itcm:01FFCB78 ds queueAdd */
void queueAdd(const void *data, s32 words) {
    ListQueue *queue = &gDrawLists.queue[gDrawLists.shown ^ 1];

    if (words > 0) {
        s32 rows = gDrawLists.rows;
        if (rows & 1) {
            QueueItem *item = &queue->item[queue->head++];
            item->high = (u32) data >> 16;
            item->low = (u32) data;
            item->words = words;
        }
        if (rows & 2) {
            QueueItem *item = &queue->item[queue->tail--];
            item->high = (u32) data >> 16;
            item->low = (u32) data;
            item->words = words;
        }
    }
}

/* @implements itcm:01FFCBE4 ds keptListFree */
void keptListFree(s16 id) {
    KeptList *list = &gKeptLists.list[id];
    s16 *first;

    if (list->data != NULL) {
        heapFree(list->data);
        list->data = NULL;
    }
    if (gKeptLists.list[id].owner != NULL && *gKeptLists.list[id].owner == id)
        *gKeptLists.list[id].owner = -1;
    first = &gKeptLists.free;
    if (*first == -1) {
        *first = id;
        gKeptLists.list[id].next = -1;
    } else {
        gKeptLists.list[id].next = *first;
        *first = id;
    }
}

}
