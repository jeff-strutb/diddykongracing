"""Listings of the DS program: short lines, with labels, names, constants and callers worked in."""
import collections
import csv
import os
import re
import struct
import subprocess

import rom

BUILD = os.path.join(rom.ROOT, 'build', 'ds')
_dis, _names, _refs, _vt, _byname = {}, None, None, None, None


def disassemble(mod):
    """addr -> instruction text for a whole module, by llvm-objdump, kept in build/ds"""
    if mod in _dis:
        return _dis[mod]
    q = os.path.join(BUILD, 'dis', mod + '.txt')
    if not os.path.exists(q) or os.path.getmtime(q) < os.path.getmtime(rom.FUNCS):
        os.makedirs(os.path.dirname(q), exist_ok=True)
        m = rom.modules()[mod]
        keep = lines(m, [r for r in rom.rows() if r.mod == mod], q + '.o')
        open(q, 'w').write('\n'.join(keep) + '\n')
    d = {}
    for line in open(q):
        a, _, x = line.rstrip('\n').partition('\t')
        if a:
            d[int(a, 16)] = re.sub(r'\s+', ' ', x)
    _dis[mod] = d
    return d


def lines(m, rows, o):
    """address, tab, instruction for the code of the rows; o is a file to use on the way"""
    marks = [(0, '$d')]
    for r in rows:
        f = rom.flow(m, r.addr, r.thumb, r.addr + r.size)
        at = r.addr
        for a in sorted(f['code']) + [None]:
            if a is None or a != at:
                marks.append((at - m.base, '$d'))
            if a is not None:
                marks.append((a - m.base, '$t' if r.thumb else '$a'))
                at = a + f['code'][a]
    open(o, 'wb').write(elf(m.data, marks, m.base))
    t = subprocess.run(['xcrun', 'llvm-objdump', '-d', '--triple=armv6-none-eabi', '--mattr=+dsp', o], capture_output=True, text=True).stdout
    keep = []
    for line in t.splitlines():
        x = re.match(r'\s*([0-9a-f]+):\s+(\S.*)$', line)
        if x and not x.group(2).startswith(('.short', '.word', '.byte')) and not re.match(r'[0-9a-f]{2}( [0-9a-f]{2})+', x.group(2)):
            keep.append(x.group(1) + '\t' + re.sub(r'^([0-9a-f]{4,8}(?: [0-9a-f]{4})?)\s+', '', re.sub(r'\s*@.*$', '', x.group(2))).replace('\t', ' '))
    os.unlink(o)
    return keep


def elf(data, marks, base):
    """An ELF object of one .text with the marks $a, $t and $d, for the disassembler."""
    names_, syms = b'\0$a\0$t\0$d\0', [struct.pack('<IIIBBH', 0, 0, 0, 0, 0, 0)]
    at = {'$a': 1, '$t': 4, '$d': 7}
    seen, last = {}, None
    for a, k in marks:
        seen[a] = k
    for a in sorted(seen):
        if seen[a] != last:
            last = seen[a]
            syms.append(struct.pack('<IIIBBH', at[last], base + a, 0, 0, 0, 1))
    data += b'\0' * (-len(data) % 4)
    symtab, shstr = b''.join(syms), b'\0.text\0.symtab\0.strtab\0'
    o1 = 52 + len(data)
    o2 = o1 + len(symtab)
    o3 = o2 + len(names_)
    o4 = o3 + len(shstr) + 3 & ~3
    h = b'\x7fELF\1\1\1' + b'\0' * 9 + struct.pack('<HHIIIIIHHHHHH', 2, 40, 1, base, 0, o4, 0x5000000, 52, 0, 0, 40, 5, 4)
    sh = lambda n, ty, fl, ad, of, sz, ln, inf, al, es: struct.pack('<10I', n, ty, fl, ad, of, sz, ln, inf, al, es)  # noqa: E731
    t = sh(0, 0, 0, 0, 0, 0, 0, 0, 0, 0) + sh(1, 1, 6, base, 52, len(data), 0, 0, 4, 0) + sh(7, 2, 0, 0, o1, len(symtab), 3, len(syms), 4, 16)
    t += sh(15, 3, 0, 0, o2, len(names_), 0, 0, 1, 0) + sh(15, 3, 0, 0, o3, len(shstr), 0, 0, 1, 0)
    return (h + data + symtab + names_ + shstr).ljust(o4, b'\0') + t


