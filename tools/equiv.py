#!/usr/bin/env python3
"""Does our C do what the ROM's code does? Runs both from the same made-up states (tools/equiv/equiv.c).

    equiv.py [FILE ...]          every tagged function of the files (default: all of src/) that is not
                                 byte exact; prints the ones that differ and writes build/equiv/results.csv
    equiv.py -v FILE [ADDR ...]  only these functions, exact or not, with the instructions never reached
    equiv.py --control [FILE ...]  the checker's own test: byte exact functions must be EQUAL, and with one
                                 instruction spoiled they must be found out

EQUAL      no run differed and at least 90% of the ROM function's instructions ran
THIN       no run differed, but less of it ran
DIVERGENT  a run differed; the line says where
NORUN      no run came to an end
"""
import bisect
import csv
import glob
import hashlib
import os
import random
import re
import struct
import subprocess
import sys
import tempfile
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'equiv'))
import grade  # noqa: E402
import objfile  # noqa: E402
import rom  # noqa: E402
import states  # noqa: E402

OUT = os.path.join(rom.ROOT, 'build', 'equiv')
SRC = os.path.join(rom.ROOT, 'tools', 'equiv', 'equiv.c')
BIN = os.path.join(OUT, 'equiv-' + hashlib.sha1(open(SRC, 'rb').read()).hexdigest()[:10])
DATA_LO, DATA_HI = 0x800DC260, 0x800E4950
CODE, DATA = 0x8F000000, 0x8F800000
COVER = 90
LONG = 6                                                # a function of which too little ran: how many times longer to look
PURE = set('''bcopy bzero memcpy strlen strchr __d_to_ll __f_to_ll __d_to_ull __f_to_ull __ll_to_d __ll_to_f __ull_to_d
 __ull_to_f guPerspectiveF guPerspective guMtxXFMF __ull_rshift __ull_div __ull_rem __ll_lshift __ll_div __ll_mul __ull_divremi __ll_mod
 __ll_rshift guMtxF2L guMtxIdentF guMtxIdent guMtxL2F cosf sinf'''.split())
TAKES_MESSAGE = {'osRecvMesg'}
PRINTS = {0x800B4A14: 1, 0x800B5EDC: 0, 0x800B63F4: 0, 0x800C9D54: 1}      # which argument is the format
HAND = {0x8006F510, 0x8006F53C}                         # interrupts off and on: only the call matters

# What the two codes lean on and the interpreter does not have by itself. Each is a few instructions put
# behind our code and reached from both sides alike, so that neither side is told what the other does.
GIVES_BYTE = ('osContInit', 'osPfsIsPlug')              # write a byte, a bit for each controller, where a1 says
WRITES_PAK = 'osPfsReadWriteFile'                       # with 1 in a2: sends the bytes to the pak
WATCH = {'__osSetWatchLo': 18, '__osSetWatchHi': 19}    # the library's names for a move to a watch register
C0_STATUS, C0_NONE, C0_PAK = 12, 31, 7                  # 31 and 7: numbers the processor leaves unused
MAGIC_RA = 0x8FFFFFF0                                   # equiv.c: a run ends here
ENDLESS = [0x1000FFFF, 0]                               # a branch to itself with nothing in its delay slot
NOP, JR_RA = 0, 0x03E00008
T0, T1, T2, T3, A1, A2, K0, K1, SP, RA = 8, 9, 10, 11, 5, 6, 26, 27, 29, 31


def build():
    os.makedirs(OUT, exist_ok=True)
    if not os.path.exists(BIN):
        tmp = BIN + str(os.getpid())
        subprocess.run(['clang', '-O2', '-ffp-contract=off', '-w', '-o', tmp, SRC, '-lm'], check=True)
        os.replace(tmp, BIN)


# ---- the pieces of code both sides can reach ----
def imm(op, rs, rt, v):
    return op << 26 | rs << 21 | rt << 16 | v & 0xffff


def jump(a, link=False):
    return (3 if link else 2) << 26 | a >> 2 & 0x3FFFFFF


def move(d, s):
    return s << 21 | d << 11 | 0x25


def to_c0(r, rd):
    return 0x40800000 | r << 16 | rd << 11


def load_made(r, a, op):
    return [0x3C000000 | r << 16 | a + 0x8000 >> 16 & 0xffff, imm(op, r, r, a)]


