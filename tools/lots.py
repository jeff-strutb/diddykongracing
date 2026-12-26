#!/usr/bin/env python3
"""Lots: the ROM's functions cut into prepared listings, each written as one source file.

    lots.py make             cut every game source of the map into build/lots/NAME.txt, about 2,000
                             instructions each, and write build/lots/index.csv
    lots.py check FILE ...   compile only: errors, and functions of the file's lot still missing
    lots.py diff FILE ...    grade each file once and write build/lots/BASENAME.diff: the ROM against
                             ours, lined up, for every function that is not EXACT
    lots.py tag [FILE ...]   grade the files, or everything, once; turn each EXACT @draft into @implements and each
                             @implements that is not EXACT back into @draft
"""
import csv
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import objfile  # noqa: E402
import rom  # noqa: E402

LOTS = os.path.join(rom.ROOT, 'build', 'lots')
SIZE = 2000


def make():
    os.makedirs(LOTS, exist_ok=True)
    for f in os.listdir(LOTS):
        if f.endswith('.txt'):
            os.unlink(os.path.join(LOTS, f))
    by = {}
    for r in rom.rows():
        if r['kind'] in ('game', 'asm'):
            by.setdefault((r['file'], r['kind']), []).append(r)
    index = []
    for (f, kind), rs in by.items():
        total = sum(len(rom.body(r['addr'])) for r in rs)
        parts = max(1, round(total / SIZE))
        groups, cur, n = [], [], 0
        for r in rs:
            w = len(rom.body(r['addr']))
            if cur and len(groups) < parts - 1 and n + w / 2 > total / parts:
                groups.append(cur)
                cur, n = [], 0
            cur.append(r)
            n += w
        groups.append(cur)
        stem = os.path.splitext(os.path.basename(f))[0]
        for k, g in enumerate(groups, 1):
            name = stem + (f'{k:02d}' if len(groups) > 1 else '')
            n = sum(len(rom.body(r['addr'])) for r in g)
            out = [f'lot {name}: {len(g)} functions, {n} instructions, from the original object {f}', '']
            for r in g:
                out += [f'======== 0x{r["addr"]:08X} {rom.label(r["addr"], True)}  {4 * len(rom.body(r["addr"]))} bytes']
                out += rom.listing(r['addr']) + ['']
            open(os.path.join(LOTS, name + '.txt'), 'w').write('\n'.join(out))
            index.append((name, f, kind, len(g), n, f'0x{g[0]["addr"]:08X}', f'0x{g[-1]["addr"]:08X}'))
    with open(os.path.join(LOTS, 'index.csv'), 'w') as fh:
        fh.write('lot,object,kind,functions,instructions,first,last\n')
        for x in index:
            fh.write(','.join(map(str, x)) + '\n')
    print(len(index), 'lots', sum(x[4] for x in index), 'instructions')


def check(files):
    idx = list(csv.DictReader(open(os.path.join(LOTS, 'index.csv'))))
    bad = 0
    given = {a for f in files for a, n, k in grade.tags(open(f, encoding='latin-1').read())}
    for f in files:
        text = open(f, encoding='latin-1').read()
        have = {a for a, n, k in grade.tags(text)}
        for x in idx:
            lo, hi = int(x['first'], 16), int(x['last'], 16)
            want = [r['addr'] for r in rom.rows() if lo <= r['addr'] <= hi]
            left = [a for a in want if a not in given]
            if left and any(a in have for a in want):
                print(f'{f}: {x["lot"]}: left: ' + ' '.join(f'{a:08X}' for a in left))
        try:
            obj = objfile.compile_file(f)
        except objfile.CompileError as e:
            print(f'{f}: does not compile')
            print('\n'.join(x for x in str(e).splitlines() if x.strip())[:5000])
            bad = 1
            continue
        miss = [n for a, n, k in grade.tags(text) if n not in obj.funcs]
        extra = [n for n in obj.funcs if n not in {n for a, n, k in grade.tags(text)}]
        und = sorted({s['name'] for s in obj.syms if s['shndx'] == 0 and s['name'] and rom.resolve(s['name']) is None and s['name'] not in obj.funcs})
        twice = [n for n, at in doubles().items() if re.search(r'\b' + n + r'\b', text)]
        for n in twice:
            print(f'{f}: {n} names more than one address: ' + ' '.join(f'0x{a:08X} ({w})' for a, w in doubles()[n]))
        print(f'{f}: compiles, {len(have)} functions' + (f'; tagged but not defined: {miss}' if miss else '')
              + (f'; defined without a tag: {extra}' if extra else '') + (f'; names with no address: {und}' if und else ''))
    return bad


