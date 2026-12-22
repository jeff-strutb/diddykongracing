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


def code(a, w):
    """an instruction of a function that is called, never of the one under test: both sides call the same"""
    return 0x54, a, w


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


STATUS = 0x807F8000         # what the status register holds at the start, for functions that use it (equiv.py)
PLUGGED = 0x807F8004        # the bits osContInit and osPfsIsPlug answer with, one for each controller
RACER_COUNT, RACERS, BY_PLACE = 0x8011AEF0, 0x8011AEE4, 0x8011AEE8


class State:
    """A state put together in the order the function asks: ask() is what its next call returns."""

    def __init__(self):
        self.st, self.n = [], 0

    def ask(self, v=0):
        self.n += 1
        self.st.append(res(self.n, v))
        return v

    def askf(self, x):
        self.n += 1
        self.st.append(fres(self.n, x))
        return x

    def put(self, a, w, *vs):
        self.st += [mem(a + w * i, v, w) for i, v in enumerate(vs)]

    def putf(self, a, *xs):
        self.st += [mem(a + 4 * i, bits(x)) for i, x in enumerate(xs)]


def single(x):
    return struct.unpack('>f', struct.pack('>f', x))[0]


def length(*v):
    return single(math.sqrt(sum(x * x for x in v)))


def turn(x, z):
    """the angle mathAtan2 gives, near enough"""
    return int(math.atan2(x, z) * 0x8000 / math.pi) & 0xffff


def objects(i):
    """where the i-th object of a state lies: itself, its data, its entry of the map, how it touches others"""
    return tuple(0x80400000 + 0x4000 * i + 0x1000 * j for j in range(4))


