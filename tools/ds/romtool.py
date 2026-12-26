"""The commands of rom.py."""
import bisect
import collections
import csv
import os

import rom


def prologue(m, a):
    """does something that begins like a function stand here?"""
    if not m.has(a, 2):
        return False
    h = m.h(a)
    return h >> 9 == 0x5A and h >> 8 == 0xB5 or h >> 7 == 0x161


# the start code's table of addresses at 02000B64, read as code, and what that led to
DATA = {('main', 0x2000B64), ('main', 0x2000B70), ('main', 0x20010B4)}

# ARM functions of three or four instructions, reached only by addresses in tables, and a jump at 02003000
ARM = [0x205DAB8, 0x205DAD0, 0x205DAE0, 0x205DAEC, 0x205DAF8, 0x205DB10, 0x205DB1C, 0x205DB28, 0x205DB38, 0x205DB48, 0x205DB58, 0x205DB70]


def discover(never=frozenset()):
    ms = rom.modules()
    starts = {n: {} for n in ms}                     # module -> addr -> (thumb, why)

    def add(mod, a, thumb, why):
        if mod and ms[mod].has(a, 2) and a not in starts[mod] and (mod, a) not in never:
            starts[mod][a] = (thumb, why)
            return True
        if mod and a in starts[mod] and starts[mod][a][0] != thumb and starts[mod][a][1] == 'behind' and why.startswith('call'):
            starts[mod][a] = (thumb, why)                # how it is called says more than how it looks
            done.pop((mod, a), None)
            return True
        return False

    done, todo = {}, []
    add('main', 0x2000800, False, 'entry')
    add('main', 0x2003000, True, 'known')
    for a in ARM:
        add('main', a, False, 'known')
    for n, m in ms.items():
        lo, hi = m.ctors
        for p in range(lo, hi, 4):
            v = m.w(p)
            if v:
                add(n, v & ~1, bool(v & 1), 'ctor')
        if n.startswith('ov') and n != 'ov6':
            add(n, m.base, True, 'first')
    # addresses of code in memory: odd, in the same or the shared module, at a push
    for n, m in ms.items():
        for a, v in rom.pointers(m):
            if v & 1:
                t = rom.find(v & ~1, n)
                if t and ms[t].has(v & ~1, 2) and prologue(ms[t], v & ~1):
                    add(t, v & ~1, True, 'pointer')
    while True:
        new = 0
        for n in ms:
            order = sorted(starts[n])
            for i, a in enumerate(order):
                nxt = order[i + 1] if i + 1 < len(order) else ms[n].end
                if (n, a) in done and done[n, a]['limit'] <= nxt:
                    continue
                f = rom.flow(ms[n], a, starts[n][a][0], nxt)
                f['limit'] = nxt
                done[n, a] = f
                if f['bad']:
                    continue
                for s, (t, th) in f['calls'].items():
                    to = rom.find(t, n)
                    if to and to == n and a < t < f['end'] and t in f['code']:
                        continue
                    new += add(to, t, th, f'call {n}:{s:08X}')
        # what stands right behind a function, when nothing else is known there
        for n in ms:
            order = sorted(starts[n])
            for i, a in enumerate(order):
                f = done.get((n, a))
                if not f or f['bad']:
                    continue
                e = f['end']
                nxt = order[i + 1] if i + 1 < len(order) else ms[n].end
                th = starts[n][a][0]
                while e + 2 <= nxt and ms[n].has(e, 2) and (ms[n].h(e) == 0x46C0 or ms[n].h(e) == 0 and e & 2):
                    e += 2
                e = e + 3 & ~3
                if e + 2 > nxt or not ms[n].has(e, 4) or e in starts[n]:
                    continue
                if e == nxt:
                    continue
                for mode in ((th, not th) if not e & 3 else (th,)):
                    g = rom.flow(ms[n], e, mode, nxt)
                    if not g['bad'] and g['end'] <= nxt and plausible(ms[n], e, mode, g):
                        new += add(n, e, mode, 'behind')
                        break
        if not new:
            break
    return starts, done


