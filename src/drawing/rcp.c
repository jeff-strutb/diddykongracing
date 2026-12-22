/* rcp.c: hands display lists to the scheduler, clears or fills the screen at a frame's start, and
 * draws textures as rectangles.
 */
#include "sched.h"
#include "game.h"
#include "menu.h"

#define STACK_SIZE 0x400
#define OUTPUT_SIZE 0x1800
#define YIELD_SIZE 0xA00
#define UCODE_DATA_SIZE 0x800
#define SEGMENT_FRAME 0x01000000        /* the frame buffer's and the depth buffer's segments */
#define SEGMENT_DEPTH 0x02000000
#define DEPTH_FAR 0xFFFCFFFC
#define DP_BUSY 0x100
#define FLIP_X 0x1000
#define FLIP_Y 0x2000
#define DEBUG_COLOUR 0xFF0000FF
#define G_SETDEPTHIMG 0xfe
#define G_RM_OPAQUE 0x0C080000
#define G_RM_OPAQUE2 0x03024000

extern u8 gRspBootStart[];              /* the RSP's start program */
extern u8 gRspBootEnd[];              /* its end */
extern u8 gGfxDramMicrocode[];              /* two graphics programs and their data */
extern u8 gGfxMicrocode[];
extern u8 gGfxDramMicrocodeData[];
extern u8 gGfxMicrocodeData[];

extern u64 gGfxTaskStack[STACK_SIZE / 8];
extern u64 gGfxTaskOutput[];                /* what an RSP program would hand over in memory */
extern OSMesgQueue gRcpWaitQueue;
extern OSMesg gRcpWaitMsgs[1];
extern OSMesgQueue gRcpUnusedQueue;
extern OSMesgQueue gRcpDoneQueue;
extern OSMesg gRcpUnusedMsgs[8];
extern OSMesg gRcpDoneMsgs[8];
extern u8 gCheckerRed1;
extern u8 gCheckerGreen1;
extern u8 gCheckerBlue1;
extern u8 gCheckerAlpha1;
extern u8 gCheckerRed2;
extern u8 gCheckerGreen2;
extern u8 gCheckerBlue2;
extern u8 gCheckerAlpha2;
extern s32 gCheckerWidth;
extern s32 gCheckerHeight;
extern SchedTask gRcpTasks[2];
extern SchedTask gRcpOtherTasks[2];
extern OSMesgQueue *gRcpSchedQueue;
extern u64 gGfxTaskYieldData[YIELD_SIZE / 8];
extern u16 *gVideoDrawBuffer;

extern s32 gRcpReply[];
extern u8 gBorderRed;                   /* round the players' views, or all when nothing fills them */
extern u8 gBorderGreen;
extern u8 gBorderBlue;
extern u32 gFillColour;                 /* 16 bits, twice */
extern s32 gBackgroundStep;             /* how far each row of a texture background is moved on */
extern Texture *gBackgroundTexture1;
extern Texture *gBackgroundTexture2;
extern s32 gCheckerOn;
extern void (*gBackgroundDraw)(Gfx **dlist, void *arg);
extern s32 gRcpTaskIndex;
extern s32 gRcpOtherTaskIndex;
extern s32 gRcpStarted;
extern Gfx gRcpResetDL[];
extern Gfx gRcpDrawingDL[];
extern Gfx gBackgroundTexturesDL[];
extern Gfx gBackgroundCheckerDL[];
extern Gfx gTexturesDL[];
extern Gfx gTexturesScaledDL[];
extern Gfx gTexturesScaledModesOpaque[];                /* two render modes by kind, for opaque colours */
extern Gfx gTexturesScaledModesClear[];                 /* and for others */

u32 videoGetSize(void);
OSMesgQueue *schedEventQueue(Scheduler *sched);
s32 screenIsOn(s32 view);
s32 screenGetScissor(s32 view, s32 *left, s32 *top, s32 *right, s32 *bottom);
void cameraScissor(Gfx **dlist);
u32 osDpGetStatus(void);
void osDpSetNextBuffer(void *buffer, u64 size);

