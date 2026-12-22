"""decomp.py: the decompilation this port was forked from, as globals.py and assets.py read it.

What the port needs of it is where the console had each thing (config/us and the addresses the
sources give their functions) and how large the game's own source has it (src, include). Both are
taken at the commit src/FORKED-FROM names, so that work going on there does not change this
build: from the repository's history when the files now there are not that commit's, else as
they lie. A name given to something since then is known too.
"""
import csv
import io
import os
import re
import subprocess
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(HERE)
ROOT = os.path.dirname(PORT)
sys.path.insert(1, os.path.join(ROOT, 'tools'))
import rom as R  # noqa: E402  (the cartridge's layout, which one it is, and how names are written)

PARTS = ('src', 'include', 'config/us')
TEXT_LO, BSS_LO, BSS_HI = R.BASE, R.BSS_S, R.BSS_E
TEXT_HI = 0x800D7780                # the microcode begins
DATA_LO = R.DATA_S                  # and ends; the game's initialised data
ROM_PATH, SHA1 = R.ROM_PATH, R.SHA1


def off(va):
    """where the cartridge has an address of the program"""
    return va - R.BASE + R.ROMOFF


def _git(*a):
    try:
        return subprocess.run(('git', '-C', ROOT) + a, capture_output=True)
    except OSError:
        return subprocess.CompletedProcess(a, 127, b'', b'')


def commit():
    return open(os.path.join(PORT, 'src', 'FORKED-FROM'), encoding='utf-8').read().strip()


def tree(out):
    """the folder that holds src, include and config/us as they were when the fork was made"""
    c = commit()
    if _git('cat-file', '-e', c + '^{commit}').returncode:
        return ROOT                             # (no history here: a release's sources)
    if not _git('diff', '--quiet', c, '--', *PARTS).returncode:
        return ROOT
    at = os.path.join(out, 'decomp-' + c[:12])
    if not os.path.isdir(at):
        t = _git('archive', '--format=tar', c, *PARTS)
        if t.returncode:
            sys.exit('decomp: %s' % t.stderr.decode().strip())
        tmp = '%s.%d' % (at, os.getpid())
        with tarfile.open(fileobj=io.BytesIO(t.stdout)) as f:
            f.extractall(tmp)
        try:
            os.rename(tmp, at)
        except OSError:                         # (another build was first)
            subprocess.run(['rm', '-rf', tmp])
    return at


def sources(top, ext=('.c',)):
    out = []
    for dp, _, fn in os.walk(os.path.join(top, 'src')):
        out += [os.path.join(dp, f) for f in fn if f.endswith(ext)]
    return sorted(out)


class Names:
    """va: {name: address}, name: {address: name}"""
    def __init__(self, top):
        self.va, self.name = {}, {}
        self.files = []
        for t in dict.fromkeys((top, ROOT)):
            for n, a in self.read(t):
                if n not in self.va:
                    self.va[n] = a
                    self.name.setdefault(a, n)

    def read(self, top):
        c = os.path.join(top, 'config', 'us')
        d = os.path.join(c, 'symbols.d')
        for f in [os.path.join(c, 'symbols.csv')] + sorted(os.path.join(d, f) for f in os.listdir(d) if f.endswith('.csv')):
            self.files.append(f)
            for r in csv.DictReader(open(f, encoding='utf-8')):
                if re.match(r'0x[0-9A-Fa-f]{8}$', r.get('addr') or '') and r.get('name'):
                    yield r['name'].strip(), int(r['addr'], 16)
        for f in sources(top, ('.c', '.s')):
            self.files.append(f)
            for m in R.TAG.finditer(open(f, encoding='latin-1').read()):
                yield m.group(3), int(m.group(2), 16)

    def address(self, name):
        if name in self.va:
            return self.va[name]
        m = R.ADDR_NAME.match(name)
        return int(m.group(1), 16) if m else None

    def of(self, va, code=False):
        return self.name.get(va) or ('func_%08X' if code else 'D_%08X') % va
