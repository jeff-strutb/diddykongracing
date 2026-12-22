#!/usr/bin/env python3
"""What the compiler makes of small pieces of C, side by side.

    probe.py FILE.c [FILE.c ...]     every function of the first file, with the same one of the others beside it

For a question about the compiler: write down the few forms a person might have written, each as a small
function of its own, look once, and keep the rule in docs/HANDBOOK.md. The files belong into build/probe.
"""
import itertools
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import objfile  # noqa: E402
import rom  # noqa: E402


def functions(path):
    o = objfile.compile_file(path)
    out = {}
    for name in o.funcs:
        start, ws = o.body(name)
        lines = []
        for i, w in enumerate(ws):
            t = rom.dis(w, start + 4 * i)
            r = o.reloc.get(start + 4 * i)
            if r:
                t += f'  <{o.syms[r[1]]["name"] or o.secname(r[1])}{r[2]:+d}>'
            lines.append(f'{4 * i:4x} {t}')
        out[name] = lines
    return out


def main(v):
    if not v or v[0].startswith('-'):
        print(__doc__)
        return 1
    try:
        fs = [functions(p) for p in v]
    except objfile.CompileError as e:
        print(e)
        return 1
    for name in fs[0]:
        print('==', name)
        for row in itertools.zip_longest(*[f.get(name, []) for f in fs], fillvalue=''):
            print(' | '.join(c.ljust(48)[:48] for c in row).rstrip())
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
