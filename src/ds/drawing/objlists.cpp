/* objlists.cpp: the hardware objects of both screens. There are two lists for each, one filled while the other is shown. Palettes
   are shared by file and counted; pictures wait in a queue until the screens are not being drawn. The main hardware may draw both
   screens in turn: then the sub screen only shows a picture taken from it, laid out in big objects, and all palettes, matrices
   and pictures are the main one's. */
#include "ds.h"
#include "nitro.h"
#include "vram.h"
#include "objlists.h"

extern "C" {

typedef struct {
    u8 packed;                      /* 0 */
    const void *src;                /* 4 */
    u16 size;                       /* 8 */
    u16 tile;                       /* A: place in 32 bytes */
} ObjImage;

typedef struct { u32 place; u16 picture; u16 matrix; } ObjWords;

typedef struct {
    u32 *main[2];                   /* 0 */
    u32 *sub[2];                    /* 8 */
} ObjLists;

extern s8 gObjPaletteUsersSub[16], gObjPaletteUsers[16];                       /* the users of the palettes, sub and main */
extern s16 gObjPaletteFilesSub[16], gObjPaletteFiles[16];                      /* their files, sub and main */
static ObjLists gObjLists;                                      /* where the lists begin */
static ObjLists gObjListsAt;                                    /* where the first sprite's objects go in them */
extern ObjWords gObjPictureLayout[128];                         /* the sub screen's when it only shows a picture */
extern u8 objMatrixCountMain, objMatrixCountSub;                               /* matrices used, main and sub */
extern u8 objListFilled;                                           /* which of the two lists is filled */
extern u8 objScreensShared;                                           /* the main hardware draws both screens */
extern u8 spritesAllFreshNext;                                           /* spritesAllFresh of the next frame */
extern u8 objTileShiftMain, objTileShiftSub;                    /* how many bytes a step of a picture's number is: 1 << 5 to 1 << 8 */
extern s16 objImageCountMain, objImageCountSub;                              /* pictures waiting, main and sub */
extern s16 objPriority;                                          /* the priority of new sprites */
extern ObjImage *objImagesMain, *objImagesSub;                       /* 256 for each screen */
extern u32 *objListSubEnd, *objListMainEnd;                            /* the ends of the lists, sub and main */
extern u32 GXi_DmaId;

#define OBJ_LIST_BYTES 0x400

void *assetGet(s32 file);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);

/* @implements main:02014518 ds objPalettesInit */
void objPalettesInit(void)
{
    for (s32 i = 0; i < 16; i++) {
        gObjPaletteFiles[i] = -1;
        gObjPaletteFilesSub[i] = -1;
        gObjPaletteUsers[i] = 0;
        gObjPaletteUsersSub[i] = 0;
    }
}

/* @implements main:02014554 ds objPaletteTake
   -1 when all 16 are used */
s32 objPaletteTake(s32 file, BOOL big)
{
    s32 slot = -1;

    for (s32 i = 0; i < 16; i++) {
        if (file == gObjPaletteFiles[i]) {
            gObjPaletteUsers[i]++;
            return i;
        }
        if (slot == -1 && gObjPaletteFiles[i] == -1)
            slot = i;
    }
    if (slot != -1) {
        void *colours;

        gObjPaletteFiles[slot] = file;
        gObjPaletteUsers[slot] = 1;
        colours = assetGet(file);
        if (big) {
            GX_BeginLoadOBJExtPltt();
            GX_LoadOBJExtPltt(colours, slot << 9, 0x200);
            GX_EndLoadOBJExtPltt();
        } else {
            GX_LoadOBJPltt(colours, slot << 5, 0x20);
        }
        return slot;
    }
    return -1;
}

