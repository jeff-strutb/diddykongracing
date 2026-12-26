/* fxVector.cpp: the game's own fixed-point arithmetic, in fast memory: going from one value to another, division
   by the divider unit, rotation matrices, vectors. An angle's full turn is 1 << 20.
   Ten of the functions were written in assembly: they save registers without lr, keep values in registers a C function
   may not use so, or use flags across an addition. Here they are assembly too, and the C of each stands beside it for
   machines without this one's instructions (DS_NO_ASM). */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define MUL_DOWN(a, b) ((fx32) (((s64) (a) * (b)) >> 12))       /* no rounding */
#define SUM2(a, b, c, d) ((fx32) (((s64) (a) * (b) + (s64) (c) * (d)) >> 12))

#define ANGLE_FULL 0x100000
#define ANGLE_HALF 0x80000

/* the divider: control at 280, two 64-bit operands, two 64-bit results */
#define REG_DIVCNT (*(volatile u16 *) 0x04000280)
#define REG_DIV_NUMER (*(volatile u32 *) 0x04000290)
#define REG_DIV_DENOM (*(volatile u64 *) 0x04000298)
#define REG_DIV_RESULT (*(volatile u32 *) 0x040002A0)
#define REG_DIV_REMAIN (*(volatile u32 *) 0x040002A8)

extern const s16 FX_SinCosTable_[];                  /* sine and cosine in turn, 4096 to a turn */
extern fx32 fxSinCos(fx32 angle, fx32 *sin);
extern void mtx43MoveWithin(Mtx43 *m, Mtx43 *out, Vec *pos);
extern void MTX_RotX43_(Mtx43 *m, fx32 sinVal, fx32 cosVal);
extern void MTX_RotZ43_(Mtx43 *m, fx32 sinVal, fx32 cosVal);

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements itcm:01FFB12C ds angleLerp
   from angle a toward b by the short way */
asm fx32 angleLerp(fx32 a, fx32 b, fx32 t) {
    mvn r3, #0
    and r0, r0, r3, lsr #12
    and r1, r1, r3, lsr #12
    subs r1, r1, r0
    addmi r3, r1, #ANGLE_FULL
    subpl r3, r1, #ANGLE_FULL
    cmp r1, #ANGLE_HALF
    movgt r1, r3
    cmn r1, #ANGLE_HALF
    movlt r1, r3
    mul r1, r1, r2
    add r0, r0, r1, asr #12
    bx lr
}

/* @implements itcm:01FFB160 ds fxLerp */
asm fx32 fxLerp(fx32 a, fx32 b, fx32 t) {
    sub r1, r1, r0
    smull r2, r3, r1, r2
    add r0, r0, r2, lsr #12
    add r0, r0, r3, lsl #20
    bx lr
}

/* @implements itcm:01FFB174 ds vecLerp */
asm void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9}
    ldmia r0, {r4, r6, r8}
    ldmia r1, {r5, r7, r9}
    sub r5, r5, r4
    smull r0, r1, r5, r3
    add r4, r4, r0, lsr #12
    add r4, r4, r1, lsl #20
    sub r7, r7, r6
    smull r0, r1, r7, r3
    add r6, r6, r0, lsr #12
    add r6, r6, r1, lsl #20
    sub r9, r9, r8
    smull r0, r1, r9, r3
    add r8, r8, r0, lsr #12
    add r8, r8, r1, lsl #20
    stmia r2, {r4, r6, r8}
    ldmia sp!, {r4, r5, r6, r7, r8, r9}
    bx lr
}

#else

fx32 angleLerp(fx32 a, fx32 b, fx32 t) {
    s32 way;
    a &= ANGLE_FULL - 1;
    b &= ANGLE_FULL - 1;
    way = b - a;
    if (way > ANGLE_HALF)
        way -= ANGLE_FULL;
    else if (way < -ANGLE_HALF)
        way += ANGLE_FULL;
    return a + (way * t >> 12);
}

fx32 fxLerp(fx32 a, fx32 b, fx32 t) {
    return a + MUL_DOWN(b - a, t);
}

void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t) {
    fx32 x = a->x + MUL_DOWN(b->x - a->x, t);
    fx32 y = a->y + MUL_DOWN(b->y - a->y, t);
    fx32 z = a->z + MUL_DOWN(b->z - a->z, t);
    out->x = x;
    out->y = y;
    out->z = z;
}

#endif

/* @implements itcm:01FFB1BC ds fxEaseOut
   from a to b, fast at first: t goes through a quarter of the sine */
