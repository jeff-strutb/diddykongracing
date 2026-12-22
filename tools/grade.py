#!/usr/bin/env python3
"""Grade sources against the ROM: a function is EXACT when every word is the ROM's with every
relocation resolved.

    grade.py FILE ...        one line per function
    grade.py -v FILE ADDR    that function side by side, lined up
    grade.py                 every source

Nothing is masked. A call or an address must resolve (by name) to the ROM's own; a string, float
or jump table the compiler placed in the object has no name, so the bytes at the place the ROM's
code points to must equal the object's, jump table entries by the code they lead to.
A function's tag is `@implements 0xADDR us Name` (or `@draft`); Name is the C function's name.
"""
import difflib
import os
import re
import struct
import sys
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import objfile  # noqa: E402
import rom  # noqa: E402

WIDTH = {0x20: 1, 0x24: 1, 0x28: 1, 0x21: 2, 0x25: 2, 0x29: 2, 0x35: 8, 0x3D: 8}


def tags(text):
    return [(int(m.group(2), 16), m.group(3), m.group(1)) for m in rom.TAG.finditer(text)]


def compare_data(obj, sec, add, at, fn, start, width):
    """None when the ROM's bytes at `at` are the object's at sec+add, else what is wrong."""
    idx = next(i for i, s in enumerate(obj.secs) if s['name'] == sec)
    if not rom.rom().inside(at):
        return f'{sec}+0x{add:x} is outside the image at {at:08X}'
    blob = obj.data[idx]
    rels = {o: (t, si) for o, t, si in obj.rels.get(idx, [])}
    if add in rels and not width:
        width = 0
    if add in rels:                                     # a jump table
        k = add
        while k in rels and (k == add or k not in heads(obj, idx)):
            v, = struct.unpack_from('>I', blob, k)
            got = rom.rom().word(at + k - add)
            if got != (fn + v - start) & 0xffffffff:
                return f'jump table entry {(k - add) // 4} leads elsewhere'
            k += 4
        return None
    if width:
        n = width
    else:
        z = blob.find(b'\0', add)
        n = (z + 1 if z >= 0 else len(blob)) - add
    if blob[add:add + n] != rom.rom().bytes(at, n):
        return f'literal differs at {at:08X}'
    return None


def heads(obj, idx):
    if not hasattr(obj, '_heads'):
        obj._heads = {}
    if idx not in obj._heads:
        obj._heads[idx] = {r[2] for r in obj.reloc.values()
                           if r[0] in (5, 6) and obj.syms[r[1]]['shndx'] == idx and obj.secname(r[1])}
    return obj._heads[idx]


