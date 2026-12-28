/* pack.c: the cartridge's data, made native once and kept as the pack (files.h, pack.h, packrt.h).
 *
 * Convert (diddykongracing --convert OUT, run when the game is built): the converters of
 * convert/convert.h fill the game's objects and build its files' records in the arena
 * (dkr_pack_alloc). The pack written is
 *
 *   header (64 bytes: the hash of the layout it was made with, the counts)
 *   regions   one entry for each object of the game (dkr_objs): its size, and whether its
 *             bytes are stored (one of zeros has none)
 *   files     by id: the arena range it was converted into, its record
 *   bytes     of the regions stored, in order
 *   arena     the converted records
 *   relocs    16 bytes each: the word's place (a region or the arena, and its offset) and
 *             what it points at (the arena, a region, or a function of the game: dkr_fns)
 *
 * with every pointer's word zero. The pointers are found without knowing any layout: each
 * aligned word of the regions and of the arena that holds an address into the arena, into a
 * region or of a function is a candidate, and the converter runs twice, the second time as
 * a process of its own (--convert-pass2) with the arena at another place and the heap moved.
 * A word is a pointer when both runs find it so and at the same place in the same thing (a
 * number that happens to lie in one run's arena is the same in both, where a pointer into the
 * arena moves with it). With the pointers' words zeroed the two runs' bytes must be the same. A
 * word that differs, a pointer to something that is none of those (the heap, the cartridge's
 * data, a string) or a value that changes, is reported with where it is and the conversion
 * fails.
 *
 * A release has none of the cartridges' data in it and converts on the player's machine, the first time it is
 * started (setup/setup.c, DKR_FIRST_LAUNCH). It does that in one run and in its own process (dkr_convert_here): where
 * the pointers are is known from the two runs that were made when it was built, a list of places with nothing of
 * the data (tools/sites.py), and so is the MD5 that the pack must have. A release never starts a process: the two runs
 * are not in it.
 *
 * Play: dkr_pack_load copies the regions' bytes into the objects and the arena into memory,
 * and makes the pointers again. Nothing is converted then. packFile gives the records, and
 * packCopy a copy of a file with the pointers it has into itself moved along.
 *
 * A pack goes with one layout (gen/layout.txt), not one machine: a build for another system
 * whose layout has the same hash uses the same pack. */
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "convert.h"
#include "packrt.h"
#include "dkr_syms.h"

int dkr_converting;

#define ARENA_MAX   ((size_t)1 << 30)           /* address space reserved for the arena */
#define ARENA_SEC   0x3FFFFFu                   /* a relocation's section: the arena (else a region's index) */
enum { K_ARENA, K_OBJ, K_FN };                  /* what a pointer points at */
enum { RF_SKIP = 1, RF_ZERO = 2 };              /* a region's bytes: inside another / zeros */

typedef struct PkHead {
    char     magic[8];
    uint64_t hash;                              /* dkr_layout_hash */
    uint32_t version, ptrsize;
    uint32_t nreg, nfile;
    uint64_t data_bytes, arena_bytes, nreloc;
    uint32_t nfn, pad;
} PkHead;                                       /* 64 bytes */
typedef struct PkReg { uint64_t size; uint32_t flags, cont; } PkReg;                                  /* 16 */
typedef struct PkFile { uint32_t id, hasroot; uint64_t start, end, root; } PkFile;                    /* 32 */
typedef struct PkReloc { uint64_t site; uint32_t tidx, toff; } PkReloc;                                /* 16 */
#define PK_VERSION 1u
static const char PK_MAGIC[8] = { 'D', 'K', 'R', 'P', 'A', 'C', 'K', 1 };

typedef struct Layout { uint64_t regtab, filetab, data, arena, reloc, end; } Layout;

static Layout layout(const PkHead *h)
{
    Layout l;
    l.regtab = sizeof(PkHead);
    l.filetab = l.regtab + (uint64_t)h->nreg * sizeof(PkReg);
    l.data = l.filetab + (uint64_t)h->nfile * sizeof(PkFile);
    l.arena = l.data + ((h->data_bytes + 15) & ~(uint64_t)15);
    l.reloc = l.arena + h->arena_bytes;
    l.end = l.reloc + h->nreloc * sizeof(PkReloc);
    return l;
}

/* ---- the game's objects, as the pack's regions --------------------------------------- */
typedef struct Reg {
    uint8_t *nat;
    uint64_t size;
    uint32_t flags, cont;
} Reg;
static Reg *s_reg;
static uint32_t s_nreg;

/* the conversion cannot go on: the converter's process ends, or dkr_convert_here says so */
static jmp_buf s_stop;
static int s_here;
void dkr_convert_stop(void)
{
    if (s_here)
        longjmp(s_stop, 1);
    exit(1);
}

static void die(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "diddykongracing: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    dkr_convert_stop();
}

static void reg_build(void)
{
    uint32_t k;
    s_nreg = (uint32_t)dkr_nobjs;
    free(s_reg);
    s_reg = (Reg *)calloc(s_nreg ? s_nreg : 1, sizeof *s_reg);
    if (!s_reg)
        die("out of memory");
    for (k = 0; k < s_nreg; k++) {
        s_reg[k].nat = (uint8_t *)dkr_objs[k].nat;
        s_reg[k].size = dkr_objs[k].size;
    }
}

static void reg_describe(char *out, size_t n, uint32_t r, uint64_t off)
{
    snprintf(out, n, "%s+0x%llX", r < s_nreg ? dkr_objs[r].name : "?", (unsigned long long)off);
}

