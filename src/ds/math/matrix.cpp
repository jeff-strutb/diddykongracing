/* matrix.cpp: matrices and planes. A matrix has the axes in its first three rows and the place in the fourth.
   The products were written in assembly; the C of each stands beside it (DS_NO_ASM). */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define ABS(x) ((x) < 0 ? -(x) : (x))
#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 192

typedef struct { Vec normal; fx32 distance; } Plane;

extern void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);

void mtx44TransformParts(const Vec *v, const Mtx44 *m, Vec *out, fx32 *depth);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:02010818 ds mtx33Mul
   out may be neither of the two; reads one row past a */
asm void mtx33Mul(const Mtx33 *a, const Mtx33 *b, Mtx33 *out) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    ldmia r1, {r3, r4, r5, r6, r7, r8, r9, r10, r11}
    stmdb sp!, {r9, r10, r11}
    ldmia r0!, {r9, r10, r11}
    ldr lr, [sp]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r3
    smlal r12, lr, r10, r6
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #4]
    str r12, [r2]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r4
    smlal r12, lr, r10, r7
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #8]
    str r12, [r2, #4]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r5
    smlal r12, lr, r10, r8
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldmia r0!, {r9, r10, r11}
    ldr lr, [sp]
    str r12, [r2, #8]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r3
    smlal r12, lr, r10, r6
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #4]
    str r12, [r2, 0xc]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r4
    smlal r12, lr, r10, r7
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #8]
    str r12, [r2, #16]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r5
    smlal r12, lr, r10, r8
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldmia r0!, {r9, r10, r11}
    ldr lr, [sp]
    str r12, [r2, #20]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r3
    smlal r12, lr, r10, r6
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #4]
    str r12, [r2, #24]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r4
    smlal r12, lr, r10, r7
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldr lr, [sp, #8]
    str r12, [r2, 0x1c]
    smull r12, lr, r11, lr
    smlal r12, lr, r9, r5
    smlal r12, lr, r10, r8
    mov r12, r12, lsr #12
    orr r12, r12, lr, lsl #20
    ldmia r0!, {r9, r10, r11}
    ldr lr, [sp]
    str r12, [r2, #32]
    add sp, sp, #12
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    bx lr
}

#else

void mtx33Mul(const Mtx33 *a, const Mtx33 *b, Mtx33 *out) {
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++)
            out->m[i][j] = (fx32) (((s64) a->m[i][0] * b->m[0][j] + (s64) a->m[i][1] * b->m[1][j]
                                    + (s64) a->m[i][2] * b->m[2][j]) >> 12);
    }
}

#endif

#pragma thumb on

/* @implements main:02010940 ds mtx44MoveMiddle
   a projection whose middle is at x, y of the screen */
void mtx44MoveMiddle(const Mtx44 *m, Mtx44 *out, s32 x, s32 y) {
    fx32 right = FX_MulFunc((SCREEN_WIDTH / 2 - x) << 12, FX32_CONST(2.0 / SCREEN_WIDTH));
    fx32 up = FX_MulFunc((y - SCREEN_HEIGHT / 2) << 12, FX32_CONST(2.0 / SCREEN_HEIGHT));
    if (out != m)
        *out = *m;
    out->m[2][0] += FX_MulFunc(right, -m->m[2][3]);
    out->m[2][1] += FX_MulFunc(up, -m->m[2][3]);
}

/* @implements main:02010998 ds projectToScreen
   out: x and y in dots, and the depth; how many dots a length has there. FALSE: it lies behind the view */
BOOL projectToScreen(const Mtx43 *view, const Mtx44 *projection, const Vec *at, Vec *out, fx32 length, s32 *outLength) {
    Vec seen;
    Vec place;
    fx32 depth;
    MTX_MultVec43(at, view, &seen);
    mtx44TransformParts(&seen, projection, NULL, &depth);
    if (depth < 0)
        return FALSE;
    FX_DivAsync(FX_ONE, depth);
    mtx44TransformParts(&seen, projection, &place, NULL);
    fx64c inverse = FX_GetDivResultFx64c();
    fx64c half = inverse >> 1;
    place.x = FX_Mul32x64c(place.x + depth, half);
    place.y = FX_Mul32x64c(place.y + depth, half);
    out->x = FX_MulFunc(place.x, SCREEN_WIDTH - 1);
    out->y = SCREEN_HEIGHT - 1 - FX_MulFunc(place.y, SCREEN_HEIGHT - 1);
    out->z = -seen.z;
    if (outLength) {
        length = FX_MulFunc(length, projection->m[0][0]);
        *outLength = FX_MulFunc(FX_Mul32x64c(length, inverse), SCREEN_WIDTH - 1);
    }
    return TRUE;
}

/* @implements main:02010A50 ds mtx43MakeAt */
void mtx43MakeAt(Mtx43 *m, fx32 x, fx32 y, fx32 z) {
    MTX_Identity43_(m);
    m->m[3][0] = x;
    m->m[3][1] = y;
    m->m[3][2] = z;
}

/* @implements main:02010A68 ds mtx43Move */
void mtx43Move(const Mtx43 *m, Mtx43 *out, fx32 x, fx32 y, fx32 z) {
    if (out != m)
        *out = *m;
    out->m[3][0] = m->m[3][0] + x;
    out->m[3][1] = m->m[3][1] + y;
    out->m[3][2] = m->m[3][2] + z;
}

static inline s32 absolute(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

/* @implements main:02010AA0 ds mtx43LookAlong
   turned to look along a way, upright; the place is left as it is */
void mtx43LookAlong(Mtx43 *out, const Vec *way) {
    Vec up, side, front;
    VEC_Normalize(way, &front);
    if (absolute(front.y) < 0xFD7) {
        vecSet(&up, 0, FX_ONE, 0);
        VEC_CrossProduct(&up, &front, &side);
        VEC_Normalize(&side, &side);
        VEC_CrossProduct(&side, &front, &up);
    } else {
        vecSet(&up, 0, 0, FX_ONE);
        VEC_CrossProduct(&up, &front, &side);
        VEC_Normalize(&side, &side);
        VEC_CrossProduct(&side, &front, &up);
    }
    out->m[0][0] = side.x;
    out->m[0][1] = side.y;
    out->m[0][2] = side.z;
    out->m[1][0] = up.x;
    out->m[1][1] = up.y;
    out->m[1][2] = up.z;
    out->m[2][0] = front.x;
    out->m[2][1] = front.y;
    out->m[2][2] = front.z;
}

/* @implements main:02010B34 ds mtx43Lerp */
void mtx43Lerp(const Mtx43 *a, const Mtx43 *b, Mtx43 *out, fx32 t) {
    vecLerp((const Vec *) a->m[0], (const Vec *) b->m[0], (Vec *) out->m[0], t);
    vecLerp((const Vec *) a->m[1], (const Vec *) b->m[1], (Vec *) out->m[1], t);
    vecLerp((const Vec *) a->m[2], (const Vec *) b->m[2], (Vec *) out->m[2], t);
    vecLerp((const Vec *) a->m[3], (const Vec *) b->m[3], (Vec *) out->m[3], t);
}

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:02010B7C ds mtx43SetRow */
asm void mtx43SetRow(Mtx43 *m, const Vec *v, s32 row) {
    add r0, r0, r2, lsl #3
    add r0, r0, r2, lsl #2
    ldmia r1, {r1, r2, r3}
    stmia r0, {r1, r2, r3}
    bx lr
}

/* @implements main:02010B90 ds mtx43GetRow */
asm void mtx43GetRow(const Mtx43 *m, Vec *v, s32 row) {
    add r0, r0, r2, lsl #3
    add r0, r0, r2, lsl #2
    ldmia r0, {r0, r2, r3}
    stmia r1, {r0, r2, r3}
    bx lr
}

/* @implements main:02010BA4 ds mtx43MoveWithin
   moved by a way counted along its own axes */
asm void mtx43MoveWithin(const Mtx43 *m, Mtx43 *out, const Vec *way) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10}
    ldmia r2, {r2, r3, r4}
    cmp r0, r1
    ldr r5, [r0]
    ldr r6, [r0, 0xc]
    ldr r7, [r0, #24]
    ldr r8, [r0, #36]
    strne r5, [r1]
    strne r6, [r1, 0xc]
    strne r7, [r1, #24]
    smull r9, r10, r2, r5
    smlal r9, r10, r3, r6
    smlal r9, r10, r4, r7
    add r8, r8, r9, lsr #12
    add r8, r8, r10, lsl #20
    str r8, [r1, #36]
    ldr r5, [r0, #4]
    ldr r6, [r0, #16]
    ldr r7, [r0, 0x1c]
    ldr r8, [r0, #40]
    strne r5, [r1, #4]
    strne r6, [r1, #16]
    strne r7, [r1, 0x1c]
    smull r9, r10, r2, r5
    smlal r9, r10, r3, r6
    smlal r9, r10, r4, r7
    add r8, r8, r9, lsr #12
    add r8, r8, r10, lsl #20
    str r8, [r1, #40]
    ldr r5, [r0, #8]
    ldr r6, [r0, #20]
    ldr r7, [r0, #32]
    ldr r8, [r0, 0x2c]
    strne r5, [r1, #8]
    strne r6, [r1, #20]
    strne r7, [r1, #32]
    smull r9, r10, r2, r5
    smlal r9, r10, r3, r6
    smlal r9, r10, r4, r7
    add r8, r8, r9, lsr #12
    add r8, r8, r10, lsl #20
    str r8, [r1, 0x2c]
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10}
    bx lr
}

#else

void mtx43SetRow(Mtx43 *m, const Vec *v, s32 row) {
    vecSet((Vec *) m->m[row], v->x, v->y, v->z);
}

void mtx43GetRow(const Mtx43 *m, Vec *v, s32 row) {
    vecSet(v, m->m[row][0], m->m[row][1], m->m[row][2]);
}

void mtx43MoveWithin(const Mtx43 *m, Mtx43 *out, const Vec *way) {
    Vec by = *way;
    for (s32 i = 0; i < 3; i++) {
        fx32 x = m->m[0][i], y = m->m[1][i], z = m->m[2][i], at = m->m[3][i];
        out->m[0][i] = x;
        out->m[1][i] = y;
        out->m[2][i] = z;
        out->m[3][i] = at + (fx32) (((s64) by.x * x + (s64) by.y * y + (s64) by.z * z) >> 12);
    }
}

#endif

/* @implements main:02010C54 ds mtx44TransformParts
   a point through a projection; the first three numbers and the fourth, each only if asked for */
void mtx44TransformParts(const Vec *v, const Mtx44 *m, Vec *out, fx32 *depth) {
    fx32 x = v->x;
    fx32 y = v->y;
    fx32 z = v->z;
    if (out) {
        out->x = FX_MUL(x, m->m[0][0]) + FX_MUL(y, m->m[1][0]) + FX_MUL(z, m->m[2][0]) + m->m[3][0];
        out->y = FX_MUL(x, m->m[0][1]) + FX_MUL(y, m->m[1][1]) + FX_MUL(z, m->m[2][1]) + m->m[3][1];
        out->z = FX_MUL(x, m->m[0][2]) + FX_MUL(y, m->m[1][2]) + FX_MUL(z, m->m[2][2]) + m->m[3][2];
    }
    if (depth)
        *depth = FX_MUL(x, m->m[0][3]) + FX_MUL(y, m->m[1][3]) + FX_MUL(z, m->m[2][3]) + m->m[3][3];
}

#ifndef DS_NO_ASM

/* @implements main:02010DE4 ds mtx44Mul
   out may be b, not a */
asm void mtx44Mul(const Mtx44 *a, const Mtx44 *b, Mtx44 *out) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    sub sp, sp, #64
    ldmia r0!, {r3, r4, r5, r6}
    ldr r7, [r1]
    ldr r8, [r1, #16]
    ldr r9, [r1, #32]
    ldr r10, [r1, #48]
    str r7, [sp]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2]
    ldr r7, [r1, #4]
    ldr r8, [r1, #20]
    ldr r9, [r1, #36]
    ldr r10, [r1, #52]
    str r7, [sp, #4]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #4]
    ldr r7, [r1, #8]
    ldr r8, [r1, #24]
    ldr r9, [r1, #40]
    ldr r10, [r1, #56]
    str r7, [sp, #8]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #8]
    ldr r7, [r1, 0xc]
    ldr r8, [r1, 0x1c]
    ldr r9, [r1, 0x2c]
    ldr r10, [r1, 0x3c]
    str r7, [sp, 0xc]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, 0xc]
    ldmia r0!, {r3, r4, r5, r6}
    str r8, [sp, 0x1c]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, 0x1c]
    ldr r7, [sp, #8]
    ldr r8, [r1, #24]
    ldr r9, [r1, #40]
    ldr r10, [r1, #56]
    str r8, [sp, #24]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #24]
    ldr r7, [sp, #4]
    ldr r8, [r1, #20]
    ldr r9, [r1, #36]
    ldr r10, [r1, #52]
    str r8, [sp, #20]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #20]
    ldr r7, [sp]
    ldr r8, [r1, #16]
    ldr r9, [r1, #32]
    ldr r10, [r1, #48]
    str r8, [sp, #16]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #16]
    ldmia r0!, {r3, r4, r5, r6}
    str r9, [sp, #32]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #32]
    ldr r7, [sp, #4]
    ldr r8, [sp, #20]
    ldr r9, [r1, #36]
    ldr r10, [r1, #52]
    str r9, [sp, #36]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #36]
    ldr r7, [sp, #8]
    ldr r8, [sp, #24]
    ldr r9, [r1, #40]
    ldr r10, [r1, #56]
    str r9, [sp, #40]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #40]
    ldr r7, [sp, 0xc]
    ldr r8, [sp, 0x1c]
    ldr r9, [r1, 0x2c]
    ldr r10, [r1, 0x3c]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, 0x2c]
    ldmia r0!, {r3, r4, r5, r6}
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, 0x3c]
    ldr r7, [sp, #8]
    ldr r8, [sp, #24]
    ldr r9, [sp, #40]
    ldr r10, [r1, #56]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #56]
    ldr r7, [sp, #4]
    ldr r8, [sp, #20]
    ldr r9, [sp, #36]
    ldr r10, [r1, #52]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #52]
    ldr r7, [sp]
    ldr r8, [sp, #16]
    ldr r9, [sp, #32]
    ldr r10, [r1, #48]
    smull r11, r12, r3, r7
    smlal r11, r12, r4, r8
    smlal r11, r12, r5, r9
    smlal r11, r12, r6, r10
    mov r11, r11, lsr #12
    orr r11, r11, r12, lsl #20
    str r11, [r2, #48]
    add sp, sp, #64
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    bx lr
}

/* @implements main:020110C4 ds mtx44AddToColumns
   the same to each row */
asm void mtx44AddToColumns(Mtx44 *m, const Vec *v, fx32 w) {
    stmdb sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    ldr r3, [r1]
    ldr r4, [r1, #4]
    ldr r1, [r1, #8]
    ldmia r0, {r5, r6, r7, r8, r9, r10, r11, r12}
    add r5, r5, r3
    add r6, r6, r4
    add r7, r7, r1
    add r8, r8, r2
    add r9, r9, r3
    add r10, r10, r4
    add r11, r11, r1
    add r12, r12, r2
    stmia r0!, {r5, r6, r7, r8, r9, r10, r11, r12}
    ldmia r0, {r5, r6, r7, r8, r9, r10, r11, r12}
    add r5, r5, r3
    add r6, r6, r4
    add r7, r7, r1
    add r8, r8, r2
    add r9, r9, r3
    add r10, r10, r4
    add r11, r11, r1
    add r12, r12, r2
    stmia r0, {r5, r6, r7, r8, r9, r10, r11, r12}
    ldmia sp!, {r4, r5, r6, r7, r8, r9, r10, r11, r12}
    bx lr
}

#else

void mtx44Mul(const Mtx44 *a, const Mtx44 *b, Mtx44 *out) {
    Mtx44 right = *b;
    for (s32 i = 0; i < 4; i++) {
        for (s32 j = 0; j < 4; j++)
            out->m[i][j] = (fx32) (((s64) a->m[i][0] * right.m[0][j] + (s64) a->m[i][1] * right.m[1][j]
                                    + (s64) a->m[i][2] * right.m[2][j] + (s64) a->m[i][3] * right.m[3][j]) >> 12);
    }
}

void mtx44AddToColumns(Mtx44 *m, const Vec *v, fx32 w) {
    Vec by = *v;
    for (s32 i = 0; i < 4; i++) {
        m->m[i][0] += by.x;
        m->m[i][1] += by.y;
        m->m[i][2] += by.z;
        m->m[i][3] += w;
    }
}

#endif

#pragma thumb on

/* @implements main:0201112C ds planeSet
   through a point */
void planeSet(Plane *self, const Vec *point, const Vec *normal) {
    vecSet(&self->normal, normal->x, normal->y, normal->z);
    self->distance = VEC_DotProduct(&self->normal, point);
}

/* @implements main:02011144 ds planeGetSide
   2 before it, where the normal points; 1 behind; 0 on it */
s32 planeGetSide(const Plane *self, const Vec *point) {
    fx32 distance = VEC_DotProduct(&self->normal, point);
    if (distance > self->distance)
        return 2;
    if (distance < self->distance)
        return 1;
    return 0;
}

}
