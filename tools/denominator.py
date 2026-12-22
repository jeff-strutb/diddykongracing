#!/usr/bin/env python3
"""The static map of the ROM's code: writes config/us/functions.csv.

    denominator.py           rebuild the map and print the counts
    denominator.py --check   the same, but only compare with the file

A function starts at the target of a jal and at the first word after a `jr ra` and its delay slot.
A piece no jal reaches is part of the function before it when either branches into the other
(IDO writes a second `jr ra` for an early return). config/us/files.csv gives each source file's
start, its kind (game, asm: written by hand, library, ucode) and the evidence for the boundary.
Game and asm code is the denominator. Library code is not.
"""
import bisect
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom  # noqa: E402

CODE_E = 0x800D7780


def files():
    return [dict(r, start=int(r['start'], 16)) for r in csv.DictReader(open(os.path.join(rom.ROOT, 'config/us/files.csv')))]


def build():
    W, S = rom.rom().word, rom.BASE
    calls, starts = set(), {S}
    for a in range(S, CODE_E, 4):
        w = W(a)
        if w >> 26 == 3:
            t = 0x80000000 | (w & 0x3FFFFFF) << 2
            if S <= t < CODE_E:
                calls.add(t)
        if w == 0x03E00008:
            p = a + 8
            while p < CODE_E and W(p) == 0:
                p += 4
            if p < CODE_E:
                starts.add(p)
    fs = files()
    forced = {f['start'] for f in fs if f['start'] < CODE_E}
    starts |= calls | forced

    def reach(s, e):
        return {t for a in range(s, e, 4) if W(a) >> 26 != 2 for t in [rom.branch(W(a), a)] if t is not None}
    F, out = sorted(starts), []
    for i, s in enumerate(F):
        e = F[i + 1] if i + 1 < len(F) else CODE_E
        if out and s not in calls and s not in forced:
            if any(s <= t for t in reach(out[-1], s)) or any(t < s for t in reach(s, e)):
                continue
        out.append(s)
    st = [f['start'] for f in fs]
    rows = []
    for i, s in enumerate(out):
        f = fs[bisect.bisect_right(st, s) - 1]
        rows.append((s, (out[i + 1] if i + 1 < len(out) else CODE_E) - s, f['kind'], f['file']))
    return rows


def main(v):
    rows = build()
    text = 'addr,size,kind,file\n' + ''.join(f'0x{a:08X},{z},{k},{f}\n' for a, z, k, f in rows)
    if '--check' in v:
        same = open(rom.FUNCS).read() == text
        print('functions.csv is', 'current' if same else 'STALE')
        return 0 if same else 1
    open(rom.FUNCS, 'w').write(text)
    for k in ('game', 'asm', 'library'):
        r = [z for a, z, kk, f in rows if kk == k]
        print(f'{k:8s} {len(r):5d} functions {sum(r):9,d} B')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