def pieces(n):
    """The words that follow n words of our code, and where each piece starts. A library function that is
    asked for by such a piece is called from it under a second address, NAME', where it is only noted as
    any other: its arguments are compared and its result is made up."""
    ws, at = [], {}
    here = lambda: CODE + 4 * (n + len(ws))
    second = lambda k: CODE + 4 * (n + 256 + k)                 # behind all pieces: nothing is run there
    for name, rd in WATCH.items():
        at[name] = here()
        ws += [to_c0(4, rd), NOP, JR_RA, NOP]                   # as __osSetSR and __osSetCompare do in this ROM
    # A thread that branches to itself for ever changes nothing more: what it has done by then is all it
    # does, and the run ends. The mark on a register that does not exist tells it from a return.
    at['endless'] = here()
    ws += [to_c0(0, C0_NONE), jump(MAGIC_RA), NOP]
    for k, name in enumerate(GIVES_BYTE):
        at[name], at[name + "'"] = here(), second(k)
        ws += [move(K0, RA), jump(second(k), True), move(K1, A1)]
        ws += load_made(T0, states.PLUGGED, 0x24) + [imm(0x28, K1, T0, 0), move(RA, K0), JR_RA, NOP]
    k = len(GIVES_BYTE)
    at[WRITES_PAK], at[WRITES_PAK + "'"] = here(), second(k)
    ws += [move(K0, RA), imm(9, 0, T0, 1), imm(5, A2, T0, 9), imm(0x23, SP, T1, 20)]        # the data and the
    ws += [imm(0x23, SP, T2, 16), imm(6, T2, 0, 6), NOP]                                    # size, whole blocks
    ws += [imm(0x23, T1, T3, 0), to_c0(T3, C0_PAK), imm(9, T2, T2, -4), imm(7, T2, 0, -4), imm(9, T1, T1, 4)]
    ws += [jump(second(k), True), NOP, move(RA, K0), JR_RA, NOP]
    return ws, at


def is_status(w):
    """a move from or to the status register"""
    return w >> 26 == 0x10 and w >> 21 & 31 in (0, 4) and w >> 11 & 31 == C0_STATUS


def calls(ws):
    return {0x80000000 | (w & 0x3FFFFFF) << 2 for w in ws if w >> 26 == 3}


_library = None


def library():
    """(library functions that only read or set the status register, the game's functions that write the pak)"""
    global _library
    if _library is None:
        lib, pak = [r['addr'] for r in rom.rows() if r['kind'] == 'library'], rom.resolve(WRITES_PAK)
        _library = ({a for a in lib if any(map(is_status, rom.body(a))) and not calls(rom.body(a))},
                    {r['addr'] for r in rom.rows() if r['kind'] == 'game' and pak in calls(rom.body(r['addr']))})
    return _library


def hands_frame(ws):
    """The functions called with the address of a place in the caller's frame among the arguments on the stack."""
    out, at = set(), set()
    for i, w in enumerate(ws):
        op, rs, rt = w >> 26, w >> 21 & 31, w >> 16 & 31
        if op == 0x2b and rs == 29 and 16 <= w & 0xffff < 48 and rt in at:
            t = next((j for j in range(max(i - 1, 0), len(ws)) if ws[j] >> 26 == 3), None)
            out |= calls(ws[t:t + 1]) if t is not None else set()
        elif op == 9 and rs == 29 and rt != 29:
            at.add(rt)
        else:
            at -= du(w)[1]
    return out


# ---- what each function takes and gives, read from the ROM ----
def du(w):
    """(registers read, registers written) of an instruction; floats are 32 up."""
    op, rs, rt, rd, sa, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
    if op == 0:
        if fn in (0, 2, 3, 0x38, 0x3a, 0x3b, 0x3c, 0x3e, 0x3f):
            return {rt}, {rd}
        if fn in (8,):
            return {rs}, set()
        if fn == 9:
            return {rs}, {rd}
        if fn in (0x10, 0x12):
            return set(), {rd}
        if fn in (0x11, 0x13):
            return {rs}, set()
        if 0x18 <= fn <= 0x1f:
            return {rs, rt}, set()
        if fn in (0xc, 0xd, 0xf):
            return set(), set()
        return {rs, rt}, {rd}
    if op == 1 or op in (6, 7, 0x16, 0x17):
        return {rs}, set()
    if op in (2, 3):
        return set(), set()
    if op in (4, 5, 0x14, 0x15):
        return {rs, rt}, set()
    if op == 0xf:
        return set(), {rt}
    if 8 <= op <= 0xe or op in (0x18, 0x19):
        return {rs}, {rt}
    if op == 0x10:
        return ({rt}, set()) if rs in (4, 5) else (set(), {rt}) if rs in (0, 1) else (set(), set())
    if op == 0x11:
        if rs in (0, 1):
            return {32 + rd}, {rt}
        if rs == 2:
            return set(), {rt}
        if rs in (4, 5):
            return {rt}, {32 + rd}
        if rs in (6, 8):
            return {rt} if rs == 6 else set(), set()
        d = rs == 17 or rs == 21
        two = lambda r, dbl: {32 + r, 33 + r} if dbl else {32 + r}
        if fn < 4:
            return two(rd, d) | two(rt, d), two(sa, d)
        if fn >= 0x30:
            return two(rd, d) | two(rt, d), set()
        out = d if fn < 8 else fn in (0x21, 0x25) or 8 <= fn < 12
        return two(rd, d), two(sa, out)
    if op in rom.LOADS:
        return {rs}, {rt}
    if op in rom.STORES:
        return {rs, rt}, set()
    if op in (0x31, 0x35):
        return {rs}, {32 + rt} | ({33 + rt} if op == 0x35 else set())
    if op in (0x39, 0x3d):
        return {rs, 32 + rt} | ({33 + rt} if op == 0x3d else set()), set()
    return set(), set()


