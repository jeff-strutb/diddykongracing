#!/usr/bin/env python3
"""The image gate: every byte exact function, compiled from source and linked at its address, is laid
over the ROM; the whole 12 MB must stay what it was.

    image.py            0 bytes may differ; says how much of the image came from source
    image.py --fault    plants one wrong word and proves that the gate sees it
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import rom  # noqa: E402


def main(v):
    theirs = rom.rom().d
    ours = bytearray(theirs)
    seen = set()
    for r in grade.all_files():
        if r['status'] != 'EXACT' or r['addr'] in seen:
            continue
        seen.add(r['addr'])
        o = r['addr'] - rom.BASE + rom.ROMOFF
        ours[o:o + 4 * len(r['ours'])] = struct.pack(f'>{len(r["ours"])}I', *r['ours'])
    n = sum(4 * len(rom.body(a)) for a in seen)
    if v == ['--fault']:
        a = min(seen) - rom.BASE + rom.ROMOFF
        ours[a + 3] ^= 1
    bad = [i for i in range(0, len(theirs), 4) if ours[i:i + 4] != theirs[i:i + 4]]
    print(f'{len(seen)} functions from source, {n:,} bytes; {sum(ours[i + k] != theirs[i + k] for i in bad for k in range(4))} bytes of {len(theirs):,} differ')
    if v == ['--fault']:
        print('planted fault ' + ('seen: PASS' if bad else 'NOT seen: FAIL'))
        return 0 if bad else 1
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
