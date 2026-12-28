# SPDX-License-Identifier: GPL-3.0-or-later
"""Icon pictures in MagicWB and GlowIcons style, drawn from scratch. Needs Pillow.

magicwb(kind) and glow(kind) return the normal and the selected picture;
kind is tool, drawer or project.
"""
from PIL import Image, ImageChops, ImageDraw

# ---- MagicWB: 8 fixed pens, light from the top left ----
MWB = [(149, 149, 149), (0, 0, 0), (255, 255, 255), (59, 103, 162),
       (123, 123, 123), (175, 175, 175), (170, 144, 124), (255, 169, 151)]
MW, MH = 54, 44


def mwb_tile(d, x, y, face):
    """Tile of 21 x 30 pixels: ivory face, salmon and brown base."""
    d.rectangle((x + 2, y + 3, x + 22, y + 31), fill=1)                     # shadow
    d.rectangle((x, y, x + 20, y + 29), fill=6, outline=1)
    d.line((x + 1, y + 27, x + 18, y + 27), fill=7)
    d.rectangle((x + 1, y + 1, x + 18, y + 25), fill=2)
    d.line((x + 18, y + 2, x + 18, y + 25), fill=5)
    d.line((x + 2, y + 25, x + 18, y + 25), fill=5)
    d.point([(x, y), (x + 20, y), (x, y + 29), (x + 20, y + 29)], fill=4)
    if face == 'dragon':
        d.rectangle((x + 4, y + 8, x + 15, y + 15), outline=3)
        d.rectangle((x + 5, y + 9, x + 14, y + 14), outline=3)
        d.rectangle((x + 9, y + 4, x + 10, y + 22), fill=3)
        d.line((x + 16, y + 9, x + 16, y + 16), fill=5)
        d.line((x + 5, y + 16, x + 8, y + 16), fill=5)
        d.line((x + 11, y + 16, x + 16, y + 16), fill=5)
        d.line((x + 11, y + 17, x + 11, y + 22), fill=5)
    else:
        for cx, cy, c in ((5, 6, 3), (14, 6, 3), (9, 13, 7), (5, 20, 3), (14, 20, 3)):
            d.rectangle((x + cx - 2, y + cy - 1, x + cx + 2, y + cy + 1), fill=c)
            d.rectangle((x + cx - 1, y + cy - 2, x + cx + 1, y + cy + 2), fill=c)
            d.point((x + cx, y + cy), fill=2)


def bevel(d, box, up=True):
    a, b, c, e = box
    d.line((a, e, a, b, c, b), fill=2 if up else 1)
    d.line((a + 1, e, c, e, c, b + 1), fill=1 if up else 2)


def magicwb(kind):
    out = []
    for selected in (False, True):
        im = Image.new('P', (MW, MH), 0)
        im.putpalette(sum((list(c) for c in MWB), []))
        d = ImageDraw.Draw(im)
        if kind == 'drawer':
            mwb_tile(d, 7, 1, 'dots')
            mwb_tile(d, 26, 0, 'dragon')
            d.rectangle((0, 19, MW - 1, MH - 1), fill=3 if selected else 5)
            for y in range(21, MH - 2, 2):                                    # brushed front
                d.line((2, y, MW - 3, y), fill=3 if selected else 0)
            bevel(d, (0, 19, MW - 1, MH - 1), not selected)
            bevel(d, (4, 23, MW - 5, MH - 5), selected)
            d.rectangle((19, 29, 34, 34), fill=6, outline=1)                  # handle
            d.line((20, 30, 33, 30), fill=7)
            d.line((20, 35, 35, 35), fill=4)
        else:
            for y in range(MH):
                for x in range(MW):
                    im.putpixel((x, y), 3 if selected else (4 if (x + y) & 1 else 0))
            bevel(d, (0, 0, MW - 1, MH - 1), not selected)
            if kind == 'tool':
                mwb_tile(d, 5, 9, 'dots')
                mwb_tile(d, 26, 4, 'dragon')
            else:
                d.rectangle((14, 6, 43, 40), fill=1)
                d.polygon([(11, 3), (33, 3), (40, 10), (40, 38), (11, 38)], fill=2, outline=1)
                d.polygon([(33, 3), (33, 10), (40, 10)], fill=5, outline=1)
                for y in range(14, 36, 4):
                    d.line((15, y, 35 if y % 8 else 29, y), fill=3)
        out.append(im)
    return out


