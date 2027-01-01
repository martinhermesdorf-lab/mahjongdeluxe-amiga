# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes src/levels.h: the turtle and the formations of level_shapes.py, sorted from easy to hard.
No imported level input. Python 3, no packages; takes about a minute."""
import random
from math import floor
from pathlib import Path
from level_shapes import DRAWN, SHAPES

GROUPS = (70, 70, 60)   # easy, medium, hard; also in src/main.c and src/mahjong.c

def turtle():
    """Traditional turtle: 84 body tiles, three protrusions, 36+16+4+1."""
    p = {(2*x+4, 2*y, 0) for y, w in enumerate([12, 8, 10, 12, 12, 10, 8, 12]) for x in range((12-w)//2, (12+w)//2)}
    p.update([(2, 7, 0), (28, 7, 0), (30, 7, 0)])
    for z, w in [(1, 6), (2, 4), (3, 2)]:
        p.update((16-w+2*x, 8-w+2*y, z) for x in range(w) for y in range(w))
    p.add((15, 7, 4))
    left = min(x for x, y, z in p)
    return tuple(sorted((x-left, y, z) for x, y, z in p))

def drawn(kind, art):
    """Heights by position of a picture."""
    rows = art.split('/'); w = max(len(r.lstrip('>')) for r in rows); h = {}
    for r, row in enumerate(rows):
        for c, ch in enumerate(row.lstrip('>')):
            if ch == '.': continue
            x = 2*c + row.startswith('>')
            h[x, 2*r] = int(ch)
            if kind: h[(4*w-2 if kind == 'M' else 4*w-4) - x, 2*r] = int(ch)
    return h

def shaped(w, h, inside, tiles, mode='r'):
    """Fill every row (or column) of a shape with tiles, centred in each stretch of the shape."""
    out = {}; columns = mode == 'c'; n = 8
    length, lines = (h, w) if columns else (w, h)
    for b in range(0, lines-1, 2):
        on = [inside(b+1, (i+.5)/n) if columns else inside((i+.5)/n, b+1) for i in range(length*n)]
        i = last = 0
        while i < len(on):
            if not on[i]: i += 1; continue
            j = i
            while j < len(on) and on[j]: j += 1
            k = floor((j-i)/n/2 + .5); a = (i+j)/2/n - k
            a = max(last, floor(a+.5) if a < length/2-k else -floor(-a+.5))
            for p in range(a, min(a+2*k, length-1), 2):
                x, y = (b, p) if columns else (p, b)
                out[x, y] = int(tiles(x+1, y+1)); last = p+2
            i = j
    return out

def finish(name, h):
    """Check a formation, make its number of tiles even and list the tiles."""
    for x, y in h:
        assert not any((x+a, y+b) in h for a in (-1, 0, 1) for b in (-1, 0, 1) if a or b), name + ': tiles overlap'
    left = min(x for x, y in h); top = min(y for x, y in h)
    h = {(x-left, y-top): v for (x, y), v in h.items()}
    w = max(x for x, y in h); d = max(y for x, y in h)
    assert w <= 31 and d <= 17, '%s: too large, %d x %d' % (name, w, d)   # limits of free_begin in mahjong.c
    if sum(h.values()) % 2: h[min(h, key=lambda p: (abs(2*p[0]-w) + abs(2*p[1]-d), p))] += 1
    p = tuple(sorted((x, y, z) for (x, y), v in h.items() for z in range(v)))
    assert 40 <= len(p) <= 200 and max(z for x, y, z in p) < 8, '%s: %d tiles' % (name, len(p))
    return p

def likeness(p, q):
    """Common part of two outlines laid centre on centre, 0 to 1."""
    def cells(p):
        w = max(x for x, y, z in p)//2; d = max(y for x, y, z in p)//2
        return {(x+a-w, y+b-d) for x, y, z in p for a in (0, 1) for b in (0, 1)}
    a, b = cells(p), cells(q)
    return len(a & b)/len(a | b)

def left_over(p, games=40):
    """Average share of the tiles left when somebody takes any pair without thinking."""
    R = random.Random(1200); n = len(p); at = {t: i for i, t in enumerate(p)}
    near = [-1, 0, 1]
    above = [[at[x+a, y+b, k] for k in range(z+1, 8) for a in near for b in near if (x+a, y+b, k) in at] for x, y, z in p]
    west = [[at[x-2, y+b, z] for b in near if (x-2, y+b, z) in at] for x, y, z in p]
    east = [[at[x+2, y+b, z] for b in near if (x+2, y+b, z) in at] for x, y, z in p]
    def free(i, gone): return not gone[i] and all(gone[j] for j in above[i]) and (all(gone[j] for j in west[i]) or all(gone[j] for j in east[i]))
    total = 0
    for g in range(games):
        while True:   # faces that can be solved, as in create_solution_types
            gone = [False]*n; face = [0]*n
            for k in range(n//2):
                f = [i for i in range(n) if free(i, gone)]
                if len(f) < 2: break
                for i in R.sample(f, 2): face[i] = k % 34; gone[i] = True
            else: break
        gone = [False]*n; rest = n
        while rest:
            seen = {}; pairs = []
            for i in range(n):
                if free(i, gone):
                    pairs += [(i, j) for j in seen.get(face[i], [])]; seen.setdefault(face[i], []).append(i)
            if not pairs: break
            for i in R.choice(pairs): gone[i] = True
            rest -= 2
        total += rest/n
    return total/games

def main():
    forms = [(name, finish(name, drawn(kind, art))) for name, kind, art in DRAWN]
    forms += [(s[0], finish(s[0], shaped(*s[1:]))) for s in SHAPES]
    assert len(forms) == sum(GROUPS)-1, len(forms)
    pairs = sorted(((likeness(p, q), a, b) for i, (a, p) in enumerate(forms) for b, q in forms[:i]), reverse=True)
    print('most alike:', ', '.join('%s/%s %.2f' % (a, b, v) for v, a, b in pairs[:8]))
    assert pairs[0][0] < .86
    # Difficulty: the place by number of tiles and the place by what careless play leaves, together.
    left = {name: left_over(p) for name, p in forms}
    place = {}
    for key in (lambda f: len(f[1]), lambda f: left[f[0]]):
        for i, f in enumerate(sorted(forms, key=key)): place[f[0]] = place.get(f[0], 0) + i
    forms.sort(key=lambda f: (place[f[0]], f[0]))
    levels = [('Turtle', turtle())] + forms
    n = len(levels)
    with (Path(__file__).resolve().parents[1]/'src/levels.h').open('w') as f:
        f.write('/* Original level geometry: CC BY-SA 4.0, where rights exist. Written by tools/generate_levels.py. */\n#ifndef ORIGINAL_LEVELS_H\n#define ORIGINAL_LEVELS_H\n')
        f.write('static const unsigned char original_count[%d]={' % n + ','.join(str(len(p)) for _, p in levels) + '};\n')
        f.write('static const unsigned char original_xyz[%d][200][3]={\n' % n)
        for i, (name, p) in enumerate(levels): f.write('/* %d %s */\n{' % (i+1, name) + ','.join('{%d,%d,%d}' % t for t in p) + '},\n')
        f.write('};\n#endif\n')
    a = 0
    for g in GROUPS:
        part = levels[a:a+g]
        print('levels %d-%d: %d to %d tiles' % (a+1, a+g, min(len(p) for _, p in part), max(len(p) for _, p in part))); a += g

if __name__ == '__main__': main()