# ---- names ----
_also = {}


def names():
    """(module, addr) -> name, from the tags in src/ds and the tables config/ds/symbols*.csv, symbols.d/*.csv"""
    global _names
    if _names is None:
        _names = {}
        ts = [os.path.join(rom.CONF, 'symbols.csv')]
        d = os.path.join(rom.CONF, 'symbols.d')
        ts += [os.path.join(d, f) for f in sorted(os.listdir(d))] if os.path.isdir(d) else []
        for t in ts:
            if os.path.exists(t):
                for r in csv.DictReader(open(t, encoding='utf-8')):
                    p = r['place'].strip()
                    try:
                        _names[rom.place(p)] = r['name'].strip()
                        _also[r['name'].strip()] = rom.place(p)
                    except (SystemExit, ValueError):
                        print(f'{t}: bad place {p}')
        for f, text in sources():
            for x in rom.TAG.finditer(text):
                _names[rom.place(x.group(2))] = x.group(3)
    return _names


def sources():
    for d, _, fs in os.walk(os.path.join(rom.ROOT, 'src', 'ds')):
        for f in sorted(fs):
            if f.endswith(('.c', '.cpp')):
                yield os.path.join(d, f), open(os.path.join(d, f), encoding='utf-8', errors='replace').read()


def default(mod, a):
    r = rom.func(mod, a)
    pre = 'func' if r else 'D'
    return f'{pre}_{mod}_{a:08X}' if mod.startswith('ov') else f'{pre}_{a:08X}'


def name(mod, a, short=False):
    return names().get((mod, a)) or default(mod, a)


def resolve(n):
    """name -> (module, addr) or None"""
    global _byname
    if _byname is None:
        k_ = {v: k for k, v in names().items()}
        _byname = {**_also, **k_}                           # every name of a place, the source's own first
    n = {'_ull_mul': '_ll_mul'}.get(n, n)                   # one routine serves both
    if n in _byname:
        return _byname[n]
    x = re.fullmatch(r'(?:func|D|vt)_(?:(ov\d)_)?([0-9A-F]{8})', n)
    if x:
        a = int(x.group(2), 16)
        m = x.group(1) or rom.find(a)
        return (m, a) if m else None
    return None


# ---- references and vtables ----
def refs():
    """(module, addr) -> [(module, holder or place, kind)]"""
    global _refs
    if _refs is None:
        _refs = collections.defaultdict(list)
        ms = rom.modules()
        inside = collections.defaultdict(set)
        for r in rom.rows():
            f = rom.flow(ms[r.mod], r.addr, r.thumb, r.addr + r.size)
            for s, (t, th) in f['calls'].items():
                _refs[rom.find(t, r.mod), t].append((r.mod, r.addr, 'call'))
            for p in f['lits']:
                if ms[r.mod].has(p, 4):
                    v = ms[r.mod].w(p)
                    if rom.RAM[0] <= v < rom.RAM[1] or 0x27E0000 <= v < 0x27E1000:
                        q = v & ~1 if v & 1 and rom.func(rom.find(v, r.mod), v) else v
                        _refs[rom.find(v, r.mod), q].append((r.mod, r.addr, 'uses'))
            for a in range(r.addr, r.addr + r.size, 4):
                inside[r.mod].add(a & ~3)
        for n, m in ms.items():
            for a, v in rom.pointers(m):
                if a not in inside[n] and v >= rom.RAM[0]:
                    t = rom.find(v, n)
                    if t:
                        _refs[t, v & ~1 if v & 1 and rom.func(t, v) else v].append((n, a, 'data'))
    return _refs


