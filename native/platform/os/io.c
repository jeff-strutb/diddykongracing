/* io.c: the players' Controller Paks and the cartridge's EEPROM (include/machine.h).
 *
 * Each of the four pads has a pak of its own, a file in the save folder:
 * controller-pak-1.mpk to -4.mpk. The file is the 32 KB a real Controller Pak holds,
 * laid out as the console lays it out, so a dump of a real pak can be put in its place
 * and a pak written here can be written to a real one:
 *
 *   page 0      the pak's ID, four copies of it
 *   page 1, 2   which pages are free and which page follows which, twice
 *   page 3, 4   the 16 notes: codes, first page, names
 *   page 5-127  the notes' contents, 123 pages of 256 bytes
 *
 * All numbers in it are big-endian. A pak that is missing is made, formatted and
 * empty. MachinePakOpen reads the file anew, as plugging a pak in does; every change
 * is written at once, to a file beside it that then takes its name, so that a run
 * stopped in the middle leaves the old pak or the new one. Without a folder
 * (dkr_paks_init(NULL): a scripted run) the paks are empty and last as long as the
 * run.
 *
 * The EEPROM is the 512 bytes the cartridge holds, as they lie in it, in the file
 * "eeprom" beside the paks: a save of the cartridge can be put in its place. It is read
 * once, and written whole with every change, in the same careful way.
 *
 * The record times of the DS cartridge's tracks are in the file "ds-times", kept as the EEPROM is. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "machine.h"
#include "plat.h"
#include "dkr_core.h"

#define PADS 4
#define PAGE 256
#define PAGES 128
#define PAK_SIZE (PAGE * PAGES)
#define FIRST_PAGE 5                /* the ones before it are the pak's own */
#define NOTES 16
#define NOTE_SIZE 32

#define ID_SIZE 32
static const int k_ids[4] = { 0x20, 0x60, 0x80, 0xC0 };     /* the ID's copies */

/* what the table of pages says of one, if not the page that follows it */
#define PAGE_LAST 1
#define PAGE_FREE 3

#define NOTE_WRITTEN 2              /* a note's status, once its contents were written */

/* a note's place in the pak, and what is where in it */
#define NOTE(n) (3 * PAGE + (n) * NOTE_SIZE)
enum { N_GAME = 0, N_COMPANY = 4, N_START = 6, N_STATUS = 8, N_SUM = 10, N_EXT = 12, N_NAME = 16 };

typedef struct Pak {
    char path[1100];                /* its file, empty: it is kept in memory only */
    int made;                       /* one without a file has been formatted */
    int good;                       /* it was opened and is sound */
    uint8_t b[PAK_SIZE];
} Pak;
static Pak s_pak[PADS];

static void wr16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void wr32(uint8_t *p, uint32_t v) { wr16(p, v >> 16); wr16(p + 2, v & 0xFFFF); }

#define EEPROM_SIZE 512
typedef struct Kept {
    const char *name;
    const char *lost;               /* what is not saved when it cannot be written */
    char path[1100];                /* empty: it is kept in memory only */
    uint8_t b[EEPROM_SIZE];
} Kept;
static Kept s_eeprom = { "eeprom", "the game is", "", { 0 } };
static Kept s_bonus = { "ds-times", "the record times are", "", { 0 } };

/* ---- the files ------------------------------------------------------------------ */
static void kept_open(Kept *k, const char *dir)
{
    FILE *f;
    k->path[0] = 0;
    memset(k->b, 0, EEPROM_SIZE);
    if (!dir)
        return;
    snprintf(k->path, sizeof k->path, "%s/%s", dir, k->name);
    if ((f = fopen(k->path, "rb"))) {
        size_t n = fread(k->b, 1, EEPROM_SIZE, f);
        memset(k->b + n, 0, EEPROM_SIZE - n);
        fclose(f);
    } else if (errno != ENOENT) {
        fprintf(stderr, "dkr: %s cannot be read\n", k->path);
    }
}

void dkr_paks_init(const char *dir)
{
    int i;
    for (i = 0; i < PADS; i++) {
        s_pak[i].path[0] = 0;
        if (dir)
            snprintf(s_pak[i].path, sizeof s_pak[i].path, "%s/controller-pak-%d.mpk", dir, i + 1);
    }
    kept_open(&s_eeprom, dir);
    kept_open(&s_bonus, dir);
}

