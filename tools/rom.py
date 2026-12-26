#!/usr/bin/env python3
"""The Diddy Kong Racing (USA) ROM: layout, function map, disassembler and references.

    rom.py list ADDR          the function at ADDR as a listing, symbols and constants worked in
    rom.py xref ADDR          who calls ADDR or refers to it
    rom.py funcs              every row of the static map

One resident segment: ROM 0x1000 runs at 0x80000400. The entry stub clears .bss (0x800EBF60,
0x41490 bytes), sets the stack and jumps to the game's own start. The static map is
config/us/functions.csv (tools/denominator.py writes it).
"""
import bisect
import csv
import hashlib
import json
import math
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM_PATH = os.path.join(ROOT, 'orig', 'us', 'dkr.z64')
SHA1 = '0cb115d8716dbbc2922fda38e533b9fe63bb9670'
BASE, ROMOFF = 0x80000400, 0x1000
BSS_S, BSS_SIZE = 0x800EBF60, 0x41490
BSS_E = BSS_S + BSS_SIZE
FUNCS = os.path.join(ROOT, 'config', 'us', 'functions.csv')
SYMS = os.path.join(ROOT, 'config', 'us', 'symbols.csv')
SYMS_D = os.path.join(ROOT, 'config', 'us', 'symbols.d')

R = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
     's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 's8', 'ra']
LOADS = {0x20: 'lb', 0x21: 'lh', 0x22: 'lwl', 0x23: 'lw', 0x24: 'lbu', 0x25: 'lhu', 0x26: 'lwr', 0x27: 'lwu',
         0x1a: 'ldl', 0x1b: 'ldr', 0x37: 'ld', 0x30: 'll'}
STORES = {0x28: 'sb', 0x29: 'sh', 0x2a: 'swl', 0x2b: 'sw', 0x2e: 'swr', 0x2c: 'sdl', 0x2d: 'sdr', 0x3f: 'sd', 0x38: 'sc'}
FMEM = {0x31: 'lwc1', 0x39: 'swc1', 0x35: 'ldc1', 0x3d: 'sdc1'}
MEM = {**LOADS, **STORES, **FMEM}
IMM = {0x08: 'addi', 0x09: 'addiu', 0x0a: 'slti', 0x0b: 'sltiu', 0x0c: 'andi', 0x0d: 'ori', 0x0e: 'xori',
       0x18: 'daddi', 0x19: 'daddiu'}
SPEC = {0x20: 'add', 0x21: 'addu', 0x22: 'sub', 0x23: 'subu', 0x24: 'and', 0x25: 'or', 0x26: 'xor', 0x27: 'nor',
        0x2a: 'slt', 0x2b: 'sltu', 0x2c: 'dadd', 0x2d: 'daddu', 0x2e: 'dsub', 0x2f: 'dsubu'}
SHIFT = {0x00: 'sll', 0x02: 'srl', 0x03: 'sra', 0x38: 'dsll', 0x3a: 'dsrl', 0x3b: 'dsra', 0x3c: 'dsll32', 0x3e: 'dsrl32',
         0x3f: 'dsra32'}
SHIFTV = {0x04: 'sllv', 0x06: 'srlv', 0x07: 'srav', 0x14: 'dsllv', 0x16: 'dsrlv', 0x17: 'dsrav'}
MULDIV = {0x18: 'mult', 0x19: 'multu', 0x1a: 'div', 0x1b: 'divu', 0x1c: 'dmult', 0x1d: 'dmultu', 0x1e: 'ddiv',
          0x1f: 'ddivu'}
FP3 = {0: 'add', 1: 'sub', 2: 'mul', 3: 'div'}
FP2 = {4: 'sqrt', 5: 'abs', 6: 'mov', 7: 'neg', 8: 'round.l', 9: 'trunc.l', 10: 'ceil.l', 11: 'floor.l', 12: 'round.w',
       13: 'trunc.w', 14: 'ceil.w', 15: 'floor.w', 0x20: 'cvt.s', 0x21: 'cvt.d', 0x24: 'cvt.w', 0x25: 'cvt.l'}