/* ---- the files ------------------------------------------------------------------------ */
typedef struct File {
    uint32_t id, hasroot;                       /* id: PACK_ID(kind, n) */
    uint64_t start, end, root;                  /* in the arena; root: its record */
    uint32_t moves, nmoves;                     /* play: its pointers into itself, in s_move */
} File;
typedef struct Move { uint32_t at, to; } Move;  /* a pointer's place and what it points at, from the file's start */
static File *s_file;                            /* play: by id; convert: in the order they were made */
static uint32_t s_nfile, s_filecap;
static Move *s_move;
static int s_open;                              /* convert: a file begun and not yet ended */

/* play: how many files have an id below this one */
static uint32_t files_below(uint32_t id)
{
    uint32_t lo = 0, hi = s_nfile;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2;
        if (s_file[m].id < id)
            lo = m + 1;
        else
            hi = m;
    }
    return lo;
}

static File *file_find(uint32_t id)
{
    uint32_t i;
    if (!dkr_converting) {
        i = files_below(id);
        return i < s_nfile && s_file[i].id == id ? &s_file[i] : NULL;
    }
    for (i = 0; i < s_nfile; i++)
        if (s_file[i].id == id)
            return &s_file[i];
    return NULL;
}

static int file_cmp(const void *a, const void *b)
{
    uint32_t x = ((const File *)a)->id, y = ((const File *)b)->id;
    return x < y ? -1 : x > y;
}

/* ---- the arena ------------------------------------------------------------------------ */
static uint8_t *s_arena;                        /* convert: reserved address space; play: the copy */
static size_t s_top, s_commit, s_arena_n;

static void arena_open(uintptr_t hint)
{
    if (sizeof(void *) != 8)
        die("the pack is for 64-bit programs");
    s_arena = (uint8_t *)pkos_reserve(ARENA_MAX, hint);
    if (!s_arena)
        die("cannot reserve the conversion's memory");
    if ((uintptr_t)s_arena & 15)
        die("the conversion's memory is not aligned");
}

/* (a byte or more is left free behind each piece, so that a pointer to its end is not one to the next) */
void *dkr_pack_alloc(size_t n)
{
    size_t at, end;
    if (!dkr_converting || !s_arena)
        die("dkr_pack_alloc: the game is not converting its data");
    at = (s_top + 15) & ~(size_t)15;
    end = at + n + 1;
    if (end <= at || end > ARENA_MAX)
        die("the converted data is larger than %zu MB", ARENA_MAX >> 20);
    if (end > s_commit) {
        size_t to = (end + 0xFFFFF) & ~(size_t)0xFFFFF;
        if (to > ARENA_MAX)
            to = ARENA_MAX;
        if (!pkos_commit(s_arena, s_commit, to))
            die("out of memory for the converted data");
        s_commit = to;
    }
    s_top = end;
    return s_arena + at;
}

void dkr_pack_begin(uint32_t id)
{
    File *f;
    if (!dkr_converting)
        die("dkr_pack_begin: the game is not converting its data");
    if (s_open)
        die("dkr_pack_begin %08X: file %08X is still open", id, s_file[s_nfile - 1].id);
    if (id < PACK_ID(1, 0))
        die("dkr_pack_begin: %08X is no file's id (PACK_ID)", id);
    if (file_find(id))
        die("dkr_pack_begin: file %08X converted twice", id);
    if (s_nfile == s_filecap) {
        s_filecap = s_filecap ? s_filecap * 2 : 64;
        s_file = (File *)realloc(s_file, s_filecap * sizeof *s_file);
        if (!s_file)
            die("out of memory");
    }
    s_top = (s_top + 15) & ~(size_t)15;
    f = &s_file[s_nfile++];
    memset(f, 0, sizeof *f);
    f->id = id;
    f->start = s_top;
    s_open = 1;
}

void dkr_pack_end(void *root)
{
    File *f;
    if (!dkr_converting || !s_open)
        die("dkr_pack_end: no file is open");
    f = &s_file[s_nfile - 1];
    s_top = (s_top + 15) & ~(size_t)15;
    f->end = s_top;
    if (root) {
        uint8_t *r = (uint8_t *)root;
        if (r < s_arena + f->start || r >= s_arena + f->end || ((r - s_arena) & 15))
            die("dkr_pack_end: file %08X's record was not allocated in it", f->id);
        f->hasroot = 1;
        f->root = (uint64_t)(r - s_arena);
    }
    s_open = 0;
}

/* ---- what the game asks for (files.h) -------------------------------------------------- */
static File *kind_find(u32 kind, s32 n)
{
    return kind == 0 || kind > 0xFFFF || n < 0 || n > 0xFFFF ? NULL : file_find(PACK_ID(kind, n));
}

const void *packFile(u32 kind, s32 n)
{
    File *f = kind_find(kind, n);
    return f && f->hasroot ? s_arena + f->root : NULL;
}

s32 packCount(u32 kind)
{
    uint32_t i, id = 0;
    if (kind == 0 || kind > 0xFFFF)
        return 0;
    if (dkr_converting) {
        for (i = 0; i < s_nfile; i++)
            if (s_file[i].id >> 16 == kind && s_file[i].id >= id)
                id = s_file[i].id + 1;
        return (s32)(id - (id ? PACK_ID(kind, 0) : 0));
    }
    i = kind == 0xFFFF ? s_nfile : files_below(PACK_ID(kind + 1, 0));
    return i > 0 && s_file[i - 1].id >> 16 == kind ? (s32)(s_file[i - 1].id & 0xFFFF) + 1 : 0;
}

size_t packSize(u32 kind, s32 n)
{
    File *f = kind_find(kind, n);
    return f ? (size_t)(f->end - f->start) : 0;
}

