"""states.py: inputs that hold together, for the functions whose input cannot be made up a word at a time.

Each gives a list of states; a state is a list of (kind and width, address or number, value). For these
functions equiv.py runs only the states given here, on both sides, and compares as it always does."""
import math
import random
import struct


def bits(x):
    return struct.unpack('>I', struct.pack('>f', x))[0]


def mem(a, v, w=4):
    """w bytes of memory, as the code reads them"""
    return 0x10 | w, a, v & (1 << 8 * w) - 1


def arg(i, v):
    return 0x24, i, v & 0xffffffff


def res(i, v):
    """what the i-th call returns"""
    return 0x34, i, v & 0xffffffff


def fres(i, v):
    return 0x34, 0x10000 + i, bits(v)


def unit(r):
    v = [r.uniform(-1, 1) for _ in range(3)]
    n = math.sqrt(sum(x * x for x in v))
    return [x / n for x in v]


def huffman_states():
    """Inputs for inflateMakeTables: codes that can exist, as its callers have them after reading the
    packed data. With lengths made up at random it overruns its tables, in the ROM as in ours."""
    rnd = random.Random(1)
    out = []
    for t in range(400):
        count = rnd.choice([1, 2, 5, 19, 30, 32, 60, 120, 200])
        # split a code until it has enough members: complete, and never longer than 15 bits
        ls = [0] if t % 9 else []
        want = min(count, rnd.randint(2, count)) if count > 1 else 1
        while ls and len(ls) < want:
            k = [i for i, x in enumerate(ls) if x < (15 if t % 2 else 7)]
            if not k:
                break
            i = rnd.choice(k) if t % 3 else max(k, key=lambda i: ls[i])
            ls[i] += 1
            ls.append(ls[i])
        if ls == [0]:
            ls = [rnd.randint(1, 15)]           # one code alone: the packed form allows it
        elif t % 7 == 0 and len(ls) > 2:
            ls.pop()                            # an incomplete code
        ls += [0] * (count - len(ls))
        rnd.shuffle(ls)
        at, res, bits = 0x80300100, 0x80310100, 0x80311100
        plain = rnd.choice([0, count, count // 2, 257])
        st = [arg(0, at), arg(1, count), arg(2, plain), arg(3, 0x80320100), mem(0x807F0010, 0x80330100), mem(0x807F0014, res),
              mem(0x807F0018, bits), mem(bits, rnd.randint(1, 9)), mem(0x8012AAD8, rnd.choice([0, 40]))]
        st += [mem(at + 4 * i, x) for i, x in enumerate(ls)]
        out.append(st)
    return out


def net_states():
    """Inputs for nodeFindWay: nets of points whose neighbours exist. Numbers made up at random go past
    its tables of 128."""
    rnd = random.Random(2)
    out = []
    for t in range(500):
        n = rnd.randint(2, 12)
        names = rnd.sample(range(128), n) if t % 4 else list(range(n))
        table = 0x80300100
        start = rnd.choice(names)
        target = 0x100 | rnd.choice(names) if t % 2 else rnd.randint(0, 4)
        st = [mem(0x8011AF04, table), arg(0, start), arg(1, target), arg(2, rnd.choice(names + [255])), arg(3, rnd.randint(0, 3))]
        for k, x in enumerate(names):
            obj, entry, data = (0x80400100 + 0x3000 * k + 0x1000 * j for j in range(3))
            st += [mem(table + 4 * x, obj), mem(obj + 0x3C, entry), mem(obj + 0x64, data), mem(entry + 8, rnd.randint(0, 4), 1), mem(entry + 9, x, 1)]
            for i in range(4):
                there = rnd.random() < 0.7
                st += [mem(entry + 10 + i, rnd.choice(names) if there else 255, 1), mem(data + 4 * i, 0x80500100 if there else 0)]
                st += [mem(data + 16 + 2 * i, rnd.randint(1, 2000 if t % 3 else 5), 2)]
        out.append(st)
    return out


def flare_states():
    """Inputs for flareDraw: a light before or behind a camera, its directions of length 1."""
    r = random.Random(5)
    out = []
    sets = [0x800E29A0, 0x800E29E0, 0x800E2A30, 0]
    for t in range(600):
        d = unit(r)
        z = unit(r) if t % 4 else [-x for x in d]
        if sum(-a * b for a, b in zip(d, z)) < 0 and t % 8:
            z = [-x for x in z]
        obj, entry, level, view = 0x80300000, 0x80301000, 0x80302000, 0x80306000
        st = [arg(0, 0x80303000), arg(1, 0x80303010), arg(2, 0x80303020), arg(3, 0x80304000)]
        st += [mem(0x80303000, 0x80320000), mem(0x80303010, 0x80328000), mem(0x80303020, 0x80330000)]
        st += [mem(0x800E2A80, obj), mem(0x800E2A84, 0), res(1, 0), res(2, view), mem(obj + 0x3C, entry), mem(obj + 0x68, level)]
        st += [mem(0x80127C24, r.choice(sets)), mem(0x80127C28, r.choice(sets)), mem(0x80127C2C, r.choice([0x800E2980, 0]))]
        st += [mem(entry + 0x10, r.getrandbits(32))]
        st += [mem(0x80127C30 + 4 * i, bits(d[i])) for i in range(3)]
        st += [mem(0x8030400C + 4 * i, bits(r.uniform(-3000, 3000))) for i in range(3)]
        st += [mem(view + 4 * i, bits(r.uniform(-1, 1) if i < 8 else z[i - 8] if i < 11 else 0.0)) for i in range(16)]
        out.append(st)
    return out


def splash_states():
    """Inputs for rainSplashes: rain that falls, a racer, and the surfaces under a place, highest first."""
    r = random.Random(6)
    out = []
    for t in range(800):
        racer = 0x80300000
        y = r.uniform(-500, 500)
        st = [arg(0, r.choice([1, 2, 3, 4])), mem(0x800E2C8C, 0x80308000), mem(0x800E2C6C, r.choice([0x10000, 0xF000, 0xC000, 0x4000]))]
        st += [mem(0x800E2C60, r.choice([0x10000, 0xFFFF, 0xE000])), mem(0x800E2C84, r.choice([0, 1, 2, 20]))]
        st += [res(1, racer if t % 16 else 0), mem(racer, r.getrandbits(16), 2), mem(racer + 12, bits(r.uniform(-999, 999)))]
        st += [mem(racer + 16, bits(y)), mem(racer + 20, bits(r.uniform(-999, 999))), res(2, r.randint(-0x2000, 0x2000)), res(3, r.randint(50, 500))]
        st += [fres(4, r.uniform(-1, 1)), fres(5, r.uniform(-1, 1)), res(6, r.randint(-1, 30)), res(7, r.choice([0, 1, 1, 2, 3, 4])), res(8, r.randint(128, 255))]
        heights = sorted((y + r.choice([r.uniform(-300, 300), r.uniform(-50, 50)]) for _ in range(4)), reverse=True)
        for i in range(4):
            st += [mem(LIST + 4 * i, LIST + 0x1000 + 0x10 * i), mem(LIST + 0x1000 + 0x10 * i, bits(heights[i]))]
        full = r.random()
        for i in range(8):
            p = 0x800E2B4C + 28 * i
            st += [mem(p + 6, int(r.random() < full), 2), mem(p + 24, r.randint(0, 255), 2), mem(p + 26, r.randint(128, 255), 2)]
        out.append(st)
    return out


def weather_states():
    """Inputs for weatherStart: the kinds of snow there are; any other number is a row outside its table."""
    r = random.Random(7)
    out = []
    for t in range(600):
        n = r.choice([0, 1, 2, 3, 7])
        st = [arg(0, [0, 1, 2, 5, 0][t % 5]), arg(1, n), arg(2, r.getrandbits(18)), arg(3, r.getrandbits(18)), mem(0x800E2900, 0x80340000)]
        st += [mem(0x80340000, r.choice([16, 32, 64]), 1), mem(0x80340001, r.choice([16, 32, 64]), 1), mem(0x80127C04, r.choice([0, 2, 8, 16]))]
        st += [res(i, 0x80340000 + i * 0x1000) for i in (2, 3, 4, 5, 6 + 7 * n, 7 + 7 * n, 8 + 7 * n)]
        out.append(st)
    return out


def reverb_states():
    """Inputs for reverbLineLevel: lines of points along the axes and a place on or near their last piece.
    On anything else its search for that piece never ends."""
    r = random.Random(3)
    out = []
    for t in range(300):
        n = r.randint(1, 13) if t % 2 else 1
        line = 0x80300100
        p = [[float(r.randint(-400, 400)) for _ in range(3)]]
        for _ in range(n):
            q = [c + r.choice([0, 4 * r.randint(-75, 75)]) for c in p[-1]]
            p.append(list(p[-1]) if r.random() < .1 else q)
        k = r.choice([0., 1., .5, .25])
        at = [p[-2][i] + (p[-1][i] - p[-2][i]) * k for i in range(3)]
        if t % 4 == 1 and n > 1:                                # a bend passed on the way that only looks near
            j = r.randrange(n - 1)
            p[j][0] = at[0]
            p[j][r.choice([1, 2])] += r.choice([-1, 1, 2, -2, 5])
        length = r.choice([100., 700., r.random() * 5000] if t % 2 else [0.])
        st = [arg(0, line)] + [arg(1 + i, bits(at[i])) for i in range(3)]
        st += [mem(line, r.randint(0, 255), 1), mem(line + 184, n, 1), mem(line + 188, bits(length))]
        st += [mem(line + 4 + 12 * i + 4 * j, bits(p[i][j])) for i in range(n + 1) for j in range(3)]
        out.append(st)
    return out


LIST = 0x80310000           # where a call that answers with a list has it, in these states (equiv.c)
def digit_states():
    """Inputs for printDigits: the bases its caller has. Above 36 it reads past its digits, and what lies
    there is another thing in the ROM than in one file of ours."""
    r = random.Random(4)
    out = []
    for t in range(200):
        n = 0 if t < 4 else r.getrandbits(r.choice([4, 16, 32, 33, 64]))
        out.append([arg(0, n >> 32), arg(1, n), arg(2, 0x80300100), arg(3, r.choice([8, 10, 16])), arg(4, t & 1)])
    return out


def hit_states():
    """Inputs for hitListMovePoints: a list that begins with a block, as hitListGather makes it, its triangles,
    and points whose way goes through one of them, ends just behind it, or misses."""
    r = random.Random(7)
    out = []
    for t in range(500):
        block, planes, facets, lst, surf = 0x80301000, 0x80302000, 0x80306000, 0x80307000, 0x80307800
        st = [mem(block + 24, planes)]
        entries, sides, tris, np = [block & 0x7FFFFFFF], [0], [], 0
        for k in range(r.randint(1, 5)):
            n = unit(r) if r.random() < .6 else [0., 1., 0.] if r.random() < .5 else [1., 0., 0.]
            c = [r.uniform(-60, 60) for _ in range(3)]
            u = unit(r)
            d = sum(p * q for p, q in zip(u, n))
            u = [p - d * q for p, q in zip(u, n)]
            m = math.sqrt(sum(p * p for p in u)) or 1.
            u = [p / m for p in u]
            w = [n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]]
            size = r.uniform(10, 80)
            f = facets + 8 * k
            pl = [n + [-sum(p * q for p, q in zip(n, c))]]
            st.append(mem(f, np, 2))
            for e in range(3):
                g = math.cos(e * 2.0944), math.sin(e * 2.0944)
                o = [g[0] * p + g[1] * q for p, q in zip(u, w)]
                v = o + [-sum(p * q for p, q in zip(o, c)) - size]
                turned = r.random() < .5
                pl.append([-x for x in v] if turned else v)
                st.append(mem(f + 2 + 2 * e, np + 1 + e | turned << 15, 2))
            for j, v in enumerate(pl):
                st += [mem(planes + 16 * (np + j) + 4 * i, bits(x)) for i, x in enumerate(v)]
            np += 4
            entries.append(f)
            sides.append(r.choice([1, 2, 4, 9, 17]))
            tris.append((n, c, u, w, size))
        n = 0 if t < 3 else r.randint(1, 4)
        fr, to, rad, top, hits = 0x80308000, 0x80308100, 0x80308200, 0x80308300, 0x80308400
        for i in range(max(n, 1)):
            nn, c, u, w, size = r.choice(tris)
            ball = r.choice([0., 5., 12.])
            a, b = r.uniform(-1.2, 1.2) * size, r.uniform(-1.2, 1.2) * size
            on = [c[j] + (u[j] * a + w[j] * b) * r.choice([.2, .5, 1.]) for j in range(3)]
            way = r.choice([(20, -10), (3, -2), (1, 30), (-1, -2), (-2, -ball - 1), (40, -60)])
            st += [mem(fr + 12 * i + 4 * j, bits(on[j] + nn[j] * (ball + way[0]) + r.uniform(-1, 1))) for j in range(3)]
            st += [mem(to + 12 * i + 4 * j, bits(on[j] + nn[j] * (ball + way[1]))) for j in range(3)]
            st += [mem(rad + 4 * i, bits(ball)), mem(top + i, r.choice([-1, 0, 3, 20]), 1)]
        st += [mem(lst + 4 * i, x) for i, x in enumerate(entries)] + [mem(surf + i, x, 1) for i, x in enumerate(sides)]
        st += [mem(HIT_LIST, lst), mem(HIT_SURFACES, surf), mem(HIT_COUNT, 0 if t < 3 else len(entries)), mem(HIT_MODE, r.choice([0, 0, 1, 2]))]
        st += [mem(hits, 0), arg(0, fr), arg(1, to), arg(2, rad), arg(3, top), arg(4, max(n, 1)), arg(5, hits)]
        out.append(st)
    return out


HIT_LIST, HIT_SURFACES, HIT_COUNT, HIT_MODE = 0x8011D370, 0x8011D374, 0x8011D378, 0x8011B0F4
GIVEN = {0x800C6274: huffman_states, 0x8001CD28: net_states, 0x800ACA20: flare_states, 0x800AD658: splash_states, 0x800AB4A8: weather_states,
         0x80009D6C: reverb_states, 0x800B4940: digit_states, 0x80031600: hit_states}