# ---- GlowIcons: many colours, slight perspective, dark outline, yellow glow when selected ----
GS, SS = 50, 8                      # size, supersampling


def quad(p, u, v):
    (ax, ay), (bx, by), (cx, cy), (dx, dy) = p                               # tl tr br bl
    return ((ax * (1 - u) + bx * u) * (1 - v) + (dx * (1 - u) + cx * u) * v,
            (ay * (1 - u) + by * u) * (1 - v) + (dy * (1 - u) + cy * u) * v)


def poly(d, p, points, fill):
    d.polygon([tuple(c * SS for c in quad(p, u, v)) for u, v in points], fill=fill)


def rounded(r=0.09):
    from math import cos, pi, sin
    pts = []
    for cx, cy, a in ((1 - r, r, -90), (1 - r, 1 - r, 0), (r, 1 - r, 90), (r, r, 180)):
        pts += [(cx + r * cos((a + t) * pi / 180), cy + r * sin((a + t) * pi / 180)) for t in range(0, 91, 15)]
    return pts


def gradient(top, bottom):
    g = Image.new('RGB', (1, GS))
    for y in range(GS):
        g.putpixel((0, y), tuple(int(a + (b - a) * y / (GS - 1)) for a, b in zip(top, bottom)))
    return g.resize((GS * SS, GS * SS))


def paint(im, p, points, top, bottom):
    m = Image.new('L', im.size)
    poly(ImageDraw.Draw(m), p, points, 255)
    im.paste(gradient(top, bottom), (0, 0), m)


def glow_tile(im, p, depth, face):
    d = ImageDraw.Draw(im)
    dx, dy = depth
    steps = 40
    for k in range(steps, -1, -5):                                             # dark edge towards the tile behind
        q = [((x + dx * k / steps) * SS, (y + dy * k / steps) * SS) for x, y in p]
        d.line(q + q[:2], fill=(44, 38, 34), width=int(1.3 * SS), joint='curve')
    for k in range(steps, 0, -1):                                             # jade back, ivory front
        f = k / steps
        q = [(x + dx * f, y + dy * f) for x, y in p]
        shade = 1 - 0.35 * f
        c = (22, 120, 70) if f > 0.5 else (226, 212, 176)
        poly(d, q, rounded(), tuple(int(v * shade) for v in c))
    paint(im, p, rounded(), (255, 255, 250), (232, 224, 200))
    if face == 'dragon':
        red = (206, 24, 28)
        for a, b, c, e in ((.2, .27, .8, .36), (.2, .53, .8, .62), (.2, .27, .31, .62), (.69, .27, .8, .62),
                           (.44, .12, .56, .89)):
            poly(d, p, [(a, b), (c, b), (c, e), (a, e)], red)
    else:
        from math import cos, pi, sin
        for cx, cy, c in ((.27, .2, (24, 120, 62)), (.73, .2, (30, 74, 170)), (.5, .5, (206, 24, 28)),
                          (.27, .8, (30, 74, 170)), (.73, .8, (24, 120, 62))):
            for r, col in ((1, c), (.42, (255, 250, 236))):
                poly(d, p, [(cx + .16 * r * cos(t * pi / 12), cy + .115 * r * sin(t * pi / 12))
                            for t in range(24)], col)


def finish(im):
    """Down to icon size, dark outline, one bit transparency; plus the glowing version."""
    small = im.resize((GS, GS), Image.Resampling.BOX)
    mask = small.getchannel('A').point(lambda v: 255 if v >= 110 else 0)
    flat = Image.new('RGBA', small.size, (30, 26, 24, 255))
    flat.alpha_composite(small)                                               # edges fade to dark
    rings = [mask]
    for _ in range(4):
        m = rings[-1]
        grown = m
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            grown = ImageChops.lighter(grown, ImageChops.offset(m, dx, dy))
        rings.append(grown)
    normal = Image.new('RGBA', small.size)
    normal.paste((24, 20, 18, 255), (0, 0), rings[1])
    normal.paste(flat, (0, 0), mask)
    selected = Image.new('RGBA', small.size)
    for ring, c in ((4, (255, 176, 40)), (3, (255, 216, 72)), (2, (255, 246, 160))):
        selected.paste(c + (255,), (0, 0), rings[ring])
    selected.paste((24, 20, 18, 255), (0, 0), rings[1])
    bright = flat.convert('RGB').point(lambda v: min(255, int(v * 1.06 + 8))).convert('RGBA')
    selected.paste(bright, (0, 0), mask)
    return [normal, selected]