/* @implements main:020145D8 ds objPaletteTakeSub */
s32 objPaletteTakeSub(s32 file, BOOL big)
{
    s32 slot;

    if (objSharedScreens())
        return objPaletteTake(file, big);
    slot = -1;
    for (s32 i = 0; i < 16; i++) {
        if (file == gObjPaletteFilesSub[i]) {
            gObjPaletteUsersSub[i]++;
            return i;
        }
        if (slot == -1 && gObjPaletteFilesSub[i] == -1)
            slot = i;
    }
    if (slot != -1) {
        void *colours;

        gObjPaletteFilesSub[slot] = file;
        gObjPaletteUsersSub[slot] = 1;
        colours = assetGet(file);
        if (big) {
            GXS_BeginLoadOBJExtPltt();
            GXS_LoadOBJExtPltt(colours, slot << 9, 0x200);
            GXS_EndLoadOBJExtPltt();
        } else {
            GXS_LoadOBJPltt(colours, slot << 5, 0x20);
        }
        return slot;
    }
    return -1;
}

/* @implements main:02014670 ds objPaletteFree */
void objPaletteFree(s32 slot)
{
    gObjPaletteUsers[slot]--;
    if (gObjPaletteUsers[slot] == 0)
        gObjPaletteFiles[slot] = -1;
}

/* @implements main:02014694 ds objPaletteFreeSub */
void objPaletteFreeSub(s32 slot)
{
    if (objSharedScreens()) {
        objPaletteFree(slot);
        return;
    }
    gObjPaletteUsersSub[slot]--;
    if (gObjPaletteUsersSub[slot] == 0)
        gObjPaletteFilesSub[slot] = -1;
}

/* @implements main:020146CC ds objPaletteFile */
s32 objPaletteFile(s32 slot)
{
    return gObjPaletteFiles[slot];
}

/* @implements main:020146D8 ds objPaletteFileSub */
s32 objPaletteFileSub(s32 slot)
{
    if (objSharedScreens())
        return gObjPaletteFiles[slot];
    return gObjPaletteFilesSub[slot];
}

/* @implements main:020146FC ds objPaletteRotate
   moves the colours from first to last by so many places, forward or, below 0, back */
void objPaletteRotate(s32 slot, s32 first, s32 last, s32 steps, s32 screen)
{
    u16 colours[16];
    u32 dma;
    u16 colour;
    s32 i;

    if (objSharedScreens())
        screen = 0;
    for (i = 0; i < 16; i++) {
        switch (screen) {
        case 0:
            colours[i] = ((u16 *) (0x05000200 + slot * 32))[i];
            break;
        case 1:
            colours[i] = ((u16 *) (0x05000600 + slot * 32))[i];
            break;
        }
    }
    for (; steps < 0; steps++) {
        colour = colours[last];
        for (i = last; i > first; i--)
            colours[i] = colours[i - 1];
        colours[first] = colour;
    }
    for (; steps > 0; steps--) {
        colour = colours[first];
        for (i = first; i < last; i++)
            colours[i] = colours[i + 1];
        colours[last] = colour;
    }
    dma = GXi_DmaId;
    GX_SetDefaultDMA(-1);
    switch (screen) {
    case 0:
        GX_LoadOBJPltt(colours, slot * 32, 0x20);
        break;
    case 1:
        GXS_LoadOBJPltt(colours, slot * 32, 0x20);
        break;
    }
    GX_SetDefaultDMA(dma);
}

/* @implements main:020147F4 ds objPut
   the matrices lie in the last half of every object and stay */
void objPut(u32 place, u16 picture)
{
    *objListMainAt++ = place;
    *(u16 *) objListMainAt++ = picture;
}

/* @implements main:02014810 ds objPutSub */
void objPutSub(u32 place, u16 picture)
{
    *objListSubAt++ = place;
    *(u16 *) objListSubAt++ = picture;
}

#ifndef DS_NO_ASM

#pragma thumb off

