/* numbers.cpp: whole numbers: quick divisions, sorted lists, chance, numbers in files and messages.
   The small divisions and the search were written in assembly; the C of each stands beside it (DS_NO_ASM). */
#include "ds.h"
#include "nitro.h"
#include "random.h"

extern "C" {

#define ANGLE_FULL 0x100000
#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct BitStream BitStream;
extern s32 bitStreamRead(BitStream *stream, s32 count, BOOL isSigned);
extern void bitStreamWrite(BitStream *stream, s32 value, s32 count);
extern u32 remainderFast(u32 a, u32 b);
extern s32 divideS32(s32 a, s32 b);

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:020103E8 ds divideSmall
   quick for 1 and 2 */
asm s32 divideSmall(s32 a, s32 b) {
    cmp r1, #2
    bgt divideS32
    bxlt lr
    ands r0, r0, r0
    addmi r0, r0, #1
    mov r0, r0, asr #1
    bx lr
}

#else

s32 divideSmall(s32 a, s32 b) {
    if (b > 2)
        return divideS32(a, b);
    if (b < 2)
        return a;
    return a / 2;
}

#endif

/* @implements main:02010404 ds roundUpTo */
u32 roundUpTo(u32 x, u32 step) {
    x += step - 1;
    return x - remainderFast(x, step);
}

#ifndef DS_NO_ASM

/* @implements main:02010424 ds sortedFind
   where a number stands in a sorted list; -2 when it is not there */
asm s32 sortedFind(const s32 *list, s32 count, s32 value) {
    stmdb sp!, {r4, r5}
    mov r4, r0
    mov r3, #0
LC:
    add r0, r1, r3
    mov r0, r0, lsr #1
    ldr r5, [r4, r0, lsl #2]
    cmp r5, r2
    beq L3C
    cmp r0, r3
    beq L38
    cmp r5, r2
    movgt r1, r0
    movle r3, r0
    b LC
L38:
    mvn r0, #1
L3C:
    ldmia sp!, {r4, r5}
    bx lr
}

#else

s32 sortedFind(const s32 *list, s32 count, s32 value) {
    u32 low = 0;
    u32 high = count;
    for (;;) {
        u32 middle = (low + high) >> 1;
        if (list[middle] == value)
            return middle;
        if (middle == low)
            return -2;
        if (list[middle] > value)
            high = middle;
        else
            low = middle;
    }
}

#endif

/* @implements main:02010468 ds sortList
   the lowest first. Behind the list may lie more of the same length, whose numbers go along */
void sortList(u32 *list, s32 count, s32 more) {
    BOOL sorted;
    s32 last = count - 1;
    do {
        sorted = TRUE;
        for (s32 i = 0; i < last; i++) {
            u32 b = list[i + 1];
            u32 a = list[i];
            if (a > b) {
                list[i] = b;
                list[i + 1] = a;
                s32 at = i + count;
                for (s32 j = 0; j < more; j++) {
                    u32 x = list[at];
                    list[at] = list[at + 1];
                    list[at + 1] = x;
                    at += count;
                }
                sorted = FALSE;
            }
        }
        last--;
    } while (!sorted);
}

/* @implements main:020104FC ds lowestFree
   the lowest number from 0 on that is not in the list, more or less: the one before the first gap's end */
s32 lowestFree(s32 *list, s32 count) {
    sortList((u32 *) list, count, 0);
    s32 before = -1;
    for (s32 i = 0; i < count; i++) {
        if (list[i] - 1 > before)
            return list[i] - 1;
        before = list[i];
    }
    return list[count - 1] + 1;
}

#ifndef DS_NO_ASM

/* @implements main:02010550 ds divideTo11
   for results up to 11 */
asm s32 divideTo11(s32 a, s32 b) {
    mov r2, r0
    mov r0, #0
    subs r2, r2, r1, lsl #2
    addge r0, r0, #4
    subges r2, r2, r1, lsl #2
    addge r0, r0, #4
    addmi r2, r2, r1, lsl #2
    subs r2, r2, r1, lsl #1
    addge r0, r0, #2
    addmi r2, r2, r1, lsl #1
    subs r2, r2, r1
    addge r0, r0, #1
    subges r2, r2, r1
    addge r0, r0, #1
    bx lr
}

/* @implements main:0201058C ds divideTo59
   for results up to 59 */
asm s32 divideTo59(s32 a, s32 b) {
    mov r2, r0
    mov r0, #0
    subs r2, r2, r1, lsl #4
    addge r0, r0, #16
    subges r2, r2, r1, lsl #4
    addge r0, r0, #16
    addmi r2, r2, r1, lsl #4
    subs r2, r2, r1, lsl #3
    addge r0, r0, #8
    subges r2, r2, r1, lsl #3
    addge r0, r0, #8
    addmi r2, r2, r1, lsl #3
    subs r2, r2, r1, lsl #2
    addge r0, r0, #4
    subges r2, r2, r1, lsl #2
    addge r0, r0, #4
    addmi r2, r2, r1, lsl #2
    subs r2, r2, r1
    addge r0, r0, #1
    subges r2, r2, r1
    addge r0, r0, #1
    subges r2, r2, r1
    addge r0, r0, #1
    bx lr
}

#else

/* takes b << shift away until it is more than what is left, so many times at most; gives the last one back when it
   was too much, as the sign tells it */
static s32 divideStep(s32 *a, s32 b, s32 shift, s32 times) {
    s32 result = 0;
    s32 part = b << shift;
    BOOL fits;

    do {
        fits = *a >= part;
        *a -= part;
        if (fits)
            result += 1 << shift;
    } while (fits && --times > 0);
    if (*a < 0)
        *a += part;
    return result;
}

s32 divideTo11(s32 a, s32 b) {
    s32 result = divideStep(&a, b, 2, 2);
    result += divideStep(&a, b, 1, 1);
    return result + divideStep(&a, b, 0, 2);
}

s32 divideTo59(s32 a, s32 b) {
    s32 result = divideStep(&a, b, 4, 2);
    result += divideStep(&a, b, 3, 2);
    result += divideStep(&a, b, 2, 2);
    return result + divideStep(&a, b, 0, 3);
}

#endif

#pragma thumb on

/* @implements main:02010658 ds readVarNumber
   seven bits in a byte, the highest bit set in all but the last; how many bytes it took */
s32 readVarNumber(const u8 *data, s32 *out) {
    s32 value = 0;
    s32 more = 0;
    for (;;) {
        u8 x = *data++;
        if (!(x & 0x80)) {
            value += x;
            break;
        }
        value <<= 7;
        value += (x & 0x7F) << 7;
        more++;
    }
    if (out)
        *out = value;
    return more + 1;
}

/* @implements main:02010688 ds randomBetween
   both of them can come */
s32 randomBetween(Random *random, s32 low, s32 high) {
    return low + randomBelow(random, high - low + 1);
}

static inline s32 absolute(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

/* @implements main:020106C0 ds angleWay
   from one angle to another the short way */
s32 angleWay(s32 from, s32 to) {
    s32 up, down;
    if (to >= from) {
        up = to - from;
        down = -(from + (ANGLE_FULL - to));
    } else {
        up = to + (ANGLE_FULL - from);
        down = to - from;
    }
    if (absolute(up) < absolute(down))
        down = up;
    return down;
}

/* @implements main:020106F8 ds bytesAreSame */
BOOL bytesAreSame(const u8 *a, u32 aSize, const u8 *b, u32 bSize) {
    if (aSize != bSize)
        return FALSE;
    while (aSize != 0) {
        if (*a++ != *b++)
            return FALSE;
        aSize--;
    }
    return TRUE;
}

/* @implements main:02011164 ds bitStreamWriteFx
   a 20.12 number: so many bits in all, whole of them before the point, the sign among them */
void bitStreamWriteFx(BitStream *stream, fx32 value, s32 whole, s32 count) {
    bitStreamWrite(stream, value >> (whole - count + 12), count);
}

/* @implements main:02011174 ds bitStreamReadFx */
fx32 bitStreamReadFx(BitStream *stream, s32 whole, s32 count) {
    return bitStreamRead(stream, count, FALSE) << (32 - count) >> (20 - whole);
}

}
