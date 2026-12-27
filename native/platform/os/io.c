/* io.c: what is kept in the save folder (include/machine.h): the game's saves and the players' Controller Paks.
 *
 * "adventures", "settings" and "times" are the game's own, each a file whose bytes src/saves/savefile.c lays out.
 * Each is read once, and written whole with every change, to a file beside it that then takes its name, so that a run
 * stopped in the middle leaves the old one or the new one.
 *
 * Each of the four pads has a pak of its own, "pak-1" to "pak-4": up to 16 files of any size, by the names and codes
 * the game gives them. All numbers in it are big-endian:
 *
 *   PAK_MARK, the sum of all that follows, how many files
 *   for each file: its number, 1 when it was written, its codes and names, its size, and its bytes
 *
 * MachinePakOpen reads it anew each time, and every change is written at once, in the same careful way.
 *
 * Without a folder (dkr_saves_init(NULL): a scripted run) all is empty and lasts as long as the run.
 *
 * Before there were these files the saves lay as the console has them: the cartridge's 512 bytes in "eeprom", the DS
 * tracks' times in "ds-times", and each pak as the 32 KB of a real one in "controller-pak-1.mpk" to -4.mpk. They are
 * read when a new file is missing, and never written: a save of the cartridge or a dump of a pak can be brought in. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "machine.h"
#include "plat.h"
#include "dkr_core.h"

static void wr16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void wr32(uint8_t *p, uint32_t v) { wr16(p, v >> 16); wr16(p + 2, v & 0xFFFF); }

/* ---- the files ------------------------------------------------------------------ */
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

/* A file that is not what its name says goes aside under another one, for a new one in its place. 1 when it is gone */
static int file_aside(const char *path)
{
    char aside[1110];
    snprintf(aside, sizeof aside, "%s.bad", path);
    if (!host_rename(path, aside))
        return 0;
    fprintf(stderr, "dkr: %s is spoiled: it is now %s\n", path, aside);
    return 1;
}

/* ---- the game's saves ------------------------------------------------------------ */
static struct {
    const char *name;
    char path[1100];                /* empty: it is kept in memory only */
    uint8_t b[MACHINE_SAVE_MOST];   /* zeros where the file is too short, or missing */
} s_save[MACHINE_SAVES] = {
    [MACHINE_SAVE_ADVENTURES] = { .name = "adventures" },
    [MACHINE_SAVE_SETTINGS] = { .name = "settings" },
    [MACHINE_SAVE_TIMES] = { .name = "times" },
    [MACHINE_SAVE_OLD_EEPROM] = { .name = "eeprom" },
    [MACHINE_SAVE_OLD_DS_TIMES] = { .name = "ds-times" },
};

static void save_open(int which, const char *dir)
{
    FILE *f;
    s_save[which].path[0] = 0;
    memset(s_save[which].b, 0, MACHINE_SAVE_MOST);
    if (!dir)
        return;
    snprintf(s_save[which].path, sizeof s_save[which].path, "%s/%s", dir, s_save[which].name);
    if ((f = fopen(s_save[which].path, "rb"))) {
        size_t n = fread(s_save[which].b, 1, MACHINE_SAVE_MOST, f);
        memset(s_save[which].b + n, 0, MACHINE_SAVE_MOST - n);
        fclose(f);
    } else if (errno != ENOENT) {
        fprintf(stderr, "dkr: %s cannot be read\n", s_save[which].path);
    }
}

void MachineSaveRead(s32 which, s32 offset, s32 size, u8 *data)
{
    memcpy(data, s_save[which].b + offset, (size_t)size);
}

void MachineSaveWrite(s32 which, s32 size, const u8 *data)
{
    if (!memcmp(s_save[which].b, data, (size_t)size))
        return;
    memcpy(s_save[which].b, data, (size_t)size);
    if (s_save[which].path[0] && !file_write(s_save[which].path, data, (size_t)size))
        fprintf(stderr, "dkr: %s cannot be written: not saved\n", s_save[which].path);
}

