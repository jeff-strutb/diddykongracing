"""Starting values written in the source against the ROM: every variable of .data that has a name must hold the
ROM's bytes at its address.

    datacheck.py [FILE ...]
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import objfile
import rom


def check(path):
    """[(name, address, size, what is wrong or '')] of one source"""
    obj = objfile.compile_file(path)
    out = []
    for i, s in enumerate(obj.secs):
        if s['name'] not in ('.data', '.sdata') or not s['size']:
            continue
        at = sorted((y['value'], y['name'], y['size']) for y in obj.syms if y['shndx'] == i and y['name'] and y['type'] != 3)
        for k, (v, n, size) in enumerate(at):
            end = v + size if size else at[k + 1][0] if k + 1 < len(at) else s['size']
            a = rom.resolve(n)
            if a is None:
                out.append((n, 0, end - v, 'no address'))
                continue
            here = obj.data[i][v:end].rstrip(b'\0')         # the filling behind it is not its own
            there = rom.rom().bytes(a, end - v)
            out.append((n, a, end - v, '' if there.startswith(here) and not there[len(here):].strip(b'\0') else 'differs'))
    return out


def main(v):
    bad = n = 0
    files = [os.path.abspath(f) for f in v] or [f for f in rom.sources() if f.endswith('.c')]
    for f in files:
        if not v and not re.search(r'^(?!extern|static|typedef|#|\s|/)[^(]*=\s*[^=].*', open(f, encoding='latin-1').read(), re.M):
            continue
        for name, a, size, why in check(f):
            n += 1
            bad += bool(why)
            print(f'0x{a:08X} {name} {size} B {why or "as in the ROM"}')
    print(f'{n} variables with starting values, {bad} wrong')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