fx32 fxEaseOut(fx32 a, fx32 b, fx32 t) {
    return fxLerp(a, b, FX_SinCosTable_[((u16) (t << 2) >> 4) * 2]);
}

/* @implements itcm:01FFB1E4 ds fxBump
   from a to b and back: half of the sine */
fx32 fxBump(fx32 a, fx32 b, fx32 t) {
    return fxLerp(a, b, FX_SinCosTable_[((u16) (t << 3) >> 4) * 2]);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFB20C ds fxApproach
   a part of the way from a to b each time; b itself once the step is nothing or too far */
asm fx32 fxApproach(fx32 a, fx32 b, fx32 part) {
    stmdb sp!, {r4, r5}
    sub r3, r1, r0
    smull r4, r5, r3, r2
    mov r4, r4, lsr #12
    orrs r4, r4, r5, lsl #20
    add r0, r0, r4
    moveq r0, r1
    sub r2, r1, r0
    eors r2, r2, r3
    movmi r0, r1
    ldmia sp!, {r4, r5}
    bx lr
}

/* @implements itcm:01FFB23C ds fxStep
   a fixed step from a toward b, and not past it */
asm fx32 fxStep(fx32 a, fx32 b, fx32 step) {
    subs r3, r1, r0
    addgt r0, r0, r2
    sublt r0, r0, r2
    sub r2, r1, r0
    eors r3, r3, r2
    movmi r0, r1
    bx lr
}

#else

fx32 fxApproach(fx32 a, fx32 b, fx32 part) {
    fx32 way = b - a;
    fx32 step = MUL_DOWN(way, part);
    a += step;
    if (step == 0)
        a = b;
    if (((b - a) ^ way) < 0)
        a = b;
    return a;
}

fx32 fxStep(fx32 a, fx32 b, fx32 step) {
    fx32 way = b - a;
    if (way > 0)
        a += step;
    else if (way < 0)
        a -= step;
    if (((b - a) ^ way) < 0)
        a = b;
    return a;
}

#endif

/* @implements itcm:01FFB258 ds divideS32 */
s32 divideS32(s32 a, s32 b) {
    REG_DIVCNT = 0;
    REG_DIV_NUMER = a;
    REG_DIV_DENOM = (u32) b;
    while (REG_DIVCNT & 0x8000)
        ;
    return REG_DIV_RESULT;
}

/* @implements itcm:01FFB294 ds remainderS32 */
s32 remainderS32(s32 a, s32 b) {
    REG_DIVCNT = 0;
    REG_DIV_NUMER = a;
    REG_DIV_DENOM = (u32) b;
    while (REG_DIVCNT & 0x8000)
        ;
    return REG_DIV_REMAIN;
}

BOOL isPowerOfTwo(u32 x);

/* @implements itcm:01FFB2D0 ds remainderFast
   the remainder; for a power of two without the divider, and then never negative */
s32 remainderFast(s32 a, s32 b) {
    if (isPowerOfTwo(b))
        return a & b - 1;
    REG_DIVCNT = 0;
    REG_DIV_NUMER = a;
    REG_DIV_DENOM = (u32) b;
    while (REG_DIVCNT & 0x8000)
        ;
    return REG_DIV_REMAIN;
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFB32C ds isPowerOfTwo */
asm BOOL isPowerOfTwo(u32 x) {
    clz r1, r0
    mov r2, #0x80000000
    cmp r0, r2, lsr r1
    moveq r0, #1
    movne r0, #0
    bx lr
}

/* @implements itcm:01FFB344 ds searchU16
   the place of a value in a table that rises, -2 when it is not there; the entry at end is never found unless 0 is */
asm s32 searchU16(const u16 *table, s32 end, s32 value) {
    stmdb sp!, {r4, r5}
    mov r4, r0
    mov r3, #0
next:
    add r0, r1, r3
    mov r0, r0, lsr #1
    add r5, r4, r0, lsl #1
    ldrh r5, [r5]
    cmp r5, r2
    beq done
    cmp r3, r0
    beq none
    cmp r5, r2
    movgt r1, r0
    movle r3, r0
    b next
none:
    mvn r0, #1
done:
    ldmia sp!, {r4, r5}
    bx lr
}

/* @implements itcm:01FFB38C ds mtx33Scale
   all nine by one factor, rounded in the last place of the low half only */
asm void mtx33Scale(const Mtx33 *m, Mtx33 *out, fx32 s) {
    stmdb sp!, {r4, r5}
    ldr r4, [r0], #4
    mov r3, #0x800
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    ldr r4, [r0], #4
    str r5, [r1], #4
    smull r4, r5, r4, r2
    add r4, r3, r4, lsr #12
    add r5, r4, r5, lsl #20
    str r5, [r1], #4
    ldmia sp!, {r4, r5}
    bx lr
}

/* @implements itcm:01FFB450 ds mtx33FromAngles
   turned about z, then x, then y */
asm void mtx33FromAngles(Mtx33 *m, const Vec *angle) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    mov r8, r0
    mov r9, r1
    sub sp, sp, #12
    ldr r0, [r9, #8]
    add r1, sp, #8
    bl fxSinCos
    mov r6, r0
    ldr r0, [r9, #4]
    add r1, sp, #4
    bl fxSinCos
    mov r4, r0
    ldr r0, [r9]
    add r1, sp, #0
    bl fxSinCos
    ldmia sp!, {r3, r5, r7}
    mov r2, r0
    smull r10, r11, r3, r7
    mov r10, r10, lsr #12
    orr r10, r10, r11, lsl #20
    smull r11, r12, r3, r6
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    smull r12, lr, r4, r6
    smlal r12, lr, r5, r10
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r2, r7
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    rsb r12, r5, #0
    smull r12, lr, r12, r6
    smlal r12, lr, r10, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r11, r5
    rsb r1, r4, #0
    smlal r12, lr, r1, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r2, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r5, r7
    smlal r12, lr, r11, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r2, r5
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    rsb r9, r3, #0
    smull r12, lr, r2, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
}

#else

BOOL isPowerOfTwo(u32 x) {
    u32 bit = 0x80000000;
    while (bit > x)
        bit >>= 1;
    return x == bit;
}

s32 searchU16(const u16 *table, s32 end, s32 value) {
    s32 low = 0;
    for (;;) {
        s32 middle = (u32) (end + low) >> 1;
        if (table[middle] == value)
            return middle;
        if (low == middle)
            return -2;
        if (table[middle] > value)
            end = middle;
        else
            low = middle;
    }
}

void mtx33Scale(const Mtx33 *m, Mtx33 *out, fx32 s) {
    s32 i;
    for (i = 0; i < 9; i++)
        (&out->m[0][0])[i] = MUL_DOWN((&m->m[0][0])[i], s) + 0x800;
}

/* the last of the four orders of mtx43FromAngles */
static void mtx33Rot3(fx32 (*m)[3], const Vec *angle) {
    fx32 sx, sy, sz, cx, cy, cz, a, b;
    cz = fxSinCos(angle->z, &sz);
    cy = fxSinCos(angle->y, &sy);
    cx = fxSinCos(angle->x, &sx);
    a = MUL_DOWN(sx, sz);
    b = MUL_DOWN(sx, cz);
    m[0][0] = SUM2(cy, cz, sy, a);
    m[0][1] = MUL_DOWN(cx, sz);
    m[0][2] = SUM2(-sy, cz, a, cy);
    m[1][0] = SUM2(b, sy, -cy, sz);
    m[1][1] = MUL_DOWN(cx, cz);
    m[1][2] = SUM2(sy, sz, b, cy);
    m[2][0] = MUL_DOWN(cx, sy);
    m[2][1] = -sx;
    m[2][2] = MUL_DOWN(cx, cy);
}

void mtx33FromAngles(Mtx33 *m, const Vec *angle) {
    mtx33Rot3(m->m, angle);
}

#endif

/* @implements itcm:01FFB53C ds vecScaleRounded */
void vecScaleRounded(fx32 s, const Vec *v, Vec *out) {
    out->x = FX_MUL(s, v->x);
    out->y = FX_MUL(s, v->y);
    out->z = FX_MUL(s, v->z);
}

/* @implements itcm:01FFB594 ds mtxScaledY
   s along the matrix's second axis */
void mtxScaledY(fx32 s, const Mtx43 *m, Vec *out) {
    out->x = FX_MUL(s, m->m[1][0]);
    out->y = FX_MUL(s, m->m[1][1]);
    out->z = FX_MUL(s, m->m[1][2]);
}

/* @implements itcm:01FFB5EC ds mtxMoveAlongY
   a place moved by s along the matrix's second axis */
void mtxMoveAlongY(fx32 s, const Mtx43 *m, const Vec *from, Vec *out) {
    out->x = from->x + FX_MUL(s, m->m[1][0]);
    out->y = from->y + FX_MUL(s, m->m[1][1]);
    out->z = from->z + FX_MUL(s, m->m[1][2]);
}

/* @implements itcm:01FFB660 ds mtxScaledZ
   s along the matrix's third axis */
void mtxScaledZ(fx32 s, const Mtx43 *m, Vec *out) {
    out->x = FX_MUL(s, m->m[2][0]);
    out->y = FX_MUL(s, m->m[2][1]);
    out->z = FX_MUL(s, m->m[2][2]);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFB6B8 ds mtx43FromAngles
   order 0: about x, y, z; 1: x, y, z by the library's products; 2: y, x, z; 3: z, x, y; no translation.
   In order 2 the two negated terms are one too low */
asm void mtx43FromAngles(Mtx43 *m, const Vec *angle, s32 order) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    mov r8, r0
    mov r9, r1
    mov r10, r2
    mov r1, #0
    str r1, [r0, #0x24]
    str r1, [r0, #0x28]
    str r1, [r0, #0x2c]
    sub sp, sp, #12
    ldr r0, [r9, #8]
    add r1, sp, #8
    bl fxSinCos
    mov r6, r0
    ldr r0, [r9, #4]
    add r1, sp, #4
    bl fxSinCos
    mov r4, r0
    ldr r0, [r9]
    add r1, sp, #0
    bl fxSinCos
    mov r2, r0
    ldmia sp!, {r3, r5, r7}
    cmp r10, #0
    beq xyz
    cmp r10, #3
    beq zxy
    cmp r10, #2
    beq yxz
    cmp r10, #1
    beq product
xyz:
    smull r10, r11, r2, r5
    mov r10, r10, lsr #12
    orr r10, r10, r11, lsl #20
    smull r11, r12, r3, r5
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    smull r12, lr, r4, r6
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r4, r7
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    rsb r12, r5, #0
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r11, r6
    rsb r1, r2, #0
    smlal r12, lr, r1, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r11, r7
    smlal r12, lr, r2, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r3, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r10, r6
    smlal r12, lr, r3, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r10, r7
    rsb r9, r3, #0
    smlal r12, lr, r9, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r2, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
zxy:
    smull r10, r11, r3, r7
    mov r10, r10, lsr #12
    orr r10, r10, r11, lsl #20
    smull r11, r12, r3, r6
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    smull r12, lr, r4, r6
    smlal r12, lr, r5, r10
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r2, r7
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    rsb r12, r5, #0
    smull r12, lr, r12, r6
    smlal r12, lr, r10, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r11, r5
    rsb r1, r4, #0
    smlal r12, lr, r1, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r2, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r5, r7
    smlal r12, lr, r11, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r2, r5
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    rsb r9, r3, #0
    smull r12, lr, r2, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
yxz:
    smull r10, r11, r3, r5
    mov r10, r10, lsr #12
    orr r10, r10, r11, lsl #20
    smull r11, r12, r3, r4
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    smull r12, lr, r4, r6
    rsb r1, r10, #0
    smlal r12, lr, r1, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r4, r7
    smlal r12, lr, r10, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r2, r5
    mvn r12, r12, lsr #12
    sub r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r2, r7
    mvn r12, r12, lsr #12
    sub r1, r12, lr, lsl #20
    smull r12, lr, r2, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    mov r12, r3
    stmia r8!, {r1, r9, r12}
    smull r12, lr, r5, r6
    smlal r12, lr, r11, r7
    mov r12, r12, lsr #12
    orr r1, r12, lr, lsl #20
    smull r12, lr, r5, r7
    rsb r9, r11, #0
    smlal r12, lr, r9, r6
    mov r12, r12, lsr #12
    orr r9, r12, lr, lsl #20
    smull r12, lr, r2, r4
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    stmia r8!, {r1, r9, r12}
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
product:
    mov r9, r2
    mov r10, r3
    sub sp, sp, #144
    add r0, sp, #0
    mov r1, r5
    mov r2, r4
    bl MTX_RotY43_
    add r0, sp, #48
    mov r1, r10
    mov r2, r9
    bl MTX_RotX43_
    add r0, sp, #96
    mov r1, r7
    mov r2, r6
    bl MTX_RotZ43_
    add r0, sp, #96
    add r1, sp, #0
    add r2, sp, #0
    bl MTX_Concat43
    add r0, sp, #0
    add r1, sp, #48
    mov r2, r8
    bl MTX_Concat43
    add sp, sp, #144
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
}

#else

void mtx43FromAngles(Mtx43 *out, const Vec *angle, s32 order) {
    fx32 (*m)[3] = out->m;
    fx32 sx, sy, sz, cx, cy, cz, a, b;
    m[3][0] = 0;
    m[3][1] = 0;
    m[3][2] = 0;
    cz = fxSinCos(angle->z, &sz);
    cy = fxSinCos(angle->y, &sy);
    cx = fxSinCos(angle->x, &sx);
    switch (order) {
    default:
        a = MUL_DOWN(cx, sy);
        b = MUL_DOWN(sx, sy);
        m[0][0] = MUL_DOWN(cy, cz);
        m[0][1] = MUL_DOWN(cy, sz);
        m[0][2] = -sy;
        m[1][0] = SUM2(b, cz, -cx, sz);
        m[1][1] = SUM2(b, sz, cx, cz);
        m[1][2] = MUL_DOWN(sx, cy);
        m[2][0] = SUM2(a, cz, sx, sz);
        m[2][1] = SUM2(a, sz, -sx, cz);
        m[2][2] = MUL_DOWN(cx, cy);
        break;
    case 3:
        mtx33Rot3(m, angle);
        break;
    case 2:
        a = MUL_DOWN(sx, sy);
        b = MUL_DOWN(sx, cy);
        m[0][0] = SUM2(cy, cz, -a, sz);
        m[0][1] = SUM2(cy, sz, a, cz);
        m[0][2] = ~MUL_DOWN(cx, sy);
        m[1][0] = ~MUL_DOWN(cx, sz);
        m[1][1] = MUL_DOWN(cx, cz);
        m[1][2] = sx;
        m[2][0] = SUM2(sy, cz, b, sz);
        m[2][1] = SUM2(sy, sz, -b, cz);
        m[2][2] = MUL_DOWN(cx, cy);
        break;
    case 1: {
        Mtx43 x, y, z;
        MTX_RotY43_(&y, sy, cy);
        MTX_RotX43_(&x, sx, cx);
        MTX_RotZ43_(&z, sz, cz);
        MTX_Concat43(&z, &y, &y);
        MTX_Concat43(&y, &x, out);
        break;
    }
    }
}

#endif

/* @implements itcm:01FFB990 ds mtx43FromParts
   size, turn and place in one matrix; a size of one costs nothing */
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order) {
    fx32 s;
    mtx43FromAngles(m, angle, order);
    s = scale->x;
    if (s != FX_ONE) {
        m->m[0][0] = FX_MUL(m->m[0][0], s);
        m->m[0][1] = FX_MUL(m->m[0][1], s);
        m->m[0][2] = FX_MUL(m->m[0][2], s);
    }
    s = scale->y;
    if (s != FX_ONE) {
        m->m[1][0] = FX_MUL(m->m[1][0], s);
        m->m[1][1] = FX_MUL(m->m[1][1], s);
        m->m[1][2] = FX_MUL(m->m[1][2], s);
    }
    s = scale->z;
    if (s != FX_ONE) {
        m->m[2][0] = FX_MUL(m->m[2][0], s);
        m->m[2][1] = FX_MUL(m->m[2][1], s);
        m->m[2][2] = FX_MUL(m->m[2][2], s);
    }
    m->m[3][0] = pos->x;
    m->m[3][1] = pos->y;
    m->m[3][2] = pos->z;
}

/* @implements itcm:01FFBAE8 ds mtx43FromAnglesAt */
void mtx43FromAnglesAt(Mtx43 *m, const Vec *angle, Vec *pos, s32 order) {
    mtx43FromAngles(m, angle, order);
    mtx43MoveWithin(m, m, pos);
}

/* @implements itcm:01FFBB10 ds vecScale */
void vecScale(fx32 s, const Vec *v, Vec *out) {
    out->x = MUL_DOWN(s, v->x);
    out->y = MUL_DOWN(s, v->y);
    out->z = MUL_DOWN(s, v->z);
}

/* @implements itcm:01FFBB50 ds vecEqual */
BOOL vecEqual(const Vec *a, const Vec *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

/* @implements itcm:01FFBB80 ds vec2Equal */
BOOL vec2Equal(const Vec *a, const Vec *b) {
    return a->x == b->x && a->y == b->y;
}

/* @implements itcm:01FFBBA4 ds vecIsZero */
BOOL vecIsZero(const Vec *v) {
    return v->x == 0 && v->y == 0 && v->z == 0;
}

/* @implements itcm:01FFBBC8 ds vecMultAdd64
   s has 32 bits behind the point */
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out) {
    out->x = add->x + (fx32) ((s * v->x + 0x80000000LL) >> 32);
    out->y = add->y + (fx32) ((s * v->y + 0x80000000LL) >> 32);
    out->z = add->z + (fx32) ((s * v->z + 0x80000000LL) >> 32);
}

#pragma thumb on

}