/* @implements main:0201482C ds objCopyMoved */
asm void objCopyMoved(const u32 *from, s32 count, s32 dx, s32 dy, u32 *to)
{
    stmfd sp!, {r4, r5, r6}
    mvn r4, #0
    and r3, r3, r4, lsr #24
    orr r2, r3, r2, lsl #16         // what to add: dx << 16 | (u8) dy
    ldr r3, [sp, #0xc]
    bic r4, r4, #0xFF00
    bic r4, r4, #0xFE000000         // 01FF00FF, both places in the first word
next:
    ldr r5, [r0], #4
    bic r6, r5, r4
    add r5, r5, r2
    and r5, r5, r4
    orr r5, r6, r5
    str r5, [r3], #4
    ldrh r5, [r0], #4
    subs r1, r1, #1
    strh r5, [r3], #4
    bne next
    ldmfd sp!, {r4, r5, r6}
    bx lr
}

#pragma thumb on

#else

void objCopyMoved(const u32 *from, s32 count, s32 dx, s32 dy, u32 *to)
{
    u32 add = (u32) dx << 16 | (u8) dy;

    do {
        u32 word = *from++;

        *to++ = (word & ~0x01FF00FF) | ((word + add) & 0x01FF00FF);
        *(u16 *) to = *(const u16 *) from;
        from++;
        to++;
    } while (--count != 0);
}

#endif

/* @implements main:02014878 ds objRepeat
   takes objects of the frame before from the screen's memory, moves them, and notes where they will be */
void objRepeat(u32 **objs, s32 count, s32 dx, s32 dy)
{
    objCopyMoved(*objs, count, dx, dy, objListMainAt);
    *objs = (u32 *) ((u32) objListMainAt - (u32) objListMain + 0x07000000);
    objListMainAt += count * 2;
}

/* @implements main:020148B0 ds objRepeatSub */
void objRepeatSub(u32 **objs, s32 count, s32 dx, s32 dy)
{
    objCopyMoved(*objs, count, dx, dy, objListSubAt);
    *objs = (u32 *) ((u32) objListSubAt - (u32) objListSub + 0x07000400);
    objListSubAt += count * 2;
}

/* @implements main:020148E8 ds objSetPriority */
void objSetPriority(s32 priority)
{
    objPriority = priority;
}

/* @implements main:020148F4 ds objUseLists */
void objUseLists(s32 which)
{
    objListFilled = which;
    objListMain = gObjLists.main[which];
    objListSub = gObjLists.sub[which];
    objListMainAt = gObjListsAt.main[which];
    objListSubAt = gObjListsAt.sub[which];
    objListMainEnd = objListMain + OBJ_LIST_BYTES / 4;
    objListSubEnd = objListSub + OBJ_LIST_BYTES / 4;
}

/* @implements main:0201495C ds objSwapLists */
void objSwapLists(void)
{
    objUseLists(1 - objListFilled);
}

/* @implements main:02014970 ds objListsInit
   shared: the main hardware draws both screens */
void objListsInit(BOOL shared)
{
    u8 *lists;

    objSetPriority(1);
    objImageCountMain = 0;
    objImageCountSub = 0;
    objImagesMain = (ObjImage *) heapAlloc(512 * sizeof(ObjImage), 11);
    objImagesSub = objImagesMain + 256;
    lists = (u8 *) heapAlloc(2 * OBJ_LIST_BYTES, 11);
    gObjLists.main[0] = (u32 *) lists;
    gObjLists.main[1] = (u32 *) (lists + OBJ_LIST_BYTES);
    gObjListsAt.main[0] = (u32 *) lists;
    gObjListsAt.main[1] = (u32 *) (lists + OBJ_LIST_BYTES);
    lists = (u8 *) heapAlloc(2 * OBJ_LIST_BYTES, 12);
    gObjLists.sub[0] = (u32 *) lists;
    gObjLists.sub[1] = (u32 *) (lists + OBJ_LIST_BYTES);
    gObjListsAt.sub[0] = (u32 *) lists;
    gObjListsAt.sub[1] = (u32 *) (lists + OBJ_LIST_BYTES);
    objScreensShared = shared;
    spritesAllFreshNext = 0;
    spritesAllFresh = 0;
    objUseLists(0);
    vramEmpty(VRAM_MAIN_OBJ);
    vramEmpty(VRAM_SUB_OBJ);
    {
        BOOL both = shared ? TRUE : FALSE;

        objSetMapping(both);
        objSetMappingSub(both);
    }
    objPalettesInit();
    if (shared) {
        s32 y, x;
        ObjWords *obj;

        reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x60) | 0x20;
        for (s32 i = 0; i < 128; i++) {
            ((u32 *) &gObjPictureLayout[i])[0] = 0;
            ((u32 *) &gObjPictureLayout[i])[1] = 0;
        }
        obj = gObjPictureLayout;
        for (y = 0; y < 192; y += 64) {
            for (x = 0; x < 256; x += 64, obj++) {
                obj->place = (x & 0x1FF) << 16 | (0xC0000C00 | (u8) y);
                obj->picture = ((x >> 3) + (y >> 3) * 32) | 0xF000;
            }
        }
        DC_FlushRange(gObjPictureLayout, sizeof(gObjPictureLayout));
        GXS_LoadOAM(gObjPictureLayout, 0, sizeof(gObjPictureLayout));
    }
}

