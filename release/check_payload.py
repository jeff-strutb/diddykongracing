#!/usr/bin/env python3
"""check_payload.py: prove that what the builder ships carries none of the cartridges' data.

    check_payload.py ROM DSROM DKRDATA PATH...

The payload is the native game built without its data; the data comes from the player's two ROMs. This
takes the N64 ROM's data (0xDCE60 on: what native/tools/assets.py takes), all of the DS ROM and the game's
own form of both (DKRDATA, dkrdata.bin) in windows of 32 bytes, keeps those with enough different bytes to mean
anything (and are not the deflate standard's own tables, which any program that unpacks holds: RFC 1951,
3.2.5; nor numbers that only count up by one, as a list of an alphabet's Unicode characters does, which
the DS game's fonts and SDL's keyboard names both have), and looks for each at every place in every file of each PATH: folders are gone through, and
zips (an .apk, an .ipa) are looked into. A window of plain text is counted and does not fail.

It also fails on the name of the home folder of whoever builds it.
"""
import io
import os
import struct
import sys
import zipfile

WIN = 32
STEP = 64
FIRST = 0xDCE60         # the program's data, then the cartridge's files


def deflate_tables():
    """the lengths and distances copies start from, each in either byte order"""
    length, distance = [3 + i for i in range(8)], [1, 2, 3, 4]
    for bits in range(1, 6):
        length += [(4 + i << bits) + 3 for i in range(4)]
    for bits in range(1, 14):
        distance += [(2 + i << bits) + 1 for i in range(2)]
    return [struct.pack('%s%dH' % (e, len(t)), *t) for t in (length + [258], distance) for e in '<>']


def counts(w):
    """16-bit numbers that go up by one each, in either byte order, from an even or an odd place"""
    for at in (0, 1):
        for e in '<>':
            n = struct.unpack_from('%s%dH' % (e, (len(w) - at) // 2), w, at)
            if all(b - a == 1 for a, b in zip(n, n[1:])):
                return True
    return False


def windows(data, start, name, into):
    standard = deflate_tables()
    for o in range(start, len(data) - WIN + 1, STEP):
        w = data[o:o + WIN]
        if len(set(w)) >= 12 and not any(w in t for t in standard) and not counts(w):
            into.setdefault(w, '%s 0x%X' % (name, o))


def files(path):
    if os.path.isdir(path):
        for d, _, names in sorted(os.walk(path)):
            for n in sorted(names):
                if not os.path.islink(os.path.join(d, n)):
                    yield from files(os.path.join(d, n))
        return
    yield from inside(path, open(path, 'rb').read())


def inside(name, body):
    yield name, body
    if body[:4] == b'PK\3\4':
        with zipfile.ZipFile(io.BytesIO(body)) as z:
            for n in z.namelist():
                yield from inside(name + '!' + n, z.read(n))


def is_text(w):
    return all(32 <= b < 127 or b in (0, 9, 10, 13) for b in w)


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    look = {}
    windows(open(sys.argv[1], 'rb').read(), FIRST, 'the N64 ROM at', look)
    windows(open(sys.argv[2], 'rb').read(), 0, 'the DS ROM at', look)
    windows(open(sys.argv[3], 'rb').read(), 0, 'dkrdata.bin at', look)
    heads = {w[:8] for w in look}                   # (most places are done with after 8 bytes)
    home = os.path.expanduser('~').encode()
    bad = count = 0
    for path in sys.argv[4:]:
        for name, body in files(path):
            hits = text = 0
            for i in range(len(body) - WIN + 1):
                if body[i:i + 8] in heads and body[i:i + WIN] in look:
                    w = body[i:i + WIN]
                    if is_text(w):
                        text += 1
                        continue
                    hits += 1
                    if hits <= 5:
                        print('%s: at 0x%X, %s' % (name, i, look[w]))
            if hits or text:
                print('%s: %d windows of the game\'s data (and %d of text)' % (name, hits, text))
            if home in body:
                print('%s: names the folder %s' % (name, home.decode()))
                hits += 1
            bad += hits
            count += 1
    if bad:
        sys.exit('check_payload: the payload holds what it must not')
    print('check_payload: %d files hold none of %d windows of the game\'s data' % (count, len(look)))


if __name__ == '__main__':
    main()
