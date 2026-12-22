#!/usr/bin/env python3
"""outside.py: which of the game's variables lie outside of a race's state (outside.txt).

    python3 native/tools/outside.py FILE...     the files, each with the flags it is compiled with

For build.sh: a file of src that is not outside gets include/racestate.h before everything
else, which puts its variables into the race's memory. globals.py asks for the variables
that are the game's own (outside_names).
"""
import fnmatch
import os
import re
import sys

PORT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def rules():
    files, names = [], set()
    for line in open(os.path.join(PORT, 'tools', 'outside.txt'), encoding='utf-8'):
        word = line.split('#')[0].split()
        if word:
            if len(word) != 2 or word[0] not in ('file', 'name'):
                sys.exit('outside.txt: ' + line)
            files.append(word[1]) if word[0] == 'file' else names.add(word[1])
    return files, names


def sources():
    for at, _, files in os.walk(os.path.join(PORT, 'src')):
        for f in files:
            if f.endswith('.c'):
                yield os.path.relpath(os.path.join(at, f), PORT).replace(os.sep, '/')


def is_outside(path, files):
    return any(fnmatch.fnmatch(path, p) for p in files)


def outside_names(known):
    """of the variables known, those outside: named, or used by files outside alone"""
    files, names = rules()
    within, without = set(), set()
    for path in sources():
        text = open(os.path.join(PORT, path), encoding='utf-8').read()
        words = set(re.findall(r'\w+', re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)))
        (without if is_outside(path, files) else within).update(words)
    for n in names - set(known):
        sys.exit('outside.txt: the game has no variable %s' % n)
    return {n for n in known if n in names or (n in without and n not in within)}


def main():
    files, _ = rules()
    for f in sys.argv[1:]:
        path = os.path.relpath(os.path.abspath(f), PORT).replace(os.sep, '/')
        if path.startswith('src/') and not is_outside(path, files):
            f += '\t-include\t' + os.path.relpath(os.path.join(PORT, 'include', 'racestate.h'))
        print(f)


if __name__ == '__main__':
    main()
