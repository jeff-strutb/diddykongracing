#!/usr/bin/env python3
"""Renames fields of structures in include/ds and every use of them in src/ds.

  field.py LIST [--write]     LIST has lines  header,struct,field,new name[,comment]; a method is written name()

The compiler finds the uses: the field is renamed in its structure, and where a file then does not compile, the name on that line is
changed. Work is done on a copy. Every object must come out as before, or nothing is written."""
import collections
import csv
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import objfile  # noqa: E402
import rom  # noqa: E402

COPY = os.path.join(rom.ROOT, 'build', 'ds', 'field')
ERROR = re.compile(r'^(\S+?):(\d+): (?!warning)(.*)$', re.M)


def build(path):
    """compiles a file of the copy -> (object's code and data, None) or (None, (file, line, message))"""
    text = open(os.path.join(COPY, path), encoding='utf-8').read()
    fl = list(objfile.FLAGS)
    if path.endswith('.cpp'):
        fl[fl.index('-lang') + 1] = 'c++'
        fl += ['-Cpp_exceptions', 'off', '-RTTI', 'off']
    x = re.search(r'/\*\s*@flags\s+(.*?)\s*\*/', text)
    if x:
        fl += x.group(1).split()
    x = re.search(r'/\*\s*@compiler\s+(\S+)\s*\*/', text)
    out = path.replace('/', '_') + '.o'
    r = subprocess.run(objfile.compiler(x and x.group(1)) + fl + ['-i', os.path.join('include', 'ds'), '-c', path, '-o', out], cwd=COPY, capture_output=True,
                       text=True, errors='replace', env={**os.environ, 'MWCIncludes': '.'}, check=False)
    if r.returncode:
        e = ERROR.search(r.stdout + r.stderr)
        if not e:
            return None, (path, 0, (r.stdout + r.stderr)[-300:])
        return None, (e.group(1).replace('\\', '/').lstrip('./'), int(e.group(2)), e.group(3))
    o = objfile.Obj(open(os.path.join(COPY, out), 'rb').read())
    rel = {k: {a: (t, o.syms[s]['name'] if o.syms[s]['name'][:1] != '@' else '', add) for a, (t, s, add) in v.items()} for k, v in o.rel.items()}
    return ([bytes(d) for s, d in zip(o.secs, o.data) if s['flags'] & 2], rel), None


def struct_span(text, name):
    x = re.search(r'\b(?:struct|class|union)\s+%s\b[^;{]*\{' % name, text)
    if x:
        depth = 0
        for k in range(x.end() - 1, len(text)):
            depth += {'{': 1, '}': -1}.get(text[k], 0)
            if not depth:
                return x.end(), k
    x = re.search(r'\}\s*(?:\w+\s*,\s*)?%s\s*[;,]' % name, text)
    if not x:
        return None
    depth = 0
    for k in range(x.start(), -1, -1):
        depth += {'}': 1, '{': -1}.get(text[k], 0)
        if not depth:
            return k + 1, x.start()
    return None


def mend(path, news):
    """changes the names in one source until it compiles; -> (object, error)"""
    for _ in range(400):
        obj, e = build(path)
        if not e:
            return obj, None
        f, line, msg = e
        x = re.search(r"'(?:\w+::)*(\w+)'", msg)
        if f != path or not x or x.group(1) not in news:
            return None, e
        text = open(os.path.join(COPY, path), encoding='utf-8').read().split('\n')
        old, was, good = x.group(1), text[line - 1], []
        for m in re.finditer(r'\b%s\b' % old, was):
            a, b = m.span()
            for new in news[old]:
                text[line - 1] = was[:a] + new + was[b:]
                open(os.path.join(COPY, path), 'w', encoding='utf-8').write('\n'.join(text))
                _, e2 = build(path)
                y = e2 and re.search(r"'(?:\w+::)*(\w+)'", e2[2])
                if not e2 or (e2[0], e2[1]) != (f, line) or y and y.group(1) != new and (y.group(1) != old or was.count(old) > 1):
                    good.append(text[line - 1])
            if good:                                    # the first on the line that is wrong; the others have their turn
                break
        if len(good) != 1:
            text[line - 1] = was
            open(os.path.join(COPY, path), 'w', encoding='utf-8').write('\n'.join(text))
            return None, (f, line, f'{old}: {len(good)} ways: ' + ' | '.join(g.strip() for g in good))
        text[line - 1] = good[0]
        open(os.path.join(COPY, path), 'w', encoding='utf-8').write('\n'.join(text))
    return None, (path, 0, 'too many errors')


