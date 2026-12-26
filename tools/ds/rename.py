#!/usr/bin/env python3
"""Puts the names of the tags and of config/ds/symbols*.csv, symbols.d/*.csv in place of address names in src/ds and include/ds.

    rename.py            show how many would change, and names that a file already uses for something else
    rename.py --write    change the files
"""
import collections
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import listing  # noqa: E402
import rom  # noqa: E402

RAW = re.compile(r'\b(?:func|D|vt)_(?:ov\d_)?[0-9A-F]{8}\b')
PART = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', re.S)


def code(t):
    return PART.sub(' ', t)


def main(v):
    names = listing.names()
    good = lambda n: n and not RAW.fullmatch(n)  # noqa: E731
    n, held = collections.Counter(), []
    files = sorted(glob.glob(os.path.join(rom.ROOT, 'src/ds/**/*.c*'), recursive=True) + glob.glob(os.path.join(rom.ROOT, 'include/ds/*.h')))
    for p in files:
        t = open(p, encoding='utf-8').read()
        tags = {x.start(2) for x in rom.TAG.finditer(t)}
        words = set(re.findall(r'\b\w+\b', code(t)))
        to = {}
        for a in set(RAW.findall(t)):
            q = listing.resolve(a)
            b = names.get(q) if q else None
            if good(b):
                to[a] = b
                if b in words:
                    held.append(f'{os.path.relpath(p, rom.ROOT)}: {a} -> {b}, a name the file has already')

        def put(x):
            if x.start() in tags or x.group() not in to:
                return x.group()
            n[x.group()] += 1
            return to[x.group()]
        new = RAW.sub(put, t)
        if '--write' in v and new != t:
            open(p, 'w', encoding='utf-8').write(new)
    print(f'{sum(n.values())} places, {len(n)} names')
    print('\n'.join(held if '-v' in v else held[:5]), f'\n{len(held)} names stand in the same file already')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
