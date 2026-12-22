/* bytestring.c: a few functions on strings, the program's own; nothing calls them. */
#include "game.h"

#define TO_UPPER 32                     /* from a small letter to its capital */

u8 *bytesCopy(u8 *to, u8 *from);
u8 *bytesAppend(u8 *to, u8 *from);
s32 bytesCompare(u8 *a, u8 *b);
s32 bytesCompareCount(u8 *a, u8 *b, s32 count);
u8 *bytesFill(u8 *to, s32 value, u32 count);

/* @implements 0x800B4710 us bytesCopy
   WHAT IT DOES: copies a string (unreached)
   HOW: up to its 0 and that too
   WAITS: no
   entry: where to, the string; exit: where to */
u8 *bytesCopy(u8 *to, u8 *from) {
    u8 *start;

    start = to;
    while ((*to++ = *from++) != 0) {
    }
    return start;
}

/* @implements 0x800B4744 us bytesAppend
   WHAT IT DOES: puts a string behind another (unreached)
   HOW: finds the end of the first
   WAITS: no
   entry: the first string, the second; exit: the first */
u8 *bytesAppend(u8 *to, u8 *from) {
    u8 *start;

    start = to;
    while (*to != 0) {
        to++;
    }
    while ((*to++ = *from++) != 0) {
    }
    return start;
}

/* @implements 0x800B4794 us bytesCompare
   WHAT IT DOES: compares two strings, small letters and capitals alike (unreached)
   HOW: a byte at a time as capitals
   WAITS: no
   entry: the strings; exit: -1, 0 or 1 */
s32 bytesCompare(u8 *a, u8 *b) {
    u8 x;
    u8 y;

    while (*a != 0 || *b != 0) {
        x = *a;
        if (x >= 'a' && x <= 'z') {
            x -= TO_UPPER;
        }
        y = *b;
        if (y >= 'a' && y <= 'z') {
            y -= TO_UPPER;
        }
        if (x < y) {
            return -1;
        }
        if (x > y) {
            return 1;
        }
        a++;
        b++;
    }
    return 0;
}

/* @implements 0x800B4848 us bytesCompareCount
   WHAT IT DOES: as bytesCompare, but no more than so many bytes (unreached)
   HOW: the same, counting down
   WAITS: no
   entry: the strings, the count; exit: -1, 0 or 1 */
s32 bytesCompareCount(u8 *a, u8 *b, s32 count) {
    u8 x;
    u8 y;

    while ((*a != 0 || *b != 0) && count != 0) {
        x = *a;
        if (x >= 'a' && x <= 'z') {
            x -= TO_UPPER;
        }
        y = *b;
        if (y >= 'a' && y <= 'z') {
            y -= TO_UPPER;
        }
        if (x < y) {
            return -1;
        }
        if (x > y) {
            return 1;
        }
        a++;
        b++;
        count--;
    }
    return 0;
}

/* @implements 0x800B490C us bytesFill
   WHAT IT DOES: fills memory with a byte (unreached)
   HOW: one at a time
   WAITS: no
   entry: where, the byte, how many; exit: where */
u8 *bytesFill(u8 *to, s32 value, u32 count) {
    u8 *next;

    next = to;
    while (count-- >= 1) {
        *next++ = value;
    }
    return to;
}