/* The copy begins with the record, for memFree: what was allocated before it in the file
 * comes behind the rest. */
void *packCopy(u32 kind, s32 n, u32 colour, size_t extra, void **more)
{
    File *f = dkr_converting ? NULL : kind_find(kind, n);
    size_t size, first;
    const uint8_t *from;
    uint8_t *c;
    uint32_t i;
    if (more)
        *more = NULL;
    if (!f || !f->hasroot)
        return NULL;
    size = (size_t)(f->end - f->start);
    first = (size_t)(f->root - f->start);       /* bytes before the record */
    c = (uint8_t *)memAlloc(size + extra, colour);
    if (!c)
        return NULL;
    from = s_arena + f->start;
    memcpy(c, from + first, size - first);
    memcpy(c + size - first, from, first);
    for (i = 0; i < f->nmoves; i++) {
        const Move *m = &s_move[f->moves + i];
        void *v = c + (m->to >= first ? m->to - first : m->to + (size - first));
        memcpy(c + (m->at >= first ? m->at - first : m->at + (size - first)), &v, sizeof v);
    }
    memset(c + size, 0, extra);
    if (more)
        *more = c + size;
    return c;
}

/* ---- growing buffers ------------------------------------------------------------------ */
typedef struct Buf { uint8_t *p; size_t n, cap; } Buf;

static size_t bput(Buf *b, const void *d, size_t n)
{
    size_t at = b->n;
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap : 1 << 16;
        while (c < b->n + n)
            c *= 2;
        b->p = (uint8_t *)realloc(b->p, c);
        if (!b->p)
            die("out of memory");
        b->cap = c;
    }
    if (d)
        memcpy(b->p + b->n, d, n);
    else
        memset(b->p + b->n, 0, n);
    b->n += n;
    return at;
}

static void bpad16(Buf *b)
{
    while (b->n & 15)
        bput(b, NULL, 1);
}

/* ---- pointers ------------------------------------------------------------------------- */
typedef struct Root { uintptr_t lo, hi; uint32_t idx; } Root;      /* a region not inside another */
typedef struct FnKey { uintptr_t p; uint32_t idx; } FnKey;
static Root *s_root;
static uint32_t s_nroot;
static FnKey *s_fnk;
static uintptr_t s_gmin, s_gmax;                /* every address a pointer to an object or function can be */
static uintptr_t s_arena_lo, s_arena_hi;

static int reg_cmp(const void *a, const void *b)
{
    const Reg *x = &s_reg[*(const uint32_t *)a], *y = &s_reg[*(const uint32_t *)b];
    if ((uintptr_t)x->nat != (uintptr_t)y->nat)
        return (uintptr_t)x->nat < (uintptr_t)y->nat ? -1 : 1;
    if (x->size != y->size)
        return x->size > y->size ? -1 : 1;                 /* the larger first: it holds the other */
    return *(const uint32_t *)a < *(const uint32_t *)b ? -1 : 1;
}

static int fn_cmp(const void *a, const void *b)
{
    const FnKey *x = (const FnKey *)a, *y = (const FnKey *)b;
    if (x->p != y->p)
        return x->p < y->p ? -1 : 1;
    return x->idx < y->idx ? -1 : x->idx > y->idx;
}

/* which regions hold the others (none should: tools/globals.py makes such a name an alias) */
static void reg_nest(void)
{
    uint32_t *ix = (uint32_t *)malloc((s_nreg ? s_nreg : 1) * sizeof *ix), i, cur = 0;
    int have = 0;
    uintptr_t curend = 0;
    if (!ix)
        die("out of memory");
    for (i = 0; i < s_nreg; i++)
        ix[i] = i;
    qsort(ix, s_nreg, sizeof *ix, reg_cmp);
    free(s_root);
    s_root = (Root *)calloc(s_nreg ? s_nreg : 1, sizeof *s_root);
    if (!s_root)
        die("out of memory");
    s_nroot = 0;
    for (i = 0; i < s_nreg; i++) {
        Reg *r = &s_reg[ix[i]];
        uintptr_t lo = (uintptr_t)r->nat, hi = lo + (uintptr_t)r->size;
        r->flags = r->cont = 0;
        if (r->size == 0) {
            r->flags = RF_SKIP;
            r->cont = ix[i];
        } else if (have && lo < curend) {
            if (hi > curend) {
                char a[96], b[96];
                reg_describe(a, sizeof a, cur, 0);
                reg_describe(b, sizeof b, ix[i], 0);
                die("%s and %s overlap without one holding the other", a, b);
            }
            r->flags = RF_SKIP;
            r->cont = cur;
        } else {
            cur = ix[i];
            curend = hi;
            have = 1;
            s_root[s_nroot].lo = lo;
            s_root[s_nroot].hi = hi;
            s_root[s_nroot].idx = ix[i];
            s_nroot++;
        }
    }
    free(ix);
    /* the functions */
    free(s_fnk);
    s_fnk = (FnKey *)malloc((dkr_nfns ? (size_t)dkr_nfns : 1) * sizeof *s_fnk);
    if (!s_fnk)
        die("out of memory");
    for (i = 0; i < (uint32_t)dkr_nfns; i++) {
        s_fnk[i].p = (uintptr_t)dkr_fns[i].fn;
        s_fnk[i].idx = i;
    }
    qsort(s_fnk, (size_t)dkr_nfns, sizeof *s_fnk, fn_cmp);
    s_gmin = (uintptr_t)-1;
    s_gmax = 0;
    for (i = 0; i < s_nroot; i++) {
        if (s_root[i].lo < s_gmin) s_gmin = s_root[i].lo;
        if (s_root[i].hi > s_gmax) s_gmax = s_root[i].hi;
    }
    for (i = 0; i < (uint32_t)dkr_nfns; i++) {
        if (s_fnk[i].p < s_gmin) s_gmin = s_fnk[i].p;
        if (s_fnk[i].p > s_gmax) s_gmax = s_fnk[i].p;
    }
}

