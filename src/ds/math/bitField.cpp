/* bitField.cpp: numbers of any width up to 32 bits out of a run of bits, as the packed animations keep them. The lowest
   bit comes first. Written in assembly for its loads of two words at once; the C stands beside it (DS_NO_ASM). */
#include "ds.h"

extern "C" {

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements itcm:01FFE658 ds wordBitsRead
   width bits from the place bit on, with a sign when isSigned is TRUE */
asm s32 wordBitsRead(const u32 *data, u32 bit, s32 width, BOOL isSigned) {
    cmp r3, #1
    mov r3, r1, lsr #5
    add r0, r0, r3, lsl #2
    and r3, r1, #31
    ldrd r0, [r0]
    rsb r2, r2, #32
    mov r0, r0, lsr r3
    rsb r3, r3, #32
    orr r0, r0, r1, lsl r3
    mov r0, r0, lsl r2
    movne r0, r0, lsr r2
    moveq r0, r0, asr r2
    bx lr
}

/* @implements itcm:01FFE68C ds wordBitsReadUnsigned */
asm u32 wordBitsReadUnsigned(const u32 *data, u32 bit, s32 width) {
    mov r3, r1, lsr #5
    add r0, r0, r3, lsl #2
    and r3, r1, #31
    ldrd r0, [r0]
    rsb r2, r2, #32
    mov r0, r0, lsr r3
    rsb r3, r3, #32
    orr r0, r0, r1, lsl r3
    mov r0, r0, lsl r2
    mov r0, r0, lsr r2
    bx lr
}

/* @implements itcm:01FFE6B8 ds wordBitsReadVec
   three numbers with a sign, one behind the other */
asm void wordBitsReadVec(const u32 *data, u32 bit, s32 width, Vec *out) {
    stmdb sp!, {r4, r6, r8, r9}
    rsb r6, r2, #32
    mov r4, r1, lsr #5
    add r8, r0, r4, lsl #2
    ldrd r8, [r8]
    and r4, r1, #31
    mov r8, r8, lsr r4
    rsb r4, r4, #32
    orr r8, r8, r9, lsl r4
    mov r8, r8, lsl r6
    mov r8, r8, asr r6
    str r8, [r3]
    add r1, r1, r2
    mov r4, r1, lsr #5
    add r8, r0, r4, lsl #2
    ldrd r8, [r8]
    and r4, r1, #31
    mov r8, r8, lsr r4
    rsb r4, r4, #32
    orr r8, r8, r9, lsl r4
    mov r8, r8, lsl r6
    mov r8, r8, asr r6
    str r8, [r3, #4]
    add r1, r1, r2
    mov r4, r1, lsr #5
    add r8, r0, r4, lsl #2
    ldrd r8, [r8]
    and r4, r1, #31
    mov r8, r8, lsr r4
    rsb r4, r4, #32
    orr r8, r8, r9, lsl r4
    mov r8, r8, lsl r6
    mov r8, r8, asr r6
    str r8, [r3, #8]
    ldmia sp!, {r4, r6, r8, r9}
    bx lr
}

#else

static inline u32 bitsOnTop(const u32 *data, u32 bit, s32 width) {
    const u32 *word = &data[bit >> 5];
    u64 two = word[0] | (u64) word[1] << 32;
    return (u32) (two >> (bit & 31)) << 32 - width;
}

s32 wordBitsRead(const u32 *data, u32 bit, s32 width, BOOL isSigned) {
    u32 top = bitsOnTop(data, bit, width);
    return isSigned == TRUE ? (s32) top >> 32 - width : (s32) (top >> 32 - width);
}

u32 wordBitsReadUnsigned(const u32 *data, u32 bit, s32 width) {
    return bitsOnTop(data, bit, width) >> 32 - width;
}

void wordBitsReadVec(const u32 *data, u32 bit, s32 width, Vec *out) {
    out->x = (s32) bitsOnTop(data, bit, width) >> 32 - width;
    out->y = (s32) bitsOnTop(data, bit + width, width) >> 32 - width;
    out->z = (s32) bitsOnTop(data, bit + width * 2, width) >> 32 - width;
}

#endif

#pragma thumb on

}
