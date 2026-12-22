#!/usr/bin/env python3
"""fork.py: how native/src was made from the decompilation, src.

    python3 native/tools/fork.py            make the fork (refuses to overwrite one)
    python3 native/tools/fork.py --protos   write include/functions.h again from the
                                            definitions now in native/src

The fork is the decomp's own C with the machine taken out of it. This script did
the part that needs no judgement:

  - calls that only served the N64's caches are gone;
  - a file's own prototypes of the game's functions are gone. The game's files
    declared what they called each in its own way, which a 32-bit machine
    forgave; a 64-bit one does not. include/functions.h has the one prototype of
    every function, taken from its definition.

Everything else was ported by hand. src is never edited for the port.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(HERE)
ROOT = os.path.dirname(PORT)
FROM = os.path.join(ROOT, 'src')
SRC = os.path.join(PORT, 'src')
OUT = os.path.join(PORT, 'include', 'functions.h')

CACHE = re.compile(r'^[ \t]*(?:void )?os(?:WritebackDCache|WritebackDCacheAll|InvalDCache|InvalICache)\([^;]*\);[^\n]*\n', re.M)
DEF = re.compile(r'^((?:[A-Za-z_][\w]*[ \t]+)+\**)([A-Za-z_]\w*)\(([^;{}]*)\)[ \t]*\{', re.M)
PROTO = re.compile(r'^((?:extern )?(?:[A-Za-z_][\w]*[ \t]+)+\**)([A-Za-z_]\w*)\(((?:[^;{}])*)\);[^\n]*\n', re.M)
# types every file has: the language's and what game.h and the headers it includes define.
# A record of another header (menu.h) goes by its tag, as a file's own does.
SHARED = set('void char unsigned signed short long int float double const volatile struct va_list size_t ptrdiff_t FILE '
             'int8_t uint8_t int16_t uint16_t int32_t uint32_t int64_t uint64_t'.split())
OTHERS = ''
_every = set(re.findall(r'#include "(\w+\.h)"', open(os.path.join(PORT, 'include', 'game.h'), encoding='utf-8').read())) | {'game.h'}
for h in glob.glob(os.path.join(PORT, 'include', '*.h')) + [os.path.join(PORT, 'platform', 'include', 'dkr_image.h')]:
    if h != OUT:
        t = re.sub(r'/\*.*?\*/', '', open(h, encoding='utf-8').read(), flags=re.S)
        if os.path.dirname(h) == os.path.dirname(OUT) and os.path.basename(h) not in _every:
            OTHERS += t
            continue
        SHARED |= set(re.findall(r'\}\s*(\w+)\s*;', t))
        SHARED |= set(re.findall(r'^\s*typedef\s+[^{};]*?(\w+)\s*(?:\[[^;]*\])?;', t, re.M))


def files():
    out = []
    for dp, _, fn in os.walk(SRC):
        out += [os.path.join(dp, f) for f in fn if f.endswith('.c')]
    return sorted(out)


def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)


def definitions():
    """[(file, return type, name, parameters)] in the order of the files"""
    out = []
    for f in files():
        t = strip_comments(open(f, encoding='utf-8').read())
        for m in DEF.finditer(t):
            ret = ' '.join(m.group(1).split())
            if ret.split()[0] in ('else', 'return', 'static', 'typedef', 'struct') and ret.split()[0] != 'struct':
                continue
            out.append((f, ret, m.group(2), ' '.join(m.group(3).split()), t))
    return out


def tag_of(name, text):
    """the record behind a typedef name, by its tag ('struct T'), or None"""
    n = re.escape(name)
    m = re.search(r'typedef\s+(struct|union)\s+(\w+)\s*\{(?:[^{}]|\{(?:[^{}]|\{[^{}]*\})*\})*\}\s*%s\s*;' % n, text) or \
        re.search(r'typedef\s+(struct|union)\s+(\w+)\s+%s\s*;' % n, text)
    return '%s %s' % m.groups() if m else None


def plain(name, text):
    """the typedef of a name that is no record (a number, a pointer, a function), as it is written, or None"""
    m = re.search(r'typedef\s+([^{};]*?[\s*(])%s\b((?:\s*\[[^;{}]*\]|\s*\)\s*\([^;{}]*\)|\s*\([^;{}]*\))?)\s*;' % re.escape(name), text)
    return ' '.join(m.group(0).split()) if m else None


class Speller:
    """types as functions.h can say them: what game.h has by its name, a record by its tag, and any
    other name of a header or of the file by its own typedef, said once more (C allows that)"""
    def __init__(self):
        self.typedefs, self.tags = {}, set()

    def spell(self, decl, text, bad):
        def sub(m):
            w = m.group(0)
            if w in SHARED or w in ('struct', 'union', 'typedef', 'enum'):
                return w
            tag = tag_of(w, text) or tag_of(w, OTHERS)
            if tag:
                self.tags.add(tag)
                return tag
            own = plain(w, text) or plain(w, OTHERS)
            if not own:
                bad.append('%s has no tag' % w if re.search(r'\}\s*%s\s*;' % re.escape(w), text + OTHERS) else '%s is not known' % w)
                return w
            if w not in self.typedefs:
                self.typedefs[w] = None         # (its place: behind those it needs)
                body = own[len('typedef '):]
                said = 'typedef ' + re.sub(r'\b%s\b' % re.escape(w), '\0', body, count=1)
                said = self.spell(said, text, bad).replace('\0', w)
                del self.typedefs[w]
                self.typedefs[w] = said
            elif self.typedefs[w] is None:
                bad.append('%s is defined by itself' % w)
            return w
        out = re.sub(r'(?<!struct )(?<!union )\b[A-Za-z_]\w*\b(?=\s*\*|\s+[\w\0]|\s*\(\s*\*)', sub, decl)
        self.tags |= set(re.findall(r'\b((?:struct|union) \w+)', out))
        return out


def protos():
    lines, skipped = [], []
    area = None
    s = Speller()
    for f, ret, name, params, text in definitions():
        bad = []
        line = '%s%s%s(%s);' % (s.spell(ret + ' x', text, bad)[:-2], '' if ret.endswith('*') else ' ', name,
                                s.spell(params, text, bad) if params not in ('', 'void') else 'void')
        rel = os.path.relpath(f, SRC)
        if bad:
            skipped.append('%s in %s: %s' % (name, rel, ', '.join(sorted(set(bad)))))
            continue
        if rel != area:
            lines += ['', '/* %s */' % rel]
            area = rel
        lines.append(line)
    head = ['/* functions.h: every function of the game, once, as it is defined.',
            ' * Written by tools/fork.py --protos from the definitions in src; do not edit.',
            ' * A record of a file\'s own is named by its tag. */',
            '#ifndef DKR_FUNCTIONS_H', '#define DKR_FUNCTIONS_H']
    head += ['#include <stdarg.h>', ''] if any('va_list' in x for x in lines) else ['']
    count = sum(x.endswith(');') for x in lines)
    head += ['%s;' % t for t in sorted(s.tags)]
    if s.typedefs:
        head += [''] + [t for t in s.typedefs.values() if t]
    tmp = '%s.%d' % (OUT, os.getpid())
    text = '\n'.join(head + lines + ['', '#endif', ''])
    if not os.path.exists(OUT) or open(OUT, encoding='utf-8').read() != text:
        open(tmp, 'w', encoding='utf-8').write(text)
        os.replace(tmp, OUT)                    # several people port at once
    print('functions.h: %d prototypes, %d left out' % (count, len(skipped)))
    for x in skipped:
        print('  ' + x)


def fork():
    if os.path.exists(os.path.join(SRC, 'FORKED-FROM')):
        sys.exit('fork.py: native/src is there already; it is ported by hand from here on')
    for area in sorted(os.listdir(FROM)):
        p = os.path.join(FROM, area)
        if os.path.isdir(p) and area != 'include':
            shutil.copytree(p, os.path.join(SRC, area), ignore=shutil.ignore_patterns('.DS_Store'))
    strip()
    head = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=ROOT, capture_output=True, text=True).stdout
    open(os.path.join(SRC, 'FORKED-FROM'), 'w').write(head)
    print('forked %d files' % len(files()))


def strip():
    names = {n for _, _, n, _, _ in definitions()}
    own = [h for h in glob.glob(os.path.join(PORT, 'include', '*.h')) if h != OUT and not h.endswith('machine.h')]
    for f in files() + own:
        t = open(f, encoding='utf-8').read()
        t = CACHE.sub('', t)
        t = PROTO.sub(lambda m: '' if m.group(2) in names else m.group(0), t)
        t = re.sub(r'\n{3,}', '\n\n', t)
        open(f, 'w', encoding='utf-8').write(t)


if __name__ == '__main__':
    if '--protos' not in sys.argv:
        fork()
    protos()
