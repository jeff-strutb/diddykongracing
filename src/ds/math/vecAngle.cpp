/* vecAngle.cpp: vectors and angles, in fast memory: lengths, distances, boxes, turning about an axis, sine, cosine and
   the angle of a direction. An angle's full turn is 1 << 20. The functions that save registers without lr, or use flags as
   no compiler does, were written in assembly and are assembly here; the C of each stands beside it for machines without
   this one's instructions (DS_NO_ASM). */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define QUARTER_TURN 0x40000

void vecScale(fx32 s, const Vec *v, Vec *out);
fx32 fxAtan2(fx32 y, fx32 x);

static inline s32 absolute(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

#pragma thumb off

/* @implements itcm:01FFBC4C ds vecReflect
   v thrown back by a wall with this normal, and scaled */
void vecReflect(const Vec *normal, Vec *v, fx32 scale) {
    Vec into;

    vecScale(VEC_DotProduct(normal, v) * 2, normal, &into);
    VEC_Subtract(v, &into, v);
    vecScale(scale, v, v);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFBC9C ds vecDistanceSquared */
asm fx32 vecDistanceSquared(const Vec *a, const Vec *b) {
    stmdb sp!, {r4, r5}
    ldmia r0, {r2, r4}
    ldmia r1, {r3, r5}
    sub r2, r3, r2
    sub r4, r5, r4
    ldr r3, [r0, #8]
    ldr r5, [r1, #8]
    sub r3, r5, r3
    smull r0, r1, r2, r2
    smlal r0, r1, r3, r3
    smlal r0, r1, r4, r4
    mov r0, r0, lsr #12
    orr r0, r0, r1, lsl #20
    ldmia sp!, {r4, r5}
    bx lr
}

/* @implements itcm:01FFBCD8 ds vecIsBeyond
   is b as far from a as the distance, or farther? */
asm BOOL vecIsBeyond(const Vec *a, const Vec *b, fx32 distance) {
    stmdb sp!, {r4, r5, r6}
    ldmia r0, {r4, r6}
    ldmia r1, {r3, r5}
    sub r4, r3, r4
    sub r6, r5, r6
    ldr r3, [r0, #8]
    ldr r5, [r1, #8]
    sub r3, r5, r3
    smull r0, r1, r4, r4
    smlal r0, r1, r6, r6
    smlal r0, r1, r3, r3
    smull r2, r3, r2, r2
    cmp r1, r3
    cmpeq r0, r2
    movhs r0, #1
    movlo r0, #0
    ldmia sp!, {r4, r5, r6}
    bx lr
}

#else

fx32 vecDistanceSquared(const Vec *a, const Vec *b) {
    fx32 x = b->x - a->x, y = b->y - a->y, z = b->z - a->z;
    return (fx32) (((s64) x * x + (s64) y * y + (s64) z * z) >> 12);
}

BOOL vecIsBeyond(const Vec *a, const Vec *b, fx32 distance) {
    fx32 x = b->x - a->x, y = b->y - a->y, z = b->z - a->z;
    return (u64) ((s64) x * x + (s64) y * y + (s64) z * z) >= (u64) ((s64) distance * distance);
}

#endif

/* @implements itcm:01FFBD20 ds vecDistanceSquaredFlat
   seen from above */
fx32 vecDistanceSquaredFlat(const Vec *a, const Vec *b) {
    Vec way;

    VEC_Subtract(b, a, &way);
    return FX_MUL(way.x, way.x) + FX_MUL(way.z, way.z);
}

/* @implements itcm:01FFBD78 ds vecLengthSquared */
fx32 vecLengthSquared(const Vec *v) {
    fx32 x = v->x, y = v->y, z = v->z;
    return FX_MUL(x, x) + FX_MUL(y, y) + FX_MUL(z, z);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFBDC8 ds vecMinMax
   the box round two places */
asm void vecMinMax(const Vec *a, const Vec *b, Vec *min, Vec *max) {
    stmdb sp!, {r4, r5}
    ldr r4, [r0]
    ldr r5, [r1]
    cmp r4, r5
    strlt r4, [r2]
    strlt r5, [r3]
    strge r4, [r3]
    strge r5, [r2]
    ldr r4, [r0, #4]
    ldr r5, [r1, #4]
    cmp r4, r5
    strlt r4, [r2, #4]
    strlt r5, [r3, #4]
    strge r4, [r3, #4]
    strge r5, [r2, #4]
    ldr r4, [r0, #8]
    ldr r5, [r1, #8]
    cmp r4, r5
    strlt r4, [r2, #8]
    strlt r5, [r3, #8]
    strge r4, [r3, #8]
    strge r5, [r2, #8]
    ldmia sp!, {r4, r5}
    bx lr
}

#else

void vecMinMax(const Vec *a, const Vec *b, Vec *min, Vec *max) {
    s32 i;
    for (i = 0; i < 3; i++) {
        fx32 p = (&a->x)[i], q = (&b->x)[i];
        (&min->x)[i] = p < q ? p : q;
        (&max->x)[i] = p < q ? q : p;
    }
}

#endif

/* @implements itcm:01FFBE28 ds vecGetAngles
   how a direction is turned, and how something that stands along it leans; each may be NULL, and is 0 where v is too short
   to tell */
void vecGetAngles(const Vec *v, fx32 *heading, fx32 *pitch, fx32 *roll) {
    fx32 x = v->x, y = v->y, z = v->z;

    if (pitch) {
        *pitch = 0;
        if (absolute(z) > 4)
            *pitch = QUARTER_TURN - fxAtan2(y, z);
    }
    if (roll) {
        *roll = 0;
        if (absolute(x) > 4)
            *roll = -(QUARTER_TURN - fxAtan2(y, x));
    }
    if (heading) {
        *heading = 0;
        if (absolute(x) > 4)
            *heading = QUARTER_TURN - fxAtan2(z, x);
    }
}

/* @implements itcm:01FFBEDC ds vecFill */
void vecFill(Vec *v, fx32 x) {
    v->x = x;
    v->y = x;
    v->z = x;
}

/* @implements itcm:01FFBEEC ds vecZero */
void vecZero(Vec *v) {
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* @implements itcm:01FFBF00 ds vecShiftLeft */
void vecShiftLeft(const Vec *v, Vec *out, s32 shift) {
    out->x = v->x << shift;
    out->y = v->y << shift;
    out->z = v->z << shift;
}

/* @implements itcm:01FFBF28 ds vecShiftRight */
void vecShiftRight(const Vec *v, Vec *out, s32 shift) {
    out->x = v->x >> shift;
    out->y = v->y >> shift;
    out->z = v->z >> shift;
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFBF50 ds vecTurnX
   turned about x; out may be v */
asm void vecTurnX(const Vec *v, Vec *out, fx32 sin, fx32 cos) {
    stmdb sp!, {r4, r5, r6}
    ldr r4, [r0], #4
    str r4, [r1]
    ldmia r0, {r4, r5}
    smull r0, r6, r4, r2
    smlal r0, r6, r5, r3
    mov r0, r0, lsr #12
    orr r0, r0, r6, lsl #20
    str r0, [r1, #8]
    rsb r2, r2, #0
    smull r0, r6, r4, r3
    smlal r0, r6, r5, r2
    mov r0, r0, lsr #12
    orr r0, r0, r6, lsl #20
    str r0, [r1, #4]
    ldmia sp!, {r4, r5, r6}
    bx lr
}

/* @implements itcm:01FFBF94 ds vecTurnY
   turned about y; out may be v */
asm void vecTurnY(const Vec *v, Vec *out, fx32 sin, fx32 cos) {
    stmdb sp!, {r4, r5, r6}
    ldr r4, [r0, #4]
    str r4, [r1, #4]
    ldr r4, [r0]
    ldr r5, [r0, #8]
    smull r0, r6, r4, r3
    smlal r0, r6, r5, r2
    mov r0, r0, lsr #12
    orr r0, r0, r6, lsl #20
    str r0, [r1]
    rsb r2, r2, #0
    smull r0, r6, r4, r2
    smlal r0, r6, r5, r3
    mov r0, r0, lsr #12
    orr r0, r0, r6, lsl #20
    str r0, [r1, #8]
    ldmia sp!, {r4, r5, r6}
    bx lr
}

#else

void vecTurnX(const Vec *v, Vec *out, fx32 sin, fx32 cos) {
    fx32 y = v->y, z = v->z;
    out->x = v->x;
    out->z = (fx32) (((s64) y * sin + (s64) z * cos) >> 12);
    out->y = (fx32) (((s64) y * cos + (s64) z * -sin) >> 12);
}

void vecTurnY(const Vec *v, Vec *out, fx32 sin, fx32 cos) {
    fx32 x = v->x, z = v->z;
    out->y = v->y;
    out->x = (fx32) (((s64) x * cos + (s64) z * sin) >> 12);
    out->z = (fx32) (((s64) x * -sin + (s64) z * cos) >> 12);
}

#endif

static inline s64 squared(fx32 x) {
    return (s64) x * x;
}

/* @implements itcm:01FFBFDC ds vecToUnit
   brings v to the length of one with the divider and the root unit, both at work at once; returns the length it had */
fx32 vecToUnit(const Vec *v, Vec *out) {
    s64 square = squared(v->x);
    s32 root;

    square += squared(v->y);
    square += squared(v->z);
    if (square != 0) {
        reg_CP_DIVCNT = 2;
        reg_CP_DIV_NUMER = 0x0100000000000000LL;
        reg_CP_DIV_DENOM = square;
    }
    reg_CP_SQRTCNT = 1;
    reg_CP_SQRT_PARAM = square << 2;
    while (reg_CP_SQRTCNT & 0x8000)
        ;
    root = reg_CP_SQRT_RESULT;
    if (square != 0) {
        while (reg_CP_DIVCNT & 0x8000)
            ;
        square = reg_CP_DIV_RESULT;
    }
    square *= root;
    out->x = (fx32) ((square * v->x + (1LL << 44)) >> 45);
    out->y = (fx32) ((square * v->y + (1LL << 44)) >> 45);
    out->z = (fx32) ((square * v->z + (1LL << 44)) >> 45);
    return root >> 1;
}

/* @implements itcm:01FFC118 ds vecToFx16 */
void vecToFx16(const Vec *v, Vec16 *out) {
    out->x = v->x;
    out->y = v->y;
    out->z = v->z;
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFC134 ds vecLongestAxis
   0, 1 or 2: along which axis v is longest */
asm s32 vecLongestAxis(const Vec *v) {
    ldmia r0, {r1, r2, r3}
    teq r1, r2, lsr #32
    rsbmi r1, r1, #0
    rsbhs r2, r2, #0
    cmp r3, #0
    rsbmi r3, r3, #0
    subs r0, r1, r2
    mov r0, r0, lsr #31
    movpl r2, r1
    cmp r2, r3
    movlt r0, #2
    bx lr
}

#else

s32 vecLongestAxis(const Vec *v) {
    s32 x = absolute(v->x), y = absolute(v->y), z = absolute(v->z);
    s32 axis = (u32) (x - y) >> 31;
    return (axis ? y : x) < z ? 2 : axis;
}

#endif

/* @implements itcm:01FFC164 ds vec2Cross
   on which side of a does b lie, seen flat in x and y? */
fx32 vec2Cross(const Vec *a, const Vec *b) {
    return FX_MUL(a->x, b->y) - FX_MUL(a->y, b->x);
}

/* @implements itcm:01FFC1A4 ds vecFlattenDepth
   z is taken out, and x and y grow by as much of themselves: what points into the picture keeps some of its height */
void vecFlattenDepth(const Vec *v, Vec *out) {
    fx32 depth = v->z < 0 ? -v->z : v->z;

    out->x = v->x;
    out->y = v->y;
    out->z = v->z;
    out->x += FX_MUL(out->x, depth);
    out->y += FX_MUL(out->y, depth);
    out->z = 0;
}

/* @implements itcm:01FFC214 ds vecDotFx16 */
fx32 vecDotFx16(const Vec *a, const Vec16 *b) {
    return (fx32) (((s64) a->x * b->x + (s64) a->y * b->y + (s64) a->z * b->z + 0x800) >> 12);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFC288 ds fxSin
   between two entries of the table. Bits 6 and 7 of the angle go into the way between them, but not into the choice */
asm fx32 fxSin(fx32 angle) {
    bic r1, r0, #192
    mov r1, r1, lsl #12
    ldr r3, =FX_SinCosTable_
    add r2, r3, r1, lsr #18
    ldrsh r2, [r2]
    add r1, r1, #1048576
    add r1, r3, r1, lsr #18
    ldrsh r3, [r1]
    and r0, r0, #255
    sub r3, r3, r2
    mul r3, r3, r0
    add r0, r2, r3, asr #8
    bx lr
}

/* @implements itcm:01FFC2C0 ds fxCos */
asm fx32 fxCos(fx32 angle) {
    bic r1, r0, #192
    mov r1, r1, lsl #12
    ldr r3, =FX_SinCosTable_
    add r2, r3, r1, lsr #18
    ldrsh r2, [r2, #2]
    add r1, r1, #1048576
    add r1, r3, r1, lsr #18
    ldrsh r3, [r1, #2]
    and r0, r0, #255
    sub r3, r3, r2
    mul r3, r3, r0
    add r0, r2, r3, asr #8
    bx lr
}

/* @implements itcm:01FFC2F8 ds fxSinCos
   returns the cosine, the sine goes to sin */
asm fx32 fxSinCos(fx32 angle, fx32 *sin) {
    stmdb sp!, {r4, r5}
    bic r3, r0, #192
    mov r3, r3, lsl #12
    ldr r2, =FX_SinCosTable_
    add r4, r2, r3, lsr #18
    add r3, r3, #1048576
    add r3, r2, r3, lsr #18
    ldrsh r2, [r4]
    ldrsh r5, [r3]
    and r0, r0, #255
    sub r5, r5, r2
    mul r5, r5, r0
    add r5, r2, r5, asr #8
    ldrsh r2, [r4, #2]
    ldrsh r4, [r3, #2]
    str r5, [r1]
    sub r4, r4, r2
    mul r4, r4, r0
    add r0, r2, r4, asr #8
    ldmia sp!, {r4, r5}
    bx lr
}

#else

static inline fx32 tableBetween(fx32 angle, s32 which) {
    s32 n = angle >> 8 & 0xFFF;
    fx32 a = FX_SinCosTable_[n * 2 + which];
    fx32 b = FX_SinCosTable_[(n + 1 & 0xFFF) * 2 + which];
    return a + ((b - a) * (angle & 0xFF) >> 8);
}

fx32 fxSin(fx32 angle) {
    return tableBetween(angle, 0);
}

fx32 fxCos(fx32 angle) {
    return tableBetween(angle, 1);
}

fx32 fxSinCos(fx32 angle, fx32 *sin) {
    *sin = tableBetween(angle, 0);
    return tableBetween(angle, 1);
}

#endif

/* @implements itcm:01FFC350 ds fxAtan2
   the angle of a direction: the library's radians times 1 << 20 over a turn */
fx32 fxAtan2(fx32 y, fx32 x) {
    return (fx32) ((FX_Atan2(y, x) * 0x28BE60C000LL + 0x80000000LL) >> 32);
}

#pragma thumb on

}