def grade(obj, addr, name, local):
    """-> dict(status, ndiff, notes, ours, theirs)"""
    theirs = rom.body(addr)
    start, ws = obj.body(name)
    ours, notes = list(ws), []
    for i, w in enumerate(ws):
        r = obj.reloc.get(start + 4 * i)
        if not r:
            continue
        typ, si, add, lo = r
        sec, sym = obj.secname(si), obj.syms[si]
        if typ == 4:
            t = local.get(sym['name']) if sym['shndx'] == obj.ti else None
            t = t or rom.resolve(sym['name'])
            if t is None and sec == '.text':            # a jump to a place in this file
                t = next((local[n] - s0 for n, (s0, e0) in obj.funcs.items() if s0 <= add < e0 and n in local), None)
            if t is None:
                notes.append('no address for ' + (sym['name'] or sec))
                ours[i] = None
                continue
            ours[i] = (w & 0xFC000000) | ((t + add) >> 2 & 0x3FFFFFF)
        elif typ in (5, 6):
            t = obj.static(si, add) if sec in ('.bss', '.data', '.sbss', '.sdata') else None
            if t is not None:
                pass
            elif sec and sec != '.text':
                # an unnamed literal: read where the ROM points, compare what is there
                hi = lo_i = None
                if typ == 5:
                    hi, lo_i = i, ((lo - start) // 4 if lo is not None else None)
                else:
                    hs = [(o - start) // 4 for o, q in obj.reloc.items() if q[0] == 5 and q[1] == si and start <= o < start + 4 * i]
                    lo_i = i
                    same = [h for h in hs if obj.reloc[start + 4 * h][2] + 0x8000 >> 16 == add + 0x8000 >> 16]
                    hi = max(same or hs, default=None)
                if hi is None or lo_i is None or max(hi, lo_i) >= len(theirs):
                    ours[i] = None
                    continue
                at = ((theirs[hi] & 0xffff) << 16) + rom.sx(theirs[lo_i] & 0xffff) & 0xffffffff
                if sec in ('.bss', '.data', '.sbss', '.sdata'):
                    notes.append(f'{sec} object: declare it extern under its address, or write `/* at 0xADDR */` behind the static')
                    ours[i] = None
                    continue
                a2 = obj.reloc[start + 4 * lo_i][2] if start + 4 * lo_i in obj.reloc else add
                bad = compare_data(obj, sec, a2, at, addr, start, WIDTH.get(ws[lo_i] >> 26, 0 if ws[lo_i] >> 26 == 9 else 4))
                if bad:
                    notes.append(bad)
                    ours[i] = None
                    continue
                t = at
            else:
                n = sym['name']
                t = local.get(n) if sym['shndx'] == obj.ti else None
                t = t or rom.resolve(n)
                if t is None:
                    if sym['shndx'] not in (0, obj.ti):
                        notes.append(f'{n} is defined here: declare it extern')
                    else:
                        notes.append('no address for ' + n)
                    ours[i] = None
                    continue
                t = t + add & 0xffffffff
            ours[i] = w & 0xffff0000 | ((t + 0x8000) >> 16 & 0xffff if typ == 5 else t & 0xffff)
        else:
            notes.append(f'relocation type {typ}')
    n = max(len(ours), len(theirs))
    nd = sum(k >= len(ours) or k >= len(theirs) or ours[k] != theirs[k] for k in range(n))
    st = 'EXACT' if not nd and not notes else 'SIZE' if len(ours) != len(theirs) else 'DIFF'
    return dict(addr=addr, name=name, status=st, ndiff=nd, n=len(theirs), notes=sorted(set(notes)), ours=ours, theirs=theirs)


def grade_file(path):
    text = open(path, encoding='latin-1').read()
    tg = tags(text)
    out = []
    try:
        obj = objfile.compile_file(path)
    except objfile.CompileError as e:
        msg = next((x for x in str(e).splitlines() if 'rror' in x), str(e)[:200])
        return [dict(addr=a, name=n, kind=k, status='NOCC', ndiff=0, n=0, notes=[msg], ours=[], theirs=[], file=path) for a, n, k in tg]
    local = {n: a for a, n, k in tg}
    for a, n, k in tg:
        if a not in rom.byaddr():
            r = dict(addr=a, name=n, status='NOTAFUNC', ndiff=0, n=0, notes=['no function starts there'], ours=[], theirs=[])
        elif n not in obj.funcs:
            r = dict(addr=a, name=n, status='MISSING', ndiff=0, n=0, notes=['the object has no such function'], ours=[], theirs=[])
        else:
            r = grade(obj, a, n, local)
        r.update(kind=k, file=path)
        out.append(r)
    return out


def key(w):
    """An instruction without its registers: what lines two listings up."""
    if w is None:
        return 'x'
    s = rom.dis(w, 0)
    s = re.sub(r'\bf\d+\b|\b(v[01]|a[0-3]|t\d|s[0-8]|zero|at|k[01]|ra)\b', 'r', s)
    return re.sub(r'0x[0-9A-F]{8}$|-?\d+\(sp\)', '', s)


def side(r, full=False):
    """Lines: '=' runs, r same instruction with other registers, '-' only the ROM's, '+' only ours."""
    a, L, R = r['addr'], r['theirs'], r['ours']
    sym = lambda t: f'<{t - a:x}>' if a <= t < a + 4 * len(L) + 0x100 else rom.label(t, True)  # noqa: E731
    # ours sits at the same address, so a branch reads as an offset in either
    T = lambda w, i: '?' if w is None else rom.dis(w, a + 4 * i, sym)  # noqa: E731
    out, same, regs = [], 0, {}
    m = difflib.SequenceMatcher(None, [key(w) for w in L], [key(w) for w in R], autojunk=False)
    for op, i0, i1, j0, j1 in m.get_opcodes():
        for k in range(max(i1 - i0, j1 - j0)):
            i, j = i0 + k if i0 + k < i1 else None, j0 + k if j0 + k < j1 else None
            if op == 'equal' and (L[i] == R[j] or rom.branch(L[i], 0) is not None and key(L[i]) == key(R[j]) and L[i] >> 16 == R[j] >> 16):
                same += 1
                if not full:
                    continue
            elif same and not full:
                out.append(f'   = {same}')
                same = 0
            l, c = (T(L[i], i) if i is not None else ''), (T(R[j], j) if j is not None else '')
            mark = ' ' if l == c else 'r' if op == 'equal' else '-' if j is None else '+' if i is None else '!'
            if mark == 'r':
                for x, y in zip(re.findall(r'\b(?:f\d+|[vats][0-9])\b', l), re.findall(r'\b(?:f\d+|[vats][0-9])\b', c)):
                    if x != y:
                        regs[x, y] = regs.get((x, y), 0) + 1
            out.append(f' {mark} {"" if i is None else f"{4 * i:x}":>5s} {l:36s} | {"" if j is None else f"{4 * j:x}":>5s} {c}'.rstrip())
    if same and not full:
        out.append(f'   = {same}')
    if regs:
        out.append('   registers rom:ours ' + ', '.join(f'{x}:{y}({n})' for (x, y), n in sorted(regs.items(), key=lambda z: -z[1])[:12]))
    return out


def all_files(files=None):
    files = files or rom.sources()
    rom.names(), rom.byaddr()
    with Pool() as p:
        return [r for rs in p.map(grade_file, files, chunksize=1) for r in rs]


def main(v):
    if v[:1] == ['-v']:
        want = int(v[2], 16)
        for r in grade_file(v[1]):
            if r['addr'] == want:
                print(r['status'], f'{r["ndiff"]} of {r["n"]} words differ', '; '.join(r['notes']))
                print('\n'.join(side(r, True)))
        return 0
    rs = all_files([os.path.abspath(f) for f in v])
    c = {}
    for r in rs:
        c[r['status']] = c.get(r['status'], 0) + 1
        if v or r['status'] != 'EXACT':
            print(f'0x{r["addr"]:08X} {r["status"]:7s} {r["ndiff"]:4d}/{r["n"]:<4d} {r["name"]}  {"; ".join(r["notes"])[:160]}')
    print(' '.join(f'{k} {n}' for k, n in sorted(c.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
