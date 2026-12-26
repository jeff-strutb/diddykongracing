#!/usr/bin/env python3
"""Does our C do what the DS ROM's code does? Runs both from the same made-up states (tools/ds/equiv/equiv.c).

    equiv.py [FILE ...]           every tagged function of the files (default: all of src/ds) that is not byte
                                  exact; prints the ones that differ; results of files under src are merged
                                  into build/ds/equiv/results.csv
    equiv.py -v FILE [PLACE ...]  only these functions, exact or not, with the instructions never reached
    equiv.py --control [FILE ...] the checker's own test: byte exact functions must be EQUAL, and with one
                                  instruction spoiled they must be found out
    equiv.py --self N [SEED]      the same test without sources: N game functions of the ROM against a copy of
                                  themselves, and against two copies with one instruction spoiled
    equiv.py --self PLACE ...     that test for these functions
    -j N                          processes to use (4)

EQUAL      no run differed and at least 90% of the ROM function's instructions ran
THIN       no run differed, but less of it ran
DIVERGENT  a run differed; the line says where: ROM addresses in full, places in our code as +offset
NORUN      no run came to an end, or the C uses a name that no table gives an address

A place is MODULE:ADDR, as in rom.py.
"""
import bisect
import collections
import csv
import fcntl
import glob
import hashlib
import os
import pickle
import random
import re
import struct
import subprocess
import sys
import tempfile
import time
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import listing  # noqa: E402
import objfile  # noqa: E402
import rom  # noqa: E402

OUT = os.path.join(rom.ROOT, 'build', 'ds', 'equiv')
SRC = os.path.join(rom.ROOT, 'tools', 'ds', 'equiv', 'equiv.c')
BIN = os.path.join(OUT, 'equiv-' + hashlib.sha1(open(SRC, 'rb').read()).hexdigest()[:10])
CODE, DATA, DATA_END = 0x01E00000, 0x01E20000, 0x01E70000
GAME_END = 0x0205E400                                   # behind it main holds the libraries
COVER = 90
LONG = 5, 60                                            # a function of which too little ran: how much longer to look
SHALLOW = 1 << 16                                       # and then without running those it calls, even when they are given a place in its frame
F_THUMB, F_RUN, F_NEVER = 1, 2, 4

# The compiler's runtime: hand-written ARM code that always runs, whichever way it is entered.
RUNTIME = (0x02087768, 0x02089FC4)
# The names the compiler gives its calls there, when the tables of names do not have them.
SUPPORT = {
    '_s32_div_f': 0x02089674, '_u32_div_f': 0x02089880, '_ll_mul': 0x02089654, '_ll_udiv': 0x0208960C, '_ull_mod': 0x02089618,
    '_ll_sdiv': 0x0208945C, '_ll_mod': 0x0208944C,
    '_fadd': 0x02088558, '_fsub': 0x020891D4, '_fmul': 0x02088FE8, '_fdiv': 0x02088B30, '_fgr': 0x02088A6C, '_fls': 0x02088AC8,
    '_ffix': 0x02088F6C, '_fflt': 0x02088FA0, '_f2d': 0x02088EE8, '_d2f': 0x02087A80,
    '_dadd': 0x02087768, '_dsub': 0x020881A4, '_dmul': 0x02087C8C, '_ddiv': 0x02089A7C,
    '_dgr': 0x0208877C, '_dleq': 0x02088814, '_dls': 0x020888B8, '_deq': 0x02088954, '_dneq': 0x020889E0,
    '_ll_ufrom_d': 0x02087B84, '_dflt': 0x02087C10, '_dfltu': 0x02087C50,
}
# Those it does not have because nothing in it needs them, such as the shifts of 64 bits: C that calls one is not the original's.
ABSENT = {'_ll_shl', '_ll_sshr', '_ll_ushr', '_ffixu', '_ffltu', '_dfix', '_dgeq', '_fleq', '_fgeq', '_feq', '_fneq', '_ll_sfrom_d', '_dfixu',
          '_ll_sfrom_f', '_ll_ufrom_f', '_ll_sto_d', '_ll_uto_d', '_ll_sto_f', '_ll_uto_f'}
DIVIDES = {0x02089674: 1, 0x02089880: 2}                # signed and unsigned, quotient in r0 and rest in r1
sx = rom.sx


def build():
    os.makedirs(OUT, exist_ok=True)
    if not os.path.exists(BIN):
        tmp = BIN + str(os.getpid())
        subprocess.run(['clang', '-O2', '-w', '-o', tmp, SRC], check=True)
        os.replace(tmp, BIN)


# ---- what a function reads of its arguments, and what is done with a result ----
E = [('e', i) for i in range(4)]                        # what was in r0-r3 at the start
RES = [('r', 0), ('r', 1)]                              # what a call left in r0 and r1
POPPED = ('p', 0)


def token(v):
    return v is not None and v[0] in 'er'


