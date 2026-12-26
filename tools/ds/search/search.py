#!/usr/bin/env python3
"""Looks for the wording of a function that compiles to the ROM's bytes.

    search.py [-t SECONDS] [-j PROCESSES] [-p 'PRAGMA; PRAGMA'] PLACE ...     PLACE as in config/ds/notexact.csv, or `all`
    search.py --again PLACE ...         go on from the best of earlier searches
    search.py --from FILE PLACE         begin with the body in FILE
    search.py --check PLACE ...         only see that the function can be read, written back and compiled alone

One source is made with many wordings of the function (rewrite.py), compiled once, and each is lined up with the ROM's code
(score.c); the nearer ones are worded on. What is found lies in build/ds/search/NAME: `best.c` with its distance, and `exact.c`
when a wording has the ROM's bytes, cut back to the fewest changes. It is not put into the source: read it, find the plain C it
stands for, and write that.

By hand, many at once (from Python, in the project's folder):

    import sys; sys.path[:0] = ['tools/ds/search']
    from search import attempt, keep
    attempt('hudIconMeasure', [[('old text', 'new text'), ...], ...], helpers='')     prints how far each wording is from the ROM
    keep('hudIconMeasure', ('old text', 'new text'), ...)       writes it into the source if it is exact there, else leaves it

Distances: 6 for a register, 14 for a number or a place in the frame, 60 for an instruction too many or too few, 90 for another one.
"""
import ctypes
import csv
import difflib
import hashlib
import math
import os
import random
import re
import struct
import subprocess
import sys
import time
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.dirname(HERE), HERE]
import csyntax  # noqa: E402
import grade  # noqa: E402
import listing  # noqa: E402
import objfile  # noqa: E402
import rewrite  # noqa: E402
import rom  # noqa: E402

OUT = os.path.join(rom.ROOT, 'build', 'ds', 'search')


def scorer():
    src = os.path.join(HERE, 'score.c')
    lib = os.path.join(OUT, 'score-' + hashlib.sha1(open(src, 'rb').read()).hexdigest()[:10] + '.dylib')
    if not os.path.exists(lib):
        os.makedirs(OUT, exist_ok=True)
        subprocess.run(['clang', '-O2', '-shared', '-fPIC', '-o', lib + str(os.getpid()), src], check=True)
        os.replace(lib + str(os.getpid()), lib)
    f = ctypes.CDLL(lib).score
    f.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_uint32, ctypes.c_int]
    return f


def end_of(t, i):
    """the place behind the bracket that closes the one at i, in a text without comments"""
    d = 0
    for m in re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[{}]').finditer(t, i):
        d += (m.group() == '{') - (m.group() == '}')
        if not d:
            return m.end()
    raise csyntax.No('no end')


