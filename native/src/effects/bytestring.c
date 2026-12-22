/* bytestring.c: a few functions on strings, the program's own; nothing calls them. */
#include "game.h"

#define TO_UPPER 32                     /* from a small letter to its capital */

/* bytesCopy: copies a string (unreached)
   Up to its 0 and that too
   Entry: where to, the string; exit: where to */
u8 *bytesCopy(u8 *to, u8 *from) {
    u8 *start;

    start = to;
    while ((*to++ = *from++) != 0) {
    }
    return start;
}

/* bytesAppend: puts a string behind another (unreached)
   Finds the end of the first
   Entry: the first string, the second; exit: the first */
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

/* bytesCompare: compares two strings, small letters and capitals alike (unreached)
   A byte at a time as capitals
   Entry: the strings; exit: -1, 0 or 1 */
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

/* bytesCompareCount: as bytesCompare, but no more than so many bytes (unreached)
   The same, counting down
   Entry: the strings, the count; exit: -1, 0 or 1 */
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

/* bytesFill: fills memory with a byte (unreached)
   One at a time
   Entry: where, the byte, how many; exit: where */
u8 *bytesFill(u8 *to, s32 value, u32 count) {
    u8 *next;

    next = to;
    while (count-- >= 1) {
        *next++ = value;
    }
    return to;
}