/* ---- the paks -------------------------------------------------------------------- */
#define PADS 4
#define PAGE 256                    /* a file's size is a multiple of it */
#define NOTES 16
#define PAK_MOST (16 << 20)         /* bytes: far more than all ghosts there can be. The room the game is told of */
#define PAK_MARK 0x444B5250u        /* "DKRP" */
#define PAK_HEAD 12
#define NOTE_HEAD 32
enum { N_NUMBER = 0, N_WRITTEN = 1, N_COMPANY = 2, N_GAME = 4, N_SIZE = 8, N_EXT = 12, N_NAME = 16 };

typedef struct Note {
    PakFile file;                   /* company_code 0: there is none */
    int written;
    uint8_t *b;
} Note;

typedef struct Pak {
    char path[1100];                /* its file, empty: it is kept in memory only */
    char old[1100];                 /* the console's pak it is made of when it has no file */
    int made;                       /* one without a file has been begun */
    int good;                       /* it was opened */
    Note note[NOTES];
} Pak;
static Pak s_pak[PADS];

static int pages_of(s32 size) { return (int)((size + PAGE - 1) / PAGE); }

static void pak_empty(Pak *p)
{
    int i;
    for (i = 0; i < NOTES; i++)
        free(p->note[i].b);
    memset(p->note, 0, sizeof p->note);
}

/* room for a file's bytes, all zero */
static int note_room(Note *n, uint32_t size)
{
    uint8_t *b = calloc(1, size);
    if (!b)
        return 0;
    free(n->b);
    n->b = b;
    n->file.file_size = size;
    return 1;
}

static uint32_t pak_sum(const uint8_t *b, size_t size)
{
    uint32_t sum = 2166136261u;
    size_t i;
    for (i = 0; i < size; i++)
        sum = (sum ^ b[i]) * 16777619u;
    return sum;
}

static int pak_write(const Pak *p)
{
    size_t size = PAK_HEAD, at = PAK_HEAD;
    uint8_t *b;
    int i, count = 0, ok;
    if (!p->path[0])
        return 0;
    for (i = 0; i < NOTES; i++)
        if (p->note[i].file.company_code) {
            size += NOTE_HEAD + p->note[i].file.file_size;
            count++;
        }
    if (!(b = calloc(1, size)))
        return MACHINE_PAK_FAILED;
    for (i = 0; i < NOTES; i++) {
        const Note *n = &p->note[i];
        uint8_t *to = b + at;
        if (!n->file.company_code)
            continue;
        to[N_NUMBER] = (uint8_t)i;
        to[N_WRITTEN] = (uint8_t)n->written;
        wr16(to + N_COMPANY, n->file.company_code);
        wr32(to + N_GAME, n->file.game_code);
        wr32(to + N_SIZE, n->file.file_size);
        memcpy(to + N_EXT, n->file.ext_name, 4);
        memcpy(to + N_NAME, n->file.game_name, 16);
        memcpy(to + NOTE_HEAD, n->b, n->file.file_size);
        at += NOTE_HEAD + n->file.file_size;
    }
    wr32(b, PAK_MARK);
    wr32(b + 8, (uint32_t)count);
    wr32(b + 4, pak_sum(b + 8, size - 8));
    ok = file_write(p->path, b, size);
    free(b);
    return ok ? 0 : MACHINE_PAK_FAILED;
}

/* the whole of a file in memory of its own, NULL when it has nothing; *there: 1, 0 when there is none, -1 when it
 * cannot be read */
static uint8_t *file_read(const char *path, size_t most, size_t *size, int *there)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b = NULL;
    long n;
    *size = 0;
    *there = f ? 1 : errno == ENOENT ? 0 : -1;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) {
        if ((size_t)n > most)
            n = (long)most;
        b = malloc((size_t)n);
        if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) {
            free(b);
            b = NULL;
            *there = -1;
        }
        *size = b ? (size_t)n : 0;
    }
    fclose(f);
    return b;
}

