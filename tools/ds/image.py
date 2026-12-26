#!/usr/bin/env python3
"""Lay every byte-exact DS function over its module at its address and compare each whole module with the ROM:
0 bytes may differ. A function written twice, or one that runs into another, is an error."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import grade  # noqa: E402
import listing  # noqa: E402
import rom  # noqa: E402


def main():
    image = {n: bytearray(m.data) for n, m in rom.modules().items()}
    taken, n, size, bad = {}, 0, 0, 0
    for d in grade.all_files():
        if d['status'] != 'EXACT':
            continue
        mod, a = d['place']
        o, b = a - rom.modules()[mod].base, d['ours']
        for k in range(o, o + len(b), 2):
            if (mod, k) in taken:
                print(f'{listing.place(mod, a)} {d["name"]} lies over {taken[mod, k]}')
                bad += 1
                break
            taken[mod, k] = d['name']
        image[mod][o:o + len(b)] = b
        n, size = n + 1, size + len(b)
    for k, m in rom.modules().items():
        bad += sum(x != y for x, y in zip(image[k], m.data)) + abs(len(image[k]) - len(m.data))
    print(f'{n:,} functions, {size:,} bytes laid over {len(image)} modules: {bad} differences')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
