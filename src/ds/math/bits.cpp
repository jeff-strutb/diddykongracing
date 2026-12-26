/* bits.cpp: single bits: free runs in a map of them, numbers of any width in a stream, and masks of the cells a span
   covers. Streams begin at the lowest bit of the first byte. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct {
    u8 *data;                       /* 00 */
    u32 bit;                        /* 04: the next one */
} BitStream;

/* bitsRead for data that begins at a whole word */
u32 wordBitsRead(const void *data, u32 bit, u32 count, BOOL isSigned);

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:0201A870 ds bitsHighestFree
   the place of the highest bit that is 0, -1 when none is */
asm s32 bitsHighestFree(u32 bits)
{
    mvn r1, r0
    clz r0, r1
    rsb r0, r0, #31
    bx lr
}

#else

s32 bitsHighestFree(u32 bits)
{
    s32 at = 31;

    while (at >= 0 && (bits >> at & 1)) {
        at--;
    }
    return at;
}

#endif

#ifndef DS_NO_ASM

/* @implements main:0201A880 ds bitsFindFree
   the first bit of a run of clear ones, -1 if there is none that long. A run that is cut off is given up together with
   the rest of that word */
asm s32 bitsFindFree(s32 count, const u32 *map, s32 size)
{
    stmdb sp!, {r4, r5, r6, r7, r8, r9}
    mov r9, r0
    mvn r4, #31                                         /* the place in the map */
again:
    mov r3, r9                                          /* what is left to find */
    mvn r0, #0
next:
    add r4, r4, #32
    cmp r4, r2
    bge done
    cmp r3, #0
    beq done
    ldr r5, [r1, r4, lsr #3]
    cmn r5, #1
    beq again
    mov r6, r3
    cmp r3, #32
    movgt r6, #32
    cmpge r5, #0x80000000
    bhs again
    mov r7, #1
    rsb r7, r7, r7, lsl r6
    cmn r0, #1
    beq begin
    tst r5, r7
    subeq r3, r3, r6
    beq next
    b again
begin:
    mov r8, r4
shift:
    tst r5, r7
    subne r6, r6, r7, lsr #31
    movne r7, r7, lsl #1
    addne r8, r8, #1
    bne shift
    cmp r7, #0
    subne r3, r3, r6
    movne r0, r8
    b next
done:
    cmp r3, #0
    mvngt r0, #0
    ldmia sp!, {r4, r5, r6, r7, r8, r9}
    bx lr
}

#else

s32 bitsFindFree(s32 count, const u32 *map, s32 size)
{
    s32 at;
    s32 left = count;
    s32 found = -1;

    for (at = 0; at < size && left != 0; at += 32) {
        u32 word = map[at >> 5];
        s32 take = left;
        u32 mask;

        if (take > 32) {
            take = 32;
        }
        if (word == 0xFFFFFFFF || left < 0 || (left >= 32 && word >= 0x80000000)) {
            left = count;
            found = -1;
            continue;
        }
        mask = (1 << take) - 1;
        if (found != -1) {
            if (word & mask) {
                left = count;
                found = -1;
            } else {
                left -= take;
            }
        } else {
            s32 first = at;

            while (word & mask) {
                take -= mask >> 31;
                mask <<= 1;
                first++;
            }
            if (mask != 0) {
                left -= take;
                found = first;
            }
        }
    }
    if (left > 0) {
        found = -1;
    }
    return found;
}

#endif

/* @implements main:0201A920 ds bitsRead */
u32 bitsRead(const void *data, u32 bit, u32 count, BOOL isSigned)
{
    const u8 *from = (const u8 *) data + (bit >> 3);
    u32 shift = bit & 7;
    u32 left = count;
    u32 value = 0;

    while (left != 0) {
        u32 take = 8 - shift;
        u32 mask;

        if (take > left) {
            take = left;
        }
        mask = (1 << take) - 1;
        value |= (mask & (*from >> shift)) << (count - left);
        from++;
        left -= take;
        shift = 0;
    }
    if (isSigned) {
        if (value & (1 << (count - 1))) {
            value |= -1 << count;
        }
    }
    return value;
}

/* @implements main:0201A994 ds bitsUnpack
   numbers of one width to bytes; returns the bit after them */
u32 bitsUnpack(const void *data, u32 bit, u32 width, BOOL isSigned, u8 *out, s32 count)
{
    while (count-- != 0) {
        *out++ = wordBitsRead(data, bit, width, isSigned);
        bit += width;
    }
    return bit;
}

/* @implements main:0201A9EC ds bitsWrite */
void bitsWrite(void *data, u32 bit, u32 value, u32 count)
{
    u8 *to = (u8 *) data + (bit >> 3);
    u32 left = count;

    bit &= 7;
    while (left != 0) {
        u32 take = 8 - bit;
        u32 mask;

        if (take > left) {
            take = left;
        }
        mask = (1 << take) - 1;
        *to = (*to & ~(mask << bit)) | ((mask & (value >> (count - left))) << bit);
        to++;
        bit = 0;
        left -= take;
    }
}

/* @implements main:0201AA4C ds bitStreamInit */
void bitStreamInit(BitStream *self, void *data)
{
    self->data = (u8 *) data;
    self->bit = 0;
}

/* @implements main:0201AA5C ds bitStreamSeek */
void bitStreamSeek(BitStream *self, u32 bit)
{
    self->bit = bit;
}

#ifndef DS_NO_ASM

/* @implements main:0201AA64 ds bitStreamRead */
asm u32 bitStreamRead(BitStream *self, u32 count, BOOL isSigned)
{
    mov r3, r2
    mov r2, r1
    ldr r1, [r0, #4]
    add r1, r1, r2
    str r1, [r0, #4]
    ldr r0, [r0]
    sub r1, r1, r2
    tst r0, #3
    beq wordBitsRead
    b bitsRead
}

#else

u32 bitStreamRead(BitStream *self, u32 count, BOOL isSigned)
{
    self->bit += count;
    if ((u32) self->data & 3) {
        return bitsRead(self->data, self->bit - count, count, isSigned);
    }
    return wordBitsRead(self->data, self->bit - count, count, isSigned);
}

#endif

#ifndef DS_NO_ASM

/* @implements main:0201AA8C ds bitStreamWrite */
asm void bitStreamWrite(BitStream *self, u32 value, u32 count)
{
    mov r3, r2
    mov r2, r1
    ldr r1, [r0, #4]
    add r1, r1, r3
    str r1, [r0, #4]
    ldr r0, [r0]
    sub r1, r1, r3
    b bitsWrite
}

#else

void bitStreamWrite(BitStream *self, u32 value, u32 count)
{
    self->bit += count;
    bitsWrite(self->data, self->bit - count, value, count);
}

#endif

/* @implements main:0201AAAC ds bitStreamGetSize
   in bytes */
u32 bitStreamGetSize(BitStream *self)
{
    u32 size = self->bit >> 3;

    if (self->bit & 7) {
        size++;
    }
    return size;
}

#ifndef DS_NO_ASM

/* @implements main:0201AAC0 ds spanGetCells16
   a bit for each sixteenth of a length that the span from low to high touches */
asm u32 spanGetCells16(s32 low, s32 high, s32 start, s32 length)
{
    subs r1, r1, r2
    bmi none
    subs r2, r0, r2
    movmi r2, #0
    cmp r2, r3
    bgt none
    cmp r1, r3
    movgt r1, r3
    sub r1, r1, r2
    mov r0, #1
    add r3, r0, r3, lsr #4
    cmp r2, r3, lsl #3
    subgt r2, r2, r3, lsl #3
    movgt r0, r0, lsl #8
    cmp r2, r3, lsl #2
    subgt r2, r2, r3, lsl #2
    movgt r0, r0, lsl #4
first:
    cmp r2, r3
    subgt r2, r2, r3
    movgt r0, r0, lsl #1
    bgt first
    sub r2, r3, r2
    subs r1, r1, r2
more:
    orrpl r0, r0, r0, lsl #1
    subpls r1, r1, r3
    bpl more
    bx lr
none:
    mov r0, #0
    bx lr
}

#else

u32 spanGetCells16(s32 low, s32 high, s32 start, s32 length)
{
    u32 bits;
    s32 cell;

    high -= start;
    if (high < 0) {
        return 0;
    }
    low -= start;
    if (low < 0) {
        low = 0;
    }
    if (low > length) {
        return 0;
    }
    if (high > length) {
        high = length;
    }
    high -= low;
    bits = 1;
    cell = 1 + ((u32) length >> 4);
    if (low > cell * 8) {
        low -= cell * 8;
        bits <<= 8;
    }
    if (low > cell * 4) {
        low -= cell * 4;
        bits <<= 4;
    }
    while (low > cell) {
        low -= cell;
        bits <<= 1;
    }
    high -= cell - low;
    while (high >= 0) {
        bits |= bits << 1;
        high -= cell;
    }
    return bits;
}

#endif

#ifndef DS_NO_ASM

/* @implements main:0201AB34 ds spanGetCells8
   the same with eighths */
asm u32 spanGetCells8(s32 low, s32 high, s32 start, s32 length)
{
    subs r1, r1, r2
    bmi none
    subs r2, r0, r2
    movmi r2, #0
    cmp r2, r3
    bgt none
    cmp r1, r3
    movgt r1, r3
    sub r1, r1, r2
    mov r0, #1
    add r3, r0, r3, lsr #3
    cmp r2, r3, lsl #2
    subgt r2, r2, r3, lsl #2
    movgt r0, r0, lsl #4
    cmp r2, r3, lsl #1
    subgt r2, r2, r3, lsl #1
    movgt r0, r0, lsl #2
first:
    cmp r2, r3
    subgt r2, r2, r3
    movgt r0, r0, lsl #1
    bgt first
    sub r2, r3, r2
    subs r1, r1, r2
more:
    orrpl r0, r0, r0, lsl #1
    subpls r1, r1, r3
    bpl more
    bx lr
none:
    mov r0, #0
    bx lr
}

#else

u32 spanGetCells8(s32 low, s32 high, s32 start, s32 length)
{
    u32 bits;
    s32 cell;

    high -= start;
    if (high < 0) {
        return 0;
    }
    low -= start;
    if (low < 0) {
        low = 0;
    }
    if (low > length) {
        return 0;
    }
    if (high > length) {
        high = length;
    }
    high -= low;
    bits = 1;
    cell = 1 + ((u32) length >> 3);
    if (low > cell * 4) {
        low -= cell * 4;
        bits <<= 4;
    }
    if (low > cell * 2) {
        low -= cell * 2;
        bits <<= 2;
    }
    while (low > cell) {
        low -= cell;
        bits <<= 1;
    }
    high -= cell - low;
    while (high >= 0) {
        bits |= bits << 1;
        high -= cell;
    }
    return bits;
}

#endif

#pragma thumb on

}