/* 1: the pak is as its bytes say; 0: they are no pak */
static int pak_take(Pak *p, const uint8_t *b, size_t size)
{
    size_t at = PAK_HEAD;
    uint32_t i;
    if (size < PAK_HEAD || dkr_rd32(b) != PAK_MARK || dkr_rd32(b + 4) != pak_sum(b + 8, size - 8))
        return 0;
    for (i = dkr_rd32(b + 8); i > 0; i--) {
        const uint8_t *from = b + at;
        Note *n;
        uint32_t length;
        if (size - at < NOTE_HEAD || from[N_NUMBER] >= NOTES)
            return 0;
        length = dkr_rd32(from + N_SIZE);
        if (length == 0 || length > size - at - NOTE_HEAD)
            return 0;
        n = &p->note[from[N_NUMBER]];
        if (!note_room(n, length))
            return 0;
        n->written = from[N_WRITTEN];
        n->file.company_code = dkr_rd16(from + N_COMPANY);
        n->file.game_code = dkr_rd32(from + N_GAME);
        memcpy(n->file.ext_name, from + N_EXT, 4);
        memcpy(n->file.game_name, from + N_NAME, 16);
        memcpy(n->b, from + NOTE_HEAD, length);
        at += NOTE_HEAD + length;
    }
    return 1;
}

/* ---- the console's pak ------------------------------------------------------------ */
/* 32 KB, all numbers big-endian:
 *   page 0      the pak's ID, four copies of it
 *   page 1, 2   which pages are free and which page follows which, twice
 *   page 3, 4   the 16 notes: codes, first page, names
 *   page 5-127  the notes' contents */
#define OLD_PAGES 128
#define OLD_SIZE (PAGE * OLD_PAGES)
#define OLD_FIRST_PAGE 5
#define OLD_LAST 1                  /* what the table says after a note's last page */
#define OLD_WRITTEN 2               /* a note's status, once its contents were written */
#define OLD_DEXDRIVE 0x1040         /* a pak dumped by a DexDrive has a header so long before it */
#define OLD_NOTE(n) (3 * PAGE + (n) * 32)
enum { O_GAME = 0, O_COMPANY = 4, O_START = 6, O_STATUS = 8, O_EXT = 12, O_NAME = 16 };

static int old_table_good(const uint8_t *table)
{
    uint8_t sum = 0;
    int i;
    for (i = 2 * OLD_FIRST_PAGE; i < PAGE; i++)
        sum = (uint8_t)(sum + table[i]);
    return table[1] == sum;
}

/* takes over the notes that are whole; a table whose sum is wrong gives way to its copy */
static void pak_take_old(Pak *p)
{
    size_t size;
    int i, there;
    const uint8_t *b, *table;
    uint8_t *file;
    if (!p->old[0] || !(file = file_read(p->old, OLD_DEXDRIVE + OLD_SIZE, &size, &there)))
        return;
    b = file;
    if (size >= OLD_DEXDRIVE && !memcmp(b, "123-456-STD", 11)) {
        b += OLD_DEXDRIVE;
        size -= OLD_DEXDRIVE;
    }
    table = b + (size >= OLD_SIZE && old_table_good(b + PAGE) ? 1 : 2) * PAGE;
    if (size < OLD_SIZE || !old_table_good(table)) {
        fprintf(stderr, "dkr: %s is not a Controller Pak\n", p->old);
        free(file);
        return;
    }
    for (i = 0; i < NOTES; i++) {
        const uint8_t *from = b + OLD_NOTE(i);
        Note *n = &p->note[i];
        int page, count = 0, first = dkr_rd16(from + O_START);
        if (!dkr_rd32(from + O_GAME) || !dkr_rd16(from + O_COMPANY))
            continue;
        for (page = first; page >= OLD_FIRST_PAGE && page < OLD_PAGES && count < OLD_PAGES; page = dkr_rd16(table + 2 * page))
            count++;
        if (page != OLD_LAST || count == 0 || !note_room(n, (uint32_t)count * PAGE))
            continue;
        n->written = (from[O_STATUS] & OLD_WRITTEN) != 0;
        n->file.game_code = dkr_rd32(from + O_GAME);
        n->file.company_code = dkr_rd16(from + O_COMPANY);
        memcpy(n->file.ext_name, from + O_EXT, 4);
        memcpy(n->file.game_name, from + O_NAME, 16);
        for (page = first, count = 0; page != OLD_LAST; page = dkr_rd16(table + 2 * page), count++)
            memcpy(n->b + count * PAGE, b + page * PAGE, PAGE);
    }
    free(file);
}

