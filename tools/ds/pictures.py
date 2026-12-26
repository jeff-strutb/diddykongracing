#!/usr/bin/env python3
"""The README's pictures of the DS game, drawn from the numbers progress.py measures (progress.py --write calls this).

Each is written twice into docs/ds/pictures, for a light page and for a dark one.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom  # noqa: E402

OUT = os.path.join(rom.ROOT, 'docs', 'ds', 'pictures')
WIDE = 860
FONT = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
# text, softer text, lines, box, byte exact, behaviour exact, neither
MODES = {
    'light': dict(ink='#191919', soft='#5f5f5f', line='#d0d0d0', box='#f6f6f6', exact='#257de0', equal='#f47230', none='#c4c4c4'),
    'dark': dict(ink='#efefef', soft='#a8a8a8', line='#3d3d3d', box='#1b1f24', exact='#338ced', equal='#e76624', none='#5a5a5a'),
}


def text(x, y, s, c, size=13, weight=400, anchor='start'):
    return f'<text x="{x:g}" y="{y:g}" fill="{c}" font-size="{size}" font-weight="{weight}" text-anchor="{anchor}">{s}</text>'


def key(x, y, colour, s, c):
    return f'<rect x="{x}" y="{y - 10}" width="11" height="11" rx="3" fill="{colour}"/>' + text(x + 17, y, s, c)


def picture(name, high, title, draw):
    os.makedirs(OUT, exist_ok=True)
    for mode, m in MODES.items():
        body = '\n'.join(draw(m))
        with open(os.path.join(OUT, f'{name}-{mode}.svg'), 'w', encoding='utf-8') as o:
            o.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDE} {high}" width="{WIDE}" height="{high}" role="img" '
                    f'font-family="{FONT}">\n<title>{title}</title>\n{body}\n</svg>\n')


def progress(T):
    """the figures, and one bar for all bytes"""
    whole = T['all'][1]
    share = {k: 100 * T[k][1] / whole for k in ('written', 'm1', 'exact', 'm2')}

    def draw(m):
        for i, (v, a, b) in enumerate([(f'{T["written"][0]:,}', 'functions written', f'of {T["all"][0]:,}'),
                                       (f'{share["m1"]:.1f}%', 'M1', 'byte exact or behaviour exact'),
                                       (f'{share["exact"]:.1f}%', 'Byte exact', f'{T["exact"][1]:,} of {whole:,} bytes'),
                                       (f'{share["m2"]:.1f}%', 'M2', 'byte exact and fully named')]):
            x = i * 220
            yield text(x, 38, v, m['ink'], 36, 600)
            yield text(x, 62, a, m['ink'], 14, 600)
            yield text(x, 81, b, m['soft'])
        x, parts = 0, [(share['exact'], m['exact']), (share['m1'] - share['exact'], m['equal']), (100 - share['m1'], m['none'])]
        parts = [p for p in parts if p[0] > 0.05]
        for n, colour in parts:
            w = (WIDE - 2 * (len(parts) - 1)) * n / 100
            yield f'<rect x="{x:.1f}" y="106" width="{w:.1f}" height="28" rx="4" fill="{colour}"/>'
            if w > 50:                                  # white on the blue, black on the orange and the grey
                yield text(x + 10, 125, f'{n:.1f}%', '#ffffff' if colour == m['exact'] else '#191919', 13, 600)
            x += w + 2
        yield key(0, 160, m['exact'], 'Byte exact', m['soft'])
        yield key(110, 160, m['equal'], 'Behaviour exact', m['soft'])
        if share['m1'] < 99.95:
            yield key(250, 160, m['none'], 'Not certified', m['soft'])
        yield text(WIDE, 160, 'share of the game code, in bytes', m['soft'], anchor='end')
    picture('progress', 170, f'{T["written"][0]:,} functions written, M1 {share["m1"]:.1f}%, byte exact {share["exact"]:.1f}%, M2 {share["m2"]:.1f}%', draw)


def areas(A):
    """the size of each area, and how much of it is byte exact"""
    rows = sorted(A.items(), key=lambda x: -x[1]['written'])
    left, right = 84, 780
    scale = (right - left) / rows[0][1]['written']

    def draw(m):
        yield key(left, 14, m['exact'], 'Byte exact', m['soft'])
        yield key(left + 110, 14, m['equal'], 'Behaviour exact', m['soft'])
        yield text(WIDE, 14, 'bytes', m['soft'], anchor='end')
        for i, (n, a) in enumerate(rows):
            y = 32 + i * 26
            yield text(left - 10, y + 13, n, m['ink'], anchor='end')
            e, w = a['exact'] * scale, a['written'] * scale
            rest = w - e > 0.5
            if rest:
                gap = min(2, (w - e) / 2)
                yield bar(e + gap + left, y, w - e - gap, m['equal'])
            yield f'<rect x="{left}" y="{y}" width="{e:.1f}" height="16" fill="{m["exact"]}"/>' if rest else bar(left, y, e, m['exact'])
            yield text(left + w + 8, y + 13, f'{a["written"]:,}', m['soft'], 12)
        yield f'<path d="M{left - .5} 28V{32 + len(rows) * 26 - 6}" stroke="{m["line"]}"/>'
    picture('areas', 32 + len(rows) * 26, 'Bytes of game code in each area, byte exact and behaviour exact', draw)


def bar(x, y, w, colour):
    """a bar whose far end is round"""
    r = min(4, w)
    return f'<path d="M{x:.1f} {y}h{w - r:.1f}q{r:.1f} 0 {r:.1f} {r:.1f}v{16 - 2 * r:.1f}q0 {r:.1f} {-r:.1f} {r:.1f}h{r - w:.1f}z" fill="{colour}"/>'


def proof(T):
    """how a function is certified"""
    def draw(m):
        def box(x, y, w, a, b, dot=None):
            yield f'<rect x="{x + .5}" y="{y + .5}" width="{w - 1}" height="55" rx="8" fill="{m["box"]}" stroke="{m["line"]}"/>'
            if dot:
                yield f'<rect x="{x + 14}" y="{y + 14}" width="11" height="11" rx="3" fill="{dot}"/>'
            yield text(x + (32 if dot else 14), y + 24, a, m['ink'], 14, 600)
            yield text(x + (32 if dot else 14), y + 43, b, m['soft'], 12)

        def arrow(way, x, y):
            yield f'<path d="{way}" fill="none" stroke="{m["soft"]}" stroke-width="1.5"/>'
            yield f'<path d="M{x} {y}l-8 -4.5v9z" fill="{m["soft"]}"/>'
        yield from box(0, 6, 190, "The ROM's function", 'from your own cartridge')
        yield from box(0, 136, 190, 'The C in src/ds', "the original's compiler")
        yield from box(256, 71, 170, 'Compare', 'every byte, in its place')
        yield from box(400, 162, 170, 'Run both', 'from the same states')
        yield from box(664, 6, 196, 'Byte exact', f'{T["exact"][0]:,} functions', m['exact'])
        yield from box(664, 162, 196, 'Behaviour exact', f'{T["m1"][0] - T["exact"][0]:,} functions', m['equal'])
        yield f'<path d="M190 34H223V164H190" fill="none" stroke="{m["soft"]}" stroke-width="1.5"/>'
        yield from arrow('M223 99H249', 256, 99)
        yield from arrow('M426 99H468V34H657', 664, 34)
        yield text(480, 26, 'all the same', m['soft'], 12)
        yield from arrow('M340 127V190H393', 400, 190)
        yield text(332, 162, 'any differs', m['soft'], 12, anchor='end')
        yield from arrow('M570 190H657', 664, 190)
        yield text(613, 182, 'no difference', m['soft'], 12, anchor='middle')
        yield text(0, 250, 'Running compares memory, calls, hardware writes and results, with at least 90% of the code reached.', m['soft'])
        yield text(0, 270, 'M1 counts both kinds. M2 counts the byte exact ones in which every address and field has a name.', m['soft'])
    picture('proof', 280, 'A function is byte exact when it compiles to the ROM, and behaviour exact when both do the same from the same states', draw)


def write(T, A):
    progress(T)
    areas(A)
    proof(T)