ARGS = [4, 5, 6, 7, 44, 45, 46, 47]
CLOBBER = set(range(1, 16)) | {24, 25} | set(range(32, 52))


def flow(ws, i):
    """Where the instruction at i may go next, its delay slot taken as run: [index]"""
    w = ws[i]
    op, rs, fn = w >> 26, w >> 21 & 31, w & 63
    rel = i + 1 + rom.sx(w & 0xffff)
    if op == 0 and fn == 8:
        return [], 'end'
    if op == 2:
        return [], 'jump'
    if op == 3 or op == 0 and fn == 9:
        return [i + 2], 'call'
    if op in (4, 0x14) and rs == 0 and w >> 16 & 31 == 0:
        return [rel], 'branch'
    if op in (1, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17) or op == 0x11 and rs == 8:
        return [rel, i + 2], 'branch'
    return None, None


def reads_first(ws, start, regs, home=None):
    """Of regs, those some path from start reads before writing them. Also the ones alive at a return."""
    seen, stack, used, atend = {}, [(start, frozenset(regs))], set(), set()
    while stack:
        i, live = stack.pop()
        while 0 <= i < len(ws) and live:
            if live <= seen.get(i, frozenset()):
                break
            seen[i] = seen.get(i, frozenset()) | live
            nxt, kind = flow(ws, i)
            for j in ([i, i + 1] if kind and i + 1 < len(ws) else [i]):
                u, d = du(ws[j])
                op = ws[j] >> 26
                if home is not None and op in (0x2b, 0x39) and ws[j] >> 21 & 31 == 29:
                    u = u - {(ws[j] >> 16 & 31) + (32 if op == 0x39 else 0)}
                used |= u & live
                live = live - u - d
            if kind == 'end':
                atend |= live
                break
            if kind == 'call':
                live = live - CLOBBER
                i = nxt[0]
                continue
            if kind == 'jump':
                break
            if kind == 'branch':
                for t in nxt[1:]:
                    stack.append((t, live))
                i = nxt[0]
                continue
            i += 1
    return used, atend