void backgroundDrawTextures(Gfx **dlist);
void backgroundDrawChecker(Gfx **dlist);

/* a texture's own display list loads it */
#define LOAD_TEXTURE(tex) \
    gDma1p((*dlist)++, G_DMADL, OS_K0_TO_PHYSICAL((tex)->cmd), (tex)->cmdCount * sizeof(Gfx), (tex)->cmdCount)

/* @implements 0x80077450 us rcpStart
   WHAT IT DOES: sends a frame's display list to the scheduler
   HOW: two tasks take turns. The list's size is given in commands instead of bytes, which the
   program on the RSP does not look at
   WAITS: when the scheduler's queue is full
   entry: list, its end, not used; exit: 0 */
s32 rcpStart(Gfx *begin, Gfx *end, s32 wait) {
    SchedTask *task;

    gRcpStarted = TRUE;
    task = &gRcpTasks[gRcpTaskIndex];
    gRcpTaskIndex++;
    if (gRcpTaskIndex == 2) {
        gRcpTaskIndex = 0;
    }
    task->flags = SCHED_LAST | SCHED_RSP | SCHED_RDP;
    task->replyQueue = &gRcpDoneQueue;
    task->colourA = DEBUG_COLOUR;
    task->colourB = DEBUG_COLOUR;
    task->list.t.data_ptr = (u64 *) begin;
    task->list.t.data_size = end - begin;
    task->list.t.type = M_GFXTASK;
    task->list.t.flags = OS_TASK_DP_WAIT;
    task->list.t.ucode_boot = (u64 *) gRspBootStart;
    task->list.t.ucode_boot_size = gRspBootEnd - gRspBootStart;
    task->list.t.ucode = (u64 *) gGfxMicrocode;
    task->list.t.ucode_data = (u64 *) gGfxMicrocodeData;
    task->list.t.ucode_data_size = UCODE_DATA_SIZE;
    task->list.t.dram_stack = gGfxTaskStack;
    task->list.t.dram_stack_size = STACK_SIZE;
    task->list.t.output_buff = gGfxTaskOutput;
    task->list.t.output_buff_size = gGfxTaskOutput + OUTPUT_SIZE / 8;
    task->list.t.yield_data_ptr = gGfxTaskYieldData;
    task->list.t.yield_data_size = YIELD_SIZE;
    task->list.t.output_buff = NULL;
    task->list.t.output_buff_size = NULL;
    task->next = NULL;
    task->framebuffer = gVideoDrawBuffer;
    task->levelA = 255;
    task->levelB = 255;
    osWritebackDCacheAll();
    osSendMesg(gRcpSchedQueue, task, OS_MESG_BLOCK);
    return 0;
}

/* @implements 0x800775B0 us rcpStartOther
   WHAT IT DOES: sends a display list that is not a frame's
   HOW: tasks of its own; can wait for the end
   WAITS: for the list when asked
   entry: list, its end, wait or not; exit: nothing (unreached) */
void rcpStartOther(Gfx *begin, Gfx *end, s32 wait) {
    SchedTask *task;
    OSMesg msg = NULL;

    task = &gRcpOtherTasks[gRcpOtherTaskIndex];
    gRcpOtherTaskIndex++;
    if (gRcpOtherTaskIndex == 2) {
        gRcpOtherTaskIndex = 0;
    }
    task->list.t.data_ptr = (u64 *) begin;
    task->list.t.data_size = (end - begin) * sizeof(Gfx);
    task->list.t.type = M_GFXTASK;
    task->list.t.flags = OS_TASK_DP_WAIT;
    task->list.t.ucode_boot = (u64 *) gRspBootStart;
    task->list.t.ucode_boot_size = gRspBootEnd - gRspBootStart;
    task->list.t.ucode = (u64 *) gGfxMicrocode;
    task->list.t.ucode_data = (u64 *) gGfxMicrocodeData;
    task->list.t.ucode_data_size = UCODE_DATA_SIZE;
    task->list.t.dram_stack = gGfxTaskStack;
    task->list.t.dram_stack_size = STACK_SIZE;
    task->list.t.yield_data_ptr = gGfxTaskYieldData;
    task->list.t.yield_data_size = YIELD_SIZE;
    task->list.t.output_buff = NULL;
    task->list.t.output_buff_size = NULL;
    task->next = NULL;
    task->flags = SCHED_RSP | SCHED_RDP;
    task->replyQueue = &gRcpDoneQueue;
    task->reply = gRcpReply;
    task->framebuffer = gVideoDrawBuffer;
    task->colourA = DEBUG_COLOUR;
    task->colourB = DEBUG_COLOUR;
    task->levelA = 255;
    task->levelB = 255;
    task->sendsOwnReply = 0;
    if (wait) {
        task->replyQueue = &gRcpWaitQueue;
    }
    osWritebackDCacheAll();
    osSendMesg(gRcpSchedQueue, task, OS_MESG_BLOCK);
    if (wait) {
        osRecvMesg(&gRcpWaitQueue, &msg, OS_MESG_BLOCK);
    }
}

