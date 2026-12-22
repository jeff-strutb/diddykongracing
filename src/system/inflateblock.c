/* inflateblock.c: the hand-written functions of inflateblock.s in C: one block of deflated data. Bits
 * come from the packed bytes lowest first: gInflateBits holds those read and not used yet, and
 * gInflateBitCount says how many. inflate.c starts it and makes the tables.
 */
#include "ultra.h"

#define LENGTH_CODES 19                 /* codes for the lengths of the codes */
#define MAX_LENGTHS 319
#define FIXED_LITERALS 288
#define FIXED_DISTANCES 30
#define PLAIN_CODES 257                 /* 256 bytes and the end of the block */
#define FIRST_BITS_LENGTHS 7            /* bits looked up at once */
#define FIRST_BITS_LITERALS 9
#define FIRST_BITS_DISTANCES 6

#define BLOCK_FIXED 1
#define BLOCK_DYNAMIC 2

/* HuffmanEntry.kind: below KIND_END the number of extra bits, above KIND_BYTE another table */
#define KIND_END 15
#define KIND_BYTE 16

typedef struct HuffmanEntry {
    u8 kind;                    /* 0x00 */
    u8 bits;                    /* 0x01  bits of the code this table uses up */
    union {
        u16 value;
        struct HuffmanEntry *table;
    } v;                        /* 0x04 */
} HuffmanEntry;

extern u8 *gInflateIn;
extern u8 *gInflateOut;
extern u32 gInflateBits;
extern u32 gInflateBitCount;
extern s32 gInflatePoolUsed;
extern u16 gInflateMasks[17];           /* the n lowest bits set */
extern u8 gInflateOrder[LENGTH_CODES];
extern u16 gInflateLengthBases[31];
extern u8 gInflateLengthExtras[31];
extern u16 gInflateDistanceBases[30];
extern u8 gInflateDistanceExtras[30];

/* The three locals every function here works with: in, bits, bitCount */
#define LOAD_BITS() \
    in = gInflateIn; \
    bits = gInflateBits; \
    bitCount = gInflateBitCount

#define STORE_BITS() \
    gInflateIn = in; \
    gInflateBits = bits; \
    gInflateBitCount = bitCount

#define NEED_BITS(n) \
    if (bitCount < (u32) (n)) { \
        do { \
            bits |= *in++ << bitCount; \
            bitCount += 8; \
        } while ((s32) bitCount < (s32) (n)); \
    }

#define DROP_BITS(n) \
    bits >>= (n); \
    bitCount -= (n)

void inflateMakeTables(u32 *lengths, u32 count, u32 plain, u16 *bases, u8 *extras, HuffmanEntry **result, s32 *tableBits);
void inflateDynamic(void);
void inflateFixed(void);
void inflateStored(void);
void inflateCodes(HuffmanEntry *literals, HuffmanEntry *distances, s32 literalBits, s32 distanceBits);

/* @draft 0x800C68C0 us inflateBlock
   WHAT IT DOES: unpacks the next block
   HOW: one bit says whether it is the last, two its kind; kind 3, which means nothing, counts as stored
   WAITS: no
   entry: the gInflate globals; exit: 1 when more blocks follow, 0 after the last */
s32 inflateBlock(void) {
    u8 *in;
    u32 bits;
    u32 bitCount;
    s32 last;
    s32 kind;

    LOAD_BITS();
    gInflatePoolUsed = 0;
    NEED_BITS(1);
    last = bits & 1;
    DROP_BITS(1);
    NEED_BITS(2);
    kind = bits & 3;
    DROP_BITS(2);
    STORE_BITS();
    if (kind == BLOCK_DYNAMIC) {
        inflateDynamic();
    } else if (kind == BLOCK_FIXED) {
        inflateFixed();
    } else {
        inflateStored();
    }
    return 1 - last;
}

/* @draft 0x800C69C4 us inflateDynamic
   WHAT IT DOES: unpacks a block that brings its own codes
   HOW: reads the lengths of the codes that pack the code lengths, unpacks those with them, makes the
   two tables and decodes. Nothing is checked: a run past the last length writes on without end
   WAITS: no
   entry: the gInflate globals; exit: the unpacked bytes, the globals after the block */
