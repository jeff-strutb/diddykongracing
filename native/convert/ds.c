/* ds.c: reads the Nintendo DS cartridge: the file game/assets.bin by its place in the card's file
 * system, the files packed in that, and the program's data. Each packed file begins with a head of 8
 * bytes: how it is packed, its type and its size; the ways to pack are the three the console's own
 * program unpacks. */
#include <stdlib.h>
#include "ds.h"

/* the card's head */
#define CARD_CODE 0x0C
#define CARD_PROGRAM 0x20               /* place, entry, address, size */
#define CARD_SOUND_PROGRAM 0x30
#define CARD_NAMES 0x40
#define CARD_TABLE 0x48
#define CARD_OVERLAYS 0x50
#define CARD_HEAD 0x200
#define GAME_CODE "AWDE"                /* the American one, as the program docs/ds describes */

#define FIRST_FOLDER 0xF000
#define FOLDER_ENTRY 8
#define ASSETS_PATH "game/assets.bin"

#define HEAD_BYTES 8
#define PACKING 7                       /* of the head's first number */
#define LARGEST 0x400000                /* more than any file unpacks to */

#define LETTER_END 0

static const u8 *sCard;
static u32 sCardSize;
static const u8 *sAssets;
static u32 sAssetsSize;

/* n bytes of the card */
static const u8 *Card(u32 at, u32 n) {
    if (at > sCardSize || n > sCardSize - at) {
        conv_stop("the DS cartridge ends before 0x%X", at + n);
    }
    return sCard + at;
}

/* The number of a file by its path, folder after folder. A folder's entries are a byte with the name's
 * length, its top bit for a folder, the name, and a folder's own number; files are counted on from the
 * folder's first */
static s32 CardFind(const char *path) {
    const u8 *names;
    const u8 *at;
    const char *end;
    u32 folder;
    s32 file;
    s32 length;
    s32 found;

    names = Card(le32(Card(CARD_NAMES, 4)), FOLDER_ENTRY);
    folder = FIRST_FOLDER;
    for (;;) {
        end = strchr(path, '/');
        length = end != NULL ? (s32) (end - path) : (s32) strlen(path);
        at = Card((u32) (names - sCard) + (folder & 0xFFF) * FOLDER_ENTRY, FOLDER_ENTRY);
        file = le16(at + 4);
        at = names + le32(at);
        found = FALSE;
        while (*Card((u32) (at - sCard), 1) != 0 && !found) {
            Card((u32) (at - sCard), 0x82);
            if ((at[0] & 0x7F) == length && memcmp(at + 1, path, (size_t) length) == 0
                && (at[0] & 0x80) == (end != NULL ? 0x80 : 0)) {
                found = TRUE;
            } else {
                if (!(at[0] & 0x80)) {
                    file++;
                }
                at += 1 + (at[0] & 0x7F) + (at[0] & 0x80 ? 2 : 0);
            }
        }
        if (!found) {
            conv_stop("the DS cartridge has no %s", path);
        }
        if (end == NULL) {
            return file;
        }
        folder = le16(at + 1 + length);
        path = end + 1;
    }
}

const u8 *ds_card_file(const char *path, u32 *size) {
    const u8 *entry;

    entry = Card(le32(Card(CARD_TABLE, 4)) + (u32) CardFind(path) * 8, 8);
    if (le32(entry + 4) < le32(entry)) {
        conv_stop("a file of the DS cartridge ends before it begins");
    }
    *size = le32(entry + 4) - le32(entry);
    return Card(le32(entry), *size);
}

static s32 sAsked;

static void Take(const u8 *bytes, size_t size) {
    if (size < CARD_HEAD || memcmp(bytes + CARD_CODE, GAME_CODE, 4) != 0) {
        conv_stop("the DS ROM is not Diddy Kong Racing DS (USA)");
    }
    sCard = bytes;
    sCardSize = (u32) size;
    sAssets = ds_card_file(ASSETS_PATH, &sAssetsSize);
}

