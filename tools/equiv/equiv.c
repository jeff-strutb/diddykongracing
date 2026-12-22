/* equiv.c: runs a ROM function and our compiled C from the same made-up machine states and compares
 * what they leave behind.
 *
 *   equiv JOB
 *
 * Both sides see the same memory: the ROM image where the ROM has one, and everywhere else values made
 * up the first time an address is read, the same for both. A value used as an address, or as a float,
 * without being one is made one and the run starts again, so structures and floats grow where the code
 * looks for them. At each branch whose other side has not been seen the value that decided it is traced
 * back to the memory or the argument it came from, and a run is queued where it decides otherwise.
 *
 * Two ways of handling calls: in "alone" runs a called game function is not run; its arguments are
 * compared, its result and some of the memory it could have changed are made up. In "deep" runs the
 * ROM's own code of the called function runs, on both sides.
 *
 * Compared: every word of memory outside the stack that either side wrote, the calls and their
 * arguments, the writes to hardware registers in order, and the return registers callers read.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

#define SP0 0x807F0000u
#define STACK_LO (SP0 - 0x20000)
#define STACK_HI SP0
#define MAGIC_RA 0x8FFFFFF0u
#define OURS_CODE 0x8F000000u
#define OURS_DATA 0x8F800000u
#define HEAP 0x80200000u
#define MAXOV 256
#define MAXCALLS 4096

/* ---- the job ---- */
static u32 rom_base, rom_end, data_lo, data_hi;
static u8 *rom_img;
static u8 *variable;                    /* for each word of .data: the game writes it somewhere */
static u32 fn_addr, fn_words, our_entry, our_words, our_dsize, ret_mask;
static u32 *our_code;
static u8 *our_data;
typedef struct { u32 addr, flags, live, nstack; u8 width[8]; } Fn;   /* flags 1: library, not run; 2: always run;
                                                                    4: writes a message at a1; 256 * (1 + n): prints, by the format in argument n;
                                                                    16: library, but run when given a stack address */
static Fn *fns;
static u32 nfns, max_runs, verbose, nconst;
static u32 *consts;

static Fn *fn_at(u32 a) {
    u32 lo = 0, hi = nfns;
    while (lo < hi) {
        u32 m = (lo + hi) / 2;
        if (fns[m].addr < a) lo = m + 1; else hi = m;
    }
    return lo < nfns && fns[lo].addr == a ? &fns[lo] : NULL;
}

static u64 mix(u64 x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ x >> 27) * 0x94D049BB133111EBull;
    return x ^ x >> 31;
}

/* ---- where a value came from ---- */
enum { NONE, LIN, AND, CMP, SCALED, DERIVED, FLT };
typedef struct { u64 key; s32 k; u32 other; s32 add; u8 kind, side; } Sh;   /* AND: (origin & k) + add, other the whole value */
static const Sh S0;

/* a key names an origin: what kind, its address or number, its width */
#define KEY(kind, a, w) ((u64) (kind) << 60 | (u64) (w) << 56 | (u64) (a))
enum { K_MEM = 1, K_ARG, K_RET, K_MEMC, K_CODE };          /* K_CODE: an instruction of a function that is called, in given states */

typedef struct { u64 key; u32 val; } Ov;
typedef struct { Ov o[MAXOV]; int n; u64 seed; u8 deep; } Plan;
static Plan plan;

static int ov_find(u64 key) {
    for (int i = 0; i < plan.n; i++) if (plan.o[i].key == key) return i;
    return -1;
}
static int ov_set(Plan *p, u64 key, u32 v) {
    for (int i = 0; i < p->n; i++) if (p->o[i].key == key) { if (p->o[i].val == v) return 0; p->o[i].val = v; return 1; }
    if (p->n >= MAXOV) return 0;
    p->o[p->n].key = key; p->o[p->n++].val = v;
    return 1;
}

static u32 f2w(float f) { u32 w; memcpy(&w, &f, 4); return w; }
static float w2f(u32 w) { float f; memcpy(&f, &w, 4); return f; }

static int addrlike(u32 a) { return a >= 0x80000000u && a < 0x80800000u; }

static int is_stack(u32 a) { return a >= STACK_LO && a < STACK_HI; }

static u32 gen_ptr(u64 key) {
    return HEAP + (u32) (mix(key ^ plan.seed * 77 ^ 0x5555) % 0x1F0) * 0x1000 + 0x100;
}
static u32 gen_int(u64 key, int bits) {
    u64 h = mix(key ^ plan.seed * 0x1234567);
    u32 v, r = h % 100;
    h >>= 8;
    if (r < 45) v = h % 4;
    else if (r < 55) v = -1;
    else if (r < 70) v = h % 32;
    else if (r < 80) v = h % 256;
    else if (r < 90 && nconst) v = consts[(h >> 8) % nconst] + (s32) (h % 3) - 1;
    else if (r < 95) v = -(s32) (h % 300);
    else v = (u32) h;
    if (bits == 8) v &= 0xff; else if (bits == 16) v &= 0xffff;
    return v;
}
static u32 gen_float(u64 key) {
    static const float t[] = { 0, 1, -1, 0.5f, 2, 10, -10, 100, -100, 1000 };
    u64 h = mix(key ^ plan.seed * 0x7654321);
    if (h % 3 == 0) return f2w(t[(h >> 8) % 10]);
    return f2w((float) ((s32) ((h >> 8) % 20001) - 10000) / (float) (1 << (h >> 40) % 11));
}

/* ---- memory: the made-up start, shared by both sides, and what each side has made of it ---- */
typedef struct { u32 cur; s32 epoch; u32 wpc; u8 valid, written; Sh sh; } Side;
typedef struct { u32 addr, init; u8 iknown, lane[4]; Side s[2]; } Cell;
#define HBITS 18
#define HSIZE (1 << HBITS)
static Cell *cells; static u32 *used, nused;
static int overflow;