/* @implements 0x80077734 us rcpStartOther2
   WHAT IT DOES: like rcpStartOther with the other graphics program
   HOW: that one hands its output over in memory
   WAITS: for the list when asked
   entry: list, its end, wait or not; exit: nothing (unreached) */
void rcpStartOther2(Gfx *begin, Gfx *end, s32 wait) {
    SchedTask *task;
    OSMesg msg = NULL;

    task = &gRcpOtherTasks[gRcpOtherTaskIndex];
    gRcpOtherTaskIndex++;
    if (gRcpOtherTaskIndex == 2) {
        gRcpOtherTaskIndex = 0;
    }
    task->list.t.data_ptr = (u64 *) begin;
    task->list.t.data_size = (end - begin) * sizeof(Gfx);
    task->list.t.type = M_GFXTASK;
    task->list.t.flags = OS_TASK_DP_WAIT;
    task->list.t.ucode_boot = (u64 *) gRspBootStart;
    task->list.t.ucode_boot_size = gRspBootEnd - gRspBootStart;
    task->list.t.ucode = (u64 *) gGfxDramMicrocode;
    task->list.t.ucode_data = (u64 *) gGfxDramMicrocodeData;
    task->list.t.ucode_data_size = UCODE_DATA_SIZE;
    task->list.t.dram_stack = gGfxTaskStack;
    task->list.t.dram_stack_size = STACK_SIZE;
    task->list.t.output_buff = gGfxTaskOutput;
    task->list.t.output_buff_size = gGfxTaskOutput + OUTPUT_SIZE / 8;
    task->list.t.yield_data_ptr = gGfxTaskYieldData;
    task->list.t.yield_data_size = YIELD_SIZE;
    task->next = NULL;
    task->flags = SCHED_DRAM | SCHED_RSP | SCHED_RDP;
    task->replyQueue = &gRcpDoneQueue;
    task->reply = gRcpReply;
    task->framebuffer = gVideoDrawBuffer;
    task->colourA = DEBUG_COLOUR;
    task->colourB = DEBUG_COLOUR;
    task->levelA = 255;
    task->levelB = 255;
    task->sendsOwnReply = 0;
    if (wait) {
        task->replyQueue = &gRcpWaitQueue;
    }
    osWritebackDCacheAll();
    osSendMesg(gRcpSchedQueue, task, OS_MESG_BLOCK);
    if (wait) {
        osRecvMesg(&gRcpWaitQueue, &msg, OS_MESG_BLOCK);
    }
}

/* @implements 0x800778C8 us rcpStart2
   WHAT IT DOES: sends a frame's display list with the other graphics program
   HOW: goes round three tasks where there are only two, so that the third lies in rcpStartOther's
   WAITS: for the list when asked
   entry: list, its end, wait or not; exit: nothing (unreached) */
