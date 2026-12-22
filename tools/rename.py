#!/usr/bin/env python3
"""The rename pass: puts the proven names in everywhere.

    rename.py            says what would change and what is in conflict
    rename.py --write    does it (sources, assembly, headers)

Names come from the tags in the sources (functions), config/us/symbols.csv and symbols.d/*.csv
(globals, library functions) and config/us/fields.d/*.csv (fields: placeholder,name,evidence).
"""
import csv
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom  # noqa: E402

US = os.path.join(rom.ROOT, 'config', 'us')
IDENT = re.compile(r'\b[A-Za-z_]\w*\b')
RAWSYM = re.compile(r'(?:func|D|jtbl)_[0-9A-Fa-f]{8}$')


def table(path):
    with open(path, encoding='latin-1', newline='') as f:
        rows = [r for r in csv.reader(f) if r and not r[0].startswith('#')]
    return [(r[0].strip(), r[1].strip(), os.path.basename(path)) for r in rows if len(r) > 1]


def tables(d):
    p = os.path.join(US, d)
    return [x for f in sorted(os.listdir(p)) if f.endswith('.csv') for x in table(os.path.join(p, f))]


def files():
    out = [f for f in rom.sources()]
    inc = os.path.join(rom.ROOT, 'include')
    return out + [os.path.join(inc, f) for f in sorted(os.listdir(inc)) if f.endswith('.h')]


def main(v):
    problems = []
    by_addr, by_name = {}, {}

    def give(a, n, where):
        if RAWSYM.match(n):
            return
        if not IDENT.fullmatch(n):
            problems.append(f'{where}: {n!r} is not a name')
            return
        by_addr.setdefault(a, []).append((n, where))
        by_name.setdefault(n, {}).setdefault(a, where)

    for f in rom.sources():
        for m in rom.TAG.finditer(open(f, encoding='latin-1').read()):
            give(int(m.group(2), 16), m.group(3), os.path.relpath(f, rom.ROOT))
    for a, n, w in table(os.path.join(US, 'symbols.csv')) + tables('symbols.d'):
        if re.match(r'0x[0-9A-Fa-f]{8}$', a):
            give(int(a, 16), n, w)
    clash = {n: at for n, at in by_name.items() if len(at) > 1}
    for n, at in sorted(clash.items()):
        problems.append(f'{n} is given to ' + ' and '.join(f'0x{a:08X} ({w})' for a, w in at.items()))
    to = {}
    for a, ns in by_addr.items():
        ns = [x for x in ns if x[0] not in clash]
        if not ns:
            continue
        best = ns[0][0]
        for n, w in ns[1:]:
            if n != best:
                problems.append(f'0x{a:08X} is {best} ({ns[0][1]}) and {n} ({w}): {best} is used')
                to[n] = best
        for k in ('func', 'D'):
            to[f'{k}_{a:08X}'] = to[f'{k}_{a:08x}'] = best
    fields, used = {}, {}
    for p, n, w in tables('fields.d'):
        if p == 'field' or not re.match(r'[a-z]+_(pad)?[0-9A-F]+$', p) or not IDENT.fullmatch(n) or n == p:
            continue
        if p in fields:
            if fields[p] != n:
                problems.append(f'{p} is {fields[p]} and {n} ({w}): {fields[p]} is used')
            continue
        key = (p.split('_')[0], n)
        if key in used:
            problems.append(f'{p} and {used[key]} would both be {n} ({w}): {p} is left')
            continue
        used[key] = p
        fields[p] = n
    # a field may not take the name of another member of its header's structures
    have = {}
    for f in files():
        if f.endswith('.h'):
            t = open(f, encoding='latin-1').read()
            for m in re.finditer(r'typedef struct \w*\s*\{(.*?)\n\}', t, re.S):
                ids = set(IDENT.findall(re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)))
                for p, n in list(fields.items()):
                    if p in ids and n in ids:
                        problems.append(f'{p}: its structure has a {n} already: left')
                        del fields[p]
    to.update(fields)
    n = changed = 0
    for f in files():
        t = open(f, encoding='latin-1').read()
        k = [0]

        def sub(m):
            x = to.get(m.group(0))
            if x and x != m.group(0):
                k[0] += 1
                return x
            return m.group(0)
        # strings and #include lines keep their text
        u = re.sub(r'"(?:\\.|[^"\\\n])*"|\b[A-Za-z_]\w*\b', lambda m: m.group(0) if m.group(0)[0] == '"' else sub(m), t)
        n += k[0]
        if u != t:
            changed += 1
            if v == ['--write']:
                open(f, 'w', encoding='latin-1').write(u)
    print('\n'.join(problems))
    print(f'{len(to)} names, {len(fields)} of them fields; {n} places in {changed} files' + ('' if v == ['--write'] else ' (nothing written)'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
