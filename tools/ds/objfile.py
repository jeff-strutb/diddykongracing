"""Compile a DS source with mwccarm and read the object."""
import hashlib
import os
import re
import struct
import subprocess

import rom

TOOLS = os.path.join(rom.ROOT, 'tools', 'toolchains')
VERSION = os.environ.get('DKRDS_CC', '2.0/sp1p5')
FLAGS = '-proc arm946e -thumb -O4,p -enum int -char signed -lang c99 -interworking -gccext,on -nolink -msgstyle gcc'.split()
CACHE = os.path.join(rom.ROOT, 'build', 'ds', 'obj')


class CompileError(Exception):
    pass


def compiler(version=None):
    return [os.path.join(TOOLS, 'wibo'), os.path.join(TOOLS, 'mwccarm', *(version or VERSION).split('/'), 'mwccarm.exe')]


def headers():
    d = os.path.join(rom.ROOT, 'include', 'ds')
    return [os.path.join(d, f) for f in sorted(os.listdir(d))] if os.path.isdir(d) else []


def compile_file(path, version=None, flags=None):
    """-> Obj. The object is kept under build/ds/obj by a hash of the source, the headers and the flags."""
    fl = list(flags or FLAGS)
    if path.endswith('.cpp'):
        fl[fl.index('-lang') + 1] = 'c++'
        fl += ['-Cpp_exceptions', 'off', '-RTTI', 'off']
    text = open(path, 'rb').read()
    if os.environ.get('DKRDS_DEFINE'):                  # DS_NO_ASM: the C beside the assembly
        fl += ['-d', os.environ['DKRDS_DEFINE']]
    x = re.search(rb'/\*\s*@flags\s+(.*?)\s*\*/', text)
    if x:
        fl = fl + x.group(1).decode().split()
    x = re.search(rb'/\*\s*@compiler\s+(\S+)\s*\*/', text)     # the few sources the game built with another version
    version = version or os.environ.get('DKRDS_CC') or (x and x.group(1).decode()) or VERSION
    h = hashlib.sha1(repr((version, fl)).encode() + text + b''.join(open(q, 'rb').read() for q in headers())).hexdigest()[:20]
    os.makedirs(CACHE, exist_ok=True)
    o = os.path.join(CACHE, h + '.o')
    if not os.path.exists(o):
        tmp = os.path.join(CACHE, f'{h}.{os.getpid()}.o')
        r = subprocess.run(compiler(version) + fl + ['-i', os.path.join('include', 'ds'), '-c', os.path.relpath(path, rom.ROOT), '-o', os.path.relpath(tmp, rom.ROOT)],
                           cwd=rom.ROOT, capture_output=True, text=True, errors='replace', env={**os.environ, 'MWCIncludes': '.'})
        out = '\n'.join(x for x in (r.stdout + r.stderr).splitlines() if 'MWCIncludes' not in x and 'Usage Warning' not in x and x.strip('# '))
        if r.returncode or not os.path.exists(tmp):
            raise CompileError(out)
        os.replace(tmp, o)
    return Obj(open(o, 'rb').read())


class Obj:
    """funcs: name -> (section, offset, size, thumb); rel[section]: offset -> (type, symbol index, addend)"""

    def __init__(self, d):
        self.d = d
        off, = struct.unpack_from('<I', d, 32)
        n, sx = struct.unpack_from('<HH', d, 48)
        raw = [struct.unpack_from('<10I', d, off + 40 * i) for i in range(n)]
        st = raw[sx][4]
        s = lambda b, o: d[b + o:d.index(b'\0', b + o)].decode('latin-1')  # noqa: E731
        self.secs = [dict(name=s(st, r[0]), type=r[1], flags=r[2], off=r[4], size=r[5], link=r[6], info=r[7]) for r in raw]
        self.data = [d[x['off']:x['off'] + x['size']] if x['type'] != 8 else b'\0' * x['size'] for x in self.secs]
        self.syms, self.rel, self.funcs, self.marks = [], {}, {}, {}
        for x in self.secs:
            if x['type'] == 2:
                sb = self.secs[x['link']]['off']
                for o in range(x['off'], x['off'] + x['size'], 16):
                    nm, v, z, info, oth, sh = struct.unpack_from('<IIIBBH', d, o)
                    self.syms.append(dict(name=s(sb, nm), value=v, size=z, type=info & 15, bind=info >> 4, sec=sh))
        for x in self.secs:
            if x['type'] == 4:
                r = self.rel.setdefault(x['info'], {})
                for o in range(x['off'], x['off'] + x['size'], 12):
                    a, i, add = struct.unpack_from('<IIi', d, o)
                    r[a] = (i & 255, i >> 8, add)
        for y in self.syms:
            if y['name'] in ('$a', '$t', '$d') and y['sec'] < len(self.secs):
                self.marks.setdefault(y['sec'], []).append((y['value'], y['name']))
        for y in self.syms:
            if y['type'] in (2, 13) and y['name'][:1] != '$' and 0 < y['sec'] < len(self.secs):
                v = y['value'] & ~1
                mk = [k for a, k in sorted(self.marks.get(y['sec'], [])) if a <= v]
                self.funcs[y['name']] = (y['sec'], v, y['size'] or self.secs[y['sec']]['size'] - v,
                                         bool(y['value'] & 1) or y['type'] == 13 or (mk[-1] == '$t' if mk else True))