def signature(a):
    """(argument registers read, stack arguments, widths) of a ROM function"""
    ws = rom.body(a)
    frame = 0
    for w in ws[:12]:
        if w >> 16 == 0x27BD and w & 0x8000:
            frame = 0x10000 - (w & 0xffff)
            break
    used, _ = reads_first(ws, 0, ARGS, home=True)
    width = {}
    nstack = 0
    for w in ws:
        op, rs, imm = w >> 26, w >> 21 & 31, rom.sx(w & 0xffff)
        if rs == 29 and (op in rom.LOADS or op in (0x31, 0x35)):
            off = imm - frame
            size = {0x20: 1, 0x24: 1, 0x21: 2, 0x25: 2}.get(op, 4)
            if 0 <= off < 16:
                r = 4 + off // 4
                f = [44, 46][off // 4] if off < 8 else None
                homed = any(x >> 26 == 0x2b and x >> 21 & 31 == 29 and rom.sx(x & 0xffff) == frame + off // 4 * 4 and x >> 16 & 31 == r for x in ws)
                fhomed = f and any(x >> 26 == 0x39 and x >> 21 & 31 == 29 and rom.sx(x & 0xffff) == frame + off // 4 * 4 and (x >> 16 & 31) + 32 == f for x in ws)
                if homed:
                    width[r] = max(width.get(r, 0), size)
                    if r not in used:
                        width.setdefault(('h', r), 1)
                    used = used | {r}
                elif fhomed:
                    used = used | {f}
            elif 16 <= off < 48:
                nstack = max(nstack, (off - 16) // 4 + 1)
    # a register read only to be narrowed at once
    for r in (4, 5, 6, 7):
        if r in used and ('h', r) not in width:
            n = 0
            for w in ws[:40]:
                op, rt, fn, sa = w >> 26, w >> 16 & 31, w & 63, w >> 6 & 31
                if op == 0 and fn == 0 and rt == r and sa in (16, 24):
                    n = 2 if sa == 16 else 1
                    break
                if op == 0xc and w >> 21 & 31 == r and w & 0xffff in (0xff, 0xffff):
                    n = 1 if w & 0xffff == 0xff else 2
                    break
                if op == 0x2b and w >> 21 & 31 == 29 and rt == r:
                    continue
                if r in du(w)[0]:
                    n = 4
                    break
            width[r] = max(n, width.get(r, 0))
    live = sum(1 << k for k, r in enumerate(ARGS) if r in used)
    return live, nstack, [width.get(r, 0) % 4 for r in ARGS]


def harmless(names):
    """Library functions that can really be run: neither they nor what they call touch threads, the
    processor's own registers or the hardware. Turning interrupts off and on is only noted."""
    lib = {r['addr'] for r in rom.rows() if r['kind'] == 'library'}
    mask = {a for a, n in names.items() if n in ('__osDisableInt', '__osRestoreInt')} | {0x800C9A30}    # osSetIntMask
    calls, bad = {}, set()
    for a in lib:
        ws = rom.body(a)
        calls[a] = {0x80000000 | (w & 0x3FFFFFF) << 2 for w in ws if w >> 26 in (2, 3)}
        calls[a] = {t for t in calls[a] if not a <= t < a + 4 * len(ws)}
        if any(w >> 26 in (0x10, 0x2f) or w >> 26 == 0 and w & 63 == 9 or w >> 26 == 0xf and 0xA400 <= (w & 0xffff) < 0xA490 for w in ws) and a not in mask:
            bad.add(a)
        if any(t not in lib for t in calls[a]) or names.get(a, '').startswith(('osSendMesg', 'osRecvMesg', 'osJamMesg')):
            bad.add(a)
    while True:
        more = {a for a in lib - bad - mask if calls[a] & bad}
        if not more:
            return lib - bad - mask
        bad |= more


def results(sigs):
    """For each function, which result registers a caller reads: bits v0 v1 f0 f1; None without a direct caller."""
    RET = {2: 1, 3: 2, 32: 4, 33: 8}
    got, passes = {}, {}
    for r in rom.rows():
        a, ws = r['addr'], rom.body(r['addr'])
        for i, w in enumerate(ws):
            if w >> 26 in (2, 3):
                t = 0x80000000 | (w & 0x3FFFFFF) << 2
                if t not in sigs:
                    continue
                if w >> 26 == 2:
                    if t != a and not (a <= t < a + 4 * len(ws)):
                        passes.setdefault(t, []).append((a, {2, 3, 32, 33}))
                    continue
                u, end = reads_first(ws, i + 2, RET)
                got[t] = got.get(t, 0) | sum(RET[x] for x in u)
                if end:
                    passes.setdefault(t, []).append((a, end))
    for _ in range(6):
        for t, ps in passes.items():
            for a, end in ps:
                got[t] = got.get(t, 0) | got.get(a, 0) & sum(RET[x] for x in end)
    return got


def written():
    """A byte for each word of .data: 1 when some instruction stores there, by its address or through a
    register that was given it. A store through an address with an index added counts for everything up
    to the next address the program names."""
    fns, named = [], set()
    for r in rom.rows():
        ws = rom.body(r['addr'])
        pr = rom.pairs(ws, r['addr'])
        named.update(t for t in pr.values() if DATA_LO <= t < DATA_HI)
        fns.append((ws, pr))
    named = sorted(named) + [DATA_HI]
    m = bytearray((DATA_HI - DATA_LO) // 4)

    def mark(t, wide):
        if DATA_LO <= t < DATA_HI:
            end = named[bisect.bisect_right(named, t)] if wide else t + 1
            for i in range((t - DATA_LO) // 4, max((t - DATA_LO) // 4 + 1, (end - DATA_LO) // 4)):
                m[i] = 1

    for ws, pr in fns:
        at = {}                                 # register: address it holds, whether an index was added
        for i, w in enumerate(ws):
            op, rs, rt, rd, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w & 63
            store = op in rom.STORES or op in (0x39, 0x3d)
            if store:
                if i in pr:
                    mark(pr[i], rs in at and at[rs][1])
                elif rs in at:
                    mark(at[rs][0] + rom.sx(w & 0xffff), at[rs][1])
                continue
            if op == 0 and fn == 0x21 and rd:                       # addu: a copy, or an index added
                k = at.get(rs) or at.get(rt)
                at.pop(rd, None)
                if k:
                    at[rd] = (k[0], k[1] or bool(rs and rt))
            elif op == 0 and fn not in (8, 9):
                at.pop(rd, None)
            elif op == 9 and i in pr:
                at[rt] = (pr[i], False)
            elif op == 9 and rs in at:
                at[rt] = (at[rs][0] + (0 if rs == rt else rom.sx(w & 0xffff)), at[rs][1] or rs == rt)
            elif 8 <= op <= 15 or 0x20 <= op <= 0x27:
                at.pop(rt, None)
    return bytes(m)


_table = None


def table():
    """The functions as the checker wants them, made once and kept in build/equiv."""
    global _table
    if _table:
        return _table
    import pickle
    q = os.path.join(OUT, 'functions3.pickle')
    me = os.path.abspath(__file__)
    if os.path.exists(q) and os.path.getmtime(q) > os.path.getmtime(me) and os.path.getmtime(q) > max(map(os.path.getmtime, [rom.SYMS] + glob.glob(rom.SYMS_D + '/*.csv'))):
        _table = pickle.load(open(q, 'rb'))
        return _table
    sigs = {r['addr']: signature(r['addr']) for r in rom.rows()}
    rets = results(sigs)
    names = {a: n for n, a in rom.names().items()}
    blob = b''
    fine = harmless(names)
    for r in rom.rows():
        a = r['addr']
        n = names.get(a, '')
        flags = 0
        if r['kind'] == 'library':
            flags = 2 if n in PURE else 1
        elif r['kind'] == 'asm' and a not in HAND:
            flags = 2
        if a in HAND:
            flags = 1
        if a in fine and flags == 1:
            flags |= 16
        if n in TAKES_MESSAGE:
            flags |= 4
        live, ns, wd = sigs[a]
        if a in PRINTS:
            flags |= PRINTS[a] + 1 << 8
        blob += struct.pack('>IIII8B', a, flags, live, ns, *wd)
    _table = (blob, len(sigs), rets, sigs, written())
    tmp = q + str(os.getpid())
    pickle.dump(_table, open(tmp, 'wb'))
    os.replace(tmp, q)
    return _table


def linked(obj, addr, name, local):
    """Our function's words with every address filled in, and the object's data."""
    start, ws = obj.body(name)
    base, blob, at = {}, b'', DATA
    own = pieces(len(ws))[1]
    for i, s in enumerate(obj.secs):
        if s['name'] in ('.rodata', '.rdata', '.data', '.sdata', '.lit4', '.lit8') and s['size']:
            base[i] = DATA + len(blob)
            b = bytearray(obj.data[i])
            for o, t, si in obj.rels.get(i, []):
                v, = struct.unpack_from('>I', b, o)
                sy = obj.syms[si]
                if sy['shndx'] == obj.ti:
                    v = CODE + v - start & 0xffffffff
                struct.pack_into('>I', b, o, v)
            blob += bytes(b) + b'\0' * (-len(b) % 16)
    out, bad = [], []
    for i, w in enumerate(ws):
        r = obj.reloc.get(start + 4 * i)
        if r:
            typ, si, add, lo = r
            sy, sec = obj.syms[si], obj.secname(si)
            if typ in (5, 6) and sec in ('.bss', '.data', '.sbss', '.sdata') and obj.static(si, add) is not None:
                t = obj.static(si, add)
            elif sec and sec != '.text' and sy['shndx'] in base:
                t = base[sy['shndx']] + (sy['value'] if sy['type'] != 3 else 0) + add
            else:
                n = sy['name']
                t = own[n] if n in WATCH and rom.resolve(n) is None else (local.get(n) if sy['shndx'] == obj.ti else None) or rom.resolve(n)
                if t is None and sec == '.text':        # a jump to a place in the same file
                    t = next((local[f] - s0 for f, (s0, e0) in obj.funcs.items() if s0 <= add < e0 and f in local), None)
                if t is None:
                    bad.append(n or str(sec))
                    t = 0
                t += add
            if typ == 4:
                w = w & 0xFC000000 | t >> 2 & 0x3FFFFFF
            elif typ == 5:
                w = w & 0xffff0000 | t + 0x8000 >> 16 & 0xffff
            elif typ == 6:
                w = w & 0xffff0000 | t & 0xffff
        out.append(w)
    return out, blob, sorted(set(bad))


def ctype(text, name):
    m = re.search(r'^([A-Za-z_][\w ]*?[\s*]+)' + re.escape(name) + r'\s*\(', text, re.M)
    if not m:
        return 1
    t = m.group(1).strip()
    if '*' in t:
        return 1
    return 0 if t.split()[-1] == 'void' else 4 if t.split()[-1] in ('f32', 'float') else 12 if t.split()[-1] in ('f64', 'double') else 3 if t.split()[-1] in ('s64', 'u64') else 1


def constants(ws):
    c = set()
    for i, w in enumerate(ws):
        op, imm = w >> 26, rom.sx(w & 0xffff)
        if op in (0xa, 0xb, 0xc, 0xe) or op in (9, 0xd) and w >> 21 & 31 == 0:
            c.add((w & 0xffff if op in (0xc, 0xd, 0xe) else imm) & 0xffffffff)
        if op == 0xb and 3 <= imm <= 160:
            c.update(range(imm))
    return sorted(c)


# The most a variable can hold, read from every place that sets it.
MOST = {0x8011AEF0: 8}      # gRacerCount: constants up to 8, the players, or twice the number of races chosen


def run(addr, ours, blob, mask, runs=3000, long=1, ws=None):
    """ws: the ROM's words, when addr is a place inside a function"""
    tb, n, _, sigs, vars_ = table()
    img = bytearray(rom.rom().bytes(rom.BASE, rom.BSS_S - rom.BASE))
    ws = ws or rom.body(addr)
    cs = constants(ws)
    more, at = pieces(len(ours))
    ends = lambda c: [c[i:i + 2] == ENDLESS for i in range(len(c))]
    done = lambda c: [jump(at['endless']) if e else w for w, e in zip(c, ends(c))]
    flag, extra, first, entry, fn = {}, [], 0, CODE, addr
    for name in GIVES_BYTE + (WRITES_PAK,):
        a, (live, ns, wd) = rom.resolve(name), sigs[rom.resolve(name)]
        if a != addr:
            flag[a] = 2
            extra.append(struct.pack('>IIII8B', at[name + "'"], 1, live, ns, *wd))
            struct.pack_into('>II', img, a - rom.BASE, jump(at[name]), NOP)
    extra += [struct.pack('>IIII8B', at[name], 2, 1, 0, *[0] * 8) for name in WATCH]
    # What a caller built in its frame must be read: where it goes to the pak by an argument on the stack,
    # the function that writes it is run on both sides and not only noted.
    flag.update({a: 2 for a in hands_frame(ws) & library()[1]})
    code, ours = done(ws), done(ours) + more
    if any(map(is_status, ws)):
        # The status register is state: both sides start with the same made-up value in it. The ROM's words
        # run from a copy with the move to the register before it; so do ours. Library functions that do
        # nothing but read or set it are run, so that what they do to it is seen.
        flag.update({a: 2 for a in library()[0]})
        ours += [NOP] * (256 - len(more) + 8)
        move_in = load_made(T0, states.STATUS, 0x23) + [to_c0(T0, C0_STATUS), NOP]
        entry, first = CODE + 4 * len(ours), len(move_in)
        ours += move_in + [jump(CODE), NOP]
        fn = CODE + 4 * len(ours)
        ours += move_in + code
        ws = move_in + code
    else:
        struct.pack_into(f'>{len(code)}I', img, addr - rom.BASE, *code)
    if flag:
        tb = bytearray(tb)
        for i in range(0, len(tb), 24):
            a, = struct.unpack_from('>I', tb, i)
            if a in flag:
                struct.pack_into('>I', tb, i + 4, flag[a])
    tb = bytes(tb) + b''.join(sorted(extra))
    job = struct.pack('>II', rom.BASE, len(img)) + bytes(img) + struct.pack('>II', DATA_LO, DATA_HI) + vars_ + struct.pack('>I', n + len(extra)) + tb
    job += struct.pack('>IIIII', fn, len(ws), mask, runs * long, long - 1) + struct.pack('>II', len(ours), entry) + struct.pack(f'>{len(ours)}I', *ours)
    job += struct.pack('>I', len(blob)) + blob + struct.pack('>I', len(cs)) + struct.pack(f'>{len(cs)}I', *cs)
    given = states.GIVEN[addr]() if addr in states.GIVEN else []
    job += struct.pack('>I', len(given)) + b''.join(struct.pack('>I', len(s)) + b''.join(struct.pack('>III', *o) for o in s) for s in given)
    job += struct.pack('>I', len(MOST)) + b''.join(struct.pack('>II', *x) for x in MOST.items())
    with tempfile.NamedTemporaryFile(dir=OUT, suffix='.job') as f:
        f.write(job)
        f.flush()
        try:
            p = subprocess.run([BIN, f.name], capture_output=True, text=True, timeout=600)
        except subprocess.TimeoutExpired:
            return dict(verdict='NORUN', why='ran out of time', runs=0, good=0, cover=0, map='')
    if p.returncode or not p.stdout:
        return dict(verdict='NORUN', why=f'the checker failed ({p.returncode}) {p.stderr[:200]}', runs=0, good=0, cover=0, map='')
    a, why, cov = p.stdout.split('\n')[:3]
    ws, cov = ws[first:], cov[first:]
    for name in GIVES_BYTE + (WRITES_PAK,):
        why = why.replace(f'{at[name + chr(39)]:08X}', name)
    v, runs, good, incon, trap, _, _ = a.split()
    # a break after a division, and the padding, never run
    want = [i for i, w in enumerate(ws) if not (w >> 26 == 0 and w & 63 == 0xd)]
    hit = sum(cov[i] == '1' for i in want)
    pc = 100 * hit // max(1, len(want))
    if v == 'EQUAL' and pc < COVER:
        v = 'THIN'
    return dict(verdict=v, why=why, runs=int(runs), good=int(good), cover=pc, map=cov)


def mask_of(addr, text, name):
    rets = table()[2]
    m = rets.get(addr)
    c = ctype(text, name)
    return c if m is None else m


def inside(text, name, addr):
    """A second function in what the ROM's map holds for one: code behind an unconditional jump that nothing
    before it leads to. The C has a function of its own for it, under a comment 'At 0x..., inside NAME'.
    (its index in the ROM's words, its name in C)"""
    m = re.search(r'/\* At (0x[0-9A-F]{8}), inside ' + re.escape(name) + r'\b[^/]*\*/\s*\n[^\n;{(]*?(\w+)\s*\(', text)
    ws = rom.body(addr)
    k = (int(m.group(1), 16) - addr) // 4 if m else 0
    if not 2 <= k < len(ws) or flow(ws, k - 2)[1] not in ('end', 'jump'):
        return None
    seen, todo = set(), [0]
    while todo:
        i = todo.pop()
        if i in seen or i >= len(ws):
            continue
        seen.add(i)
        if ws[i] >> 26 == 0 and ws[i] & 63 == 8 and ws[i] >> 21 & 31 != 31:
            return None                                 # a switch: where it leads is not seen here
        nxt, kind = flow(ws, i)
        todo += nxt if kind else [i + 1]
        if kind and i + 1 < len(ws):
            seen.add(i + 1)
    return None if k in seen else (k, m.group(2))


def check_one(job):
    path, addr, name, spoil = job
    text = open(path, encoding='latin-1').read()
    try:
        obj = _obj(path)
    except objfile.CompileError:
        return dict(file=path, addr=addr, name=name, verdict='NOCC', why='does not compile', cover=0, runs=0, good=0, map='')
    if name not in obj.funcs or addr not in rom.byaddr():
        return dict(file=path, addr=addr, name=name, verdict='MISSING', why='', cover=0, runs=0, good=0, map='')
    local = {n: a for a, n, k in grade.tags(text)}
    ours, blob, bad = linked(obj, addr, name, local)
    note = ''
    if spoil is not None:
        ours, note = spoiled(ours, random.Random(spoil))
    if bad:
        r = dict(verdict='DIVERGENT', why='no address for ' + ' '.join(bad), cover=0, runs=0, good=0, map='')
    else:
        r = run(addr, ours, blob, mask_of(addr, text, name))
        if r['verdict'] == 'THIN' and spoil is None and addr not in states.GIVEN:
            r = run(addr, ours, blob, mask_of(addr, text, name), long=LONG)
        two = inside(text, name, addr) if spoil is None and r['verdict'] == 'THIN' else None
        if two and two[1] in obj.funcs:
            r = both(r, addr, *two, obj, local, text)
    r.update(file=path, addr=addr, name=name, note=note)
    return r


def both(r, addr, k, name, obj, local, text):
    """r, with the second function run too: a difference in either counts, and the code reached of both"""
    ws = rom.body(addr)
    ours, blob, bad = linked(obj, addr + 4 * k, name, local)
    if bad:
        return r
    q = run(addr + 4 * k, ours, blob, mask_of(addr + 4 * k, text, name), ws=ws[k:])
    if q['verdict'] not in ('EQUAL', 'THIN'):
        return dict(q, why=f'{name}, inside it: ' + q['why'], cover=r['cover'], map=r['map'])
    m = r['map'][:k] + q['map']
    want = [i for i, w in enumerate(ws) if not (w >> 26 == 0 and w & 63 == 0xd)]
    pc = 100 * sum(m[i] == '1' for i in want) // max(1, len(want))
    return dict(r, verdict='EQUAL' if pc >= COVER else 'THIN', runs=r['runs'] + q['runs'], good=r['good'] + q['good'], cover=pc, map=m)


_objs = {}


def _obj(path):
    if path not in _objs:
        _objs[path] = objfile.compile_file(path)
    return _objs[path]


def spoiled(ws, rnd):
    """One instruction changed in a way that matters: an offset, a constant, a branch's sense, a register."""
    ws = list(ws)
    pick = [i for i, w in enumerate(ws) if w and w >> 26 in (4, 5, 6, 7, 9, 0xa, 0xc, 0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2b, 0x31, 0x39)
            and w >> 21 & 31 != 29 and not (w >> 26 == 4 and w >> 16 & 0x3ff == 0)
            and not (w >> 26 == 9 and w >> 21 & 31 and w >> 21 & 31 != w >> 16 & 31)]
    if not pick:
        return ws, None
    i = rnd.choice(pick)
    w, op = ws[i], ws[i] >> 26
    if op in (4, 5, 6, 7):
        ws[i] = w ^ 1 << 26
    elif op in (9, 0xa, 0xc):
        ws[i] = w ^ 1
    else:
        ws[i] = w & 0xffff0000 | (w + 4 & 0xffff)
    return ws, f'+{4 * i:X}: {rom.dis(w)} -> {rom.dis(ws[i])}'


def main(v):
    build()
    table()
    if v[:1] == ['--control']:
        rs = [r for r in grade.all_files([os.path.abspath(f) for f in v[1:]] or None) if r['status'] == 'EXACT' and r['n'] > 6]
        jobs = [(r['file'], r['addr'], r['name'], None) for r in rs] + [(r['file'], r['addr'], r['name'], r['addr'] + k) for r in rs for k in (1, 2)]
        with Pool(8) as p:
            out = p.map(check_one, jobs, chunksize=1)
        same, bad = out[:len(rs)], [r for r in out[len(rs):] if r['note']]
        wrong = [r for r in same if r['verdict'] == 'DIVERGENT']
        missed = [r for r in bad if r['verdict'] != 'DIVERGENT']
        vs = {}
        for r in same:
            vs[r['verdict']] = vs.get(r['verdict'], 0) + 1
        print(f'{len(same)} byte exact functions: ' + ', '.join(f'{k} {n}' for k, n in sorted(vs.items())))
        for r in wrong:
            print(f'  wrongly DIVERGENT 0x{r["addr"]:08X} {r["name"]}: {r["why"]}')
        print(f'{len(bad)} spoiled ones: {len(bad) - len(missed)} found, {len(missed)} not')
        for r in missed[:60]:
            print(f'  missed 0x{r["addr"]:08X} {r["name"]} {r["note"]} ({r["verdict"]}, {r["cover"]}%)')
        return 1 if wrong else 0
    verbose = v[:1] == ['-v']
    if verbose:
        path = os.path.abspath(v[1])
        want = {int(x, 16) for x in v[2:]}
        jobs = [(path, a, n, None) for a, n, k in grade.tags(open(path, encoding='latin-1').read()) if not want or a in want]
    else:
        files = [os.path.abspath(f) for f in v] or [f for f in rom.sources() if f.endswith('.c')]
        jobs = [(r['file'], r['addr'], r['name'], None) for r in grade.all_files(files) if r['status'] not in ('EXACT', 'MISSING', 'NOCC', 'NOTAFUNC')]
    jobs.sort(key=lambda j: -rom.byaddr().get(j[1], {'size': 0})['size'])      # the long ones first
    with Pool(8) as p:
        out = p.map(check_one, jobs, chunksize=1)
    out.sort(key=lambda r: r['addr'])
    count = {}
    for r in out:
        count[r['verdict']] = count.get(r['verdict'], 0) + 1
        if r['verdict'] != 'EQUAL' or verbose:
            print(f'{r["verdict"]:9} 0x{r["addr"]:08X} {r["name"]}  {r["cover"]}% of the code in {r["good"]} runs  {r["why"]}')
        if verbose and r['map']:
            ws = rom.body(r['addr'])
            miss = [f'{r["addr"] + 4 * i:08X}' for i, c in enumerate(r['map']) if c == '0' and (not i or r['map'][i - 1] == '1')]
            if miss:
                print('          never reached from: ' + ' '.join(miss[:40]))
    if not verbose:
        q = os.path.join(OUT, 'results.csv')
        old = {}
        if v and os.path.exists(q):
            old = {r['addr']: r for r in csv.DictReader(open(q))}
        for r in out:
            old[f'0x{r["addr"]:08X}'] = dict(addr=f'0x{r["addr"]:08X}', name=r['name'], verdict=r['verdict'], cover=r['cover'], runs=r['good'], why=r['why'].replace(',', ';'))
        with open(q, 'w', newline='') as fh:
            w = csv.DictWriter(fh, ['addr', 'name', 'verdict', 'cover', 'runs', 'why'])
            w.writeheader()
            for k in sorted(old):
                w.writerow(old[k])
    print(', '.join(f'{k} {n}' for k, n in sorted(count.items())) or 'nothing to run')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
