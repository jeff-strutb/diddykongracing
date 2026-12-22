#!/usr/bin/env python3
"""M1 and M2 (docs/STANDARD.md), measured from the sources.

    progress.py            grade everything, run the behaviour check on what is not byte exact, print
    progress.py --write    the same, and put the table into README.md
    progress.py --quick    use the behaviour results of the last run (build/equiv/results.csv)
"""
import csv
import datetime
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import rom  # noqa: E402

# an address for a name, or a field called after its offset, whatever its prefix
RAW = re.compile(r'\b(?:func|D|jtbl)_[0-9A-Fa-f]{8}\b|(?:->|\.)\s*[a-z][A-Za-z]*_(?:pad)?[0-9A-F]{1,3}\b|\b(?:unk|field_|x_)[0-9A-Fa-f]+\b')
README = os.path.join(rom.ROOT, 'README.md')


def source_of(text, addr):
    """The function's own text: from its tag to the next tag."""
    ms = list(rom.TAG.finditer(text))
    for k, m in enumerate(ms):
        if int(m.group(2), 16) == addr:
            return text[m.start():ms[k + 1].start() if k + 1 < len(ms) else len(text)]
    return ''


def code_only(t):
    return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"', ' ', t, flags=re.S)


def main(v):
    rs = grade.all_files()
    if '--quick' not in v:
        subprocess.run([sys.executable, os.path.join(rom.ROOT, 'tools', 'equiv.py')], stdout=subprocess.DEVNULL, check=False)
    q = os.path.join(rom.ROOT, 'build', 'equiv', 'results.csv')
    same = {int(r['addr'], 16): r['verdict'] for r in csv.DictReader(open(q))} if os.path.exists(q) else {}
    texts = {f: open(f, encoding='latin-1').read() for f in {r['file'] for r in rs}}
    c = {r['addr']: r for r in rs if r['file'].endswith('.c')}
    s = {r['addr']: r for r in rs if r['file'].endswith('.s')}
    T = dict(written=[0, 0], exact=[0, 0], m1=[0, 0], m2=[0, 0], all=[0, 0])
    areas = {}

    def add(k, r):
        T[k][0] += 1
        T[k][1] += r['size']
        a = areas.setdefault(r['file'].split('/')[0], dict(all=0, m1=0, m2=0))
        if k in a:
            a[k] += r['size']

    for r in rom.rows():
        if r['kind'] == 'library':
            continue
        a = r['addr']
        add('all', r)
        x, y = c.get(a), s.get(a)
        if x and x['status'] not in ('NOCC', 'MISSING', 'NOTAFUNC'):
            add('written', r)
        cx = x and x['status'] == 'EXACT'
        certified = cx or bool(x) and x['status'] in ('DIFF', 'SIZE') and same.get(a) == 'EQUAL'
        exact = cx or bool(y) and y['status'] == 'EXACT'
        if exact:
            add('exact', r)
        if certified:
            add('m1', r)
        if exact and certified:
            e = x if cx else y
            if not RAW.search(code_only(source_of(texts[e['file']], a))):
                add('m2', r)
    tot = T['all'][1]
    pc = lambda k: f'{100 * T[k][1] / tot:.1f}%'  # noqa: E731
    names = [('all', 'Game code (what is counted)'), ('written', 'Written in C'), ('m1', '**M1** certified: byte exact or behaviour exact'),
             ('exact', 'Byte exact'), ('m2', '**M2** byte exact and fully symbolic')]
    out = [f'Measured {datetime.date.today().isoformat()} by `python3 tools/progress.py --write`.', '', '| | Functions | Bytes | Share |', '|---|---:|---:|---:|']
    for k, n in names:
        out.append(f'| {n} | {T[k][0]:,} | {T[k][1]:,} | {"" if k == "all" else pc(k)} |')
    out += ['', '| Area | Bytes | M1 | M2 |', '|---|---:|---:|---:|']
    for n, a in sorted(areas.items(), key=lambda x: -x[1]['all']):
        out.append(f'| {n} | {a["all"]:,} | {100 * a["m1"] / a["all"]:.1f}% | {100 * a["m2"] / a["all"]:.1f}% |')
    print('\n'.join(out))
    if '--write' in v:
        t = open(README, encoding='utf-8').read()
        t = re.sub(r'(<!-- progress:start -->\n).*?(<!-- progress:end -->)', lambda m: m.group(1) + '\n'.join(out) + '\n' + m.group(2), t, flags=re.S)
        open(README, 'w', encoding='utf-8').write(t)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