/* what the word w points at in this run, if it is a pointer */
static int classify(uint64_t w, uint32_t *kind, uint32_t *idx, uint32_t *off)
{
    uintptr_t p = (uintptr_t)w;
    uint32_t lo, hi;
    if (w < 0x10000)
        return 0;
    if (p >= s_arena_lo && p <= s_arena_hi) {
        *kind = K_ARENA;
        *idx = 0;
        *off = (uint32_t)(p - s_arena_lo);
        return 1;
    }
    if (p < s_gmin || p > s_gmax)
        return 0;
    lo = 0;
    hi = s_nroot;
    while (lo < hi) {                           /* past the last root starting at or before p */
        uint32_t m = (lo + hi) / 2;
        if (s_root[m].lo <= p)
            lo = m + 1;
        else
            hi = m;
    }
    if (lo > 0 && p <= s_root[lo - 1].hi) {     /* (a pointer at a region's end is its own region's, there being none to start there) */
        *kind = K_OBJ;
        *idx = s_root[lo - 1].idx;
        *off = (uint32_t)(p - s_root[lo - 1].lo);
        return 1;
    }
    lo = 0;
    hi = (uint32_t)dkr_nfns;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2;
        if (s_fnk[m].p < p)
            lo = m + 1;
        else
            hi = m;
    }
    if (lo < (uint32_t)dkr_nfns && s_fnk[lo].p == p) {
        *kind = K_FN;
        *idx = s_fnk[lo].idx;
        *off = 0;
        return 1;
    }
    return 0;
}

/* the words in [mem, mem + n) that may be pointers: relocations to rel */
static void scan(const uint8_t *mem, uint64_t n, uint32_t section, Buf *rel)
{
    uint64_t off = (8 - ((uintptr_t)mem & 7)) & 7;
    for (; off + 8 <= n; off += 8) {
        uint64_t w;
        uint32_t kind, idx, to;
        memcpy(&w, mem + off, 8);
        if (!w || !classify(w, &kind, &idx, &to))
            continue;
        {
            PkReloc r;
            r.site = off | (uint64_t)section << 40 | (uint64_t)kind << 62;
            r.tidx = idx;
            r.toff = to;
            bput(rel, &r, sizeof r);
        }
    }
}

static int all_zero(const uint8_t *p, uint64_t n)
{
    uint64_t i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, 8);
        if (w)
            return 0;
    }
    for (; i < n; i++)
        if (p[i])
            return 0;
    return 1;
}

/* the pack of what has been converted, this run's: the bytes as they are, every candidate pointer listed */
static void pack_build(Buf *out)
{
    Buf data = {0}, rel = {0}, tab = {0}, ftab = {0};
    PkHead h;
    uint32_t i;
    uint64_t used = (s_top + 15) & ~(uint64_t)15;
    if (s_open)
        die("file %08X was begun and never ended", s_file[s_nfile - 1].id);
    qsort(s_file, s_nfile, sizeof *s_file, file_cmp);
    s_arena_lo = (uintptr_t)s_arena;
    s_arena_hi = s_arena_lo + (uintptr_t)used;
    reg_nest();
    for (i = 0; i < s_nreg; i++) {
        const Reg *r = &s_reg[i];
        PkReg e;
        e.size = r->size;
        e.flags = r->flags;
        e.cont = r->cont;
        if (!(e.flags & RF_SKIP) && all_zero(r->nat, r->size)) {
            e.flags |= RF_ZERO;
        } else if (!(e.flags & RF_SKIP)) {
            bput(&data, r->nat, (size_t)r->size);
            scan(r->nat, r->size, i, &rel);
        }
        bput(&tab, &e, sizeof e);
    }
    bpad16(&data);
    scan(s_arena, used, ARENA_SEC, &rel);
    for (i = 0; i < s_nfile; i++) {
        PkFile f;
        f.id = s_file[i].id;
        f.hasroot = s_file[i].hasroot;
        f.start = s_file[i].start;
        f.end = s_file[i].end;
        f.root = s_file[i].root;
        bput(&ftab, &f, sizeof f);
    }
    memset(&h, 0, sizeof h);
    memcpy(h.magic, PK_MAGIC, 8);
    h.hash = dkr_layout_hash;
    h.version = PK_VERSION;
    h.ptrsize = (uint32_t)sizeof(void *);
    h.nreg = s_nreg;
    h.nfile = s_nfile;
    h.data_bytes = data.n;
    h.arena_bytes = used;
    h.nreloc = rel.n / sizeof(PkReloc);
    h.nfn = (uint32_t)dkr_nfns;
    memset(out, 0, sizeof *out);
    out->cap = sizeof h + tab.n + ftab.n + data.n + (size_t)used + rel.n + 64;     /* (all of it at once: it is large for a phone) */
    if (!(out->p = (uint8_t *)malloc(out->cap)))
        die("out of memory");
    bput(out, &h, sizeof h);
    bput(out, tab.p, tab.n);
    bput(out, ftab.p, ftab.n);
    bput(out, data.p, data.n);
    bput(out, s_arena, (size_t)used);
    bput(out, rel.p, rel.n);
    free(data.p); free(rel.p); free(tab.p); free(ftab.p);
}