void rcpStart2(Gfx *begin, Gfx *end, s32 wait) {
    SchedTask *task;
    OSMesg msg = NULL;

    task = &gRcpTasks[gRcpTaskIndex];
    gRcpTaskIndex++;
    if (gRcpTaskIndex == 3) {
        gRcpTaskIndex = 0;
    }
    task->list.t.data_ptr = (u64 *) begin;
    task->list.t.data_size = (end - begin) * sizeof(Gfx);
    task->list.t.type = M_GFXTASK;
    task->list.t.flags = OS_TASK_DP_WAIT;
    task->list.t.ucode_boot = (u64 *) gRspBootStart;
    task->list.t.ucode_boot_size = gRspBootEnd - gRspBootStart;
    task->list.t.ucode = (u64 *) gGfxDramMicrocode;
    task->list.t.ucode_data = (u64 *) gGfxDramMicrocodeData;
    task->list.t.ucode_data_size = UCODE_DATA_SIZE;
    task->list.t.dram_stack = gGfxTaskStack;
    task->list.t.dram_stack_size = STACK_SIZE;
    task->list.t.output_buff = gGfxTaskOutput;
    task->list.t.output_buff_size = gGfxTaskOutput + OUTPUT_SIZE / 8;
    task->list.t.yield_data_ptr = gGfxTaskYieldData;
    task->list.t.yield_data_size = YIELD_SIZE;
    task->next = NULL;
    task->flags = SCHED_DRAM | SCHED_RSP | SCHED_RDP;
    task->replyQueue = &gRcpDoneQueue;
    task->reply = gRcpReply;
    task->framebuffer = gVideoDrawBuffer;
    task->colourA = DEBUG_COLOUR;
    task->colourB = DEBUG_COLOUR;
    if (wait) {
        task->levelA = 255;
        task->levelB = 255;
    }
    task->sendsOwnReply = 0;
    osWritebackDCacheAll();
    osSendMesg(gRcpSchedQueue, task, OS_MESG_BLOCK);
    if (wait) {
        osRecvMesg(&gRcpDoneQueue, &msg, OS_MESG_BLOCK);
    }
}

/* @implements 0x80077A54 us rcpWait
   WHAT IT DOES: waits until the frame's display list is done
   HOW: at once when none was sent
   WAITS: for the scheduler's reply
   entry: gRcpStarted; exit: the reply's result: 0 done, 8 it hung */
s32 rcpWait(void) {
    SchedReply *reply = NULL;

    if (!gRcpStarted) {
        return 0;
    }
    osRecvMesg(&gRcpDoneQueue, (OSMesg *) &reply, OS_MESG_BLOCK);
    gRcpStarted = FALSE;
    return reply->result;
}

/* @implements 0x80077AAC us rcpRunRdp
   WHAT IT DOES: has the RDP draw a list of its own commands
   HOW: round the scheduler
   WAITS: before and after, until the RDP is idle
   entry: commands, their size, not used; exit: they are drawn (unreached) */
void rcpRunRdp(void *commands, s32 size, s32 unused) {
    osWritebackDCacheAll();
    while (osDpGetStatus() & DP_BUSY) {}
    osDpSetNextBuffer(commands, size);
    while (osDpGetStatus() & DP_BUSY) {}
}

/* @implements 0x80077B34 us backgroundSetBorder
   WHAT IT DOES: the colour round the players' views
   HOW: also of the whole screen when nothing else fills it
   WAITS: no
   entry: red, green, blue; exit: gBorderRed and so on */
void backgroundSetBorder(u8 r, u8 g, u8 b) {
    gBorderRed = r;
    gBorderGreen = g;
    gBorderBlue = b;
}

/* @implements 0x80077B5C us backgroundSetFill
   WHAT IT DOES: the colour a view is cleared to
   HOW: packed to 16 bits
   WAITS: no
   entry: red, green, blue; exit: gFillColour */
void backgroundSetFill(s32 r, s32 g, s32 b) {
    gFillColour = GPACK_RGBA5551(r, g, b, 1);
    gFillColour |= gFillColour << 16;
}