/* ---- what the game asks ---------------------------------------------------------- */
void dkr_saves_init(const char *dir)
{
    int i;
    for (i = 0; i < MACHINE_SAVES; i++)
        save_open(i, dir);
    for (i = 0; i < PADS; i++) {
        s_pak[i].path[0] = s_pak[i].old[0] = 0;
        if (dir) {
            snprintf(s_pak[i].path, sizeof s_pak[i].path, "%s/pak-%d", dir, i + 1);
            snprintf(s_pak[i].old, sizeof s_pak[i].old, "%s/controller-pak-%d.mpk", dir, i + 1);
        }
    }
}

static int pad_there(s32 pad) { return pad >= 0 && pad < PADS && (MachinePadsPresent() >> pad & 1); }

/* the pad's pak, opened; NULL when it is not */
static Pak *pak_of(s32 pad) { return pad_there(pad) && s_pak[pad].good ? &s_pak[pad] : NULL; }

/* the note with this number, NULL when there is none */
static Note *note_at(Pak *p, s32 number)
{
    return number >= 0 && number < NOTES && p->note[number].file.company_code ? &p->note[number] : NULL;
}

s32 MachinePakOpen(s32 pad)
{
    Pak *p;
    uint8_t *b;
    size_t size;
    int there = 0, good;
    if (!pad_there(pad))
        return MACHINE_PAK_NONE;
    p = &s_pak[pad];
    p->good = 0;
    if (p->path[0]) {
        b = file_read(p->path, SIZE_MAX / 4, &size, &there);
        if (there < 0)
            return MACHINE_PAK_NONE;
        pak_empty(p);
        good = b && pak_take(p, b, size);
        free(b);
        if (there && !good) {
            pak_empty(p);
            if (!file_aside(p->path))
                return MACHINE_PAK_NONE;
            there = 0;
        }
    } else {
        there = p->made;
    }
    if (!there) {                                   /* a new one */
        pak_empty(p);
        pak_take_old(p);
        if (pak_write(p) != 0)
            return MACHINE_PAK_NONE;
        p->made = 1;
    }
    p->good = 1;
    return 0;
}

/* (one that is spoiled was put aside when it was opened) */
s32 MachinePakRepair(s32 pad)
{
    return MachinePakOpen(pad);
}

s32 MachinePakFormat(s32 pad)
{
    Pak *p;
    if (!pad_there(pad))
        return MACHINE_PAK_NONE;
    p = &s_pak[pad];
    pak_empty(p);
    p->good = p->made = 1;
    return pak_write(p);
}

s32 MachinePakFind(s32 pad, const PakFile *file, s32 *number)
{
    Pak *p = pak_of(pad);
    int i;
    if (!p)
        return MACHINE_PAK_NONE;
    for (i = 0; i < NOTES; i++) {
        const PakFile *f = &p->note[i].file;
        if (f->company_code && f->company_code == file->company_code && f->game_code == file->game_code &&
            !memcmp(f->game_name, file->game_name, 16) && !memcmp(f->ext_name, file->ext_name, 4)) {
            *number = i;
            return 0;
        }
    }
    return MACHINE_PAK_INVALID;
}

