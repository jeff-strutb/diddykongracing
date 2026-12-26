#!/usr/bin/env python3
"""M1 and M2 of the DS game (docs/ds/STANDARD.md), measured from the sources.

    progress.py            grade everything, run the behaviour check on what is not byte exact, print
    progress.py --quick    use the behaviour results of the last run (build/ds/equiv/results.csv)
    progress.py --write    also put the table into README.md and draw its pictures (pictures.py)
"""
import csv
import datetime
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import listing  # noqa: E402
import pictures  # noqa: E402
import rom  # noqa: E402

# an address for a name, or a field called after its offset
RAW = re.compile(r'\b(?:func|D|vt)_(?:ov\d_)?[0-9A-F]{8}\b|(?:->|\.)\s*(?:[fv]|pad|unk)[0-9A-F]{1,4}\b')
README = os.path.join(rom.ROOT, 'README.md')
RESULTS = os.path.join(rom.ROOT, 'build', 'ds', 'equiv', 'results.csv')


def own_text(text):
    """place -> the function's own text, without comments and strings: from its tag to the next"""
    ms = list(rom.TAG.finditer(text))
    out = {}
    for k, x in enumerate(ms):
        t = text[x.end():ms[k + 1].start() if k + 1 < len(ms) else len(text)]
        t = t[t.find('*/') + 2:]
        out[rom.place(x.group(2))] = re.sub(r'/\*.*?(?:\*/|$)|//[^\n]*|"(?:\\.|[^"\\])*"', ' ', t, flags=re.S)
    return out


TWINS = os.path.join(rom.ROOT, 'build', 'ds', 'equiv', 'twins.csv')


def assembly():
    """place -> (file, whether C stands beside it): the functions written wholly in assembly"""
    out = {}
    for f, text in listing.sources():
        ms = list(rom.TAG.finditer(text))
        beside = ' '.join(re.findall(r'^#else\b(.*?)^#endif', text, re.S | re.M))
        for k, x in enumerate(ms):
            body = text[text.index('*/', x.end()) + 2:ms[k + 1].start() if k + 1 < len(ms) else len(text)]
            if re.match(r'\s*(?:#pragma[^\n]*\s*)*(?:static\s+|extern\s+"C"\s+)?asm\b', body):
                out[rom.place(x.group(2))] = (f, bool(re.search(r'^[\w ].*\b%s\([^;]*?\)\s*\{' % x.group(3), beside, re.M)))
    return out


def twins(asm):
    """runs the C beside the assembly against the ROM (DS_NO_ASM) and keeps the verdicts"""
    files = {}
    for p, (f, c) in asm.items():
        if c:
            files.setdefault(f, []).append(listing.place(*p))

    def one(x):
        r = subprocess.run([sys.executable, os.path.join(rom.ROOT, 'tools', 'ds', 'equiv.py'), '-v', x[0], *x[1]], capture_output=True, text=True,
                           env={**os.environ, 'DKRDS_DEFINE': 'DS_NO_ASM'}, check=False)
        return re.findall(r'^([A-Z]+)\s+(\w+:[0-9A-F]+) ', r.stdout, re.M)
    with ThreadPoolExecutor(3) as pool:
        rows = [y for x in pool.map(one, sorted(files.items())) for y in x]
    with open(TWINS, 'w', encoding='utf-8') as o:
        o.write('place,verdict\n' + ''.join(f'{p},{k}\n' for k, p in rows))


def main(v):
    if '--quick' not in v:
        subprocess.run([sys.executable, os.path.join(rom.ROOT, 'tools', 'ds', 'equiv.py')], stdout=subprocess.DEVNULL, check=False)
    same = {rom.place(r['place']): r['verdict'] for r in csv.DictReader(open(RESULTS))} if os.path.exists(RESULTS) else {}
    asm = assembly()
    if '--quick' not in v:
        twins(asm)
    twin = {rom.place(r['place']): r['verdict'] for r in csv.DictReader(open(TWINS))} if os.path.exists(TWINS) else {}
    texts = {}
    for f, t in listing.sources():
        texts.update(own_text(t))
    game = {(r.mod, r.addr): r for r in rom.rows() if r.kind == 'game'}
    T = {k: [0, 0] for k in ('all', 'written', 'm1', 'exact', 'm2', 'asm', 'thunk')}
    areas, seen = {}, set()

    def add(k, r, a):
        T[k][0] += 1
        T[k][1] += r.size
        if a:
            areas.setdefault(a, dict(written=0, m1=0, exact=0, m2=0))
            if k in areas[a]:
                areas[a][k] += r.size

    for r in game.values():
        add('all', r, None)
    for d in grade.all_files():
        p = d['place']
        if p not in game or p in seen or d['status'] not in ('EXACT', 'DIFF'):
            continue
        seen.add(p)
        r, a = game[p], os.path.relpath(d['file'], os.path.join(rom.ROOT, 'src', 'ds')).split(os.sep)[0]
        add('written', r, a)
        ex = d['status'] == 'EXACT'
        if ex or same.get(p) == 'EQUAL':
            add('m1', r, a)
        if ex:
            add('exact', r, a)
            thunk = p in asm and not asm[p][1] and r.thumb and r.size == 28     # made by the compiler, no source of its own
            if p in asm:
                add('thunk' if thunk else 'asm', r, None)
            if not RAW.search(texts[p]) and (p not in asm or thunk or twin.get(p) == 'EQUAL'):
                add('m2', r, a)
    tot = T['all'][1]
    names = [('all', 'Game code (what is counted)'), ('written', 'Written in C'), ('m1', '**M1** certified: byte exact or behaviour exact'),
             ('exact', 'Byte exact'), ('m2', '**M2** byte exact and fully symbolic')]
    out = [f'Measured {datetime.date.today().isoformat()} by `python3 tools/ds/progress.py --write`.', '', '| | Functions | Bytes | Share |', '|---|---:|---:|---:|']
    out += [f'| {n} | {T[k][0]:,} | {T[k][1]:,} | {"" if k == "all" else f"{100 * T[k][1] / tot:.1f}%"} |' for k, n in names]
    out += ['', f'Of the byte exact functions {T["asm"][0]:,} ({T["asm"][1]:,} bytes) are assembly; they count for M2 only with C beside them that '
            f'behaves the same. {T["thunk"][0]:,} more ({T["thunk"][1]:,} bytes) are the steps the compiler itself puts before a virtual function.']
    out += ['', '| Area | Bytes written | M1 | M2 |', '|---|---:|---:|---:|']
    out += [f'| {n} | {a["written"]:,} | {100 * a["m1"] / a["written"]:.1f}% | {100 * a["m2"] / a["written"]:.1f}% |'
            for n, a in sorted(areas.items(), key=lambda x: -x[1]['written'])]
    print('\n'.join(out))
    if '--write' in v:
        t = open(README, encoding='utf-8').read()
        t = re.sub(r'(<!-- progress-ds:start -->\n).*?(<!-- progress-ds:end -->)', lambda x: x.group(1) + '\n'.join(out) + '\n' + x.group(2), t, flags=re.S)
        open(README, 'w', encoding='utf-8').write(t)
        pictures.write(T, areas)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
