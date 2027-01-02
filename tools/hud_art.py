#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The header of the board: pictures for its two lines and the letters of its texts.

Writes assets/hud{b,d}{r,t}.rgb (first line; b English, d German; r relax mode, t timed mode with
a frame for the difficulty), assets/hud2.rgb (second line), each 1488 x 92, and assets/hudfont.mask
(16 x 7 cells of 24 x 48, order of Glyph() in src/main.c). Places and widths are those of
HudButton() and DrawHeader() there. Run from the repository root; needs Pillow, numpy and
DejaVu Sans Mono Bold. Afterwards run tools/aga_palettes.py and tools/aga_pack.py.
"""
from pathlib import Path
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from generate_tiles import unpack

W, H, S = 744, 46, 8                                   # size in the coordinates of the game, supersampling
OUT = (W * 2, H * 2)
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'
GOLD, LIGHT, DARK, INK = (214, 158, 74), (255, 224, 150), (104, 62, 20), (26, 12, 14)
JADE = (62, 158, 118)
LABELS = {'b': ('H HINT', 'U UNDO', 'S SHUFFLE', 'ESC MENU'), 'd': ('H TIPP', 'U ZURÜCK', 'S MISCHEN', 'ESC MENÜ')}


def marble(low, high, offset):
    """the marble of the menus in other colours, mirrored so that no seam shows"""
    im = Image.open('tools/marble-source.png').convert('L').crop((30, 270, 120, 1190)).rotate(90, expand=True)
    im = im.resize((W * 2, 168), Image.Resampling.BICUBIC).crop((0, offset, W * 2, offset + H * 2))
    v = np.asarray(im, np.float32)
    v = np.clip((v - np.percentile(v, 3)) / (np.percentile(v, 99.3) - np.percentile(v, 3)), 0, 1)[..., None] ** 1.15
    a = np.array(low) * (1 - v) + np.array(high) * v
    a *= (1.08 - .22 * np.abs(np.linspace(-1, 1, H * 2)) ** 2)[:, None, None]
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((W * S, H * S), Image.Resampling.BICUBIC)


class Pen:
    """draws in the coordinates of the game"""
    def __init__(self, im): self.im, self.d = im, ImageDraw.Draw(im)
    def s(self, p): return [round(v * S) for v in p]
    def line(self, pts, w, c):
        for (a, b), (e, f) in zip(pts, pts[1:]):
            self.d.rectangle(self.s((min(a, e) - w / 2, min(b, f) - w / 2, max(a, e) + w / 2, max(b, f) + w / 2)), fill=c)
    def gold(self, pts, w=1.3):
        self.line([(x + .5, y + .6) for x, y in pts], w + .5, INK)
        self.line(pts, w, GOLD)
        self.line([(x - w * .22, y - w * .22) for x, y in pts], w * .42, LIGHT)
    def box(self, x, y, w, h, r, c): self.d.rounded_rectangle(self.s((x, y, x + w, y + h)), round(r * S), fill=c)
    def text(self, x, y, t, size, c, shadow=None):
        """every letter 9 wide from x on, middle of the capitals at y"""
        f = ImageFont.truetype(FONT, round(size * S))
        for i, ch in enumerate(t):
            for dx, col in ((.7, shadow), (0, c)):
                if col: self.d.text(((x + 9 * i + 4.5 + dx) * S, (y + size * .365 + dx) * S), ch, font=f, fill=col, anchor='ms')


def mirrored(pts, mx, my): return [(W - x if mx else x, H - y if my else y) for x, y in pts]


def frame(p):
    for y in (0, H): p.line([(0, y), (W, y)], 1.4, INK)
    for x in (0, W): p.line([(x, 0), (x, H)], 1.4, INK)
    p.gold([(1.6, 1.6), (W - 1.6, 1.6), (W - 1.6, H - 1.6), (1.6, H - 1.6), (1.6, 1.6)], 1.5)
    p.line([(13, 4.4), (W - 13, 4.4)], .5, GOLD); p.line([(13, H - 4.4), (W - 13, H - 4.4)], .5, GOLD)
    for mx in (0, 1):
        for my in (0, 1):
            m = lambda q: mirrored(q, mx, my)
            p.gold(m([(1.6, 13), (5, 13), (5, 9), (9, 9), (9, 5), (13, 5), (13, 1.6)]), 1.1)
            x, y = m([(4.4, 4.4)])[0]
            p.box(x - 2.1, y - 2.1, 4.2, 4.2, .6, DARK); p.box(x - 1.5, y - 1.5, 3, 3, .4, JADE); p.box(x - 1.2, y - 1.2, 1.2, 1.2, .3, (150, 226, 186))


def tile(im, index, x, y, h):
    t = unpack('assets/tileset2.dat')[index]
    w = round(h * .8 * S); h = round(h * S)
    t = t.resize((w, h), Image.Resampling.LANCZOS)
    sh = Image.new('RGBA', im.size); sh.paste((0, 0, 0, 150), (round(x * S) + S, round(y * S) + S), t.getchannel('A'))
    im.paste(sh.convert('RGB'), (0, 0), sh.getchannel('A').filter(ImageFilter.GaussianBlur(S * .7)))
    im.paste(t, (round(x * S), round(y * S)), t)


def button(p, x, w, label):
    key, word = label.split(' '); k = 9 * len(key) + 10; y, h = 7, 29
    p.box(x + .8, y + 1.6, w, h + 4, 3.5, INK)
    p.box(x - .8, y - .8, w + 1.6, h + 5.2, 3.6, DARK); p.box(x - .4, y - .4, w + .8, h + 4.4, 3.2, GOLD)
    p.box(x + .4, y + 4, w - .8, h - .4, 2.8, (24, 82, 60)); p.box(x + .4, y + 3, w - .8, h - 2, 2.8, (52, 128, 94))
    p.box(x + .4, y + .4, w - .8, h - 1.4, 2.8, (255, 252, 232)); p.box(x + 1.4, y + 1.4, w - 2.6, h - 3.2, 2.2, (238, 228, 196))
    p.line([(x + k, y + 1), (x + k, y + h - 1.6)], .8, (176, 160, 118)); p.line([(x + k + .8, y + 1), (x + k + .8, y + h - 1.6)], .5, (255, 252, 236))
    p.box(x + 2.8, y + 5, k - 5, h - 11.4, 1.8, (112, 158, 130)); p.box(x + 3.5, y + 5.7, k - 6.4, h - 12.8, 1.3, (248, 241, 216))
    p.text(x + 5, y + 13.8, key, 14, (28, 84, 62)); p.text(x + k + 5.5, y + 13.8, word, 14.4, (24, 72, 54))


def plate(p, x, y, w, h):
    """frame for the difficulty"""
    p.box(x, y, w, h, .1, (74, 14, 24))
    p.gold([(x, y), (x + w, y), (x + w, y + h), (x, y + h), (x, y)], 1)
    for mx in (0, 1):
        for my in (0, 1):
            q = [(a if not mx else 2 * x + w - a, b if not my else 2 * y + h - b) for a, b in
                 ((x, y + 6.5), (x + 3.2, y + 6.5), (x + 3.2, y + 3.2), (x + 6.5, y + 3.2), (x + 6.5, y))]
            p.gold(q, .7)


def cloud(im, cx, cy, flip):
    """a curled cloud with a tail, pointing away from the text"""
    L = Image.new('RGBA', (62 * S, 34 * S)); d = ImageDraw.Draw(L)
    puffs = [(30, 20, 7), (38, 14, 8.5), (47, 18, 7), (40, 22, 6), (23, 23, 4.5), (52, 23, 4)]
    tail = [(4, 25.5), (12, 23.2), (20, 22), (52, 25), (52, 27), (20, 27.4), (12, 26.6)]
    def shape(grow, col, up=0):
        for x, y, r in puffs: d.ellipse([(x - r - grow) * S, (y - r - grow - up) * S, (x + r + grow) * S, (y + r + grow - up) * S], fill=col)
        d.polygon([(x * S, (y + (grow if y > 25.5 else -grow) - up) * S) for x, y in tail], fill=col)
    shape(1.5, INK); shape(.9, DARK); shape(0, GOLD); shape(-1.3, (240, 196, 112), .7)
    for x, y, r in puffs[:4]:                                  # curls
        pts = [((x + (r - 1.6) * (1 - t / 62) * math.cos(t * .2 + 2.6)) * S, (y - .4 + (r - 1.6) * (1 - t / 62) * math.sin(t * .2 + 2.6)) * S) for t in range(56)]
        d.line([(a + .6 * S, b + .6 * S) for a, b in pts], fill=LIGHT, width=round(.8 * S), joint='curve')
        d.line(pts, fill=(140, 84, 28), width=round(1 * S), joint='curve')
    if flip: L = L.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    im.paste(L, (round((cx - 31) * S), round((cy - 19) * S)), L)


def save(im, name): Path('assets', name).write_bytes(im.convert('RGB').resize(OUT, Image.Resampling.LANCZOS).tobytes())


for lang, labels in LABELS.items():
    for mode in 'rt':
        im = marble((62, 8, 20), (158, 46, 52), 10); p = Pen(im); frame(p)
        x = W - 12
        for label in reversed(labels):
            w = 9 * (len(label) - 1) + 22; x -= w; button(p, x, w, label); x -= 5
        tile(im, 0, 105, 10, 25)                               # behind "LEVEL 000"
        x = 138
        if mode == 't': plate(p, x, 9, 76, 28); x += 85
        x += 9 * (15 if lang == 'b' else 14) + 5               # behind "PAIRS LEFT: 000"
        tile(im, 19, x, 8, 23); tile(im, 1, x + 11, 14, 23)
        save(im, f'hud{lang}{mode}.rgb')
im = marble((26, 12, 44), (100, 66, 146), 70); p = Pen(im); frame(p)
for f in (0, 1):
    m = lambda q: [(W - a if f else a, b) for a, b in q]
    p.gold(m([(22, 23), (62, 23)]), .8); p.gold(m([(62, 23), (62, 18), (72, 18), (72, 26), (66, 26), (66, 22)]), .8)
    cloud(im, W - 112 if f else 112, 23, f)
save(im, 'hud2.rgb')

f = ImageFont.truetype(FONT, 40)
mask = Image.new('L', (384, 48 * 7)); d = ImageDraw.Draw(mask)
for i, c in enumerate([*range(32, 127), *map(ord, 'ÄÖÜäöüß')]):
    cell = Image.new('L', (24, 48)); ImageDraw.Draw(cell).text((12, 38), chr(c), font=f, fill=255, anchor='ms'); mask.paste(cell, (i % 16 * 24, i // 16 * 48))
Path('assets/hudfont.mask').write_bytes(mask.tobytes())
