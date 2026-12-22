#!/usr/bin/env python3
"""compile.py: compile what has changed, several files at a time.

    compile.py OUT_DIR < LIST        (build.sh and link.sh)

LIST has a line for each file: its source, then the flags it gets beside cc.sh's, all
separated by tabs. Its object is OUT_DIR/<the source's path with __ for />.o. It is made
again when the source, a header it includes (the compiler's own list, .d) or the way it
is compiled (.cmd: the flags, cc.sh, the compiler) is not what it was made with. CC, GFLAG
and JOBS (how many at a time, default one for each processor) come from the environment.
Every error is shown and any fails the build; warnings are in OUT_DIR/warnings.txt.
"""
import hashlib
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

PORT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def headers(dep):
    """the files a .d names"""
    try:
        text = open(dep, encoding='utf-8').read()
    except OSError:
        return None
    text = text.replace('\\\n', ' ').split(': ', 1)[-1]
    return [w.replace('\0', ' ') for w in text.replace('\\ ', '\0').split()]


def current(obj, cmd):
    try:
        made = os.stat(obj).st_mtime
        if open(obj + '.cmd', encoding='utf-8').read() != cmd:
            return False
        files = headers(obj + '.d')
        return bool(files) and all(os.stat(f).st_mtime <= made for f in files)
    except OSError:
        return False


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    cc = os.environ.get('CC') or 'clang'
    base = [os.path.join(PORT, 'cc.sh')]
    way = hashlib.sha256(open(base[0], 'rb').read())
    if os.path.isfile(cc):
        way.update(open(cc, 'rb').read())
    way.update((cc + '\0' + os.environ.get('GFLAG', '') + '\0' + os.environ.get('MACOSX_DEPLOYMENT_TARGET', '')).encode())
    way.update(subprocess.run([cc, '--version'], capture_output=True).stdout)
    jobs = [line.rstrip('\n').split('\t') for line in sys.stdin if line.strip()]

    def one(job):
        src, flags = job[0], [f for f in job[1:] if f]
        obj = os.path.join(out, src.replace('/', '__') + '.o')
        cmd = way.hexdigest() + '\n' + '\n'.join(flags) + '\n'
        warn = obj + '.err'
        if current(obj, cmd):
            return src, None, open(warn, encoding='utf-8').read() if os.path.exists(warn) else ''
        for f in (obj, obj + '.cmd'):
            if os.path.exists(f):
                os.remove(f)
        p = subprocess.run(base + flags + ['-MMD', '-MF', obj + '.d', '-c', src, '-o', obj], capture_output=True, text=True)
        open(warn, 'w', encoding='utf-8').write(p.stderr)
        if p.returncode == 0:
            open(obj + '.cmd', 'w', encoding='utf-8').write(cmd)
        return src, p.returncode, p.stderr

    with ThreadPoolExecutor(int(os.environ.get('JOBS') or os.cpu_count() or 4)) as pool:
        done = list(pool.map(one, jobs))
    failed = [(s, e) for s, r, e in done if r]
    for s, e in failed:
        lines = [x for x in e.split('\n') if 'error' in x][:8]
        print('FAIL %s\n%s' % (s, '\n'.join(lines or e.split('\n')[:8])), file=sys.stderr)
    open(os.path.join(out, 'warnings.txt'), 'w', encoding='utf-8').write(''.join(e for _, _, e in done))
    print('compile: %d files, %d compiled, %d failed' % (len(done), sum(r is not None for _, r, _ in done), len(failed)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