s32 MachinePakSpace(s32 pad, s32 *bytes)
{
    Pak *p = pak_of(pad);
    int i;
    if (!p)
        return MACHINE_PAK_NONE;
    *bytes = PAK_MOST;
    for (i = 0; i < NOTES; i++)
        *bytes -= (s32)p->note[i].file.file_size;
    return 0;
}

s32 MachinePakNotes(s32 pad, s32 *most, s32 *used)
{
    Pak *p = pak_of(pad);
    int i;
    if (!p)
        return MACHINE_PAK_NONE;
    *most = NOTES;
    *used = 0;
    for (i = 0; i < NOTES; i++)
        *used += note_at(p, i) != NULL;
    return 0;
}

s32 MachinePakMake(s32 pad, const PakFile *file, s32 *number)
{
    Pak *p = pak_of(pad);
    s32 space, i;
    if (!p)
        return MACHINE_PAK_NONE;
    if (file->file_size == 0 || file->game_code == 0 || file->company_code == 0)
        return MACHINE_PAK_INVALID;
    if (MachinePakFind(pad, file, &i) == 0)
        return MACHINE_PAK_EXISTS;
    for (i = 0; i < NOTES && note_at(p, i); i++)
        ;
    if (i == NOTES)
        return MACHINE_PAK_NO_NOTES;
    MachinePakSpace(pad, &space);
    if (file->file_size > (u32)space || !note_room(&p->note[i], (uint32_t)pages_of((s32)file->file_size) * PAGE))
        return MACHINE_PAK_NO_PAGES;
    p->note[i].written = 0;
    p->note[i].file.game_code = file->game_code;
    p->note[i].file.company_code = file->company_code;
    memcpy(p->note[i].file.ext_name, file->ext_name, 4);
    memcpy(p->note[i].file.game_name, file->game_name, 16);
    *number = i;
    return pak_write(p);
}

s32 MachinePakErase(s32 pad, const PakFile *file)
{
    Pak *p = pak_of(pad);
    s32 number, ret;
    if (!p)
        return MACHINE_PAK_NONE;
    if ((ret = MachinePakFind(pad, file, &number)) != 0)
        return ret;
    free(p->note[number].b);
    memset(&p->note[number], 0, sizeof p->note[number]);
    return pak_write(p);
}

s32 MachinePakState(s32 pad, s32 number, PakFile *file)
{
    Pak *p = pak_of(pad);
    Note *n;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)))
        return MACHINE_PAK_INVALID;
    *file = n->file;
    return 0;
}

s32 MachinePakRead(s32 pad, s32 number, s32 offset, s32 size, u8 *data)
{
    Pak *p = pak_of(pad);
    Note *n;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)))
        return MACHINE_PAK_INVALID;
    if (!n->written)
        return MACHINE_PAK_EMPTY;
    if (offset < 0 || size <= 0 || (u32)offset > n->file.file_size || (u32)size > n->file.file_size - (u32)offset)
        return MACHINE_PAK_INVALID;
    memcpy(data, n->b + offset, (size_t)size);
    return 0;
}

s32 MachinePakWrite(s32 pad, s32 number, s32 size, const u8 *data)
{
    Pak *p = pak_of(pad);
    Note *n;
    s32 space;
    if (!p)
        return MACHINE_PAK_NONE;
    if (!(n = note_at(p, number)) || size <= 0)
        return MACHINE_PAK_INVALID;
    MachinePakSpace(pad, &space);
    if (size > space + (s32)n->file.file_size || !note_room(n, (uint32_t)pages_of(size) * PAGE))
        return MACHINE_PAK_NO_PAGES;
    memcpy(n->b, data, (size_t)size);
    n->written = 1;
    return pak_write(p);
}
