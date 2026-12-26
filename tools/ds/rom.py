#!/usr/bin/env python3
"""The Nintendo DS cartridge as the tools see it: its modules, its functions, a listing of each.

    rom.py modules             the parts of the program and where they lie
    rom.py map                 find every function and write config/ds/functions.csv; --check only compares
    rom.py list MODULE:ADDR    one function, with names, callers and constants worked in
    rom.py xref MODULE:ADDR    who uses an address
    rom.py words MODULE:ADDR N words of memory, each with what it points to

A place is written MODULE:ADDR (ov2:020E2200), because overlays 0-4 share one address range and 5-7
another. In a module that shares nothing the module may be left out.
"""
import bisect
import csv
import hashlib
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ROMFILE = os.path.join(ROOT, 'orig', 'ds', 'dkrds.nds')
CONF = os.path.join(ROOT, 'config', 'ds')
FUNCS = os.path.join(CONF, 'functions.csv')
SHA1 = 'bc1c8994e2ae67f7e30c28516dc9717eda790df9'
RAM = (0x01FF8000, 0x02400000)
# the tag above a function: @implements or @draft, its place, ds, its name
TAG = re.compile(r'@(implements|draft)\s+((?:main|itcm|ov\d):[0-9A-F]{8})\s+ds\s+(\w+)')


class Module:
    def __init__(self, name, base, data, bss, ctors=(0, 0)):
        self.name, self.base, self.data, self.end = name, base, data, base + len(data)
        self.bss_end, self.ctors = self.end + bss, ctors

    def has(self, a, n=1):
        return self.base <= a and a + n <= self.end

    def h(self, a):
        return struct.unpack_from('<H', self.data, a - self.base)[0]

    def w(self, a):
        return struct.unpack_from('<I', self.data, a - self.base)[0]


_mods = None