def vtables():
    """(module, addr of the first entry) -> [(module, function or None), ...]: runs of code pointers in data that code
    loads the address of"""
    global _vt
    if _vt is None:
        _vt = {}
        ms = rom.modules()
        code = {(m, a) for (m, a), rs in refs().items() if any(k == 'uses' for _, _, k in rs)}
        for n, m in ms.items():
            for a in sorted(x for mm, x in code if mm == n):
                if a & 3 or not m.has(a, 4) or rom.holder(n, a):
                    continue
                fs = []
                p = a
                while m.has(p, 4):
                    v = m.w(p)
                    t = rom.find(v & ~1, n)
                    r = t and v and rom.func(t, v)
                    if not r or (p != a and (n, p) in code):
                        break
                    fs.append((t, v & ~1))
                    p += 4
                if fs and m.has(a - 8, 4) and m.w(a - 8) == 0:
                    _vt[n, a] = fs
    return _vt


def place(mod, a):
    return f'{mod}:{a:08X}' if mod else f'?:{a:08X}'


def about(mod, v):
    """what a constant is: '' when nothing is known"""
    t = rom.find(v, mod)
    ms = rom.modules()
    if not t and 0x20E2200 <= v < 0x2147B80:                # in an overlay, seen from a module they all share
        c = [n for n in rom.LOW + rom.HIGH if n != 'ov6' and ms[n].base <= v < ms[n].bss_end]
        say = lambda n: n + (' [' + ' '.join(f'{ms[n].w(v + 4 * k):X}' for k in range(3)) + ']' if ms[n].has(v, 12) and not v & 3 else ' (bss)')  # noqa: E731
        return 'in ' + ' or '.join(say(n) for n in c)
    if not t or v < 0x1000000:
        return ''
    m = ms[t]
    r = rom.func(t, v) if v & 1 or not v & 3 else None
    if r and (v & 1) == r.thumb:
        return '&' + name(t, v & ~1)
    n = names().get((t, v))
    if (t, v) in vtables():
        return (n or f'vt_{t}_{v:08X}' if t.startswith('ov') else n or f'vt_{v:08X}') + ' (vtable)'
    if v >= m.end:
        return (n or default(t, v)) + ' (bss)'
    b = m.data[v - m.base:v - m.base + 80]
    z = b.find(b'\0')
    if z >= 3 and all(32 <= c < 127 or c in (10, 13, 9) for c in b[:z]):
        return (n or default(t, v)) + ' "' + b[:z].decode().replace('\n', '\\n') + '"'
    ws = ' '.join(f'{m.w(v + 4 * k):X}' for k in range(4) if m.has(v + 4 * k, 4) and not v & 3)
    return (n or default(t, v)) + (f' [{ws}]' if ws else '')