def plausible(m, a, thumb, f):
    if thumb:
        h = m.h(a)
        return h != 0 and len(f['code']) >= 1 and all(m.h(x) != 0 for x in list(f['code'])[:4])
    return m.w(a) >> 28 == 14 and all(m.w(x) >> 28 != 15 or m.w(x) >> 25 == 0x7D for x in f['code'])


def files():
    q = os.path.join(rom.CONF, 'files.csv')
    if not os.path.exists(q):
        return []
    return [(r['module'], int(r['start'], 16), r['kind'], r['file']) for r in csv.DictReader(open(q))]


def make_map(check=False):
    # A start that another function's code runs into was a false one: data read as a call.
    never = set(DATA)
    while True:
        starts, done = discover(never)
        n0 = len(never)
        for n in starts:
            order = sorted(starts[n])
            for a, b in zip(order, order[1:]):
                f = done[n, a]
                if f['bad'] == b and starts[n][a][1] != 'behind' and not prologue(rom.modules()[n], b) and len(f['code']) > 3:
                    never.add((n, b))
        if len(never) == n0:
            break
    fs = files()
    out, gaps = [], []
    for n in starts:
        order = sorted(starts[n])
        v = sorted((s, k, f) for mm, s, k, f in fs if mm == n)
        for i, a in enumerate(order):
            f = done[n, a]
            nxt = order[i + 1] if i + 1 < len(order) else None
            end = f['end']
            if nxt and end > nxt:
                end = nxt
            j = bisect.bisect_right([x[0] for x in v], a) - 1
            kind, name = (v[j][1], v[j][2]) if j >= 0 else ('?', '?')
            if kind == 'game' and starts[n][a][1] == 'behind' and starts[n][a][0] and out and out[-1][:2] == (n, order[i - 1]) \
                    and sum(out[-1][1:3]) == a and rom.modules()[n].h(a) >> 7 == 0x160:
                out[-1] = (*out[-1][:2], end - out[-1][1], *out[-1][3:])      # add sp / pop: the end of a function behind its endless loop
                continue
            out.append((n, a, end - a, 'thumb' if starts[n][a][0] else 'arm', kind, name))
            if f['bad']:
                gaps.append(f'{n}:{a:08X} bad flow at {f["bad"]:08X} ({starts[n][a][1]}), next {nxt or 0:08X} ({starts[n][nxt][1] if nxt else ""})')
            if nxt and nxt - end > 3:
                gaps.append(f'{n}:{end:08X}..{nxt:08X} {nxt - end} bytes between functions')
    text = 'module,addr,size,mode,kind,file\n' + ''.join('%s,0x%08X,%d,%s,%s,%s\n' % r for r in out)
    if check:
        same = os.path.exists(rom.FUNCS) and open(rom.FUNCS).read() == text
        print('config/ds/functions.csv is', 'current' if same else 'STALE')
        return 0 if same else 1
    os.makedirs(rom.CONF, exist_ok=True)
    open(rom.FUNCS, 'w').write(text)
    os.makedirs(os.path.join(rom.ROOT, 'build', 'ds'), exist_ok=True)
    open(os.path.join(rom.ROOT, 'build', 'ds', 'gaps.txt'), 'w').write('\n'.join(gaps) + '\n')
    c = collections.Counter()
    for r in out:
        c[r[0], r[4], r[3], 'n'] += 1
        c[r[0], r[4], r[3], 'b'] += r[2]
    for k in sorted({x[:3] for x in c}):
        print('%-5s %-8s %-5s %5d functions %9d B' % (*k, c[(*k, 'n')], c[(*k, 'b')]))
    print(len(gaps), 'gaps, in build/ds/gaps.txt')


def main(v):
    if v[:1] == ['modules']:
        for m in rom.modules().values():
            print(f'{m.name:5s} {m.base:08X}..{m.end:08X} bss to {m.bss_end:08X}')
    elif v[:1] == ['map']:
        return make_map('--check' in v)
    else:
        import listing
        return listing.main(v)
    return 0
