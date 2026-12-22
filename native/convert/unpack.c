/* unpack.c: packed data, unpacked. It begins with its full size, the lowest byte first, and
 * one byte more; deflate blocks follow (RFC 1951, without a wrapper). */
#include <stdlib.h>
#include "convert.h"

#define HEADER_BYTES 5
#define LARGEST 0x800000        /* more than anything on the cartridge unpacks to */
#define LONGEST_CODE 15
#define LITERALS 288
#define DISTANCES 32
#define END_OF_BLOCK 256

typedef struct Packed {
    const u8 *at;
    const u8 *end;
    u32 bits;                   /* taken from the bytes and not used yet, the next lowest */
    s32 count;                  /* how many */
    u8 *out;
    u32 full;
    u32 made;
} Packed;

/* a Huffman code: how many codes there are of each length, and their symbols in order */
typedef struct Code {
    u16 counts[LONGEST_CODE + 1];
    u16 symbols[LITERALS];
} Code;

static u32 Bits(Packed *p, s32 want) {
    u32 value;

    while (p->count < want) {
        if (p->at >= p->end) {
            conv_stop("packed data ends too early");
        }
        p->bits |= (u32) *p->at++ << p->count;
        p->count += 8;
    }
    value = p->bits & ((1u << want) - 1);
    p->bits >>= want;
    p->count -= want;
    return value;
}

static void CodeMake(Code *code, const u8 *lengths, s32 symbols) {
    u16 at[LONGEST_CODE + 1];
    s32 left;
    s32 i;

    memset(code, 0, sizeof(*code));
    for (i = 0; i < symbols; i++) {
        code->counts[lengths[i]]++;
    }
    code->counts[0] = 0;
    left = 1;
    for (i = 1; i <= LONGEST_CODE; i++) {
        left = left * 2 - code->counts[i];
        if (left < 0) {
            conv_stop("packed data has a code with too many symbols");
        }
    }
    at[1] = 0;
    for (i = 1; i < LONGEST_CODE; i++) {
        at[i + 1] = at[i] + code->counts[i];
    }
    for (i = 0; i < symbols; i++) {
        if (lengths[i] != 0) {
            code->symbols[at[lengths[i]]++] = i;
        }
    }
}

/* the next symbol: a code's bits come highest first */
static s32 Symbol(Packed *p, const Code *code) {
    s32 bits;
    s32 first;
    s32 index;
    s32 length;

    bits = 0;
    first = 0;
    index = 0;
    for (length = 1; length <= LONGEST_CODE; length++) {
        bits |= Bits(p, 1);
        if (bits - first < code->counts[length]) {
            return code->symbols[index + bits - first];
        }
        index += code->counts[length];
        first = (first + code->counts[length]) * 2;
        bits *= 2;
    }
    conv_stop("packed data has a code that stands for nothing");
}

static void Put(Packed *p, u32 byte) {
    if (p->made >= p->full) {
        conv_stop("packed data holds more than the %u bytes it says", p->full);
    }
    p->out[p->made++] = byte;
}

static void BlockCoded(Packed *p, const Code *literals, const Code *distances) {
    static const u16 length_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
    };
    static const u8 length_bits[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
    };
    s32 symbol;
    u32 length;
    u32 back;

    for (;;) {
        symbol = Symbol(p, literals);
        if (symbol == END_OF_BLOCK) {
            return;
        }
        if (symbol < END_OF_BLOCK) {
            Put(p, symbol);
            continue;
        }
        symbol -= END_OF_BLOCK + 1;
        if (symbol >= 29) {
            conv_stop("packed data repeats a length not known");
        }
        length = length_base[symbol] + Bits(p, length_bits[symbol]);
        symbol = Symbol(p, distances);
        if (symbol >= 30) {
            conv_stop("packed data repeats from a distance not known");
        }
        back = symbol < 4 ? symbol + 1 : ((2 + (symbol & 1)) << (symbol / 2 - 1)) + 1 + Bits(p, symbol / 2 - 1);
        if (back > p->made) {
            conv_stop("packed data repeats what lies before its start");
        }
        while (length-- != 0) {
            Put(p, p->out[p->made - back]);
        }
    }
}