/* @implements main:02014ABC ds objListsEnd */
void objListsEnd(void)
{
    heapFree(gObjLists.sub[0]);
    gObjLists.sub[1] = NULL;
    gObjLists.sub[0] = NULL;
    heapFree(gObjLists.main[0]);
    gObjLists.main[1] = NULL;
    gObjLists.main[0] = NULL;
    objImagesSub = NULL;
    heapFree(objImagesMain);
    objImagesMain = NULL;
}

/* @implements main:02014AFC ds objListFinish
   hides what is left of the main list and begins it anew */
void objListFinish(void)
{
    ObjWords *obj = (ObjWords *) objListMainAt;
    ObjWords *end = (ObjWords *) objListMainEnd;

    while (obj < end) {
        obj->place = 0x200;
        obj->picture = 0;
        obj++;
    }
    objMatrixCountMain = 0;
    objListMainAt = objListMain;
    spritesAllFresh = spritesAllFreshNext;
    spritesAllFreshNext = 0;
}

/* @implements main:02014B4C ds objListFinishSub */
void objListFinishSub(void)
{
    ObjWords *obj = (ObjWords *) objListSubAt;
    ObjWords *end = (ObjWords *) objListSubEnd;

    while (obj < end) {
        obj->place = 0x200;
        obj->picture = 0;
        obj++;
    }
    objMatrixCountSub = 0;
    objListSubAt = objListSub;
}

/* @implements main:02014B88 ds objSharedScreens */
BOOL objSharedScreens(void)
{
    if (objScreensShared)
        return TRUE;
    return FALSE;
}

/* @implements main:02014B9C ds objPutMatrix
   the number of the matrix; after 31 the last one is used again */
s32 objPutMatrix(fx32 a, fx32 b, fx32 c, fx32 d)
{
    fx16 *to;

    if (objMatrixCountMain > 31)
        objMatrixCountMain = 31;
    to = (fx16 *) objListMain + 3 + objMatrixCountMain * 16;
    to[0] = a;
    to[4] = b;
    to[8] = c;
    to[12] = d;
    objMatrixCountMain++;
    return objMatrixCountMain - 1;
}

/* @implements main:02014BD8 ds objPutMatrixSub */
s32 objPutMatrixSub(fx32 a, fx32 b, fx32 c, fx32 d)
{
    fx16 *to;

    if (objMatrixCountSub > 31)
        objMatrixCountSub = 31;
    to = (fx16 *) objListSub + 3 + objMatrixCountSub * 16;
    to[0] = a;
    to[4] = b;
    to[8] = c;
    to[12] = d;
    objMatrixCountSub++;
    return objMatrixCountSub - 1;
}

/* @implements main:02014C14 ds objSendImage
   there is no test for a full queue, and the mark for compressed pictures is not looked at again */
void objSendImage(const void *src, s32 place, s32 size, BOOL packed)
{
    ObjImage *image = &objImagesMain[objImageCountMain];

    image->packed = packed;
    image->src = src;
    image->size = size;
    image->tile = place >> 5;
    objImageCountMain++;
}

