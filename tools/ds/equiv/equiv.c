/* equiv.c: runs a function of the DS cartridge and our compiled C from the same made-up machine states and
 * compares what they leave behind. The method is that of tools/equiv/equiv.c; the machine is an ARM946E-S.
 *
 *   equiv WORLD JOB        (both made by tools/ds/equiv.py)
 *
 * Both sides see the same memory: the program's modules where they lie, and everywhere else values made up
 * the first time an address is read, the same for both. A made-up value used as an address without being
 * one is made one and the run starts again, so structures grow where the code looks for them.
 *
 * On the ROM's side every value that comes from a made-up one carries the expression it was computed by.
 * At a branch whose other side has not been seen, values are tried in that expression until the branch
 * would go the other way, and a run with them is queued.
 *
 * A call is an event: target and arguments are compared, the result and some of the memory the callee
 * could have changed are made up. A callee that is given a place in the caller's frame is run, the ROM's
 * own code on both sides; when it cannot be run, what it would have written there is made up as it is read. That is also
 * how all of them are taken in a second look at functions of which too little ran (shallow): what they are given is compared.
 * The compiler's support routines and pure memory routines always run.
 *
 * Compared: all memory outside the dead frame that either side wrote, the calls and their arguments, the
 * writes to hardware registers in order, and the result where somebody reads it.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

#define SP0 0x02620000u
#define STACK_LO (SP0 - 0x20000)
#define STACK_HI SP0
#define MAGIC_RA 0x0BADF000u
#define OURS_CODE 0x01E00000u           /* where a Thumb call reaches all of the program */
#define OURS_DATA 0x01E20000u
#define OURS_END 0x01E70000u
#define HEAP 0x02150000u
#define HEAP_N 0x210
#define MAXOV 256
#define MAXCALLS 2048
#define MAXDEPTH 24

/* ---- the world and the job ---- */
enum { F_THUMB = 1, F_RUN = 2, F_NEVER = 4 };                   /* op, in bits 8..: 1 signed division, 2 unsigned */
typedef struct { u32 addr, end, flags; } Fn;
typedef struct { u32 addr, live, soft, nstack; u8 width[4]; u32 print, more; } Info;        /* more: widths of the stack's words, two bits each; 1 << 16: it writes nothing */
typedef struct { u32 lo, hi, off; } Region;
static u8 *world;
static Region *reg; static u32 nreg;
static u8 *variable;                    /* for each byte of the regions / 4: the program writes that word */
static Fn *fns; static u32 nfns;
static Region *lib; static u32 nlib;    /* code that always runs, whatever the map says of its functions */
static Info *infos; static u32 ninfo;
static u32 fn_addr, fn_end, fn_thumb, fn_nstack, our_entry, our_size, our_thumb, ret_mask, max_runs, lng, verbose, shallow;    /* shallow: a callee given a place in the frame is not run either */
static u32 our_csize, our_dsize, nsyms, nconst;
static u8 *our_code, *our_data;
typedef struct { u32 at, size; } Sym;
static Sym *syms; static u32 *consts;

static Fn *fn_at(u32 a) {
    u32 lo = 0, hi = nfns;
    while (lo < hi) { u32 m = (lo + hi) / 2; if (fns[m].addr < a) lo = m + 1; else hi = m; }
    return lo < nfns && fns[lo].addr == a ? &fns[lo] : NULL;
}
static Info *info_at(u32 a) { for (u32 i = 0; i < ninfo; i++) if (infos[i].addr == a) return &infos[i]; return NULL; }
static int in_lib(u32 a) { for (u32 i = 0; i < nlib; i++) if (a >= lib[i].lo && a < lib[i].hi) return 1; return 0; }
static Region *region(u32 a) {
    static u32 last;
    if (last < nreg && a >= reg[last].lo && a < reg[last].hi) return &reg[last];
    for (u32 i = 0; i < nreg; i++) if (a >= reg[i].lo && a < reg[i].hi) { last = i; return &reg[i]; }
    return NULL;
}
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32) p[3] << 24; }

static u64 mix(u64 x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ x >> 27) * 0x94D049BB133111EBull;
    return x ^ x >> 31;
}

/* ---- the plan of a run: which made-up values are to be what ---- */
#define KEY(kind, a, w) ((u64) (kind) << 60 | (u64) (w) << 56 | (u64) (a))
#define KW(k) ((int) ((k) >> 56 & 15))
enum { K_MEM = 1, K_ARG, K_RET, K_LATER, K_OUT, K_CP };
typedef struct { u64 key; u32 val; } Ov;
typedef struct { Ov o[MAXOV]; int n; u64 seed; } Plan;
static Plan plan;

static int ov_find(u64 key) { for (int i = 0; i < plan.n; i++) if (plan.o[i].key == key) return i; return -1; }
static int ov_set(Plan *p, u64 key, u32 v) {
    for (int i = 0; i < p->n; i++) if (p->o[i].key == key) { if (p->o[i].val == v) return 0; p->o[i].val = v; return 1; }
    if (p->n >= MAXOV) return 0;
    p->o[p->n].key = key; p->o[p->n++].val = v;
    return 1;
}
static u64 *ptrk; static u32 nptrk;             /* the origins that were found to be addresses, in all runs */
#define PTRK 0x4000
static int ptrk_has(u64 k) { u32 h = mix(k) & (PTRK - 1); while (ptrk[h]) { if (ptrk[h] == k) return 1; h = (h + 1) & (PTRK - 1); } return 0; }
static void ptrk_add(u64 k) {
    u32 h = mix(k) & (PTRK - 1);
    while (ptrk[h]) { if (ptrk[h] == k) return; h = (h + 1) & (PTRK - 1); }
    if (nptrk < PTRK / 2) { ptrk[h] = k; nptrk++; }
}

static int is_stack(u32 a) { return a >= STACK_LO && a < STACK_HI; }
static int is_hw(u32 a) { return a >= 0x04000000 && a < 0x05000000; }
static int is_math(u32 a) { return a >= 0x04000280 && a < 0x040002C0; }
static int addrlike(u32 a) {
    return (a >= 0x01FF8000 && a < 0x02400000) || (a >= 0x027E0000 && a < 0x02800000) || (a >= 0x04000000 && a < 0x07010000) || is_stack(a);
}
static int is_ours(u32 a) { return a >= OURS_CODE && a < OURS_END; }

/* the objects are the same in most runs, so that what was learnt of them holds */
static u32 gen_ptr(u64 key) { return HEAP + (u32) (mix(key ^ (plan.seed % 4 == 3 ? plan.seed * 77 : 0) ^ 0x5555) % HEAP_N) * 0x1000 + 0x100; }
static u32 gen_int(u64 key, int bits) {
    u64 h = mix(key ^ plan.seed * 0x1234567); u32 v, r = h % 100;
    h >>= 8;
    /* in some runs nearly all is alike: loops that ask the same of each of many things come to their end */
    if (plan.seed % 8 == 5 && r < 92) v = 0;
    else if (plan.seed % 8 == 6 && r < 92) v = 1 + (h % 8 == 0);
    else if (plan.seed % 16 == 7 && r < 92) v = bits == 8 ? 0xff : -1;
    else if (plan.seed % 16 == 15 && r < 92) v = bits == 8 ? 0x64 : 0x1000 + h % 64;
    else if (r < 40) v = h % 4;
    else if (r < 48) v = -1;
    else if (r < 62) v = h % 32;
    else if (r < 70) v = h % 256;
    else if (r < 78 && nconst) v = consts[(h >> 8) % nconst] + (s32) (h % 3) - 1;
    else if (r < 83) v = -(s32) (h % 300);
    else if (r < 92) v = bits == 16 ? (u32) (h % 0x2001) - 0x1000 : (u32) (((s32) (h % 201) - 100) * 0x1000) + (h >> 20 & 1 ? (h >> 24 & 0xfff) : 0);
    else if (r < 96) v = (s16) h;
    else v = (u32) h;
    if (bits == 8) v &= 0xff; else if (bits == 16) v &= 0xffff;
    return v;
}
static u32 made(u64 key, int width) {
    int i = ov_find(key); u32 v;
    if (i >= 0) v = plan.o[i].val;
    else if (width == 4 && ptrk_has(key)) v = plan.n >= MAXOV || mix(key ^ plan.seed * 0x9871) % 16 ? gen_ptr(key) : 0;
    else v = gen_int(key, width * 8);
    return width == 1 ? v & 0xff : width == 2 ? v & 0xffff : v;
}

/* ---- where a value came from: the expression over made-up values ---- */
enum { LEAF = 1, OPAQUE, ADD, SUB, MUL, AND, ORR, EOR, BIC, LSL, LSR, ASR, ROR, SX8, SX16, DIV, MOD, UDIV, UMOD, MULH, UMULH, CLZ };
typedef struct { u64 key; u32 a, b, va, vb, v; u8 op, depth; } Node;
#define MAXNODE (1 << 19)
static Node *node; static u32 nnode;
static u32 *stamp, *memo, now;
static int is_rom;
static u32 whole;               /* how many of the lowest bits of each of r0-r3 are always 0, four bits each (config/ds/takes.csv) */

