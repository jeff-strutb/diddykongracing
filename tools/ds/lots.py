#!/usr/bin/env python3
"""Lots: the DS program's functions cut into prepared listings.

    lots.py make             cut the game's code into build/ds/lots/NAME.txt, and write config/ds/lots.csv
    lots.py check FILE ...   compile only: errors, functions of the file's lots still missing, names without an address
    lots.py diff FILE ...    grade each file and write build/ds/lots/BASENAME.diff: the ROM against ours
    lots.py tag [FILE ...]   grade once; turn each EXACT @draft into @implements and each other @implements into @draft
"""
import collections
import csv
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import listing  # noqa: E402
import objfile  # noqa: E402
import rom  # noqa: E402

LOTS = os.path.join(rom.ROOT, 'build', 'ds', 'lots')
INDEX = os.path.join(rom.CONF, 'lots.csv')
SIZE = 7000                                             # bytes of code in a lot


def make():
    os.makedirs(LOTS, exist_ok=True)
    by = collections.OrderedDict()
    for r in rom.rows():
        if r.kind == 'game':
            by.setdefault(r.mod, []).append(r)
    index = []
    for mod, rs in by.items():
        total = sum(r.size for r in rs)
        parts = max(1, round(total / SIZE))
        groups, cur, n = [], [], 0
        for i, r in enumerate(rs):
            if cur and len(groups) < parts - 1 and n + r.size / 2 > total / parts:
                groups.append(cur)
                cur, n = [], 0
            cur.append(r)
            n += r.size
        groups.append(cur)
        for k, g in enumerate(groups, 1):
            name = f'{mod}-{k:02d}'
            n = sum(r.size for r in g)
            out = [f'lot {name}: {len(g)} functions, {n} bytes', '']
            for r in g:
                out += [listing.head(r)] + listing.listing(r) + ['']
            mine = {(r.mod, r.addr) for r in g}
            seen = [(k, fs) for k, fs in listing.vtables().items()
                    if any((a, b) in mine for a, b, c in listing.refs().get(k, []) if c == 'uses') or any(f in mine for f in fs)]
            if seen:
                out += ['######## tables of functions this lot sets or fills', '']
            for (vm, va), fs in seen:
                who = ', '.join(listing.name(a, b) for a, b, c in listing.refs().get((vm, va), []) if c == 'uses')
                out += [f'{listing.place(vm, va)} vt_{vm + "_" if vm.startswith("ov") else ""}{va:08X}, set by {who}:']
                out += [f'  +{4 * i:02X} {listing.name(*f)}' + ('' if f in mine else ' (elsewhere)') for i, f in enumerate(fs)]
            open(os.path.join(LOTS, name + '.txt'), 'w').write('\n'.join(out))
            index.append((name, mod, len(g), n, f'0x{g[0].addr:08X}', f'0x{g[-1].addr:08X}'))
    with open(INDEX, 'w') as fh:
        fh.write('lot,module,functions,bytes,first,last\n')
        for x in index:
            fh.write(','.join(map(str, x)) + '\n')
    print(len(index), 'lots', sum(x[2] for x in index), 'functions', sum(x[3] for x in index), 'bytes')


def lot_rows(x):
    lo, hi = int(x['first'], 16), int(x['last'], 16)
    return [r for r in rom.rows() if r.mod == x['module'] and r.kind == 'game' and lo <= r.addr <= hi]


def check(files):
    idx = list(csv.DictReader(open(INDEX)))
    bad = 0
    owner = collections.defaultdict(set)
    for f, text in listing.sources():
        for p, n, k in grade.tags(text):
            owner[p].add(os.path.relpath(f, rom.ROOT))
    names = collections.defaultdict(set)
    for f, text in listing.sources():
        for p, n, k in grade.tags(text):
            names[n].add(p)
    for f in files:
        ts = grade.tags(open(f, encoding='utf-8', errors='replace').read())
        have = {p for p, n, k in ts}
        rel = os.path.relpath(f, rom.ROOT)
        for x in idx:
            rs = lot_rows(x)
            if any((r.mod, r.addr) in have for r in rs):
                left = [r for r in rs if (r.mod, r.addr) not in owner]
                if left:
                    print(f'{rel}: {x["lot"]}: left: ' + ' '.join(f'{r.addr:08X}' for r in left))
        for p, n, k in ts:
            if len(owner[p]) > 1:
                print(f'{rel}: {listing.place(*p)} is also written in ' + ', '.join(owner[p] - {rel}))
            if len(names[n]) > 1:
                print(f'{rel}: {n} names more than one function: ' + ' '.join(listing.place(*q) for q in names[n]))
            if not rom.func(*p):
                print(f'{rel}: {listing.place(*p)}: no function begins there')
        try:
            obj = objfile.compile_file(f)
        except objfile.CompileError as e:
            print(f'{rel}: does not compile\n' + str(e)[:6000])
            bad = 1
            continue
        mine = {n for p, n, k in ts}
        miss = [n for n in mine if n not in obj.funcs]
        extra = [n for n in obj.funcs if n not in mine]
        und = sorted({y['name'] for y in obj.syms if y['sec'] == 0 and y['name'] and not grade.address(y['name'], {})})
        print(f'{rel}: compiles, {len(ts)} functions' + (f'; tagged but not defined: {miss}' if miss else '')
              + (f'; defined without a tag: {extra}' if extra else '') + (f'; names with no address: {und}' if und else ''))
    return bad


def diff(files):
    os.makedirs(LOTS, exist_ok=True)
    for f in files:
        ds = grade.grade_file(f)
        out, ex, size = [], 0, 0
        for d in ds:
            if d['status'] == 'EXACT':
                ex += 1
                size += d['size']
                continue
            out.append(f'\n== {listing.place(*d["place"])} {d["name"]}: {d["status"]} {d.get("differ", "")} of {d["size"] // 2}, ours {len(d.get("ours", b"")) // 2}  {"; ".join(d["notes"])[:400]}')
            if 'ours' in d:
                out += grade.side(d)
        q = os.path.join(LOTS, os.path.splitext(os.path.basename(f))[0] + '.diff')
        open(q, 'w').write('\n'.join(out) + '\n')
        print(f'{os.path.relpath(f, rom.ROOT)}: {ex} of {len(ds)} EXACT ({size:,} of {sum(d["size"] for d in ds):,} B); {os.path.relpath(q, rom.ROOT)}: {len(out)} lines')


def tag(files=None):
    up = down = 0
    by = collections.defaultdict(list)
    for d in grade.all_files(files):
        by[d['file']].append(d)
    for f, ds in by.items():
        t = t0 = open(f, encoding='utf-8').read()
        for d in ds:
            want = 'implements' if d['status'] == 'EXACT' else 'draft'
            if d['tag'] != want:
                t = re.sub(r'@(?:implements|draft)(\s+' + listing.place(*d['place']) + r'\s+ds\b)', '@' + want + r'\1', t)
                up, down = up + (want == 'implements'), down + (want == 'draft')
        if t != t0:
            open(f, 'w', encoding='utf-8').write(t)
    print(f'{up} newly EXACT, {down} no longer')


def main(v):
    fs = [os.path.abspath(f) for f in v[1:]]
    if v == ['make']:
        make()
    elif v[:1] == ['check'] and fs:
        return check(fs)
    elif v[:1] == ['diff'] and fs:
        diff(fs)
    elif v[:1] == ['tag']:
        tag(fs or None)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