def glow(kind):
    im = Image.new('RGBA', (GS * SS, GS * SS))
    d = ImageDraw.Draw(im)
    if kind == 'tool':
        glow_tile(im, [(6, 12), (23, 7), (26, 34), (9, 40)], (3.5, 4), 'dots')
        glow_tile(im, [(21, 9), (39, 6), (41, 35), (23, 39)], (3.5, 4), 'dragon')
    elif kind == 'drawer':
        back = [(10, 19), (43, 13), (43, 28), (10, 34)]
        poly(d, back, [(0, 0), (1, 0), (1, 1), (0, 1)], (92, 52, 24))
        glow_tile(im, [(12, 9), (25, 6), (26, 27), (13, 30)], (2, 2), 'dots')
        glow_tile(im, [(25, 7), (38, 5), (39, 26), (26, 29)], (2, 2), 'dragon')
        side = [(34, 27), (43, 15), (43, 32), (35, 44)]
        paint(im, side, [(0, 0), (1, 0), (1, 1), (0, 1)], (150, 92, 48), (104, 58, 28))
        front = [(5, 25), (35, 27), (35, 45), (6, 42)]
        paint(im, front, [(0, 0), (1, 0), (1, 1), (0, 1)], (226, 160, 96), (156, 92, 44))
        poly(d, front, [(0, 0), (1, 0), (1, .07), (0, .07)], (250, 206, 150))
        poly(d, front, [(.07, .17), (.93, .17), (.93, .88), (.07, .88)], (134, 78, 38))
        inner = [quad(front, u, v) for u, v in ((.1, .22), (.93, .22), (.93, .88), (.1, .88))]
        paint(im, inner, [(0, 0), (1, 0), (1, 1), (0, 1)], (214, 146, 84), (170, 104, 54))
        poly(d, front, [(.33, .45), (.7, .45), (.7, .7), (.33, .7)], (92, 60, 16))
        poly(d, front, [(.31, .4), (.68, .4), (.68, .62), (.31, .62)], (250, 210, 96))
    else:
        sheet = [(11, 7), (36, 5), (39, 42), (14, 44)]
        poly(d, [(x + 1.5, y + 1) for x, y in sheet], [(0, 0), (.75, 0), (1, .18), (1, 1), (0, 1)], (150, 146, 140))
        paint(im, sheet, [(0, 0), (.75, 0), (1, .18), (1, 1), (0, 1)], (255, 255, 255), (222, 226, 236))
        poly(d, sheet, [(.75, 0), (.76, .18), (1, .18)], (176, 184, 204))
        for i in range(6):
            v = .3 + i * .11
            poly(d, sheet, [(.12, v), (.55 if i > 2 else .85, v), (.55 if i > 2 else .85, v + .035), (.12, v + .035)],
                 (84, 100, 140))
        glow_tile(im, [(27, 25), (38, 23.5), (39.5, 39), (28.5, 41)], (2, 2.2), 'dragon')
    return finish(im)


if __name__ == '__main__':                                                    # preview sheet
    import sys
    z = 4
    kinds = ('tool', 'drawer', 'project')
    sheet = Image.new('RGB', (6 * 60 * z, 2 * 56 * z), (149, 149, 149))
    for r, f in enumerate((magicwb, glow)):
        for i, k in enumerate(kinds):
            for j, p in enumerate(f(k)):
                p = p.convert('RGBA')
                sheet.paste(p.resize((p.width * z, p.height * z), 0), ((i * 2 + j) * 60 * z + 12, r * 56 * z + 12),
                            p.resize((p.width * z, p.height * z), 0))
    sheet.save(sys.argv[1])
