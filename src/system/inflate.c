/* inflate.c: unpacks files: the start of it and the tables of codes. The packed data is a five byte
 * header, the unpacked size first, then deflate blocks; inflateblock.s reads those.
 */
#include "game.h"

#define CODE_BITS 16                    /* the longest code */
#define MAX_CODES 288
#define POOL_BYTES 10240
#define COLOUR_INFLATE 0x000000FF
#define HEADER_BYTES 5

/* what to do with a code */
#define CODE_LITERAL 16
#define CODE_END 15
#define CODE_INVALID 99

/* one entry of a table: kinds above 16 lead to another table of (kind - 16) bits */
typedef struct HuffmanEntry {
    u8 kind;                    /* 0x00 */
    u8 bits;                    /* 0x01  bits of the code this table uses up */
    union {
        u16 value;
        struct HuffmanEntry *table;
    } v;                        /* 0x04 */
} HuffmanEntry;

extern HuffmanEntry *gInflatePool;      /* all tables of one block */
extern u8 *gInflateHeader;
extern u8 *gInflateIn;
extern u8 *gInflateOut;
extern u32 gInflateBits;
extern u32 gInflateBitCount;
extern s32 gInflatePoolUsed;

void *memAllocSafe(s32 size, u32 colour);
s32 romLoadPart(u32 file, void *data, s32 offset, s32 size);
s32 inflateBlock(void);

/* @implements 0x800C6170 us inflateInit
   WHAT IT DOES: allocates what unpacking needs
   HOW: room for 1280 table entries and a header
   WAITS: no
   entry: nothing; exit: the two buffers */
void inflateInit(void) {
    gInflatePool = memAllocSafe(POOL_BYTES, COLOUR_INFLATE);
    gInflateHeader = memAllocSafe(16, COLOUR_INFLATE);
}

/* @implements 0x800C61AC us inflateSize
   WHAT IT DOES: how large packed data is when unpacked
   HOW: the first four bytes, the lowest first
   WAITS: no
   entry: the packed data; exit: bytes */
s32 inflateSize(u8 *packed) {
    s32 size;

    size = *packed++;
    size |= *packed++ << 8;
    size |= *packed++ << 16;
    size |= *packed << 24;
    return size;
}

/* @implements 0x800C61DC us inflateSizeInFile
   WHAT IT DOES: how large packed data in a file is when unpacked
   HOW: loads its first bytes
   WAITS: for the DMA
   entry: file number, where the data begins; exit: bytes */
s32 inflateSizeInFile(s32 file, s32 offset) {
    romLoadPart(file, gInflateHeader, offset, 8);
    return inflateSize(gInflateHeader);
}

/* @implements 0x800C6218 us inflate
   WHAT IT DOES: unpacks
   HOW: block after block until the last
   WAITS: no
   entry: packed data, where to; exit: where to */
u8 *inflate(u8 *packed, u8 *out) {
    gInflateIn = packed + HEADER_BYTES;
    gInflateOut = out;
    gInflateBitCount = 0;
    gInflateBits = 0;
    while (inflateBlock() != 0) {}
    return out;
}

/* @draft 0x800C6274 us inflateMakeTables
   WHAT IT DOES: makes the tables that decode a set of codes from the codes' lengths
   HOW: a first table looked up with some bits at once; longer codes lead on to further tables.
   Codes are met in the order of their lengths, and counted as they come out of the packed data,
   the highest bit first turned round to the lowest
   WAITS: no
   entry: lengths, how many, how many of them are plain values, base values and extra bits of the
   others, where to put the table, bits of the first table; exit: the table, the bits it takes */
void inflateMakeTables(u32 *lengths, u32 count, u32 plain, u16 *bases, u8 *extras, HuffmanEntry **result,
                       s32 *tableBits) {
    u32 left;                           /* codes of this length still to come */
    u32 counts[CODE_BITS + 1];          /* codes of each length */
    u32 step;
    s32 longest;
    s32 level;
    u32 i;
    u32 j;
    s32 length;
    s32 bits;
    u32 *p;
    HuffmanEntry *table;
    HuffmanEntry entry;
    HuffmanEntry *tables[CODE_BITS];
    u32 values[MAX_CODES];              /* sorted by length */
    s32 before;                         /* bits the tables above this one take */
    u32 starts[CODE_BITS + 1];          /* first place in values of a length, then the code so far */
    u32 *start;
    s32 dummies;                        /* codes that would still fit */
    u32 size;

    bzero(counts, sizeof(counts));
    p = lengths;
    i = count;
    do {
        counts[*p]++;
        p++;
    } while (--i);
    if (counts[0] == count) {
        *result = NULL;
        *tableBits = 0;
        return;
    }
    bits = *tableBits;
    for (j = 1; j <= CODE_BITS; j++) {
        if (counts[j]) {
            break;
        }
    }
    length = j;
    if ((u32) bits < j) {
        bits = j;
    }
    for (i = CODE_BITS; i; i--) {
        if (counts[i]) {
            break;
        }
    }
    longest = i;
    if ((u32) bits > i) {
        bits = i;
    }
    *tableBits = bits;
    for (dummies = 1 << j; j < i; j++, dummies <<= 1) {
        dummies -= counts[j];
    }
    dummies -= counts[i];
    counts[i] += dummies;
    starts[1] = j = 0;
    p = counts + 1;
    start = starts + 2;
    while (--i) {
        *start++ = (j += *p++);
    }
    p = lengths;
    i = 0;
    do {
        if ((j = *p++) != 0) {
            values[starts[j]++] = i;
        }
    } while (++i < count);
    starts[0] = i = 0;
    p = values;
    level = -1;
    before = -bits;
    tables[0] = NULL;
    table = NULL;
    size = 0;
    for (; length <= longest; length++) {
        left = counts[length];
        while (left--) {
            while (length > before + bits) {
                level++;
                before += bits;
                size = longest - before;
                size = size > (u32) bits ? bits : size;
                j = length - before;
                step = 1 << j;
                if (step > left + 1) {
                    step -= left + 1;
                    start = counts + length;
                    while (++j < size) {
                        step <<= 1;
                        if (step <= *++start) {
                            break;
                        }
                        step -= *start;
                    }
                }
                size = 1 << j;
                table = &gInflatePool[gInflatePoolUsed];
                gInflatePoolUsed += size + 1;
                *result = table + 1;
                result = &table->v.table;
                *result = NULL;
                tables[level] = ++table;
                if (level) {
                    starts[level] = i;
                    entry.bits = bits;
                    entry.kind = 16 + j;
                    entry.v.table = table;
                    j = i >> (before - bits);
                    tables[level - 1][j] = entry;
                }
            }
            entry.bits = length - before;
            if (p >= values + count) {
                entry.kind = CODE_INVALID;
            } else if (*p < plain) {
                entry.kind = *p < 256 ? CODE_LITERAL : CODE_END;
                entry.v.value = *p++;
            } else {
                entry.kind = extras[*p - plain];
                entry.v.value = bases[*p++ - plain];
            }
            step = 1 << (length - before);
            for (j = i >> before; j < size; j += step) {
                table[j] = entry;
            }
            for (j = 1 << (length - 1); i & j; j >>= 1) {
                i ^= j;
            }
            i ^= j;
            while ((i & ((1 << before) - 1)) != starts[level]) {
                level--;
                before -= bits;
            }
        }
    }
}
