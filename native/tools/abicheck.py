#!/usr/bin/env python3
"""abicheck.py: every function is called as it is defined.

A 32-bit console passed numbers, halves and pointers alike, so its game could declare a
function differently from its definition, or call one through a pointer of another type. A
64-bit host cannot. The compiler finds what a file says against include/functions.h; this
finds what no single file shows:

  - a function declared in a .c file, or in a header differently from its definition;
  - a prototype whose function nobody defines, and a function left out of functions.h;
  - a function made into a pointer of another type by a cast (the lists of objects and of
    things to draw take routines so) whose arguments the host passes differently, or whose
    record does not start as the record the caller has;
  - a record passed by its tag that the caller's file lays out differently from the
    file of the function.

(The tables of functions in the cartridge's data are checked by tools/globals.py.)

    python3 native/tools/abicheck.py        1 when it finds any

It needs libclang, as globals.py does.
"""
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import globals as G  # noqa: E402

K, C = G.K, G.C
FUNCTION = (K.FUNCTIONPROTO, K.FUNCTIONNOPROTO)


def layout(t):
    return t.get_size(), tuple((f.spelling, f.get_field_offsetof(), f.type.get_size()) for f in t.get_fields())


def function_type(t):
    """the function type behind a pointer to one, or None"""
    t = t.get_canonical()
    if t.kind == K.POINTER:
        t = t.get_pointee().get_canonical()
    return t if t.kind in FUNCTION else None


def tags(t):
    """for each argument the record it points at, or None"""
    out = []
    for a in t.argument_types() if t.kind == K.FUNCTIONPROTO else ():
        a = a.get_canonical()
        p = a.get_pointee().get_canonical() if a.kind == K.POINTER else a
        out.append(p.get_declaration().spelling if p.kind == K.RECORD else None)
    return out


def starts_as(mine, theirs):
    """whether a record begins with the fields of another, up to that one's room for the rest (work)"""
    for a, b in zip(mine[1], theirs[1]):
        if b[0] == 'work':
            return True
        if a != b:
            return False
    return len(mine[1]) >= len(theirs[1]) or theirs[1][len(mine[1])][0] == 'work'


def inner(c):
    """an expression without its brackets and silent conversions"""
    while c.kind in (C.UNEXPOSED_EXPR, C.PAREN_EXPR, C.UNARY_OPERATOR):
        kids = list(c.get_children())
        if len(kids) != 1:
            break
        c = kids[0]
    return c


def scan(path):
    tu = G.parse(path, G.target())
    records, protos, defs, refs, casts = {}, [], {}, {}, []
    for c in tu.cursor.get_children():
        f = c.location.file.name if c.location.file else ''
        if not f.startswith(G.PORT) or f.startswith(os.path.join(G.HERE, 'include')):
            continue
        if c.kind in (C.STRUCT_DECL, C.UNION_DECL) and c.is_definition():
            records[c.type.get_canonical().get_declaration().spelling] = layout(c.type.get_canonical())
        if c.kind != C.FUNCTION_DECL:
            continue
        static = c.storage_class == G.ci.StorageClass.STATIC
        row = (G.rel(f), c.location.line, G.signature(c.type), tags(c.type.get_canonical()))
        if not c.is_definition():
            if not static:
                protos.append((c.spelling,) + row)
            continue
        if not static:
            defs[c.spelling] = row
        if f != tu.spelling:
            continue
        for e in c.walk_preorder():
            if e.kind == C.DECL_REF_EXPR and e.referenced and e.referenced.kind == C.FUNCTION_DECL:
                refs.setdefault(e.spelling, e.location.line)
            elif e.kind == C.CSTYLE_CAST_EXPR:
                to = function_type(e.type)
                kids = [k for k in e.get_children() if k.kind.is_expression()]
                if not to or not kids:
                    continue
                x = inner(kids[-1])
                fr = function_type(x.type)
                if fr and fr != to:
                    casts.append((e.location.line, x.spelling or 'a pointer', G.signature(to), G.signature(fr), tags(to), tags(fr)))
    return G.rel(path), records, protos, defs, refs, casts


def main():
    bad = []
    with ProcessPoolExecutor() as ex:
        files = list(ex.map(scan, G.sources(), chunksize=2))
    where, records = {}, {}
    for path, recs, _, defs, _, _ in files:
        records[path] = recs
        for n, row in defs.items():
            if n in where and where[n][0] != row[0]:
                bad.append('%s is defined in %s and in %s' % (n, where[n][0], row[0]))
            where[n] = row
    platform = ''
    for dp, _, fn in os.walk(os.path.join(G.PORT, 'platform')):
        platform += ''.join(open(os.path.join(dp, f), encoding='utf-8', errors='replace').read()
                            for f in fn if f.endswith(('.c', '.m')))
    libc = set()                                # the C library's, by the names tools/include has
    for f in os.listdir(os.path.join(G.HERE, 'include')):
        libc |= set(re.findall(r'\b(\w+)\(', open(os.path.join(G.HERE, 'include', f), encoding='utf-8').read()))
    seen, listed = set(), set()
    for path, _, protos, _, refs, casts in files:
        for name, f, line, sig, _ in protos:
            if (name, f, line) in seen:
                continue
            seen.add((name, f, line))
            if f.endswith('functions.h'):
                listed.add(name)
            d = where.get(name)
            if d and sig != d[2]:
                bad.append('%s:%d: %s declared %s; defined %s in %s:%d' % (f, line, name, sig, d[2], d[0], d[1]))
            elif d and f.endswith('.c') and f != d[0]:
                bad.append('%s:%d: %s declared here; include/functions.h has it' % (f, line, name))
            elif not d and name not in libc and f.startswith(('src', 'include', 'convert')) and not re.search(
                    r'^[A-Za-z_][^\n;]*\b%s\s*\([^;]*?\)\s*\{' % name, platform, re.M):
                if any(name in x[4] for x in files):
                    bad.append('%s:%d: %s declared and called, and nobody defines it' % (f, line, name))
                elif f.endswith('functions.h'):
                    bad.append('%s:%d: %s declared, and nobody defines it' % (f, line, name))
        for name, line in refs.items():
            d = where.get(name)
            if not d or d[0] == path:
                continue
            for tag in {t for t in d[3] if t}:
                a, b = records[path].get(tag), records.get(d[0], {}).get(tag)
                if a and b and a != b:
                    bad.append('%s:%d: %s takes a %s, which %s lays out differently' % (path, line, name, tag, d[0]))
        for line, name, to, fr, t0, t1 in casts:
            if to != fr:
                bad.append('%s:%d: %s is %s and is made a pointer to %s' % (path, line, name, fr, to))
                continue
            home = records.get(where[name][0]) if name in where else None
            for a, b in zip(t0, t1):
                if a and b and a != b:
                    ra = records[path].get(a)
                    rb = records[path].get(b) or (home or {}).get(b)
                    if ra and rb and not starts_as(rb, ra):
                        bad.append('%s:%d: %s takes a %s, which does not start as the %s it is given' % (path, line, name, b, a))
    for n, d in sorted(where.items()):
        if n not in listed and d[0].startswith('src'):
            bad.append('%s:%d: %s is not in include/functions.h (tools/fork.py --protos)' % (d[0], d[1], n))
    for b in sorted(set(bad)):
        print(b)
    print('abicheck: %d functions, %d found wrong' % (len(where), len(set(bad))))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
