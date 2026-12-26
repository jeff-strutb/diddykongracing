#!/usr/bin/env python3
"""The files of the DS game (docs/ds/FORMATS.md).

  assets.py check               reads every asset the way FORMATS.md says and counts the ones that do not fit
  assets.py list                number, type, packing and size of each asset
  assets.py get NUMBER FILE     writes one asset, unpacked, with its 8 bytes of head taken off"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom  # noqa: E402

U = struct.unpack_from


def romfiles():
    """path -> bytes, of the file system on the card"""
    d = open(rom.ROMFILE, 'rb').read()
    names, table = U('<I', d, 0x40)[0], U('<I', d, 0x48)[0]
    out = {}

    def folder(n, path):
        o, k = U('<IH', d, names + (n & 0xFFF) * 8)
        o += names
        while d[o]:
            size, sub = d[o] & 0x7F, d[o] & 0x80
            name = path + d[o + 1:o + 1 + size].decode('ascii', 'replace')
            o += 1 + size
            if sub:
                folder(U('<H', d, o)[0], name + '/')
                o += 2
            else:
                a, b = U('<II', d, table + k * 8)
                out[name] = d[a:b]
                k += 1
    folder(0xF000, '')
    return out


def lz(d, o):
    size, out = U('<I', d, o)[0] >> 8, bytearray()
    o += 4
    while len(out) < size:
        flags = d[o]
        o += 1
        for k in range(8):
            if len(out) >= size:
                break
            if flags & 0x80 >> k:
                n, back = (d[o] >> 4) + 3, ((d[o] & 15) << 8 | d[o + 1]) + 1
                o += 2
                for _ in range(n):
                    out.append(out[-back])
            else:
                out.append(d[o])
                o += 1
    return bytes(out[:size])


def runs(d, o):
    size, out = U('<I', d, o)[0] >> 8, bytearray()
    o += 4
    while len(out) < size:
        n = d[o]
        o += 1
        if n & 0x80:
            out += d[o:o + 1] * ((n & 0x7F) + 3)
            o += 1
        else:
            out += d[o:o + n + 1]
            o += n + 1
    return bytes(out[:size])


def huffman(d, o):
    head = U('<I', d, o)[0]
    size, bits, out = head >> 8, head & 15, []
    root = o + 5
    at = o + 4 + (d[o + 4] + 1) * 2
    node, need = root, size * 8 // bits
    while len(out) < need:
        word = U('<I', d, at)[0]
        at += 4
        for k in range(31, -1, -1):
            b, v = word >> k & 1, d[node]
            nxt = (node - o & ~1) + (v & 0x3F) * 2 + 2 + b + o
            if v & (0x40 if b else 0x80):
                out.append(d[nxt])
                node = root
                if len(out) == need:
                    break
            else:
                node = nxt
    if bits == 8:
        return bytes(out)
    return bytes(out[k] | out[k + 1] << 4 for k in range(0, len(out) - 1, 2))


PACK = {0x10: lz, 0x20: huffman, 0x30: runs}


def unpack(d, o=0):
    return PACK[d[o] & 0xF0](d, o)


def assets(d):
    """number -> (type, packing, data)"""
    n = U('<I', d, 0)[0]
    out = {}
    for k in range(n):
        a, size = U('<II', d, 4 + (n * 2 + 3 & ~3) + k * 8)
        x = d[a:a + size]
        head, kind = U('<HH', x)
        out[U('<H', d, 4 + k * 2)[0]] = (kind, head & 7, unpack(x, 8) if head & 7 else x[8:])
    return out


def textures(d, o):
    """checks a texture set and gives its end"""
    n, m = U('<HH', d, o)
    o += 4
    names, wants = set(), []
    for _ in range(n):
        _, palette, fmt, flags, _, size, w, h = U('<IIHHHHHH', d, o)
        assert 0 <= fmt <= 7, f'texture format {fmt}'
        bits = (0, 8, 2, 4, 8, 2, 8, 16)[fmt]                 # 0: no picture
        assert w * h * bits // 8 <= size * 16, f'picture of {w} by {h} in {size * 16} bytes'
        if fmt not in (0, 7) and palette:
            wants.append(palette)
        o = o + 0x14 + (0 if flags & 0x4000 else size * 16) + 3 & ~3
    for _ in range(m):
        name, size, _ = U('<IHH', d, o)
        names.add(name)
        o = o + 8 + size + 3 & ~3
    assert o <= len(d), 'texture set runs past the end'
    assert all(w in names for w in wants), 'palette not in the set'
    return o


def model(d):
    flags, joints, parts, _, _, _ = U('<HHHHHH', d)
    table, texs = U('<II', d, 0x1C)
    corner = 8 if joints else 6
    for k in range(parts):
        p = table + k * 0x10
        nv, nf, v, f = U('<HHII', d, p)
        assert p + v + nv * corner <= len(d) and p + f + nf * 0x1A <= len(d), 'part past the end'
        for i in range(nf):
            assert max(U('<HHH', d, p + f + i * 0x1A + 2)) < nv, 'corner of a face'
        if joints:
            assert all(U('<H', d, p + v + i * 8 + 6)[0] < joints for i in range(nv)), 'joint of a corner'
    if texs:
        textures(d, texs)


def track(d):
    n, table = U('<II', d)
    for k in range(n):
        b = table + U('<I', d, table + k * 4)[0]
        batches, corners = U('<HH', d, b + 4)
        tri, pos, uv, col = U('<I', d, b + 0xC)[0], U('<I', d, b + 0x14)[0], U('<I', d, b + 0x18)[0], U('<I', d, b + 0x1C)[0]
        low, size = U('<3i', d, b + 0x3C), U('<3i', d, b + 0x48)
        assert b + tri < len(d) and tri < pos < uv < col, f'block {k}: order of its tables'
        end = 0
        for i in range(batches):
            first, count = U('<HH', d, b + 0x6C + i * 12)
            end = max(end, first + count)
            for j in range(first, first + count):
                c = U('<I', d, b + tri + j * 0x14 + 8)[0]
                assert all((c >> s & 0x3FF) < corners for s in (0, 10, 20)), f'block {k}: corner of a triangle'
        assert tri + end * 0x14 <= pos, f'block {k}: triangles'
        assert pos + corners * 6 <= uv, f'block {k}: corners'
        assert min(size) >= 0, f'block {k}: box {low} {size}'
    textures(d, U('<I', d, 0x1C)[0])


def animation(d):
    flags, bones, frame, frames = U('<H', d)[0], U('<I', d, 0xC)[0], U('<I', d, 0x10)[0], U('<I', d, 0x1C)[0]
    assert flags & 7 in (0, 1, 2), f'packing {flags & 7}'
    assert 0 < bones <= 256 and frame < len(d), 'bones'


def film(d):
    parts, rate, frames, bones, props, _, piece, _ = U('<8h', d)
    at = U('<4I', d, 0x10)
    assert parts >= 0 and props >= 0 and 0 < rate <= 60 and frames > 0 and piece > 0 and 0 < bones < 1024, 'head'
    assert min(at) >= 0x20 and max(at) <= len(d), 'offsets'
    o, count = at[2], (frames + piece - 1) // piece
    for k in range(count):
        n = frames % piece if k == count - 1 and frames % piece else piece
        assert len(runs(lz(d, o + 4), 0)) == n * bones * 36, f'piece {k}'
        o += (U('<I', d, o)[0] >> 2) * 4 + 4


def sprite(d):
    palette, animations, big, tiles = U('<HBBH', d)
    assert animations > 0 and big in (0, 1) and U('<I', d, 8)[0] >= 8 + animations * 4, 'head'
    for k in range(animations):
        a = U('<I', d, 8 + k * 4)[0]
        assert d[a] > 0, 'animation without frames'
        for i in range(d[a]):
            image, objs, count, size = U('<4H', d, a + 4 + i * 8)
            assert a + image * 1 <= len(d) and size % 32 == 0 and count <= 128, 'frame'


def texts(d):
    n = U('<I', d)[0]
    assert 0 < n < 5000
    ids, at = U(f'<{n}I', d, 4), U(f'<{n}I', d, 4 + n * 4)
    assert list(ids) == sorted(ids) and min(at) >= 4 + n * 8 and max(at) < len(d)


def placements(d):
    m, n, o = rom.modules()['main'], U('<i', d)[0], 4
    assert 0 < n < 4000
    starts = []
    for _ in range(n):
        starts.append(o - 4)
        kind = U('<h', d, o)[0]
        size = U('<h', m.data, 0x208DAB8 + kind * 2 - m.base)[0]
        assert 0 <= kind < 0x400 and size > 0
        o += size
    ends = o
    linked = {U('<h', d, x + 4 + 2)[0] & 0xFFFF for x in starts} - {0}       # links of a path's points, from the records' start
    seen = set()
    while o < len(d):
        seen.add(o - 4 & 0xFFFF)
        back, on = U('<2h', d, o)
        assert set(U(f'<{back + on}i', d, o + 4)) <= set(starts), 'link'
        o += 4 + (back + on) * 4
    assert o == len(d), 'end'
    assert ends == len(d) or linked == seen, f'{len(linked)} records with links, {len(seen)} links'


CHECK = {0x9A: track, 0x18: model, 0x0C: lambda d: textures(d, 0), 0x17: animation, 0x2E: animation}


def levels(files, known):
    bad = []
    for name, d in sorted(files.items()):
        if name.endswith('.lev'):
            n = U('<h', d)[0]
            ids = U(f'<{n}h', d, 2)
            m = U('<h', d, 2 + n * 2)[0]
            for i in ids:
                if i not in known:
                    bad.append(f'{name}: no asset {i}')
            if 4 + (n + m) * 2 > len(d):
                bad.append(f'{name}: {n} assets and {m} sounds in {len(d)} bytes')
    return bad


def main(v):
    files = romfiles()
    a = assets(files['game/assets.bin'])
    if v[:1] == ['get']:
        open(v[2], 'wb').write(a[int(v[1], 0)][2])
        return 0
    if v[:1] == ['list']:
        for n, (kind, pack, d) in sorted(a.items()):
            print(f'{n:5} {n:04X}  type {kind:02X}  packing {pack}  {len(d)}')
        return 0
    if v[:1] != ['check']:
        sys.exit(__doc__)
    good, bad = collections.Counter(), collections.defaultdict(list)
    for n, (kind, _, d) in sorted(a.items()):
        if kind in CHECK:
            try:
                CHECK[kind](d)
                good[kind] += 1
            except (AssertionError, struct.error, IndexError) as e:
                bad[kind].append((n, str(e)))
    for kind in CHECK:
        print(f'type {kind:02X}: {good[kind]} fit, {len(bad[kind])} do not', bad[kind][:6])
    plain = {n: d for n, (kind, _, d) in sorted(a.items()) if not kind}
    for name, fn in (('films', film), ('sprites', sprite), ('texts', texts), ('placements', placements)):
        ok = []
        for n, d in plain.items():
            try:
                fn(d)
                ok.append(n)
            except (AssertionError, struct.error, IndexError):
                pass
        for n in ok:
            del plain[n]
        print(f'type 00, {name}: {len(ok)}', [f'{n:04X}' for n in ok[:8]])
    print(f'type 00, others: {len(plain)}')
    print('other types', dict(collections.Counter(k for k, _, _ in a.values() if k not in CHECK)))
    lev = levels(files, a)
    print(f'{sum(f.endswith(".lev") for f in files)} lists of files, {len(lev)} remarks', lev[:6])
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
