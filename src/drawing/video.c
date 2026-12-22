/* video.c: the picture: the video mode, the two frame buffers and the depth buffer, and the wait
 * for the retrace that shows a finished frame.
 */
#include "game.h"
#include "sched.h"

#define MODES 8
#define MODE_HIGH 2                     /* from here on 640 wide */
#define HIGH_BUFFER_SIZE 0x96030        /* 640 by 480, 16 bits, and 48 to round up */
#define COLOUR_WHITE 0xFFFFFFFF
#define PAL_EXTRA_LINES 24
#define BLACK_FRAMES 12
#define FASTER_AFTER 20
#define RCP_HUNG 8
#define ALIGN64(p) (((s32) (p) + 63) & ~63)

typedef struct {
    s32 width;
    s32 height;
} VideoSize;

extern s32 osTvType;                  /* the console's television standard */
extern s32 gVideoRefreshRate;
extern f32 gVideoAspect;
extern f32 gVideoHeightScale;
extern OSMesg gVideoMsgs[8];
extern OSMesgQueue gVideoQueue;
extern OSViMode gVideoCustomMode;
extern s32 gVideoWidths[2];             /* of each frame buffer */
extern s32 gVideoHeights[2];
extern u16 *gVideoBuffers[2];
extern s32 gVideoDrawIndex;
extern s32 gVideoMode;
extern s32 gVideoBlackFrames;
extern u16 *gVideoDrawBuffer;
extern u16 *gVideoShowBuffer;
extern u16 *gVideoDrawDepth;
extern u16 *gVideoShowDepth;
extern u8 gVideoMaxStep;
extern u8 gVideoFastFrames;             /* frames in a row that were quicker than the step */
extern u8 gVideoStep;                   /* retraces to a frame */
extern SchedClient gVideoClient;
extern u16 *gVideoDepthBuffer;
extern VideoSize gVideoSizes[MODES];
extern OSViMode osViModeTable[];
extern OSViMode osViModeNtscLpn1;
extern OSViMode osViModePalLpn1;
extern OSViMode osViModeMpalLpn1;
extern OSViMode osViModeNtscLan1;
extern OSViMode osViModePalLan1;
extern OSViMode osViModeMpalLan1;

void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
s32 memUnlock(void *data);
void schedAddClient(Scheduler *sched, SchedClient *client, OSMesgQueue *queue, u8 kind);

void videoSetModeNumber(s32 mode);
void videoSetHardware(void);
void videoMakeBuffer(s32 index);
void videoResetStep(void);
void videoSwapBuffers(void);
void videoCopyBytes(u8 *from, u8 *to, s32 size);

/* @implements 0x8007A310 us videoInit
   WHAT IT DOES: sets the picture up for the console's television standard
   HOW: 50 Hz consoles get 24 more lines; the screen stays black for the first 12 frames
   WAITS: no
   entry: video mode, scheduler; exit: buffers, mode and queue ready */
void videoInit(s32 mode, Scheduler *sched) {
    s32 i;

    if (osTvType == OS_TV_PAL) {
        gVideoRefreshRate = 50;
        gVideoAspect = 1.2121212f;
        gVideoHeightScale = 1.1f;
    } else if (osTvType == OS_TV_MPAL) {
        gVideoRefreshRate = 60;
        gVideoAspect = 1.3333334f;
        gVideoHeightScale = 1.0f;
    } else {
        gVideoRefreshRate = 60;
        gVideoAspect = 1.33333334f;
        gVideoHeightScale = 1.0f;
    }
    if (osTvType == OS_TV_PAL) {
        for (i = 0; i < MODES; i++) {
            gVideoSizes[i].height += PAL_EXTRA_LINES;
        }
    }
    videoResetStep();
    videoSetModeNumber(mode);
    gVideoBuffers[0] = NULL;
    gVideoBuffers[1] = NULL;
    videoMakeBuffer(0);
    videoMakeBuffer(1);
    gVideoDrawIndex = 1;
    videoSwapBuffers();
    osCreateMesgQueue(&gVideoQueue, gVideoMsgs, ARRLEN(gVideoMsgs));
    schedAddClient(sched, &gVideoClient, &gVideoQueue, 2);
    videoSetHardware();
    gVideoBlackFrames = BLACK_FRAMES;
    osViBlack(TRUE);
    gVideoFastFrames = 0;
    gVideoMaxStep = 3;
}

/* @implements 0x8007A4C0 us videoSetModeNumber
   WHAT IT DOES: chooses the video mode
   HOW: takes effect in videoSetHardware and videoMakeBuffer
   WAITS: no
   entry: mode; exit: gVideoMode */
void videoSetModeNumber(s32 mode) {
    gVideoMode = mode;
}

/* @implements 0x8007A4CC us videoGetModeNumber
   WHAT IT DOES: the video mode
   HOW: reads it
   WAITS: no
   entry: nothing; exit: gVideoMode (unreached) */