def places_states():
    """Inputs for raceUpdatePlaces: races and battles with two to eight racers, in all their stages. The
    places, laps and ways agree with each other and the same question always gets the same answer."""
    r = random.Random(11)
    out = []
    for t in range(1500):
        s = State()
        header, state, flags, balloons = 0x80300000, 0x80301000, 0x80302000, 0x80303000
        battle = t % 5 < 2
        two = r.random() < .4                                   # the adventure for two
        n = 4 if battle else r.choice([2, 4, 6, 8, 8])
        players = 2 if two else r.randint(1, min(4, n))
        kind = r.choice([64, 64, 64, 65, 66, 66]) if battle else r.choice([0, 0, 0, 3, 8])
        laps, following = 3, 1
        tracks = 0 if two else int(r.random() < .3)
        s.ask(header)
        s.ask(state)
        world, level = r.choice([0, 1, 1, 2, 5]), r.randint(0, 30)
        won, amulet = r.choice([0, 1, 2, 2, 3, 6]), r.randint(0, 4)
        shared = [r.randint(1, 9), r.randint(1, 9)]
        s.put(header + 75, 1, laps, kind)
        s.put(state, 4, balloons, flags)
        s.put(state + 72, 1, world, level, players)
        s.put(state + 22, 1, amulet)
        s.put(balloons, 2, shared[0])
        if world:
            s.put(balloons + 2 * world, 2, shared[1])
        s.put(flags + 4 * level, 4, won)
        s.put(RACERS, 4, 0x80310000)
        s.put(BY_PLACE, 4, 0x80310100)
        s.put(RACER_COUNT, 4, n)
        s.put(0x800DC73C, 1, r.randint(0, 1))                   # gSharedTurn
        over = r.choice([0] * 9 + [1])
        s.put(0x8011ADB4, 4, over)                              # gRaceOver
        who = [i if i < players else -1 for i in range(n)]
        done, place = [0] * n, [0] * n
        order = list(range(n))
        r.shuffle(order)
        for i in range(n):
            obj, racer, _, touch = objects(i)
            s.put(0x80310000 + 4 * i, 4, obj)
            s.put(obj + 100, 4, racer)
            s.put(racer, 2, who[i])
            s.put(racer + 2, 1, i)
        if battle:
            # those already out have places from the last upwards
            out_now = r.choice([0, 0, 1, 1, 2, 3])
            for i in order[:r.choice([0, 0, 1, 2])]:
                done[i], place[i] = 1, 5 - following if kind == 64 else following
                following += 1
            health = [0 if done[i] else r.randint(1, 10) for i in range(n)]
            for i in order[2:2 + out_now]:
                health[i] = 0
            won_eggs = [r.randint(0, 2) for _ in range(n)]
            if kind != 64 and r.random() < .7:
                i = r.choice([0, 0, 1, 2, 3])
                done[i], won_eggs[i] = 1, 3                     # its own update set it; the place comes here
                place[i] = place[i] if place[i] else 0
            s.put(0x8011ADC0, 4, following)
            nest, held = [r.randint(0, 1) for _ in range(n)], [r.choice([0, 0x80320000]) for _ in range(n)]
            for i in range(n):
                obj, racer, _, touch = objects(i)
                s.put(obj + 76, 4, touch)
                s.put(obj + 6, 2, r.choice([0, 0x4000, 0x100]))
                s.put(racer + 389, 1, health[i])
                s.put(racer + 472, 1, done[i])
                s.put(racer + 428, 2, place[i])
                s.put(racer + 403, 1, won_eggs[i])
                s.put(racer + 463, 1, nest[i])
                s.put(racer + 324, 4, held[i])
            if kind == 66:
                s.ask()                                         # racerAiCountEggs
            if not over:
                for i in range(n):
                    if kind == 64 and health[i] <= 0 and not done[i]:
                        s.ask()                                 # vehicleSoundFree
                        done[i], place[i] = 1, 5 - following
                        following += 1
                    if done[i] and place[i] == 0:
                        place[i] = following
                        following += 1
                out_players = sum(done[:players])
                if kind != 64 and sum(done) or players == 1 == out_players or players >= 2 and out_players >= players or sum(done) >= 3:
                    score = [10 - health[i] if kind == 64 else won_eggs[i] * (3 if kind == 66 else 1) for i in range(n)]
                    if kind == 66:
                        score = [x + (2 if nest[i] else 1 if held[i] else 0) for i, x in enumerate(score)]
                    score = [max(0, min(10, x)) for x in score]
                    while not all(done):
                        i = max((x, i) for i, x in enumerate(score) if not done[i])[1]
                        done[i], place[i] = 1, 5 - following if kind == 64 else following
                        following += 1
                    new = 0
                    s.ask(tracks)
                    if not tracks and (place[0] == 1 or s.ask(int(two)) and place[1] == 1) and not won & 2:
                        new = min(amulet + 1, 4)
                    s.ask()                                     # musicPlay
                    s.ask(int(two))
                    if not new:
                        s.ask(int(two))
        else:
            boss, challenge = int(r.random() < .15), int(r.random() < .15)
            trial = int(r.random() < .2)
            # who is ahead has passed more checkpoints; those who finished did so in this order
            stage = r.choice([0, 1, 2, 2, 3, 3, 4])             # early; one arrives; players or most of all are there
            fin = {0: 0, 1: r.randint(0, 1), 2: r.randint(0, n - 1), 3: n - 2, 4: n - 1}[stage]
            if stage == 2 and r.random() < .6:                  # all the players are there
                order.sort(key=lambda i: who[i] == -1)
                fin = players - 1 if r.random() < .5 else players
            now = r.choice([0, 1, 1]) if fin < n else 0         # and this one crosses the line in this frame
            passed, way, lap = [0] * n, [0] * n, [0] * n
            at = 90
            for k, i in enumerate(order):
                at -= r.choice([0, 1, 1, 7])
                passed[i], way[i] = at, r.choice([5, 5, 40, 300])
                lap[i] = 3 if k < fin + now else r.randint(0, 2)
                if k < fin:
                    done[i], place[i], following = 1, following, following + 1
            s.put(0x8011ADC0, 4, following)
            s.put(0x8011AD3C, 1, boss)                          # gBossRace
            s.put(0x8011AEF5, 1, trial, challenge)              # gTimeTrial, gChallenge
            by_way = []
            for i in range(n):
                _, racer, _, _ = objects(i)
                rank = 1
                for j in range(n):
                    if j != i:
                        if not done[i] and done[j] or passed[i] < passed[j]:
                            rank += 1
                        elif passed[i] == passed[j]:
                            rank += (way[j] < way[i]) + (way[i] == way[j] and i < j)
                by_way.append(rank)
                s.put(racer + 400, 2, passed[i])
                s.put(racer + 403, 1, lap[i])
                s.put(racer + 424, 2, way[i], rank if r.random() < .7 else r.randint(1, n), place[i], r.randint(1, n), r.randint(0, 2))
                s.put(racer + 470, 1, r.choice([0, 0, 1, 2, 4]))
                s.put(racer + 472, 1, done[i])
            for i in range(n):
                if lap[i] >= laps and not done[i] and s.ask(r.choice([0, 0, 0, 0, 1, 4])) != 4:     # gameGetMode
                    done[i], place[i] = 1, following
                    if following == 1 and who[i] == -1:
                        s.ask()                                 # soundPlay
                    following += 1
            spots = [None] * n
            for i in range(n):
                spots[(place[i] if done[i] else by_way[i]) - 1] = i
            for i in range(n):
                if i not in spots:
                    s.ask()                                     # testPrint
                    if None in spots:
                        spots[spots.index(None)] = i
            for i in range(4):
                s.ask(r.choice([0, 0, 0x8000]))                 # joypadNew
            there = sum(done[:players])
            trophy = 0 if boss else int(r.random() < .2)
            if challenge and there or boss and sum(done) or over:
                pass
            else:
                first = spots[0] if spots[0] is not None else 0
                mark = int(who[first] != -1 and not trial and not won & 2)
                s.ask(int(two))
                early = bool(two and there > 0 and not s.ask(trophy) and s.ask(mark))
                if there == players or players >= 2 and sum(done) >= n - 1 or early:
                    if there != players:
                        for i in spots:
                            if i is not None and not done[i] and who[i] >= 0:
                                s.ask()
                                s.ask(0x80330000 + 0x100 * who[i])      # cameraGetPlayer
                    s.ask(int(two))
                    if players != 1:
                        s.ask(int(two))
                    wins = 0
                    if (players == 1 or two) and who[first] != -1 and not s.ask(tracks) and not s.ask(trophy):
                        wins = 1
                    win = bool(early or wins and s.ask(mark))
                    boot = r.choice([0x6C07] * 7 + [0x6C08])    # the word of the cartridge it looks at
                    s.put(0xB0000574, 4, r.getrandbits(16) << 16 | boot)
                    if boot != 0x6C07 or not win:
                        s.ask(int(two))
                        swap = two and spots.index(1) < spots.index(0) if None not in spots and not trial else 0
                        if swap:
                            s.ask()                             # racersSwap
                    s.ask()                                     # postRaceInit or finishStart
                    s.ask(players)
        out.append(s.st)
    return out