CMP = ['f', 'un', 'eq', 'ueq', 'olt', 'ult', 'ole', 'ule', 'sf', 'ngle', 'seq', 'ngl', 'lt', 'nge', 'le', 'ngt']
BR = {4: 'beq', 5: 'bne', 6: 'blez', 7: 'bgtz', 0x14: 'beql', 0x15: 'bnel', 0x16: 'blezl', 0x17: 'bgtzl'}
REGIMM = {0: 'bltz', 1: 'bgez', 2: 'bltzl', 3: 'bgezl', 16: 'bltzal', 17: 'bgezal'}


def sx(x):
    return x - 0x10000 if x & 0x8000 else x


def branch(w, a):
    """The target of a branch or plain jump word at a, else None."""
    op = w >> 26
    if op in BR or (op == 1 and (w >> 16 & 31) in REGIMM) or (op == 0x11 and (w >> 21 & 31) == 8):
        return (a + 4 + (sx(w & 0xffff) << 2)) & 0xffffffff
    if op == 2:
        return ((a + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
    return None


def dis(w, a=0, sym=None, imm=None):
    """One word as text. sym(target) names a branch or call target; imm replaces the immediate."""
    op, rs, rt, rd, sa, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
    s = sx(w & 0xffff)
    sym = sym or (lambda t: f'0x{t:08X}')
    im = imm if imm is not None else str(s)
    if w == 0:
        return 'nop'
    if op == 0:
        if fn in SHIFT:
            return f'{SHIFT[fn]} {R[rd]},{R[rt]},{sa}'
        if fn in SHIFTV:
            return f'{SHIFTV[fn]} {R[rd]},{R[rt]},{R[rs]}'
        if fn in SPEC:
            if rt == 0 and fn in (0x21, 0x25):
                return f'move {R[rd]},{R[rs]}'
            if rs == 0 and fn in (0x22, 0x23):
                return f'{"neg" if fn == 0x22 else "negu"} {R[rd]},{R[rt]}'
            return f'{SPEC[fn]} {R[rd]},{R[rs]},{R[rt]}'
        if fn in MULDIV:
            return f'{MULDIV[fn]} {R[rs]},{R[rt]}'
        if fn == 8:
            return f'jr {R[rs]}'
        if fn == 9:
            return f'jalr {R[rs]}'
        if fn in (0x10, 0x12):
            return f'{"mfhi" if fn == 0x10 else "mflo"} {R[rd]}'
        if fn in (0x11, 0x13):
            return f'{"mthi" if fn == 0x11 else "mtlo"} {R[rs]}'
        if fn == 0x0d:
            return f'break {w >> 16 & 0x3ff}'
        if fn == 0x0c:
            return 'syscall'
        if fn == 0x0f:
            return 'sync'
        if fn == 0x34:
            return f'teq {R[rs]},{R[rt]},{w >> 6 & 0x3ff}'
    if op == 1 and rt in REGIMM:
        return f'{REGIMM[rt]} {R[rs]},{sym(branch(w, a))}'
    if op in BR:
        t = sym(branch(w, a))
        if op & 3 in (2, 3):
            return f'{BR[op]} {R[rs]},{t}'
        if op == 4 and rs == rt == 0:
            return f'b {t}'
        if rt == 0:
            return f'{"beqz" if op == 4 else "bnez" if op == 5 else BR[op] + "z"} {R[rs]},{t}'
        return f'{BR[op]} {R[rs]},{R[rt]},{t}'
    if op == 2:
        return f'j {sym(branch(w, a))}'
    if op == 3:
        return f'jal {sym(((a + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2))}'
    if op == 0x0f:
        return f'lui {R[rt]},{imm if imm is not None else hex(w & 0xffff)}'
    if op in IMM:
        if op in (0x0c, 0x0d, 0x0e) and imm is None:
            im = hex(w & 0xffff)
        if op in (0x08, 0x09) and rs == 0:
            return f'li {R[rt]},{im}'
        return f'{IMM[op]} {R[rt]},{R[rs]},{im}'
    if op in FMEM:
        return f'{FMEM[op]} f{rt},{im}({R[rs]})'
    if op in MEM:
        return f'{MEM[op]} {R[rt]},{im}({R[rs]})'
    if op == 0x2f:
        return f'cache {hex(rt)},{im}({R[rs]})'
    if op == 0x11:
        if rs in (0, 1, 2, 4, 5, 6):
            return f'{ {0: "mfc1", 1: "dmfc1", 2: "cfc1", 4: "mtc1", 5: "dmtc1", 6: "ctc1"}[rs]} {R[rt]},{"f" if rs not in (2, 6) else "fcr"}{rd}'
        if rs == 8:
            return f'{("bc1f", "bc1t", "bc1fl", "bc1tl")[rt & 3]} {sym(branch(w, a))}'
        k = {16: 's', 17: 'd', 20: 'w', 21: 'l'}.get(rs)
        if k:
            if fn in FP3:
                return f'{FP3[fn]}.{k} f{sa},f{rd},f{rt}'
            if fn in FP2:
                return f'{FP2[fn]}.{k} f{sa},f{rd}'
            if fn >= 0x30:
                return f'c.{CMP[fn & 15]}.{k} f{rd},f{rt}'
    if op == 0x10:
        if rs in (0, 1, 4, 5):
            return f'{ {0: "mfc0", 1: "dmfc0", 4: "mtc0", 5: "dmtc0"}[rs]} {R[rt]},c0r{rd}'
        if rs == 16:
            return {1: 'tlbr', 2: 'tlbwi', 6: 'tlbwr', 8: 'tlbp', 0x18: 'eret'}.get(fn, f'.word 0x{w:08X}')
    return f'.word 0x{w:08X}'


class Rom:
    def __init__(self, path=ROM_PATH):
        if not os.path.exists(path):
            raise SystemExit(f'{path} is missing: run ./setup.sh')
        self.d = open(path, 'rb').read()
        if hashlib.sha1(self.d).hexdigest() != SHA1:
            raise SystemExit(f'{path} is not Diddy Kong Racing (USA) (En,Fr)')

    def inside(self, a):
        return BASE <= a < BSS_S

    def word(self, a):
        return struct.unpack_from('>I', self.d, a - BASE + ROMOFF)[0]

    def bytes(self, a, n):
        o = a - BASE + ROMOFF
        return self.d[o:o + n]


_rom = None


def rom():
    global _rom
    if _rom is None:
        _rom = Rom()
    return _rom


def rows():
    """The static map: dicts with addr, size (to the next function), kind, file, name."""
    out = []
    for r in csv.DictReader(open(FUNCS)):
        r['addr'], r['size'] = int(r['addr'], 16), int(r['size'])
        out.append(r)
    return out


_bya = None


def byaddr():
    global _bya
    if _bya is None:
        _bya = {r['addr']: r for r in rows()}
    return _bya


TAG = re.compile(r'@(implements|draft)\s+0x([0-9a-fA-F]{8})\s+us\s+([A-Za-z_]\w*)')
ADDR_NAME = re.compile(r'^(?:func|D|jtbl)_([0-9A-Fa-f]{8})$')
_names = None


def sources():
    out = []
    for top in ('src', 'asm'):
        for dp, dn, fn in os.walk(os.path.join(ROOT, top)):
            if dp == os.path.join(ROOT, 'src') and 'ds' in dn:
                dn.remove('ds')                         # the Nintendo DS game has its own tools, tools/ds
            out += [os.path.join(dp, f) for f in fn if f.endswith(('.c', '.s'))]
    return sorted(out)


def names(refresh=False):
    """name -> address: the tags in the sources, symbols.csv and every symbols.d/*.csv."""
    global _names
    if _names is None or refresh:
        _names = {}
        fs = [SYMS] + sorted(os.path.join(SYMS_D, f) for f in os.listdir(SYMS_D) if f.endswith('.csv'))
        for f in fs:
            if os.path.exists(f):
                for r in csv.DictReader(open(f)):
                    if re.match(r'0x[0-9A-Fa-f]{8}$', r.get('addr') or '') and r.get('name'):
                        _names[r['name'].strip()] = int(r['addr'], 16)
        for f in sources():
            for m in TAG.finditer(open(f, encoding='latin-1').read()):
                _names[m.group(3)] = int(m.group(2), 16)
    return _names


def resolve(name):
    n = names()
    if name in n:
        return n[name]
    m = ADDR_NAME.match(name)
    return int(m.group(1), 16) if m else None


_rev = None


def label(a, code=False):
    global _rev
    if _rev is None:
        _rev = {}
        for n, v in names().items():
            _rev.setdefault(v, n)
    return _rev.get(a) or (f'func_{a:08X}' if code else f'D_{a:08X}')


def body(a, size=None):
    """The function's words, alignment padding dropped."""
    size = size or byaddr()[a]['size']
    ws = list(struct.unpack(f'>{size // 4}I', rom().bytes(a, size)))
    while len(ws) > 2 and ws[-1] == 0 and ws[-2] == 0:
        ws.pop()
    if len(ws) > 2 and ws[-1] == 0 and ws[-2] != 0x03E00008 and not is_jump(ws[-2]):
        ws.pop()
    return ws


def is_jump(w):
    op = w >> 26
    return op in (2, 3) or op in BR or op == 1 or (op == 0 and w & 63 in (8, 9)) or (op == 0x11 and w >> 21 & 31 == 8)


def pairs(ws, a):
    """{index: address} of each lui/lo pair: both halves carry the full address. Follows straight
    order, with a register's high half carried along branches to where it is used."""
    hi, out = {}, {}
    state = {}
    for i, w in enumerate(ws):
        pc = a + 4 * i
        if pc in state:
            for r, v in state[pc].items():
                hi.setdefault(r, v)
        op, rs, rt, rd = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31
        s = sx(w & 0xffff)
        t = branch(w, a + 4 * i)
        if t is not None and t > pc:
            state.setdefault(t, {}).update(hi)
        if op == 0x0f:
            hi[rt] = (i, (w & 0xffff) << 16, 0)
            continue
        if op == 0 and w & 63 == 0x21 and (rs in hi) != (rt in hi):
            src = hi[rs] if rs in hi else hi[rt]
            hi[rd] = src
            continue
        if (op == 9 or op in MEM) and rs in hi:
            j, h, _ = hi[rs]
            t = (h + s) & 0xffffffff
            if 0x80000000 <= t < 0x80400000 or 0xA4000000 <= t < 0xA4900000:
                out[i] = t
                out.setdefault(j, t)
        if op == 9 or op in LOADS or op in IMM:
            if op not in FMEM:
                hi.pop(rt, None)
        elif op == 0 and w & 63 not in MULDIV and w & 63 not in (8, 9, 0x11, 0x13):
            hi.pop(rd, None)
        elif op == 0x11 and rs in (0, 1, 2):
            hi.pop(rt, None)
        elif op == 3 or (op == 0 and w & 63 == 9):
            pass
        if i and (ws[i - 1] >> 26 == 3 or (ws[i - 1] >> 26 == 0 and ws[i - 1] & 63 == 9)):
            for r in list(range(1, 16)) + [24, 25]:
                hi.pop(r, None)
    return out


def jump_tables(ws, a):
    """{index of the jr: (table address, [targets])}"""
    out, pr = {}, pairs(ws, a)
    end = a + 4 * len(ws)
    for i, w in enumerate(ws):
        if w >> 26 == 0 and w & 63 == 8 and (w >> 21 & 31) != 31:
            r = w >> 21 & 31
            for j in range(i - 1, max(-1, i - 12), -1):
                if ws[j] >> 26 == 0x23 and (ws[j] >> 16 & 31) == r and j in pr:
                    t, tg = pr[j], []
                    while rom().inside(t + 4 * len(tg)):
                        v = rom().word(t + 4 * len(tg))
                        if not a <= v < end or v & 3:
                            break
                        tg.append(v)
                    out[i] = (t, tg)
                    break
    return out


def constant(a, op=None):
    """What the image holds at a, as a short note."""
    if not rom().inside(a) or a < DATA_S:
        return ''
    raw = rom().bytes(a, 64)
    z = raw.split(b'\0')[0]
    if op in (None, 9) and len(z) >= 2 and all(32 <= c < 127 or c in (9, 10) for c in z):
        return json.dumps(z.decode())
    if a < RODATA_S:
        return ''
    if op == 0x35:
        return repr(struct.unpack('>d', raw[:8])[0])
    f, = struct.unpack('>f', raw[:4])
    if op == 0x31:
        g = f'{f:.9g}'
        for p in range(6, 10):
            if struct.pack('>f', float(f'{f:.{p}g}')) == raw[:4]:
                g = f'{f:.{p}g}'
                break
        return g + 'f'
    return ''


DATA_S = 0x800DC260           # as the listings read: the first word no function owns
RODATA_S = 0x800E4950

_refs = None


def refs():
    """(callers {addr: set of functions}, users {data address: set of functions})"""
    global _refs
    if _refs is None:
        c, u = {}, {}
        for r in rows():
            if r['kind'] == 'ucode':
                continue
            ws = body(r['addr'], r['size'])
            for i, w in enumerate(ws):
                if w >> 26 == 3:
                    c.setdefault(0x80000000 | (w & 0x3FFFFFF) << 2, set()).add(r['addr'])
            for t in pairs(ws, r['addr']).values():
                u.setdefault(t, set()).add(r['addr'])
        _refs = c, u
    return _refs


def listing(a):
    ws = body(a)
    end = a + 4 * len(ws)
    pr, jt = pairs(ws, a), jump_tables(ws, a)
    targets = {}
    for i, w in enumerate(ws):
        t = branch(w, a + 4 * i)
        if t is not None and a <= t < end:
            targets[t] = 1
    for t, tg in jt.values():
        for x in tg:
            targets[x] = 1
    lab = {t: f'L{t - a:x}' for t in targets}
    sym = lambda t: lab.get(t) or label(t, True)  # noqa: E731
    c, _ = refs()
    who = sorted(c.get(a, ()))
    out = [f'called by: {", ".join(label(x, True) for x in who[:12]) + (f" and {len(who) - 12} more" if len(who) > 12 else "") or "(no direct call)"}']
    for i, w in enumerate(ws):
        pc = a + 4 * i
        if pc in lab:
            out.append(lab[pc] + ':')
        note, im = '', None
        if i in pr:
            op = w >> 26
            code = a <= pr[i] < DATA_S or pr[i] in byaddr()
            n = label(pr[i], code)
            im = f'%hi({n})' if op == 0x0f else f'%lo({n})'
            if op != 0x0f:
                note = constant(pr[i], op)
        elif w >> 26 == 0x0f:
            f, = struct.unpack('>f', struct.pack('>I', (w & 0xffff) << 16))
            k = ws[i + 1] if i + 1 < len(ws) else 0
            if any(x >> 26 == 0x11 and (x >> 21 & 31) == 4 and (x >> 16 & 31) == (w >> 16 & 31) for x in ws[i + 1:i + 8]):
                note = f'{f:.9g}f'
            elif k >> 26 == 0x0d:
                note = hex((w & 0xffff) << 16 | k & 0xffff)
        if i in jt:
            t, tg = jt[i]
            note = f'jump table D_{t:08X}: ' + ' '.join(lab[x] for x in tg)
        s = dis(w, pc, sym, im)
        out.append('  ' + (f'{s:36s} ; {note}' if note else s))
    return out


def main(v):
    if len(v) == 2 and v[0] == 'list':
        a = resolve(v[1]) if not v[1].startswith('0x') else int(v[1], 16)
        r = byaddr()[a]
        print(f'======== 0x{a:08X} {label(a, True)}  {r["size"]} bytes  {r["file"]}')
        print('\n'.join(listing(a)))
    elif len(v) == 2 and v[0] == 'xref':
        a = resolve(v[1]) if not v[1].startswith('0x') else int(v[1], 16)
        c, u = refs()
        print('called by:', ', '.join(label(x, True) for x in sorted(c.get(a, ()))) or '(none)')
        print('used by:', ', '.join(label(x, True) for x in sorted(u.get(a, ()))) or '(none)')
    elif v == ['funcs']:
        for r in rows():
            print(f'0x{r["addr"]:08X} {r["size"]:6d} {r["kind"]:6s} {r["file"]:28s} {label(r["addr"], True)}')
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
