#!/usr/bin/env python3
"""The state constants a source file compares with, as C++ definitions.

    tables.py PLACE COUNT CLASS      COUNT constants from PLACE (as in ov1:020F70C8), the start of the file's tables

The compiler reads such a constant as "start of the file's tables + offset" only when the file defines it, and it lays
`const` objects out in the reverse order of their definition, the last one defined staying last. The lines printed here
are in the order that gives the ROM's. An entry that is no pointer to a member is shown as words, to be defined by hand.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import listing  # noqa: E402
import rom  # noqa: E402


def main(a):
    if len(a) != 3:
        print(__doc__)
        return 1
    mod, at = rom.place(a[0])
    m, names, out, members = rom.modules()[mod], listing.names(), [], set()
    for p in range(at, at + 8 * int(a[1], 0), 8):
        f, adj = m.w(p), m.w(p + 4)
        r = rom.func(rom.find(f & ~1, mod), f & ~1) if f else None
        n = names.get((mod, p)) or f'D_{mod + "_" if mod.startswith("ov") else ""}{p:08X}'
        if r and r.addr == f & ~1 and not adj:
            fn = names.get((r.mod, r.addr)) or f'func_{r.addr:08X}'
            members.add(fn)
            out.append(f'const {a[2]}State {n} = &{a[2]}::{fn};')
        else:
            out.append(f'/* {n}: words {f:#x}, {adj:#x} */')
    print(f'in struct {a[2]}:')
    for f in sorted(members):
        print(f'    void {f}();')
    print(f'\ntypedef void ({a[2]}::*{a[2]}State)();\nextern const {a[2]}State ' + ', '.join(x.split()[2] for x in out if x[0] == 'c') + ';')
    print('\n'.join(out[-2::-1] + out[-1:]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