def doubles(memo={}):
    """Names given to more than one address, by the tags in the sources and the symbol tables."""
    if not memo:
        seen = {}
        for d, ds, fs in os.walk(os.path.join(rom.ROOT, 'src')):
            if d == os.path.join(rom.ROOT, 'src') and 'ds' in ds:
                ds.remove('ds')
            for f in fs:
                if f.endswith('.c'):
                    for a, n, k in grade.tags(open(os.path.join(d, f), encoding='latin-1').read()):
                        seen.setdefault(n, {})[a] = f
        base = os.path.join(rom.ROOT, 'config', 'us')
        tables = [os.path.join(base, 'symbols.csv')] + [os.path.join(base, 'symbols.d', f) for f in sorted(os.listdir(os.path.join(base, 'symbols.d')))]
        for t in tables:
            for line in open(t, encoding='latin-1'):
                c = line.split(',')
                if c[0].startswith('0x') and len(c) > 1:
                    seen.setdefault(c[1].strip(), {})[int(c[0], 16)] = os.path.basename(t)
        memo.update({n: sorted(v.items()) for n, v in seen.items() if len(v) > 1})
        memo.setdefault('', [])
    return {n: v for n, v in memo.items() if n}


def diff(files):
    for f in files:
        rs = grade.grade_file(f)
        out, ex, size = [], 0, 0
        for r in rs:
            if r['status'] == 'EXACT':
                ex += 1
                size += 4 * r['n']
                continue
            out.append(f'\n== 0x{r["addr"]:08X} {r["name"]}: {r["status"]} {r["ndiff"]} of {r["n"]} words, ours {len(r["ours"])}  {"; ".join(r["notes"])[:300]}')
            if r['ours']:
                out += grade.side(r)
        q = os.path.join(LOTS, os.path.splitext(os.path.basename(f))[0] + '.diff')
        open(q, 'w').write('\n'.join(out) + '\n')
        print(f'{f}: {ex} of {len(rs)} EXACT ({size:,} B); {os.path.relpath(q, rom.ROOT)}: {len(out)} lines')


def tag(files=None):
    up = down = 0
    by = {}
    for r in grade.all_files(files):
        by.setdefault(r['file'], []).append(r)
    for f, rs in by.items():
        t = t0 = open(f, encoding='latin-1').read()
        for r in rs:
            want = 'implements' if r['status'] == 'EXACT' else 'draft'
            if r['kind'] != want:
                t = re.sub(r'@(implements|draft)(\s+0x%08X\s+us\b)' % r['addr'], '@' + want + r'\2', t, flags=re.I)
                up, down = up + (want == 'implements'), down + (want == 'draft')
        if t != t0:
            open(f, 'w', encoding='latin-1').write(t)
    print(f'{up} newly EXACT, {down} no longer')


def main(v):
    if v == ['make']:
        make()
    elif v[:1] == ['check'] and len(v) > 1:
        return check([os.path.abspath(f) for f in v[1:]])
    elif v[:1] == ['diff'] and len(v) > 1:
        diff([os.path.abspath(f) for f in v[1:]])
    elif v[:1] == ['tag']:
        tag([os.path.abspath(f) for f in v[1:]] or None)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