s32 videoGetModeNumber(void) {
    return gVideoMode;
}

/* @implements 0x8007A4DC us videoSetBufferSize
   WHAT IT DOES: gives a frame buffer the size of the video mode
   HOW: only the numbers; the memory stays
   WAITS: no
   entry: buffer 0 or 1; exit: its width and height (unreached) */
void videoSetBufferSize(s32 index) {
    gVideoWidths[index] = gVideoSizes[gVideoMode & 7].width;
    gVideoHeights[index] = gVideoSizes[gVideoMode & 7].height;
}

/* @implements 0x8007A520 us videoGetSize
   WHAT IT DOES: the size of the picture being drawn
   HOW: both halves in one word
   WAITS: no
   entry: nothing; exit: height << 16 | width */
u32 videoGetSize(void) {
    return (gVideoHeights[gVideoDrawIndex] << 16) | gVideoWidths[gVideoDrawIndex];
}

/* @implements 0x8007A550 us videoSetHardware
   WHAT IT DOES: puts the video hardware in the chosen mode
   HOW: from the system's table; modes 1 to 3 change a copy: 1 moves the picture down on 50 Hz
   consoles, 2 and 3 read lines 640 apart
   WAITS: no
   entry: gVideoMode; exit: the hardware */
void videoSetHardware(void) {
    OSViMode *source;
    s32 standard = 0;

    if (osTvType == OS_TV_PAL) {
        standard = 14;
    } else if (osTvType == OS_TV_MPAL) {
        standard = 28;
    }
    switch (gVideoMode & 7) {
        case 0:
            osViSetMode(&osViModeTable[standard]);
            break;
        case 1:
            source = &osViModeNtscLpn1;
            if (osTvType == OS_TV_PAL) {
                source = &osViModePalLpn1;
            } else if (osTvType == OS_TV_MPAL) {
                source = &osViModeMpalLpn1;
            }
            videoCopyBytes((u8 *) source, (u8 *) &gVideoCustomMode, sizeof(OSViMode));
            if (osTvType == OS_TV_PAL) {
                gVideoCustomMode.fldRegs[0].vStart -= 0x180000;
                gVideoCustomMode.fldRegs[1].vStart -= 0x180000;
                gVideoCustomMode.fldRegs[0].vStart += 0x18;
                gVideoCustomMode.fldRegs[1].vStart += 0x18;
            }
            osViSetMode(&gVideoCustomMode);
            break;
        case 2:
            source = &osViModeNtscLpn1;
            if (osTvType == OS_TV_PAL) {
                source = &osViModePalLpn1;
            } else if (osTvType == OS_TV_MPAL) {
                source = &osViModeMpalLpn1;
            }
            videoCopyBytes((u8 *) source, (u8 *) &gVideoCustomMode, sizeof(OSViMode));
            gVideoCustomMode.comRegs.width = 640;
            gVideoCustomMode.comRegs.xScale = 1024;
            gVideoCustomMode.fldRegs[0].origin = 1280;
            gVideoCustomMode.fldRegs[1].origin = 1280;
            osViSetMode(&gVideoCustomMode);
            break;
        case 3:
            source = &osViModeNtscLan1;
            if (osTvType == OS_TV_PAL) {
                source = &osViModePalLan1;
            } else if (osTvType == OS_TV_MPAL) {
                source = &osViModeMpalLan1;
            }
            videoCopyBytes((u8 *) source, (u8 *) &gVideoCustomMode, sizeof(OSViMode));
            gVideoCustomMode.comRegs.width = 640;
            gVideoCustomMode.comRegs.xScale = 1024;
            gVideoCustomMode.fldRegs[0].origin = 1280;
            gVideoCustomMode.fldRegs[1].origin = 1280;
            osViSetMode(&gVideoCustomMode);
            break;
        case 4:
            osViSetMode(&osViModeTable[standard + 8]);
            break;
        case 5:
            osViSetMode(&osViModeTable[standard + 10]);
            break;
        case 6:
            osViSetMode(&osViModeTable[standard + 9]);
            break;
        case 7:
            osViSetMode(&osViModeTable[standard + 11]);
            break;
    }
    osViSetSpecialFeatures(0x10);
    osViSetSpecialFeatures(0x40);
    osViSetSpecialFeatures(0x02);
}

/* @implements 0x8007A7E8 us videoMakeBuffer
   WHAT IT DOES: gives a frame buffer its size and memory, and makes the depth buffer once
   HOW: frees the old one; both are rounded up to 64 bytes
   WAITS: no
   entry: buffer 0 or 1; exit: gVideoBuffers, gVideoDepthBuffer */
