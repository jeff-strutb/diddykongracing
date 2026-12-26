/* vram.h: what each bank of video memory is for, and a heap in each such zone. */
#ifndef DS_VRAM_H
#define DS_VRAM_H
#include "ds.h"

enum { VRAM_TEXTURES, VRAM_PALETTES, VRAM_MAIN_BG, VRAM_SUB_BG, VRAM_MAIN_OBJ, VRAM_SUB_OBJ, VRAM_LCDC,
       VRAM_MAIN_OBJ_PALETTES, VRAM_SUB_OBJ_PALETTES, VRAM_ZONES };

/* A heap that keeps only one bit for each block, since the memory itself may not be readable. */
struct VramHeap {
    virtual void clear();
    virtual s32 alloc(s32 size);
    virtual s32 allocAligned(s32 size, s32 order);
    virtual void free(s32 offset, s32 size);
    virtual void destroy();
    virtual void del();
    s32 shift;                      /* 4: a block is 1 << shift bytes */
    s32 blocks;                     /* 8 */
    u32 *used;                      /* C */
};

extern "C" {
void vramInit(void);
void vramSetBanks(s32 zone, s32 banks);
void vramMakeHeap(s32 zone, s32 shift);
s32 vramAlloc(s32 zone, s32 size);                              /* the offset; -1 when full */
s32 vramAllocAligned(s32 zone, s32 size, s32 order);
void vramFree(s32 zone, s32 offset, s32 size);
void vramEmpty(s32 zone);
s32 vramSize(s32 zone);
s32 vramBanksSize(s32 banks);
}
#endif
