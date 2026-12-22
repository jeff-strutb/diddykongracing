#!/usr/bin/env python3
"""The game's hand-written assembly, function by function, as source for IDO's assembler.

    asmfile.py objects/objshade.s > asm/objects/objshade.s

A starting text: names of functions, globals and local labels are symbols, every lui pair is %hi/%lo,
so the grader checks each of them against the ROM. What each function does is written in by hand.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom  # noqa: E402

NUM = {n: i for i, n in enumerate(rom.R)}


def regs(s):
    s = re.sub(r'\bfcr(\d+)\b', r'$\1', s)
    s = re.sub(r'\bc0r(\d+)\b', r'$\1', s)
    s = re.sub(r'\bf(\d+)\b(?!\()', r'$f\1', s)
    return re.sub(r'(?<![\w$.%])(' + '|'.join(sorted(NUM, key=len, reverse=True)) + r')(?![\w(])|(?<=\()(' + '|'.join(NUM) + r')(?=\))',
                  lambda m: f'${NUM[m.group(1) or m.group(2)]}', s)


def emit(a, name):
    ws = rom.body(a)
    end = a + 4 * len(ws)
    pr = rom.pairs(ws, a)
    lab = {}
    for i, w in enumerate(ws):
        t = rom.branch(w, a + 4 * i)
        if t is not None and a <= t < end:
            lab[t] = f'.L{t:08X}'
    code = rom.byaddr()
    out = [f'/* @draft 0x{a:08X} us {name}', '   WHAT IT DOES:', '   HOW:', '   WAITS: no', '   entry: ; exit: */',
           f'.globl {name}', f'.ent {name}', f'{name}:']
    for i, w in enumerate(ws):
        pc = a + 4 * i
        if pc in lab:
            out.append(lab[pc] + ':')
        op, rs, rt, rd, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w & 63
        im = None
        if i in pr:
            n = rom.label(pr[i], pr[i] in code)
            im = f'%hi({n})' if op == 0x0f else f'%lo({n})'
        t = rom.branch(w, pc)
        s = rom.dis(w, pc, lambda x: lab.get(x) or rom.label(x, True), 'IMM' if im else None)
        if w and op == 0 and rt == 0 and fn in (0x21, 0x25):
            s = f'{"addu" if fn == 0x21 else "or"} {rom.R[rd]},{rom.R[rs]},zero'
        elif w and op == 0 and rs == 0 and fn in (0x22, 0x23):
            s = f'{"sub" if fn == 0x22 else "subu"} {rom.R[rd]},zero,{rom.R[rt]}'
        elif op in (8, 9) and rs == 0:
            s = f'{"addi" if op == 8 else "addiu"} {rom.R[rt]},zero,{im or rom.sx(w & 0xffff)}'
        elif op == 4 and rs == 0 and rt == 0:
            s = f'beq zero,zero,{lab.get(t) or rom.label(t, True)}'
        elif op in (4, 5, 0x14, 0x15) and rt == 0:
            s = f'{rom.BR[op]} {rom.R[rs]},zero,{lab.get(t) or rom.label(t, True)}'
        elif op == 0 and 0x1a <= fn <= 0x1f and fn & 2:
            s = f'{rom.MULDIV[fn]} zero,{rom.R[rs]},{rom.R[rt]}'
        head, _, args = s.partition(' ')
        parts = [p if re.match(r'\.L|func_|%', p) else regs(p) for p in args.split(',')] if args else []
        args = ','.join(parts)
        # a call or a symbol keeps its spelling
        if op in (2, 3):
            args = s.partition(' ')[2]
        if im:
            args = args.replace('IMM', im)
        out.append(f'    {head:7s} {args}'.rstrip())
    return out + [f'.end {name}', '']


def main(v):
    rs = [r for r in rom.rows() if r['file'] == v[0] and r['kind'] == 'asm']
    out = [f'/* {os.path.basename(v[0])}: ', ' * @cflags -O2 -mips3 -32', ' */', '.set noreorder', '.set noat', '', '.text', '']
    for r in rs:
        out += emit(r['addr'], rom.label(r['addr'], True))
    print('\n'.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
