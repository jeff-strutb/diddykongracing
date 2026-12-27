#!/usr/bin/env python3
"""assets.py: what the build needs from the cartridge, taken from the player's ROM.

The game is compiled from its source, so of the ROM only the data is needed: the
program's initialised data (ROM 0xDCE60 on) and all the files behind it. The header,
the boot code and the compiled code are left behind.

    python3 native/tools/assets.py OUT_DIR [--rom FILE]

writes OUT_DIR/romdata.bin: ROM 0xDCE60 to its end, in the cartridge's byte order, then one
word more, highest byte first: the sum of the bytes of the code, ROM 0x1000 to 0xDCE60, which
the game's screen of the cartridge's sum counts in.
The game's --convert reads it (platform/os/romdata.c); a built game needs neither.
    python3 native/tools/assets.py --ds FILE

says whether FILE is the ROM of Diddy Kong Racing DS (USA), whose tracks the build can add.
The ROM is FILE, else $DKR_ROM, else orig/us/dkr.z64 (where setup.sh puts it), in any of
the three byte orders ROMs come in. The file is written only when it changes.
"""
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import decomp as D  # noqa: E402  (the layout of the ROM, and which one it is)

DS_SHA1 = 'bc1c8994e2ae67f7e30c28516dc9717eda790df9'
FIRST = D.off(D.DATA_LO)                        # the first byte the build reads


def path():
    return os.environ.get('DKR_ROM') or D.ROM_PATH


def big_endian(b):
    """the cartridge's own order: a .v64 has the bytes of each half swapped, a .n64 of each word"""
    if b[:4] == b'\x37\x80\x40\x12':
        o = bytearray(b)
        o[0::2], o[1::2] = b[1::2], b[0::2]
        return bytes(o)
    if b[:4] == b'\x40\x12\x37\x80':
        o = bytearray(b)
        o[0::4], o[1::4], o[2::4], o[3::4] = b[3::4], b[2::4], b[1::4], b[0::4]
        return bytes(o)
    return b


def load(p=None):
    """the whole ROM, checked"""
    p = p or path()
    if not os.path.isfile(p):
        sys.exit('assets: no ROM at %s: the build takes the game\'s data from your ROM of Diddy Kong Racing (USA); '
                 'name it with DKR_ROM=FILE' % p)
    b = open(p, 'rb').read()
    b = big_endian(b) if len(b) % 4 == 0 else b
    h = hashlib.sha1(b).hexdigest()
    if h != D.SHA1:
        sys.exit('assets: %s is not Diddy Kong Racing (USA) (SHA-1 %s, expected %s)' % (p, h, D.SHA1))
    return b


def main():
    a = sys.argv[1:]
    if a[:1] == ['--ds'] and len(a) == 2:
        h = hashlib.sha1(open(a[1], 'rb').read()).hexdigest() if os.path.isfile(a[1]) else 'no file'
        if h != DS_SHA1:
            sys.exit('assets: %s is not Diddy Kong Racing DS (USA) (SHA-1 %s, expected %s)' % (a[1], h, DS_SHA1))
        return
    p = None
    if '--rom' in a:
        i = a.index('--rom')
        if i + 1 == len(a):
            sys.exit(__doc__)
        p = a[i + 1]
        del a[i:i + 2]
    if len(a) != 1:
        sys.exit(__doc__)
    b = load(p)
    data = b[FIRST:] + sum(b[D.off(D.TEXT_LO):FIRST]).to_bytes(4, 'big')
    os.makedirs(a[0], exist_ok=True)
    out = os.path.join(a[0], 'romdata.bin')
    if os.path.exists(out) and open(out, 'rb').read() == data:
        return
    open(out, 'wb').write(data)
    print('assets: %d bytes of the cartridge\'s data (ROM 0x%X on)' % (len(data) - 4, FIRST))


if __name__ == '__main__':
    main()