/* @implements 0x80077B9C us backgroundClear
   WHAT IT DOES: clears the depth buffer and draws what lies behind everything
   HOW: checks, textures, a function of the game's or one colour, in this order of choice; then
   the border round the first view when it has one
   WAITS: no
   entry: display list, passed on to the function, 0 to use the border's colour; exit: the list, longer */
void backgroundClear(Gfx **dlist, void *arg, s32 fill) {
    s32 size;
    s32 width;
    s32 height;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    size = videoGetSize();
    width = size & 0xFFFF;
    height = size >> 16;
    gDPPipeSync((*dlist)++);
    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width - 1, height - 1);
    gDPSetCycleType((*dlist)++, G_CYC_FILL);
    gDPSetColorImage((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, SEGMENT_DEPTH);
    gDPSetFillColor((*dlist)++, DEPTH_FAR);
    gDPFillRectangle((*dlist)++, 0, 0, width - 1, height - 1);
    gDPPipeSync((*dlist)++);
    gDPSetColorImage((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, SEGMENT_FRAME);
    if (fill) {
        if (screenIsOn(0)) {
            if (gCheckerOn) {
                backgroundDrawChecker(dlist);
            } else if (gBackgroundTexture1 != NULL) {
                backgroundDrawTextures(dlist);
            } else if (gBackgroundDraw != NULL) {
                gBackgroundDraw(dlist, arg);
            } else {
                gDPSetFillColor((*dlist)++, gFillColour);
                gDPFillRectangle((*dlist)++, 0, 0, width - 1, height - 1);
            }
            if (screenGetScissor(0, &left, &top, &right, &bottom)) {
                gDPSetCycleType((*dlist)++, G_CYC_1CYCLE);
                gDPSetPrimColor((*dlist)++, 0, 0, gBorderRed, gBorderGreen, gBorderBlue, 255);
                gDPSetCombine((*dlist)++, 0xFFFFFF, 0xFFFDF6FB);
                gDPSetRenderMode((*dlist)++, G_RM_OPAQUE, G_RM_OPAQUE2);
                gDPFillRectangle((*dlist)++, left, top, right, bottom);
            }
        } else {
            if (gCheckerOn) {
                backgroundDrawChecker(dlist);
            } else if (gBackgroundTexture1 != NULL) {
                backgroundDrawTextures(dlist);
            } else if (gBackgroundDraw != NULL) {
                gBackgroundDraw(dlist, arg);
            } else {
                gDPSetFillColor((*dlist)++, (GPACK_RGBA5551(gBorderRed, gBorderGreen, gBorderBlue, 1) << 16) |
                                                GPACK_RGBA5551(gBorderRed, gBorderGreen, gBorderBlue, 1));
                gDPFillRectangle((*dlist)++, 0, 0, width - 1, height - 1);
            }
        }
    }
    gDPPipeSync((*dlist)++);
    cameraScissor(dlist);
}

/* @implements 0x80078054 us rcpStartDrawing
   WHAT IT DOES: sets the buffers and the usual drawing state in a display list
   HOW: by the segments; the state from a ready made list
   WAITS: no
   entry: display list; exit: the list, longer */
void rcpStartDrawing(Gfx **dlist) {
    s32 width;

    width = videoGetSize() & 0xFFFF;
    gDPSetColorImage((*dlist)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, SEGMENT_FRAME);
    gDPSetColor((*dlist)++, G_SETDEPTHIMG, SEGMENT_DEPTH);
    gSPDisplayList((*dlist)++, gRcpDrawingDL);
}

/* @implements 0x800780DC us rcpResetState
   WHAT IT DOES: puts the RSP's state back to the game's usual one
   HOW: a ready made list
   WAITS: no
   entry: display list; exit: the list, longer */
void rcpResetState(Gfx **dlist) {
    gSPDisplayList((*dlist)++, gRcpResetDL);
}

/* @implements 0x80078100 us rcpInit
   WHAT IT DOES: makes the queues the scheduler answers on
   HOW: and keeps where to send lists
   WAITS: no
   entry: the scheduler; exit: ready */
void rcpInit(Scheduler *sched) {
    gRcpSchedQueue = schedEventQueue(sched);
    osCreateMesgQueue(&gRcpWaitQueue, gRcpWaitMsgs, 1);
    osCreateMesgQueue(&gRcpUnusedQueue, gRcpUnusedMsgs, 8);
    osCreateMesgQueue(&gRcpDoneQueue, gRcpDoneMsgs, 8);
}

/* @implements 0x80078170 us backgroundSetTextures
   WHAT IT DOES: has the background drawn with one texture or rows of two by turns
   HOW: for backgroundDrawTextures
   WAITS: no
   entry: textures or NULL, pixels each row is moved on; exit: gBackgroundTexture1 and so on */
void backgroundSetTextures(Texture *texture1, Texture *texture2, s32 step) {
    gBackgroundTexture1 = texture1;
    gBackgroundTexture2 = texture2;
    gBackgroundStep = step << 2;
}

/* a row of the texture that is loaded, from left - offset to the right */
#define DRAW_ROW(offset, y, w, h, right)                                                              \
    for (x = -(offset); x < (right); x += (w)) {                                                      \
        if (x < 0) {                                                                                  \
            gSPTextureRectangle((*dlist)++, 0, y, x + (w), (y) + (h), 0, -(x * 8), 0, 1024, 1024);    \
        } else {                                                                                      \
            gSPTextureRectangle((*dlist)++, x, y, x + (w), (y) + (h), 0, 0, 0, 1024, 1024);           \
        }                                                                                             \
    }

/* @implements 0x80078190 us backgroundDrawTextures
   WHAT IT DOES: fills the screen with one texture, or rows of two by turns
   HOW: each row begins gBackgroundStep further left. The second texture is taken to be as wide as
   the first. Its rows go on four times past the right and lower edges: the screen's size is
   multiplied by 4 again before them
   WAITS: no
   entry: display list; exit: the list, longer */
void backgroundDrawTextures(Gfx **dlist) {
    s32 size;
    s32 screenWidth;
    s32 screenHeight;
    s32 width;
    s32 height;
    s32 rowStep;
    s32 offset;
    s32 x;
    s32 y;

    size = videoGetSize();
    screenHeight = (size >> 16) & 0xFFFF;
    screenWidth = size & 0xFFFF;
    gSPDisplayList((*dlist)++, gBackgroundTexturesDL);
    if (gBackgroundTexture2 == NULL) {
        LOAD_TEXTURE(gBackgroundTexture1);
        screenWidth <<= 2;
        screenHeight <<= 2;
        width = gBackgroundTexture1->width << 2;
        height = gBackgroundTexture1->height << 2;
        offset = 0;
        for (y = 0; y < screenHeight; y += height) {
            DRAW_ROW(offset, y, width, height, screenWidth)
            offset = (offset + gBackgroundStep) & (width - 1);
        }
    } else {
        LOAD_TEXTURE(gBackgroundTexture1);
        screenWidth <<= 2;
        screenHeight <<= 2;
        width = gBackgroundTexture1->width << 2;
        y = 0;
        height = gBackgroundTexture1->height << 2;
        rowStep = (gBackgroundTexture2->height << 2) + height;
        offset = 0;
        for (; y < screenHeight; y += rowStep) {
            DRAW_ROW(offset, y, width, height, screenWidth)
            offset = (offset + gBackgroundStep) & (width - 1);
        }
        offset = 0;
        LOAD_TEXTURE(gBackgroundTexture2);
        y = height;
        screenWidth <<= 2;
        screenHeight <<= 2;
        height = gBackgroundTexture2->height << 2;
        for (; y < screenHeight; y += rowStep) {
            DRAW_ROW(offset, y, width, height, screenWidth)
            offset = (offset + gBackgroundStep) & (width - 1);
        }
    }
    gDPPipeSync((*dlist)++);
}

/* @implements 0x80078778 us backgroundSetChecker
   WHAT IT DOES: has the background drawn as a board of checks
   HOW: for backgroundDrawChecker
   WAITS: no
   entry: two colours with opacity, width and height of a field; exit: gCheckerOn (unreached) */
void backgroundSetChecker(s32 colour1, s32 colour2, s32 width, s32 height) {
    gCheckerRed1 = (colour1 >> 24) & 0xFF;
    gCheckerGreen1 = (colour1 >> 16) & 0xFF;
    gCheckerBlue1 = (colour1 >> 8) & 0xFF;
    gCheckerAlpha1 = colour1 & 0xFF;
    gCheckerRed2 = (colour2 >> 24) & 0xFF;
    gCheckerGreen2 = (colour2 >> 16) & 0xFF;
    gCheckerBlue2 = (colour2 >> 8) & 0xFF;
    gCheckerAlpha2 = colour2 & 0xFF;
    gCheckerWidth = width;
    gCheckerHeight = height;
    gCheckerOn = TRUE;
}

/* @implements 0x800787F0 us backgroundStopChecker
   WHAT IT DOES: no more checks behind everything
   HOW: clears the flag
   WAITS: no
   entry: nothing; exit: gCheckerOn (unreached) */
void backgroundStopChecker(void) {
    gCheckerOn = FALSE;
}

/* @implements 0x800787FC us backgroundDrawChecker
   WHAT IT DOES: fills the screen with checks
   HOW: all fields of the first colour, then all of the second
   WAITS: no
   entry: display list; exit: the list, longer */
void backgroundDrawChecker(Gfx **dlist) {
    s32 width;
    s32 height;
    s32 x;
    s32 y;
    s32 odd;

    width = videoGetSize();
    height = (width >> 16) & 0xFFFF;
    width &= 0xFFFF;
    gSPDisplayList((*dlist)++, gBackgroundCheckerDL);
    gDPSetPrimColor((*dlist)++, 0, 0, gCheckerRed1, gCheckerGreen1, gCheckerBlue1, gCheckerAlpha1);
    y = 0;
    odd = 0;
    while (y < height) {
        for (x = odd * gCheckerWidth; x < width; x += gCheckerWidth * 2) {
            gDPFillRectangle((*dlist)++, x, y, x + gCheckerWidth, y + gCheckerHeight);
        }
        y += gCheckerHeight;
        odd ^= 1;
    }
    gDPSetPrimColor((*dlist)++, 0, 0, gCheckerRed2, gCheckerGreen2, gCheckerBlue2, gCheckerAlpha2);
    y = 0;
    odd = 1;
    while (y < height) {
        for (x = odd * gCheckerWidth; x < width; x += gCheckerWidth * 2) {
            gDPFillRectangle((*dlist)++, x, y, x + gCheckerWidth, y + gCheckerHeight);
        }
        y += gCheckerHeight;
        odd ^= 1;
    }
    gDPPipeSync((*dlist)++);
}

/* @implements 0x80078AAC us backgroundSetDraw
   WHAT IT DOES: has a function draw the background
   HOW: called by backgroundClear
   WAITS: no
   entry: the function or NULL; exit: gBackgroundDraw */
void backgroundSetDraw(void (*draw)(Gfx **dlist, void *arg)) {
    gBackgroundDraw = draw;
}

/* @implements 0x80078AB8 us texturesDraw
   WHAT IT DOES: draws a list of textures in their own size
   HOW: one rectangle each, cut off at the left and top edges of the screen
   WAITS: no
   entry: display list, textures with their places, place in pixels, colour; exit: the list, longer */
void texturesDraw(Gfx **dlist, MenuTexture *elements, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a) {
    Texture *texture;
    s32 i;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 s;
    s32 t;

    gSPDisplayList((*dlist)++, gTexturesDL);
    gDPSetPrimColor((*dlist)++, 0, 0, r, g, b, a);
    x <<= 2;
    y <<= 2;
    for (i = 0; (texture = elements[i].texture) != NULL; i++) {
        left = (elements[i].x << 2) + x;
        top = (elements[i].y << 2) + y;
        right = (texture->width << 2) + left;
        bottom = (texture->height << 2) + top;
        if (right > 0 && bottom > 0) {
            s = 0;
            t = 0;
            if (left < 0) {
                s = -(left << 3);
                left = 0;
            }
            if (top < 0) {
                t = -(top << 3);
                top = 0;
            }
            LOAD_TEXTURE(texture);
            gSPTextureRectangle((*dlist)++, left, top, right, bottom, 0, s, t, 1024, 1024);
        }
    }
    gDPPipeSync((*dlist)++);
    gDPSetColor((*dlist)++, G_SETPRIMCOLOR, 0xFFFFFFFF);
}

/* @implements 0x80078D00 us texturesDrawScaled
   WHAT IT DOES: draws a list of textures in any size, mirrored if asked
   HOW: one rectangle each, left out when off the screen and cut off at its left and top edges
   WAITS: no
   entry: display list, textures with their places, place in pixels, scales, colour with opacity,
   render mode with FLIP_ bits; exit: the list, longer */
void texturesDrawScaled(Gfx **dlist, MenuTexture *elements, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 colour,
                        s32 flags) {
    s32 size;
    s32 width;
    s32 height;
    s32 originX;
    s32 originY;
    s32 i;
    Gfx *mode;
    Texture *texture;
    s32 left;
    s32 top;
    s32 s;
    s32 right;
    s32 bottom;
    s32 t;
    s32 stepS;
    s32 stepT;
    s32 unused;                         /* not used, the frame has room for it */

    size = videoGetSize();
    width = (size & 0xFFFF) << 2;
    height = ((size >> 16) & 0xFFFF) << 2;
    if ((colour & 0xFF) == 255) {
        mode = &gTexturesScaledModesOpaque[(flags & 0xFF) * 2];
    } else {
        mode = &gTexturesScaledModesClear[(flags & 0xFF) * 2];
    }
    gSPDisplayList((*dlist)++, gTexturesScaledDL);
    gDma1p((*dlist)++, G_DMADL, OS_K0_TO_PHYSICAL(mode), 2 * sizeof(Gfx), 2);
    gDPSetColor((*dlist)++, G_SETPRIMCOLOR, colour);
    originX = x * 4.0f;
    originY = y * 4.0f;
    scaleX *= 4.0f;
    scaleY *= 4.0f;
    for (i = 0; (texture = elements[i].texture) != NULL; i++) {
        if (!(flags & FLIP_X)) {
            left = (s32) (elements[i].x * scaleX) + originX;
        } else {
            right = originX - (s32) (elements[i].x * scaleX);
            left = right - (s32) (texture->width * scaleX);
        }
        if (!(flags & FLIP_Y)) {
            top = (s32) (elements[i].y * scaleY) + originY;
        } else {
            bottom = originY - (s32) (elements[i].y * scaleY);
            top = bottom - (s32) (texture->height * scaleY);
        }
        if (left < width && top < height) {
            if (!(flags & FLIP_X)) {
                right = (s32) (texture->width * scaleX) + left;
            }
            if (!(flags & FLIP_Y)) {
                bottom = (s32) (texture->height * scaleY) + top;
            }
            if (right > 0 && bottom > 0 && left < right && top < bottom) {
                stepS = ((texture->width - 1) << 12) / (right - left);
                if (flags & FLIP_X) {
                    s = (texture->width - 1) << 5;
                    stepS = -stepS;
                } else {
                    s = 0;
                }
                stepT = ((texture->height - 1) << 12) / (bottom - top);
                if (flags & FLIP_Y) {
                    t = (texture->height - 1) << 5;
                    stepT = -stepT;
                } else {
                    t = 0;
                }
                if (left < 0) {
                    s += (-left * stepS) >> 7;
                    left = 0;
                }
                if (top < 0) {
                    t += (-top * stepT) >> 7;
                    top = 0;
                }
                LOAD_TEXTURE(texture);
                gSPTextureRectangle((*dlist)++, left, top, right, bottom, 0, s, t, stepS, stepT);
            }
        }
    }
    gDPPipeSync((*dlist)++);
    gDPSetColor((*dlist)++, G_SETPRIMCOLOR, 0xFFFFFFFF);
}
