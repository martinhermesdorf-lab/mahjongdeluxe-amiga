#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes assets/aga.pack: the title screen and the pictures of the menu in the size of the AGA
screen, so that a 68030 does not have to scale them. Needs numpy. Run it again after changing
assets/title.rgb, panel.rgb, m[bd]*.rgb, preview*.rgb, scene*.rgb or aga0.pal, and after moving
or resizing buttons in src/main.c. Same arithmetic as SmoothScale and AgaMapRow there: the
screen looks exactly as if the game had scaled the pictures itself.
File: "MDP1", number of entries, entries (name 16 bytes, width, height, offset), data."""
import re, struct, sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parent.parent
A = ROOT/'assets'
SW, SH, OX, OY = 640, 512, 0, 0
sx = lambda x: OX+x*SW//760
sy = lambda y: OY+y*SH//560

def axis(n_in, n_out):
    """left source pixel and weight of the next one, as SmoothColumns"""
    den = max(n_out-1, 1); step, rem = divmod((n_in-1)*256, den); fx = err = 0; out = []
    for _ in range(n_out):
        out.append(fx); fx += step; err += rem
        if err >= den: fx += 1; err -= den
    v = np.array(out); return v >> 8, v & 255

def scale(name, aw, ah, pw, ph):
    a = np.frombuffer((A/name).read_bytes(), np.uint8).reshape(ah, aw, 3).astype(np.int64)
    ix, ax = axis(aw, pw); fy = np.arange(ph)*(ah-1)*256//max(ph-1, 1); iy, ay = fy >> 8, fy & 255
    ax = ax[None, :, None]; ay = ay[:, None, None]; ix1 = np.minimum(ix+1, aw-1); iy1 = np.minimum(iy+1, ah-1)
    across = lambda rows: a[rows][:, ix]*(256-ax)+a[rows][:, ix1]*ax
    return ((across(iy)*(256-ay)+across(iy1)*ay+32768) >> 16).astype(np.uint8)

def pens(img, x0, y0, pal):
    lut = np.frombuffer((A/pal).read_bytes()[768:], np.uint8)
    order = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]); h, w, _ = img.shape
    d = order[(np.arange(h)[:, None]+y0) & 3, (np.arange(w)[None, :]+x0) & 3]
    e = ((2*d-15)*3); e = np.sign(e)*(np.abs(e)//8)                    # C division
    q = np.clip(img.astype(np.int64)+4+e[:, :, None], 0, 255) >> 3
    return lut[q[..., 0] << 10 | q[..., 1] << 5 | q[..., 2]]

src = (ROOT/'src/main.c').read_text(encoding='utf-8')
table = src[src.index('button_text[][2]'):]; table = table[:table.index('};')]
number = {en: i for i, (en, _) in enumerate(re.findall(r'\{"([^"]*)","([^"]*)"\}', table))}
todo = {}                                       # (name, width, height) -> size of the original
def art(name, aw, ah, x, y, w, h): todo[name, sx(x+w)-sx(x), sy(y+h)-sy(y)] = (aw, ah)
def button(x, y, w, h, label, ph=None):
    for c in 'bd': art('m%s%d.rgb' % (c, number[label]), w*2, ph or h*2, x, y, w, h)

art('panel.rgb', 465, 445, 148, 58, 465, 445)
for i, n in enumerate(('CONTINUE', 'PLAY', 'CHOOSE LEVEL', 'OPTIONS', 'HIGHSCORES', 'HELP', 'CREDITS', 'EXIT')):
    button(230, 102+i*47, 300, 42, n, 90)
    if i: button(230, 106+(i-1)*55, 300, 45, n, 90)
for y, n in ((285, 'NEXT LEVEL'), (350, 'REPLAY LEVEL'), (415, 'MAIN MENU')): button(230, y, 300, 45, n)
button(180, 230, 190, 45, 'RELAX'); button(390, 230, 189, 45, 'TIMED'); button(230, 450, 300, 35, 'BACK'); button(230, 230, 300, 45, 'YES - EXIT'); button(230, 385, 300, 45, 'STATISTICS')
for x, y, names in ((200, 216, ('CLASSIC BLUE', 'JADE CLASSIC', 'CLASSIC LILAC', 'LIGHT JADE', 'DARK JADE')),
                    (385, 216, ('KOI POND', 'RIVER VALLEY', 'STONE GARDEN', 'OLD SHRINE', 'FOX PRIESTESS', 'GOLDEN DRAGON')),
                    (200, 264, ('MUSIC: ON', 'MUSIC: OFF')), (385, 264, ('SOUND: ON', 'SOUND: OFF')),
                    (200, 312, ('WINDOW MODE', 'FULLSCREEN')), (385, 312, ('SCREEN MODE',)),
                    (200, 392, ('GAME SETTINGS',)), (385, 392, ('LANGUAGE: ENGLISH',))):
    for n in names: button(x, y, 175, 40, n)
for i in range(5): art('preview%d.rgb' % (i+1), 350, 196, 200, 113, 175, 98)
for i in range(6): art('scene%d.rgb' % (i+1), 266, 196, 406, 113, 133, 98)
for i, n in enumerate(('EASY', 'MEDIUM', 'HARD', 'LEVEL 1', 'LEVEL 71', 'LEVEL 141')): button(180+i%3*137, 96, 125, 36, n, 80)
button(180, 403, 125, 40, 'PREVIOUS', 90); button(454, 403, 125, 40, 'NEXT', 90)

for n in ('hudbr', 'hudbt', 'huddr', 'huddt'): art(n+'.rgb', 1488, 92, 8, 8, 744, 46)
art('hud2.rgb', 1488, 92, 8, 54, 744, 46)

entries = [('title', 640, 512, pens(scale('title.rgb', 1024, 768, 640, 512), 0, 0, 'aga0.pal').tobytes())]
for (name, pw, ph), (aw, ah) in todo.items(): entries.append((name, pw, ph, scale(name, aw, ah, pw, ph).tobytes()))
pos = 8+24*len(entries); head = b'MDP1'+struct.pack('>I', len(entries)); data = b''
for name, w, h, d in entries:
    head += struct.pack('>16sHHI', name.encode(), w, h, pos+len(data)); data += d+bytes(-len(d) % 4)
(A/'aga.pack').write_bytes(head+data)
print(len(entries), 'pictures,', len(head+data), 'bytes')
