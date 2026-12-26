/* vram.cpp: the banks of video memory, what each is given to, and a heap for each use. */
#include "ds.h"
#include "nitro.h"
#include "vram.h"

extern "C" {

extern u8 vtVramHeap[];
extern s32 gVramBanksUsed;                                          /* all banks given out */
extern struct { s32 banks; VramHeap *heap; } gVramZones[VRAM_ZONES];

s32 bitsFindFree(s32 count, const u32 *used, s32 end);         /* the first of so many zero bits in a row; -1 none */
void *objectNew(u32 size);
void *arrayNew(u32 size);
void objectFree(void *p);
void arrayFree(void *p);

s32 vramHeapBlocks(VramHeap *self, s32 bytes);
s32 vramHeapWords(VramHeap *self, s32 blocks);
void vramAllOff(void);

/* @implements main:020178F8 ds vramHeapInit */
VramHeap *vramHeapInit(VramHeap *self, s32 bytes, s32 shift)
{
    *(void **) self = vtVramHeap;
    self->shift = shift;
    self->blocks = vramHeapBlocks(self, bytes);
    self->used = (u32 *) arrayNew(vramHeapWords(self, self->blocks) * sizeof(u32));
    self->clear();
    return self;
}

/* @implements main:02017928 ds vramHeapDestroy */
VramHeap *vramHeapDestroy(VramHeap *self)
{
    *(void **) self = vtVramHeap;
    if (self->used != NULL) {
        arrayFree(self->used);
        self->used = NULL;
    }
    return self;
}

/* @implements main:02017948 ds vramHeapDelete */
VramHeap *vramHeapDelete(VramHeap *self)
{
    *(void **) self = vtVramHeap;
    if (self->used != NULL) {
        arrayFree(self->used);
        self->used = NULL;
    }
    objectFree(self);
    return self;
}

/* @implements main:0201796C ds vramHeapClear */
void vramHeapClear(VramHeap *self)
{
    s32 bytes = vramHeapWords(self, self->blocks) * sizeof(u32);

    MI_CpuClear32(self->used, bytes);
}

/* @implements main:02017984 ds vramHeapBlocks */
s32 vramHeapBlocks(VramHeap *self, s32 bytes)
{
    s32 mask = (1 << self->shift) - 1;
    s32 blocks = bytes >> self->shift;

    if (bytes & mask)
        blocks++;
    return blocks;
}

/* @implements main:02017998 ds vramHeapWords */
s32 vramHeapWords(VramHeap *self, s32 blocks)
{
    s32 words = blocks >> 5;

    if (blocks & 31)
        words++;
    return words;
}

/* @implements main:020179A4 ds vramHeapMark */
void vramHeapMark(VramHeap *self, u32 at, s32 count, BOOL used)
{
    while (count != 0) {
        s32 bit = at & 31;
        s32 part = 32 - bit;
        u32 mask;

        if (part > count)
            part = count;
        mask = (1 << part) - 1;
        if (used)
            self->used[at >> 5] |= mask << bit;
        else
            self->used[at >> 5] &= ~(mask << bit);
        count -= part;
        at += part;
    }
}

static inline s32 toBlocks(VramHeap *self, s32 bytes) { return bytes >> self->shift; }

/* @implements main:02017A00 ds vramHeapFindIn
   looks in one stretch of 1 << order bytes, from the word it begins in: right only if that is a multiple of 32 blocks */
s32 vramHeapFindIn(VramHeap *self, s32 count, s32 order, s32 index)
{
    s32 at = toBlocks(self, index << order);
    s32 end = toBlocks(self, 1 << order);
    s32 found;

    end += at;
    found = bitsFindFree(count, &self->used[at >> 5], end - at);
    if (found != -1)
        return at + found;
    return -1;
}

/* @implements main:02017A34 ds vramHeapAllocAligned
   within one stretch of 1 << order bytes */
s32 vramHeapAllocAligned(VramHeap *self, s32 size, s32 order)
{
    s32 count = vramHeapBlocks(self, size);
    s32 stretches = (self->blocks << self->shift) >> order;

    for (s32 i = 0; i < stretches; i++) {
        s32 at = vramHeapFindIn(self, count, order, i);

        if (at != -1) {
            vramHeapMark(self, at, count, TRUE);
            return at << self->shift;
        }
    }
    return -1;
}

/* @implements main:02017A8C ds vramHeapAlloc */
s32 vramHeapAlloc(VramHeap *self, s32 size)
{
    s32 count = vramHeapBlocks(self, size);
    s32 at = bitsFindFree(count, self->used, self->blocks);

    if (at != -1) {
        vramHeapMark(self, at, count, TRUE);
        return at << self->shift;
    }
    return -1;
}

/* @implements main:02017ABC ds vramHeapFree */
void vramHeapFree(VramHeap *self, s32 offset, s32 size)
{
    s32 count = vramHeapBlocks(self, size);

    vramHeapMark(self, offset >> self->shift, count, FALSE);
}

/* @implements main:02017ADC ds vramHeapBaseDelete */
void *vramHeapBaseDelete(void *self)
{
    objectFree(self);
    return self;
}

/* @implements main:02017AE8 ds vramHeapBaseDestroy */
void vramHeapBaseDestroy(void)
{
}

/* @implements main:02017AEC ds vramInit */
void vramInit(void)
{
    vramAllOff();
    gVramBanksUsed = 0;
    for (s32 i = 0; i < VRAM_ZONES; i++) {
        gVramZones[i].banks = 0;
        gVramZones[i].heap = NULL;
    }
}

/* @implements main:02017B14 ds vramWipe
   all banks to zero, no objects, black palettes */
void vramWipe(void)
{
    vramAllOff();
    MI_CpuClearFast((void *) 0x06800000, 0xA4000);
    MI_CpuFillFast((void *) 0x07000000, 0xC0, 0x400);
    MI_CpuClearFast((void *) 0x05000000, 0x400);
    MI_CpuFillFast((void *) 0x07000400, 0xC0, 0x400);
    MI_CpuClearFast((void *) 0x05000400, 0x400);
}

/* @implements main:02017B68 ds vramEnd */
void vramEnd(void)
{
    for (s32 i = 0; i < VRAM_ZONES; i++) {
        VramHeap *heap = gVramZones[i].heap;

        if (heap != NULL) {
            if (heap != NULL)
                heap->del();
            gVramZones[i].heap = NULL;
        }
    }
}

/* @implements main:02017B90 ds vramSetBanks
   the zone has no heap until vramMakeHeap */
void vramSetBanks(s32 zone, s32 banks)
{
    VramHeap *heap;

    switch (zone) {
    case VRAM_TEXTURES:
        GX_SetBankForTex(banks);
        break;
    case VRAM_PALETTES:
        GX_SetBankForTexPltt(banks);
        break;
    case VRAM_MAIN_BG:
        GX_SetBankForBG(banks);
        break;
    case VRAM_SUB_BG:
        GX_SetBankForSubBG(banks);
        break;
    case VRAM_MAIN_OBJ:
        GX_SetBankForOBJ(banks);
        break;
    case VRAM_SUB_OBJ:
        GX_SetBankForSubOBJ(banks);
        break;
    case VRAM_LCDC:
        GX_SetBankForLCDC(banks);
        break;
    case VRAM_MAIN_OBJ_PALETTES:
        GX_SetBankForOBJExtPltt(banks);
        break;
    case VRAM_SUB_OBJ_PALETTES:
        GX_SetBankForSubOBJExtPltt(banks);
        break;
    }
    gVramBanksUsed |= banks;
    gVramZones[zone].banks = banks;
    heap = gVramZones[zone].heap;
    if (heap != NULL) {
        if (heap != NULL)
            heap->del();
        gVramZones[zone].heap = NULL;
    }
}

/* @implements main:02017C30 ds vramMakeHeap */
void vramMakeHeap(s32 zone, s32 shift)
{
    VramHeap *heap;
    VramHeap *old = gVramZones[zone].heap;

    if (old != NULL) {
        if (old != NULL)
            old->del();
        gVramZones[zone].heap = NULL;
    }
    heap = (VramHeap *) objectNew(sizeof(VramHeap));
    if (heap != NULL)
        heap = vramHeapInit(heap, vramBanksSize(gVramZones[zone].banks), shift);
    gVramZones[zone].heap = heap;
}

/* the banks */
enum { BANK_A = 1, BANK_B = 2, BANK_C = 4, BANK_D = 8, BANK_E = 0x10, BANK_F = 0x20, BANK_G = 0x40, BANK_H = 0x80, BANK_I = 0x100 };

/* @implements main:02017C74 ds vramSetLayout
   1 and 3 have no backgrounds on the main screen but that of the 3D picture, 2 is for menus */
void vramSetLayout(s32 layout)
{
    switch ((u32) layout) {
    case 0:
        break;
    case 1:
        vramSetBanks(VRAM_TEXTURES, BANK_B | BANK_C | BANK_D);
        vramMakeHeap(VRAM_TEXTURES, 7);
        vramSetBanks(VRAM_MAIN_OBJ, BANK_F);
        vramMakeHeap(VRAM_MAIN_OBJ, 4);
        vramSetBanks(VRAM_PALETTES, BANK_E);
        vramMakeHeap(VRAM_PALETTES, 4);
        vramSetBanks(VRAM_MAIN_OBJ_PALETTES, BANK_G);
        vramMakeHeap(VRAM_MAIN_OBJ_PALETTES, 9);
        vramSetBanks(VRAM_SUB_BG, BANK_H);
        vramMakeHeap(VRAM_SUB_BG, 5);
        vramSetBanks(VRAM_SUB_OBJ, BANK_I);
        vramMakeHeap(VRAM_SUB_OBJ, 4);
        break;
    case 3:
        vramSetBanks(VRAM_TEXTURES, BANK_A | BANK_B);
        vramMakeHeap(VRAM_TEXTURES, 10);
        vramSetBanks(VRAM_MAIN_OBJ, BANK_E);
        vramMakeHeap(VRAM_MAIN_OBJ, 4);
        vramSetBanks(VRAM_PALETTES, BANK_F);
        vramMakeHeap(VRAM_PALETTES, 4);
        vramSetBanks(VRAM_MAIN_OBJ_PALETTES, BANK_G);
        vramMakeHeap(VRAM_MAIN_OBJ_PALETTES, 9);
        vramSetBanks(VRAM_SUB_OBJ, BANK_I);
        vramMakeHeap(VRAM_SUB_OBJ, 4);
        break;
    case 2:
        vramSetBanks(VRAM_TEXTURES, BANK_A);
        vramMakeHeap(VRAM_TEXTURES, 10);
        vramSetBanks(VRAM_MAIN_BG, BANK_B);
        vramMakeHeap(VRAM_MAIN_BG, 5);
        vramSetBanks(VRAM_SUB_BG, BANK_C);
        vramMakeHeap(VRAM_SUB_BG, 5);
        vramSetBanks(VRAM_MAIN_OBJ, BANK_E);
        vramMakeHeap(VRAM_MAIN_OBJ, 4);
        vramSetBanks(VRAM_SUB_OBJ, BANK_D);
        vramMakeHeap(VRAM_SUB_OBJ, 4);
        vramSetBanks(VRAM_PALETTES, BANK_F);
        vramMakeHeap(VRAM_PALETTES, 4);
        vramSetBanks(VRAM_MAIN_OBJ_PALETTES, BANK_G);
        vramMakeHeap(VRAM_MAIN_OBJ_PALETTES, 9);
        vramSetBanks(VRAM_SUB_OBJ_PALETTES, BANK_I);
        vramMakeHeap(VRAM_SUB_OBJ_PALETTES, 9);
        break;
    }
}

/* @implements main:02017DCC ds vramAlloc */
s32 vramAlloc(s32 zone, s32 size)
{
    return gVramZones[zone].heap->alloc(size);
}

/* @implements main:02017DE0 ds vramAllocAligned */
s32 vramAllocAligned(s32 zone, s32 size, s32 order)
{
    return gVramZones[zone].heap->allocAligned(size, order);
}

/* @implements main:02017DF4 ds vramFree */
void vramFree(s32 zone, s32 offset, s32 size)
{
    gVramZones[zone].heap->free(offset, size);
}

/* @implements main:02017E08 ds vramEmpty */
void vramEmpty(s32 zone)
{
    gVramZones[zone].heap->clear();
}

/* @implements main:02017E1C ds vramSize */
s32 vramSize(s32 zone)
{
    if (gVramZones[zone].heap == NULL)
        return 0;
    return vramBanksSize(gVramZones[zone].banks);
}

/* @implements main:02017E40 ds vramBanksSize */
s32 vramBanksSize(s32 banks)
{
    s32 size = 0;

    if (banks & BANK_A)
        size += 128;
    if (banks & BANK_B)
        size += 128;
    if (banks & BANK_C)
        size += 128;
    if (banks & BANK_D)
        size += 128;
    if (banks & BANK_E)
        size += 64;
    if (banks & BANK_F)
        size += 16;
    if (banks & BANK_G)
        size += 16;
    if (banks & BANK_H)
        size += 32;
    if (banks & BANK_I)
        size += 16;
    return size << 10;
}

/* @implements main:02017E90 ds vramAllOff
   every bank to the processor */
void vramAllOff(void)
{
    GX_SetBankForTex(0);
    GX_SetBankForTexPltt(0);
    GX_SetBankForBG(0);
    GX_SetBankForSubBG(0);
    GX_SetBankForOBJ(0);
    GX_SetBankForSubOBJ(0);
    GX_SetBankForOBJExtPltt(0);
    GX_SetBankForSubOBJExtPltt(0);
    GX_SetBankForLCDC(0x1FF);
}

}
