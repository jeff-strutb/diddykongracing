/* fxMath.cpp: fixed-point arithmetic: limits, 32.32 numbers, the quadratic equation, mixing two colours.
   Two functions were written in assembly; the C of each stands beside it (DS_NO_ASM). */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define REG_SQRTCNT (*(volatile u16 *) 0x040002B0)
#define REG_SQRT_RESULT (*(volatile u32 *) 0x040002B4)
#define SQRT_BUSY 0x8000

#pragma thumb off

/* @implements main:0200FEC4 ds fxClamp */
s32 fxClamp(s32 x, s32 low, s32 high) {
    return x < low ? low : x > high ? high : x;
}

/* @implements main:0200FEE0 ds fxWrap
   round and round between two numbers, both of them reached */
s32 fxWrap(s32 x, s32 low, s32 high) {
    s32 range = high - low + 1;
    if (range == 0)
        return low;
    while (x < low)
        x += range;
    while (x > high)
        x -= range;
    return x;
}

/* @implements main:0200FF1C ds fxSnapToEnds
   what is so near an end goes to the end */
s32 fxSnapToEnds(s32 x, s32 margin, s32 low, s32 high) {
    if (x < low + margin)
        x = low;
    if (x > high - margin)
        x = high;
    return x;
}

/* @implements main:0200FF38 ds fxSqrtResult64
   what FX_SqrtAsync began, as a 32.32 number */
fx64c fxSqrtResult64(void) {
    while (REG_SQRTCNT & SQRT_BUSY)
        ;
    return (fx64c) ((u64) REG_SQRT_RESULT << 10);
}

#ifndef DS_NO_ASM

/* @implements main:0200FF6C ds fxMul64
   the product of two 32.32 numbers; the operands reach it as four words */
asm fx64c fxMul64(fx64c a, fx64c b) {
    stmdb sp!, {r4, r5, r6, r7}
    mov r6, #0
    mov r7, #0
    umull r4, r5, r0, r2
    umlal r5, r6, r0, r3
    ands r3, r3, r3
    submi r6, r6, r0
    umlal r5, r6, r1, r2
    ands r1, r1, r1
    submi r6, r6, r2
    smlal r6, r7, r1, r3
    mov r0, r5
    mov r1, r6
    ldmia sp!, {r4, r5, r6, r7}
    bx lr
}

#else

fx64c fxMul64(fx64c a, fx64c b) {
    u32 aLow = (u32) a, bLow = (u32) b;
    s32 aHigh = (s32) (a >> 32), bHigh = (s32) (b >> 32);
    return (fx64c) (((u64) aLow * bLow) >> 32) + (s64) aHigh * bLow + (s64) bHigh * aLow + ((s64) aHigh * bHigh << 32);
}

#endif

/* @implements main:0200FFA8 ds fxSolveQuadratic
   a x x + 2 b x + c = 0: how many solutions, and the solutions, the lower one first */
s32 fxSolveQuadratic(fx32 a, fx32 b, fx32 c, fx64c *low, fx64c *high) {
    FX_DivAsync(FX_ONE, a);
    fx64 inside = FX_MUL(b, b) - FX_MUL(a, c);
    if (inside < 0)
        return 0;
    FX_SqrtAsync((fx32) inside);
    fx64c inverse = FX_GetDivResultFx64c();
    fx64c middle = (fx64c) -b << 20;
    if (inside == 0) {
        if (low)
            *low = fxMul64(middle, inverse);
        return 1;
    }
    fx64c root = fxSqrtResult64();
    if (low)
        *low = fxMul64(middle - root, inverse);
    if (high)
        *high = fxMul64(middle + root, inverse);
    return 2;
}

#ifndef DS_NO_ASM

/* @implements main:020100C0 ds colourMix
   part: how much of a, 4096 all of it */
asm u32 colourMix(u32 a, u32 b, fx32 part) {
    stmdb sp!, {r5, r6}
    rsb r3, r2, #4096
    orr r2, r2, r3, lsl #16
    mov r3, #31
    orr r3, r3, r3, lsl #16
    orr r1, r0, r1, lsl #16
    and r0, r3, r1, lsr #10
    smulbb r5, r0, r2
    smlatt r5, r0, r2, r5
    mov r5, r5, lsr #12
    and r0, r3, r1, lsr #5
    smulbb r6, r0, r2
    smlatt r6, r0, r2, r6
    mov r6, r6, lsr #12
    and r0, r3, r1
    smulbb r1, r0, r2
    smlatt r1, r0, r2, r1
    mov r0, r1, lsr #12
    orr r0, r0, r6, lsl #5
    orr r0, r0, r5, lsl #10
    ldmia sp!, {r5, r6}
    bx lr
}

#else

u32 colourMix(u32 a, u32 b, fx32 part) {
    u32 both = a | b << 16;                             /* two colours of 16 bits, and what each weighs */
    u32 weights = part | (FX_ONE - part) << 16;
    s32 weightA = (s16) weights, weightB = (s16) (weights >> 16);
    u32 blue = (u32) ((s32) (both >> 10 & 31) * weightA + (s32) (both >> 26 & 31) * weightB) >> 12;
    u32 green = (u32) ((s32) (both >> 5 & 31) * weightA + (s32) (both >> 21 & 31) * weightB) >> 12;
    u32 red = (u32) ((s32) (both & 31) * weightA + (s32) (both >> 16 & 31) * weightB) >> 12;
    return red | green << 5 | blue << 10;
}

#endif

#pragma thumb on

}