def racer_on(s, i, x, y, z, who, number):
    """an object that is a racer"""
    obj, racer, entry, touch = objects(i)
    s.put(obj + 60, 4, entry)
    s.put(obj + 72, 2, 1)
    s.put(obj + 76, 4, touch)
    s.put(obj + 100, 4, racer)
    s.putf(obj + 12, x, y, z)
    s.put(racer, 2, who)
    s.put(racer + 2, 1, number)
    return obj, racer


def plan_states():
    """Inputs for racerAiPlan: a computer's racer among two to eight, in a race, a trophy race, against a
    boss or in a challenge, before the start and after it."""
    import rom
    kinds = rom.rom().bytes(0x800DCD90, 16)                     # gAiWeaponKinds
    r = random.Random(12)
    out = []
    for t in range(1600):
        s = State()
        mode = r.choice(['race', 'race', 'race', 'trophy', 'boss', 'boss', 'challenge'])
        n = 2 if mode == 'boss' else 4 if mode == 'challenge' else r.choice([2, 4, 6, 8, 8, 8])
        players = 1 if mode == 'boss' or n == 2 else r.randint(0 if t % 20 == 0 else 1, min(4, n - 1))
        who = list(range(players)) + [-1] * (n - players)
        r.shuffle(who)
        rank = r.choice([k for k in range(n) if who[k] == -1])
        table, header, tuning, hates, brave, speeds, weapons = (0x80300000 + 0x1000 * k for k in range(7))
        boss, trophy = r.randint(1, 5) if mode == 'boss' else 0, int(mode == 'trophy')
        challenge = r.randint(1, 3) if mode == 'challenge' else 0
        countdown = r.choice([0, 0, 0, 0, 0, 100, 60])
        opening = r.choice([0., 0., 0., 40.]) if not countdown else r.choice([0., 120., 290., 300.])
        s.put(RACER_COUNT, 4, n)
        s.put(BY_PLACE, 4, table)
        s.put(0x8011D540, 4, countdown)
        s.putf(0x8011D544, opening)
        s.put(0x8011D528, 4, r.choice([0, 0x8000]))
        levels, lanes = [r.randint(0, 9) for _ in range(n)], [r.randint(0, 3) for _ in range(n)]
        for k in range(n):
            obj, racer = racer_on(s, k, r.uniform(-900, 900), r.uniform(-50, 50), r.uniform(-900, 900), who[k], k)
            s.put(table + 4 * k, 4, obj)
            s.put(racer + 3, 1, levels[k])
            if k != rank:
                s.put(racer + 457, 1, r.choice([0, 0, 4, 5]), lanes[k])
                s.put(racer + 442, 2, r.randint(-90, 90))
        me = objects(rank)[1]
        lane = lanes[rank - 1] if rank and r.random() < .5 else r.choice([0, 1, 2, 3, 3])
        last = r.choice([rank, rank, rank + 1, rank - 1, rank + 2]) % 8
        step = r.choice([1, 2, 3])
        wait, flags = r.choice([0, 0, 0, 1, 2, 50, 300]), r.randint(0, 7)
        kind, uses, level = r.randint(0, 4), r.randint(0, 3), r.choice([0, 0, 1, 2, 3])
        full, boost, vehicle = r.choice([0, 0, 1]), r.choice([0, 0, 20]), r.choice([0, 1, 2, 4]) if not boss else r.randint(5, 9)
        s.put(me + 426, 2, rank + 1)
        s.put(me + 430, 2, rank + 1)
        s.put(me + 442, 2, r.choice([0, 30, 70, -70]), r.choice([0, 20, 60, -60]))
        s.put(me + 454, 2, wait)
        s.put(me + 457, 1, r.choice([0, 0, 4, 5]), lane)
        s.put(me + 370, 1, kind, uses, level)
        s.put(me + 513, 1, full)
        s.put(me + 521, 1, flags)
        s.put(me + 523, 1, last)
        s.put(me + 467, 1, boost)
        s.put(me + 470, 1, vehicle)
        s.put(me + 472, 1, int(r.random() < .2))
        s.put(me + 532, 1, r.choice([0, 0, 0, 30]))
        s.putf(me + 44, r.choice([0., -.2, -5., -13., -20.]))
        s.st += [arg(0, objects(rank)[0]), arg(1, me), arg(2, step)]
        row = [r.randint(0, 11) for _ in range(15)]
        s.put(weapons, 1, *row)
        s.put(tuning + 8, 1, *(r.randint(0, 100) for _ in range(14)))
        slow, fast = r.uniform(0, 12), r.uniform(12, 25)
        s.putf(tuning, slow, fast)
        s.putf(speeds, *(r.uniform(5, 25) for _ in range(6)))
        s.put(0x8011D5B8, 2, r.choice([0, 1, 300, 730, 900]))   # gBossRushTime
        s.ask(hates)
        s.ask(brave)
        s.ask(header)
        s.ask(tuning)
        if not s.ask(int(r.random() < .04)):                    # finishGetTimer
            s.ask(boss)
            ahead, back = who[rank - 1] if rank else None, who[rank + 1] if rank + 1 < n else None
            if countdown == 0 and vehicle != 4:
                if last < rank and ahead != -1:
                    s.ask(), s.ask()                            # the two voices
                if rank < last and back not in (None, -1):
                    s.ask(), s.ask()
            if ahead is not None:
                s.askf(r.choice([50., 90., 150., 600., 900.]))
            if back is not None:
                s.askf(r.choice([90., 150., 300., -100., -3000.]))
            computers, leading = who.count(-1), who[:rank].count(-1)
            front = min([k for k in range(n) if who[k] != -1] or [0])
            if computers < 7:
                if not s.ask(trophy) and not s.ask(boss) and not s.ask(challenge):
                    if countdown == 100:
                        s.ask(r.randint(0, 2))
                else:
                    s.ask(trophy)
            else:
                s.ask(trophy)
            s.ask(weapons)
            weapon = kinds[row[kind * 3 + level] if level < 3 else kind]
            yes = lambda: s.ask(r.randint(0, 1))
            if flags & 1:
                if full == 0:
                    if level == 0:
                        yes()
                    if front == 0 and leading < 3:
                        yes()
                if boost == 0 and weapon == 4:
                    yes()
                if uses and weapon in (1, 2) and (ahead if weapon == 1 else back) != -1:
                    if yes() and front < 2:
                        wait = 1000
                elif uses and weapon in (1, 2) and front < 4:
                    wait = 1000
            if boost and not flags & 2:
                yes()
            if (wait == 1000 or max(wait - step, 0) if wait > 0 else 0) == 0 and opening == 0:
                yes()
            if countdown == 0:
                s.askf(single(math.sqrt((fast * .025 + .561) / .004)))
                s.askf(single(math.sqrt((slow * .025 + .561) / .004)))
            s.ask(challenge)
            s.ask(speeds)
        out.append(s.st)
    return out