class Look:
    """Follows a function from one place with what is known of each register: a value it began with, a place
    in the frame or a constant."""

    def __init__(self, mod, start, thumb, lo, hi, tokens):
        self.mod, self.m, self.thumb, self.lo, self.hi = mod, rom.modules()[mod], thumb, lo, hi
        self.used, self.soft, self.atret, self.nstack, self.va = {}, set(), set(), 0, None
        self.widths, self.writes, self.callees = {}, False, set()        # of the stack's words; whether it writes to memory; whom it calls
        regs = [None] * 16
        regs[:len(tokens)] = tokens
        regs[13] = ('s', 0)
        self.seen, self.todo, self.n, self.cond = {}, [(start, regs, {}, None)], 0, None
        self.homes = thumb and self.m.h(start) & 0xFE0F == 0xB40F or not thumb and self.m.has(start, 4) and self.m.w(start) & 0xFFFF000F == 0xE92D000F
        while self.todo and self.n < 6000:
            self.path(*self.todo.pop())

    def path(self, a, R, S, cond):
        self.cond = cond                                # ARM: the condition known to hold since the flags were last set
        while self.lo <= a < self.hi and self.m.has(a, 2 if self.thumb else 4):
            self.n += 1
            old = self.seen.get((a, self.cond))
            if old:
                oR, oS = old
                new, ch = [], False
                for x, y in zip(oR, R):
                    z = x if x == y or token(x) else y if token(y) else None
                    ch |= z != x
                    new.append(z)
                nS = dict(S)
                nS.update(oS)
                if not ch and nS == oS or self.n > 6000:
                    return
                R, S = new, nS
            self.seen[a, self.cond] = (list(R), dict(S))
            self.R, self.S = R, S
            to = (self.t if self.thumb else self.arm)(a)
            if not to:
                return
            for b in to[1:]:
                self.todo.append((b, list(R), dict(S), None))
            a = to[0]

    def rd(self, i, w=4):
        v = self.R[i]
        if token(v):
            self.used[v] = max(self.used.get(v, 0), w)
        return v

    def put(self, i, v=None):
        self.R[i] = v

    def load(self, i, addr, w):
        """register i from an abstract address"""
        v = None
        if addr and addr[0] == 's':
            o = addr[1] & ~3
            if o in self.S:
                v = self.S[o]
                if w < 4:
                    self.used[v] = max(self.used.get(v, 0), w)
                    v = None
            elif o >= 0:
                self.nstack = max(self.nstack, o // 4 + 1)
                self.widths[o // 4] = max(self.widths.get(o // 4, 0), w)
        if i is not None:
            self.put(i, v)

    def store(self, i, addr, w, quiet=False):
        if not addr or addr[0] != 's' and not (addr[0] == 'c' and 0x04000280 <= addr[1] < 0x040002C0):
            self.writes = True
        if addr and addr[0] == 's':
            o = addr[1] & ~3
            if w == 4 and token(self.R[i]):
                self.S[o] = self.R[i]
                return
            self.S.pop(o, None)
        if not quiet:
            self.rd(i, w)

    def call(self, t, tail=False):
        """t: (module, address) of the callee, or None"""
        R = self.R
        sig = takes(*t) if t else None
        self.callees.add(t)
        for i in range(4):
            v = R[i]
            hard = sig and (sig[0] >> i & 1 or sig[4])
            if token(v):
                if hard:
                    self.used[v] = max(self.used.get(v, 0), sig[3][i] or 4)
                elif v != ('e', i) and v[0] == 'e' and not sig:
                    self.used[v] = 4
                elif v[0] == 'e':
                    self.soft.add(v[1])
                elif v == ('r', 0) and i == 0 and not sig:
                    self.soft.add(0)
            elif v and v[0] == 's':
                for o, x in list(self.S.items()):
                    if v[1] <= o < v[1] + 64:
                        self.used[x] = 4
                if v[1] >= 0 and (hard or not sig):
                    self.nstack = max(self.nstack, v[1] // 4 + 1)
                    self.widths.update({j: 4 for j in range(v[1] // 4, 8)})
        if sig and sig[2] and R[13] and R[13][0] == 's':
            for k in range(sig[2]):
                x = self.S.get(R[13][1] + 4 * k)
                if x:
                    self.used[x] = max(self.used.get(x, 0), sig[5] >> 2 * k & 3 or 4)
        for i in (0, 1, 2, 3, 12, 14):
            R[i] = None

    def ret(self):
        for i in (0, 1):
            if token(self.R[i]):
                self.atret.add((i, self.R[i]))
        return []

    def leave(self, t):
        """a jump out of the function to t: a call whose result goes to our caller"""
        self.call(t)
        return []

    def add(self, x, k):
        return (x[0], x[1] + (sx(k & 0xffffffff, 32) if x[0] == 's' else k)) if x and x[0] in 'sc' else None

    def t(self, a):
        h, R, m = self.m.h(a), self.R, self.m
        d, s, n, k, op, r8 = h & 7, h >> 3 & 7, h >> 6 & 7, h >> 6 & 31, h >> 11, h >> 8 & 7
        nxt = [a + 2]
        if op < 3:
            if op == 0 and k == 0:
                R[d] = R[s]
                return nxt
            v = self.rd(s, 2 if op == 0 and k == 16 else 1 if op == 0 and k == 24 else 4)
            R[d] = ('c', v[1] << k & 0xffffffff) if op == 0 and v and v[0] == 'c' else None
        elif op == 3:
            if h >> 10 & 1 and not n:
                R[d] = R[s]
                return nxt
            x = self.rd(s)
            y = ('c', n) if h >> 10 & 1 else self.rd(n)
            R[d] = self.add(x, -y[1] if h >> 9 & 1 else y[1]) if y and y[0] == 'c' else self.add(y, x[1]) if x and x[0] == 'c' and not h >> 9 & 1 else None
        elif op == 4:
            R[r8] = ('c', h & 255)
        elif op == 5:
            self.rd(r8)
        elif op in (6, 7):
            R[r8] = self.add(self.rd(r8), h & 255 if op == 6 else -(h & 255))
        elif op == 8 and not h >> 10 & 1:
            o = h >> 6 & 15
            x, y = R[d] if o in (9, 15) else self.rd(d), self.rd(s)
            if o == 14 and x and y and x[0] == 's' and y == ('c', 3):
                R[d] = ('s', x[1] & ~3)
                if self.homes:
                    self.va = (R[d][1] + 20) // 4
            elif o not in (8, 10, 11):
                R[d] = None
        elif op == 8:
            D, M, o = d | h >> 4 & 8, h >> 3 & 15, h >> 8 & 3
            if o == 3:
                if h & 0x80:
                    self.rd(M)
                    self.call(None)
                    return nxt
                if M == 14 or R[M] == POPPED:
                    return self.ret()
                self.rd(M)
                tb = self.table(a)
                if tb:
                    return tb
                self.call(None)
                return []
            if o == 2:
                if D == 15:
                    return self.ret()
                R[D] = R[M] if M != 15 else None
            elif o == 0:
                x, y = self.rd(D) if D != 15 else None, self.rd(M) if M != 15 else None
                if D == 15:
                    return self.table(a)
                R[D] = self.add(x, y[1]) if y and y[0] == 'c' else self.add(y, x[1]) if x and x[0] == 'c' else None
            else:
                self.rd(D)
                self.rd(M)
        elif op == 9:
            p = (a + 4 & ~3) + 4 * (h & 255)
            R[r8] = ('c', m.w(p)) if m.has(p, 4) else None
        elif op in (10, 11):
            x, y, o = self.rd(s), self.rd(n), h >> 9 & 7
            ad = self.add(x, sx(y[1], 32)) if x and x[0] == 's' and y and y[0] == 'c' else self.add(y, sx(x[1], 32)) if y and y[0] == 's' and x and x[0] == 'c' else None
            w = (4, 2, 1, 1, 4, 2, 1, 2)[o]
            if o < 3:
                self.store(d, ad, w)
            else:
                self.load(d, ad, w)
        elif op in (12, 13, 14, 15, 16, 17):
            w = 4 if op < 14 else 1 if op < 16 else 2
            x = self.rd(s)
            ad = self.add(x, k * w)
            self.load(d, ad, w) if op & 1 else self.store(d, ad, w)
        elif op in (18, 19):
            ad = self.add(R[13], 4 * (h & 255))
            self.load(r8, ad, 4) if op & 1 else self.store(r8, ad, 4)
        elif op == 20:
            R[r8] = None
        elif op == 21:
            R[r8] = self.add(R[13], 4 * (h & 255))
        elif h >> 8 == 0xB0:
            R[13] = self.add(R[13], -4 * (h & 127) if h & 128 else 4 * (h & 127))
        elif h & 0xF600 == 0xB400:
            rs = [i for i in range(8) if h >> i & 1]
            if h & 0x800:
                for i in rs:
                    self.load(i, R[13], 4)
                    if not token(R[i]):
                        R[i] = POPPED
                    R[13] = self.add(R[13], 4)
                if h & 0x100:
                    R[13] = self.add(R[13], 4)
                    return self.ret()
            else:
                R[13] = self.add(R[13], -4 * (len(rs) + (h >> 8 & 1)))
                for j, i in enumerate(rs):
                    if i > 3 or not (h & 0x100 or rs[-1] > 3):      # r3 beside saved registers only fills the stack to eight bytes
                        self.store(i, self.add(R[13], 4 * j), 4, True)
        elif op in (24, 25):
            x = self.rd(r8)
            for i in range(8):
                if h >> i & 1:
                    self.load(i, x, 4) if op & 1 else self.store(i, x, 4)
                    x = self.add(x, 4)
            if not (op & 1 and h >> r8 & 1):
                R[r8] = x
        elif op in (26, 27):
            c = h >> 8 & 15
            if c == 15:
                self.writes = True
                for i in range(3):
                    self.rd(i)
                for i in (0, 1, 3):
                    R[i] = None
                return nxt
            if c == 14:
                return []
            return self.jump(a + 4 + 2 * sx(h & 255, 8), True) + nxt
        elif op == 28:
            return self.jump(a + 4 + 2 * sx(h & 0x7ff, 11), True)
        elif op == 30 and m.has(a + 2, 2):
            l2 = m.h(a + 2)
            t = a + 4 + sx((h & 0x7ff) << 12 | (l2 & 0x7ff) << 1, 23)
            if l2 >> 11 == 29:
                t &= ~3
            if self.lo < t < self.hi and not rom.func(self.mod, t):
                return [t]
            self.call(at(self.mod, t))
            return [a + 4]
        else:
            return []
        return nxt

    def jump(self, t, thumb):
        if self.lo <= t < self.hi:
            return [t]
        keep, held = list(self.R), dict(self.S)
        self.leave(at(self.mod, t))
        self.R[:], self.S = keep, held
        return []

    def table(self, a):
        """where the jump at a with a table behind it leads"""
        f = flow(self.mod, self.lo)
        for tb, (k, base, _) in f['tables'].items():
            if a < tb <= a + 4:
                return [base + sx(self.m.h(tb + 2 * i), 16) & ~1 for i in range(k)]
        return []

    def arm(self, a):
        w, R, m = self.m.w(a), self.R, self.m
        c, nxt = w >> 28, [a + 4]
        n, d, s, k = w >> 16 & 15, w >> 12 & 15, w >> 8 & 15, w & 15
        if c == 15:
            if w >> 25 == 0x7D:
                self.call(at(self.mod, a + 8 + 4 * sx(w & 0xffffff, 24) + (w >> 23 & 2)))
            return nxt
        branch, known = w >> 24 & 15 in (10, 11), self.cond
        if c != 14:                                     # what it would do is one path, going on the other
            if known == c ^ 1:
                return nxt
            if known != c:
                self.todo.append((a + 4, list(R), dict(self.S), None if branch else c ^ 1))
        kind, op = w >> 26 & 3, w >> 21 & 15
        sets = kind == 0 and (w >> 20 & 1 and (w >> 25 & 1 or w & 0x90 != 0x90 or not w & 0x60) or op in (9, 11) and not w >> 20 & 1 and w & 0xF000 == 0xF000)
        self.cond = None if branch or sets or w & 0x0FFFFFF0 == 0x012FFF30 or w >> 24 & 15 == 15 else c if c != 14 else known
        b24 = a + 8 + 4 * sx(w & 0xffffff, 24)
        if w >> 24 & 15 == 10:
            return self.jump(b24, False)
        if w >> 24 & 15 == 11:
            self.call(at(self.mod, b24))
            return nxt
        if w & 0x0FFFFFF0 == 0x012FFF10:
            if k == 14 or R[k] == POPPED:
                return self.ret()
            self.rd(k)
            self.call(None)
            return []
        if w & 0x0FFFFFF0 == 0x012FFF30:
            self.rd(k)
            self.call(None)
            return nxt
        if w >> 24 & 15 == 15:
            self.writes = True
            for i in range(3):
                self.rd(i)
            for i in (0, 1, 3):
                R[i] = None
            return nxt
        if w >> 24 & 15 == 14:
            self.writes = True
            R[d] = None if w >> 20 & 1 else self.rd(d) and None
            return nxt
        if w & 0x0FBF0FFF == 0x010F0000:
            R[d] = None
            return nxt
        if w & 0x0DB0F000 == 0x0120F000:
            self.writes = True
            if not w >> 25 & 1:
                self.rd(k)
            return nxt
        if w & 0x0F0000F0 == 0x90 or w & 0x0F900090 == 0x01000080 or w & 0x0F900FF0 == 0x01000050 or w & 0x0FB00FF0 == 0x01000090 or w & 0x0FFF0FF0 == 0x016F0F10:
            long = w & 0x0F8000F0 == 0x00800090 or w & 0x0FF00090 == 0x01400080
            self.writes |= w & 0x0FB00FF0 == 0x01000090
            self.rd(k)
            if w & 0x0FFF0FF0 != 0x016F0F10 and w & 0x0FB00FF0 != 0x01000090 and w & 0x0F900FF0 != 0x01000050:
                self.rd(s)
            elif w & 0x0FFF0FF0 != 0x016F0F10:
                self.rd(n)
            if w & 0x0FC000F0 == 0x90 or w & 0x0F900090 == 0x01000080 and not long:
                if w >> 21 & 1 and w & 0x0FC000F0 == 0x90 or w & 0x0F600090 == 0x01000080:
                    self.rd(d)
                R[n] = None
            elif long:
                if w & 0x0F8000F0 != 0x00800090 or w >> 21 & 1:
                    self.rd(n)
                    self.rd(d)
                R[n] = R[d] = None
            else:
                R[d] = None
            return nxt
        if w & 0x0E000090 == 0x90 and w & 0x60:
            x = self.rd(n) if n != 13 else R[13]
            o = ('c', w >> 4 & 0xf0 | k) if w >> 22 & 1 else self.rd(k)
            y = self.add(x, o[1] if w >> 23 & 1 else -o[1]) if o and o[0] == 'c' else None
            ad, op, ld = y if w >> 24 & 1 else x, w >> 5 & 3, w >> 20 & 1
            if not w >> 24 & 1 or w >> 21 & 1:
                R[n] = y
            if ld:
                self.load(d, ad, 1 if op == 2 else 2)
            elif op == 1:
                self.store(d, ad, 2)
            else:
                for j in range(2):
                    (self.load if op == 2 else self.store)(d + j & 15, self.add(ad, 4 * j), 4)
            return nxt
        if w >> 26 & 3 == 0:
            op, S = w >> 21 & 15, w >> 20 & 1
            if w >> 25 & 1:
                r = w >> 7 & 30
                y = ('c', ((w & 255) >> r | (w & 255) << 32 - r) & 0xffffffff)
            else:
                plain = not w >> 4 & 0xff
                y = R[k] if op == 13 and plain else self.rd(k, 2 if w >> 4 & 0xff == 0x80 else 1 if w >> 4 & 0xff == 0xC0 else 4) if k != 15 else None
                if w >> 4 & 1:
                    self.rd(s)
                if not plain:
                    y = None
            x = None if op in (13, 15) else R[13] if n == 13 else self.rd(n) if n != 15 else None
            v = None
            if op == 13:
                v = y
            elif op == 4:
                v = self.add(x, sx(y[1], 32)) if y and y[0] == 'c' else self.add(y, x[1]) if x and x[0] == 'c' else None
            elif op == 2 and y and y[0] == 'c':
                v = self.add(x, -y[1])
            elif op == 14 and x and x[0] == 's' and y == ('c', 3):
                v = ('s', x[1] & ~3)
                if self.homes:
                    self.va = (v[1] + 20) // 4
            if op in (8, 9, 10, 11) and S:
                return nxt
            if d == 15:
                if n == 15 and op == 4:
                    out, p = [a + 4], a + 8
                    while m.has(p, 4) and m.w(p) >> 24 == 0xEA and len(out) < 200:
                        out.append(p)
                        p += 4
                    return out
                return self.ret() if op == 13 and k == 14 else []
            R[d] = v
            return nxt
        if w >> 26 & 3 == 1:
            ld, w_ = w >> 20 & 1, 1 if w >> 22 & 1 else 4
            x = R[13] if n == 13 else self.rd(n) if n != 15 else ('c', a + 8)
            o = self.rd(k) if w >> 25 & 1 else ('c', w & 0xfff)
            if w >> 25 & 1 and w >> 4 & 0xff:
                o = None
            y = self.add(x, o[1] if w >> 23 & 1 else -o[1]) if o and o[0] == 'c' else None
            ad = y if w >> 24 & 1 else x
            if n != 15 and (not w >> 24 & 1 or w >> 21 & 1):
                R[n] = y
            if ld and n == 15 and ad and m.has(ad[1], 4):
                R[d] = ('c', m.w(ad[1]))
            elif ld:
                self.load(d, ad, w_)
                if n == 13 and not token(R[d]):
                    R[d] = POPPED
            else:
                self.store(d, ad, w_, n == 13 and w >> 21 & 1)
            return (self.ret() if n == 13 else []) if ld and d == 15 else nxt
        if w >> 25 & 7 == 4:
            rs = [i for i in range(16) if w >> i & 1]
            up, pre, ld = w >> 23 & 1, w >> 24 & 1, w >> 20 & 1
            x = R[13] if n == 13 else self.rd(n)
            lo = x if up else self.add(x, -4 * len(rs))
            if pre == up:
                lo = self.add(lo, 4)
            if w >> 21 & 1:
                R[n] = self.add(x, 4 * len(rs) if up else -4 * len(rs))
            for j, i in enumerate(rs):
                if ld:
                    self.load(i, self.add(lo, 4 * j), 4) if i != 15 else None
                    if i != 15 and n == 13 and not token(R[i]):
                        R[i] = POPPED
                elif n != 13 or i > 3 or rs[-1] <= 3:
                    self.store(i, self.add(lo, 4 * j), 4, n == 13)
            return self.ret() if ld and rs[-1:] == [15] else nxt
        return nxt


_flow = {}


def flow(mod, a):
    if (mod, a) not in _flow:
        r = rom.func(mod, a)
        _flow[mod, a] = rom.flow(rom.modules()[mod], a, r.thumb, r.addr + r.size)
    return _flow[mod, a]


def at(mod, t):
    """the function that code of mod reaches at address t: (module, address) or None"""
    to = rom.find(t, mod)
    if to is None and mod in ('main', 'itcm') or to and not rom.func(to, t):
        return None
    return (to, t) if to else None


_takes, _effect = {}, {}


def takes(mod, a):
    """-> (r0-r3 it reads, those it may only pass on, words read of the stack, widths, first of any number of arguments,
    widths of the stack's words, two bits each, 0 for all of it)"""
    if (mod, a) in _takes:
        return _takes[mod, a]
    _takes[mod, a] = (0, 15, 0, (0, 0, 0, 0), 0, 0)     # it calls itself: nothing known yet
    r = rom.func(mod, a)
    if not r:
        return _takes[mod, a]
    k = Look(mod, a, r.thumb, a, a + r.size, E)
    live = sum(1 << i for i in range(4) if E[i] in k.used)
    va = k.va if k.va and 0 < k.va <= 4 else 0
    if va:
        live = (1 << va) - 1
    _takes[mod, a] = (live, sum(1 << i for i in k.soft) & ~live, 0 if va else min(k.nstack, 8), tuple(k.used.get(E[i], 0) % 4 for i in range(4)), va,
                      sum(k.widths.get(i, 4) % 4 << 2 * i for i in range(8)))
    _effect[mod, a] = (k.writes or k.n >= 6000, k.callees)
    return _takes[mod, a]


_quiet = {}


def quiet(mod, a):
    """whether it surely writes nothing but its own frame, nor does anything it calls: then memory is the same after it"""
    if mod == 'main' and RUNTIME[0] <= a < RUNTIME[1]:
        return True
    if (mod, a) not in _quiet:
        _quiet[mod, a] = False
        takes(mod, a)
        writes_, callees = _effect.get((mod, a), (True, ()))
        _quiet[mod, a] = not writes_ and all(c and quiet(*c) for c in callees)
    return _quiet[mod, a]


_gives = {}


def gives(mod, a, depth=0):
    """which of r0 and r1 a caller reads: bits 1 and 2, and 4 when it is also reached by pointer or by nobody we see"""
    if (mod, a) in _gives:
        return _gives[mod, a]
    w = tables()
    got = 4 if (mod, a) in w['pointed'] else 0
    sites = w['callers'].get((mod, a), []) + w['callers'].get((None, a), [])
    _gives[mod, a] = got
    for m, f, s in sites[:60]:
        r = rom.func(m, f)
        if got & 3 == 3 or got & 1 and len(sites) > 12:
            break
        h = rom.modules()[m]
        if r.thumb and h.h(s) >> 11 != 30 or not r.thumb and h.w(s) >> 28 < 15 and h.w(s) >> 24 & 15 == 10:      # a jump: its result is the caller's
            got |= gives(m, f, depth + 1) & 3 if depth < 5 else 0
            continue
        k = Look(m, s + 4, r.thumb, f, f + r.size, RES)
        got |= sum(1 << i for i in (0, 1) if RES[i] in k.used)
        if 0 in k.soft:
            got |= 1
        for i, x in k.atret:
            if i == x[1] and not got >> i & 1 and depth < 5:
                got |= gives(m, f, depth + 1) & 1 << i
    _gives[mod, a] = got if sites else got | 4
    return _gives[mod, a]


# ---- the world: what the checker has to know of the whole program, made once and kept in build/ds/equiv ----
def writes(r, named, stores):
    """addresses of the program's data that a Thumb function stores to, with whether an index is added"""
    m, f, at_ = rom.modules()[r.mod], flow(r.mod, r.addr), {}
    for a in sorted(f['code']):
        h = m.h(a)
        op, d, s, n, r8 = h >> 11, h & 7, h >> 3 & 7, h >> 6 & 7, h >> 8 & 7
        if op == 9:
            p = (a + 4 & ~3) + 4 * (h & 255)
            v = m.w(p) if m.has(p, 4) else 0
            at_.pop(r8, None)
            if 0x02000000 <= v < 0x02147B80 or 0x027E0000 <= v < 0x027E1000:
                at_[r8] = (v, False)
                named.add((r.mod, v))
        elif op in (12, 14, 16) and s in at_:
            stores.add((r.mod, at_[s][0] + (h >> 6 & 31) * {12: 4, 14: 1, 16: 2}[op], at_[s][1]))
        elif op == 10 and h >> 9 & 3 != 3:
            for x in (s, n):
                if x in at_:
                    stores.add((r.mod, at_[x][0], True))
        elif op == 24 and r8 in at_:
            stores.add((r.mod, at_[r8][0], True))
        elif op == 0 and not h >> 6 & 31 or op == 3 and h >> 10 & 1:
            k = 0 if op == 0 else n if not h >> 9 & 1 else -n
            v = at_.get(s)
            at_.pop(d, None)
            if v:
                at_[d] = (v[0] + k, v[1])
        elif op == 3:
            v = at_.get(s) or at_.get(n)
            at_.pop(d, None)
            if v:
                at_[d] = (v[0], True)
        elif op in (6, 7) and r8 in at_:
            at_[r8] = (at_[r8][0] + (h & 255 if op == 6 else -(h & 255)), at_[r8][1])
        elif op < 3 or op == 8 and not h >> 10 & 1 or op in (11, 13, 15, 17):
            at_.pop(d, None)
        elif op in (4, 19, 20, 21):
            at_.pop(r8, None)
        elif op == 30:
            for i in (0, 1, 2, 3):
                if i in at_ and at(r.mod, f['calls'].get(a, (0,))[0]) is None:
                    stores.add((r.mod, at_[i][0], True))
                at_.pop(i, None)


_tables = None


def tables():
    global _tables
    if _tables:
        return _tables
    build()
    h = hashlib.sha1(open(rom.FUNCS, 'rb').read() + open(os.path.abspath(__file__), 'rb').read() + open(rom.__file__, 'rb').read()).hexdigest()[:16]
    q = os.path.join(OUT, f'program-{h}.pickle')
    if os.path.exists(q):
        _tables = pickle.load(open(q, 'rb'))
        return _tables
    ms = rom.modules()
    callers, pointed, named, stores, inside = collections.defaultdict(list), set(), set(), set(), collections.defaultdict(set)
    across = collections.Counter()
    memory = set()
    leafs = {}
    for r in rom.rows():
        f, m = flow(r.mod, r.addr), ms[r.mod]
        for s, (t, th) in f['calls'].items():
            to = rom.find(t, r.mod)
            callers[to, t].append((r.mod, r.addr, s))
            if to is None:
                for o in rom.LOW + rom.HIGH:
                    if rom.func(o, t):
                        across[r.mod, o] += 1
        for p in f['lits']:
            if m.has(p, 4):
                v = m.w(p)
                t = rom.find(v & ~1, r.mod)
                if t and rom.func(t, v) and bool(v & 1) == rom.func(t, v).thumb:
                    pointed.add((t, v & ~1))
        inside[r.mod].update(range(r.addr & ~3, r.addr + r.size, 4))
        if r.thumb:
            writes(r, named, stores)
        if (r.mod == 'main' and r.addr >= GAME_END or r.mod == 'itcm') and r.size < 400:
            leafs[r.mod, r.addr] = memory_routine(r, f, m)
    for n, m in ms.items():
        for a, v in rom.pointers(m):
            if a not in inside[n]:
                t = rom.find(v & ~1, n)
                if t and v and rom.func(t, v) and bool(v & 1) == rom.func(t, v).thumb:
                    pointed.add((t, v & ~1))
    memory = {k for k, v in leafs.items() if v}
    _tables = dict(callers=dict(callers), pointed=pointed, named=sorted(named), stores=stores, across=across, memory=memory)
    for old in [f for k in ('program-*', 'world-*', 'equiv-*') for f in glob.glob(os.path.join(OUT, k))]:
        try:                                            # left by earlier versions; young ones may be in use
            if h not in old and old != BIN and os.path.getmtime(old) < time.time() - 7200:
                os.unlink(old)
        except OSError:
            pass
    tmp = q + str(os.getpid())
    pickle.dump(_tables, open(tmp, 'wb'))
    os.replace(tmp, q)
    return _tables


def memory_routine(r, f, m):
    """a leaf that loops over memory it is given and touches nothing else: copying, clearing, comparing"""
    if f['calls'] or f['tables'] or f['bad']:
        return False
    if any(m.has(p, 4) and (rom.RAM[0] <= m.w(p) < 0x02800000 or 0x04000000 <= m.w(p) < 0x05000000) for p in f['lits']):
        return False
    loop = mem = False
    for a in f['code']:
        if r.thumb:
            h = m.h(a)
            if h & 0xFF80 == 0x4780 or h >> 8 == 0xDF:
                return False
            if h >> 12 == 13 and sx(h & 255, 8) < 0 or h >> 11 == 28 and sx(h & 0x7ff, 11) < 0:
                loop = True
            mem |= h >> 11 in (10, 11, 12, 14, 16, 24)
        else:
            w = m.w(a)
            if w >> 24 & 15 in (14, 15) or w & 0x0FFFFFF0 == 0x012FFF30 or w & 0x0F900000 == 0x01000000 and w & 0x90 != 0x90 and w & 0x0FFFFFF0 != 0x012FFF10:
                return False
            loop |= w >> 24 & 15 == 10 and w >> 23 & 1
            mem |= w >> 25 & 7 in (2, 3, 4)
    return bool(loop and mem)


def partner(mod):
    """the overlay that lies in the other place while mod runs, by the calls that lead there"""
    if mod not in rom.LOW + rom.HIGH:
        return None
    w, other = tables(), rom.HIGH if mod in rom.LOW else rom.LOW
    c = [(w['across'][mod, o] + w['across'][o, mod], o) for o in other]
    return max(c)[1] if max(c)[0] else None


def world(mod):
    """the file with everything in memory while a function of mod runs"""
    tb = tables()
    over = [o for o in (mod, partner(mod)) if o in rom.LOW + rom.HIGH]
    ms = [('main', rom.modules()['main']), ('itcm', rom.modules()['itcm']), ('dtcm', rom.modules()['dtcm'])] + [(o, rom.modules()[o]) for o in over]
    h = hashlib.sha1(open(rom.FUNCS, 'rb').read() + open(os.path.abspath(__file__), 'rb').read() + open(rom.__file__, 'rb').read()).hexdigest()[:16]
    q = os.path.join(OUT, f'world-{"-".join(o for o in over) or "main"}-{h}.bin')
    if os.path.exists(q):
        return q
    names = {n for n, _ in ms}
    fns = {}
    for r in rom.rows():
        if r.mod in names:
            fl = (F_THUMB if r.thumb else 0) | (F_RUN if (r.mod, r.addr) in tb['memory'] else 0) | (DIVIDES.get(r.addr, 0) if r.mod == 'main' else 0) << 8
            fns[r.addr] = (r.addr, r.addr + r.size, fl)
    for a, k in DIVIDES.items():
        fns.setdefault(a, (a, a + 4, k << 8))
    fns = [fns[a] for a in sorted(fns)]
    head = 16 + 12 * len(ms) + 12 + 12 * len(fns)
    blob, reg, base = b'', b'', {}
    for n, m in ms:
        base[n] = head + len(blob)
        reg += struct.pack('<3I', m.base, m.end, base[n])
        blob += m.data + b'\0' * (-len(m.data) % 4)
    var = bytearray((head + len(blob)) // 4 + 4)
    marks = sorted({a for n, a in tb['named'] if n in names})
    for n, a, wide in tb['stores']:
        t = rom.find(a, n) if n in names else None
        if t in base and rom.modules()[t].has(a & ~3, 4):
            end = marks[bisect.bisect_right(marks, a)] if wide and bisect.bisect_right(marks, a) < len(marks) else a + 1
            for x in range(a & ~3, min(max(end, a + 1), rom.modules()[t].end), 4):
                var[(base[t] + x - rom.modules()[t].base) // 4] = 1
    for r in rom.rows():                                # code and the tables in it are never made up
        if r.mod in names:
            i = (base[r.mod] + r.addr - rom.modules()[r.mod].base) // 4
            var[i:i + r.size // 4 + 1] = bytes(r.size // 4 + 1)
    out = struct.pack('<4I', len(ms), 1, len(fns), head + len(blob)) + reg + struct.pack('<3I', *RUNTIME, 0) + b''.join(struct.pack('<3I', *f) for f in fns) + blob + bytes(var)
    tmp = q + str(os.getpid())
    open(tmp, 'wb').write(out)
    os.replace(tmp, q)
    return q


# ---- our side ----
class Bad(Exception):
    pass


def tags(text):
    """[((module, address), name, implements or draft)]"""
    out = []
    for x in rom.TAG.finditer(text):
        mod, _, a = x.group(2).partition(':')
        out.append(((mod, int(a, 16)), x.group(3), x.group(1)))
    return out


def sources():
    return sorted(f for e in ('*.c', '*.cpp') for f in glob.glob(os.path.join(rom.ROOT, 'src', 'ds', '**', e), recursive=True))


_tagged = None


def tagged(name):
    global _tagged
    if _tagged is None:
        _tagged = {}
        for q in sources():
            for p, n, k in tags(open(q, encoding='latin-1').read()):
                _tagged[n] = p
    return _tagged.get(name)


def resolve(name, own):
    p = own.get(name) or listing.resolve(name) or tagged(name)
    if not p and re.match(r'_ZNK?\d', name):            # a member function stands for the C function of its name
        p = grade.address(name, own)
    x = re.match(r'_Z(\d+)', name)                      # a C++ function that was not declared extern "C"
    if not p and x:
        return resolve(name[x.end():x.end() + int(x.group(1))], own)
    return p or (('main', SUPPORT[name]) if name in SUPPORT else None)


def number(p):
    """the address of a place as a pointer to it holds it: odd for Thumb code"""
    r = rom.func(*p)
    return p[1] | 1 if r and r.thumb else p[1]


def bl(at_, t, thumb):
    """a call at at_ in Thumb or ARM code to t (odd: Thumb)"""
    if thumb:
        off = (t & ~1) - (at_ + 4) if t & 1 else (t & ~3) - (at_ + 4 & ~3)
        if not -0x400000 <= off < 0x400000:
            raise Bad(f'{t:08X} is too far')
        return struct.pack('<HH', 0xF000 | off >> 12 & 0x7ff, (0xF800 if t & 1 else 0xE800) | off >> 1 & 0x7ff)
    off = (t & ~1) - (at_ + 8)
    return struct.pack('<I', 0xFA000000 | (off & 2) << 23 | off >> 2 & 0xffffff if t & 1 else 0xEB000000 | off >> 2 & 0xffffff)


def linked(obj, name, own, code=CODE):
    """The function's code with every address filled in, with whatever else of the object it needs.
    -> dict(code, entry, thumb, data, syms, missing, loose), entry and syms as the checker wants them"""
    sec0, off0, size0, thumb0 = obj.funcs[name]
    funcs = {(s, o): (n, t) for n, (s, o, z, t) in obj.funcs.items()}
    place, text, data, missing, loose = {sec0: code}, bytearray(), bytearray(), set(), set()
    order, todo = [], [sec0]
    code_end, data_end = code, DATA
    done = set()

    def lay(i):
        nonlocal code_end, data_end
        if i in place and i != sec0 or i in done:
            return
        done.add(i)
        s = obj.secs[i]
        if s['flags'] & 4:
            place[i] = code_end
            code_end += s['size'] + 15 & ~15
        else:
            place[i] = data_end
            data_end += s['size'] + 31 & ~15
        if code_end > code + 0x20000 or data_end > DATA_END:
            raise Bad('too large')
        order.append(i)
        todo.append(i)

    todo = []
    lay(sec0)

    def target(si, add, asfunc):
        y = obj.syms[si]
        n = y['name']
        if not y['sec'] or y['sec'] >= 0xff00:
            p = resolve(n, own)
            if not p:
                missing.add(n)
                return code | 1 if asfunc else 0
            return number(p) + add
        lay_ = y['sec']
        f = funcs.get((y['sec'], (y['value'] & ~1) + (0 if asfunc or y['type'] != 3 else add)))
        if obj.secs[y['sec']]['flags'] & 4:
            if f and f[0] in own:
                return number(own[f[0]]) + (0 if y['type'] == 3 else add)
            lay(lay_)
            v = place[lay_] + (y['value'] & ~1) + add
            return v | 1 if f and f[1] else v
        p = listing.resolve(n) if n and n[0] not in '.@$' else None
        if p:
            return p[1] + add
        w = grade.own_tables(obj, own).get(lay_)            # the source's own globals and tables: where the ROM has them
        if w and w[0] and not w[2]:
            return w[1] + y['value'] + add
        lay(lay_)
        if obj.secs[lay_]['flags'] & 1 and n and n[0] not in '.@$':
            loose.add(n)
        return place[lay_] + y['value'] + add

    out = {}
    while todo:
        i = todo.pop(0)
        b = bytearray(obj.data[i])
        out[i] = b
        for o, (ty, si, add) in sorted(obj.rel.get(i, {}).items()):
            if ty == 2:
                struct.pack_into('<I', b, o, target(si, add, False) & 0xffffffff)
            elif ty == 10:
                b[o:o + 4] = bl(place[i] + o, target(si, add + 4, True), True)
            elif ty in (1, 28, 29):
                w, = struct.unpack_from('<I', b, o)
                t = target(si, add + 8, True)
                if w >> 24 & 15 == 11:
                    if t & 1 and w >> 28 not in (14, 15):
                        raise Bad('a call on a condition from ARM to Thumb code')
                    x, = struct.unpack('<I', bl(place[i] + o, t, False))
                    struct.pack_into('<I', b, o, x if t & 1 else w & 0xFF000000 | x & 0xffffff)
                else:
                    struct.pack_into('<I', b, o, w & 0xFF000000 | t - (place[i] + o + 8) >> 2 & 0xffffff)
            elif ty not in (0, 40):
                raise Bad(f'a relocation of kind {ty}')
    text, data, syms = bytearray(code_end - code), bytearray(data_end - DATA), []
    for i, b in out.items():
        if obj.secs[i]['flags'] & 4:
            text[place[i] - code:place[i] - code + len(b)] = b
        else:
            data[place[i] - DATA:place[i] - DATA + len(b)] = b
            for y in obj.syms:
                if y['sec'] == i and y['type'] != 3 and y['size']:
                    syms.append((place[i] + y['value'], y['size']))
    return dict(code=bytes(text), entry=off0, size=size0, thumb=thumb0, data=bytes(data), syms=sorted(set(syms)), missing=sorted(missing), loose=sorted(loose))


def same_bytes(mod, a, v, L):
    """whether the ROM has at v what our data has at a"""
    i = bisect.bisect_right(L['syms'], (a, 1 << 32)) - 1
    if i < 0 or not L['syms'][i][0] <= a < L['syms'][i][0] + L['syms'][i][1]:
        return False
    s, z = L['syms'][i]
    v -= a - s
    t = rom.find(v, mod)
    m = rom.modules().get(t)
    if not m or not m.has(v, z):
        return False
    d = L['data'][s - DATA:s - DATA + z]
    if m.data[v - m.base:v - m.base + z] == d:
        return True
    return not z % 4 and all(x == y or DATA <= x < DATA_END and x != a and same_bytes(mod, x, y, L)
                             for x, y in zip(struct.unpack(f'<{z // 4}I', d), struct.unpack(f'<{z // 4}I', m.data[v - m.base:v - m.base + z])))


def exact(obj, name, own, mod, a):
    """whether our function is the ROM's, word for word, its addresses filled in"""
    r = rom.func(mod, a)
    s, o, z, th = obj.funcs[name]
    if not r or z not in (r.size, r.size + 2, r.size + 3, r.size - 2) or th != r.thumb:
        return False
    try:
        L = linked(obj, name, own, a - o)
    except Bad:
        return False
    m = rom.modules()[mod]
    n = min(z, r.size)
    x, y = L['code'][o:o + n], m.data[a - m.base:a - m.base + n]
    if L['missing']:
        return False
    for i in range(0, n & ~1, 2):
        if x[i:i + 2] != y[i:i + 2]:
            k = i & ~3
            if (s, 0) and (o + k) in obj.rel.get(s, {}) and obj.rel[s][o + k][0] == 2:
                p, q = struct.unpack_from('<I', x, k)[0], struct.unpack_from('<I', y, k)[0]
                if DATA <= p < DATA_END and same_bytes(mod, p, q, L):
                    continue
            return False
    return True


# ---- a run ----
def constants(mod, a):
    r, m, f = rom.func(mod, a), rom.modules()[mod], flow(mod, a)
    c = set()
    for x in sorted(f['code']):
        if r.thumb:
            h = m.h(x)
            if h >> 11 in (4, 5):
                c.add(h & 255)
                g = m.h(x + 2) if m.has(x + 2, 2) else 0
                if h >> 11 == 4 and g >> 11 == 0 and g >> 3 & 7 == h >> 8 & 7:
                    c.add((h & 255) << (g >> 6 & 31) & 0xffffffff)
        else:
            w = m.w(x)
            if w >> 25 & 7 == 1 and w >> 21 & 15 in (8, 9, 10, 11, 13):
                k = w >> 7 & 30
                c.add(((w & 255) >> k | (w & 255) << 32 - k) & 0xffffffff)
    for p in f['lits']:
        if m.has(p, 4) and not (rom.RAM[0] <= m.w(p) < 0x05000000):
            c.add(m.w(p))
    return sorted(c)


def info(p):
    live, soft, ns, wd, va, sw = takes(*p)
    return struct.pack('<4I4B2I', p[1], live, soft, ns, *[x & 3 for x in wd], va, sw | quiet(*p) << 16)


def called(mod, a):
    """the functions the ROM's code calls or names, as far as they can be told"""
    f, m = flow(mod, a), rom.modules()[mod]
    out = {at(mod, t) for t, _ in f['calls'].values()}
    for p in f['lits']:
        if m.has(p, 4):
            t = at(mod, m.w(p) & ~1)
            if t:
                out.add(t)
    return out - {None}


def named(mod, t):
    p = at(mod, t & ~1)
    n = listing.name(*p) if p else ''
    return f' ({n})' if n and not n.startswith('func_') else ''


def run(mod, a, L, mask, long=1, runs=1200, calls=()):
    r, m = rom.func(mod, a), rom.modules()[mod]
    ps = sorted({p for p in called(mod, a) | set(calls) | {(mod, a)}}, key=lambda p: p[1])
    ps = list({p[1]: p for p in ps if p[0] is not None}.values())
    cs = constants(mod, a)
    me = takes(mod, a)
    ns = 8 if me[4] else me[2]
    job = struct.pack('<16I', a, a + r.size, int(r.thumb), ns, mask, runs * (long & 0xffff), long, takes_whole().get((mod, a), 0) << 8, L['entry'], int(L['thumb']), len(L['code']), len(L['data']),
                      len(L['syms']), len(cs), len(ps), L['size'])
    job += b''.join(map(info, ps)) + b''.join(struct.pack('<2I', *s) for s in L['syms']) + struct.pack(f'<{len(cs)}I', *cs)
    job += L['code'] + b'\0' * (-len(L['code']) % 4) + L['data']
    w = world(mod)
    with tempfile.NamedTemporaryFile(dir=OUT, suffix='.job') as fh:
        fh.write(job)
        fh.flush()
        try:
            p = subprocess.run([BIN, w, fh.name], capture_output=True, text=True, timeout=120)
        except subprocess.TimeoutExpired:
            return dict(verdict='NORUN', why='ran out of time', runs=0, good=0, cover=0, map='')
    if p.returncode or not p.stdout:
        return dict(verdict='NORUN', why=f'the checker failed ({p.returncode}) {p.stderr[:200]}', runs=0, good=0, cover=0, map='')
    v, why, cov, drops = p.stdout.split('\n')[:4]
    v, n, good, incon, trap = v.split()
    f = flow(mod, a)
    hit = sum(cov[(x - a) // 2] == '1' for x in f['code'])
    pc = 100 * hit // max(1, len(f['code']))
    if v == 'EQUAL' and pc < COVER:
        v = 'THIN'
    if v == 'NORUN':
        why = drops
    why = re.sub(r'\b(calls|to) ([0-9A-F]{8})\b', lambda x: x.group() + named(mod, int(x.group(2), 16)), why)
    return dict(verdict=v, why=why, runs=int(n), good=int(good), cover=pc, map=cov, drops=drops)


_whole = None


def takes_whole():
    """arguments that are always a multiple of a power of two, by the rule of the function (config/ds/takes.csv)"""
    global _whole
    if _whole is None:
        _whole = {}
        for r in csv.DictReader(open(os.path.join(rom.CONF, 'takes.csv'), encoding='utf-8')):
            q = rom.place(r['place'])
            _whole[q] = _whole.get(q, 0) | (int(r['multiple']).bit_length() - 1) << 4 * int(r['register'][1:])
    return _whole


_void = None


def void():
    """functions reached by pointer that return nothing, as was seen from everybody who calls them (config/ds/void.csv)"""
    global _void
    if _void is None:
        _void = {rom.place(r['place']) for r in csv.DictReader(open(os.path.join(rom.CONF, 'void.csv'), encoding='utf-8'))}
    return _void


_objs = {}


def _obj(path):
    if path not in _objs:
        _objs[path] = objfile.compile_file(path)
    return _objs[path]


def check_one(job):
    path, mod, a, name, how, spoil = job
    r = dict(file=path, mod=mod, addr=a, name=name, note='', cover=0, runs=0, good=0, map='', why='', drops='')
    try:
        if how == 'self':
            L = copied(mod, a)
        else:
            text = open(path, encoding='latin-1').read()
            obj = _obj(path)
            own = {n: p for p, n, k in tags(text)}
            if name not in obj.funcs or not rom.func(mod, a):
                return dict(r, verdict='MISSING', why='not in the object' if name not in obj.funcs else 'no function of the ROM begins there')
            is_exact = exact(obj, name, own, mod, a)
            if how == 'draft' and is_exact:
                return dict(r, verdict='EXACT', cover=100)
            if how == 'control' and not is_exact:
                return dict(r, verdict='SKIP')
            L = linked(obj, name, own)
    except objfile.CompileError as e:
        return dict(r, verdict='NOCC', why='does not compile: ' + (str(e).splitlines() or [''])[0])
    except Bad as e:
        return dict(r, verdict='NORUN', why=str(e))
    if spoil is not None:
        L['code'], r['note'] = spoiled(L, mod, a, how == 'self', random.Random(spoil))
        if not r['note']:
            return dict(r, verdict='SKIP')
    if L['missing']:
        no = [n for n in L['missing'] if n in ABSENT]
        return dict(r, verdict='DIVERGENT' if no else 'NORUN', why='no address for ' + ' '.join(L['missing']) + (f' | the ROM has no {" ".join(no)}: the C must be another' if no else ''))
    mask = gives(mod, a) if (mod, a) not in void() else 0
    q = run(mod, a, L, mask)
    if q['verdict'] == 'THIN' and spoil is None:
        for n in LONG:
            q = run(mod, a, L, mask, long=n) if q['verdict'] == 'THIN' else q
        if q['verdict'] == 'THIN':
            s = run(mod, a, L, mask, long=LONG[1] | SHALLOW)
            if s['verdict'] in ('EQUAL', 'THIN'):
                both = ''.join('1' if '1' in x else '0' for x in zip(q['map'], s['map']))
                code = flow(mod, a)['code']
                pc = 100 * sum(both[(x - a) // 2] == '1' for x in code) // len(code)
                q.update(map=both, cover=pc, runs=q['runs'] + s['runs'], good=q['good'] + s['good'], verdict='EQUAL' if pc >= COVER else 'THIN')
            elif s['verdict'] == 'DIVERGENT':           # what it is given may be told apart where nobody looks: to be read
                q['why'] = 'with its callees not run: ' + s['why']
    if q['verdict'] == 'DIVERGENT' and L.get('loose'):
        q['why'] += ' | no ROM address: ' + ' '.join(L['loose'])
    r.update(q)
    return r


# ---- the self test ----
def copied(mod, a):
    """the ROM's own function, moved to where ours would lie"""
    r, m, f = rom.func(mod, a), rom.modules()[mod], flow(mod, a)
    end = max(a + r.size, f['end'])
    b = bytearray(m.data[a - m.base:end - m.base])
    if f['bad'] or any(not a <= p < end for p in f['lits']):
        raise Bad('the map does not know where it ends')
    for s, (t, th) in f['calls'].items():
        if r.thumb and m.h(s) >> 11 == 30:
            b[s - a:s - a + 4] = bl(CODE + s - a, t | 1 if th else t, True)
        elif not r.thumb and (m.w(s) >> 24 & 15 == 11 or m.w(s) >> 25 == 0x7D):
            x, = struct.unpack('<I', bl(CODE + s - a, t | 1 if th else t, False))
            struct.pack_into('<I', b, s - a, x if th else m.w(s) & 0xFF000000 | x & 0xffffff)
        elif not r.thumb:
            struct.pack_into('<I', b, s - a, m.w(s) & 0xFF000000 | t - (CODE + s - a + 8) >> 2 & 0xffffff)
        else:
            raise Bad('it jumps into another function')
    return dict(code=bytes(b), entry=0, size=len(b), thumb=r.thumb, data=b'', syms=[], missing=[], loose=[])


def spoiled(L, mod, a, own, rnd):
    """One instruction changed in a way that matters: an offset, a constant, a branch's sense."""
    r, m, f = rom.func(mod, a), rom.modules()[mod], flow(mod, a)
    b, base = bytearray(L['code']), L['entry']
    pick = []
    for x in sorted(f['code']):
        i = base + x - a
        if r.thumb:
            h = m.h(x)
            op, n = h >> 11, h
            if op == 26 or op == 27:
                n = h ^ 0x100 if h >> 8 & 15 < 14 else h
            elif op == 4:
                n = h ^ 1
            elif op in (5, 6, 7) and h & 255:
                n = h ^ 1
            elif op == 3 and h >> 10 & 1 and h >> 6 & 7:
                n = h ^ 0x40
            elif op in (12, 13, 14, 15, 16, 17):
                n = h ^ 0x40
            elif op in (0, 1, 2) and h >> 6 & 31:
                n = h ^ 0x40
            if n != h:
                pick.append((i, struct.pack('<H', n), x))
        else:
            w = m.w(x)
            n = w
            if w >> 28 < 14 and w >> 24 & 15 == 10:
                n = w ^ 1 << 28
            elif w >> 25 & 7 == 1 and w >> 16 & 15 != 13 and w >> 12 & 15 != 13 and w >> 21 & 15 not in (8, 9, 11) and w >> 16 & 15 != 15:
                n = w ^ 1
            elif w >> 25 & 7 == 2 and w >> 16 & 15 not in (13, 15):
                n = w ^ 4
            if n != w:
                pick.append((i, struct.pack('<I', n), x))
    if not pick:
        return L['code'], None
    i, new, x = rnd.choice(pick)
    note = f'{x:08X} {listing.disassemble(mod).get(x, "?")}: {b[i:i + len(new)][::-1].hex()} -> {new[::-1].hex()}'
    b[i:i + len(new)] = new
    return bytes(b), note


def pool(jobs, n):
    jobs = sorted(jobs, key=lambda j: -(rom.func(j[1], j[2]).size if rom.func(j[1], j[2]) else 0))
    if len(jobs) < 2 or n < 2:
        return [check_one(j) for j in jobs]
    with Pool(min(n, len(jobs))) as p:
        return p.map(check_one, jobs, chunksize=1)


def report_test(same, bad, what):
    bad = [r for r in bad if r['verdict'] != 'SKIP']
    same = [r for r in same if r['verdict'] != 'SKIP']
    wrong = [r for r in same if r['verdict'] == 'DIVERGENT']
    ran = {(r['mod'], r['addr']) for r in same if r['verdict'] in ('EQUAL', 'THIN')}
    bad = [r for r in bad if (r['mod'], r['addr']) in ran]
    missed = [r for r in bad if r['verdict'] != 'DIVERGENT']
    c = collections.Counter(r['verdict'] for r in same)
    print(f'{len(same)} {what}: ' + ', '.join(f'{k} {n}' for k, n in sorted(c.items())))
    for r in wrong:
        print(f'  wrongly DIVERGENT {listing.place(r["mod"], r["addr"])} {r["name"]}: {r["why"]}')
    for r in same:
        if r['verdict'] in ('NORUN', 'THIN'):
            print(f'  {r["verdict"]} {listing.place(r["mod"], r["addr"])} {r["name"]} {r["cover"]}%: {r["why"] or r["drops"]}')
    print(f'{len(bad)} spoiled ones: {len(bad) - len(missed)} found, {len(missed)} not' + (f' ({100 * (len(bad) - len(missed)) / len(bad):.1f}%)' if bad else ''))
    for r in missed[:60]:
        print(f'  missed {listing.place(r["mod"], r["addr"])} {r["name"]} {r["note"]} ({r["verdict"]}, {r["cover"]}%)')
    return 1 if wrong else 0


def game():
    return [r for r in rom.rows() if (r.mod == 'main' and r.addr < GAME_END or r.mod in rom.LOW + ('ov7', 'itcm')) and r.size > 12]


def never(r):
    """the places where code begins that never ran, each with its instruction"""
    f, dis, out, was = flow(r['mod'], r['addr']), listing.disassemble(r['mod']), [], True
    for x in sorted(f['code']):
        now = r['map'][(x - r['addr']) // 2] == '1'
        if was and not now:
            out.append(f'{x:08X} {dis.get(x, "?")}')
        was = now
    return out


def keep(out):
    """merges the results of the project's own sources into results.csv; several of us may do so at once"""
    out = [r for r in out if os.path.realpath(r['file']).startswith(os.path.realpath(os.path.join(rom.ROOT, 'src')) + os.sep)]
    if not out or os.environ.get('DKRDS_DEFINE'):       # the C beside the assembly is not what is counted
        return
    q = os.path.join(OUT, 'results.csv')
    with open(q + '.lock', 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        old = {}
        if os.path.exists(q):
            old = {r['place']: r for r in csv.DictReader(open(q))}
        for r in out:
            p = listing.place(r['mod'], r['addr'])
            old[p] = dict(place=p, name=r['name'], file=os.path.relpath(r['file'], rom.ROOT), verdict=r['verdict'], reached=r['cover'])
        tmp = q + str(os.getpid())
        with open(tmp, 'w', newline='') as fh:
            w = csv.DictWriter(fh, ['place', 'name', 'file', 'verdict', 'reached'])
            w.writeheader()
            for k in sorted(old):
                w.writerow(old[k])
        os.replace(tmp, q)


def main(v):
    n = 4
    if '-j' in v:
        i = v.index('-j')
        n = int(v[i + 1])
        v = v[:i] + v[i + 2:]
    if v[:1] in (['-h'], ['--help']):
        print(__doc__)
        return 0
    build()
    tables()
    if v[:1] == ['--self']:
        if len(v) > 1 and v[1].isdigit():
            fs = random.Random(int(v[2]) if len(v) > 2 else 1).sample(game(), int(v[1]))
        else:
            fs = [listing.find_func(x) for x in v[1:]]
        for m in {r.mod for r in fs}:
            world(m)
        jobs = [('', r.mod, r.addr, listing.name(r.mod, r.addr), 'self', s) for r in fs for s in (None, r.addr + 1, r.addr + 2)]
        out = pool(jobs, n)
        return report_test([r for r in out if not r['note'] and r['verdict'] != 'SKIP'], [r for r in out if r['note']], "of the ROM's functions against a copy")
    if v[:1] == ['--control']:
        fs = [os.path.abspath(f) for f in v[1:]] or sources()
        jobs = [(f, *p, name, 'control', s) for f in fs for p, name, k in tags(open(f, encoding='latin-1').read())
                if rom.func(*p) and rom.func(*p).size > 12 for s in (None, p[1] + 1, p[1] + 2)]
        out = pool(jobs, n)
        return report_test([r for r in out if not r['note'] and r['verdict'] != 'SKIP'], [r for r in out if r['note']], 'byte exact functions')
    verbose = v[:1] == ['-v']
    if verbose:
        path = os.path.abspath(v[1])
        want = [x.upper().split(':')[-1] for x in v[2:]]
        jobs = [(path, *p, name, 'named', None) for p, name, k in tags(open(path, encoding='latin-1').read()) if not want or f'{p[1]:08X}' in want or name.upper() in want]
    else:
        fs = [os.path.abspath(f) for f in v] or sources()
        jobs = [(f, *p, name, 'draft', None) for f in fs for p, name, k in tags(open(f, encoding='latin-1').read())]
    out = sorted(pool(jobs, n), key=lambda r: (r['mod'], r['addr']))
    count = collections.Counter(r['verdict'] for r in out)
    for r in out:
        if verbose or r['verdict'] not in ('EQUAL', 'EXACT'):
            ran = f'{r["cover"]}% of the code in {r["good"]} runs  ' if r['verdict'] in ('EQUAL', 'THIN') else ''
            print(f'{r["verdict"]:9} {listing.place(r["mod"], r["addr"])} {r["name"]}  {ran}{r["why"]}')
        if (verbose or r['verdict'] == 'THIN') and r['map'] and r['verdict'] != 'DIVERGENT':
            x = never(r)
            if x:
                print('          never reached from: ' + '; '.join(x[:12]) + (f' and {len(x) - 12} more' if len(x) > 12 else ''))
    keep([r for r in out if r['verdict'] != 'MISSING'])
    print(', '.join(f'{k} {c}' for k, c in sorted(count.items())) or 'nothing to run')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