class Unit:
    """a source with one function to be worded, the bodies of the others left out"""

    def __init__(self, path, place, pragma=''):
        self.path, self.place, self.r = path, place, rom.func(*place)
        self.text = text = open(path, encoding='utf-8').read()
        ts = grade.tags(text)
        self.local = {n: p for p, n, k in ts}
        self.name = next(n for p, n, k in ts if p == place)
        flat, cuts = csyntax.strip(text), []
        for m in rom.TAG.finditer(text):
            i = text.index('*/', m.start()) + 2
            a = flat.find('{', i)
            head = flat[i:a]
            if a < 0 or ';' in head or '#' in head:
                continue
            e = end_of(flat, a)
            if m.group(3) == self.name:
                self.head, self.body, self.a, self.e, self.o = text[i:a], text[a:e], i, e, a
            elif 'asm' not in head.split():
                cuts.append((a, e))
        t = text
        for a, e in sorted(cuts, reverse=True):
            if e <= self.a:
                self.a, self.e = self.a - (e - a) + 1, self.e - (e - a) + 1
            t = t[:a] + ';' + t[e:]
        self.before, self.after = t[:self.a], t[self.e:]
        self.pragma = ''.join(f'#pragma {q.strip()}\n' for q in pragma.split(';') if q.strip())
        m = rom.modules()[self.r.mod]
        self.want = bytes(m.data[self.r.addr - m.base:self.r.addr - m.base + self.r.size])
        self.score_ = scorer()
        self.dir = os.path.join(OUT, self.name)
        os.makedirs(self.dir, exist_ok=True)
        fl = list(objfile.FLAGS)
        if path.endswith('.cpp'):
            fl[fl.index('-lang') + 1] = 'c++'
            fl += ['-Cpp_exceptions', 'off', '-RTTI', 'off']
        x = re.search(r'/\*\s*@flags\s+(.*?)\s*\*/', text)
        self.flags = fl + (x.group(1).split() if x else [])
        x = re.search(r'/\*\s*@compiler\s+(\S+)\s*\*/', text)
        self.cc = objfile.compiler(x and x.group(1))
        self.types = csyntax.type_names(csyntax.headers(rom.ROOT) + [text])

    def tree(self, body=None):
        p = csyntax.Parser(csyntax.tokens(csyntax.strip(body or self.body)), self.types)
        return rewrite.tidy(p.block())

    def compile(self, bodies):
        """-> for each body its bytes and notes, or None"""
        out, left = [None] * len(bodies), list(range(len(bodies)))
        head = re.sub(r'\s+', ' ', self.head).strip()
        for _ in range(8):
            if not left:
                break
            t = self.before + '\n' + rewrite.HELP * ('same_' in ''.join(bodies)) + head + ';\n' + self.pragma
            at = []
            for k in left:
                at.append((t.count('\n') + 1, k))
                t += re.sub(r'\b' + self.name + r'\b', f'{self.name}__{k}', head, count=1) + ' {\n' + bodies[k] + '\n}\n'
            last = t.count('\n') + 1
            t += self.after
            base = os.path.join(self.dir, f'u{os.getpid()}')
            src, obj = base + os.path.splitext(self.path)[1], base + '.o'
            open(src, 'w').write(t)
            if os.path.exists(obj):
                os.remove(obj)
            r = subprocess.run(self.cc + self.flags + ['-i', 'include/ds', '-c', os.path.relpath(src, rom.ROOT), '-o', os.path.relpath(obj, rom.ROOT)],
                               cwd=rom.ROOT, capture_output=True, text=True, errors='replace', env={**os.environ, 'MWCIncludes': '.'})
            if not r.returncode and os.path.exists(obj):
                o = objfile.Obj(open(obj, 'rb').read())
                for k in left:
                    n = f'{self.name}__{k}'
                    if n in o.funcs:
                        b, notes = grade.relocate(o, n, self.r, self.local)
                        while len(b) > len(self.want) and b[-2:] in (b'\xc0\x46', b'\0\0') and len(b) - len(self.want) <= 2:
                            b = b[:-2]
                        out[k] = b, notes
                break
            bad = set()
            for x in re.finditer(r'^[^\n:]*\.c(?:pp)?:(\d+): (?!warning)', r.stdout + r.stderr, re.M):
                n = int(x.group(1))
                if at[0][0] <= n < last:
                    bad.add([k for a, k in at if a <= n][-1])
                else:
                    self.trouble = r.stdout + r.stderr
            if not bad:
                self.trouble = r.stdout + r.stderr
                if len(left) == 1:
                    break
                half = len(left) // 2                   # which one it is, it does not say
                a, b = self.compile([bodies[k] for k in left[:half]]), self.compile([bodies[k] for k in left[half:]])
                for k, v in zip(left, a + b):
                    out[k] = v
                break
            left = [k for k in left if k not in bad]
        return out

    def score(self, got):
        if got is None:
            return 1 << 28
        b, notes = got
        s = self.score_(self.want, len(self.want), b, len(b), self.r.addr, int(self.r.thumb))
        return s + 40 * len(notes)

    def whole(self, body):
        """is it exact in the source as it stands?"""
        t = self.text[:self.o] + '{\n' + body + '\n}' + self.text[self.o + len(self.body):]
        if self.pragma:
            i = self.text.index(self.head, self.text.index('*/', self.text.index(f' ds {self.name}')))
            t = t[:i] + '\n#pragma push\n' + self.pragma + t[i:self.o] + '{\n' + body + '\n}\n#pragma pop\n' + self.text[self.o + len(self.body):]
        if 'same_' in body:
            i = t.index('extern "C" {') + 12 if 'extern "C" {' in t else t.index('\n', t.rindex('#include')) + 1
            t = t[:i] + '\n' + rewrite.HELP + t[i:]
        p = os.path.join(self.dir, f'whole{os.getpid()}', os.path.basename(self.path))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'w').write(t)
        g = {d['place']: d['status'] for d in grade.grade_file(p)}
        old = {d['place']: d['status'] for d in grade.grade_file(self.path)}
        return g.get(self.place) == 'EXACT' and all(g.get(q) == 'EXACT' for q, s in old.items() if s == 'EXACT'), p