HUNTERS, FLOORS, PROGRESS = 0x8011D58C, 0x8011D5B4, 0x8011D588


def battle_states():
    """Inputs for racerAiBattle: four racers and eight nodes on the floors of an arena."""
    r = random.Random(13)
    out = []
    for t in range(1800):
        s = State()
        header, table = 0x80300000, 0x80301000
        bananas = r.random() < .5
        players = r.randint(1, 3)
        mine = r.randint(players, 3)
        n = 4 if t % 50 else 2
        s.put(RACER_COUNT, 4, n)
        s.put(RACERS, 4, table)
        s.put(0x8011D540, 4, r.choice([0, 0, 0, 0, 60]))
        s.put(header + 76, 1, 65 if bananas else 64)
        s.put(header + 42, 1, *(r.randint(0, 100) for _ in range(7)))
        ids = r.sample(range(1, 100), 8)
        nodes, spot, level = {}, {}, {}
        for k, x in enumerate(ids):
            obj, _, entry, _ = objects(4 + k)
            nodes[x], spot[x], level[x] = obj, [r.uniform(-900, 900) for _ in range(3)], r.randint(0, 2)
        to, before, then = r.sample(ids, 3)
        state = r.choice([0, 1, 1, 2, 3, 4, 4, 5, 6, 7])
        before = 255 if state == 0 or r.random() < .4 else before
        level[to] = level[before] if before != 255 and r.random() < .7 else level[to]
        have = state != 0 or r.random() < .3
        far = r.choice([0., 20., 40., 120., 200., 290., 310., 500., 900.])
        way = unit(r)
        flat = math.hypot(way[0], way[2]) or 1.
        me = [spot[to][0] - way[0] / flat * far, r.uniform(-50, 50), spot[to][2] - way[2] / flat * far]
        me = [single(v) for v in me]
        for x in ids:
            k = ids.index(x)
            obj, _, entry, _ = objects(4 + k)
            s.put(obj + 60, 4, entry)
            s.putf(obj + 12, *spot[x])
            s.put(entry + 9, 1, x)
            s.put(entry + 14, 1, level[x])
        s.put(FLOORS, 1, *(r.choice([0, 0, 1]) for _ in range(4)))
        hunted = [r.choice([0, 0, 0, r.randint(1, 4)]) for _ in range(4)]
        s.put(HUNTERS, 1, *hunted)
        pos, goal, health, where = [], [], [], []
        for i in range(4):
            off = r.choice([30., 300., 700., 2000.])
            a = r.uniform(0, 2 * math.pi)
            pos.append(me if i == mine else [single(me[0] + off * math.sin(a)), single(me[1]), single(me[2] + off * math.cos(a))])
            goal.append(to if i == mine else r.choice(ids))
            health.append(r.choice([0, 1, 2, 3, 8, 10, 20]))
            where.append(r.randint(0, 1))
            obj, racer = racer_on(s, i, *pos[i], i if i < players else -1, i)
            s.put(table + 4 * i, 4, obj)
            s.put(racer + 389, 1, health[i])
            if i != mine:
                s.put(racer + 340, 4, nodes[goal[i]])
                s.put(racer + 530, 1, where[i])
        obj, racer, _, _ = objects(mine)
        dx, dz = single(spot[to][0]) - me[0], single(spot[to][2]) - me[2]
        ahead = turn(dx, dz) - 0x8000
        other = r.choice([i for i in range(4) if i != mine])
        aim = turn(me[0] - pos[other][0], me[2] - pos[other][2])
        s.put(obj, 2, (aim if r.random() < .7 else r.getrandbits(16)) + r.choice([0, 0x300, -0x300, 0xC00]))
        s.put(racer + 416, 2, ahead + r.choice([0, 0x100, -0x100, 0x2000, -0x2000, 0x8000, r.getrandbits(16)]))
        uses, wait, after = r.choice([0, 0, 1, 3]), r.choice([0, 1, 2, 300]), None if r.random() < .5 else then
        prey = r.choice([i for i in range(4) if i != mine])
        s.put(racer + 340, 4, nodes[to] if have else 0, nodes[after] if after else 0)
        s.put(racer + 370, 1, r.choice([0, 2]), uses, r.randint(0, 2))
        s.put(racer + 454, 2, wait)
        s.put(racer + 461, 1, state, before, prey)
        s.putf(racer + 44, r.choice([0., -.5, -2., -6., -12.]))
        step = r.choice([1, 2, 3])
        s.st += [arg(0, obj), arg(1, racer), arg(2, step)]
        yes = lambda: s.ask(r.randint(0, 1))
        s.ask(header)
        if state == 0:
            to = s.ask(to if r.random() < .8 else 255)
            if to != 255:
                s.ask(nodes[to])
                state, before, have = 1, 255, True
                dx, dz = single(spot[to][0]) - me[0], single(spot[to][2]) - me[2]
        far = length(dx, dz) if have else 0.
        if have:
            s.askf(far)
        floor = s.ask(level[to] if to != 255 and r.random() < .7 else r.randint(0, 2))      # nodeZoneAt
        if state in (2, 4, 5):
            wait = max(wait - step, 0) if wait > 0 else 0
        if state == 1:
            s.ask(r.randint(0, 9))
            if uses == 0:
                if not yes() and not (yes() and bananas and health[mine] >= 2):
                    yes()
            elif not (yes() and bananas and health[mine] >= 2) and yes():
                down = yes()
                yes()                                           # the healthiest or the weakest
                for i in range(4):
                    target = 3 - i if down else i
                    if not hunted[target] and target != mine:
                        s.ask(objects(target)[0])
                if yes() and s.ask(r.choice([0, 0, 1])) == 0:   # cameraGetLayout
                    s.ask(objects(target)[0])
        elif state in (2, 3, 4, 5, 7):
            if state in (2, 5) and wait == 0 or state == 4 and (uses == 0 or wait == 0) or state == 5 and hunted[mine] == 0 or state == 7 and health[mine] == 0:
                state = 1
            if before != 255:
                s.ask(nodes[before])
                low, high = sorted([level[to], level[before]])
                if not low <= floor <= high:
                    state = 6
            if after:
                s.askf(length(single(spot[after][0]) - single(spot[to][0]), single(spot[after][2]) - single(spot[to][2])))
            elif far < 300:
                if state == 4:
                    s.ask(objects(prey)[0])
                    if prey < players:
                        s.ask(r.choice(ids))                    # the node next to the player
                x = s.ask(r.choice(ids + [255, 255]))
                if x != 255 or before != 255:
                    s.ask(nodes[x if x != 255 else before])
        elif state == 6:
            x = s.ask(r.choice(ids + [255, 255]))
            if x != 255:
                s.ask(nodes[x])
        for i in range(4):
            if i != mine:
                s.ask(objects(i)[0])
                # the distance is asked for only on the same floor: the answer waits at each number it can have
                s.st.append(fres(s.n + 1, length(me[0] - pos[i][0], me[2] - pos[i][2])))
                if i < players:
                    s.st = [x for x in s.st if x[1] != FLOORS + i]
                    s.put(FLOORS + i, 1, where[i])
                if floor_of(s, mine) == (where[i] if i < players else floor_of(s, i)):
                    s.n += 1
        out.append(s.st)
    return out