/* a file's new contents, under another name until they are whole */
static int file_write(const char *path, const uint8_t *b, size_t size)
{
    char tmp[1110];
    FILE *f;
    size_t n;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "wb")))
        return 0;
    n = fwrite(b, 1, size, f);
    if (fclose(f) != 0 || n != size || !host_rename(tmp, path)) {
        remove(tmp);
        return 0;
    }
    return 1;
}

static void kept_write(Kept *k, s32 offset, s32 size, s32 whole, const u8 *data)
{
    if (!memcmp(k->b + offset, data, (size_t)size))
        return;
    memcpy(k->b + offset, data, (size_t)size);
    if (k->path[0] && !file_write(k->path, k->b, (size_t)whole))
        fprintf(stderr, "dkr: %s cannot be written: %s not saved\n", k->path, k->lost);
}

void MachineEepromRead(s32 offset, s32 size, u8 *data)
{
    memcpy(data, s_eeprom.b + offset, (size_t)size);
}

void MachineEepromWrite(s32 offset, s32 size, const u8 *data)
{
    kept_write(&s_eeprom, offset, size, EEPROM_SIZE, data);
}

void MachineBonusTimesRead(s32 size, u8 *data)
{
    memcpy(data, s_bonus.b, (size_t)size);
}

void MachineBonusTimesWrite(s32 size, const u8 *data)
{
    kept_write(&s_bonus, 0, size, size, data);
}

static int pak_write(Pak *p)
{
    return !p->path[0] || file_write(p->path, p->b, PAK_SIZE) ? 0 : MACHINE_PAK_FAILED;
}

/* the file's bytes, zeros where it is too short: 1; 0 when there is no file; -1 when it
 * cannot be read. A pak dumped by a DexDrive has a header before it, which is passed over
 * (and gone once the pak is written) */
static int pak_read(Pak *p)
{
    FILE *f = fopen(p->path, "rb");
    char head[12];
    if (!f)
        return errno == ENOENT ? 0 : -1;
    memset(p->b, 0, PAK_SIZE);
    memset(head, 0, sizeof head);
    if (fread(head, 1, sizeof head, f) == sizeof head && !memcmp(head, "123-456-STD", 11))
        fseek(f, 0x1040, SEEK_SET);
    else
        fseek(f, 0, SEEK_SET);
    if (fread(p->b, 1, PAK_SIZE, f) == 0)
        memset(p->b, 0, PAK_SIZE);
    fclose(f);
    return 1;
}

/* ---- the ID --------------------------------------------------------------------- */
/* its two sums: of the 14 numbers before them, and what is left of 0xFFF2 */
static uint16_t id_sum(const uint8_t *id)
{
    uint16_t sum = 0;
    int i;
    for (i = 0; i < 28; i += 2)
        sum = (uint16_t)(sum + dkr_rd16(id + i));
    return sum;
}

static int id_good(const uint8_t *id)
{
    uint16_t sum = id_sum(id);
    return dkr_rd16(id + 28) == sum && dkr_rd16(id + 30) == (uint16_t)(0xFFF2 - sum) &&
           (id[25] & 1) && id[26] == 1;         /* a pak, of one bank */
}

/* a new ID, unlike any other pak's */
static void id_make(Pak *p)
{
    uint8_t *id = p->b + k_ids[0];
    uint64_t t = host_ticks_ns() * 0x9E3779B97F4A7C15ull + (uint64_t)(p - s_pak);
    uint16_t sum;
    int i;
    memset(p->b, 0, PAGE);
    wr32(id, 0xFFFFFFFFu);                  /* what the console writes for one it repaired */
    for (i = 4; i < 24; i += 4) {
        t = (t ^ t >> 29) * 0xBF58476D1CE4E5B9ull;
        wr32(id + i, (uint32_t)(t >> 32));
    }
    wr16(id + 24, 1);
    id[26] = 1;
    id[27] = 0;
    sum = id_sum(id);
    wr16(id + 28, sum);
    wr16(id + 30, (uint16_t)(0xFFF2 - sum));
    for (i = 1; i < 4; i++)
        memcpy(p->b + k_ids[i], id, ID_SIZE);
}

