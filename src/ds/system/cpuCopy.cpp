/* cpuCopy.cpp: the library's copy by words, as the game has it in fast memory: four words a turn of the loop, and the
   rest by a jump into the middle of the last turn. */
#include "ds.h"

extern "C" {

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements itcm:01FFC250 ds MIi_CpuCopy32
   size in bytes, a multiple of 4 */
asm void MIi_CpuCopy32(const void *src, void *dst, u32 size) {
next:
    subs r2, r2, #16
    bpl four
    cmn r2, #16
    subgt pc, pc, r2, lsl #1
    bx lr
four:
    ldr r3, [r0], #4
    str r3, [r1], #4
    ldr r3, [r0], #4
    str r3, [r1], #4
    ldr r3, [r0], #4
    str r3, [r1], #4
    ldr r3, [r0], #4
    str r3, [r1], #4
    b next
}

#else

/* the same for every multiple of 4. For another size the ROM's jump lands between a load and its store and writes
   what the register held before, which C cannot say: this one is not certified */
void MIi_CpuCopy32(const void *src, void *dst, u32 size) {
    const u32 *from = (const u32 *) src;
    u32 *to = (u32 *) dst;
    for (s32 left = size; left > 0; left -= 4)
        *to++ = *from++;
}

#endif

#pragma thumb on

}