/* @implements main:02014C4C ds objSendImageSub */
void objSendImageSub(const void *src, s32 place, s32 size, BOOL packed)
{
    ObjImage *image = &objImagesSub[objImageCountSub];

    image->packed = packed;
    image->src = src;
    image->size = size;
    image->tile = place >> 5;
    objImageCountSub++;
}

/* @implements main:02014C84 ds objLoadMain
   the finished list and the waiting pictures into video memory */
void objLoadMain(void)
{
    u32 *list = objScreensShared ? gObjLists.main[1 - objListFilled] : objListMain;

    if (list != NULL) {
        DC_StoreRange(list, OBJ_LIST_BYTES);
        GX_LoadOAM(list, 0, OBJ_LIST_BYTES);
    }
    for (s32 i = 0; i < objImageCountMain; i++)
        GX_LoadOBJ(objImagesMain[i].src, objImagesMain[i].tile << 5, objImagesMain[i].size);
    objImageCountMain = 0;
}

/* @implements main:02014D08 ds objLoadSub */
void objLoadSub(void)
{
    u32 *list = objScreensShared ? gObjLists.sub[1 - objListFilled] : objListSub;

    if (list != NULL) {
        DC_StoreRange(list, OBJ_LIST_BYTES);
        GXS_LoadOAM(list, 0, OBJ_LIST_BYTES);
    }
    for (s32 i = 0; i < objImageCountSub; i++)
        GXS_LoadOBJ(objImagesSub[i].src, objImagesSub[i].tile << 5, objImagesSub[i].size);
    objImageCountSub = 0;
}

/* @implements main:02014D8C ds objLoadSubOnMain
   the sub screen's objects when it is the main hardware's turn to draw them */
void objLoadSubOnMain(void)
{
    u32 *list = objScreensShared ? gObjLists.sub[1 - objListFilled] : objListSub;

    if (list != NULL) {
        DC_StoreRange(list, OBJ_LIST_BYTES);
        GX_LoadOAM(list, 0, OBJ_LIST_BYTES);
    }
    for (s32 i = 0; i < objImageCountSub; i++)
        GX_LoadOBJ(objImagesSub[i].src, objImagesSub[i].tile << 5, objImagesSub[i].size);
    objImageCountSub = 0;
}

/* @implements main:02014E10 ds objGetPriority */
s32 objGetPriority(void)
{
    return objPriority;
}

/* @implements main:02014E1C ds objSetMapping
   how far apart the pictures of the objects may begin, by the size of the memory */
void objSetMapping(BOOL shared)
{
    s32 size = vramSize(VRAM_MAIN_OBJ);
    u32 mode;
    s32 shift;

    if (shared && size <= vramSize(VRAM_SUB_OBJ))
        size = vramSize(VRAM_SUB_OBJ);
    mode = 0x10;
    shift = 5;
    if (size > 0x8000) {
        mode = 0x100010;
        shift = 6;
    }
    if (size > 0x10000) {
        mode = 0x200010;
        shift = 7;
    }
    if (size > 0x20000) {
        mode = 0x300010;
        shift = 8;
    }
    GX_SetOBJVRamModeChar(mode);
    objTileShiftMain = shift;
}

/* @implements main:02014E8C ds objSetMappingSub */
void objSetMappingSub(BOOL shared)
{
    s32 size = vramSize(VRAM_SUB_OBJ);
    u32 mode;
    s32 shift;

    if (shared && size <= vramSize(VRAM_MAIN_OBJ))
        size = vramSize(VRAM_MAIN_OBJ);
    mode = 0x10;
    shift = 5;
    if (size > 0x8000) {
        mode = 0x100010;
        shift = 6;
    }
    if (size > 0x10000) {
        mode = 0x200010;
        shift = 7;
    }
    GXS_SetOBJVRamModeChar(mode);
    objTileShiftSub = shift;
}

/* @implements main:02014EF0 ds objRedrawAll
   every sprite makes its objects anew in the next frame */
void objRedrawAll(void)
{
    spritesAllFreshNext = 1;
}

}