def floor_of(s, i):
    return next(v for k, a, v in s.st if a == FLOORS + i and k == 0x11)


def egg_states():
    """Inputs for racerAiEggs: four racers, eggs, nests, the place of the eggs and balloons."""
    r = random.Random(14)
    out = []
    while len(out) < 1800:
        s = State()
        header, table, things = 0x80300000, 0x80301000, 0x80302000
        players = r.randint(1, 3)
        mine = r.randint(players, 3)
        s.put(RACER_COUNT, 4, 4 if len(out) % 50 else 2)
        s.put(RACERS, 4, table)
        s.put(header + 42, 1, *(r.randint(0, 100) for _ in range(7)))
        me = [single(r.uniform(-500, 500)) for _ in range(3)]
        spread = r.choice([30., 80., 250., 1500.])
        pos, holds = [], [r.choice([0, 0, 1]) for _ in range(4)]
        nests, laps = [r.choice([0, 0, 1]) for _ in range(4)], [r.randint(0, 2) for _ in range(4)]
        s.put(PROGRESS, 1, *(laps[i] | (0x40 if nests[i] else 0) | (0x80 if holds[i] else 0) for i in range(4)))
        for i in range(4):
            pos.append(me if i == mine else [single(v + r.uniform(-spread, spread)) for v in me])
            obj, racer = racer_on(s, i, *pos[i], i if i < players else -1, i)
            s.put(table + 4 * i, 4, obj)
        # the things on the map: (behaviour, kind or state, owner or nest)
        what = [(92, 0, 0)] * int(r.random() < .9) + [(92, 2, i) for i in range(4) if r.random() < .95]
        what += [(17, 0, 0)] * r.randint(0, 2) + [(45, 0, 0)] * r.randint(0, 2) + [(45, 3, i) for i in range(4) if nests[i]] + [(45, 1, 0), (1, 0, 0)]
        r.shuffle(what)
        first = r.choice([0, 0, 2])
        lots = []
        for k, (behavior, a, b) in enumerate(what):
            obj, data, entry, _ = objects(4 + k)
            at = [single(v + r.uniform(-spread, spread)) for v in me]
            hidden = 0x8000 if r.random() < .08 else 0
            lots.append((obj, behavior, a, b, at, hidden))
            s.put(things + 4 * k, 4, obj)
            s.putf(obj + 12, *at)
            s.put(obj + 6, 2, hidden)
            s.put(obj + 60, 4, entry)
            s.put(obj + 72, 2, behavior)
            s.put(obj + 100, 4, data)
            if behavior == 92:
                s.put(entry + 8, 1, a, b)
            elif behavior == 45:
                s.put(data + 10, 1, b, a)
        s.put(0x8011AE58, 4, things, len(what), first)
        obj, racer, _, touch = objects(mine)
        down, wait, step = r.choice([0, 0, 1]), r.choice([0, 30, 59, 60]), r.choice([1, 2, 3])
        state = r.choice([0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8])
        last = r.choice([0, 0, 3, 4, 0x80, 0x80, 0x80, 0x40 | r.randint(0, 3)]) if state == 0 else 0
        uses, over = r.choice([0, 1, 3]), int(r.random() < .1)
        going = r.choice(lots) if r.random() < .9 else None
        s.put(racer + 482, 1, down)
        s.put(racer + 454, 2, wait)
        s.put(racer + 460, 1, r.choice([0, 0, 50, 110, -40, -1]), state, last)
        s.put(racer + 371, 1, uses)
        s.put(racer + 472, 1, over)
        s.put(racer + 324, 4, 0x80330000 if holds[mine] else 0)
        s.put(racer + 340, 4, going[0] if going else 0)
        s.put(touch + 18, 1, r.randint(1, 3))
        s.st += [arg(0, obj), arg(1, racer), arg(2, step)]
        s.ask(header)
        if down and wait + step > 60:
            state, last = 0, 3
        rounds = 0
        while state == 0 and rounds < 8:
            rounds += 1
            victim, target = -1, None
            score = [3 * laps[i] + (2 if nests[i] else 1 if holds[i] else 0) for i in range(4)]
            leader = max(range(4), key=lambda i: (score[i], i)) if max(score) else 0
            if last & 0x40:
                victim, state, last = last & 15, 8, 0
            if last & 0x80:
                rob = s.ask(r.randint(0, 1))
                if not rob and s.ask(r.randint(0, 1)) and s.ask(r.choice([0, 0, 1])) == 0:      # cameraGetLayout
                    leader = 0
                if rob:
                    victim = max([victim] + [i for i in range(4) if nests[i] and i != mine])
                    state = state if victim == -1 else 7
                if not rob or victim == -1:
                    state = 6 if uses else 5
                    victim = victim if not uses else leader if leader != mine else mine + 1 & 3
                last = 0
            state = last or (2 if holds[mine] else state) or 1
            state, last = 3 if over else state, 0
            behavior, kind = {1: (45, 0), 2: (92, 0), 3: (92, 2), 7: (92, 2), 4: (92, 2), 5: (17, 0), 6: (1, 0), 8: (45, 1)}[state]
            victim = mine if state == 4 else victim
            if behavior != 1:
                nearest = 1000000.
                for o, b, x, y, at, hidden in lots:
                    fits = b == 17 or b == 92 and x == kind and victim in (-1, y) or b == 45 and (x == 0 if kind == 0 else x == 3 and y == victim)
                    if b == behavior and not hidden and fits:
                        d = s.askf(length(*(single(p - q) for p, q in zip(at, me))))
                        if d < nearest:
                            nearest, target = d, (o, b, x, y, at)
            elif victim != -1:
                s.ask(objects(victim)[0])
                target = (objects(victim)[0], 1, 0, 0, pos[victim])
            going = target
            if not target:
                state, last = 0, 0x80
        if rounds == 8 and state == 0:
            continue                                            # too long without anything to go to
        if going:
            d = [single(p - q) for p, q in zip(going[4], me)]
            s.put(racer + 416, 2, turn(d[0], d[2]) - 0x8000 + r.choice([0, 0x300, -0x300, 0x1000, r.getrandbits(16)]))
            if s.askf(length(*d)) > 0:
                s.askf(length(d[0], d[2]))
        out.append(s.st)
    return out