/* ---- the second run's pack against this one's ----------------------------------------- */
static void file_at(uint64_t off, char *out, size_t n)
{
    uint32_t i;
    for (i = 0; i < s_nfile; i++)
        if (off >= s_file[i].start && off < s_file[i].end) {
            snprintf(out, n, "file %08X +0x%llX", s_file[i].id, (unsigned long long)(off - s_file[i].start));
            return;
        }
    snprintf(out, n, "the arena outside the files");
}

static void words_differ(const uint8_t *a, const uint8_t *b, uint64_t n, uint32_t region, int *left)
{
    uint64_t off;
    for (off = 0; off + 8 <= n && *left > 0; off += 8) {
        uint64_t x, y;
        char where[160];
        memcpy(&x, a + off, 8);
        memcpy(&y, b + off, 8);
        if (x == y)
            continue;
        if (region == ARENA_SEC)
            file_at(off, where, sizeof where);
        else
            reg_describe(where, sizeof where, region, off);
        fprintf(stderr, "diddykongracing: convert: %s differs between the two runs: %016llX and %016llX "
                "(a pointer to something that is not the arena, an object or a function, or a value that changes)\n",
                where, (unsigned long long)x, (unsigned long long)y);
        (*left)--;
    }
}

static uint64_t reloc_key(const PkReloc *r) { return r->site & 0x3FFFFFFFFFFFFFFFull; }   /* (section, offset) */

/* a's pack made final from the two runs': the pointers both found, their words zero;
 * 1 when what is left is the same in both, else what differs, and 0 */
static int pack_merge(Buf *a, const uint8_t *b0, size_t bn)
{
    PkHead ha, hb;
    Layout la, lb;
    uint8_t *b;
    uint64_t *da, na, nb, i, j, dat;
    uint32_t r;
    Buf keep = {0};
    int left = 24, ok = 1;
    if (bn < sizeof hb) {
        fprintf(stderr, "diddykongracing: convert: the second run's pack is %zu bytes\n", bn);
        return 0;
    }
    memcpy(&ha, a->p, sizeof ha);
    memcpy(&hb, b0, sizeof hb);
    la = layout(&ha);
    lb = layout(&hb);
    na = ha.nreloc;
    nb = hb.nreloc;
    hb.nreloc = ha.nreloc;
    if (lb.end != bn || memcmp(&ha, &hb, sizeof ha) || bn < la.reloc) {
        fprintf(stderr, "diddykongracing: convert: the two runs converted different amounts: %llu and %llu bytes in the arena, %u and %u files\n",
                (unsigned long long)ha.arena_bytes, (unsigned long long)hb.arena_bytes, ha.nfile, hb.nfile);
        return 0;
    }
    lb = layout(&hb);
    if (memcmp(a->p + la.regtab, b0 + lb.regtab, la.data - la.regtab)) {
        fprintf(stderr, "diddykongracing: convert: the two runs' files (or the objects they store) differ\n");
        return 0;
    }
    if (!(b = (uint8_t *)malloc(bn)))
        die("out of memory");
    memcpy(b, b0, bn);
    lb = layout(&hb);
    /* where each region's bytes are in the pack's data */
    da = (uint64_t *)calloc(ha.nreg ? ha.nreg : 1, sizeof *da);
    if (!da)
        die("out of memory");
    for (r = 0, dat = 0; r < ha.nreg; r++) {
        PkReg e;
        memcpy(&e, a->p + la.regtab + (uint64_t)r * sizeof e, sizeof e);
        da[r] = (e.flags & (RF_SKIP | RF_ZERO)) ? ~0ull : dat;
        if (!(e.flags & (RF_SKIP | RF_ZERO)))
            dat += e.size;
    }
    /* the pointers both runs found, at the same word and to the same thing */
    for (i = 0, j = 0; i < na && j < nb;) {
        PkReloc x, y;
        uint64_t kx, ky;
        memcpy(&x, a->p + la.reloc + i * sizeof x, sizeof x);
        memcpy(&y, b + lb.reloc + j * sizeof y, sizeof y);
        kx = reloc_key(&x);
        ky = reloc_key(&y);
        if (kx < ky) {
            i++;
        } else if (kx > ky) {
            j++;
        } else {
            uint32_t sec = (uint32_t)(x.site >> 40) & ARENA_SEC;
            uint64_t off = x.site & 0xFFFFFFFFFFull, pa, pb;
            if (sec == ARENA_SEC) {
                pa = la.arena + off;
                pb = lb.arena + off;
            } else {
                pa = la.data + da[sec] + off;
                pb = lb.data + da[sec] + off;
            }
            if (memcmp(&x, &y, sizeof x) && !memcmp(a->p + pa, b + pb, 8)) {
                ;                               /* a number that lies in both runs' arenas: it stays as it is */
            } else if (memcmp(&x, &y, sizeof x)) {
                char w[160];
                if (sec == ARENA_SEC)
                    file_at(x.site & 0xFFFFFFFFFFull, w, sizeof w);
                else
                    reg_describe(w, sizeof w, sec, x.site & 0xFFFFFFFFFFull);
                fprintf(stderr, "diddykongracing: convert: %s is a pointer to different things in the two runs (%u+%u, %u+%u)\n",
                        w, x.tidx, x.toff, y.tidx, y.toff);
                ok = 0;
            } else {
                memset(a->p + pa, 0, 8);
                memset(b + pb, 0, 8);
                bput(&keep, &x, sizeof x);
            }
            i++;
            j++;
        }
    }
    /* what is left is the same in both */
    for (r = 0; r < ha.nreg; r++) {
        PkReg e;
        memcpy(&e, a->p + la.regtab + (uint64_t)r * sizeof e, sizeof e);
        if (!(e.flags & (RF_SKIP | RF_ZERO)))
            words_differ(a->p + la.data + da[r], b + lb.data + da[r], e.size, r, &left);
    }
    words_differ(a->p + la.arena, b + lb.arena, ha.arena_bytes, ARENA_SEC, &left);
    if (left < 24)
        ok = 0;
    else if (memcmp(a->p + la.data, b + lb.data, (size_t)ha.data_bytes) ||
             memcmp(a->p + la.arena, b + lb.arena, (size_t)ha.arena_bytes)) {
        fprintf(stderr, "diddykongracing: convert: the two runs' bytes differ (not in a whole word)\n");
        ok = 0;
    }
    free(da);
    free(b);
    if (ok) {                                   /* the pack: the pointers both found */
        ha.nreloc = keep.n / sizeof(PkReloc);
        memcpy(a->p, &ha, sizeof ha);
        a->n = la.reloc;
        bput(a, keep.p, keep.n);
    }
    free(keep.p);
    return ok;
}