void inflateDynamic(void) {
    u8 *in;
    u32 bits;
    u32 bitCount;
    s32 literals;
    s32 distances;
    s32 given;
    s32 i;
    s32 left;
    s32 value;
    s32 last;
    s32 mask;
    s32 used;
    u32 *length;
    HuffmanEntry *entry;
    HuffmanEntry *literalTable;
    HuffmanEntry *distanceTable;
    s32 literalBits;
    s32 distanceBits;
    u32 lengths[MAX_LENGTHS];

    LOAD_BITS();
    NEED_BITS(5);
    literals = (bits & 0x1F) + PLAIN_CODES;
    DROP_BITS(5);
    NEED_BITS(5);
    distances = (bits & 0x1F) + 1;
    DROP_BITS(5);
    NEED_BITS(4);
    given = (bits & 0xF) + 4;
    DROP_BITS(4);

    for (i = 0; i < given; i++) {
        NEED_BITS(3);
        lengths[gInflateOrder[i]] = bits & 7;
        DROP_BITS(3);
    }
    for (; i < LENGTH_CODES; i++) {
        lengths[gInflateOrder[i]] = 0;
    }
    literalBits = FIRST_BITS_LENGTHS;
    inflateMakeTables(lengths, LENGTH_CODES, LENGTH_CODES, NULL, NULL, &literalTable, &literalBits);

    mask = *(s16 *) &gInflateMasks[literalBits];
    left = literals + distances;
    length = lengths;
    last = 0;
    while (left != 0) {
        NEED_BITS(literalBits);
        entry = &literalTable[bits & mask];
        value = entry->v.value;
        used = entry->bits;
        DROP_BITS(used);
        if (value < 16) {
            *length++ = value;
            left--;
            last = value;
        } else if (value == 16) {       /* the last length 3 to 6 times more */
            NEED_BITS(2);
            value = (bits & 3) + 3;
            DROP_BITS(2);
            left -= value;
            do {
                *length++ = last;
            } while (--value != 0);
        } else {                        /* 3 to 10 or 11 to 138 codes that are not used */
            if (value == 17) {
                NEED_BITS(3);
                value = (bits & 7) + 3;
                DROP_BITS(3);
            } else {
                NEED_BITS(7);
                value = (bits & 0x7F) + 11;
                DROP_BITS(7);
            }
            left -= value;
            do {
                *length++ = 0;
            } while (--value != 0);
            last = 0;
        }
    }
    STORE_BITS();

    literalBits = FIRST_BITS_LITERALS;
    inflateMakeTables(lengths, literals, PLAIN_CODES, gInflateLengthBases, gInflateLengthExtras, &literalTable,
                  &literalBits);
    distanceBits = FIRST_BITS_DISTANCES;
    inflateMakeTables(lengths + literals, distances, 0, gInflateDistanceBases, gInflateDistanceExtras, &distanceTable,
                  &distanceBits);
    inflateCodes(literalTable, distanceTable, literalBits, distanceBits);
}

/* @draft 0x800C6DDC us inflateFixed
   WHAT IT DOES: unpacks a block with the codes that are the same for all
   HOW: makes their lengths, the two tables, and decodes.
   BUG: the sizes wanted for the first tables, 7 and 5 bits, are stored in other places of the stack
   than those handed over, so whatever the stack held decides; any size decodes rightly
   WAITS: no
   entry: the gInflate globals; exit: the unpacked bytes, the globals after the block */