def format_states():
    """Inputs for printFormatList: formats of one to three values with every flag, width, precision and size
    it knows, and lists of values of the sizes the format says."""
    r = random.Random(15)
    out = []
    for t in range(2500):
        text, args, st = '', [], []

        def word(v):
            args.append(v & 0xffffffff)

        def pair(hi, lo):
            args.extend([0] * ((base + 4 * len(args)) // 4 % 2) + [hi, lo])

        base = 0x80310000 + r.choice([0, 4])
        for k in range(r.choice([1, 1, 2, 3])):
            text += r.choice(['', '', 'a', 'to ', '%%', ': '])
            c = r.choice('dduuixXoocsspnfffeeeEgq')
            c = 'k' if c == 'q' and t % 9 == 0 else 'd' if c == 'q' else c      # a letter it does not know
            text += '%' + ''.join(r.sample(' +-#0', r.choice([0, 0, 1, 1, 2, 3])))
            wide = r.choice([None, None, 1, 8, 12, 25, '*', '*'])
            if wide == '*':
                word(r.choice([0, 3, 14, 30, -9, -20]))
            text += str(wide or '')
            prec = r.choice([None, None, 0, 1, 2, 4, 6, 11, '*', ''])
            if prec is not None:
                text += '.' + str(prec)
            if prec == '*':
                word(r.choice([0, 2, 5, 9, -1, -4]))
            size = r.choice(['', '', '', 'h', 'l', 'll', 'L', 'Z', 'q'] if c not in 'feEcsp' else ['', '', '', 'h'] if c in 'feE' else [''])
            text += size + c
            if c in 'diuxXon':
                if c == 'n':
                    word(0x80330000 + 16 * k)
                elif size in ('ll', 'L', 'q'):
                    v = r.choice([0, 1, -1, 1000, r.getrandbits(64), r.getrandbits(40), -r.getrandbits(40)]) & (1 << 64) - 1
                    pair(v >> 32, v & 0xffffffff)
                else:
                    word(r.choice([0, 0, 1, -1, 7, 100, 0x8000, -40000, r.getrandbits(32), r.getrandbits(12)]))
            elif c == 'c':
                word(r.randint(32, 126))
            elif c == 'p':
                word(r.choice([0, 0x80123450, 0x40]))
            elif c == 's':
                at = 0x80320000 + 64 * k
                word(r.choice([at, at, 0]))
                st += [mem(at + i, ord(x), 1) for i, x in enumerate('racers ready'[:r.randint(0, 12)] + '\0')]
            elif c in 'feE':
                v = r.choice([0., -0., 1., -1., .5, 9.9999999, 99.5, 1234.5678, -r.uniform(0, 1000), r.uniform(0, 1), r.uniform(0, 1e6), r.uniform(-1e-5, 1e-5)])
                if c != 'f' and size != 'h' and r.random() < .3:
                    v = r.uniform(1, 10) * 10. ** r.choice([-120, -101, -99, 99, 101, 130])
                if size == 'h':
                    word(bits(v))
                else:
                    pair(*struct.unpack('>II', struct.pack('>d', v)))
        text += r.choice(['', '', '.', ' end'])
        st += [arg(0, 0x80340000), arg(1, 0x80300000), arg(2, base), mem(0x800E2EF0, t % 3 == 0)]        # gPrintMarkNumbers
        st += [mem(0x80300000 + i, ord(x), 1) for i, x in enumerate(text + '\0')]
        st += [mem(base + 4 * i, v) for i, v in enumerate(args)]
        out.append(st)
    return out


def memory_dump_states():
    """Inputs for crashSaveMemory: the cheat on or off, the ring of the last objects, and a pak that takes the
    file, holds an older one, or fails. objectLogGet always answers with 128 entries, so the part of the loop
    for a number that four does not divide never runs in the game; in half of the runs it answers with fewer."""
    r = random.Random(16)
    out = []
    for t in range(200):
        s = State()
        s.st += [arg(0, 0x80060000 + 4 * r.getrandbits(14)), arg(1, r.getrandbits(r.choice([10, 20]))), arg(2, r.getrandbits(32))]
        s.put(0x800DC700, 4, r.choice([0, 1, 2, 3, 126, 127, r.randint(0, 127)]))       # gObjectLogNext
        s.put(0x8011AC20, 2, *(r.randint(0, 300) for _ in range(128)))                  # gObjectLog
        if t % 2:
            s.st.append(code(0x8002459C, 0x240F0000 | r.randint(0, 127)))               # objectLogGet: li t7,128
        s.put(0x80129FB0, 4, *(r.randint(-1, 300) for _ in range(3)))                   # gCrashNotes
        s.ask(r.getrandbits(32) & ~(1 << 27) | (t % 8 != 0) << 27)
        s.ask(r.choice([0] * 9 + [1]))                          # pakOpen
        s.ask(r.choice([0, 0, 3])), s.ask(0)                    # menuLanguage
        found = s.ask(r.choice([0, 5, 5]))                      # osPfsFindFile
        if found:
            s.ask(r.choice([0, 0, 0, 7]))                       # osPfsAllocateFile
        s.ask(r.choice([0, 0, 1, 3, 10]))                       # osPfsReadWriteFile
        out.append(s.st)
    return out


def angle_states():
    """Inputs for mathAtan2f: places near and far, many of them halfway between two whole numbers when
    taken 255 times, which is where the rounding shows."""
    r = random.Random(18)
    pick = lambda: r.choice([0., r.randint(-9, 9) / 2, r.randint(-40, 40) / 2, r.uniform(-1, 1), r.uniform(-1000, 1000), r.uniform(-9e6, 9e6)])
    return [[arg(8, bits(pick())), arg(10, bits(pick()))] for _ in range(1500)]


def plug_states():
    """Inputs for pakInit: nothing, a pak, a new pak or a rumble pak in each of the four controllers."""
    r = random.Random(19)
    out = []
    for t in range(400):
        s = State()
        plugged = r.randint(0, 15)
        s.put(PLUGGED, 1, plugged)
        s.ask(0x80300000)                                       # joypadGetQueue
        s.ask(0x80301000)                                       # assetGet
        s.ask()                                                 # osPfsIsPlug
        for i in range(4):
            if plugged >> i & 1:
                if s.ask(r.choice([0, 0, 1, 2, 2, 10, 10])) == 2:
                    s.ask(r.choice([0, 1, 2, 10]))
                if s.st[-1][2] == 10:
                    s.ask(r.choice([0, 0, 1]))                  # rumbleFind
        s.ask()                                                 # osContStartReadData
        out.append(s.st)
    return out


def status_states():
    """Inputs for interruptsOff and interruptsRestore: the guard, what interruptsOff gave, and the status
    register with the interrupts on or off."""
    r = random.Random(17)
    out = []
    for t in range(300):
        status = r.choice([0x2000FF01, 0x2000FF01, 0x2000FF00, 0x20000401, r.getrandbits(32)])
        out.append([mem(STATUS, status ^ t & 1), mem(0x800DD430, r.choice([0, 1, 1]), 1), arg(0, r.choice([0, 1, 0, 1, r.getrandbits(32)]))])
    return out


HIT_LIST, HIT_SURFACES, HIT_COUNT, HIT_MODE = 0x8011D370, 0x8011D374, 0x8011D378, 0x8011B0F4
GIVEN = {0x800C6274: huffman_states, 0x8001CD28: net_states, 0x800ACA20: flare_states, 0x800AD658: splash_states, 0x800AB4A8: weather_states,
         0x80009D6C: reverb_states, 0x800B4940: digit_states, 0x80031600: hit_states,
         0x80019808: places_states, 0x80042D20: plan_states, 0x8004447C: battle_states, 0x800452A0: egg_states, 0x800B4A40: format_states,
         0x800B7460: memory_dump_states, 0x8006F510: status_states, 0x8006F53C: status_states, 0x80070750: angle_states,
         0x80075B18: plug_states}
