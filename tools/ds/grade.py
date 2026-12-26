#!/usr/bin/env python3
"""Grade DS sources against the ROM. Our compiled function is relocated to the ROM's address and is EXACT
when every byte, constants included, is the ROM's.

    grade.py FILE ...          one line per function that is not EXACT, and the count
    grade.py -v FILE PLACE     that function side by side
    grade.py                   every source

A tag is `@implements PLACE ds NAME` (or `@draft`), PLACE as in ov2:020E2200, NAME the C function's name.
Nothing is masked: a name must resolve to an address, and a string or table our object holds itself must
have the bytes of the one the ROM's code points to.
"""
import difflib
import os
import re
import struct
import sys
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import listing  # noqa: E402
import objfile  # noqa: E402
import rom  # noqa: E402


def tags(text):
    return [(rom.place(x.group(2)), x.group(3), x.group(1)) for x in rom.TAG.finditer(text)]


def blob(obj, i, add):
    """the bytes of a thing our object holds, from its start or a place inside it"""
    y = obj.syms[i]
    d = obj.data[y['sec']]
    return d[y['value']:y['value'] + y['size']] if y['size'] else d[y['value']:]


def address(n, local):
    """name -> (module, addr) or None; a member function `_ZN4Frog7frogSitEv` is the C function frogSit"""
    t = local.get(n) or listing.resolve(n)
    x = re.match(r'_ZNK?\d', n)
    if not t and x:
        parts, i = [], x.end() - 1
        while (y := re.match(r'\d+', n[i:])):
            i += y.end() + int(y.group())
            parts.append(n[i - int(y.group()):i])
        t = local.get(parts[-1]) or listing.resolve(parts[-1])
    return t


def own_tables(obj, local):
    """section -> (module, address, note) of the tables a source defines itself. Their names place them: every named one
    must give the section the same start, and with the addresses in it the section must have the ROM's bytes."""
    if hasattr(obj, 'tables'):
        return obj.tables
    obj.tables, code = {}, {f[0] for f in obj.funcs.values()}
    for i, s in enumerate(obj.secs):
        if i in code or s['type'] not in (1, 8) or not s['flags'] & 2 or not s['size']:
            continue
        at = {(t[0], t[1] - y['value']) for y in obj.syms if y['sec'] == i and y['type'] != 3 and y['name'] and (t := address(y['name'], local))}
        if not at:
            continue
        if len(at) > 1:
            obj.tables[i] = (None, 0, f"the tables of {s['name']} do not lie as in the ROM: starts " + ' '.join(f'{a:08X}' for _, a in sorted(at)))
            continue
        (mod, a), = at
        if s['type'] == 8:                              # variables without a first value: only their places count
            obj.tables[i] = (mod, a, '')
            continue
        b, note, m = bytearray(obj.data[i]), '', rom.modules()[mod]
        for o, (ty, si, add) in obj.rel.get(i, {}).items():
            y = obj.syms[si]
            t = address(y['name'], local)
            if t:
                f = rom.func(*t)
                v = t[1] + add + (1 if f and f.thumb and not add else 0)
            elif y['sec'] == i:
                v = a + y['value'] + add
            else:
                v, note = 0, f"no address for {y['name']}"
            struct.pack_into('<I', b, o, v & 0xffffffff)
        if not note and not (m.has(a, len(b)) and m.data[a - m.base:a - m.base + len(b)] == b):
            bad = next((o for o in range(0, len(b), 4) if m.data[a - m.base + o:][:4] != b[o:o + 4]), 0)
            note = f"the tables of {s['name']} differ from the ROM's at {a + bad:08X}"
        obj.tables[i] = (mod, a, note)
    return obj.tables


def relocate(obj, name, r, local):
    """-> (bytes, notes): the function as it would lie at the ROM's address"""
    sec, off, size, thumb = obj.funcs[name]
    b, notes = bytearray(obj.data[sec][off:off + size]), []
    m = rom.modules()[r.mod]
    if thumb != r.thumb:
        notes.append('compiled as ' + ('Thumb, the ROM has ARM: #pragma thumb off' if thumb else 'ARM, the ROM has Thumb'))
    pool = [m.w(p) for p in range(r.addr & ~3, r.addr + r.size - 3, 4)]
    for o, (ty, si, add) in sorted(obj.rel.get(sec, {}).items()):
        if not off <= o < off + size:
            continue
        y, o = obj.syms[si], o - off
        at = r.addr + o
        n = y['name']
        t = address(n, local)
        own = own_tables(obj, local).get(y['sec']) if ty == 2 else None
        if ty == 2:
            if own:
                v = own[1] + y['value'] + add
                if own[2]:
                    notes.append(own[2])
            elif t:
                f = rom.func(*t)
                v = t[1] + add + (1 if f and f.thumb and not add else 0)
            elif 0 < y['sec'] < len(obj.secs) and n not in obj.funcs:
                d = blob(obj, si, add)
                same = [w for w in ([m.w(at)] if at + 4 <= r.addr + r.size and not at & 3 else []) + pool
                        if (q := rom.find(w - add, r.mod)) and rom.modules()[q].has(w - add, len(d)) and
                        rom.modules()[q].data[w - add - rom.modules()[q].base:][:len(d)] == d and not (d.count(0) == len(d) and w != pool[0] and False)]
                if same:
                    v = same[0]
                else:
                    v = 0
                    notes.append(f'our data {n} ({d[:24]!r}) is not what the ROM points to')
            else:
                v = 0
                notes.append(f'no address for {n}')
            struct.pack_into('<I', b, o, v & 0xffffffff)
            continue
        if not t:
            notes.append(f'no address for {n}')
            continue
        f = rom.func(*t)
        to_thumb = f.thumb if f else True
        if thumb:
            d = t[1] - (at + 4)
            if not to_thumb:
                d = t[1] - (at + 4 & ~3)
            struct.pack_into('<HH', b, o, 0xF000 | d >> 12 & 0x7ff, (0xF800 if to_thumb else 0xE800) | d >> 1 & 0x7ff)
        else:
            d = t[1] - (at + 8)
            w, = struct.unpack_from('<I', b, o)
            w = (0xFA000000 | (d >> 1 & 1) << 24 if to_thumb and w >> 24 & 15 == 11 else w & 0xFF000000) | d >> 2 & 0xffffff
            struct.pack_into('<I', b, o, w)
    return bytes(b), notes