def main(v):
    write = '--write' in v
    rows = [r for r in csv.reader(open(next(x for x in v if x[0] != '-'), encoding='utf-8')) if len(r) >= 4 and r[0][:1] != '#']
    shutil.rmtree(COPY, ignore_errors=True)
    for d in ('src/ds', 'include/ds'):
        shutil.copytree(os.path.join(rom.ROOT, d), os.path.join(COPY, d))
    srcs = [os.path.relpath(os.path.join(p, f), COPY) for p, _, fs in os.walk(os.path.join(COPY, 'src')) for f in sorted(fs) if f.endswith(('.c', '.cpp'))]
    with ThreadPoolExecutor(6) as pool:
        before = dict(zip(srcs, pool.map(build, srcs)))
    broken = [f for f in srcs if before[f][1]]
    if broken:
        sys.exit(f'do not compile as they are: {broken}')
    news = collections.defaultdict(list)
    for h, struct, old, new, *rest in rows:
        call = r'(?=\s*\()' if old.endswith('()') else r'(?!\s*\()'         # a method is written with () behind it
        old, new = old.removesuffix('()'), new.removesuffix('()')
        p = os.path.join(COPY, 'include/ds', h) if '/' not in h else os.path.join(COPY, h)
        text = open(p, encoding='utf-8').read()
        span = struct_span(text, struct)
        body = text[slice(*span)] if span else ''
        n = len(re.findall(r'\b%s\b' % old + call, re.sub(r'/\*.*?\*/', '', body, flags=re.S)))
        if n != 1:
            print(f'{h} {struct}.{old}: {n} such fields')
            continue
        if re.search(r'\b%s\b' % new, re.sub(r'/\*.*?\*/', '', body, flags=re.S)):
            print(f'{h} {struct} has a {new} already')
            continue
        body = re.sub(r'\b%s\b' % old + call + r'([^\n]*?;)( *)(?=/\*)', lambda m: new + m[1] + ' ' * max(2, len(m[2]) + len(old) - len(new)), body, count=1)
        body = re.sub(r'\b%s\b' % old + call, new, body, count=1)                  # where no comment follows
        if rest and rest[0]:
            body = re.sub(r'(\b%s\b[^\n]*?;[^\n]*?)(?:\s*\*/)?(?=\n)' % new, lambda m: m[1].rstrip() + (': ' if '/*' in m[1] else '  /* ') + rest[0] + ' */', body, count=1)
        open(p, 'w', encoding='utf-8').write(text[:span[0]] + body + text[span[1]:])
        if new not in news[old]:
            news[old].append(new)
    with ThreadPoolExecutor(6) as pool:
        after = dict(zip(srcs, pool.map(lambda f: mend(f, news), srcs)))
    bad = {f: e for f, (_, e) in after.items() if e}
    differ = [f for f in srcs if f not in bad and after[f][0] != before[f][0]]
    for f, e in bad.items():
        print('ERROR', f, *e)
    for f in differ:
        print('DIFFERS', f)
    changed = [os.path.join(p, f) for d in ('src/ds', 'include/ds') for p, _, fs in os.walk(os.path.join(COPY, d)) for f in fs
               if open(os.path.join(p, f), 'rb').read() != open(os.path.join(rom.ROOT, os.path.relpath(os.path.join(p, f), COPY)), 'rb').read()]
    print(len(rows), 'names,', len(changed), 'files change,', len(bad), 'errors,', len(differ), 'differ')
    if write and not bad and not differ:
        for q in changed:
            shutil.copy(q, os.path.join(rom.ROOT, os.path.relpath(q, COPY)))
        print('written')
    return 1 if bad or differ else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