/* ---- the table of pages ---------------------------------------------------------- */
static uint8_t table_sum(const uint8_t *table)
{
    uint8_t sum = 0;
    int i;
    for (i = 2 * FIRST_PAGE; i < PAGE; i++)
        sum = (uint8_t)(sum + table[i]);
    return sum;
}

static int page_next(const Pak *p, int page) { return dkr_rd16(p->b + PAGE + 2 * page); }
static void page_set(Pak *p, int page, int next) { wr16(p->b + PAGE + 2 * page, (uint16_t)next); }

/* the table changed: its sum, and its copy */
static void table_done(Pak *p)
{
    p->b[PAGE + 1] = table_sum(p->b + PAGE);
    memcpy(p->b + 2 * PAGE, p->b + PAGE, PAGE);
}

static void tables_make(Pak *p)
{
    int i;
    memset(p->b + PAGE, 0, 4 * PAGE);
    for (i = FIRST_PAGE; i < PAGES; i++)
        page_set(p, i, PAGE_FREE);
    table_done(p);
}

static int page_real(int page) { return page >= FIRST_PAGE && page < PAGES; }

static int note_used(const uint8_t *n) { return dkr_rd32(n + N_GAME) != 0 && dkr_rd16(n + N_COMPANY) != 0; }

/* how many pages a note has, 0 when the pages do not follow one another to a last one */
static int note_pages(const Pak *p, const uint8_t *n)
{
    int page = dkr_rd16(n + N_START), count = 0;
    while (page_real(page) && count < PAGES) {
        count++;
        page = page_next(p, page);
        if (page == PAGE_LAST)
            return count;
    }
    return 0;
}

/* The pak made to agree with itself, as the console does when one is plugged in: a table
 * whose sum is wrong gives way to its copy, a note whose pages are not a whole chain, or
 * another note's, goes, and a page of no note is free. 0 when both tables are bad; *changed
 * when something was put right. */
static int pak_check(Pak *p, int *changed)
{
    uint8_t owned[PAGES];
    int i, page;
    if (p->b[PAGE + 1] != table_sum(p->b + PAGE)) {
        if (p->b[2 * PAGE + 1] != table_sum(p->b + 2 * PAGE))
            return 0;
        memcpy(p->b + PAGE, p->b + 2 * PAGE, PAGE);
        *changed = 1;
    } else if (memcmp(p->b + PAGE, p->b + 2 * PAGE, PAGE)) {
        *changed = 1;
    }
    memset(owned, 0, sizeof owned);
    for (i = 0; i < NOTES; i++) {
        uint8_t *n = p->b + NOTE(i);
        int whole;
        if (!note_used(n))
            continue;
        whole = note_pages(p, n) != 0;
        for (page = dkr_rd16(n + N_START); whole && page != PAGE_LAST; page = page_next(p, page))
            whole = !owned[page];
        if (!whole) {
            memset(n, 0, NOTE_SIZE);
            *changed = 1;
            continue;
        }
        for (page = dkr_rd16(n + N_START); page != PAGE_LAST; page = page_next(p, page))
            owned[page] = 1;
    }
    for (page = FIRST_PAGE; page < PAGES; page++)
        if (!owned[page] && page_next(p, page) != PAGE_FREE) {
            page_set(p, page, PAGE_FREE);
            *changed = 1;
        }
    if (*changed)
        table_done(p);
    return 1;
}

/* ---- what the game asks ---------------------------------------------------------- */
static int pad_there(s32 pad) { return pad >= 0 && pad < PADS && (MachinePadsPresent() >> pad & 1); }

/* the pad's pak, opened and sound; NULL when it is not */
static Pak *pak_of(s32 pad) { return pad_there(pad) && s_pak[pad].good ? &s_pak[pad] : NULL; }

/* A file that is not a pak at all goes aside under another name, for a new pak in its place: the game
 * asks for it to be pulled out, which nobody can do here. 1 when it is gone from its place */
static int pak_aside(const Pak *p)
{
    char aside[1110];
    if (!p->path[0])
        return 0;
    snprintf(aside, sizeof aside, "%s.bad", p->path);
    if (!host_rename(p->path, aside))
        return 0;
    fprintf(stderr, "dkr: %s is not a Controller Pak: it is now %s\n", p->path, aside);
    return 1;
}

