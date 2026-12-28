#!/usr/bin/env python3
"""sites.py PACK OUT.S: what a release has to know of the game's data before there is any.

PACK is the dkrdata.bin that the converter made, whose two runs found each pointer in it (platform/os/pack.c). A
release converts the player's ROMs in one run, in the game itself, and takes from here, as an object of the program:

    dkr_pack_sites, dkr_pack_nsites   the place of each pointer, in the pack's order; nothing of the data
    dkr_pack_md5                      the MD5 of the pack: what the player's is checked against, and which conversion
                                      a data folder is from (setup/setup.c)
    dkr_pack_size                     its size
"""
import hashlib
import struct
import sys

HEAD = '<8sQIIIIQQQII'


def main():
    pack = open(sys.argv[1], 'rb').read()
    magic, _, version, ptr, regions, files, data, arena, relocs, _, _ = struct.unpack_from(HEAD, pack)
    at = struct.calcsize(HEAD) + 16 * regions + 32 * files + ((data + 15) & ~15) + arena
    if magic != b'DKRPACK\x01' or version != 1 or ptr != 8 or at + 16 * relocs != len(pack):
        sys.exit('sites.py: %s is not the game\'s data' % sys.argv[1])
    sites = [struct.unpack_from('<Q', pack, at + 16 * i)[0] for i in range(relocs)]
    lines = ['/* tools/sites.py */', '#ifdef __APPLE__', '#define SYM(x) _##x', '    .section __TEXT,__const',
             '#elif defined(_WIN32)', '#define SYM(x) x', '    .section .rdata,"dr"', '#else', '#define SYM(x) x',
             '    .section .rodata', '#endif', '    .p2align 3']
    for name, value in (('dkr_pack_nsites', relocs), ('dkr_pack_size', len(pack))):
        lines += ['    .globl SYM(%s)' % name, 'SYM(%s):' % name, '    .quad %d' % value]
    # (x86-64's compilers count on 16 bytes for any array as long as that)
    lines += ['    .p2align 4', '    .globl SYM(dkr_pack_sites)', 'SYM(dkr_pack_sites):']
    lines += ['    .quad ' + ', '.join('0x%x' % s for s in sites[i:i + 8]) for i in range(0, relocs, 8)]
    lines += ['    .p2align 4', '    .globl SYM(dkr_pack_md5)', 'SYM(dkr_pack_md5):', '    .asciz "%s"' % hashlib.md5(pack).hexdigest(),
              '#ifdef __ELF__', '    .section .note.GNU-stack,"",%progbits', '#endif']
    open(sys.argv[2], 'w').write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