/* a release has read it already (os/packrt.h) */
void ds_use(const u8 *bytes, size_t size) {
    sAsked = TRUE;
    Take(bytes, size);
}

s32 ds_present(void) {
    const char *path;
    FILE *file;
    u8 *bytes;
    long size;

    if (sAsked) {
        return sCard != NULL;
    }
    sAsked = TRUE;
    path = getenv("DKR_DSROM");
    if (path == NULL || path[0] == 0) {
        return FALSE;
    }
    file = fopen(path, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < CARD_HEAD) {
        conv_stop("%s cannot be read", path);
    }
    fseek(file, 0, SEEK_SET);
    bytes = malloc((size_t) size);
    if (bytes == NULL || fread(bytes, 1, (size_t) size, file) != (size_t) size) {
        conv_stop("%s cannot be read", path);
    }
    fclose(file);
    Take(bytes, (size_t) size);
    return TRUE;
}

const u8 *ds_program(u32 address, u32 n) {
    const u8 *head;

    head = Card(CARD_PROGRAM, 16);
    if (address < le32(head + 8) || address - le32(head + 8) > le32(head + 12)
        || n > le32(head + 12) - (address - le32(head + 8))) {
        conv_stop("0x%08X, %u bytes: not in the DS cartridge's program", address, n);
    }
    return Card(le32(head) + address - le32(head + 8), n);
}

const u8 *ds_sound_program(u32 at, u32 n) {
    const u8 *head;

    head = Card(CARD_SOUND_PROGRAM, 16);
    if (at > le32(head + 12) || n > le32(head + 12) - at) {
        conv_stop("0x%X, %u bytes: not in the DS cartridge's program for the sound", at, n);
    }
    return Card(le32(head) + at, n);
}

#define OVERLAY_ENTRY 32                /* number, address, size, .., the file, how it is packed */
#define OVERLAY_PACKED 0x01000000

const u8 *ds_overlay(s32 number, u32 address, u32 n) {
    const u8 *entry;
    const u8 *place;

    if ((u32) number >= le32(Card(CARD_OVERLAYS + 4, 4)) / OVERLAY_ENTRY) {
        conv_stop("the DS cartridge has no part %d of its program", number);
    }
    entry = Card(le32(Card(CARD_OVERLAYS, 4)) + number * OVERLAY_ENTRY, OVERLAY_ENTRY);
    if (le32(entry + 28) & OVERLAY_PACKED) {
        conv_stop("part %d of the DS cartridge's program is packed", number);
    }
    if (address < le32(entry + 4) || address - le32(entry + 4) > le32(entry + 8)
        || n > le32(entry + 8) - (address - le32(entry + 4))) {
        conv_stop("0x%08X, %u bytes: not in part %d of the DS cartridge's program", address, n, number);
    }
    place = Card(le32(Card(CARD_TABLE, 4)) + le32(entry + 24) * 8, 8);
    return Card(le32(place) + address - le32(entry + 4), n);
}

/* ---- the ways to pack: each fills size bytes from what follows the packed data's own head -------- */

static u8 Next(const u8 **from, const u8 *end) {
    if (*from >= end) {
        conv_stop("a packed file of the DS cartridge ends too early");
    }
    return *(*from)++;
}

/* eight bits, the highest first: 0 a byte, 1 bytes that were there before: how many and how far back */
static void UnpackRepeats(const u8 *from, const u8 *end, u8 *to, u32 size) {
    u32 made;
    u32 count;
    u32 back;
    u8 bits;
    u8 first;
    s32 i;

    made = 0;
    while (made < size) {
        bits = Next(&from, end);
        for (i = 0; i < 8 && made < size; i++, bits <<= 1) {
            if (!(bits & 0x80)) {
                to[made++] = Next(&from, end);
                continue;
            }
            first = Next(&from, end);
            count = (first >> 4) + 3;
            back = ((first & 0xF) << 8 | Next(&from, end)) + 1;
            if (back > made) {
                conv_stop("a packed file of the DS cartridge repeats what lies before its start");
            }
            for (; count != 0 && made < size; count--) {
                to[made] = to[made - back];
                made++;
            }
        }
    }
}