static void mem_new(void) { cells = calloc(HSIZE, sizeof(Cell)); used = malloc(HSIZE * 4); nused = 0; }
static void mem_clear(void) {
    for (u32 i = 0; i < nused; i++) memset(&cells[used[i]], 0, sizeof(Cell));
    nused = 0;
}
static u32 img_word(const u8 *p) { return (u32) p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static Cell *cell(u32 a) {
    u32 h = (u32) (mix(a & ~3u) >> 13) & (HSIZE - 1), w; Cell *c;
    a &= ~3u;
    while (cells[h].addr) {
        if (cells[h].addr == (a | 1)) return &cells[h];
        h = (h + 1) & (HSIZE - 1);
    }
    c = &cells[h];
    if (nused > HSIZE / 2) { overflow = 1; return c; }
    used[nused++] = h;
    c->addr = a | 1;
    if (a >= rom_base && a < rom_end) {
        w = img_word(rom_img + (a - rom_base));
        /* some runs make up the program's own variables too, but never its addresses or its constant tables */
        if (!(plan.seed % 3 == 2 && a >= data_lo && a < data_hi && variable[(a - data_lo) / 4]) || addrlike(w)) { c->init = w; c->iknown = 15; }
    } else if (a >= OURS_DATA && a + 3 < OURS_DATA + our_dsize) {
        c->init = img_word(our_data + (a - OURS_DATA));
        c->iknown = 15;
    }
    return c;
}

/* ---- the machine ---- */
extern Sh losh;
static u64 g[32]; static u64 hi, lo; static u32 f[32]; static u32 fcsr; static u32 cop0[32];
static Sh gs[32], fs[32], fccs; static u8 fccop;
static u32 pc; static int ncalls; static long steps, limit; static int depth;
static int is_rom; static int stopped; /* 1 done, 2 limit, 3 trap, 4 restart, 5 diverged */
static u8 *cover; static u8 *dirs; static u16 *tries;
static u8 dirty;                        /* argument registers written since the last call */
static u32 hwcount;
static u32 frame_top;                   /* end of the arguments the caller put on the stack */
static int listed;                      /* the states are given */
static int recoded;                     /* and one of them changes an instruction of a function that is called */
static int crooked[2];                  /* loads and stores off their alignment */

typedef struct { u32 target, args[8], n, stack[8]; u8 mask, live; u32 pc; } Call;
static Call *calls[2]; static int ncall[2];
typedef struct { u32 a, v, pc; } Hw;
static Hw *hw[2]; static int nhw[2];
static char diverged[512];

static int is_hw(u32 a) { return a >= 0xA4000000 && a < 0xA5000000; }    /* the only way the program reaches it */

static void fix(u64 key, u32 val) {
    if (is_rom && key && ov_set(&plan, key, val)) stopped = 4;
}

static u32 made(u64 key, int width) {
    int i = ov_find(key);
    if (i >= 0) return width == 1 ? plan.o[i].val & 0xff : width == 2 ? plan.o[i].val & 0xffff : plan.o[i].val;
    return gen_int(key, width * 8);
}

static const u32 bytemask[16] = { 0, 0xff000000, 0xff0000, 0xffff0000, 0xff00, 0xff00ff00, 0xffff00, 0xffffff00,
    0xff, 0xff0000ff, 0xff00ff, 0xffff00ff, 0xffff, 0xff00ffff, 0xffffff, 0xffffffff };

/* The made-up effect of calls from+1 to to on the bytes of a word: some change, addresses never.
 * It depends on nothing but the address and the number of the call, so both sides see the same. */
static u32 aged(Cell *c, u32 v, int bytes, int from, int to, Sh *sh) {
    u32 a = c->addr & ~3u;
    if (plan.deep || !(plan.seed & 1) || from >= to || is_stack(a) || (a >= SP0 && a < SP0 + 0x100)) return v;
    if (!c->lane[0] && !c->lane[1] && !c->lane[2] && !c->lane[3]) return v;
    for (int k = from + 1; k <= to; k++) {
        u32 h = (u32) mix(((u64) a << 20) ^ k ^ plan.seed * 31);
        if (h % 5) continue;
        if (c->lane[0] == 4) {
            u32 e = v >> 23 & 0xff; u64 key; int i;
            if (bytes != 15 || addrlike(v)) continue;
            key = KEY(K_MEMC, (u64) (a & 0x0FFFFFFF) | (u64) (k & 0xfff) << 28, 4);
            i = ov_find(key);
            v = i >= 0 ? plan.o[i].val : e > 100 && e < 160 ? gen_float(key) : gen_int(key, 32);
            if (sh) { *sh = S0; sh->key = key; sh->kind = LIN; }
            continue;
        }
        for (int b = 0; b < 4; b++) if (bytes >> b & 1) {
            if (c->lane[b] == 1) v ^= (h >> 8 >> b & 1) << (24 - 8 * b);
            else if (c->lane[b] == 2 && (b & 1)) v ^= (h >> 8 >> b & 3) << (24 - 8 * b);
        }
    }
    return v;
}

/* makes the bytes in need known to this side, and brings the word up to the present call */
static void look(Cell *c, int need, int width, int asfloat) {
    Side *s = &c->s[!is_rom]; u32 a = c->addr & ~3u; int miss = need & ~s->valid, unk;
    if (miss && is_stack(a)) { s->cur &= ~bytemask[miss]; s->valid |= miss; miss = 0; }
    unk = miss & ~c->iknown;
    if (unk) {
        if (width == 4 && !c->iknown) {
            u64 key = KEY(K_MEM, a, 4); int i = ov_find(key);
            c->init = i >= 0 ? plan.o[i].val : asfloat ? gen_float(key) : gen_int(key, 32);
            c->iknown = 15; memset(c->lane, 4, 4);
        } else if (width == 2 && unk == need) {
            int off = need & 1 ? 0 : 2;
            c->init = (c->init & ~bytemask[need]) | made(KEY(K_MEM, a + off, 2), 2) << (16 - 8 * off);
            c->iknown |= need; c->lane[off] = c->lane[off + 1] = 2;
        } else for (int b = 0; b < 4; b++) if (unk >> b & 1) {
            c->init = (c->init & ~bytemask[1 << b]) | made(KEY(K_MEM, a + b, 1), 1) << (24 - 8 * b);
            c->iknown |= 1 << b; c->lane[b] = 1;
        }
    }
    if (miss) {
        Sh sh = S0; u32 v;
        if (c->lane[0] == 4) {
            sh.key = KEY(K_MEM, a, 4); sh.kind = LIN;
            v = aged(c, c->init, 15, 0, s->epoch, &sh);
            if (s->valid == 0) s->sh = sh;
            miss = 15 & ~s->valid;
        } else v = aged(c, c->init, miss, 0, s->epoch, NULL);
        s->cur = (s->cur & ~bytemask[miss]) | (v & bytemask[miss]);
        s->valid |= miss;
    }
    if (s->epoch < ncalls) { s->cur = aged(c, s->cur, s->valid, s->epoch, ncalls, &s->sh); s->epoch = ncalls; }
}

/* the most a variable can hold, by the code that sets it; a run where the ROM finds more says nothing */
static u32 nmost; static struct { u32 addr, most; } most[64];

static u32 load(u32 a, int width, Sh *sh, int asfloat) {
    u32 v; Cell *c; Side *s; int off = a & 3, need;
    *sh = S0;
    if (a & (width - 1)) crooked[!is_rom]++;
    if (is_hw(a)) {
        hwcount++;
        return (u32) mix(KEY(9, a, width) ^ hwcount * 0x10001 ^ plan.seed);
    }
    if (width == 4) off = 0; else if (width == 2) off &= 2;
    c = cell(a); s = &c->s[!is_rom];
    need = width == 4 ? 15 : width == 2 ? 3 << off : 1 << off;
    look(c, need, width, asfloat);
    if (is_rom && width == 4) for (u32 i = 0; i < nmost; i++) if (most[i].addr == a && s->cur > most[i].most) stopped = 6;
    if (width == 4) { *sh = s->sh; return s->cur; }
    /* half of a stack address read as a number: made-up objects that overlap; frames of different size
     * give different numbers */
    if (is_rom && s->written == 15 && is_stack(s->cur)) stopped = 6;
    v = width == 2 ? s->cur >> (16 - 8 * off) & 0xffff : s->cur >> (24 - 8 * off) & 0xff;
    if (!(s->written & need) && c->lane[off] == width) { sh->key = KEY(K_MEM, (a & ~3u) + off, width); sh->kind = LIN; }
    else if (s->sh.kind == LIN && off == 4 - width) *sh = s->sh;
    return v;
}

static void store(u32 a, u32 v, int width, Sh sh) {
    Cell *c; Side *s; int off = a & 3, need;
    if (a & (width - 1)) crooked[!is_rom]++;
    if (is_hw(a)) {
        int k = !is_rom;
        if (nhw[k] < MAXCALLS) { hw[k][nhw[k]].a = a; hw[k][nhw[k]].v = v; hw[k][nhw[k]++].pc = pc; }
        return;
    }
    /* The ROM's own code writes past its frame, over its caller's: a count or an index no real caller
     * gives. What it spoils depends on the layout of the frame, so the run says nothing. Only the ROM's
     * side is excused: ours doing it alone is a difference. */
    if (is_rom && a >= frame_top && a < SP0 + 0x10000) { stopped = 6; return; }
    if (width == 4) off = 0; else if (width == 2) off &= 2;
    c = cell(a); s = &c->s[!is_rom];
    if (width == 4) need = 15;
    else if (width == 2) { v = (v & 0xffff) << (16 - 8 * off); need = 3 << off; }
    else { v = (v & 0xff) << (24 - 8 * off); need = 1 << off; }
    if (width != 4) look(c, 0, width, 0);
    s->epoch = ncalls;
    s->cur = (s->cur & ~bytemask[need]) | (v & bytemask[need]);
    s->valid |= need; s->written |= need;
    s->wpc = pc;
    s->sh = width == 4 ? sh : S0;
}

/* A frame is given back: what it held is nobody's any more. Code that reads a variable it never set
 * would find there what earlier calls left, which no two compilations share: it finds 0 instead. */
static void popped(u32 from, u32 to) {
    if (!is_stack(from) || to > SP0 || to - from > 0x4000) return;
    for (u32 a = from & ~3u; a < to; a += 4) {
        u32 h = (u32) (mix(a) >> 13) & (HSIZE - 1);
        while (cells[h].addr && cells[h].addr != (a | 1)) h = (h + 1) & (HSIZE - 1);
        if (cells[h].addr) { Side *s = &cells[h].s[!is_rom]; s->valid = s->written = 0; s->cur = 0; s->sh = S0; }
    }
}

/* a word's value for one side at the end */
static u32 final_word(Cell *c, int rom_side) {
    int keep = is_rom; u32 v;
    is_rom = rom_side; look(c, 15, 1, 0); v = c->s[!rom_side].cur; is_rom = keep;
    return v;
}

#define SX(x) ((u64) (s64) (s32) (x))

static void seth(int r, u32 v, Sh s) { if (r) { g[r] = SX(v); gs[r] = s; if (r >= 4 && r <= 7) dirty |= 1 << (r - 4); } }

static Sh derived(Sh a, Sh b) {
    Sh s = S0;
    if (a.key && a.kind != CMP) { s.key = a.key; s.kind = DERIVED; }
    else if (b.key && b.kind != CMP) { s.key = b.key; s.kind = DERIVED; }
    return s;
}

/* A made-up value is used as an address: make it one */
static u32 address(int rs, s32 imm) {
    u32 b = (u32) g[rs], a = b + imm; Sh s = gs[rs];
    /* the program names its hardware registers; a made-up value that falls among them is no address */
    if (is_rom && is_hw(a) && s.key) { stopped = 6; return a; }
    if (addrlike(b) || is_hw(b) || !s.key || is_stack(b) || (b >= OURS_CODE && b < MAGIC_RA)) return a;
    if (s.kind == LIN && ((s.key >> 56) & 15) == 4) {
        u32 p = gen_ptr(s.key);
        fix(s.key, p);
    }
    return a;
}

/* ---- queued runs ---- */
static Plan *queue; static int qh, qt; static int qcap = 4000;
static void propose(u32 at, int want, u64 key, u32 val) {
    Plan *p;
    if (!is_rom || !key || qt >= qcap || tries[2 * at + want] > 40) return;
    if (dirs[at] >> want & 1) return;
    p = &queue[qt];
    memcpy(p, &plan, sizeof(Plan));
    if (!ov_set(p, key, val)) return;
    tries[2 * at + want]++;
    qt++;
}
static void solve_int(u32 at, int want, Sh s, u32 cur, u32 target, int eq) {
    /* the value (origin + k) should become target (eq) or something else (!eq) */
    u64 h = mix(steps ^ plan.seed ^ qt * 977);
    if (s.kind == LIN) {
        if (eq) propose(at, want, s.key, target - s.k);
        else { propose(at, want, s.key, cur - s.k + 1); propose(at, want, s.key, cur - s.k - 1); }
    } else if (s.kind == AND) {
        u32 m = (u32) s.k, full = s.other;
        target -= s.add;
        if (eq) propose(at, want, s.key, (full & ~m) | (target & m));
        else {
            u32 bits[32]; int n = 0;
            for (int i = 0; i < 32; i++) if (m >> i & 1) bits[n++] = 1u << i;
            if (n) { propose(at, want, s.key, full ^ bits[h % n]); propose(at, want, s.key, full ^ bits[0]); }
        }
    } else if (s.kind == DERIVED || s.kind == SCALED) {
        propose(at, want, s.key, gen_int(h, 32));
        propose(at, want, s.key, h >> 8 & 7);
        if (((s.key >> 56) & 15) == 4) propose(at, want, s.key, gen_float(h));
    }
}
static void solve_branch(u32 at, int taken, int kind, Sh a, u32 va, Sh b, u32 vb) {
    /* kind 0: beq, 1: bne, 2: blez 3: bgtz 4: bltz 5: bgez */
    int want = !taken;
    dirs[at] |= 0;
    if (dirs[at] >> want & 1) return;
    if (kind <= 1) {
        int eq = (kind == 0) == want;
        if (a.kind == CMP && vb == 0) {
            int lt = !eq;                       /* the compare should come out true */
            if (a.side == 0) propose(at, want, a.key, (lt ? a.other - 1 : a.other) - a.k), propose(at, want, a.key, (lt ? a.other - 100 : a.other + 100) - a.k);
            else propose(at, want, a.key, (lt ? a.other + 1 : a.other) - a.k), propose(at, want, a.key, (lt ? a.other + 100 : a.other - 100) - a.k);
            return;
        }
        if (a.key) solve_int(at, want, a, va, vb, eq);
        if (b.key) solve_int(at, want, b, vb, va, eq);
    } else {
        static const s32 yes[4][2] = { { 0, -5 }, { 1, 50 }, { -1, -50 }, { 0, 5 } };
        static const s32 no[4][2] = { { 1, 50 }, { 0, -5 }, { 0, 5 }, { -1, -50 } };
        const s32 *t = want ? yes[kind - 2] : no[kind - 2];
        solve_int(at, want, a, va, t[0], 1);
        solve_int(at, want, a, va, t[1], 1);
    }
}
static void solve_float(u32 at, int taken, int branch_on) {
    int want = !taken; float o, t[4]; int n = 0;
    if ((dirs[at] >> want & 1) || !fccs.key) return;
    o = w2f(fccs.other);
    if (o != o || isinf(o)) o = 0;
    t[n++] = o; t[n++] = o + 1 + fabsf(o) / 2; t[n++] = o - 1 - fabsf(o) / 2;
    if (fccs.kind == DERIVED) { u64 h = mix(steps + qt); t[n++] = w2f(gen_float(h)); t[0] = w2f(gen_float(h + 1)); }
    for (int i = 0; i < n; i++) propose(at, want, fccs.key, f2w(t[i]));
}

/* ---- calls ---- */
static u32 our_str(u32 a, u8 *out, int n) {
    for (int i = 0; i < n; i++) {
        u32 x = a + i;
        if (x >= OURS_DATA && x < OURS_DATA + our_dsize) out[i] = our_data[x - OURS_DATA];
        else if (x >= rom_base && x < rom_end) out[i] = rom_img[x - rom_base];
        else out[i] = 0;
    }
    return 0;
}
static int same_value(u32 r, u32 o) {
    if (r == o) return 1;
    if (is_stack(r) && is_stack(o)) return 1;
    if (o >= OURS_DATA && o < OURS_DATA + our_dsize && r >= rom_base && r < rom_end) {
        u8 a[256], b[256];
        our_str(r, a, 256); our_str(o, b, 256);
        for (int i = 0; i < 256; i++) { if (a[i] != b[i]) return i >= 16 && 0; if (!a[i]) return 1; }
        return 1;
    }
    if ((r & 0x7FFFFFFF) == 0x7FC00000 && (o & 0x7FFFFFFF) == 0x7FC00000) return 1;      /* not a number, by either order */
    return 0;
}
static int narrow_same(u32 r, u32 o, int w) {
    if (w == 1) return (r & 0xff) == (o & 0xff);
    if (w == 2) return (r & 0xffff) == (o & 0xffff);
    return same_value(r, o);
}

/* How many argument words a print call has, by its format; 0 when the format cannot be read */
static int printed(int idx) {
    u8 t[256]; u32 p = (u32) g[4 + idx]; int n = idx + 1;
    if (!(p >= rom_base && p < rom_end) && !(p >= OURS_DATA && p < OURS_DATA + our_dsize)) return 0;
    our_str(p, t, 256);
    t[255] = 0;
    for (int i = 0; t[i]; i++) if (t[i] == '%') {
        int l = 0;
        for (i++; t[i] && !strchr("%cdiouxXpsfeEgGn", t[i]); i++) { if (t[i] == '*') n++; if (t[i] == 'l') l++; }
        if (!t[i]) break;
        if (t[i] == '%') continue;
        if (strchr("feEgG", t[i]) || l > 1) n = (n + 1 & ~1) + 2; else n++;
    }
    return n;
}

static int do_call(u32 target, u32 ret) {
    /* 1: go on in the called code, 0: it was made up */
    Fn *fn = fn_at(target);
    int s = !is_rom, run, i, stackarg = 0;
    u32 live = fn ? fn->live : dirty, nstack = fn ? fn->nstack : 0;
    if (fn && fn->flags >> 8) {
        int idx = (fn->flags >> 8) - 1, n = printed(idx);
        if (!n) n = idx + 1;
        live = (1 << (n > 4 ? 4 : n)) - 1;
        nstack = n > 4 ? (n > 12 ? 8 : n - 4) : 0;
    }
    for (i = 0; i < 4; i++) if ((live >> i & 1) && is_stack((u32) g[4 + i])) stackarg = 1;
    if (!fn) run = 0;
    else if (fn->flags & 2) run = 1;
    else if (fn->flags & 1) run = stackarg && (fn->flags & 16);     /* what the caller built on the stack must be read */
    else if (plan.deep) run = depth < 5 || stackarg;
    else run = stackarg;
    if (run) { depth++; return 1; }
    if (ncall[s] >= MAXCALLS) { stopped = 2; return 0; }
    {
        Call *c = &calls[s][ncall[s]];
        memset(c, 0, sizeof *c);
        c->target = target; c->live = live; c->pc = ret - 8;
        for (i = 0; i < 4; i++) c->args[i] = (u32) g[4 + i];
        c->args[4] = f[12]; c->args[5] = f[13]; c->args[6] = f[14]; c->args[7] = f[15];
        for (i = 0; i < (int) nstack && i < 8; i++) { Sh x; c->stack[i] = load((u32) g[29] + 16 + 4 * i, 4, &x, 0); }
        c->n = nstack < 8 ? nstack : 8;
        if (!is_rom) {
            Call *r = &calls[0][ncall[1]];
            if (ncall[1] >= ncall[0] || r->target != target) {
                snprintf(diverged, sizeof diverged, "call %d: rom calls %08X (at %08X), ours calls %08X (at +%X)", ncall[1],
                         ncall[1] < ncall[0] ? r->target : 0, ncall[1] < ncall[0] ? r->pc : 0, target, c->pc - OURS_CODE);
                stopped = 5; return 0;
            }
            for (i = 0; i < 8; i++) if (r->live >> i & 1) if (!narrow_same(r->args[i], c->args[i], fn ? fn->width[i] : 0)) {
                snprintf(diverged, sizeof diverged, "call %d to %08X (at %08X, ours +%X): argument %s is %08X, ours %08X", ncall[1], target, r->pc, c->pc - OURS_CODE,
                         (const char *[]) { "a0", "a1", "a2", "a3", "f12", "f13", "f14", "f15" }[i], r->args[i], c->args[i]);
                stopped = 5; return 0;
            }
            for (i = 0; i < (int) c->n; i++) if (!same_value(r->stack[i], c->stack[i])) {
                snprintf(diverged, sizeof diverged, "call %d to %08X (at %08X, ours +%X): stack argument %d is %08X, ours %08X", ncall[1], target, r->pc, c->pc - OURS_CODE, i, r->stack[i], c->stack[i]);
                stopped = 5; return 0;
            }
        }
    }
    ncall[s]++;
    ncalls++;
    {
        u64 k = KEY(K_RET, ncalls, 4), kf = KEY(K_RET, 0x10000 + ncalls, 4);
        Sh x = S0; int o;
        x.key = k; x.kind = LIN;
        o = ov_find(k);
        g[2] = SX(o >= 0 ? plan.o[o].val : gen_int(k, 32)); gs[2] = x;
        g[3] = SX(gen_int(k + 7, 32)); gs[3] = S0;
        o = ov_find(kf);
        f[0] = o >= 0 ? plan.o[o].val : gen_float(kf); x.key = kf; fs[0] = x;
        f[1] = gen_float(kf + 3); fs[1] = S0;
        for (i = 4; i < 16; i++) { g[i] = SX(0x5A000000 + i); gs[i] = S0; }
        g[24] = g[25] = SX(0x5A0000FF); gs[24] = gs[25] = S0;
        for (i = 2; i < 20; i++) { f[i] = 0x5B000000 + i; fs[i] = S0; }
        /* a queue's message lands where the caller said */
        if (listed && target == 0x8002B0F4) store(calls[s][ncall[s] - 1].args[3], 0x80310000, 4, S0);     /* surfaceHeightsAt: its list, in given states */
        if (fn && (fn->flags & 4) && calls[s][ncall[s] - 1].args[1]) store(calls[s][ncall[s] - 1].args[1], gen_int(k + 9, 32), 4, S0);
    }
    dirty = 0;
    return 0;
}

static double getd(int r) { u64 v = (u64) f[r | 1] << 32 | f[r & ~1]; double d; memcpy(&d, &v, 8); return d; }
static void setd(int r, double d) { u64 v; memcpy(&v, &d, 8); f[r | 1] = (u32) (v >> 32); f[r & ~1] = (u32) v; }

static s32 toint(double d, int mode) {
    double r = mode == 0 ? nearbyint(d) : mode == 1 ? trunc(d) : mode == 2 ? ceil(d) : floor(d);
    if (r != r || r >= 2147483648.0 || r < -2147483648.0) { fcsr |= 0x10040 & 0; return 0x7FFFFFFF; }
    return (s32) r;
}
static s64 toint64(double d, int mode) {
    double r = mode == 0 ? nearbyint(d) : mode == 1 ? trunc(d) : mode == 2 ? ceil(d) : floor(d);
    if (r != r || r >= 9223372036854775808.0 || r < -9223372036854775808.0) return 0x7FFFFFFFFFFFFFFFll;
    return (s64) r;
}
/* a made-up integer is used as a float: make it one */
static void floatish(int r) {
    if (fs[r].kind == LIN && fs[r].k == 0) {
        u32 e = f[r] >> 23 & 0xff;
        if ((f[r] & 0x7fffffff) && (e < 60 || e > 190) && ((fs[r].key >> 56) & 15) == 4) fix(fs[r].key, gen_float(fs[r].key));
    }
}
static Sh fder(int a, int b) { return derived(fs[a], fs[b]); }

static u32 fetch(u32 a) {
    if (a >= OURS_CODE && a < OURS_CODE + 4 * our_words) return our_code[(a - OURS_CODE) / 4];
    if (recoded) { int i = ov_find(KEY(K_CODE, a, 4)); if (i >= 0) return plan.o[i].val; }      /* the same for both sides */
    if (a >= rom_base && a < rom_end) { u32 b = a - rom_base; return (u32) rom_img[b] << 24 | rom_img[b + 1] << 16 | rom_img[b + 2] << 8 | rom_img[b + 3]; }
    stopped = 3;
    return 0;
}

static void go(u32 entry) {
    u32 npc; int in_delay = 0; u32 after = 0; int call_after = 0; u32 call_target = 0, call_ret = 0;
    pc = entry; npc = pc + 4;
    while (!stopped) {
        u32 w, op, rs, rt, rd, sa, fn; s32 imm; u32 uimm; int branch = 0, taken = 0, likely = 0; u32 target = 0; int was_delay = in_delay;
        u32 A, B; Sh sh;
        if (pc == MAGIC_RA) { stopped = 1; return; }
        if (++steps > limit) { stopped = 2; return; }
        if (overflow) { stopped = 2; return; }
        w = fetch(pc);
        if (stopped) return;
        if (is_rom && pc - fn_addr < 4 * fn_words) cover[(pc - fn_addr) / 4] = 1;
        op = w >> 26; rs = w >> 21 & 31; rt = w >> 16 & 31; rd = w >> 11 & 31; sa = w >> 6 & 31; fn = w & 63;
        imm = (s16) w; uimm = w & 0xffff; A = (u32) g[rs]; B = (u32) g[rt];
        in_delay = 0;
#define BRANCH(c, l) (branch = 1, taken = (c), likely = (l), target = pc + 4 + (imm << 2))
#define INFN (is_rom && pc - fn_addr < 4 * fn_words)
#define AT ((pc - fn_addr) / 4)
        switch (op) {
        case 0:
            switch (fn) {
            case 0x00: sh = S0; if (gs[rt].key) {
                    sh = gs[rt]; if (sa) sh.kind = sh.kind == CMP ? NONE : (sa == 16 || sa == 24) && sh.kind == LIN && sh.k == 0 ? LIN : SCALED;
                    if (sa == 16 || sa == 24) sh.side = sa; if (sh.kind == NONE) sh = S0; }
                seth(rd, B << sa, sh); break;
            case 0x02: seth(rd, B >> sa, sa ? derived(gs[rt], S0) : gs[rt]); break;
            case 0x03: sh = gs[rt].kind == LIN && gs[rt].side == sa && sa ? gs[rt] : sa ? derived(gs[rt], S0) : gs[rt]; if (sh.kind == LIN) sh.side = 0; seth(rd, (u32) ((s32) B >> sa), sh); break;
            case 0x04: seth(rd, B << (A & 31), derived(gs[rt], gs[rs])); break;
            case 0x06: seth(rd, B >> (A & 31), derived(gs[rt], gs[rs])); break;
            case 0x07: seth(rd, (u32) ((s32) B >> (A & 31)), derived(gs[rt], gs[rs])); break;
            case 0x08: branch = 2; target = A; taken = 1; if (rs == 31) depth--; else {
                    /* a switch: each entry of its table leads somewhere */ } break;
            case 0x09: branch = 3; target = A; taken = 1; g[rd] = SX(pc + 8); gs[rd] = S0; break;
            case 0x0d: stopped = 3; break;
            case 0x0c: case 0x0f: break;
            case 0x10: if (rd) { g[rd] = hi; gs[rd] = S0; } break;
            case 0x11: hi = g[rs]; break;
            case 0x12: if (rd) { g[rd] = lo; gs[rd] = losh; } break;
            case 0x13: lo = g[rs]; { losh = S0; } break;
            case 0x14: if (rd) g[rd] = g[rt] << (g[rs] & 63), gs[rd] = S0; break;
            case 0x16: if (rd) g[rd] = g[rt] >> (g[rs] & 63), gs[rd] = S0; break;
            case 0x17: if (rd) g[rd] = (u64) ((s64) g[rt] >> (g[rs] & 63)), gs[rd] = S0; break;
            case 0x18: { s64 p = (s64) (s32) A * (s32) B; lo = SX((u32) p); hi = SX((u32) (p >> 32)); losh = derived(gs[rs], gs[rt]); if (losh.key) losh.kind = SCALED; } break;
            case 0x19: { u64 p = (u64) A * B; lo = SX((u32) p); hi = SX((u32) (p >> 32)); losh = derived(gs[rs], gs[rt]); if (losh.key) losh.kind = SCALED; } break;
            case 0x1a: { losh = derived(gs[rs], gs[rt]);
                if (!B) { lo = SX((s32) A < 0 ? 1 : -1); hi = SX(A); if (is_rom && gs[rt].kind == LIN) fix(gs[rt].key, 1 + (u32) (mix(gs[rt].key) % 9) - gs[rt].k); }
                else if (A == 0x80000000u && B == ~0u) { lo = SX(A); hi = 0; }
                else { lo = SX((s32) A / (s32) B); hi = SX((s32) A % (s32) B); } } break;
            case 0x1b: { losh = derived(gs[rs], gs[rt]);
                if (!B) { lo = SX(~0u); hi = SX(A); if (is_rom && gs[rt].kind == LIN) fix(gs[rt].key, 1 + (u32) (mix(gs[rt].key) % 9) - gs[rt].k); }
                else { lo = SX(A / B); hi = SX(A % B); } } break;
            case 0x1c: { __int128 p = (__int128) (s64) g[rs] * (s64) g[rt]; lo = (u64) p; hi = (u64) (p >> 64); } break;
            case 0x1d: { unsigned __int128 p = (unsigned __int128) g[rs] * g[rt]; lo = (u64) p; hi = (u64) (p >> 64); } break;
            case 0x1e: if (g[rt] && !(g[rs] == 1ull << 63 && g[rt] == ~0ull)) { lo = (u64) ((s64) g[rs] / (s64) g[rt]); hi = (u64) ((s64) g[rs] % (s64) g[rt]); } else { lo = ~0ull; hi = g[rs]; } break;
            case 0x1f: if (g[rt]) { lo = g[rs] / g[rt]; hi = g[rs] % g[rt]; } else { lo = ~0ull; hi = g[rs]; } break;
            case 0x20: case 0x21: {
                Sh a = gs[rs], b = gs[rt];
                if (rs == 0) sh = b; else if (rt == 0) sh = a;
                else if (addrlike(A) || is_stack(A) || !a.key) { sh = b; if (addrlike(A) || is_stack(A)) { if (sh.key) sh.kind = SCALED; } else if (sh.kind == LIN) sh.k += A; else sh = derived(b, S0); }
                else if (addrlike(B) || is_stack(B) || !b.key) { sh = a; if (addrlike(B) || is_stack(B)) sh.kind = SCALED; else if (sh.kind == LIN) sh.k += B; else sh = derived(a, S0); }
                else if (a.kind == LIN) { sh = a; sh.k += B; }
                else if (b.kind == LIN) { sh = b; sh.k += A; }
                else sh = derived(a, b);
                if (sh.kind == CMP) sh = S0;
                seth(rd, A + B, sh); } break;
            case 0x22: case 0x23:
                sh = derived(gs[rs], gs[rt]);
                if (gs[rs].kind == LIN && !gs[rt].key) { sh = gs[rs]; sh.k -= B; }
                if (rt == 0) sh = gs[rs];
                seth(rd, A - B, sh); break;
            case 0x24: if (rd) { sh = derived(gs[rs], gs[rt]);
                if (gs[rs].kind == LIN && gs[rs].k == 0 && !gs[rt].key) { sh = gs[rs]; sh.kind = AND; sh.k = (s32) B; sh.other = A; }
                else if (gs[rt].kind == LIN && gs[rt].k == 0 && !gs[rs].key) { sh = gs[rt]; sh.kind = AND; sh.k = (s32) A; sh.other = B; }
                g[rd] = g[rs] & g[rt]; gs[rd] = sh; } break;
            case 0x25: if (rd) { g[rd] = g[rs] | g[rt]; gs[rd] = rs == 0 ? gs[rt] : rt == 0 ? gs[rs] : derived(gs[rs], gs[rt]); if (rd >= 4 && rd <= 7) dirty |= 1 << (rd - 4); } break;
            case 0x26: if (rd) { g[rd] = g[rs] ^ g[rt]; gs[rd] = derived(gs[rs], gs[rt]); } break;
            case 0x27: if (rd) { g[rd] = ~(g[rs] | g[rt]); gs[rd] = derived(gs[rs], gs[rt]); } break;
            case 0x2a: case 0x2b:
                sh = S0;
                if (gs[rs].kind == LIN) { sh = gs[rs]; sh.kind = CMP; sh.side = 0; sh.other = B; }
                else if (gs[rt].kind == LIN) { sh = gs[rt]; sh.kind = CMP; sh.side = 1; sh.other = A; }
                else sh = derived(gs[rs], gs[rt]);
                seth(rd, fn == 0x2a ? (s64) g[rs] < (s64) g[rt] : g[rs] < g[rt], sh); break;
            case 0x2c: case 0x2d: if (rd) { g[rd] = g[rs] + g[rt]; gs[rd] = rt == 0 ? gs[rs] : rs == 0 ? gs[rt] : S0; } break;
            case 0x2e: case 0x2f: if (rd) { g[rd] = g[rs] - g[rt]; gs[rd] = S0; } break;
            case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x36: break;
            case 0x38: if (rd) g[rd] = g[rt] << sa, gs[rd] = S0; break;
            case 0x3a: if (rd) g[rd] = g[rt] >> sa, gs[rd] = S0; break;
            case 0x3b: if (rd) g[rd] = (u64) ((s64) g[rt] >> sa), gs[rd] = S0; break;
            case 0x3c: if (rd) g[rd] = g[rt] << (sa + 32), gs[rd] = S0; break;
            case 0x3e: if (rd) g[rd] = g[rt] >> (sa + 32), gs[rd] = S0; break;
            case 0x3f: if (rd) g[rd] = (u64) ((s64) g[rt] >> (sa + 32)), gs[rd] = S0; break;
            default: stopped = 3;
            }
            break;
        case 1:
            if (rt == 17 || rt == 16) { g[31] = SX(pc + 8); }
            BRANCH((rt & 1) ? (s64) g[rs] >= 0 : (s64) g[rs] < 0, (rt & 2) != 0);
            if (INFN) { dirs[AT] |= 1 << taken; solve_branch(AT, taken, (rt & 1) ? 5 : 4, gs[rs], A, S0, 0); }
            break;
        case 2: branch = 2; taken = 1; target = (pc & 0xF0000000) | (w & 0x3FFFFFF) << 2; break;
        case 3: branch = 3; taken = 1; target = (pc & 0xF0000000) | (w & 0x3FFFFFF) << 2; g[31] = SX(pc + 8); gs[31] = S0; break;
        case 4: case 5: case 0x14: case 0x15: {
            int eq = g[rs] == g[rt], ne = op & 1;
            BRANCH(ne ? !eq : eq, op >= 0x14);
            if (INFN) { dirs[AT] |= 1 << taken; if (!(rs == 0 && rt == 0)) solve_branch(AT, taken, ne, rs ? gs[rs] : gs[rt], rs ? A : B, rs ? gs[rt] : S0, rs ? B : A); }
            } break;
        case 6: case 7: case 0x16: case 0x17:
            BRANCH((op & 1) ? (s64) g[rs] > 0 : (s64) g[rs] <= 0, op >= 0x14);
            if (INFN) { dirs[AT] |= 1 << taken; solve_branch(AT, taken, (op & 1) ? 3 : 2, gs[rs], A, S0, 0); }
            break;
        case 8: case 9: if (rs == 29 && rt == 29 && imm > 0) popped(A, A + imm);
            sh = gs[rs]; if (sh.kind == LIN) sh.k += imm; else if (sh.kind == AND) sh.add += imm; else if (imm && sh.kind != SCALED) sh = derived(sh, S0); if (sh.kind == CMP) sh = S0; seth(rt, A + imm, sh); break;
        case 0x0a: case 0x0b:
            sh = S0; if (gs[rs].kind == LIN) { sh = gs[rs]; sh.kind = CMP; sh.side = 0; sh.other = (u32) imm; } else sh = derived(gs[rs], S0);
            if (INFN && op == 0x0b && imm > 2 && imm <= 160 && gs[rs].kind == LIN && !dirs[AT]) {
                dirs[AT] = 4;
                for (int i = 0; i < imm && qt < qcap; i++) { queue[qt] = plan; if (ov_set(&queue[qt], gs[rs].key, i - gs[rs].k)) qt++; }
            } else if (INFN && op == 0x0b && imm > 2 && imm <= 256 && gs[rs].kind == AND && !(dirs[AT] & 4)) {
                u32 m = (u32) gs[rs].k;
                dirs[AT] |= 4;
                for (int i = 0; i < imm && qt < qcap; i++) {
                    u32 x = (u32) (i - gs[rs].add);
                    if (x & ~m) continue;
                    queue[qt] = plan; if (ov_set(&queue[qt], gs[rs].key, (gs[rs].other & ~m) | x)) qt++;
                }
            }
            seth(rt, op == 0x0a ? (s64) g[rs] < imm : g[rs] < (u64) (s64) imm, sh); break;
        case 0x0c: sh = derived(gs[rs], S0); if (gs[rs].kind == LIN && gs[rs].k == 0) { sh = gs[rs]; if (uimm != 0xffff && uimm != 0xff) { sh.kind = AND; sh.k = uimm; sh.other = A; } } seth(rt, A & uimm, sh); break;
        case 0x0d: if (rt) { g[rt] = g[rs] | uimm; gs[rt] = uimm ? derived(gs[rs], S0) : gs[rs]; if (rt >= 4 && rt <= 7) dirty |= 1 << (rt - 4); } break;
        case 0x0e: if (rt) { g[rt] = g[rs] ^ uimm; gs[rt] = derived(gs[rs], S0); } break;
        case 0x0f: seth(rt, uimm << 16, S0); break;
        case 0x18: case 0x19: if (rt) { g[rt] = g[rs] + (s64) imm; gs[rt] = S0; } break;
        case 0x10:
            if (rs == 0 || rs == 1) { if (rt) { g[rt] = SX(rd == 12 ? cop0[12] : rd == 9 ? 0x1000 + (hwcount++ * 64) : cop0[rd]); gs[rt] = S0; } }
            else if (rs == 4 || rs == 5) { int s = !is_rom; cop0[rd] = B; if (nhw[s] < MAXCALLS) { hw[s][nhw[s]].a = 0xC0000000 + rd; hw[s][nhw[s]].v = B; hw[s][nhw[s]++].pc = pc; } }
            break;
        case 0x11:
            if (rs == 0) { if (rt) { g[rt] = SX(f[rd]); gs[rt] = fs[rd]; if (rt >= 4 && rt <= 7) dirty |= 1 << (rt - 4); } }
            else if (rs == 1) { if (rt) { g[rt] = (u64) f[rd | 1] << 32 | f[rd & ~1u]; gs[rt] = S0; } }
            else if (rs == 2) { if (rt) { g[rt] = SX(rd == 31 ? fcsr : 0xA00); gs[rt] = S0; } }
            else if (rs == 4) { f[rd] = B; fs[rd] = gs[rt]; if (fs[rd].kind == CMP) fs[rd] = S0; if (rd >= 12 && rd < 16) dirty |= 1 << (rd - 8); }
            else if (rs == 5) { f[rd | 1] = (u32) (g[rt] >> 32); f[rd & ~1u] = (u32) g[rt]; fs[rd | 1] = fs[rd & ~1u] = S0; }
            else if (rs == 6) { if (rd == 31) fcsr = B; }
            else if (rs == 8) {
                int c = fcsr >> 23 & 1;
                BRANCH((rt & 1) ? c : !c, (rt & 2) != 0);
                if (INFN) { dirs[AT] |= 1 << taken; solve_float(AT, taken, rt & 1); }
            } else if (rs == 16 || rs == 17) {
                int dbl = rs == 17, fd = sa, FS = rd, ft = rt, rm = fcsr & 3;
                if (fd >= 12 && fd < 16) dirty |= (dbl ? 3 : 1) << (fd - 8);
                if (fn < 4) {
                    if (!dbl) { floatish(FS); floatish(ft); if (stopped) break; }
                    sh = fder(dbl ? FS | 1 : FS, dbl ? ft | 1 : ft); if (!sh.key && dbl) sh = fder(FS, ft);
                    if (dbl) { double a = getd(FS), b = getd(ft); setd(fd, fn == 0 ? a + b : fn == 1 ? a - b : fn == 2 ? a * b : a / b); fs[fd] = fs[fd | 1] = sh; }
                    else { float a = w2f(f[FS]), b = w2f(f[ft]); volatile float r = fn == 0 ? a + b : fn == 1 ? a - b : fn == 2 ? a * b : a / b; f[fd] = f2w(r); fs[fd] = sh; }
                } else if (fn == 4) { if (dbl) setd(fd, sqrt(getd(FS))), fs[fd] = fs[fd | 1] = fder(FS, FS); else { floatish(FS); if (stopped) break; f[fd] = f2w(sqrtf(w2f(f[FS]))); fs[fd] = fder(FS, FS); } }
                else if (fn == 5) { if (dbl) setd(fd, fabs(getd(FS))), fs[fd] = fs[fd | 1] = fder(FS, FS); else f[fd] = f[FS] & 0x7fffffff, fs[fd] = fder(FS, FS); }
                else if (fn == 6) { if (dbl) { f[fd | 1] = f[FS | 1]; f[fd & ~1] = f[FS & ~1]; fs[fd] = fs[FS]; fs[fd | 1] = fs[FS | 1]; } else { f[fd] = f[FS]; fs[fd] = fs[FS]; } }
                else if (fn == 7) { if (dbl) { double a = getd(FS); setd(fd, -a); fs[fd] = fs[fd | 1] = fder(FS, FS); } else { f[fd] = f[FS] ^ 0x80000000; fs[fd] = fder(FS, FS); } }
                else if (fn >= 8 && fn < 12) { s64 v = toint64(dbl ? getd(FS) : w2f(f[FS]), fn - 8); f[fd | 1] = (u32) ((u64) v >> 32); f[fd & ~1] = (u32) v; fs[fd] = S0; }
                else if (fn >= 12 && fn < 16) { if (!dbl) { floatish(FS); if (stopped) break; } f[fd] = (u32) toint(dbl ? getd(FS) : w2f(f[FS]), fn - 12); fs[fd] = fder(FS, FS); }
                else if (fn == 0x20) { f[fd] = f2w((float) getd(FS)); fs[fd] = fder(FS, FS); }
                else if (fn == 0x21) { floatish(FS); if (stopped) break; sh = fs[FS]; setd(fd, (double) w2f(f[FS])); fs[fd] = fs[fd | 1] = sh; }
                else if (fn == 0x24) { if (!dbl) { floatish(FS); if (stopped) break; } double d = dbl ? getd(FS) : w2f(f[FS]); s32 v = toint(d, rm);
                    fcsr &= ~0x3F000u; if (d != d || d >= 2147483648.0 || d < -2147483648.0) fcsr |= 0x10040; f[fd] = (u32) v; fs[fd] = fder(FS, FS); }
                else if (fn == 0x25) { s64 v = toint64(dbl ? getd(FS) : w2f(f[FS]), rm); f[fd | 1] = (u32) ((u64) v >> 32); f[fd & ~1] = (u32) v; fs[fd] = S0; }
                else if (fn >= 0x30) {
                    double a, b; int lt, eq, un, c, o = fn & 15; int ia = dbl ? FS | 1 : FS, ib = dbl ? ft | 1 : ft;
                    if (!dbl) { floatish(FS); floatish(ft); if (stopped) break; }
                    a = dbl ? getd(FS) : w2f(f[FS]); b = dbl ? getd(ft) : w2f(f[ft]);
                    un = a != a || b != b; lt = !un && a < b; eq = !un && a == b;
                    c = ((o & 1) && un) || ((o & 2) && eq) || ((o & 4) && lt);
                    fcsr = (fcsr & ~(1u << 23)) | (u32) c << 23;
                    if (fs[ia].kind == LIN) { fccs = fs[ia]; fccs.other = f2w((float) b); }
                    else if (fs[ib].kind == LIN) { fccs = fs[ib]; fccs.other = f2w((float) a); }
                    else { fccs = derived(fs[ia], fs[ib]); fccs.other = f2w((float) b); }
                    if (fccs.key && ((fccs.key >> 56) & 15) != 4) { fccs.kind = LIN; fccs.other = (u32) toint(w2f(fccs.other), 1); if (INFN) { fccs = S0; } }
                } else stopped = 3;
            } else if (rs == 20) {
                if (fn == 0x20) { f[sa] = f2w((float) (s32) f[rd]); fs[sa] = fder(rd, rd); }
                else if (fn == 0x21) { setd(sa, (double) (s32) f[rd]); fs[sa] = fs[sa | 1] = fder(rd, rd); }
                else stopped = 3;
                if (sa >= 12 && sa < 16) dirty |= 1 << (sa - 8);
            } else if (rs == 21) {
                s64 v = (s64) ((u64) f[rd | 1] << 32 | f[rd & ~1u]);
                if (fn == 0x20) f[sa] = f2w((float) v), fs[sa] = S0; else if (fn == 0x21) setd(sa, (double) v), fs[sa] = fs[sa | 1] = S0; else stopped = 3;
            } else stopped = 3;
            break;
        case 0x20: case 0x24: { u32 a = address(rs, imm); if (stopped) break; u32 v = load(a, 1, &sh, 0); if (sh.kind == LIN && op == 0x20 && 0) {} seth(rt, op == 0x20 ? (u32) (s8) v : v, sh); } break;
        case 0x21: case 0x25: { u32 a = address(rs, imm); if (stopped) break; u32 v = load(a, 2, &sh, 0); seth(rt, op == 0x21 ? (u32) (s16) v : v, sh); } break;
        case 0x23: case 0x30: { u32 a = address(rs, imm); if (stopped) break; u32 v = load(a, 4, &sh, 0); seth(rt, v, sh); } break;
        case 0x27: { u32 a = address(rs, imm); if (stopped) break; u32 v = load(a, 4, &sh, 0); if (rt) { g[rt] = v; gs[rt] = S0; } } break;
        case 0x22: { u32 a = address(rs, imm), n = a & 3, v; if (stopped) break; v = load(a & ~3u, 4, &sh, 0); seth(rt, n ? (v << 8 * n) | (B & ((1u << 8 * n) - 1)) : v, n ? S0 : sh); } break;
        case 0x26: { u32 a = address(rs, imm), n = 3 - (a & 3), v; if (stopped) break; v = load(a & ~3u, 4, &sh, 0); seth(rt, n ? (v >> 8 * n) | (B & ~(~0u >> 8 * n)) : v, gs[rt]); } break;
        case 0x37: { u32 a = address(rs, imm); Sh s2; if (stopped) break; u64 h = load(a, 4, &sh, 0), l = load(a + 4, 4, &s2, 0); if (rt) { g[rt] = h << 32 | l; gs[rt] = S0; } } break;
        case 0x1a: case 0x1b: stopped = 3; break;
        case 0x28: { u32 a = address(rs, imm); if (!stopped) store(a, B, 1, S0); } break;
        case 0x29: { u32 a = address(rs, imm); if (!stopped) store(a, B, 2, S0); } break;
        case 0x2b: { u32 a = address(rs, imm); if (!stopped) store(a, B, 4, gs[rt].kind == CMP ? S0 : gs[rt]); } break;
        case 0x38: { u32 a = address(rs, imm); if (!stopped) { store(a, B, 4, gs[rt]); seth(rt, 1, S0); } } break;
        case 0x3f: { u32 a = address(rs, imm); if (!stopped) { store(a, (u32) (g[rt] >> 32), 4, S0); store(a + 4, B, 4, S0); } } break;
        case 0x2a: { u32 a = address(rs, imm), n = a & 3; if (!stopped) for (u32 i = n; i < 4; i++) store((a & ~3u) + i, B >> (24 - 8 * (i - n)), 1, S0); } break;
        case 0x2e: { u32 a = address(rs, imm), n = a & 3; if (!stopped) for (u32 i = 0; i <= n; i++) store((a & ~3u) + i, B >> (8 * (n - i)), 1, S0); } break;
        case 0x2c: { u32 a = address(rs, imm), n = a & 7; if (!stopped) for (u32 i = n; i < 8; i++) store((a & ~7u) + i, (u32) (g[rt] >> (56 - 8 * (i - n))), 1, S0); } break;
        case 0x2d: { u32 a = address(rs, imm), n = a & 7; if (!stopped) for (u32 i = 0; i <= n; i++) store((a & ~7u) + i, (u32) (g[rt] >> (8 * (n - i))), 1, S0); } break;
        case 0x31: { u32 a = address(rs, imm); if (stopped) break; f[rt] = load(a, 4, &sh, 1); fs[rt] = sh; if (rt >= 12 && rt < 16) dirty |= 1 << (rt - 8); } break;
        case 0x35: { u32 a = address(rs, imm); Sh s2; if (stopped) break; f[rt | 1] = load(a, 4, &sh, 1); f[rt & ~1u] = load(a + 4, 4, &s2, 1); fs[rt | 1] = sh; fs[rt & ~1u] = S0; if (rt >= 12 && rt < 16) dirty |= 3 << (rt - 8); } break;
        case 0x39: { u32 a = address(rs, imm); if (!stopped) store(a, f[rt], 4, fs[rt]); } break;
        case 0x3d: { u32 a = address(rs, imm); if (!stopped) { store(a, f[rt | 1], 4, S0); store(a + 4, f[rt & ~1u], 4, S0); } } break;
        case 0x2f: case 0x33: break;
        default: stopped = 3;
        }
        g[0] = 0;
        if (stopped) return;
        if (was_delay) {
            if (call_after) {
                call_after = 0;
                if (!do_call(call_target, call_ret)) { if (stopped) return; pc = call_ret; npc = pc + 4; continue; }
                dirty = 0;
            }
            pc = after; npc = pc + 4;
            continue;
        }
        if (branch) {
            if (taken || branch > 1) {
                in_delay = 1; after = target;
                if (branch == 3) { call_after = 1; call_target = target; call_ret = pc + 8; }
                else if (branch == 2 && op == 2 && fn_at(target) && target != fn_addr) { /* a tail jump */ }
                pc = npc; npc = pc + 4;
                continue;
            }
            if (likely) { pc = pc + 8; npc = pc + 4; continue; }
        }
        pc = npc; npc = pc + 4;
    }
}
Sh losh;

static void start(int rom_side) {
    is_rom = rom_side; stopped = 0; ncalls = 0; steps = 0; depth = 0; hwcount = 0; dirty = 0; overflow = 0; fcsr = 0; losh = fccs = S0;
    hi = lo = 0;
    ncall[!rom_side] = nhw[!rom_side] = 0; crooked[!rom_side] = 0;
    for (int i = 0; i < 32; i++) { g[i] = SX(0x5C000000 + i); gs[i] = S0; f[i] = f2w(3.0f + i); fs[i] = S0; cop0[i] = 0; }
    cop0[12] = 0x2000FF01;
    g[0] = 0; g[29] = SX(SP0); g[31] = SX(MAGIC_RA);
    for (int i = 0; i < 4; i++) { u64 k = KEY(K_ARG, i, 4); g[4 + i] = SX(made(k, 4)); gs[4 + i] = S0; gs[4 + i].key = k; gs[4 + i].kind = LIN; }
    for (int i = 0; i < 4; i++) {
        u64 k = KEY(K_ARG, 8 + i, 4); int o = ov_find(k);
        f[12 + i] = o >= 0 ? plan.o[o].val : gen_float(k); fs[12 + i] = S0; fs[12 + i].key = k; fs[12 + i].kind = LIN;
    }
}

static int rd32(FILE *fh, u32 *v) { u8 b[4]; if (fread(b, 1, 4, fh) != 4) return 0; *v = (u32) b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; return 1; }
#define RD(v) do { if (!rd32(fh, &(v))) { fprintf(stderr, "short job\n"); return 2; } } while (0)

static void name_key(u64 key, char *out) {
    int k = (int) (key >> 60);
    if (k == K_MEM) sprintf(out, "[%08X].%d", (u32) key, (int) (key >> 56 & 15));
    else if (k == K_ARG) sprintf(out, (u32) key < 8 ? "a%d" : "f%d", (u32) key < 8 ? (u32) key : (u32) key + 4);
    else if (k == K_RET) sprintf(out, "result%d", (u32) key & 0xffff);
    else sprintf(out, "[%08X]later", (u32) (key & 0x0FFFFFFF) | 0x80000000);
}

int main(int argc, char **argv) {
    FILE *fh = fopen(argv[1], "rb"); u32 n, img; long total = 0, good = 0, incon = 0, trap = 0; int runs = 0, seed = 0, fixes; char why[900] = "";
    if (!fh) return 2;
    RD(rom_base); RD(img); rom_img = malloc(img); if (fread(rom_img, 1, img, fh) != img) return 2; rom_end = rom_base + img;
    RD(data_lo); RD(data_hi);
    variable = calloc((data_hi - data_lo) / 4 + 1, 1);
    if (fread(variable, 1, (data_hi - data_lo) / 4, fh) != (data_hi - data_lo) / 4) return 2;
    RD(nfns); fns = malloc(nfns * sizeof(Fn));
    for (u32 i = 0; i < nfns; i++) { u32 x, y; RD(fns[i].addr); RD(fns[i].flags); RD(fns[i].live); RD(fns[i].nstack); RD(x); RD(y); for (int j = 0; j < 4; j++) fns[i].width[j] = x >> (24 - 8 * j), fns[i].width[4 + j] = y >> (24 - 8 * j); }
    RD(fn_addr); RD(fn_words); RD(ret_mask); RD(max_runs); RD(verbose);
    RD(our_words); RD(our_entry); our_code = malloc(4 * our_words + 4); for (u32 i = 0; i < our_words; i++) RD(our_code[i]);
    RD(our_dsize); our_data = malloc(our_dsize + 8); if (fread(our_data, 1, our_dsize, fh) != our_dsize) return 2;
    RD(nconst); consts = malloc(4 * nconst + 4); for (u32 i = 0; i < nconst; i++) RD(consts[i]);
    /* states given by hand, for a function whose input must hold together: only those are run then */
    u32 ngiven; Plan *given; RD(ngiven); given = calloc(ngiven + 1, sizeof(Plan));
    for (u32 i = 0; i < ngiven; i++) {
        u32 k, a, v; RD(k);
        for (u32 j = 0; j < k; j++) {
            RD(n); RD(a); RD(v); if (!ov_set(&given[i], (u64) n << 56 | a, v)) return 2;
            if (n >> 4 == K_CODE) { if (a >= fn_addr && a < fn_addr + 4 * fn_words) return 2; recoded = 1; }  /* never the one under test */
        }
        given[i].seed = i * 3 + 2;
    }
    if (ngiven) max_runs = ngiven, listed = 1;
    RD(nmost); if (nmost > 64) return 2;
    for (u32 i = 0; i < nmost; i++) { RD(most[i].addr); RD(most[i].most); }
    fclose(fh);
    { Fn *me = fn_at(fn_addr); frame_top = SP0 + 16 + 4 * (me ? me->nstack : 0); }
    mem_new();
    for (int i = 0; i < 2; i++) { calls[i] = malloc(MAXCALLS * sizeof(Call)); hw[i] = malloc(MAXCALLS * sizeof(Hw)); }
    cover = calloc(fn_words + 1, 1); dirs = calloc(fn_words + 1, 1); tries = calloc(2 * fn_words + 2, 2);
    queue = malloc(sizeof(Plan) * (qcap + 1));
    u8 *okcover = calloc(fn_words + 1, 1); int quiet = 0;
    while (runs < (int) max_runs && !why[0]) {
        long rsteps; int st; u64 rv0, rv1; u32 rf0, rf1; int fresh = 0;
        if (ngiven) { plan = given[runs]; qt = qh = 0; }
        else if (qh < qt && (runs & 3)) plan = queue[qh++];
        else { plan.n = 0; plan.seed = ++seed; plan.deep = seed % 4 == 3; }
        runs++;
        if (!good && runs > 300 && !ngiven) break;         /* it never returns: more runs would not say more */
        fixes = 0;
        do {
            memset(cover, 0, fn_words);     /* only what a run that counts has reached */
            mem_clear(); start(1); limit = 200000; go(fn_addr);
        } while (stopped == 4 && ++fixes < 400);
        st = stopped; total++;
        if (st != 1) { if (st == 3) trap++; else incon++; continue; }
        rsteps = steps; rv0 = g[2]; rv1 = g[3]; rf0 = f[0]; rf1 = f[1];
        start(0); limit = 3 * rsteps + 20000; go(our_entry);
        if (stopped == 5) snprintf(why, sizeof why, "%s", diverged);
        else if (stopped != 1) snprintf(why, sizeof why, "ours does not return (%s at +%X)", stopped == 2 ? "runs on" : "trap", pc - OURS_CODE);
        else if (ncall[0] != ncall[1]) snprintf(why, sizeof why, "rom makes %d calls, ours %d; the next is to %08X at %08X", ncall[0], ncall[1], calls[0][ncall[1]].target, calls[0][ncall[1]].pc);
        else if (crooked[1] && !crooked[0]) snprintf(why, sizeof why, "ours reads or writes off the alignment");
        else if ((ret_mask & 1) && !same_value((u32) rv0, (u32) g[2])) snprintf(why, sizeof why, "returns v0 %08X, ours %08X", (u32) rv0, (u32) g[2]);
        else if ((ret_mask & 2) && !same_value((u32) rv1, (u32) g[3])) snprintf(why, sizeof why, "returns v1 %08X, ours %08X", (u32) rv1, (u32) g[3]);
        else if ((ret_mask & 4) && !same_value(rf0, f[0])) snprintf(why, sizeof why, "returns f0 %08X (%g), ours %08X (%g)", rf0, w2f(rf0), f[0], w2f(f[0]));
        else if ((ret_mask & 8) && !same_value(rf1, f[1])) snprintf(why, sizeof why, "returns f1 %08X, ours %08X", rf1, f[1]);
        else {
            if (nhw[0] != nhw[1]) snprintf(why, sizeof why, "rom writes %d hardware registers, ours %d", nhw[0], nhw[1]);
            for (int i = 0; i < nhw[0] && !why[0]; i++) if (hw[0][i].a != hw[1][i].a || hw[0][i].v != hw[1][i].v)
                snprintf(why, sizeof why, "hardware write %d: rom %08X=%08X, ours %08X=%08X", i, hw[0][i].a, hw[0][i].v, hw[1][i].a, hw[1][i].v);
            { u32 cnt = nused; for (u32 i = 0; i < cnt && !why[0]; i++) {
                Cell *c = &cells[used[i]]; u32 a = c->addr & ~3u, r, o;
                if (!(c->s[0].written | c->s[1].written) || (a >= STACK_LO && a < SP0 + 0x60)) continue;
                r = final_word(c, 1); o = final_word(c, 0);
                if (same_value(r, o)) continue;
                snprintf(why, sizeof why, "memory %08X is %08X (%s%08X), ours %08X (%s%X)", a, r, c->s[0].written ? "written at " : "not written ", c->s[0].wpc,
                         o, c->s[1].written ? "written at +" : "not written ", c->s[1].written ? c->s[1].wpc - OURS_CODE : 0);
            } }
        }
        if (why[0]) {
            char *p = why + strlen(why); int shown = 0;
            p += sprintf(p, " | run %d %s", runs, plan.deep ? "deep" : "alone");
            for (int i = 0; i < plan.n && shown < 12 && p - why < 820; i++, shown++) { char k[40]; name_key(plan.o[i].key, k); p += sprintf(p, " %s=%X", k, plan.o[i].val); }
            break;
        }
        good++;
        for (u32 i = 0; i < fn_words; i++) if (cover[i] && !okcover[i]) { okcover[i] = 1; fresh = 1; }
        if (fresh) quiet = 0; else quiet++;
        if (ngiven) continue;
        if (quiet > 300 * (int) (1 + verbose) && qh >= qt) break;
        if (quiet > 900 * (int) (1 + verbose)) break;
    }
    n = 0;
    for (u32 i = 0; i < fn_words; i++) n += okcover[i];
    printf("%s %d %ld %ld %ld %u %u\n", why[0] ? "DIVERGENT" : good ? "EQUAL" : "NORUN", runs, good, incon, trap, n, fn_words);
    printf("%s\n", why);
    for (u32 i = 0; i < fn_words; i++) putchar(okcover[i] ? '1' : '0');
    putchar('\n');
    return 0;
}