void inflateFixed(void) {
    HuffmanEntry *literalTable;
    HuffmanEntry *distanceTable;
    s32 literalBits;                    /* never set */
    s32 distanceBits;                   /* never set */
    s32 i;
    u32 lengths[FIXED_LITERALS];

    for (i = 0; i < 144; i++) {
        lengths[i] = 8;
    }
    for (; i < 256; i++) {
        lengths[i] = 9;
    }
    for (; i < 280; i++) {
        lengths[i] = 7;
    }
    for (; i < FIXED_LITERALS; i++) {
        lengths[i] = 8;
    }
    inflateMakeTables(lengths, FIXED_LITERALS, PLAIN_CODES, gInflateLengthBases, gInflateLengthExtras, &literalTable,
                  &literalBits);
    for (i = 0; i < FIXED_DISTANCES; i++) {
        lengths[i] = 5;
    }
    inflateMakeTables(lengths, FIXED_DISTANCES, 0, gInflateDistanceBases, gInflateDistanceExtras, &distanceTable,
                  &distanceBits);
    inflateCodes(literalTable, distanceTable, literalBits, distanceBits);
}

/* @draft 0x800C6F34 us inflateStored
   WHAT IT DOES: copies a block that is not packed
   HOW: drops the bits up to the next whole byte, reads the length and, unchecked, its complement.
   BUG: a block of length 0 would copy without end. The assembly copies four bytes to a turn
   WAITS: no
   entry: the gInflate globals; exit: the bytes, the globals after the block */
void inflateStored(void) {
    u8 *in;
    u8 *out;
    u32 bits;
    u32 bitCount;
    u32 count;

    LOAD_BITS();
    out = gInflateOut;
    count = bitCount & 7;
    DROP_BITS(count);
    NEED_BITS(16);
    count = bits & 0xFFFF;
    DROP_BITS(16);
    NEED_BITS(16);
    DROP_BITS(16);
    do {
        *out++ = *in++;
    } while (--count != 0);
    gInflateOut = out;
    STORE_BITS();
}

/* @draft 0x800C7040 us inflateCodes
   WHAT IT DOES: decodes until the block ends
   HOW: a code is a byte, the end, or a length; after a length comes the code of a distance, and that
   many bytes are copied from so far back, one by one, so they may overlap. A code longer than the
   first table's bits is looked up again in the table its entry leads to.
   The assembly copies four bytes to a turn
   WAITS: no
   entry: the tables of the lengths and of the distances, the bits of their first tables; exit: the
   unpacked bytes, the globals after the block */
void inflateCodes(HuffmanEntry *literals, HuffmanEntry *distances, s32 literalBits, s32 distanceBits) {
    u8 *in;
    u8 *out;
    u8 *from;
    u32 bits;
    u32 bitCount;
    u32 literalMask;
    u32 distanceMask;
    u32 kind;
    u32 count;
    s32 used;
    HuffmanEntry *entry;

    LOAD_BITS();
    out = gInflateOut;
    literalMask = gInflateMasks[literalBits];
    distanceMask = gInflateMasks[distanceBits];
    for (;;) {
        NEED_BITS(literalBits);
        entry = &literals[bits & literalMask];
        kind = entry->kind;
        while (kind > KIND_BYTE) {
            used = (s8) entry->bits;    /* read with its sign here, and only here */
            DROP_BITS(used);
            kind -= 16;
            NEED_BITS(kind);
            entry = &entry->v.table[bits & gInflateMasks[kind]];
            kind = entry->kind;
        }
        used = entry->bits;
        DROP_BITS(used);
        if (kind == KIND_BYTE) {
            *out++ = entry->v.value;
            continue;
        }
        if (kind == KIND_END) {
            break;
        }
        NEED_BITS(kind);
        count = entry->v.value + (bits & gInflateMasks[kind]);
        DROP_BITS(kind);

        NEED_BITS(distanceBits);
        entry = &distances[bits & distanceMask];
        kind = entry->kind;
        while (kind > KIND_BYTE) {
            used = entry->bits;
            DROP_BITS(used);
            kind -= 16;
            NEED_BITS(kind);
            entry = &entry->v.table[bits & gInflateMasks[kind]];
            kind = entry->kind;
        }
        used = entry->bits;
        DROP_BITS(used);
        NEED_BITS(kind);
        from = out - entry->v.value - (bits & gInflateMasks[kind]);
        DROP_BITS(kind);
        do {
            *out++ = *from++;
        } while (--count != 0);
    }
    gInflateOut = out;
    STORE_BITS();
}