/* a byte: with the top bit one byte many times, else so many bytes as they are */
static void UnpackRuns(const u8 *from, const u8 *end, u8 *to, u32 size) {
    u32 made;
    u32 count;
    u8 head;
    u8 value;

    made = 0;
    while (made < size) {
        head = Next(&from, end);
        if (head & 0x80) {
            value = Next(&from, end);
            for (count = (head & 0x7F) + 3; count != 0 && made < size; count--) {
                to[made++] = value;
            }
        } else {
            for (count = head + 1; count != 0 && made < size; count--) {
                to[made++] = Next(&from, end);
            }
        }
    }
}

/* A tree of bytes, then words with the way through it, the highest bit first. A node says how far on its
 * two lie and which of them are values: of a whole byte or of half of one, the low half first */
static void UnpackTree(const u8 *from, const u8 *end, u8 *to, u32 size, s32 bits) {
    const u8 *tree;
    const u8 *at;
    u32 values;
    u32 made;
    u32 node;
    u32 next;
    u32 word;
    s32 side;
    s32 i;

    if (bits != 4 && bits != 8) {
        conv_stop("a packed file of the DS cartridge has values of %d bits", bits);
    }
    tree = from;                        /* its length, then the root */
    at = from + (Next(&from, end) + 1) * 2;
    values = size * 8 / bits;
    node = 1;
    made = 0;
    while (made < values) {
        if (end - at < 4) {
            conv_stop("a packed file of the DS cartridge ends too early");
        }
        word = le32(at);
        at += 4;
        for (i = 31; i >= 0 && made < values; i--) {
            side = word >> i & 1;
            next = (node & ~1u) + (tree[node] & 0x3F) * 2 + 2 + side;
            if (next >= (u32) (end - tree)) {
                conv_stop("a packed file of the DS cartridge has a tree that leads out of it");
            }
            if (!(tree[node] & (side ? 0x40 : 0x80))) {
                node = next;
                continue;
            }
            if (bits == 8) {
                to[made] = tree[next];
            } else {
                to[made / 2] |= (tree[next] & 0xF) << (made & 1) * 4;
            }
            made++;
            node = 1;
        }
    }
}

u8 *ds_unpack_twice(const DsFile *file, u32 offset, u32 count, u32 *size) {
    const u8 *from;
    u8 *runs;
    u8 *bytes;
    u32 length;

    from = ds_part(file, offset, count, 1);
    length = count >= 4 ? le32(from) >> 8 : 0;
    if (length < 4 || length > LARGEST || (le32(from) & 0xF0) != 0x10) {
        conv_stop("file %d of the DS cartridge has a piece at 0x%X that is not packed", file->number, offset);
    }
    runs = calloc(1, length);
    if (runs == NULL) {
        conv_stop("out of memory");
    }
    UnpackRepeats(from + 4, from + count, runs, length);
    *size = le32(runs) >> 8;
    if (*size == 0 || *size > LARGEST || (le32(runs) & 0xF0) != 0x30) {
        conv_stop("file %d of the DS cartridge has a piece at 0x%X that is packed once", file->number, offset);
    }
    bytes = calloc(1, *size);
    if (bytes == NULL) {
        conv_stop("out of memory");
    }
    UnpackRuns(runs + 4, runs + length, bytes, *size);
    free(runs);
    return bytes;
}