class Ours:
    def __init__(self, r, n):
        self.mod, self.addr, self.size, self.thumb = r.mod, r.addr, n, r.thumb


def grade_file(path):
    text = open(path, encoding='utf-8', errors='replace').read()
    ts = tags(text)
    out = []
    try:
        obj = objfile.compile_file(path)
    except objfile.CompileError as e:
        return [dict(place=p, name=n, tag=k, file=path, status='NOCC', notes=[str(e)[:2000]], size=(rom.func(*p) or rom.F(*p, 0, 1, '', '', '')).size) for p, n, k in ts]
    local = {n: p for p, n, k in ts}
    for p, n, k in ts:
        r = rom.func(*p)
        d = dict(place=p, name=n, tag=k, file=path, notes=[], size=r.size if r else 0)
        out.append(d)
        if not r:
            d['status'] = 'NOTAFUNC'
        elif n not in obj.funcs:
            d['status'] = 'MISSING'
        else:
            m = rom.modules()[r.mod]
            b, d['notes'] = relocate(obj, n, r, local)
            t = m.data[r.addr - m.base:r.addr - m.base + r.size]
            while len(b) > len(t) and b[-2:] in (b'\xc0\x46', b'\0\0') and len(b) - len(t) <= 2:
                b = b[:-2]                              # filling after the end
            d['ours'], d['status'] = b, 'EXACT' if b == t and not d['notes'] else 'DIFF'
            d['differ'] = sum(b[i:i + 2] != t[i:i + 2] for i in range(0, max(len(b), len(t)), 2))
    return out


def side(d):
    """The ROM against ours, lined up."""
    r = rom.func(*d['place'])
    b = d['ours'] + b'\0' * (-len(d['ours']) % 4)
    m = rom.Module('ours', r.addr, b, 0)
    o = Ours(r, len(b))
    q = os.path.join(listing.BUILD, f'side{os.getpid()}.o')
    dis = {int(a, 16): re.sub(r'\s+', ' ', x) for a, _, x in (s.partition('\t') for s in listing.lines(m, [o], q))}
    A, B = listing.listing(r)[1:], listing.listing(o, m, dis)[1:]
    lab = lambda x: re.sub(r'\bL[0-9A-F]+\b', 'L', x)  # noqa: E731
    reg = lambda x: re.sub(r'\br\d+\b', 'r', lab(x))  # noqa: E731
    out = []
    for op, a0, a1, b0, b1 in difflib.SequenceMatcher(None, [lab(x) for x in A], [lab(x) for x in B], False).get_opcodes():
        if op == 'equal':
            if a1 - a0 <= 4:
                out += ['  ' + x for x in A[a0:a1]]
            else:
                out += ['  ' + A[a0], f'  = {a1 - a0 - 2} the same', '  ' + A[a1 - 1]]
        elif op == 'replace' and a1 - a0 == b1 - b0:
            out += [('r ' if reg(x) == reg(y) else '! ') + f'{x.strip():40s} | {y.strip()}' for x, y in zip(A[a0:a1], B[b0:b1])]
        else:
            out += ['- ' + x for x in A[a0:a1]] + ['+ ' + x for x in B[b0:b1]]
    return out


def all_files(files=None, jobs=None):
    files = files or [f for f, _ in listing.sources()]
    if len(files) == 1:
        return grade_file(files[0])
    with Pool(jobs or min(8, os.cpu_count() or 1)) as p:
        return [d for ds in p.map(grade_file, files, 1) for d in ds]


def main(v):
    if v[:1] in (['-h'], ['--help']):
        print(__doc__)
        return 0
    if v[:1] == ['-v']:
        want = {rom.place(x) for x in v[2:]}
        for d in grade_file(os.path.abspath(v[1])):
            if d['place'] in want:
                print(listing.place(*d['place']), d['name'], d['status'], *d['notes'])
                if 'ours' in d and d['status'] != 'EXACT':
                    print('\n'.join(side(d)))
        return 0
    ds = all_files([os.path.abspath(f) for f in v] or None)
    ex = [d for d in ds if d['status'] == 'EXACT']
    for d in ds:
        if d['status'] != 'EXACT':
            print(listing.place(*d['place']), d['name'], d['status'], d.get('differ', ''), 'of', d['size'] // 2, '; '.join(d['notes'])[:300])
    print(f'{len(ex)} of {len(ds)} EXACT, {sum(d["size"] for d in ex):,} of {sum(d["size"] for d in ds):,} B')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