/* the first good ID of the four, 4: none is */
static int id_first_good(const Pak *p)
{
    int i;
    for (i = 0; i < 4 && !id_good(p->b + k_ids[i]); i++)
        ;
    return i;
}

s32 MachinePakOpen(s32 pad)
{
    Pak *p;
    int i, there, changed = 0;
    if (!pad_there(pad))
        return MACHINE_PAK_NONE;
    p = &s_pak[pad];
    p->good = 0;
    there = p->path[0] ? pak_read(p) : p->made;
    if (there < 0)
        return MACHINE_PAK_NONE;
    if (there && id_first_good(p) == 4 && pak_aside(p))
        there = 0;
    if (!there) {                                   /* a new one */
        memset(p->b, 0, PAK_SIZE);
        id_make(p);
        tables_make(p);
        if (pak_write(p) != 0)
            return MACHINE_PAK_NONE;
        p->made = 1;
    }
    i = id_first_good(p);
    if (i == 4)
        return MACHINE_PAK_NO_ID;
    if (i != 0) {                                   /* the first ID is bad, a copy of it is good */
        memcpy(p->b + k_ids[0], p->b + k_ids[i], ID_SIZE);
        changed = 1;
    }
    if (!pak_check(p, &changed))
        return MACHINE_PAK_DAMAGED;
    if (changed)
        pak_write(p);                               /* (one that cannot be written can still be read) */
    p->good = 1;
    return 0;
}

/* a new ID; the notes stay if their tables are sound, else the pak is empty */
s32 MachinePakRepair(s32 pad)
{
    Pak *p;
    int changed = 0;
    if (!pad_there(pad))
        return MACHINE_PAK_NONE;
    p = &s_pak[pad];
    if (id_first_good(p) == 4)
        id_make(p);
    if (!pak_check(p, &changed))
        tables_make(p);
    if (pak_write(p) != 0)
        return MACHINE_PAK_FAILED;
    p->good = 1;
    return 0;
}

s32 MachinePakFormat(s32 pad)
{
    Pak *p;
    if (!pad_there(pad))
        return MACHINE_PAK_NONE;
    p = &s_pak[pad];
    memset(p->b, 0, PAK_SIZE);
    id_make(p);
    tables_make(p);
    if (pak_write(p) != 0)
        return MACHINE_PAK_FAILED;
    p->made = 1;
    p->good = 1;
    return 0;
}

static uint8_t *note_find(Pak *p, const PakFile *file, s32 *number)
{
    int i;
    for (i = 0; i < NOTES; i++) {
        uint8_t *n = p->b + NOTE(i);
        if (note_used(n) && dkr_rd32(n + N_GAME) == file->game_code && dkr_rd16(n + N_COMPANY) == file->company_code &&
            !memcmp(n + N_NAME, file->game_name, 16) && !memcmp(n + N_EXT, file->ext_name, 4)) {
            if (number)
                *number = i;
            return n;
        }
    }
    return NULL;
}

s32 MachinePakFind(s32 pad, const PakFile *file, s32 *number)
{
    Pak *p = pak_of(pad);
    if (!p)
        return MACHINE_PAK_NONE;
    return note_find(p, file, number) ? 0 : MACHINE_PAK_INVALID;
}

s32 MachinePakSpace(s32 pad, s32 *bytes)
{
    Pak *p = pak_of(pad);
    int page, n = 0;
    if (!p)
        return MACHINE_PAK_NONE;
    for (page = FIRST_PAGE; page < PAGES; page++)
        n += page_next(p, page) == PAGE_FREE;
    *bytes = n * PAGE;
    return 0;
}

s32 MachinePakNotes(s32 pad, s32 *most, s32 *used)
{
    Pak *p = pak_of(pad);
    int i, n = 0;
    if (!p)
        return MACHINE_PAK_NONE;
    for (i = 0; i < NOTES; i++)
        n += note_used(p->b + NOTE(i));
    *most = NOTES;
    *used = n;
    return 0;
}