DsFile ds_file(s32 number, s32 type) {
    DsFile file;
    const u8 *entries;
    const u8 *head;
    const u8 *end;
    u8 *bytes;
    u32 count;
    u32 start;
    u32 size;
    u32 packed;
    u32 i;

    count = sAssetsSize >= 4 ? le32(sAssets) : 0;
    if (count == 0 || count > sAssetsSize / 10) {
        conv_stop("the DS cartridge's %s says it has %u files", ASSETS_PATH, count);
    }
    for (i = 0; i < count && le16(sAssets + 4 + i * 2) != number; i++) {
    }
    if (i == count) {
        conv_stop("the DS cartridge has no file %d", number);
    }
    entries = sAssets + 4 + ((count * 2 + 3) & ~3u);
    start = le32(entries + i * 8);
    size = le32(entries + i * 8 + 4);
    if (size < HEAD_BYTES || start > sAssetsSize || size > sAssetsSize - start) {
        conv_stop("file %d of the DS cartridge lies outside of %s", number, ASSETS_PATH);
    }
    head = sAssets + start;
    end = head + size;
    if (type != DS_ANY_TYPE && le16(head + 2) != type) {
        conv_stop("file %d of the DS cartridge is of type %X, not %X", number, le16(head + 2), type);
    }
    file.number = number;
    if ((le16(head) & PACKING) == 0) {
        file.bytes = head + HEAD_BYTES;
        file.size = size - HEAD_BYTES;
        return file;
    }
    if (size < HEAD_BYTES + 5) {
        conv_stop("file %d of the DS cartridge is empty", number);
    }
    packed = le32(head + HEAD_BYTES);
    file.size = packed >> 8;
    if (file.size == 0 || file.size > LARGEST) {
        conv_stop("file %d of the DS cartridge says it holds %u bytes", number, file.size);
    }
    bytes = calloc(1, file.size);
    if (bytes == NULL) {
        conv_stop("out of memory");
    }
    head += HEAD_BYTES + 4;
    switch (packed & 0xF0) {
    case 0x10:
        UnpackRepeats(head, end, bytes, file.size);
        break;
    case 0x20:
        UnpackTree(head, end, bytes, file.size, packed & 0xF);
        break;
    case 0x30:
        UnpackRuns(head, end, bytes, file.size);
        break;
    default:
        conv_stop("file %d of the DS cartridge is packed in a way not known", number);
    }
    file.bytes = bytes;
    return file;
}

const u8 *ds_part(const DsFile *file, u32 offset, u32 count, u32 bytes) {
    if (offset > file->size || (u64) count * bytes > file->size - offset) {
        conv_stop("file %d of the DS cartridge: %u records of %u bytes at 0x%X are not in its 0x%X bytes", file->number,
                  count, bytes, offset, file->size);
    }
    return file->bytes + offset;
}

/* the letters the game's font has none of: without what is above them, as the game's own French is written */
static char LetterPlain(u32 letter) {
    static const char sPlain[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";

    if (letter >= 0xC0 && letter < 0x100) {
        return sPlain[letter - 0xC0];
    }
    return letter < 0x80 ? (char) letter : ' ';
}

/* and what follows them in the game's own German: AE, OE, UE, SS; 0: nothing */
static char LetterSecond(u32 letter) {
    switch (letter) {
        case 0xC4:
        case 0xD6:
        case 0xDC:
            return 'E';
        case 0xE4:
        case 0xF6:
        case 0xFC:
            return 'e';
        case 0xDF:
            return 's';
    }
    return 0;
}

char *ds_text(s32 number, u32 text) {
    DsFile file;
    const u8 *from;
    char *to;
    u32 count;
    u32 offset;
    u32 length;
    u32 room;
    u32 letter;
    u32 i;

    file = ds_file(number, 0);
    count = le32(ds_part(&file, 0, 1, 4));
    from = ds_part(&file, 4, count, 8);
    for (i = 0; i < count && le32(from + i * 4) != text; i++) {
    }
    if (i == count) {
        conv_stop("file %d of the DS cartridge has no text %u", number, text);
    }
    offset = le32(from + (count + i) * 4);
    room = 1;
    for (length = 0; (letter = le16(ds_part(&file, offset + length * 2, 1, 2))) != LETTER_END; length++) {
        room += LetterSecond(letter) != 0 ? 2 : 1;
    }
    to = dkr_pack_alloc(room);
    count = 0;
    for (i = 0; i < length; i++) {
        letter = le16(file.bytes + offset + i * 2);
        to[count++] = LetterPlain(letter);
        if (LetterSecond(letter) != 0) {
            to[count++] = LetterSecond(letter);
        }
    }
    return to;
}
