"""IDO objects: compile a source, read the ELF, link one function where it is wanted."""
import os
import re
import struct
import subprocess
import tempfile

import rom

CC = os.path.join(rom.ROOT, 'tools', 'toolchains', 'ido53', 'cc')
FLAGS = ['-c', '-non_shared', '-G', '0', '-Xcpluscomm', '-Wab,-r4300_mul', '-I' + os.path.join(rom.ROOT, 'include')]
DEFAULT = ['-O2', '-mips1']
WARN = ['-fullwarn', '-woff', '516,649,838,712']


class CompileError(Exception):
    pass


def cflags(text):
    m = re.search(r'@cflags\s+([^*\n]+)', text)
    return m.group(1).split() if m else DEFAULT


def compile_file(path, defs=()):
    path = os.path.abspath(path)
    text = open(path, encoding='latin-1').read()
    fl = cflags(text)
    with tempfile.TemporaryDirectory() as d:
        o = os.path.join(d, 'x.o')
        cmd = [CC] + FLAGS + fl + (['-w'] if path.endswith('.s') else WARN) + ['-I' + os.path.dirname(path)] + list(defs) + ['-o', o, path]
        p = subprocess.run(cmd, capture_output=True, text=True, cwd=d)
        if p.returncode or not os.path.exists(o):
            raise CompileError(p.stderr + p.stdout)
        return Obj(o)


def words(b):
    return list(struct.unpack(f'>{len(b) // 4}I', b[:len(b) // 4 * 4]))


class Obj:
    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        shoff, = struct.unpack_from('>I', d, 0x20)
        esz, num, stx = struct.unpack_from('>HHH', d, 0x2e)
        self.secs = []
        for i in range(num):
            f = struct.unpack_from('>10I', d, shoff + i * esz)
            self.secs.append(dict(name=f[0], type=f[1], off=f[4], size=f[5], link=f[6], info=f[7]))
        for s in self.secs:
            s['name'] = self._str(self.secs[stx], s['name']) if s is not self.secs[stx] else '.shstrtab'
        self.syms, self.rels = [], {}
        for s in self.secs:
            if s['type'] == 2:
                for k in range(s['size'] // 16):
                    nm, val, size, info, _, shn = struct.unpack_from('>IIIBBH', d, s['off'] + k * 16)
                    self.syms.append(dict(name=self._str(self.secs[s['link']], nm), value=val, size=size,
                                          bind=info >> 4, type=info & 15, shndx=shn))
        for s in self.secs:
            if s['type'] == 9:
                lst = self.rels.setdefault(s['info'], [])
                for k in range(s['size'] // 8):
                    o, inf = struct.unpack_from('>II', d, s['off'] + k * 8)
                    lst.append((o, inf & 255, inf >> 8))
        self.data = [b'\0' * s['size'] if s['type'] == 8 else d[s['off']:s['off'] + s['size']] for s in self.secs]
        self.ti = next((i for i, s in enumerate(self.secs) if s['name'] == '.text'), None)
        self.text = words(self.data[self.ti]) if self.ti is not None else []
        named = sorted({(s['value'], s['name']) for s in self.syms if s['shndx'] == self.ti and s['name'] and s['bind'] == 1})
        self.funcs = {}
        for k, (v, n) in enumerate(named):
            self.funcs[n] = (v, named[k + 1][0] if k + 1 < len(named) else 4 * len(self.text))
        self._pair()

    def _str(self, sec, o):
        b = sec['off'] + o
        return self.d[b:self.d.index(b'\0', b)].decode('latin1')

    def _pair(self):
        """For each HI16/LO16 of .text: (symbol index, full addend). A HI takes the next LO's low half."""
        self.reloc = {}
        rels = self.rels.get(self.ti, [])
        lasthi = {}
        for k, (o, t, si) in enumerate(rels):
            w = self.text[o // 4]
            if t == 5:
                lo = next((o2 for o2, t2, s2 in rels[k + 1:] if t2 == 6 and s2 == si), None)
                low = rom.sx(self.text[lo // 4] & 0xffff) if lo is not None else 0
                lasthi[si] = (w & 0xffff) << 16
                self.reloc[o] = (5, si, lasthi[si] + low, lo)
            elif t == 6:
                self.reloc[o] = (6, si, lasthi.get(si, 0) + rom.sx(w & 0xffff), None)
            elif t == 4:
                self.reloc[o] = (4, si, (w & 0x3FFFFFF) << 2, None)
            else:
                self.reloc[o] = (t, si, w, None)

    def secname(self, si):
        """The section's name when the symbol only names a section or a local in one, else None."""
        s = self.syms[si]
        if s['type'] == 3 or (s['shndx'] not in (0, 0xfff1, 0xfff2) and s['bind'] == 0):
            return self.secs[s['shndx']]['name']
        return None

    def body(self, name):
        s, e = self.funcs[name]
        ws = self.text[s // 4:e // 4]
        while len(ws) > 2 and ws[-1] == 0 and ws[-2] == 0:
            ws.pop()
        if len(ws) > 2 and ws[-1] == 0 and ws[-2] != 0x03E00008 and not rom.is_jump(ws[-2]):
            ws.pop()
        return s, ws