def modules():
    """name -> Module, in the order main, itcm, dtcm, ov0..ov7"""
    global _mods
    if _mods is None:
        d = open(ROMFILE, 'rb').read()
        if hashlib.sha1(d).hexdigest() != SHA1:
            sys.exit('rom: orig/ds/dkrds.nds is not Diddy Kong Racing DS (USA)')
        u = lambda o: struct.unpack_from('<I', d, o)[0]  # noqa: E731
        off, base, size = u(0x20), u(0x28), u(0x2c)
        w = lambda a: u(off + a - base)  # noqa: E731
        lst, lend, load, bss, bend = (w(0x2000B64 + 4 * k) for k in range(5))
        _mods = {'main': Module('main', base, d[off:off + load - base], bend - bss)}
        at = load
        for name, p in zip(('itcm', 'dtcm'), range(lst, lend, 12)):
            a, n, z = w(p), w(p + 4), w(p + 8)
            _mods[name] = Module(name, a, d[off + at - base:off + at - base + n], z)
            at += n
        fat = u(0x48)
        for i in range(u(0x54) // 32):
            t = struct.unpack_from('<8I', d, u(0x50) + 32 * i)
            f = u(fat + 8 * t[6])
            _mods[f'ov{i}'] = Module(f'ov{i}', t[1], d[f:f + t[2]], t[3], (t[4], t[5]))
    return _mods


LOW, HIGH = ('ov0', 'ov1', 'ov2', 'ov3', 'ov4'), ('ov5', 'ov6', 'ov7')


def find(a, near=None):
    """The module an address belongs to, seen from module `near`; None when it is not known."""
    ms = modules()
    for n in (near, 'main', 'itcm', 'dtcm'):
        if n and ms[n].base <= a < ms[n].bss_end:
            return n
    c = [n for n in LOW + HIGH if n != 'ov6' and ms[n].base <= a < ms[n].bss_end]       # ov6 has no code and no names
    if len(c) > 1 and os.path.exists(FUNCS):                # a function begins there in one of them only
        c = [n for n in c if func(n, a)] or c
    return c[0] if len(c) == 1 else None


def place(text, near=None):
    m, _, a = text.rpartition(':')
    a = int(a, 16)
    m = m or find(a, near)
    if not m:
        sys.exit(f'rom: {text}: say which module, as in ov2:{a:08X}')
    return m, a


# ---- control flow ----
def sx(v, n):
    return v - (1 << n) if v >> (n - 1) & 1 else v


def flow(m, start, thumb, limit):
    """Follow a function: -> dict(code={addr: size}, lits, tables={addr: (count, base, kind)}, calls, end)"""
    code, lits, tables, calls, todo = {}, set(), {}, {}, [start]
    bad = False
    while todo:
        a = todo.pop()
        while a not in code:
            if not (start <= a < limit) or not m.has(a, 2 if thumb else 4):
                bad = bad or a
                break
            if thumb:
                h = m.h(a)
                n, nxt, to, stop = 2, a + 2, None, False
                if h >> 11 == 0x1E and m.has(a + 2, 2) and m.h(a + 2) >> 11 in (0x1F, 0x1D):
                    l2 = m.h(a + 2)
                    t = a + 4 + sx((h & 0x7ff) << 12 | (l2 & 0x7ff) << 1, 23)
                    x = l2 >> 11 == 0x1D
                    n, nxt = 4, a + 4
                    if not x and start < t < limit and not -2048 <= t - a - 4 <= 2046 and m.h(t) >> 9 != 0x5A:     # a long jump inside a large function
                        to, stop = t, True
                    else:
                        calls[a] = (t & ~3 if x else t, not x)
                elif h >> 11 in (0x1E, 0x1F, 0x1D):
                    bad, stop = bad or a, True
                elif h >> 12 == 0xD:
                    c = h >> 8 & 15
                    if c == 14:
                        bad, stop = bad or a, True
                    elif c < 14:
                        to = a + 4 + 2 * sx(h & 0xff, 8)
                elif h >> 11 == 0x1C:
                    to, stop = a + 4 + 2 * sx(h & 0x7ff, 11), True
                elif h >> 11 == 9:
                    lits.add((a + 4 & ~3) + 4 * (h & 0xff))
                elif h & 0xFF87 == 0x4487 or h & 0xFF87 == 0x4700 and m.has(a - 2) and m.h(a - 2) & 0xFF78 == 0x4478 \
                        and m.h(a - 2) & 7 == h >> 3 & 7:
                    stop = True                             # add pc, rX, or add rX, pc; bx rX: a switch
                    base = a + 4 if h >> 8 == 0x44 else a + 2
                    tb = next((b + 2 + 2 * (m.h(b) >> 6 & 31) for b in range(a - 2, a - 26, -2)
                               if m.h(b) >> 11 == 0x11 and m.h(b - 2) & 0xFF78 == 0x4478), None)
                    if tb is None:
                        bad = bad or a
                    else:
                        k, low = 0, limit
                        while tb + 2 * k < low and m.has(tb + 2 * k, 2):    # it ends where its first target begins
                            t = base + sx(m.h(tb + 2 * k), 16) & ~1
                            if not start <= t < limit:
                                break
                            low = min(low, t) if t > a else low
                            todo.append(t)
                            k += 1
                        tables[tb] = (k, base, 'h')
                elif h & 0xFF87 == 0x4700 or h >> 8 == 0xBD or h & 0xFF87 == 0x4687:
                    stop = True
                elif h >> 8 in (0xB1, 0xB2, 0xB3, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBF):
                    bad, stop = bad or a, True
            else:
                v = m.w(a)
                n, nxt, to, stop = 4, a + 4, None, False
                al, op = v >> 28 == 14, v >> 25 & 7
                if v >> 25 == 0x7D:
                    calls[a] = (a + 8 + 4 * sx(v & 0xffffff, 24) + (v >> 23 & 2), True)
                elif v >> 28 == 15 and op != 2 and op != 3:
                    bad, stop = bad or a, True
                elif op == 5:
                    t = a + 8 + 4 * sx(v & 0xffffff, 24)
                    if v >> 24 & 1:
                        calls[a] = (t, False)
                    else:
                        to, stop = t, al
                elif v & 0x0FFFFFF0 == 0x012FFF10 or (op == 4 and v >> 20 & 1 and v >> 15 & 1):
                    stop = al
                elif op == 2 and v >> 20 & 1 and v >> 16 & 15 == 15:
                    lits.add(a + 8 + (v & 0xfff) * (1 if v >> 23 & 1 else -1))
                    stop = al and v >> 12 & 15 == 15
                elif v & 0x0FFFFFF0 == 0x008FF100:           # add pc, pc, rX, lsl #2: branches follow
                    n_ = None
                    for b in range(a - 4, a - 20, -4):
                        g = m.w(b) if m.has(b) else 0
                        if g >> 20 & 0xff == 0x35:
                            n_ = (g & 0xff) + 1
                            break
                    todo += [a + 8 + 4 * k for k in range(n_ or 0)]
                elif op in (0, 1) and v >> 12 & 15 == 15 and v >> 23 & 3 != 2 and v & 0x90 != 0x90:
                    stop = al
                elif op == 2 and v >> 20 & 1 and v >> 12 & 15 == 15:
                    stop = al
            if bad and stop and n == 2:
                pass
            code[a] = n
            if to is not None:
                if start <= to < limit:
                    todo.append(to)
                else:
                    calls[a] = (to, thumb)                   # a jump out of the function
            if stop:
                break
            a = nxt
    end = max([a + n for a, n in code.items()] + [p + 4 for p in lits if start < p < start + 0x8000]
              + [t + 2 * c[0] for t, c in tables.items()] or [start])
    return dict(code=code, lits=lits, tables=tables, calls=calls, end=end, bad=bad)


def pointers(m):
    """places of a module's data that hold the address of code"""
    for a in range((m.base + 3) & ~3, m.end - 3, 4):
        yield a, m.w(a)


class F:
    __slots__ = ('mod', 'addr', 'size', 'thumb', 'kind', 'file', 'why')

    def __init__(self, *v):
        self.mod, self.addr, self.size, self.thumb, self.kind, self.file, self.why = v


_rows = None


def rows():
    global _rows
    if _rows is None:
        _rows = [F(r['module'], int(r['addr'], 16), int(r['size']), r['mode'] == 'thumb', r['kind'], r['file'], '')
                 for r in csv.DictReader(open(FUNCS))]
    return _rows


_at = None


def func(mod, a):
    """The function that begins at a, or None."""
    global _at
    if _at is None:
        _at = {(r.mod, r.addr): r for r in rows()}
    return _at.get((mod, a & ~1))


_starts = None


def holder(mod, a):
    global _starts
    if _starts is None:
        _starts = {}
        for r in rows():
            _starts.setdefault(r.mod, []).append(r)
        for v in _starts.values():
            v.sort(key=lambda r: r.addr)
    v = _starts.get(mod, [])
    i = bisect.bisect_right([r.addr for r in v], a) - 1
    return v[i] if i >= 0 and v[i].addr <= a < v[i].addr + v[i].size else None


if __name__ == '__main__':
    import romtool
    sys.exit(romtool.main(sys.argv[1:]))