static u32 leaf(u64 key, u32 v) {
    if (!is_rom || nnode >= MAXNODE) return 0;
    Node *n = &node[nnode];
    n->key = key; n->a = n->b = n->va = n->vb = 0; n->v = v; n->op = LEAF; n->depth = 0;
    return nnode++;
}
static u32 mk(int op, u32 a, u32 b, u32 va, u32 vb, u32 v) {
    if ((!a && !b) || !is_rom || nnode >= MAXNODE) return 0;
    Node *n = &node[nnode]; int d = node[a].depth > node[b].depth ? node[a].depth : node[b].depth;
    n->op = op; n->a = a; n->b = b; n->va = va; n->vb = vb; n->v = v; n->depth = d + 1;
    n->key = a ? node[a].key : node[b].key;
    if (d > 60) { n->op = OPAQUE; n->a = n->b = 0; n->depth = 1; }
    return nnode++;
}
static u32 ror(u32 v, u32 n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
static u32 calc(int op, u32 a, u32 b) {
    switch (op) {
    case ADD: return a + b; case SUB: return a - b; case MUL: return a * b;
    case AND: return a & b; case ORR: return a | b; case EOR: return a ^ b; case BIC: return a & ~b;
    case LSL: b &= 255; return b > 31 ? 0 : a << b;
    case LSR: b &= 255; return b > 31 ? 0 : a >> b;
    case ASR: b &= 255; return (u32) ((s32) a >> (b > 31 ? 31 : b));
    case ROR: return ror(a, b);
    case SX8: return (u32) (s8) a; case SX16: return (u32) (s16) a;
    case DIV: return !b ? 0 : b == ~0u ? -a : (u32) ((s32) a / (s32) b);
    case MOD: return !b ? a : b == ~0u ? 0 : (u32) ((s32) a % (s32) b);
    case UDIV: return b ? a / b : 0; case UMOD: return b ? a % b : a;
    case MULH: return (u32) ((s64) (s32) a * (s32) b >> 32); case UMULH: return (u32) ((u64) a * b >> 32);
    case CLZ: return a ? __builtin_clz(a) : 32;
    }
    return 0;
}
static u64 ev_key; static u32 ev_val;
static u32 eval(u32 i) {
    Node *n = &node[i];
    if (n->op == LEAF) return n->key == ev_key ? ev_val : n->v;
    if (n->op == OPAQUE) return n->v;
    if (stamp[i] == now) return memo[i];
    u32 a = n->a ? eval(n->a) : n->va, b = n->b ? eval(n->b) : n->vb;
    u32 v = a == n->va && b == n->vb ? n->v : calc(n->op, a, b);
    stamp[i] = now; memo[i] = v;
    return v;
}
static void leaves(u32 i, u64 *out, u32 *val, int *n) {
    Node *p = &node[i];
    if (!i || stamp[i] == now) return;
    stamp[i] = now;
    if (p->op == LEAF || p->op == OPAQUE) {
        for (int k = 0; k < *n; k++) if (out[k] == p->key) return;
        if (*n < 6) { val[*n] = p->op == LEAF ? p->v : 0; out[(*n)++] = p->key; }
        return;
    }
    leaves(p->a, out, val, n); leaves(p->b, out, val, n);
}
/* the value of one leaf that makes node i come out as t, if the way there can be walked back; else 0 */
static u64 invert(u32 i, u32 t, u32 *val) {
    for (int guard = 0; i && guard < 70; guard++) {
        Node *n = &node[i]; u32 b = n->vb, a = n->va;
        if (n->op == LEAF) { *val = t; return n->key; }
        if (n->a) {
            switch (n->op) {
            case ADD: t -= b; break; case SUB: t += b; break; case EOR: t ^= b; break;
            case AND: t = (a & ~b) | (t & b); break; case BIC: t = (a & b) | (t & ~b); break; case ORR: t &= ~b; break;
            case LSL: b &= 31; t = t >> b | (b ? a & ~(~0u >> b) : 0); break;
            case LSR: b &= 31; t = t << b | (a & ((1u << b) - 1)); break;
            case ASR: b &= 31; t = t << b | (a & ((1u << b) - 1)); break;
            case ROR: t = ror(t, 32 - (b & 31)); break;
            case SX8: t &= 0xff; break; case SX16: t &= 0xffff; break;
            case MUL: if (!b) return 0; t = (u32) ((s32) t / (s32) b); break;
            case DIV: case UDIV: t *= b; break;
            case MOD: case UMOD: if (!b) return 0; t = a - (s32) a % (s32) b + t; break;
            case MULH: case UMULH: if (!b) return 0; t = (u32) (((s64) (s32) t << 32) / (s32) b); break;
            default: return 0;
            }
            i = n->a;
        } else {
            switch (n->op) {
            case ADD: t -= a; break; case SUB: t = a - t; break; case EOR: t ^= a; break;
            case AND: t = (b & ~a) | (t & a); break; case ORR: t &= ~a; break;
            case MUL: if (!a) return 0; t = (u32) ((s32) t / (s32) a); break;
            default: return 0;
            }
            i = n->b;
        }
    }
    return 0;
}
/* the leaf that should have been an address, when the value of node i was used as one */
static u64 pointer_in(u32 i, int depth) {
    Node *n = &node[i]; u64 k;
    if (!i || depth > 24) return 0;
    switch (n->op) {
    case LEAF: return KW(n->key) == 4 ? n->key : 0;
    case ADD:
        if (addrlike(n->va) || addrlike(n->vb)) return 0;
        k = pointer_in(n->a, depth + 1);
        return k ? k : pointer_in(n->b, depth + 1);
    case SUB: case AND: case BIC: return addrlike(n->va) ? 0 : pointer_in(n->a, depth + 1);
    }
    return 0;
}

/* ---- memory ---- */
typedef struct { u32 cur; s32 epoch; u32 wpc, nd; u8 valid, written, nw, noff, saved, seen; } Side;
typedef struct { u32 addr, init; u8 iknown, lane[4]; Side s[2]; } Cell;
#define HBITS 17
#define HSIZE (1 << HBITS)
static Cell *cells; static u32 *used, nused; static int overflow;
static Cell *stk; static u32 stk_low;
static const u32 bytemask[16] = { 0, 0xff, 0xff00, 0xffff, 0xff0000, 0xff00ff, 0xffff00, 0xffffff,
    0xff000000, 0xff0000ff, 0xff00ff00, 0xff00ffff, 0xffff0000, 0xffff00ff, 0xffffff00, 0xffffffff };

static void mem_clear(void) {
    for (u32 i = 0; i < nused; i++) memset(&cells[used[i]], 0, sizeof(Cell));
    nused = 0;
    memset(&stk[(stk_low - STACK_LO) / 4], 0, (STACK_HI - stk_low) / 4 * sizeof(Cell));
    stk_low = STACK_HI;
}

/* ---- the machine ---- */
static u32 r[16], nd[16]; static int N, Z, C, V, T; static u32 mode;
/* what the flags were made of: SUB a - b, ADD a + b, RES the result a, its carry from b */
enum { FL_NONE, FL_SUB, FL_ADD, FL_RES };
static struct { u8 kind; u32 na, nb, va, vb; } fl;
static int flagrd;                              /* the register that got the same result as the flags */
static u32 sure;                                /* argument registers written and not read since the last call */
static int ncalls, depth, stopped;              /* 1 done, 2 limit, 3 trap, 4 restart, 5 diverged, 6 no state of the program */
static long steps, limit;
static u8 *cover, *dirs, *occ, *otries; static u16 *tries, *odirs;     /* odirs: for the first times a branch is met in a run, each by itself */
static int crooked[2]; static u32 crookpc[2];
static const char *whystop; static u32 whypc;
static u32 pc, frame_top; static int idx_taint;

typedef struct { u32 ret, sp, fn, lo, hi, na, nb, va, vb; int op, tail; } Frame;
static Frame frame[MAXDEPTH + 1];
typedef struct { u32 target, args[4], live, sure, thisp, n, stack[8], pc, in; u8 ext[4]; u32 pointee[4][16]; } Call;
static Call *calls[2]; static int ncall[2];
typedef struct { u32 a, v, pc; u8 w; } Hw;
static Hw *hw[2]; static int nhw[2];
typedef struct { u32 a, n; } Poll;
static Poll poll[256]; static int npoll;
typedef struct { u32 p; int call, arg; } Esc;
static Esc esc[64]; static int nesc;
static char diverged[700];

static void drop(const char *w) { if (is_rom) { stopped = 6; whystop = w; whypc = pc; } }

static Cell *cell(u32 a) {
    u32 h, w; Cell *c; Region *g;
    a &= ~3u;
    if (is_stack(a)) {
        c = &stk[(a - STACK_LO) / 4];
        if (!c->addr) { c->addr = a | 1; if (a < stk_low) stk_low = a; }
        return c;
    }
    h = (u32) (mix(a) >> 13) & (HSIZE - 1);
    while (cells[h].addr) { if (cells[h].addr == (a | 1)) return &cells[h]; h = (h + 1) & (HSIZE - 1); }
    c = &cells[h];
    if (nused > HSIZE / 2) {                    /* the run ends here; nothing of it may stay in the table */
        static Cell none;
        overflow = 1; memset(&none, 0, sizeof none); none.addr = a | 1;
        return &none;
    }
    used[nused++] = h;
    c->addr = a | 1;
    if ((g = region(a))) {
        w = le32(world + g->off + (a - g->lo));
        /* some runs make up the program's own variables too, but never its addresses or its constants */
        if (!(plan.seed % 3 == 2 && variable[(g->off + (a - g->lo)) / 4]) || addrlike(w)) { c->init = w; c->iknown = 15; }
    } else if (a >= OURS_DATA && a < OURS_DATA + our_dsize) { c->init = le32(our_data + (a - OURS_DATA)); c->iknown = 15; }
    else if (a >= OURS_CODE && a < OURS_CODE + our_csize) { c->init = le32(our_code + (a - OURS_CODE)); c->iknown = 15; }
    return c;
}

/* The made-up effect of calls from+1 to to on the bytes of a word: some change, addresses never. It depends
 * on nothing but the address and the number of the call, so both sides see the same. */
static u8 silent[MAXCALLS + 2];                 /* calls that surely write nothing */
static u32 aged(Cell *c, u32 v, int bytes, int from, int to, u32 *nn) {
    u32 a = c->addr & ~3u;
    if (!(plan.seed & 1) || from >= to || is_stack(a) || is_hw(a) || (a >= SP0 && a < SP0 + 0x100)) return v;
    if (!c->lane[0] && !c->lane[1] && !c->lane[2] && !c->lane[3]) return v;
    if (from < to - 64) from = to - 64;
    for (int k = from + 1; k <= to; k++) {
        u32 h = (u32) mix(((u64) a << 20) ^ k ^ plan.seed * 31);
        if (h % 5 || silent[k]) continue;
        if (c->lane[0] == 4) {
            u64 key;
            if (bytes != 15 || addrlike(v)) continue;
            key = KEY(K_LATER, (u64) (a & 0x0FFFFFFF) | (u64) (k & 0xfff) << 28, 4);
            v = made(key, 4);
            if (nn) *nn = leaf(key, v);
            continue;
        }
        for (int b = 0; b < 4; b++) if (bytes >> b & 1) {
            if (c->lane[b] == 1) v ^= (h >> 8 >> b & 1) << 8 * b;
            else if (c->lane[b] == 2 && !(b & 1)) v ^= (h >> 8 >> b & 3) << 8 * b;
        }
    }
    return v;
}

/* what a call that was not run left in the frame it was given a place in */
static int left_there(u32 a, u32 *v, u32 *nn) {
    Esc *e = NULL;
    for (int i = 0; i < nesc; i++) if (esc[i].p <= a && a - esc[i].p < 0x200 && (!e || esc[i].p > e->p || (esc[i].p == e->p && esc[i].call > e->call))) e = &esc[i];
    if (!e) return 0;
    u64 k = KEY(K_OUT, (u64) e->call << 16 | e->arg << 12 | (a - e->p), 4);
    *v = made(k, 4); *nn = leaf(k, *v);
    return 1;
}

/* makes the bytes in need known to this side, and brings the word up to the present call */
static void look(Cell *c, int need, int width) {
    Side *s = &c->s[!is_rom]; u32 a = c->addr & ~3u; int miss = need & ~s->valid, unk;
    if (is_stack(a)) {
        u32 v = 0, nn = 0;
        if (!miss) return;
        if (!left_there(a, &v, &nn)) { if (idx_taint) { drop("an index leads to a part of the frame that nothing set"); } }
        if (!s->valid) { s->nd = nn; s->nw = nn ? 4 : 0; s->noff = 0; }
        s->cur = (s->cur & bytemask[s->valid]) | (v & ~bytemask[s->valid]); s->valid = 15;
        return;
    }
    unk = miss & ~c->iknown;
    if (unk) {
        if (width == 4 && !c->iknown) { c->init = made(KEY(K_MEM, a, 4), 4); c->iknown = 15; memset(c->lane, 4, 4); }
        else if (width == 2 && unk == need) {
            int off = need & 1 ? 0 : 2;
            c->init = (c->init & ~bytemask[need]) | made(KEY(K_MEM, a + off, 2), 2) << 8 * off;
            c->iknown |= need; c->lane[off] = c->lane[off + 1] = 2;
        } else for (int b = 0; b < 4; b++) if (unk >> b & 1) {
            c->init = (c->init & ~bytemask[1 << b]) | made(KEY(K_MEM, a + b, 1), 1) << 8 * b;
            c->iknown |= 1 << b; c->lane[b] = 1;
        }
    }
    if (miss) {
        u32 v, nn = 0;
        if (c->lane[0] == 4) {
            nn = leaf(KEY(K_MEM, a, 4), c->init);
            v = aged(c, c->init, 15, 0, s->epoch, &nn);
            if (!s->valid) { s->nd = nn; s->nw = nn ? 4 : 0; s->noff = 0; }
            miss = 15 & ~s->valid;
        } else v = aged(c, c->init, miss, 0, s->epoch, NULL);
        s->cur = (s->cur & ~bytemask[miss]) | (v & bytemask[miss]);
        s->valid |= miss;
    }
    if (s->epoch < ncalls) {
        u32 nn = 0, v = aged(c, s->cur, s->valid, s->epoch, ncalls, &nn);
        if (nn) { s->nd = nn; s->nw = 4; s->noff = 0; }
        s->cur = v; s->epoch = ncalls;
    }
}

static u32 plain(u32 a) { Cell *c = cell(a); look(c, 15, 4); return c->s[!is_rom].cur; }

/* the dividing unit and the unit for square roots */
static u32 math(u32 a) {
    u32 o = a & 0x3C, m = plain(0x04000280) & 3;
    if (o == 0) return (plain(a) & 0xFFFF3FFF & 0xFFFF) | (plain(0x04000298) | plain(0x0400029C) ? 0 : 0x4000);
    if (o == 0x30) return plain(a) & 0x7FFF;
    if (o >= 0x20 && o < 0x30) {
        s64 n = (s64) ((u64) plain(0x04000294) << 32 | plain(0x04000290)), d = (s64) ((u64) plain(0x0400029C) << 32 | plain(0x04000298)), q, e;
        if (m == 0) n = (s32) n;
        if (m != 2) d = (s32) d;
        if (!d) { q = n < 0 ? 1 : -1; if (m == 0) q ^= (s64) 0xFFFFFFFF00000000ull; e = n; }
        else if (d == -1) { q = (s64) (0 - (u64) n); if (m == 0) q = (u32) q == 0x80000000u ? 0x80000000ll : q; e = 0; }
        else { q = n / d; e = n % d; }
        return (u32) ((o < 0x28 ? q : e) >> (o & 4 ? 32 : 0));
    }
    if (o == 0x34) {
        u64 n = (plain(0x040002B0) & 1) ? (u64) plain(0x040002BC) << 32 | plain(0x040002B8) : plain(0x040002B8), x = 0;
        for (int b = 31; b >= 0; b--) if ((x | 1ull << b) * (x | 1ull << b) <= n) x |= 1ull << b;
        return (u32) x;
    }
    return plain(a);
}

static u32 load(u32 a, int width, u32 *nn) {
    u32 v; Cell *c; Side *s; int off = a & 3, need;
    *nn = 0;
    if (a & (width - 1)) { crooked[!is_rom]++; crookpc[!is_rom] = pc; }
    if (is_rom && is_ours(a)) { drop("a made-up address outside the program"); return 0; }
    if (width == 2) off &= 2;
    if (is_math(a)) {
        v = math(a & ~3u);
        c = cell(a); v = width == 4 ? v : width == 2 ? v >> 8 * off & 0xffff : v >> 8 * off & 0xff;
        *nn = mk(OPAQUE, cell(0x04000294)->s[!is_rom].nd ? cell(0x04000294)->s[!is_rom].nd : cell(0x04000290)->s[!is_rom].nd, cell(0x04000298)->s[!is_rom].nd, 0, 0, v);
        return v;
    }
    if (is_hw(a)) {                             /* a register that is waited for changes in the end */
        int i = 0;
        while (i < npoll && poll[i].a != a) i++;
        if (i == npoll && npoll < 256) { poll[npoll].a = a; poll[npoll++].n = 0; }
        if (i < npoll && ++poll[i].n > 12) {
            v = (u32) mix(KEY(9, a, width) ^ (u64) poll[i].n * 0x10001 ^ plan.seed);
            return width == 4 ? v : width == 2 ? v & 0xffff : v & 0xff;
        }
    }
    if (width == 4) off = 0;
    c = cell(a); s = &c->s[!is_rom];
    need = width == 4 ? 15 : width == 2 ? 3 << off : 1 << off;
    look(c, need, width);
    if (is_stack(a)) s->seen = 1;
    if (width == 4) {
        if (s->nw == 4) *nn = s->nd;
        if (a & 3) { v = ror(s->cur, 8 * (a & 3)); *nn = mk(ROR, *nn, 0, s->cur, 8 * (a & 3), v); return v; }
        return s->cur;
    }
    /* half of a place in the frame read as a number: objects that overlap by chance */
    if (s->written == 15 && is_stack(s->cur)) drop("half of a stack address is read as a number");
    v = width == 2 ? s->cur >> 8 * off & 0xffff : s->cur >> 8 * off & 0xff;
    if (!(s->written & need) && c->lane[off] == width) *nn = leaf(KEY(K_MEM, (a & ~3u) + off, width), v);
    else if (s->nw == width && s->noff == off) *nn = s->nd;
    else if (s->nw == 4 && s->nd) {
        u32 t = s->nd, x = s->cur;
        if (off) { t = mk(LSR, t, 0, x, 8 * off, x >> 8 * off); x >>= 8 * off; }
        *nn = mk(AND, t, 0, x, width == 2 ? 0xffff : 0xff, v);
    }
    return v;
}

static void log_hw(u32 a, u32 v, int w) {
    int k = !is_rom;
    if (nhw[k] < MAXCALLS) { Hw *h = &hw[k][nhw[k]++]; h->a = a; h->v = v; h->w = w; h->pc = pc; }
}

static void store(u32 a, u32 v, int width, u32 nn) {
    Cell *c; Side *s; int off = a & 3, need;
    if (a & (width - 1)) { crooked[!is_rom]++; crookpc[!is_rom] = pc; }
    if (is_rom && is_ours(a)) { drop("a made-up address outside the program"); return; }
    if (is_hw(a) && !is_math(a)) {
        log_hw(a & ~(width - 1u), width == 4 ? v : width == 2 ? v & 0xffff : v & 0xff, width);
        for (int i = 0; i < npoll; i++) if ((poll[i].a & ~3u) == (a & ~3u)) poll[i].n = 0;
    }
    /* The ROM's own code writes past its frame, over its caller's: a count or an index no real caller
     * gives. Ours alone doing so is a difference. */
    if (a >= frame_top && a < SP0 + 0x4000) { if (is_rom) { drop("writes over the caller's frame"); return; } }
    if (width == 4) off = 0; else if (width == 2) off &= 2;
    c = cell(a); s = &c->s[!is_rom];
    if (s->saved && is_stack(a)) { if (is_rom) { drop("writes over a saved register"); return; } }
    if (width == 4) need = 15;
    else if (width == 2) { v = (v & 0xffff) << 8 * off; need = 3 << off; }
    else { v = (v & 0xff) << 8 * off; need = 1 << off; }
    if (width != 4) { if (!is_stack(a)) look(c, 0, width); }
    s->epoch = ncalls;
    s->cur = (s->cur & ~bytemask[need]) | (v & bytemask[need]);
    s->valid |= need; s->written |= need; s->seen = 0;
    s->wpc = pc;
    s->nd = nn; s->nw = nn ? width : 0; s->noff = off;
}

/* A frame is given back: what it held is nobody's any more. Code that reads a variable it never set would
 * find there what earlier calls left, which no two compilations share: it finds 0 instead. */
static void setsp(u32 v) {
    if (is_stack(r[13]) && v > r[13] && v <= STACK_HI) {
        for (u32 a = r[13] & ~3u; a < v; a += 4) { Side *s = &stk[(a - STACK_LO) / 4].s[!is_rom]; memset(s, 0, sizeof *s); }
        for (int i = 0; i < nesc; ) if (esc[i].p < v) esc[i] = esc[--nesc]; else i++;
    }
    r[13] = v;
}

static u32 final_word(Cell *c, int rom_side) {
    int keep = is_rom; u32 v;
    is_rom = rom_side; look(c, 15, 1); v = c->s[!rom_side].cur; is_rom = keep;
    return v;
}

/* the address of an access whose base and index are registers a and b (b may be 16: none) */
static u32 address(int a, u32 b, u32 nb) {
    u32 v = r[a] + b, ns = mk(ADD, nd[a], nb, r[a], b, v); u64 k;
    idx_taint = nb && (is_stack(r[a]) || is_stack(b));
    if (!is_rom || !ns) return v;
    if (addrlike(r[a]) || addrlike(b)) {
        if (is_stack(v) && !is_stack(r[a]) && !is_stack(b)) drop("a made-up index leads into the stack");
        return v;
    }
    if ((k = pointer_in(ns, 0))) {
        int fresh = !ptrk_has(k);
        ptrk_add(k);
        if (ov_set(&plan, k, gen_ptr(k)) || fresh) { stopped = 4; return v; }
        drop("too many addresses to make up"); return v;
    }
    if (is_hw(v) || is_stack(v)) drop("a made-up number is used as an address");
    return v;
}

/* ---- queued runs ---- */
static Plan *queue; static int qh, qt, qcap = 3000;
/* Besides, a walk: in each run one branch, picked at random, is turned the other way though both have been
 * seen, and the next run starts from there. So the runs come to code behind many conditions at once. */
static Plan stray; static int strayed, astray; static u32 asked, pick;
/* what start() leaves in a register that nothing has set: no value of the program may be made to match it */
static int unset(u32 v) { return v - 0x5BFFFFFF < 18; }
static int propose(u32 at, int want, u64 key, u32 val) {
    int w = KW(key);
    if (unset(val) || (w == 4 && fl.kind == FL_SUB && (unset(fl.va) || unset(fl.vb)))) return 0;
    if (astray && key) {
        if (w == 1) val &= 0xff; else if (w == 2) val &= 0xffff;
        memcpy(&stray, &plan, sizeof(Plan));
        return strayed = ov_set(&stray, key, val);
    }
    if (!key || qt >= qcap || tries[2 * at + want] > 30) return 0;
    if (w == 1) val &= 0xff; else if (w == 2) val &= 0xffff;
    memcpy(&queue[qt], &plan, sizeof(Plan));
    if (!ov_set(&queue[qt], key, val)) return 0;
    tries[2 * at + want]++;
    qt++;
    return 1;
}
static int cond_of(int c, int n, int z, int cc, int v) {
    switch (c >> 1) {
    case 0: n = z; break; case 1: n = cc; break; case 2: break; case 3: n = v; break;
    case 4: n = cc && !z; break; case 5: n = n == v; break; case 6: n = !z && n == v; break; default: return 1;
    }
    return n ^ (c & 1);
}
static int would(int cond, u64 key, u32 val) {
    u32 a, b, x; int n, z, c = C, v = V;
    if (KW(key) == 1) val &= 0xff; else if (KW(key) == 2) val &= 0xffff;
    now++; ev_key = key; ev_val = val;
    a = fl.na ? eval(fl.na) : fl.va; b = fl.nb ? eval(fl.nb) : fl.vb;
    if (fl.kind == FL_SUB) { x = a - b; c = a >= b; v = ((a ^ b) & (a ^ x)) >> 31; }
    else if (fl.kind == FL_ADD) { x = a + b; c = x < a; v = (~(a ^ b) & (a ^ x)) >> 31; }
    else { x = a; if (fl.nb) c = b & 1; }
    n = x >> 31; z = !x;
    return cond_of(cond, n, z, c, v);
}
/* A run in which node n comes out as t. Asked for a few times only for each place in the code: a limit is right
 * only when the values next to it go the right way, and a bit shifted out of the word shows nothing. */
static u8 *aimed;
static void aim(u32 at, u32 n, u32 t, int most) {
    u32 v; u64 k;
    if (!n || qt >= qcap || aimed[at] >= most || !(k = invert(n, t, &v))) return;
    if (unset(t) || unset(v)) return;
    if (KW(k) == 1) v &= 0xff; else if (KW(k) == 2) v &= 0xffff;
    now++; ev_key = k; ev_val = v;
    if (eval(n) != t) return;
    memcpy(&queue[qt], &plan, sizeof(Plan));
    if (ov_set(&queue[qt], k, v)) { qt++; aimed[at]++; }
}
static void solve(u32 at, int cond, int taken) {
    u64 ks[6]; u32 vs[6], v; int n = 0, got = 0, want = !taken; u64 k;
    if (fl.kind == FL_NONE || !(fl.na | fl.nb)) return;
    if ((cond > 7 || cond == 2 || cond == 3) && (fl.kind == FL_SUB || fl.kind == FL_ADD) && !aimed[at])
        for (int e = 0; e < 3; e++) {
            u32 d = e == 2 ? -1 : e;
            if (fl.na) aim(at, fl.na, (fl.kind == FL_SUB ? fl.vb : -fl.vb) + d, 6);
            else aim(at, fl.nb, (fl.kind == FL_SUB ? fl.va : -fl.va) + d, 6);
        }
    astray = asked++ == pick;
    if (!astray && (dirs[at] >> want & 1 || tries[2 * at + want] > 30)) {
        int o = occ[at];
        if (o > 7 || odirs[at] >> (2 * o + want) & 1 || otries[at * 16 + 2 * o + want] > 1 || qt - qh > 200) return;
        otries[at * 16 + 2 * o + want]++;
        if (tries[2 * at + want] > 30) tries[2 * at + want] = 30;
    }
    /* the number of a case: every one of them */
    if (!astray && (cond == 4 || cond == 5) && fl.kind == FL_SUB && fl.na && !fl.nb && fl.vb > 15 && !(dirs[at] & 4)) {       /* or counted from its lowest */
        dirs[at] |= 4;
        for (u32 i = 0; i <= 15 && qt < qcap; i++) if ((k = invert(fl.na, fl.vb + i, &v))) {
            now++; ev_key = k; ev_val = v;
            if (eval(fl.na) == fl.vb + i) { memcpy(&queue[qt], &plan, sizeof(Plan)); if (ov_set(&queue[qt], k, v)) qt++; }
        }
    }
    if (!astray && (cond == 8 || cond == 9 || cond == 2 || cond == 3) && fl.kind == FL_SUB && fl.na && !fl.nb && fl.vb > 1 && fl.vb <= 200 && !(dirs[at] & 4)) {
        dirs[at] |= 4;
        for (u32 i = 0; i <= fl.vb && qt < qcap; i++) if ((k = invert(fl.na, i, &v))) {
            now++; ev_key = k; ev_val = v;
            if (eval(fl.na) == i) { memcpy(&queue[qt], &plan, sizeof(Plan)); if (ov_set(&queue[qt], k, v)) qt++; }
        }
    }
#define TRY(key, val) do { u32 x_ = (val); if (want == would(cond, key, x_)) got += propose(at, want, key, x_); } while (0)
    for (int d = 0; d < 3 && got < 2; d++) {
        u32 e = d == 2 ? -1 : d;
        if (fl.na && (k = invert(fl.na, (fl.kind == FL_SUB ? fl.vb : fl.kind == FL_ADD ? -fl.vb : 0) + e, &v))) TRY(k, v);
        if (fl.nb && fl.kind != FL_RES && (k = invert(fl.nb, (fl.kind == FL_SUB ? fl.va : -fl.va) + e, &v))) TRY(k, v);
        if (fl.nb && fl.kind == FL_RES && d < 2 && (k = invert(fl.nb, d, &v))) TRY(k, v);
    }
    now++;
    leaves(fl.na, ks, vs, &n); leaves(fl.nb, ks, vs, &n);
    for (int i = 0; i < n && got < 4; i++) {
        int more = got + 1; u64 h = mix(steps ^ plan.seed * 977 ^ qt);
        for (u32 j = 0; j < 8 && got < more; j++) TRY(ks[i], (h >> 60) + j * 5 & 15);
        for (u32 j = 0; j < (u32) KW(ks[i]) * 8 && got < more; j++) TRY(ks[i], vs[i] ^ 1u << ((j + h) % (KW(ks[i]) * 8)));
        for (u32 j = 0; j < 12 && got < more; j++) TRY(ks[i], gen_int(h + j, 32));
        for (u32 j = 0; j < nconst && j < 40 && got < more; j++) TRY(ks[i], consts[j] + (h >> j % 32 & 1));
    }
    if (!got) for (int i = 0; i < n && i < 3; i++) { u64 h = mix(steps + i * 77 + qt); propose(at, want, ks[i], h & 1 ? gen_int(h, 32) : (u32) (h >> 8 & 7)); }
}
#define INFN (is_rom && pc >= fn_addr && pc < fn_end)
/* asks for a condition: the flags are read; at a branch or a conditional instruction the other way is looked for */
static int cond_now(int c) {
    int t = cond_of(c, N, Z, C, V);
    if (flagrd >= 0) { sure &= ~(1u << flagrd); flagrd = -1; }
    if (INFN) { u32 at = (pc - fn_addr) / 2; dirs[at] |= 1 << t; solve(at, c, t); if (occ[at] < 8) { odirs[at] |= 1 << (2 * occ[at] + t); occ[at]++; } }
    return t;
}

/* ---- comparing values ---- */
static Sym *sym_of(u32 a) { for (u32 i = 0; i < nsyms; i++) if (a >= syms[i].at && a <= syms[i].at + syms[i].size) return &syms[i]; return NULL; }
static int same_value_(u32 x, u32 o, int deep) {
    Sym *y; u32 b; Region *g;
    if (x == o) return 1;
    if (is_stack(x) && is_stack(o)) return 1;
    if (o < OURS_DATA || o > OURS_DATA + our_dsize || deep > 3 || !(y = sym_of(o))) return 0;
    b = x - (o - y->at);                        /* where the whole of it would lie in the ROM */
    if (!(g = region(b)) || b + y->size > g->hi) return 0;
    for (u32 i = 0; i < y->size; ) {
        const u8 *p = world + g->off + (b - g->lo) + i, *q = our_data + (y->at - OURS_DATA) + i;
        if (!((b + i | y->at + i) & 3) && i + 4 <= y->size) { if (!same_value_(le32(p), le32(q), deep + 1)) return 0; i += 4; }
        else { if (*p != *q) return 0; i++; }
    }
    return 1;
}
/* two registers that nothing has set hold what they hold: which of them the compiler took says nothing */
static int nothing(u32 v) { return (v & ~15u) == 0x5C000000 || (v & ~15u) == 0x5A000000; }
static int same_value(u32 x, u32 o) { return same_value_(x, o, 0) || (nothing(x) && nothing(o)); }
static int narrow_same(u32 x, u32 o, int w) { return w == 1 ? !((x ^ o) & 0xff) : w == 2 ? !((x ^ o) & 0xffff) : same_value(x, o); }

/* the bytes of a string either side may name */
static int text_at(u32 p, u8 *t, int n) {
    Region *g = region(p);
    for (int i = 0; i < n; i++, p++) {
        t[i] = g && p < g->hi ? world[g->off + (p - g->lo)] : p >= OURS_DATA && p < OURS_DATA + our_dsize ? our_data[p - OURS_DATA] : 0;
        if (!t[i]) return i;
    }
    return 0;
}
/* how many argument words a print call has, by its format in argument idx; 0 when it cannot be read */
static int printed(int idx) {
    u8 t[256]; int n = idx + 1;
    if (!text_at(r[idx], t, 255)) return 0;
    t[255] = 0;
    for (int i = 0; t[i]; i++) if (t[i] == '%') {
        int l = 0;
        for (i++; t[i] && !strchr("%cdiouxXpsfeEgGn", t[i]); i++) { if (t[i] == '*') n++; if (t[i] == 'l') l++; }
        if (!t[i]) break;
        if (t[i] == '%') continue;
        n += strchr("feEgG", t[i]) || l > 1 ? 2 : 1;
    }
    return n;
}

/* ---- calls ---- */
static u32 own_off(u32 p) { return p - (OURS_CODE + our_entry); }
static void at_text(char *b, u32 rp, u32 op) {
    b += sprintf(b, rp ? "at %08X" : "nowhere", rp);
    if (is_ours(op)) sprintf(b, ", ours +%X", own_off(op)); else sprintf(b, ", ours in %08X", op);
}
static void differs(const char *what, int i, Call *a, Call *b, u32 x, u32 o) {
    char w[80]; at_text(w, a ? a->pc : 0, b->pc);
    snprintf(diverged, sizeof diverged, "call %d to %08X (%s): %s is %08X, ours %08X", i + 1, b->target, w, what, x, o);
    stopped = 5;
}
static void compare_call(int k) {
    static const char *rn[4] = { "r0", "r1", "r2", "r3" };
    Call *b = &calls[1][k], *a = &calls[0][k]; char w[120]; Info *f = info_at(b->target & ~1u);
    if (k >= ncall[0] || !same_value(a->target, b->target)) {
        at_text(w, k < ncall[0] ? a->pc : 0, b->pc);
        if (k < ncall[0]) snprintf(diverged, sizeof diverged, "call %d (%s): rom calls %08X, ours %08X", k + 1, w, a->target, b->target);
        else snprintf(diverged, sizeof diverged, "call %d (%s): rom makes only %d calls, ours also calls %08X", k + 1, w, ncall[0], b->target);
        stopped = 5; return;
    }
    for (int i = 0; i < 4; i++) {
        int cmp = a->live >> i & 1;
        if (!cmp && !((b->live >> i) & 1)) cmp = (a->sure | b->sure) >> i & 1 || (i == 0 && a->thisp);
        if (!cmp || a->args[i] == b->args[i]) continue;
        if (!narrow_same(a->args[i], b->args[i], f ? f->width[i] : 0)) {
            char q[60]; snprintf(q, sizeof q, "%s%s", rn[i], a->live >> i & 1 ? "" : !(b->sure >> i & 1) ? " (not set by ours?)" : !(a->sure >> i & 1) ? " (not set by the rom?)" : "");
            differs(q, k, a, b, a->args[i], b->args[i]); return;
        }
        if (is_stack(a->args[i]) && a->ext[i] && b->ext[i]) for (int j = 0; j < (shallow ? 16 : 3) && j < a->ext[i] && j < b->ext[i]; j++)
            if ((!j || a->ext[i] == b->ext[i]) && !same_value(a->pointee[i][j], b->pointee[i][j])) {
                char q[60]; snprintf(q, sizeof q, "the word at %s+%d", rn[i], 4 * j);
                differs(q, k, a, b, a->pointee[i][j], b->pointee[i][j]); return;
            }
    }
    for (u32 i = 0; i < a->n && i < b->n; i++) if (!narrow_same(a->stack[i], b->stack[i], f ? f->more >> 2 * i & 3 : 0)) {
        char q[40]; snprintf(q, sizeof q, "stack argument %d", i);
        differs(q, k, a, b, a->stack[i], b->stack[i]); return;
    }
}

static void own_range(u32 a, u32 *lo, u32 *hi) {
    Fn *f;
    if (is_ours(a)) { *lo = OURS_CODE; *hi = OURS_DATA; return; }
    for (u32 i = 0; i < nlib; i++) if (a >= lib[i].lo && a < lib[i].hi) { *lo = lib[i].lo; *hi = lib[i].hi; return; }
    f = fn_at(a);
    *lo = a; *hi = f ? f->end : a + 2;
}
static void made_results(void) {
    u64 k = KEY(K_RET, ncalls, 4);
    r[0] = made(k, 4); nd[0] = leaf(k, r[0]);
    r[1] = gen_int(k + 7, 32); nd[1] = 0;
    r[2] = 0x5A000002; r[3] = 0x5A000003; r[12] = 0x5A00000C; nd[2] = nd[3] = nd[12] = 0;
    sure = 0; flagrd = -1; fl.kind = FL_NONE;
}

/* a call to target, back to ret: 1 when the callee's code is to be run (pc is set), 0 when it was made up */
static int do_call(u32 target, u32 ret, u32 tnode) {
    u32 t = target & ~1u; Fn *fn = fn_at(t); Info *f = info_at(t); int s = !is_rom, run = 0, stackarg = 0;
    u32 live = f ? f->live : 0, soft = f ? f->soft : 15, nst = f ? f->nstack : 0;
    if (f && f->print) {
        int n = printed(f->print - 1);
        if (!n) n = f->print;
        live = (1u << (n > 4 ? 4 : n)) - 1; nst = n > 4 ? n > 12 ? 8 : n - 4 : 0; soft = 0;
    }
    for (int i = 0; i < 4; i++) if (((live | (soft & sure)) >> i & 1 || (!f && i == 0)) && is_stack(r[i])) stackarg = 1;
    for (u32 i = 0; i < nst && i < 8 && !stackarg; i++) { u32 x; stackarg = is_stack(load(r[13] + 4 * i, 4, &x)); }
    if (in_lib(t)) run = 1;
    else if (is_ours(t)) run = 1;
    else if (fn && fn->flags & F_RUN) run = 1;
    else if (fn && !(fn->flags & F_NEVER)) run = stackarg && depth < 8 && !shallow;
    if (run && depth >= MAXDEPTH) run = 0;
    if (run) {
        Frame *g = &frame[depth++];
        g->ret = ret; g->tail = 0; g->sp = r[13]; g->fn = t; g->op = fn ? fn->flags >> 8 : 0;
        own_range(t, &g->lo, &g->hi);
        g->na = nd[0]; g->nb = nd[1]; g->va = r[0]; g->vb = r[1];
        if (f) sure &= live;
        r[14] = ret; nd[14] = 0; T = target & 1; pc = t;
        return 1;
    }
    if (ncall[s] >= MAXCALLS) { stopped = 2; whystop = "too many calls"; whypc = pc; return 0; }
    Call *c = &calls[s][ncall[s]];
    memset(c, 0, sizeof *c);
    c->target = target; c->live = live; c->sure = sure & soft & 15; c->pc = pc; c->in = depth ? frame[0].fn : 0;
    for (int i = 0; i < 4; i++) c->args[i] = r[i];
    /* r0 is the object when the target came out of the table that its first word names */
    if (!f && is_rom && tnode && node[tnode].op == LEAF && node[tnode].key >> 60 == K_MEM && addrlike(r[0]) && !(r[0] & 3) && !is_stack(r[0])) {
        u32 vt = cell(r[0])->s[0].cur, from = (u32) node[tnode].key & ~3u;
        c->thisp = cell(r[0])->s[0].valid == 15 && from >= vt && from - vt < 0x400;
    }
    c->n = nst < 8 ? nst : 8;
    for (u32 i = 0; i < c->n; i++) { u32 x; c->stack[i] = load(r[13] + 4 * i, 4, &x); }
    if (!f && (sure & 8)) for (u32 i = 0; i < 8; i++) {         /* words put where arguments go and not read since */
        Side *q; u32 a = r[13] + 4 * i;
        if (!is_stack(a)) break;
        q = &cell(a)->s[s];
        if (q->written != 15 || q->saved || q->seen || q->epoch != ncalls) break;
        c->stack[c->n++] = q->cur;
    }
    for (int i = 0; i < 4; i++) if (is_stack(r[i])) for (int j = 0; j < 40; j++) {
        u32 a = r[i] + 4 * j; Side *q;
        if (!is_stack(a) || (a & 3)) break;
        q = &cell(a)->s[s];
        if (q->written != 15 || q->saved) break;
        if (j < 16) c->pointee[i][j] = q->cur;
        c->ext[i] = j + 1;
    }
    ncall[s]++; ncalls++; silent[ncalls] = f && f->more >> 16 & 1;
    if (!is_rom) { compare_call(ncall[1] - 1); if (stopped) return 0; }
    for (int i = 0; i < 4; i++) if (is_stack(r[i]) && nesc < 64) { esc[nesc].p = r[i]; esc[nesc].call = ncalls; esc[nesc++].arg = i; }
    made_results();
    return 0;
}

static u32 cur_lo, cur_hi;
static void where(void) {
    if (depth) { cur_lo = frame[depth - 1].lo; cur_hi = frame[depth - 1].hi; }
    else if (is_rom) { cur_lo = fn_addr; cur_hi = fn_end; }
    else { cur_lo = OURS_CODE; cur_hi = OURS_DATA; }
}
/* pc goes to t, whose lowest bit says Thumb: a return, a jump, or a call that does not come back here */
static void go_to(u32 t, u32 tnode) {
    for (int guard = 0; guard < 64; guard++) {
        u32 a = t & ~1u;
        if (a == MAGIC_RA) { stopped = 1; return; }
        if (depth && t == frame[depth - 1].ret && r[13] == frame[depth - 1].sp) {
            Frame *g = &frame[--depth];
            if (g->op) {
                int sg = g->op == 1;
                nd[0] = mk(sg ? DIV : UDIV, g->na, g->nb, g->va, g->vb, r[0]);
                nd[1] = mk(sg ? MOD : UMOD, g->na, g->nb, g->va, g->vb, r[1]);
            }
            if (g->tail) { tnode = 0; continue; }          /* back to where its caller was to go */
            where(); T = t & 1; pc = a;
            return;
        }
        if (a >= cur_lo && a < cur_hi && a != cur_lo) { T = t & 1; pc = a; return; }
        if (a == cur_lo && is_ours(a)) { T = t & 1; pc = a; return; }
        if (a != cur_lo && !fn_at(a) && region(a) && !tnode) { T = t & 1; pc = a; return; }
        /* another function takes over */
        { u32 back = r[14]; if (do_call(t, back, tnode)) { frame[depth - 1].tail = 1; where(); return; } if (stopped) return; t = back; tnode = 0; }
    }
    stopped = 3; whystop = "lost its way"; whypc = pc;
}
static void branch(u32 t) {
    if ((t & ~1u) >= cur_lo && (t & ~1u) < cur_hi) pc = t & ~1u; else go_to(t, 0);
}
static void call(u32 target, u32 ret, u32 tnode) {
    u32 back = ret & ~1u; int t = ret & 1;
    /* a long jump inside the function itself */
    if (!depth && (is_rom ? target > (fn_addr | 1) && target < fn_end && !fn_at(target & ~1u)
                          : target > (OURS_CODE + our_entry | 1) && target < OURS_CODE + our_entry + our_size)) { r[14] = ret; pc = target & ~1u; T = target & 1; return; }
    if (do_call(target, ret, tnode)) { where(); return; }
    if (stopped) return;
    r[14] = ret; pc = back; T = t;
}

static const u8 *fetch(u32 a, int n) {
    static u32 lo, hi; static const u8 *p;
    Region *g;
    if (a >= lo && a + n <= hi) return p + (a - lo);
    if (a >= OURS_CODE && a + n <= OURS_CODE + our_csize) { lo = OURS_CODE; hi = OURS_CODE + our_csize; p = our_code; return p + (a - lo); }
    if ((g = region(a)) && a + n <= g->hi) { lo = g->lo; hi = g->hi; p = world + g->off; return p + (a - lo); }
    stopped = 3; whystop = "goes where there is no code"; whypc = a;
    return NULL;
}

/* ---- instructions ---- */
#define RD(i) (sure &= ~(1u << (i)), r[i])
static void W(int i, u32 v, u32 n) {
    if (i == 13) { setsp(v); nd[13] = n; return; }
    r[i] = v; nd[i] = n;
    sure |= 1u << i;
    if (flagrd == i) flagrd = -1;
}
static void nz(u32 v, u32 n, int rd) { N = v >> 31; Z = !v; fl.kind = FL_RES; fl.na = n; fl.va = v; fl.nb = 0; fl.vb = 0; flagrd = rd < 4 ? rd : -1; }
static void carry(int c, u32 cn) { C = c; fl.nb = cn; fl.vb = c; }
static u32 add_f(u32 a, u32 b, u32 na, u32 nb, int rd) {
    u32 x = a + b; N = x >> 31; Z = !x; C = x < a; V = (~(a ^ b) & (a ^ x)) >> 31;
    fl.kind = FL_ADD; fl.na = na; fl.nb = nb; fl.va = a; fl.vb = b; flagrd = rd < 4 ? rd : -1;
    return x;
}
static u32 sub_f(u32 a, u32 b, u32 na, u32 nb, int rd) {
    u32 x = a - b; N = x >> 31; Z = !x; C = a >= b; V = ((a ^ b) & (a ^ x)) >> 31;
    fl.kind = FL_SUB; fl.na = na; fl.nb = nb; fl.va = a; fl.vb = b; flagrd = rd < 4 ? rd : -1;
    return x;
}
static u32 adc_f(u32 a, u32 b, u32 na, u32 nb, int rd) {
    u64 q = (u64) a + b + C; u32 x = (u32) q, n = mk(ADD, na, nb, a, b, a + b);
    if (C) n = mk(ADD, n, 0, a + b, 1, x);
    V = (~(a ^ b) & (a ^ x)) >> 31; nz(x, n, rd); C = q >> 32; fl.nb = 0; fl.vb = C;
    return x;
}
static u32 sbc_f(u32 a, u32 b, u32 na, u32 nb, int rd) {
    u32 c = C, x = a - b - !c;
    C = (u64) a >= (u64) b + !c; V = ((a ^ b) & (a ^ x)) >> 31; N = x >> 31; Z = !x;
    fl.kind = FL_SUB; fl.na = na; fl.nb = nb; fl.va = a; fl.vb = b; flagrd = rd < 4 ? rd : -1;
    return x;
}
static u32 bit_of(u32 n, u32 v, int b) { u32 s = v >> b; n = mk(LSR, n, 0, v, b, s); return mk(AND, n, 0, s, 1, s & 1); }

/* a shift by a register or a number: value, its expression, the carry and its expression */
typedef struct { u32 v, n, cn; int c; } Sh;
static Sh shift(int ty, u32 v, u32 n, u32 by, u32 nb, int imm) {
    Sh s; s.cn = 0; s.c = C;
    if (imm && !by) {
        if (ty == 0) { s.v = v; s.n = n; return s; }
        if (ty == 3) { s.v = (u32) C << 31 | v >> 1; s.n = mk(OPAQUE, n, 0, v, 0, s.v); s.c = v & 1; s.cn = bit_of(n, v, 0); return s; }
        by = 32;
    }
    by &= 255;
    if (nb && by > 31 && INFN) aim((pc - fn_addr) / 2, nb, (u32) (mix(pc ^ steps ^ plan.seed) & 15), 3);
    if (!by) { s.v = v; s.n = n; return s; }
    s.v = calc(LSL + ty, v, by); s.n = mk(LSL + ty, n, nb, v, by, s.v);
    if (ty == 0) { s.c = by > 32 ? 0 : v >> (32 - by) & 1; if (by <= 32) s.cn = bit_of(n, v, 32 - by); }
    else if (ty == 1) { s.c = by > 32 ? 0 : by == 32 ? v >> 31 : v >> (by - 1) & 1; if (by <= 32) s.cn = bit_of(n, v, by - 1); }
    else if (ty == 2) { s.c = by > 31 ? v >> 31 : v >> (by - 1) & 1; s.cn = bit_of(n, v, by > 31 ? 31 : by - 1); }
    else s.c = s.v >> 31;
    return s;
}

static void loaded(int rd, u32 a, int kind) {                   /* kind: 4 word, 2, 1, -2, -1 */
    u32 n, v;
    if (stopped) return;
    v = load(a, kind < 0 ? -kind : kind, &n);
    if (kind == -1) { u32 x = (u32) (s8) v; n = mk(SX8, n, 0, v, 0, x); v = x; }
    if (kind == -2) { u32 x = (u32) (s16) v; n = mk(SX16, n, 0, v, 0, x); v = x; }
    if (rd == 15) { go_to(v, n); return; }
    W(rd, v, n);
}

static void swi(int num) {
    int s = !is_rom; Call *c; u32 live = (const u32[]) { 7, 1, 1, 1, 3, 0, 0, 3, 3, 3, 3, 7, 7, 1, 7, 1 }[num & 15];
    if (num == 9) {
        s32 a = RD(0), b = RD(1), q = b == 0 ? 0 : b == -1 ? (s32) (0 - (u32) a) : a / b, m = b == 0 || b == -1 ? 0 : a % b; u32 na = nd[0], nb = nd[1];
        W(0, q, mk(DIV, na, nb, a, b, q)); W(1, m, mk(MOD, na, nb, a, b, m)); W(3, q < 0 ? -q : q, 0); sure &= ~11u;
        return;
    }
    if (ncall[s] >= MAXCALLS) { stopped = 2; whystop = "too many calls"; whypc = pc; return; }
    c = &calls[s][ncall[s]++]; memset(c, 0, sizeof *c);
    c->target = 0xF0000000u | num; c->live = live; c->pc = pc;
    for (int i = 0; i < 4; i++) c->args[i] = r[i];
    ncalls++;
    if (!is_rom) { compare_call(ncall[1] - 1); if (stopped) return; }
    { u32 k2 = r[2], n2 = nd[2], k12 = r[12]; made_results(); r[2] = k2; nd[2] = n2; r[12] = k12; }
}

static void thumb(u32 h) {
    int rd = h & 7, rs = h >> 3 & 7, rn = h >> 6 & 7, im = h >> 6 & 31, r8 = h >> 8 & 7; u32 next = pc + 2, a, b, x, na, nb, a8;
    Sh s;
    switch (h >> 11) {
    case 0: case 1: case 2:
        a = RD(rs); s = shift(h >> 11, a, nd[rs], im, 0, 1);
        nz(s.v, s.n, rd); if (im || h >> 11) carry(s.c, s.cn);
        { int f = flagrd; W(rd, s.v, s.n); flagrd = f; }
        break;
    case 3:
        a = RD(rs); na = nd[rs];
        if (h >> 10 & 1) b = rn, nb = 0; else b = RD(rn), nb = nd[rn];
        x = h >> 9 & 1 ? sub_f(a, b, na, nb, rd) : add_f(a, b, na, nb, rd);
        { int f = flagrd; W(rd, x, !nb && !b ? na : mk(h >> 9 & 1 ? SUB : ADD, na, nb, a, b, x)); flagrd = f; }
        if ((h >> 10 & 1) && b && rd == rs) sure &= ~(1u << rd);
        break;
    case 4: nz(h & 255, 0, r8); { int f = flagrd; W(r8, h & 255, 0); flagrd = f; } break;
    case 5: sub_f(RD(r8), h & 255, nd[r8], 0, 9); break;
    case 6: case 7:
        a = RD(r8); na = nd[r8]; a8 = h & 255;
        x = h >> 11 & 1 ? sub_f(a, a8, na, 0, r8) : add_f(a, a8, na, 0, r8);
        { int f = flagrd; W(r8, x, mk(h >> 11 & 1 ? SUB : ADD, na, 0, a, a8, x)); flagrd = f; }
        sure &= ~(1u << r8);
        break;
    case 8:
        if (!(h >> 10 & 1)) {
            int op = h >> 6 & 15, f;
            b = RD(rs); nb = nd[rs]; na = op == 9 || op == 15 ? 0 : nd[rd];
            a = op == 9 || op == 15 ? r[rd] : RD(rd);
            switch (op) {
            case 0: x = a & b; nz(x, mk(AND, na, nb, a, b, x), rd); break;
            case 1: x = a ^ b; nz(x, mk(EOR, na, nb, a, b, x), rd); break;
            case 2: case 3: case 4: case 7: s = shift(op == 7 ? 3 : op - 2, a, na, b, nb, 0); x = s.v; nz(x, s.n, rd); if (b & 255) carry(s.c, s.cn); break;
            case 5: x = adc_f(a, b, na, nb, rd); break;
            case 6: x = sbc_f(a, b, na, nb, rd); break;
            case 8: x = a & b; nz(x, mk(AND, na, nb, a, b, x), 9); break;
            case 9: x = sub_f(0, b, 0, nb, rd); break;
            case 10: sub_f(a, b, na, nb, 9); break;
            case 11: add_f(a, b, na, nb, 9); break;
            case 12: x = a | b; nz(x, mk(ORR, na, nb, a, b, x), rd); break;
            case 13: x = a * b; nz(x, mk(MUL, na, nb, a, b, x), rd); break;
            case 14: x = a & ~b; nz(x, mk(BIC, na, nb, a, b, x), rd); break;
            case 15: x = ~b; nz(x, mk(EOR, nb, 0, b, ~0u, x), rd); break;
            }
            if (op == 8 || op == 10 || op == 11) break;
            f = flagrd;
            W(rd, x, fl.kind == FL_RES ? fl.na : mk(SUB, na, nb, op == 9 ? 0 : a, b, x)); flagrd = f;
            break;
        }
        {
            int d = (h & 7) | (h >> 4 & 8), m = h >> 3 & 15;
            b = m == 15 ? pc + 4 : RD(m); nb = m == 15 ? 0 : nd[m];
            switch (h >> 8 & 3) {
            case 0: a = d == 15 ? pc + 4 : RD(d); na = d == 15 ? 0 : nd[d]; x = a + b;
                if (d == 15) { go_to((x & ~1u) | 1, 0); return; }
                W(d, x, mk(ADD, na, nb, a, b, x)); break;
            case 1: a = d == 15 ? pc + 4 : RD(d); sub_f(a, b, d == 15 ? 0 : nd[d], nb, 9); break;
            case 2: if (d == 15) { go_to(b | 1, nb); return; } W(d, b, nb); break;
            case 3:
                if (h & 0x80) { call(b, next | 1, nb); return; }
                if (m == 15) { T = 0; pc = (pc + 4) & ~3u; return; }
                go_to(b, m == 14 ? 0 : nb); return;
            }
        }
        break;
    case 9: a = ((pc + 4) & ~3u) + 4 * (h & 255); { const u8 *p = fetch(a, 4); if (!p) return; W(r8, le32(p), 0); } break;
    case 10: case 11:
        b = RD(rn); a = address(rs, b, nd[rn]); RD(rs);
        if (stopped) return;
        switch (h >> 9 & 7) {
        case 0: store(a, RD(rd), 4, nd[rd]); break;
        case 1: store(a, RD(rd), 2, nd[rd]); break;
        case 2: store(a, RD(rd), 1, nd[rd]); break;
        case 3: loaded(rd, a, -1); break;
        case 4: loaded(rd, a, 4); break;
        case 5: loaded(rd, a, 2); break;
        case 6: loaded(rd, a, 1); break;
        case 7: loaded(rd, a, -2); break;
        }
        break;
    case 12: case 13: case 14: case 15: case 16: case 17: {
        int w = h >> 11 < 14 ? 4 : h >> 11 < 16 ? 1 : 2;
        a = address(rs, im * w, 0); RD(rs);
        if (stopped) return;
        if (h >> 11 & 1) loaded(rd, a, w); else store(a, RD(rd), w, nd[rd]);
        break; }
    case 18: idx_taint = 0; store(r[13] + 4 * (h & 255), RD(r8), 4, nd[r8]); break;
    case 19: idx_taint = 0; loaded(r8, r[13] + 4 * (h & 255), 4); break;
    case 20: W(r8, ((pc + 4) & ~3u) + 4 * (h & 255), 0); break;
    case 21: W(r8, r[13] + 4 * (h & 255), 0); break;
    case 22: case 23:
        if (h >> 8 == 0xB0) { setsp(r[13] + (h & 0x80 ? -4 * (h & 0x7f) : 4 * (h & 0x7f))); break; }
        if ((h & 0xF600) == 0xB400) {
            int n = __builtin_popcount(h & 0x1ff); idx_taint = 0;
            if (h & 0x800) {
                u32 at = r[13], t = 0, nt = 0, v[8], nv[8];
                for (int i = 0; i < 8; i++) if (h >> i & 1) { v[i] = load(at, 4, &nv[i]); at += 4; }
                if (h & 0x100) { t = load(at, 4, &nt); at += 4; }
                setsp(at);
                for (int i = 0; i < 8; i++) if (h >> i & 1) { W(i, v[i], nv[i]); sure &= ~(1u << i); }
                if (stopped) return;
                if (h & 0x100) { go_to(t, 0); return; }
            } else {
                u32 at = r[13] - 4 * n; r[13] = at;
                for (int i = 0; i < 9; i++) if (h >> i & 1) {
                    int q = i == 8 ? 14 : i;
                    if (!is_stack(at)) { stopped = 2; whystop = "the stack ran out"; whypc = pc; return; }
                    stk[(at - STACK_LO) / 4].s[!is_rom].saved = 0;
                    store(at, r[q], 4, nd[q]);
                    if (q > 3) stk[(at - STACK_LO) / 4].s[!is_rom].saved = 1;
                    at += 4;
                }
            }
            break;
        }
        if (h >> 8 == 0xBE) { log_hw(0xBE, h & 255, 1); break; }                /* a stop for a debugger, who lets it go on */
        stopped = 3; whystop = "an instruction that is none"; whypc = pc; return;
    case 24: case 25: {
        u32 at; int inlist = h >> r8 & 1;
        address(r8, 0, 0); if (stopped) return;
        at = RD(r8);
        for (int i = 0; i < 8; i++) if (h >> i & 1) {
            if (h >> 11 & 1) loaded(i, at, 4); else store(at, i == r8 ? r[i] : RD(i), 4, nd[i]);
            if (stopped) return;
            at += 4;
        }
        if (!((h >> 11 & 1) && inlist)) { u32 o = r[r8]; nd[r8] = mk(ADD, nd[r8], 0, o, at - o, at); r[r8] = at; sure &= ~(1u << r8); }
        break; }
    case 26: case 27: {
        int c = h >> 8 & 15;
        if (c == 15) { pc = next; swi(h & 255); if (!stopped) pc = next; return; }
        if (c == 14) { stopped = 3; whystop = "an instruction that is none"; whypc = pc; return; }
        if (cond_now(c)) { branch((pc + 4 + 2 * (s8) h) | 1); return; }
        break; }
    case 28: branch((pc + 4 + ((s32) (h << 21) >> 20)) | 1); return;
    case 30: {
        const u8 *p = fetch(pc + 2, 2); u32 l, t;
        if (!p) return;
        l = p[0] | p[1] << 8; t = pc + 4 + (u32) ((s32) (h << 21) >> 9) + ((l & 0x7ff) << 1);
        if (l >> 11 == 31) call(t | 1, (pc + 4) | 1, 0);
        else if (l >> 11 == 29) call(t & ~3u, (pc + 4) | 1, 0);
        else { stopped = 3; whystop = "an instruction that is none"; whypc = pc; }
        return; }
    default: stopped = 3; whystop = "an instruction that is none"; whypc = pc; return;
    }
    if (!stopped) pc = next;
}

static u32 areg(int i) { return i == 15 ? pc + 8 : RD(i); }
#define AN(i) ((i) == 15 ? 0 : nd[i])

static void arm(u32 w) {
    u32 next = pc + 4, cond = w >> 28, a, b, x, na, nb; int rn = w >> 16 & 15, rd = w >> 12 & 15, rs = w >> 8 & 15, rm = w & 15, S = w >> 20 & 1;
    Sh s;
    if (cond == 15) {
        if (w >> 25 == 0x7D) { call((pc + 8 + ((s32) (w << 8) >> 6) + (w >> 23 & 2)) | 1, next, 0); return; }
        if ((w & 0x0D70F000) == 0x0550F000) { pc = next; return; }
        stopped = 3; whystop = "an instruction that is none"; whypc = pc; return;
    }
    if (cond != 14 && !cond_now(cond)) { pc = next; return; }
    if ((w & 0x0F000000) == 0x0A000000) { branch(pc + 8 + ((s32) (w << 8) >> 6)); return; }
    if ((w & 0x0F000000) == 0x0B000000) { call(pc + 8 + ((s32) (w << 8) >> 6), next, 0); return; }
    if ((w & 0x0FFFFFF0) == 0x012FFF10) { x = r[rm]; go_to(x, rm == 14 ? 0 : nd[rm]); return; }
    if ((w & 0x0FFFFFF0) == 0x012FFF30) { x = RD(rm); call(x, next, nd[rm]); return; }
    if ((w & 0x0F000000) == 0x0F000000) { swi(w >> 16 & 255); if (!stopped) pc = next; return; }
    if ((w & 0x0FFF0FF0) == 0x016F0F10) { a = RD(rm); x = calc(CLZ, a, 0); W(rd, x, mk(CLZ, nd[rm], 0, a, 0, x)); pc = next; return; }
    if ((w & 0x0FC000F0) == 0x00000090) {
        a = RD(rm); b = RD(rs); x = a * b; na = mk(MUL, nd[rm], nd[rs], a, b, x);
        if (w >> 21 & 1) { u32 y = x + RD(rd); na = mk(ADD, na, nd[rd], x, r[rd], y); x = y; }
        W(rn, x, na); if (S) nz(x, na, rn);
        pc = next; return;
    }
    if ((w & 0x0F8000F0) == 0x00800090) {
        u64 q; int sg = w >> 22 & 1; u32 nl, nh;
        a = RD(rm); b = RD(rs); q = sg ? (u64) ((s64) (s32) a * (s32) b) : (u64) a * b;
        nl = mk(MUL, nd[rm], nd[rs], a, b, (u32) q); nh = mk(sg ? MULH : UMULH, nd[rm], nd[rs], a, b, (u32) (q >> 32));
        if (w >> 21 & 1) {
            u32 oh = RD(rn), ol = RD(rd); u64 o = (u64) oh << 32 | ol, t = q + o; u32 c, hh = (u32) (q >> 32) + (u32) (o >> 32);
            nl = mk(ADD, nl, nd[rd], (u32) q, r[rd], (u32) t); nh = mk(ADD, nh, nd[rn], (u32) (q >> 32), r[rn], hh);
            c = (u32) (t >> 32) - hh; if (c) nh = mk(ADD, nh, 0, hh, c, (u32) (t >> 32));
            q = t;
        }
        W(rd, (u32) q, nl); W(rn, (u32) (q >> 32), nh); sure &= ~(1u << rd | 1u << rn);
        if (S) { nz((u32) (q >> 32), nh, 9); Z = !q; }
        pc = next; return;
    }
    if ((w & 0x0FB00FF0) == 0x01000090) {
        int by = w >> 22 & 1; u32 v, n;
        a = address(rn, 0, 0); RD(rn); if (stopped) return;
        v = load(a, by ? 1 : 4, &n); store(a, RD(rm), by ? 1 : 4, nd[rm]); W(rd, v, n); pc = next; return;
    }
    if ((w & 0x0F900090) == 0x01000080) {               /* smlaxy, smlawy, smulwy, smlalxy, smulxy */
        int op = w >> 21 & 3, hx = w >> 5 & 1, hy = w >> 6 & 1; s32 p = (s32) RD(rm), q = (s32) RD(rs), hq = hy ? q >> 16 : (s16) q; s64 t;
        na = nd[rm]; nb = nd[rs];
        if (op == 1) { t = (s64) p * hq >> 16; if (!hx) t += (s32) RD(rd); W(rn, (u32) t, mk(OPAQUE, na, nb, p, q, (u32) t)); }
        else {
            s32 m = (hx ? p >> 16 : (s16) p) * hq;
            if (op == 0) { t = (s64) m + (s32) RD(rd); W(rn, (u32) t, mk(OPAQUE, na, nb, p, q, (u32) t)); }
            else if (op == 3) W(rn, (u32) m, mk(OPAQUE, na, nb, p, q, (u32) m));
            else { u32 oh = RD(rn), ol = RD(rd); t = (s64) ((u64) oh << 32 | ol) + m; W(rd, (u32) t, mk(OPAQUE, na, nb, p, q, (u32) t)); W(rn, (u32) (t >> 32), 0); }
        }
        pc = next; return;
    }
    if ((w & 0x0F900FF0) == 0x01000050) {               /* qadd, qsub, qdadd, qdsub */
        s64 m = (s32) RD(rm), n = (s32) RD(rn), t; int op = w >> 21 & 3;
#define SAT(v) ((v) > 0x7FFFFFFFll ? 0x7FFFFFFFll : (v) < -0x80000000ll ? -0x80000000ll : (v))
        if (op & 2) n = SAT(2 * n);
        t = op & 1 ? m - n : m + n; t = SAT(t);
        W(rd, (u32) t, mk(OPAQUE, nd[rm], nd[rn], 0, 0, (u32) t)); pc = next; return;
    }
    if ((w & 0x0FBF0FFF) == 0x010F0000) { x = (u32) N << 31 | Z << 30 | C << 29 | V << 28 | mode; W(rd, x, 0); pc = next; return; }
    if ((w & 0x0DB0F000) == 0x0120F000) {               /* msr */
        u32 mask = 0; x = w >> 25 & 1 ? ror(w & 255, (w >> 8 & 15) * 2) : RD(rm);
        for (int i = 0; i < 4; i++) if (w >> (16 + i) & 1) mask |= 0xffu << 8 * i;
        if (!(w >> 22 & 1)) {
            if (mask & 0xF0000000) { N = x >> 31; Z = x >> 30 & 1; C = x >> 29 & 1; V = x >> 28 & 1; fl.kind = FL_NONE; }
            if (mask & 0xff) { mode = (mode & ~0xffu) | (x & 0xdf); log_hw(0xC0000000, x & 0xdf, 4); }
        } else log_hw(0xC0000001, x & mask, 4);
        pc = next; return;
    }
    if ((w & 0x0F000010) == 0x0E000010) {               /* moves from and to the system coprocessor */
        u32 id = 0xCF000000 | rn << 16 | rm << 8 | (w >> 5 & 7) << 4 | (w >> 21 & 7);
        if (S) { u64 k = KEY(K_CP, id, 4); u32 v = made(k, 4); int i = nhw[!is_rom]; while (i > 0) { i--; if (hw[!is_rom][i].a == id) { v = hw[!is_rom][i].v; break; } }
            if (rd == 15) { N = v >> 31; Z = v >> 30 & 1; fl.kind = FL_NONE; if (rn == 7) Z = 1; } else W(rd, v, 0); }
        else log_hw(id, RD(rd), 4);
        pc = next; return;
    }
    if ((w & 0x0E000090) == 0x00000090 && (w & 0x60)) { /* halfwords, signed bytes, doublewords */
        int P = w >> 24 & 1, U = w >> 23 & 1, I = w >> 22 & 1, Wb = w >> 21 & 1, k = w >> 5 & 3; u32 o, no = 0, at, base;
        if (I) o = (w >> 4 & 0xf0) | rm; else { o = RD(rm); no = nd[rm]; }
        if (!U) { u32 z = -o; no = mk(SUB, 0, no, 0, o, z); o = z; }
        base = r[rn] + (rn == 15 ? 8 : 0); if (rn == 15) { at = pc + 8 + o; idx_taint = 0; } else at = address(rn, P ? o : 0, P ? no : 0);
        if (rn != 15) RD(rn);
        if (stopped) return;
        x = base + o; nb = rn == 15 ? 0 : mk(ADD, nd[rn], no, base, o, x);
        if (S) {
            if (rn != 15 && (!P || Wb)) { W(rn, x, nb); sure &= ~(1u << rn); }
            loaded(rd, at, k == 1 ? 2 : k == 2 ? -1 : -2);
        } else if (k == 1) { store(at, RD(rd), 2, nd[rd]); if (!P || Wb) { W(rn, x, nb); sure &= ~(1u << rn); } }
        else if (k == 2) { if (!P || Wb) { W(rn, x, nb); sure &= ~(1u << rn); } loaded(rd, at, 4); if (!stopped) loaded(rd + 1, at + 4, 4); }
        else { store(at, RD(rd), 4, nd[rd]); if (!stopped) store(at + 4, RD(rd + 1), 4, nd[rd + 1]); if (!P || Wb) { W(rn, x, nb); sure &= ~(1u << rn); } }
        if (stopped || (S && rd == 15)) return;
        pc = next; return;
    }
    if ((w & 0x0C000000) == 0) {
        int op = w >> 21 & 15, imm = w >> 25 & 1, log = 0; u32 n = 0; int f;
        if (!S && op >= 8 && op < 12) { stopped = 3; whystop = "an instruction that is none"; whypc = pc; return; }
        if (imm) { u32 ro = (w >> 8 & 15) * 2; s.v = ror(w & 255, ro); s.n = s.cn = 0; s.c = ro ? s.v >> 31 : C; }
        else if (w >> 4 & 1) { b = RD(rs); s = shift(w >> 5 & 3, rm == 15 ? pc + 12 : RD(rm), AN(rm), b & 255, mk(AND, nd[rs], 0, b, 255, b & 255), 0); }
        else s = shift(w >> 5 & 3, areg(rm), AN(rm), w >> 7 & 31, 0, 1);
        b = s.v; nb = s.n;
        a = op == 13 || op == 15 ? 0 : rn == 15 && !imm && (w >> 4 & 1) ? pc + 12 : areg(rn); na = op == 13 || op == 15 ? 0 : AN(rn);
        x = 0; f = rd;
        if (!S) {
            u32 c = C;
            switch (op) {
            case 0: x = a & b; n = mk(AND, na, nb, a, b, x); break; case 1: x = a ^ b; n = mk(EOR, na, nb, a, b, x); break;
            case 2: x = a - b; n = mk(SUB, na, nb, a, b, x); break; case 3: x = b - a; n = mk(SUB, nb, na, b, a, x); break;
            case 4: x = a + b; n = b || nb ? mk(ADD, na, nb, a, b, x) : na; break;
            case 5: x = a + b + c; n = mk(ADD, na, nb, a, b, a + b); if (c) n = mk(ADD, n, 0, a + b, 1, x); break;
            case 6: x = a - b - !c; n = mk(SUB, na, nb, a, b, a - b); if (!c) n = mk(SUB, n, 0, a - b, 1, x); break;
            case 7: x = b - a - !c; n = mk(SUB, nb, na, b, a, b - a); if (!c) n = mk(SUB, n, 0, b - a, 1, x); break;
            case 12: x = a | b; n = mk(ORR, na, nb, a, b, x); break; case 13: x = b; n = nb; break;
            case 14: x = a & ~b; n = mk(BIC, na, nb, a, b, x); break; case 15: x = ~b; n = mk(EOR, nb, 0, b, ~0u, x); break;
            }
        } else {
            if (rd == 15 && op != 8 && op != 9 && op != 10 && op != 11) { stopped = 3; whystop = "returns from an exception"; whypc = pc; return; }
            switch (op) {
            case 0: x = a & b; n = mk(AND, na, nb, a, b, x); log = 1; break; case 1: x = a ^ b; n = mk(EOR, na, nb, a, b, x); log = 1; break;
            case 2: x = sub_f(a, b, na, nb, f); n = mk(SUB, na, nb, a, b, x); break; case 3: x = sub_f(b, a, nb, na, f); n = mk(SUB, nb, na, b, a, x); break;
            case 4: x = add_f(a, b, na, nb, f); n = mk(ADD, na, nb, a, b, x); break;
            case 5: x = adc_f(a, b, na, nb, f); n = fl.na; break;
            case 6: x = sbc_f(a, b, na, nb, f); n = mk(SUB, na, nb, a, b, a - b); if (x != a - b) n = mk(SUB, n, 0, a - b, 1, x); break;
            case 7: x = sbc_f(b, a, nb, na, f); n = mk(SUB, nb, na, b, a, b - a); if (x != b - a) n = mk(SUB, n, 0, b - a, 1, x); break;
            case 8: x = a & b; n = mk(AND, na, nb, a, b, x); log = 2; break; case 9: x = a ^ b; n = mk(EOR, na, nb, a, b, x); log = 2; break;
            case 10: sub_f(a, b, na, nb, 9); pc = next; return; case 11: add_f(a, b, na, nb, 9); pc = next; return;
            case 12: x = a | b; n = mk(ORR, na, nb, a, b, x); log = 1; break; case 13: x = b; n = nb; log = 1; break;
            case 14: x = a & ~b; n = mk(BIC, na, nb, a, b, x); log = 1; break; case 15: x = ~b; n = mk(EOR, nb, 0, b, ~0u, x); log = 1; break;
            }
            if (log) { int c = s.c; nz(x, n, log == 2 ? 9 : rd); carry(c, s.cn); if (log == 2) { pc = next; return; } }
        }
        if (rd == 15) { if (op == 13 && rm == 14 && !imm) n = 0; go_to(op == 13 ? x & ~1u : x & ~3u, op == 13 ? n : 0); return; }
        f = flagrd; W(rd, x, n); if (S) flagrd = f;
        if (imm && (op == 2 || op == 4) && rd == rn) sure &= ~(1u << rd);
        pc = next; return;
    }
    if ((w & 0x0C000000) == 0x04000000) {
        int reg_ = w >> 25 & 1, P = w >> 24 & 1, U = w >> 23 & 1, B = w >> 22 & 1, Wb = w >> 21 & 1; u32 o, no = 0, at, base;
        if (reg_ && (w >> 4 & 1)) { stopped = 3; whystop = "an instruction that is none"; whypc = pc; return; }
        if (reg_) { s = shift(w >> 5 & 3, RD(rm), nd[rm], w >> 7 & 31, 0, 1); o = s.v; no = s.n; } else o = w & 0xfff;
        if (!U) { u32 z = -o; no = mk(SUB, 0, no, 0, o, z); o = z; }
        if (rn == 15 && !reg_ && S && !B) { const u8 *p = fetch(pc + 8 + o, 4); if (!p) return; if (rd == 15) { go_to(le32(p), 0); return; } W(rd, le32(p), 0); pc = next; return; }
        base = rn == 15 ? pc + 8 : r[rn];
        if (rn == 15) { at = base + o; idx_taint = 0; } else { at = address(rn, P ? o : 0, P ? no : 0); RD(rn); }
        if (stopped) return;
        x = base + o; nb = rn == 15 ? 0 : mk(ADD, nd[rn], no, base, o, x);
        if (S) {
            if (rd == 15) { u32 t, nt; t = load(at, 4, &nt); if (rn != 15 && (!P || Wb)) W(rn, x, nb); if (stopped) return; go_to(t, is_stack(at) ? 0 : nt); return; }
            { u32 v, nv; v = load(at, B ? 1 : 4, &nv); if (stopped) return; if (rn != 15 && (!P || Wb)) { W(rn, x, nb); sure &= ~(1u << rn); } W(rd, v, nv); if (rn == 13 && !P) sure &= ~(1u << rd); }
        } else {
            if (rn == 13 && P && Wb && !U) {            /* push of one */
                u32 v = r[rd]; r[13] = x; if (!is_stack(x)) { stopped = 2; whystop = "the stack ran out"; whypc = pc; return; }
                stk[(x - STACK_LO) / 4].s[!is_rom].saved = 0; store(x, v, 4, nd[rd]); if (rd > 3) stk[(x - STACK_LO) / 4].s[!is_rom].saved = 1;
            } else { store(at, rd == 15 ? pc + 12 : RD(rd), B ? 1 : 4, AN(rd)); if (!P || Wb) { W(rn, x, nb); sure &= ~(1u << rn); } }
        }
        if (!stopped) pc = next;
        return;
    }
    if ((w & 0x0E000000) == 0x08000000) {
        int P = w >> 24 & 1, U = w >> 23 & 1, Wb = w >> 21 & 1, n = __builtin_popcount(w & 0xffff), sp = rn == 13; u32 at, end, t = 0, nt = 0, base, nn = nd[rn];
        address(rn, 0, 0); if (stopped) return;
        idx_taint = 0;
        base = RD(rn); at = U ? base + (P ? 4 : 0) : base - 4 * n + (P ? 0 : 4); end = U ? base + 4 * n : base - 4 * n;
        if (S) {
            u32 v[16], nv[16];
            for (int i = 0; i < 16; i++) if (w >> i & 1) { v[i] = load(at, 4, &nv[i]); at += 4; }
            if (stopped) return;
            if (Wb && !(w >> rn & 1)) { W(rn, end, mk(ADD, nn, 0, base, end - base, end)); if (!sp) sure &= ~(1u << rn); }
            for (int i = 0; i < 15; i++) if (w >> i & 1) { W(i, v[i], nv[i]); if (sp && Wb) sure &= ~(1u << i); }
            if (w >> 15 & 1) { t = v[15]; nt = nv[15]; go_to(t, sp ? 0 : nt); return; }
        } else {
            if (sp && !U && Wb) { r[13] = end; if (!is_stack(end)) { stopped = 2; whystop = "the stack ran out"; whypc = pc; return; } }
            for (int i = 0; i < 16; i++) if (w >> i & 1) {
                int push = sp && !U && Wb && is_stack(at);
                if (push) stk[(at - STACK_LO) / 4].s[!is_rom].saved = 0;
                store(at, i == 15 ? pc + 12 : i == rn ? base : push ? r[i] : RD(i), 4, AN(i));
                if (stopped) return;
                if (push && i > 3) stk[(at - STACK_LO) / 4].s[!is_rom].saved = 1;
                at += 4;
            }
            if (Wb && !(sp && !U)) { W(rn, end, mk(ADD, nn, 0, base, end - base, end)); sure &= ~(1u << rn); }
        }
        pc = next; return;
    }
    stopped = 3; whystop = "an instruction that is none"; whypc = pc;
}

static void go(u32 entry, int th) {
    pc = entry; T = th; where();
    while (!stopped) {
        const u8 *p;
        if (++steps > limit || overflow) { stopped = 2; whystop = "runs on"; whypc = pc; return; }
        p = fetch(pc, T ? 2 : 4);
        if (!p) return;
        if (is_rom && pc - fn_addr < fn_end - fn_addr) cover[(pc - fn_addr) / 2] = 1;
        if (T) thumb(p[0] | p[1] << 8); else arm(le32(p));
    }
}

static void start(int rom_side) {
    is_rom = rom_side; stopped = 0; ncalls = 0; steps = 0; depth = 0; overflow = 0; npoll = nesc = 0; idx_taint = 0;
    ncall[!rom_side] = nhw[!rom_side] = 0; crooked[!rom_side] = 0;
    if (rom_side) nnode = 1;
    for (int i = 0; i < 16; i++) { r[i] = 0x5C000000 + i; nd[i] = 0; }
    N = Z = C = V = 0; mode = 0x1F; fl.kind = FL_NONE; flagrd = -1; sure = 0;
    r[13] = SP0; r[14] = MAGIC_RA | 1;
    for (int i = 0; i < 4; i++) { u64 k = KEY(K_ARG, i, 4); r[i] = made(k, 4); nd[i] = leaf(k, r[i]);
        if (whole >> 4 * i & 15) { u32 m = ~0u << (whole >> 4 * i & 15), v = r[i] & m; nd[i] = mk(AND, nd[i], 0, r[i], m, v); r[i] = v; } }
}

static void name_key(u64 key, char *out) {
    switch (key >> 60) {
    case K_MEM: sprintf(out, "[%08X].%d", (u32) key, KW(key)); break;
    case K_ARG: sprintf(out, "r%d", (u32) key); break;
    case K_RET: sprintf(out, "result%d", (u32) key & 0xffff); break;
    case K_LATER: sprintf(out, "[%08X]later", (u32) (key & 0x0FFFFFFF)); break;
    case K_OUT: sprintf(out, "left%d.r%d+%X", (u32) key >> 16, (u32) key >> 12 & 15, (u32) key & 0xfff); break;
    default: sprintf(out, "cp%08X", (u32) key);
    }
}

static u8 *slurp(const char *name, u32 *n) {
    FILE *f = fopen(name, "rb"); u8 *b; long z;
    if (!f) { fprintf(stderr, "no %s\n", name); exit(2); }
    fseek(f, 0, SEEK_END); z = ftell(f); rewind(f);
    b = malloc(z + 8); if (fread(b, 1, z, f) != (size_t) z) exit(2);
    fclose(f); *n = (u32) z;
    return b;
}

int main(int argc, char **argv) {
    u32 wn, jn, *h; u8 *job; char why[1600] = ""; const char *lastdrop = ""; u32 lastpc = 0;
    long good = 0, incon = 0, trap = 0, budget = 0, most, longest = 0; int runs = 0, seed = 0, fixes, walked = 0; u32 half;
    if (argc < 3) return 2;
    world = slurp(argv[1], &wn); h = (u32 *) world;
    /* the world: regions, always-run code, functions, the map of variables, the bytes */
    nreg = h[0]; nlib = h[1]; nfns = h[2]; variable = world + h[3];
    reg = (Region *) (h + 4); lib = (Region *) (reg + nreg); fns = (Fn *) (lib + nlib);
    job = slurp(argv[2], &jn); h = (u32 *) job;
    fn_addr = h[0]; fn_end = h[1]; fn_thumb = h[2]; fn_nstack = h[3]; ret_mask = h[4]; max_runs = h[5]; lng = h[6] & 0xffff; shallow = h[6] >> 16; verbose = h[7] & 0xff; whole = h[7] >> 8;
    our_entry = h[8]; our_thumb = h[9]; our_csize = h[10]; our_dsize = h[11]; nsyms = h[12]; nconst = h[13]; ninfo = h[14]; our_size = h[15];
    h += 16;
    infos = (Info *) h; h += ninfo * 7; syms = (Sym *) h; h += nsyms * 2; consts = h; h += nconst;
    our_code = (u8 *) h; our_data = our_code + (our_csize + 3 & ~3u);
    frame_top = SP0 + 4 * fn_nstack;
    half = (fn_end - fn_addr + 1) / 2;
    cells = calloc(HSIZE, sizeof(Cell)); used = malloc(HSIZE * 4); stk = calloc((STACK_HI - STACK_LO) / 4, sizeof(Cell)); stk_low = STACK_HI;
    node = malloc(MAXNODE * sizeof(Node)); memset(node, 0, sizeof(Node)); stamp = calloc(MAXNODE, 4); memo = malloc(MAXNODE * 4); ptrk = calloc(PTRK, 8);
    for (int i = 0; i < 2; i++) { calls[i] = malloc(MAXCALLS * sizeof(Call)); hw[i] = malloc(MAXCALLS * sizeof(Hw)); }
    cover = calloc(half + 2, 1); dirs = calloc(half + 2, 1); occ = calloc(half + 2, 1); otries = calloc(16 * half + 32, 1); odirs = calloc(half + 2, 2); tries = calloc(2 * half + 4, 2);
    u16 *spoils = calloc(nfns + 1, 2); aimed = calloc(half + 2, 1);
    queue = malloc(sizeof(Plan) * (qcap + 1));
    u8 *okcover = calloc(half + 2, 1), *okdirs = calloc(half + 2, 1); int quiet = 0;
    most = 12000000l * lng;                     /* instructions in all */
    while (runs < (int) max_runs && !why[0] && budget < most) {
        long rsteps; int st, fresh = 0; u32 r0, r1, rsure, keep[9];
        if (runs % 40 == 39) for (u32 i = 0; i < 2 * half; i++) tries[i] /= 2;
        if (qh < qt && (runs & 3)) plan = queue[qh++];
        else if (strayed && ++walked % 24) plan = stray;
        else { plan.n = 0; plan.seed = ++seed; }
        runs++; strayed = 0; pick = asked ? (u32) mix(runs * 31ull + seed) % asked : 0;
        if (!good && runs > 300 * (int) lng) break;
        fixes = 0;
        do {
            memset(cover, 0, half); memset(occ, 0, half); memcpy(dirs, okdirs, half);
            mem_clear(); start(1); asked = 0; limit = runs % 16 == 1 ? 60000 * (long) lng : longest * 8 < 6000 ? 6000 : longest * 8 < 60000 * (long) lng ? longest * 8 : 60000 * (long) lng; go(fn_addr, fn_thumb);
            budget += steps + 200;
            /* a callee that does not come back is not run any more: its result is made up like the others' */
            if ((stopped == 2 || stopped == 3 || (stopped == 4 && fixes > 120)) && depth) {
                Fn *f = fn_at(frame[0].fn);
                if (f && !(f->flags & (F_NEVER | F_RUN)) && !in_lib(f->addr)) { f->flags |= F_NEVER; stopped = 4; }
            }
        } while (stopped == 4 && ++fixes < 600 && budget < most);
        st = stopped;
        /* a callee whose input never holds together is not run any more either */
        if (st != 1 && depth) {
            Fn *f = fn_at(frame[0].fn);
            if (f && !in_lib(f->addr) && ++spoils[f - fns] > (f->flags & F_RUN ? 60 : 25) && spoils[f - fns] > good) f->flags = (f->flags & ~F_RUN) | F_NEVER;
        }
        if (st != 1) { if (st == 3) trap++; else incon++; lastdrop = whystop ? whystop : "keeps changing its mind"; lastpc = whypc; continue; }
        rsteps = steps; if (steps > longest) longest = steps; r0 = r[0]; r1 = r[1]; rsure = sure;
        for (int i = 0; i < 9; i++) keep[i] = r[i < 8 ? 4 + i : 13];
        start(0); limit = 3 * rsteps + 20000; go(OURS_CODE + our_entry, our_thumb);
        budget += steps + 200;
        if (stopped == 5) snprintf(why, sizeof why, "%s", diverged);
        else if (stopped != 1) { char w[60]; if (is_ours(whypc)) sprintf(w, "+%X", own_off(whypc)); else sprintf(w, "%08X", whypc); snprintf(why, sizeof why, "ours does not return: %s at %s", whystop, w); }
        else if (ncall[0] != ncall[1]) snprintf(why, sizeof why, "rom makes %d calls, ours %d; the next is to %08X at %08X", ncall[0], ncall[1], calls[0][ncall[1]].target, calls[0][ncall[1]].pc);
        else if (crooked[1] && !crooked[0]) snprintf(why, sizeof why, "ours reads or writes off the alignment at +%X", own_off(crookpc[1]));
        else if ((ret_mask & 1) && !same_value(r0, r[0])) snprintf(why, sizeof why, "returns r0 %08X, ours %08X", r0, r[0]);
        else if ((ret_mask & 2) && !same_value(r1, r[1])) snprintf(why, sizeof why, "returns r1 %08X, ours %08X", r1, r[1]);
        else if ((ret_mask & 4) && (rsure & 1) && !same_value(r0, r[0])) snprintf(why, sizeof why, "returns r0 %08X, ours %08X%s", r0, r[0], sure & 1 ? "" : " (ours returns nothing?)");
        else {
            for (int i = 0; i < 9 && !why[0]; i++) if (r[i < 8 ? 4 + i : 13] != keep[i]) snprintf(why, sizeof why, "r%d is %08X at the end, ours %08X", i < 8 ? 4 + i : 13, keep[i], r[i < 8 ? 4 + i : 13]);
            for (int i = 0; !why[0] && (i < nhw[0] || i < nhw[1]); i++) {
                Hw *a = i < nhw[0] ? &hw[0][i] : NULL, *b = i < nhw[1] ? &hw[1][i] : NULL; char w[60] = "nowhere";
                if (a && b && a->a == b->a && a->w == b->w && same_value(a->v, b->v)) continue;
                if (b) { if (is_ours(b->pc)) sprintf(w, "+%X", own_off(b->pc)); else sprintf(w, "%08X", b->pc); }
                snprintf(why, sizeof why, "hardware write %d: rom %08X=%X.%d (at %08X), ours %08X=%X.%d (at %s)", i + 1, a ? a->a : 0, a ? a->v : 0, a ? a->w : 0, a ? a->pc : 0, b ? b->a : 0, b ? b->v : 0, b ? b->w : 0, w);
            }
            for (u32 i = 0, cnt = nused; i < cnt && !why[0]; i++) {
                Cell *c = &cells[used[i]]; u32 a = c->addr & ~3u, x, o; char w[60] = "not written", v[60] = "not written";
                if (!(c->s[0].written | c->s[1].written) || (a >= SP0 && a < frame_top)) continue;
                x = final_word(c, 1); o = final_word(c, 0);
                if (same_value(x, o)) continue;
                if (c->s[0].written) sprintf(w, "written at %08X", c->s[0].wpc);
                if (c->s[1].written) { if (is_ours(c->s[1].wpc)) sprintf(v, "written at +%X", own_off(c->s[1].wpc)); else sprintf(v, "written at %08X", c->s[1].wpc); }
                snprintf(why, sizeof why, "memory %08X is %08X (%s), ours %08X (%s)", a, x, w, o, v);
            }
        }
        if (why[0]) {
            char *p = why + strlen(why); int shown = 0;
            p += sprintf(p, " | run %d", runs);
            for (int i = 0; i < plan.n && shown < 14 && p - why < 1500; i++, shown++) { char k[60]; name_key(plan.o[i].key, k); p += sprintf(p, " %s=%X", k, plan.o[i].val); }
            break;
        }
        good++;
        for (u32 i = 0; i < half; i++) { if (cover[i] && !okcover[i]) { okcover[i] = 1; fresh = 1; } okdirs[i] |= dirs[i]; }
        if (fresh) quiet = 0; else quiet++;
        if (quiet > 120 * (int) lng && qh >= qt) break;
        if (quiet > 500 * (int) lng) break;
    }
    printf("%s %d %ld %ld %ld\n", why[0] ? "DIVERGENT" : good ? "EQUAL" : "NORUN", runs, good, incon, trap);
    printf("%s\n", why);
    for (u32 i = 0; i < half; i++) putchar(okcover[i] ? '1' : '0');
    putchar('\n');
    if (incon + trap) printf("%ld of %d runs dropped, the last at %08X: %s", incon + trap, runs, lastpc, lastdrop);
    putchar('\n');
    return 0;
}