static void BlockStored(Packed *p) {
    u32 length;

    p->bits = 0;                /* it begins on a byte */
    p->count = 0;
    length = Bits(p, 16);
    if (Bits(p, 16) != (length ^ 0xFFFF)) {
        conv_stop("packed data has a damaged block");
    }
    while (length-- != 0) {
        Put(p, Bits(p, 8));
    }
}

static void BlockFixed(Packed *p) {
    static Code literals;
    static Code distances;
    u8 lengths[LITERALS];
    s32 i;

    for (i = 0; i < LITERALS; i++) {
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    }
    CodeMake(&literals, lengths, LITERALS);
    memset(lengths, 5, DISTANCES);
    CodeMake(&distances, lengths, DISTANCES);
    BlockCoded(p, &literals, &distances);
}

static void BlockDynamic(Packed *p) {
    static const u8 order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    static Code literals;
    static Code distances;
    u8 lengths[LITERALS + DISTANCES];
    s32 literal_count;
    s32 distance_count;
    s32 count;
    s32 symbol;
    s32 repeat;
    s32 value;
    s32 i;

    literal_count = Bits(p, 5) + 257;
    distance_count = Bits(p, 5) + 1;
    count = Bits(p, 4) + 4;
    if (literal_count > LITERALS) {
        conv_stop("packed data has a block with too many codes");
    }
    memset(lengths, 0, sizeof(lengths));
    for (i = 0; i < count; i++) {
        lengths[order[i]] = Bits(p, 3);
    }
    CodeMake(&literals, lengths, 19);
    memset(lengths, 0, sizeof(lengths));
    for (i = 0; i < literal_count + distance_count;) {
        symbol = Symbol(p, &literals);
        if (symbol < 16) {
            lengths[i++] = symbol;
            continue;
        }
        value = 0;
        if (symbol == 16) {
            if (i == 0) {
                conv_stop("packed data repeats a code's length before the first");
            }
            value = lengths[i - 1];
            repeat = Bits(p, 2) + 3;
        } else if (symbol == 17) {
            repeat = Bits(p, 3) + 3;
        } else {
            repeat = Bits(p, 7) + 11;
        }
        if (i + repeat > literal_count + distance_count) {
            conv_stop("packed data has too many codes' lengths");
        }
        while (repeat-- != 0) {
            lengths[i++] = value;
        }
    }
    CodeMake(&literals, lengths, literal_count);
    CodeMake(&distances, lengths + literal_count, distance_count);
    BlockCoded(p, &literals, &distances);
}

u8 *conv_unpack(const u8 *packed, u32 packed_size, u32 *size) {
    Packed state;
    s32 last;

    if (packed_size <= HEADER_BYTES) {
        conv_stop("packed data of %u bytes", packed_size);
    }
    memset(&state, 0, sizeof(state));
    state.full = packed[0] | packed[1] << 8 | packed[2] << 16 | (u32) packed[3] << 24;
    if (state.full == 0 || state.full > LARGEST) {
        conv_stop("packed data says it holds %u bytes", state.full);
    }
    state.at = packed + HEADER_BYTES;
    state.end = packed + packed_size;
    state.out = malloc(state.full);
    if (state.out == NULL) {
        conv_stop("out of memory");
    }
    do {
        last = Bits(&state, 1);
        switch (Bits(&state, 2)) {
        case 0:
            BlockStored(&state);
            break;
        case 1:
            BlockFixed(&state);
            break;
        case 2:
            BlockDynamic(&state);
            break;
        default:
            conv_stop("packed data has a block of no known kind");
        }
    } while (!last);
    if (state.made != state.full) {
        conv_stop("packed data holds %u bytes and says %u", state.made, state.full);
    }
    if (size != NULL) {
        *size = state.full;
    }
    return state.out;
}