/* ---- convert -------------------------------------------------------------------------- */
static uint8_t *read_all(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *p;
    long len;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0 || !(p = (uint8_t *)malloc((size_t)len ? (size_t)len : 1)) || fread(p, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        return NULL;
    }
    fclose(f);
    *n = (size_t)len;
    return p;
}

static int write_all(const char *path, const void *p, size_t n)
{
    FILE *f = fopen(path, "wb");
    int ok;
    if (!f)
        return 0;
    ok = fwrite(p, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (!ok)
        remove(path);
    return ok;
}

static void convert_all(void)
{
    conv_textures();
    conv_models();
    dkr_lift();
    conv_program();
    conv_dsportraits();
    conv_objects();
    conv_tables();
    conv_dsdrive();
    conv_dstracks();
    conv_dsracers();
    conv_dsfilm();
    conv_dstunes();
    conv_sounds();
    conv_check();
}

#ifdef DKR_FIRST_LAUNCH
/* one run's pack made final with the places its pointers have (dkr_pack_sites, in the pack's order): a word that
 * looks like one and is not in the list is a number, and stays. 1 when each of the list is there */
static int pack_known(Buf *a)
{
    PkHead h;
    Layout l;
    Buf keep = {0};
    uint64_t *da, i, j = 0, dat = 0;
    uint32_t r;
    memcpy(&h, a->p, sizeof h);
    l = layout(&h);
    if (!(da = (uint64_t *)calloc(h.nreg ? h.nreg : 1, sizeof *da)))
        die("out of memory");
    for (r = 0; r < h.nreg; r++) {              /* where each region's bytes are in the pack's data */
        PkReg e;
        memcpy(&e, a->p + l.regtab + (uint64_t)r * sizeof e, sizeof e);
        da[r] = dat;
        if (!(e.flags & (RF_SKIP | RF_ZERO)))
            dat += e.size;
    }
    for (i = 0; i < dkr_pack_nsites; i++) {
        PkReloc x;
        uint32_t sec;
        uint64_t off;
        do {
            if (j == h.nreloc) {
                fprintf(stderr, "diddykongracing: convert: pointer %llu of %llu is not in the data\n", (unsigned long long)i,
                        (unsigned long long)dkr_pack_nsites);
                free(da);
                free(keep.p);
                return 0;
            }
            memcpy(&x, a->p + l.reloc + j++ * sizeof x, sizeof x);
        } while (x.site != dkr_pack_sites[i]);
        sec = (uint32_t)(x.site >> 40) & ARENA_SEC;
        off = x.site & 0xFFFFFFFFFFull;
        memset(a->p + (sec == ARENA_SEC ? l.arena + off : l.data + da[sec] + off), 0, 8);
        bput(&keep, &x, sizeof x);
    }
    h.nreloc = dkr_pack_nsites;
    memcpy(a->p, &h, sizeof h);
    a->n = l.reloc;
    bput(a, keep.p, keep.n);
    free(keep.p);
    free(da);
    return 1;
}

/* what the conversion took is given back, so that the game can go on from here */
static void convert_leave(void)
{
    if (s_arena)
        pkos_release(s_arena, ARENA_MAX);
    s_arena = NULL;
    s_top = s_commit = 0;
    free(s_file);
    s_file = NULL;
    s_nfile = s_filecap = 0;
    s_open = 0;
    s_here = 0;
    dkr_converting = 0;
}

uint8_t *dkr_convert_here(const uint8_t *rom, size_t rom_size, const uint8_t *ds, size_t ds_size, size_t *size)
{
    static int once;                            /* (the converters' own variables are as they were only the first time) */
    static Buf pk;
    if (once) {
        fprintf(stderr, "diddykongracing: convert: a second time in one run of the program\n");
        return NULL;
    }
    once = 1;
    s_here = 1;
    if (setjmp(s_stop)) {
        convert_leave();
        return NULL;
    }
    dkr_converting = 1;
    if (!dkr_romdata_use(rom, rom_size))
        dkr_convert_stop();
    ds_use(ds, ds_size);
    arena_open(0);
    reg_build();
    convert_all();
    pack_build(&pk);
    if (!pack_known(&pk))
        dkr_convert_stop();
    convert_leave();
    *size = pk.n;
    return pk.p;
}
#else
/* the second run: the same process again, its arena elsewhere */
static intptr_t start_second(const char *tmp)
{
    char exe[2048], base[32];
    const char *argv[4];
    intptr_t p;
    if (!pkos_exe_path(exe, sizeof exe)) {
        fprintf(stderr, "diddykongracing: convert: cannot find this program's file to run it a second time\n");
        return 0;
    }
    snprintf(base, sizeof base, "%llX", (unsigned long long)(uintptr_t)s_arena);
    pkos_setenv("DKR_CONVERT_AVOID", base);
    argv[0] = exe;
    argv[1] = "--convert-pass2";
    argv[2] = tmp;
    argv[3] = NULL;
    p = pkos_spawn(exe, argv);
    pkos_setenv("DKR_CONVERT_AVOID", NULL);
    if (!p)
        fprintf(stderr, "diddykongracing: convert: cannot start %s a second time\n", exe);
    return p;
}

int dkr_convert(const char *out, int pass2)
{
    char path[1200], tmp[1300];
    Buf pk = {0};
    intptr_t second = 0;
    int st;
    if (pass2) {
        const char *avoid = getenv("DKR_CONVERT_AVOID");
        uintptr_t a = avoid ? (uintptr_t)strtoull(avoid, NULL, 16) : 0;
        snprintf(path, sizeof path, "%s", out);
        dkr_converting = 1;
        (void)malloc(((size_t)1 << 21) + 4096 * ((size_t)(a >> 12) % 61));   /* the heap elsewhere too */
        arena_open(a ? a + ((uintptr_t)1 << 36) : 0);
        if ((uintptr_t)s_arena == a)
            arena_open(0);                      /* (the first one is held, so this is another) */
        if ((uintptr_t)s_arena == a)
            die("convert: the second run's arena is where the first's is");
    } else {
        if (pkos_is_dir(out))
            snprintf(path, sizeof path, "%s/%s", out, DKR_PACK_NAME);
        else
            snprintf(path, sizeof path, "%s", out);
        snprintf(tmp, sizeof tmp, "%s.pass2", path);
        dkr_converting = 1;
        arena_open(0);
    }
    if (!dkr_romdata_load())
        return 1;
    reg_build();
    if (!pass2 && !(second = start_second(tmp)))
        return 1;
    convert_all();
    pack_build(&pk);
    if (pass2) {                                /* for the first run: the pack, and where its arena was */
        uint64_t base = (uint64_t)(uintptr_t)s_arena;
        bput(&pk, &base, sizeof base);
        return write_all(path, pk.p, pk.n) ? 0 : (fprintf(stderr, "diddykongracing: cannot write %s\n", path), 1);
    }
    st = pkos_wait(second);
    {
        size_t bn = 0;
        uint8_t *b = st == 0 ? read_all(tmp, &bn) : NULL;
        uint64_t base = 0;
        remove(tmp);
        if (st != 0 || !b || bn < sizeof base) {
            fprintf(stderr, "diddykongracing: convert: the second run failed (%d)\n", st);
            return 1;
        }
        bn -= sizeof base;
        memcpy(&base, b + bn, sizeof base);
        if (base == (uint64_t)(uintptr_t)s_arena) {
            fprintf(stderr, "diddykongracing: convert: the second run's arena was where the first's was; pointers cannot be told apart\n");
            return 1;
        }
        if (!pack_merge(&pk, b, bn)) {
            fprintf(stderr, "diddykongracing: convert: the data is not the same in two runs; not written\n");
            return 1;
        }
        free(b);
    }
    if (!write_all(path, pk.p, pk.n)) {
        fprintf(stderr, "diddykongracing: cannot write %s\n", path);
        return 1;
    }
    {
        PkHead h;
        memcpy(&h, pk.p, sizeof h);
        fprintf(stderr, "diddykongracing: %s: %zu bytes (%u regions, %u files, arena %llu bytes, %llu pointers)\n", path, pk.n, h.nreg,
                h.nfile, (unsigned long long)h.arena_bytes, (unsigned long long)h.nreloc);
    }
    return 0;
}
#endif

/* ---- play ----------------------------------------------------------------------------- */
static int start_cmp(const void *a, const void *b)
{
    uint64_t x = s_file[*(const uint32_t *)a].start, y = s_file[*(const uint32_t *)b].start;
    return x < y ? -1 : x > y;
}

#ifdef DKR_PACK_EMBED
extern const uint8_t dkr_pack_blob[], dkr_pack_blob_end[];
#endif
#ifdef DKR_FIRST_LAUNCH
static uint8_t *s_given;                        /* the pack setup/setup.c has read */
static size_t s_given_n;
void dkr_pack_give(uint8_t *p, size_t n) { s_given = p; s_given_n = n; }
#endif

int dkr_pack_load(void)
{
    const uint8_t *p = NULL;
    uint8_t *own = NULL;
    size_t n = 0;
    PkHead h;
    Layout l;
    const char *e = getenv(DKR_PACK_ENV);
    char path[1100];
    uint32_t i, at_file = 0, moves = 0;
    uint32_t *order = NULL;                     /* the files as they lie in the arena */
    uint64_t k, dat = 0;
    if (e)
        snprintf(path, sizeof path, "%s", e);
    else
#ifdef DKR_PACK_EMBED
        path[0] = 0;
#else
        snprintf(path, sizeof path, "%s/%s", host_resource_dir(), DKR_PACK_NAME);
#endif
#ifdef DKR_FIRST_LAUNCH
    if (!e && s_given) {
        p = own = s_given;
        n = s_given_n;
        s_given = NULL;
        path[0] = 0;
    }
#endif
#if defined(__ANDROID__) && !defined(DKR_PACK_EMBED)
    if (!e && !p && (p = (const uint8_t *)host_asset(DKR_PACK_NAME, &n)) != NULL)
        path[0] = 0;                            /* (in the app's package: the Builder's) */
#endif
    if (path[0]) {
        if (!(own = read_all(path, &n))) {
            fprintf(stderr, "diddykongracing: no game data at %s\n", path);
            return 0;
        }
        p = own;
    }
#ifdef DKR_PACK_EMBED
    else {
        p = dkr_pack_blob;
        n = (size_t)(dkr_pack_blob_end - dkr_pack_blob);
    }
#endif
    if (n < sizeof h) {
        fprintf(stderr, "diddykongracing: the game's data is not a pack\n");
        goto bad;
    }
    memcpy(&h, p, sizeof h);
    if (memcmp(h.magic, PK_MAGIC, 8) || h.version != PK_VERSION || h.ptrsize != sizeof(void *)) {
        fprintf(stderr, "diddykongracing: %s is not this game's data\n", path[0] ? path : "the game's data");
        goto bad;
    }
    reg_build();
    if (h.hash != dkr_layout_hash || h.nreg != s_nreg || h.nfn != (uint32_t)dkr_nfns) {
        fprintf(stderr, "diddykongracing: %s was made for another build of the game; build the game again\n", path[0] ? path : "the game's data");
        goto bad;
    }
    l = layout(&h);
    if (l.end != n) {
        fprintf(stderr, "diddykongracing: the game's data is damaged (%zu bytes, expected %llu)\n", n, (unsigned long long)l.end);
        goto bad;
    }
    /* the objects */
    for (i = 0; i < s_nreg; i++) {
        PkReg r;
        memcpy(&r, p + l.regtab + (uint64_t)i * sizeof r, sizeof r);
        if (r.size != s_reg[i].size)
            goto damaged;
        if (r.flags & RF_SKIP)
            continue;
        if (r.flags & RF_ZERO) {
            memset(s_reg[i].nat, 0, (size_t)r.size);
        } else {
            if (dat + r.size > h.data_bytes)
                goto damaged;
            memcpy(s_reg[i].nat, p + l.data + dat, (size_t)r.size);
            dat += r.size;
        }
    }
    /* the arena */
    free(s_arena);
    s_arena = NULL;
    s_arena_n = (size_t)h.arena_bytes;
    s_arena = (uint8_t *)malloc(s_arena_n ? s_arena_n : 16);
    if (!s_arena || ((uintptr_t)s_arena & 15)) {
        fprintf(stderr, "diddykongracing: out of memory for the game's data\n");
        goto bad;
    }
    memcpy(s_arena, p + l.arena, s_arena_n);
    /* the files */
    free(s_file);
    s_nfile = h.nfile;
    s_file = (File *)calloc(s_nfile ? s_nfile : 1, sizeof *s_file);
    if (!s_file)
        goto damaged;
    for (i = 0; i < s_nfile; i++) {
        PkFile f;
        memcpy(&f, p + l.filetab + (uint64_t)i * sizeof f, sizeof f);
        if (f.start > f.end || f.end > s_arena_n || (f.hasroot && (f.root < f.start || f.root >= f.end)) ||
            (i > 0 && f.id <= s_file[i - 1].id))
            goto damaged;
        s_file[i].id = f.id;
        s_file[i].hasroot = f.hasroot;
        s_file[i].start = f.start;
        s_file[i].end = f.end;
        s_file[i].root = f.root;
    }
    order = (uint32_t *)malloc((s_nfile ? s_nfile : 1) * sizeof *order);
    free(s_move);
    s_move = (Move *)malloc((h.nreloc ? (size_t)h.nreloc : 1) * sizeof *s_move);
    if (!order || !s_move) {
        fprintf(stderr, "diddykongracing: out of memory for the game's data\n");
        goto bad;
    }
    for (i = 0; i < s_nfile; i++)
        order[i] = i;
    qsort(order, s_nfile, sizeof *order, start_cmp);
    /* the pointers (the arena's by their place) */
    for (k = 0; k < h.nreloc; k++) {
        PkReloc r;
        uint32_t sec, kind;
        uint64_t off, size;
        uint8_t *at;
        void *v;
        memcpy(&r, p + l.reloc + k * sizeof r, sizeof r);
        sec = (uint32_t)(r.site >> 40) & ARENA_SEC;
        kind = (uint32_t)(r.site >> 62);
        off = r.site & 0xFFFFFFFFFFull;
        if (sec == ARENA_SEC) {
            at = s_arena;
            size = s_arena_n;
        } else if (sec < s_nreg) {
            at = s_reg[sec].nat;
            size = s_reg[sec].size;
        } else {
            goto damaged;
        }
        if (off + 8 > size)
            goto damaged;
        if (kind == K_ARENA && r.toff <= s_arena_n)
            v = s_arena + r.toff;
        else if (kind == K_OBJ && r.tidx < s_nreg && r.toff <= s_reg[r.tidx].size)
            v = s_reg[r.tidx].nat + r.toff;
        else if (kind == K_FN && r.tidx < (uint32_t)dkr_nfns)
            v = dkr_fns[r.tidx].fn;
        else
            goto damaged;
        memcpy(at + off, &v, sizeof v);
        if (sec == ARENA_SEC && kind == K_ARENA) {      /* one of a file into itself: packCopy moves it */
            File *f;
            while (at_file < s_nfile && s_file[order[at_file]].end <= off)
                at_file++;
            f = at_file < s_nfile ? &s_file[order[at_file]] : NULL;
            if (f && off >= f->start && r.toff >= f->start && r.toff < f->end) {
                if (f->nmoves == 0)
                    f->moves = moves;
                if (moves != f->moves + f->nmoves)
                    goto damaged;
                s_move[moves].at = (uint32_t)(off - f->start);
                s_move[moves].to = (uint32_t)(r.toff - f->start);
                f->nmoves++;
                moves++;
            }
        }
    }
    free(order);
    free(own);
    return 1;
damaged:
    fprintf(stderr, "diddykongracing: the game's data is damaged\n");
bad:
    free(order);
    free(own);
    return 0;
}