s32 MachinePakMake(s32 pad, const PakFile *file, s32 *number)
{
    Pak *p = pak_of(pad);
    int i, page, last = 0, want = (int)((file->file_size + PAGE - 1) / PAGE);
    s32 space = 0;
    uint8_t *n;
    if (!p)
        return MACHINE_PAK_NONE;
    if (want == 0 || file->game_code == 0 || file->company_code == 0)
        return MACHINE_PAK_INVALID;
    if (note_find(p, file, NULL))
        return MACHINE_PAK_EXISTS;
    for (i = 0; i < NOTES && note_used(p->b + NOTE(i)); i++)
        ;
    if (i == NOTES)
        return MACHINE_PAK_NO_NOTES;
    MachinePakSpace(pad, &space);
    if (want > space / PAGE)
        return MACHINE_PAK_NO_PAGES;
    n = p->b + NOTE(i);
    memset(n, 0, NOTE_SIZE);
    wr32(n + N_GAME, file->game_code);
    wr16(n + N_COMPANY, file->company_code);
    memcpy(n + N_EXT, file->ext_name, 4);
    memcpy(n + N_NAME, file->game_name, 16);
    for (page = FIRST_PAGE; want > 0; page++) {
        if (page_next(p, page) != PAGE_FREE)
            continue;
        if (last)
            page_set(p, last, page);
        else
            wr16(n + N_START, (uint16_t)page);
        page_set(p, page, PAGE_LAST);
        last = page;
        want--;
    }
    table_done(p);
    *number = i;
    return pak_write(p);
}

s32 MachinePakErase(s32 pad, const PakFile *file)
{
    Pak *p = pak_of(pad);
    uint8_t *n;
    int page;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_find(p, file, NULL)))
        return MACHINE_PAK_INVALID;
    for (page = dkr_rd16(n + N_START); page_real(page);) {
        int next = page_next(p, page);
        page_set(p, page, PAGE_FREE);
        page = next;
    }
    memset(n, 0, NOTE_SIZE);
    table_done(p);
    return pak_write(p);
}

/* a note that is there, by its number */
static uint8_t *note_at(Pak *p, s32 number)
{
    uint8_t *n;
    if (number < 0 || number >= NOTES)
        return NULL;
    n = p->b + NOTE(number);
    return note_used(n) ? n : NULL;
}

s32 MachinePakState(s32 pad, s32 number, PakFile *file)
{
    Pak *p = pak_of(pad);
    uint8_t *n;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)))
        return MACHINE_PAK_INVALID;
    file->file_size = (u32)note_pages(p, n) * PAGE;
    file->game_code = dkr_rd32(n + N_GAME);
    file->company_code = dkr_rd16(n + N_COMPANY);
    memcpy(file->ext_name, n + N_EXT, 4);
    memcpy(file->game_name, n + N_NAME, 16);
    return 0;
}

/* size bytes of a note from offset on, copied page by page: out of the pak, or into it */
static s32 note_copy(Pak *p, const uint8_t *n, s32 offset, s32 size, u8 *out, const u8 *in)
{
    int page = dkr_rd16(n + N_START);
    if (offset < 0 || size <= 0 || offset + size > note_pages(p, n) * PAGE)
        return MACHINE_PAK_INVALID;
    for (; offset >= PAGE; offset -= PAGE)
        page = page_next(p, page);
    while (size > 0) {
        s32 k = PAGE - offset < size ? PAGE - offset : size;
        if (out) {
            memcpy(out, p->b + page * PAGE + offset, (size_t)k);
            out += k;
        } else {
            memcpy(p->b + page * PAGE + offset, in, (size_t)k);
            in += k;
        }
        size -= k;
        offset = 0;
        page = page_next(p, page);
    }
    return 0;
}

s32 MachinePakRead(s32 pad, s32 number, s32 offset, s32 size, u8 *data)
{
    Pak *p = pak_of(pad);
    uint8_t *n;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)))
        return MACHINE_PAK_INVALID;
    if (!(n[N_STATUS] & NOTE_WRITTEN))
        return MACHINE_PAK_EMPTY;
    return note_copy(p, n, offset, size, data, NULL);
}

s32 MachinePakWrite(s32 pad, s32 number, s32 offset, s32 size, const u8 *data)
{
    Pak *p = pak_of(pad);
    uint8_t *n;
    s32 ret;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)))
        return MACHINE_PAK_INVALID;
    ret = note_copy(p, n, offset, size, NULL, data);
    if (ret != 0)
        return ret;
    n[N_STATUS] |= NOTE_WRITTEN;
    return pak_write(p);
}