def listing(r, m=None, dis=None):
    """The lines of one function; of our own code when m is a module made of it."""
    ms = rom.modules()
    ours = m is not None
    m, dis = m or ms[r.mod], dis or disassemble(r.mod)
    f = rom.flow(m, r.addr, r.thumb, r.addr + r.size)
    labels = set()
    for a in f['code']:
        x = re.match(r'(?:b|bl|b[a-z]{2})(?:\.w)? 0x([0-9a-f]+)', dis.get(a, ''))
        if x and not dis[a].startswith(('blx ', 'bic')):
            labels.add(int(x.group(1), 16))
    tab = {}
    for tb, (k, base, kind) in f['tables'].items():
        ts = [base + rom.sx(m.h(tb + 2 * i), 16) & ~1 for i in range(k)]
        labels.update(ts)
        tab[tb] = ts
    L = lambda a: f'L{a - r.addr:X}' if r.addr <= a < r.addr + r.size else name(rom.find(a, r.mod), a)  # noqa: E731
    rs = [] if ours else refs().get((r.mod, r.addr), [])
    who = []
    for mm, a, k in rs:
        s = name(mm, a) if k != 'data' else 'data ' + place(mm, a)
        if s not in who:
            who.append(s)
    for (vm, va), fs in vtables().items():
        if not ours and (r.mod, r.addr) in fs:
            who.append(f'vtable {place(vm, va)}+{4 * fs.index((r.mod, r.addr)):X}')
    out = ['from: ' + (', '.join(who[:8]) + (f' and {len(who) - 8} more' if len(who) > 8 else '') if who else 'nothing found')]
    tabs = {a: t for t, ts in tab.items() for a in f['code'] if a < t and t - a <= 4 and a + f['code'][a] in (t, t - 2)}
    for a in sorted(f['code']):
        if a in labels:
            out.append(f'L{a - r.addr:X}:')
        x = dis.get(a, '??')
        if a in f['calls']:
            t, th = f['calls'][a]
            tm = rom.find(t, r.mod)
            x = x.split(' ')[0] + ' ' + (name(tm, t) if tm else f'0x{t:08X}')
        else:
            y = re.match(r'(bl?|b[a-z]{2})(?:\.w)? 0x([0-9a-f]+)', x)
            if y:
                x = y.group(1).replace('bl', 'b.far') + ' ' + L(int(y.group(2), 16)) if y.group(1) == 'bl' else y.group(1) + ' ' + L(int(y.group(2), 16))
            y = re.match(r'(ldr\w*) (\w+), \[pc', x)
            if y:
                p = (a + 4 & ~3) + 4 * (m.h(a) & 0xff) if r.thumb else a + 8 + (m.w(a) & 0xfff) * (1 if m.w(a) >> 23 & 1 else -1)
                if m.has(p, 4):
                    v = m.w(p)
                    z = about(r.mod, v)
                    x = f'{y.group(1)} {y.group(2)}, =0x{v:X}' + (f'  ; {z}' if z else '')
            y = re.match(r'adds (r\d), (r\d), #0x0$', x)
            if y:
                x = f'mov {y.group(1)}, {y.group(2)}'
        out.append(' ' + x.replace('#0x', '0x').replace('#', ''))
        if a in tabs:
            out.append('  table: ' + ' '.join(L(t) for t in tab[tabs[a]]))
    return out


def find_func(text):
    mod, a = rom.place(text)
    r = rom.func(mod, a) or rom.holder(mod, a)
    if not r:
        raise SystemExit(f'no function at {text}')
    return r


_size = None


def for_size(r):
    """does the function lie where the ROM was compiled for size (config/ds/size.csv)?"""
    global _size
    if _size is None:
        _size = [(x['module'], int(x['first'], 16), int(x['last'], 16)) for x in csv.DictReader(open(os.path.join(rom.CONF, 'size.csv')))]
    return any(m == r.mod and a <= r.addr <= b for m, a, b in _size)


def head(r):
    n = names().get((r.mod, r.addr))
    return f'======== {place(r.mod, r.addr)} {n or default(r.mod, r.addr)}  {r.size} bytes{"" if r.thumb else "  ARM"}{"  SIZE" if for_size(r) else ""}'


def main(v):
    if v[:1] == ['list'] and len(v) > 1:
        for x in v[1:]:
            r = find_func(x)
            print(head(r))
            print('\n'.join(listing(r)))
    elif v[:1] == ['xref'] and len(v) == 2:
        mod, a = rom.place(v[1])
        for mm, b, k in refs().get((mod, a), []):
            print(k, name(mm, b) if k != 'data' else place(mm, b))
    elif v[:1] == ['words'] and len(v) == 3:
        mod, a = rom.place(v[1])
        m = rom.modules()[mod]
        for k in range(int(v[2], 0)):
            if m.has(a + 4 * k, 4):
                w = m.w(a + 4 * k)
                print(f'{a + 4 * k:08X} {w:08X} {about(mod, w)}')
    elif v[:1] == ['vtables']:
        for (mod, a), fs in vtables().items():
            u = ', '.join(name(mm, b) for mm, b, k in refs().get((mod, a), []) if k == 'uses')
            print(f'{place(mod, a)} {names().get((mod, a), "")} {len(fs)} entries; set by {u}\n    ' + ' '.join(name(*f) for f in fs))
    else:
        print(rom.__doc__)
        return 2
    return 0