void videoMakeBuffer(s32 index) {
    if (gVideoBuffers[index] != NULL) {
        memUnlock(gVideoBuffers[index]);
        memFree(gVideoBuffers[index]);
    }
    gVideoWidths[index] = gVideoSizes[gVideoMode & 7].width;
    gVideoHeights[index] = gVideoSizes[gVideoMode & 7].height;
    if (gVideoMode >= MODE_HIGH) {
        gVideoBuffers[index] = memAllocSafe(HIGH_BUFFER_SIZE, COLOUR_WHITE);
        gVideoBuffers[index] = (u16 *) ALIGN64(gVideoBuffers[index]);
        if (gVideoDepthBuffer == NULL) {
            gVideoDepthBuffer = memAllocSafe(HIGH_BUFFER_SIZE, COLOUR_WHITE);
            gVideoDepthBuffer = (u16 *) ALIGN64(gVideoDepthBuffer);
        }
    } else {
        gVideoBuffers[index] = memAllocSafe(gVideoWidths[index] * gVideoHeights[index] * 2 + 48, COLOUR_WHITE);
        gVideoBuffers[index] = (u16 *) ALIGN64(gVideoBuffers[index]);
        if (gVideoDepthBuffer == NULL) {
            gVideoDepthBuffer = memAllocSafe(gVideoWidths[index] * gVideoHeights[index] * 2 + 48, COLOUR_WHITE);
            gVideoDepthBuffer = (u16 *) ALIGN64(gVideoDepthBuffer);
        }
    }
}

/* @implements 0x8007A974 us videoResetStep
   WHAT IT DOES: goes back to two retraces to a frame
   HOW: forgets the quick frames counted
   WAITS: no
   entry: nothing; exit: gVideoStep, gVideoFastFrames */
void videoResetStep(void) {
    gVideoFastFrames = 0;
    gVideoStep = 2;
}

/* @implements 0x8007A98C us videoShowFrame
   WHAT IT DOES: shows the frame just drawn and says how long it took
   HOW: waits until the step has passed; the step shrinks after 20 quicker frames in a row and
   grows at once, up to gVideoMaxStep; after a hung list the buffers are not swapped
   WAITS: for the retrace
   entry: what the graphics list answered; exit: retraces passed */
s32 videoShowFrame(s32 answer) {
    u8 passed = 1;

    if (gVideoBlackFrames != 0) {
        gVideoBlackFrames--;
        if (gVideoBlackFrames == 0) {
            osViBlack(FALSE);
        }
    }
    if (answer != RCP_HUNG) {
        videoSwapBuffers();
    }
    while (osRecvMesg(&gVideoQueue, NULL, OS_MESG_NOBLOCK) != -1) {
        passed++;
    }
    if (passed < gVideoStep) {
        if (gVideoFastFrames < FASTER_AFTER) {
            gVideoFastFrames++;
        }
        if (gVideoFastFrames == FASTER_AFTER) {
            gVideoStep = passed;
            gVideoFastFrames = 0;
        }
    } else {
        gVideoFastFrames = 0;
        if (gVideoStep < passed && passed <= gVideoMaxStep) {
            gVideoStep = passed;
        }
    }
    while (passed < gVideoStep) {
        osRecvMesg(&gVideoQueue, NULL, OS_MESG_BLOCK);
        passed++;
    }
    osViSwapBuffer(gVideoShowBuffer);
    osRecvMesg(&gVideoQueue, NULL, OS_MESG_BLOCK);
    return passed;
}

/* @implements 0x8007AB24 us videoSetMaxStep
   WHAT IT DOES: says how many retraces a frame may take at most before the step stops growing
   HOW: stores it
   WAITS: no
   entry: retraces; exit: gVideoMaxStep */
void videoSetMaxStep(u8 step) {
    gVideoMaxStep = step;
}

/* @implements 0x8007AB34 us videoFrameRate
   WHAT IT DOES: frames a second
   HOW: the refresh rate over the step
   WAITS: no
   entry: nothing; exit: the rate (unreached) */
s32 videoFrameRate(void) {
    return (f32) gVideoRefreshRate / (f32) gVideoStep;
}

/* @implements 0x8007AB9C us videoSwapBuffers
   WHAT IT DOES: the buffer drawn becomes the one to show, the other the one to draw
   HOW: there is only one depth buffer
   WAITS: no
   entry: gVideoDrawIndex; exit: the four pointers */
void videoSwapBuffers(void) {
    gVideoShowBuffer = gVideoBuffers[gVideoDrawIndex];
    gVideoShowDepth = gVideoDepthBuffer;
    gVideoDrawIndex ^= 1;
    gVideoDrawBuffer = gVideoBuffers[gVideoDrawIndex];
    gVideoDrawDepth = gVideoDepthBuffer;
}

/* @implements 0x8007ABFC us videoCopyBytes
   WHAT IT DOES: copies memory
   HOW: byte by byte
   WAITS: no
   entry: from, to, bytes; exit: the copy */
void videoCopyBytes(u8 *from, u8 *to, s32 size) {
    s32 i;

    for (i = 0; i < size; i++) {
        *to++ = *from++;
    }
}