def plain(first, body):
    """how far a wording is from the first and from what a person would write"""
    a, b = (re.findall(r'\w+|[^\w\s]+', q) for q in (first, body))
    n = sum((o[2] - o[1]) + (o[4] - o[3]) for o in difflib.SequenceMatcher(None, a, b, False).get_opcodes() if o[0] != 'equal')
    odd = 6 * len(re.findall(r'\b[vpc]\d+_\d+\b|same_|\bdo \{', body)) + 10 * len(set(re.findall(r'\b[vpc]\d+_\d+\b|__typeof__', body)))
    return n + odd + 4 * max(0, len(re.findall(r'\((?:[su](?:8|16|32)|long|BOOL|bool|fx32|unsigned long)\)', body)) - len(re.findall(r'\((?:[su](?:8|16|32)|long|BOOL|bool|fx32|unsigned long)\)', first)))


def reduce(u, body, first, secs, r):
    """words an exact body back towards the first as long as it stays exact"""
    best, stop, seen = (plain(first, body), body), time.time() + secs, {body}
    size = max(6, min(40, 50000 // max(1, u.r.size)))
    while time.time() < stop and best[0]:
        a, b = first.split('\n'), best[1].split('\n')
        ops = [o for o in difflib.SequenceMatcher(None, a, b, False).get_opcodes() if o[0] != 'equal']
        r.shuffle(ops)
        tries = ['\n'.join(b[:o[3]] + a[o[1]:o[2]] + b[o[4]:]) for o in ops]
        tries += ['\n'.join(b[:k] + b[k + 1:]) for o in ops for k in range(o[3], o[4])]
        tries += ['\n'.join(b[:k] + [a[m]] + b[k + 1:]) for o in ops for k in range(o[3], o[4]) for m in range(o[1], o[2])]
        rw = rewrite.Rewrite(r, {q.strip() for o in ops for q in b[max(0, o[3] - 1):o[4] + 1]})
        tries = [q for q in dict.fromkeys(tries) if q not in seen][:size]
        try:
            tree = u.tree('{' + best[1] + '}')
            for _ in range(size * 6):
                if len(tries) >= size * 1.5:
                    break
                k = csyntax.copy(tree)
                for _ in range(r.choice([1, 1, 2, 2, 3])):
                    rw.one(k)
                q = csyntax.write(k)
                if q not in seen and plain(first, q) < best[0] + 8:
                    tries.append(q)
        except (csyntax.No, KeyError, IndexError):
            pass
        if not tries:
            break
        seen.update(tries)
        for q, g in zip(tries, u.compile(tries)):
            if u.score(g) == 0:
                best = min(best, (plain(first, q), q))
    return best[1]


def mark(pragma):
    return hashlib.sha1(pragma.encode()).hexdigest()[:4] if pragma else ''


def changed(a, b):
    """the lines of b that a has not, and those beside them"""
    a, b = a.split('\n'), b.split('\n')
    i = 0
    while i < min(len(a), len(b)) and a[i] == b[i]:
        i += 1
    j = 0
    while j < min(len(a), len(b)) - i and a[-1 - j] == b[-1 - j]:
        j += 1
    return {q.strip() for q in b[max(0, i - 1):len(b) - j + 1]} if len(b) - j - i < 12 else set()


def run(job):
    path, place, secs, seed, pragma, begin = job
    try:
        u = Unit(path, place, pragma)
        r = random.Random(seed)
        tree = u.tree()
        first = csyntax.write(tree)
        if begin == 'again':
            f = os.path.join(u.dir, f'exact{mark(pragma)}.c')
            f = f if os.path.exists(f) else os.path.join(u.dir, f'best{mark(pragma)}.c')
            begin = '{' + re.sub(r'^/\*.*?\*/', '', open(f).read(), flags=re.S) + '}' if os.path.exists(f) else None
        g = u.compile([u.body.strip()[1:-1], first])
    except (csyntax.No, StopIteration, AttributeError, ValueError) as e:
        return place, 'CANNOT', repr(e)[:200], 0, 0
    s0, s1 = map(u.score, g)
    if s1 >= 1 << 28:
        return place, 'CANNOT', getattr(u, 'trouble', 'does not compile')[:300], s0, s1
    if secs == 0:
        return place, 'OK' if s0 == s1 else 'OTHER', '', s0, s1
    size = max(6, min(48, 60000 // max(1, u.r.size)))
    seen, count = {first: s1}, 0
    best, now, now_s = (s1, first, tree), tree, s1
    if begin:
        try:
            q = u.tree(begin)
            z = u.score(u.compile([csyntax.write(q)])[0])
            if z < s1:
                best, now, now_s = (z, csyntax.write(q), q), q, z
        except csyntax.No:
            pass
    t0, last, hot = time.time(), time.time(), set()
    while time.time() - t0 < secs and best[0] > 0:
        now_t = csyntax.write(now)
        heat = 12 * (1 - (time.time() - t0) / secs) + 1
        rw, kids = rewrite.Rewrite(r, hot if r.random() < .6 else None), []
        for _ in range(size * 4):
            k = csyntax.copy(now)
            for _ in range(r.choices([1, 2, 3, 5], [10, 6, 3, 1])[0]):
                rw.one(k)
            try:
                t = csyntax.write(k)
            except (csyntax.No, KeyError, IndexError):
                continue
            if t not in seen and len(t) < len(first) * 1.5 + 400:
                seen[t] = None
                kids.append((t, k))
            if len(kids) >= size:
                break
        if not kids:
            now, now_s = best[2], best[0]
            continue
        S = [(u.score(q), i) for i, q in enumerate(u.compile([t for t, _ in kids]))]
        count += len(kids)
        for q, j in S:                                  # what has to do with the difference: a change there moves it a little
            if q != now_s and q < now_s + 150:
                hot.update(changed(now_t, kids[j][0]))
        if len(hot) > 400:
            hot.clear()
        s, i = min(S)
        if s < best[0]:
            best, last = (s, kids[i][0], kids[i][1]), time.time()
        if s < now_s or r.random() < math.exp(-(s - now_s + 1) / heat):
            now, now_s = kids[i][1], s
        elif time.time() - last > max(10, secs / 6):
            now, now_s, last = best[2], best[0], time.time()
            if r.random() < .3:
                now, now_s = tree, s1
    s, t, _ = best
    tag = mark(pragma)
    if s == 0:
        t = reduce(u, t, first, max(20, secs / 2), r)
        ok, p = u.whole(t)
        open(os.path.join(u.dir, f'exact{tag}.c'), 'w').write((u.pragma and '/* ' + u.pragma.strip() + ' */\n') + t + '\n')
        d = '\n'.join(q for q in difflib.unified_diff(first.split('\n'), t.split('\n'), 'was', 'exact', lineterm='', n=1))
        return place, 'EXACT' if ok else 'ALONE', d, s0, count
    f = os.path.join(u.dir, f'best{tag}.c')
    old = int(re.match(r'/\* (\d+)', open(f).read()).group(1)) if os.path.exists(f) else 1 << 28
    if s < old:
        open(f, 'w').write(f'/* {s} from the ROM, {s0} at first */\n{t}\n')
    return place, 'BEST', str(s), s0, count


def find(name):
    """-> source, place of a function by its name"""
    for f, t in listing.sources():
        for q, n, _ in grade.tags(t):
            if n == name:
                return f, q
    sys.exit('no function ' + name)


def body_of(u):
    return u.body.strip()[1:-1]


def attempt(name, edits, helpers='', pragma='', show=True):
    """each of edits is a list of (old, new) or a whole body -> the distances"""
    u, bodies = Unit(*find(name), pragma), []
    u.before += '\n' + helpers
    for e in edits:
        t = body_of(u)
        for o, n in [] if isinstance(e, str) else e:
            if o not in t:
                sys.exit(f'{name}: not in it: {o!r}')
            t = t.replace(o, n)
        bodies.append(e if isinstance(e, str) else t)
    out = []
    for i, g in enumerate(u.compile(bodies)):
        out.append(u.score(g) if g else None)
        if show:
            print(f'{name} {i}: {out[-1] if g else "does not compile"}', flush=True)
    if show and None in out:
        print(getattr(u, 'trouble', '')[:500])
    return out


def keep(name, *edits):
    """edits as (old, new) of the text from the function's tag to its end; `@draft` becomes `@implements`"""
    f, q = find(name)
    old = open(f, encoding='utf-8').read()
    before = {d['place'] for d in grade.grade_file(f) if d['status'] == 'EXACT'}
    a = re.search(r'/\* @\w+ \S+ ds ' + name + r'\b', old).start()
    b = end_of(csyntax.strip(old), csyntax.strip(old).index('{', old.index('*/', a)))
    t = old[a:b]
    for o, n in edits:
        if o not in t:
            sys.exit(f'{name}: not in it: {o!r}')
        t = t.replace(o, n)
    open(f, 'w', encoding='utf-8').write(old[:a] + t.replace('/* @draft', '/* @implements', 1) + old[b:])
    after = {d['place'] for d in grade.grade_file(f) if d['status'] == 'EXACT'}
    if q in after and before <= after:
        print('kept', name)
        return True
    open(f, 'w', encoding='utf-8').write(old)
    print('not exact in its source' if q not in after else 'it makes another function of the file inexact', name)
    return False


def main(v):
    opt = dict(t=60, j=10, p='', n=1)
    begin, check, places = None, False, []
    while v:
        x = v.pop(0)
        if x in ('-t', '-j', '-p', '-n'):
            opt[x[1]] = v.pop(0)
        elif x == '--from':
            begin = '{' + re.sub(r'^/\*.*?\*/', '', open(v.pop(0)).read(), flags=re.S) + '}'
        elif x == '--again':
            begin = 'again'
        elif x == '--check':
            check = True
        else:
            places.append(x)
    if not places:
        sys.exit(__doc__)
    table = {rom.place(r['place']): (r['place'], r['name'], r['file']) for r in csv.DictReader(open(os.path.join(rom.CONF, 'notexact.csv'), encoding='utf-8'))}
    todo = list(table) if places == ['all'] else [rom.place(q) for q in places]
    where = {q: table[q][2] for q in table}
    if any(q not in where for q in todo):
        for f, t in listing.sources():
            where.update({p: f for p, n, k in grade.tags(t) if p in todo})
    scorer()
    jobs = [(where[q], q, 0 if check else float(opt['t']), i * 1000 + s + int(time.time()) % 997, opt['p'], begin) for s in range(1 if check else int(opt['n'])) for i, q in enumerate(todo)]
    done = {}
    with Pool(int(opt['j'])) as pool:
        for place, kind, what, s0, n in pool.imap_unordered(run, jobs):
            nm = table.get(place, ('', listing.place(*place)))[1]
            if kind == 'EXACT' and place in done:
                continue
            done[place] = done.get(place) or kind == 'EXACT'
            print(f'{kind:6s} {listing.place(*place)} {nm}  {s0} -> {what if kind != "EXACT" else "0"}  {n} tried', flush=True)
            if kind in ('EXACT', 'ALONE'):
                print('\n'.join('    ' + q for q in what.split('\n')[2:]), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
