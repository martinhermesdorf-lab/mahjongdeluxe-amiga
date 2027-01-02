#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pictures of the menu buttons: English mbN.rgb (N = 14 and from 34) and all German mdN.rgb.

Run from the repository root; needs Pillow and DejaVu Serif Bold Italic. The texts and their
order come from button_text in src/main.c. The older English pictures are left as they are.
"""
import re
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSerif-BoldItalic.ttf'
S = 4                                                  # supersampling
H40, MAIN = (200, 216, 175, 40), (230, 216, 300, 45)
# Buttons that change in place need the marble of their own place, otherwise a rectangle shows.
MUSIC, SOUND, SCENE = (200, 264, 175, 40), (385, 264, 175, 40), (385, 216, 175, 40)
RECTS = ([(230, 450, 300, 35)] + [H40] * 5 + [MAIN] + [(317, 140, 125, 40)] * 3 + [(180, 195, 125, 45)] * 2
         + [(180, 265, 190, 45), (390, 265, 189, 45), H40] + [MAIN] * 9 + [H40] + [MUSIC] * 2 + [SOUND] * 2 + [SCENE] * 5
         + [MAIN] * 2 + [H40] * 3 + [SCENE]
         + [(230, 385, 300, 45)] + [(180 + i * 137, 96, 125, 40) for i in range(3)])
panel = Image.open('assets/panel.png').convert('RGB')


def button(label, rect):
    x, y, w, h = rect
    W, H = w * S, h * S
    base = panel.crop((x - 148, y - 58, x - 148 + w, y - 58 + h)).resize((W, H), Image.Resampling.BICUBIC)
    mask = Image.new('L', (W, H))
    ImageDraw.Draw(mask).rounded_rectangle((S, S, W - S - 1, H - S - 1), radius=H // 2 - S, fill=255)
    base.paste(base.point(lambda v: int(v * .62)), (0, 0), mask)
    d = ImageDraw.Draw(base)
    for j, col in enumerate([(55, 29, 4), (160, 94, 15), (255, 224, 121), (255, 244, 184), (193, 126, 26), (83, 43, 5)]):
        a = S + j * 3
        d.rounded_rectangle((a, a, W - 1 - a, H - 1 - a), radius=H // 2 - a, outline=col, width=3)
    f = ImageFont.truetype(FONT, min(25, h - 10) * S)
    while d.textlength(label, font=f) > W - 24 * S:
        f = ImageFont.truetype(FONT, f.size - 1)
    asc = d.textbbox((0, 0), 'H', font=f)              # same baseline with and without dots
    b = d.textbbox((0, 0), label, font=f)
    xx, yy = (W - b[2] - b[0]) // 2, (H - asc[3] - asc[1]) // 2
    d.text((xx + S, yy + S), label, font=f, fill=(4, 12, 7))
    d.text((xx, yy), label, font=f, fill=(255, 214, 99))
    return base.resize((w * 2, h * 2), Image.Resampling.LANCZOS).tobytes()


source = Path('src/main.c').read_text('utf-8')
table = source[source.index('button_text[][2]={'):]
texts = re.findall(r'\{"([^"]+)","([^"]+)"\}', table[:table.index('};') + 1])
assert len(texts) == len(RECTS)
for i, ((en, de), rect) in enumerate(zip(texts, RECTS)):
    if i >= 34 or i == 14:
        Path(f'assets/mb{i}.rgb').write_bytes(button(en.title(), rect))
    Path(f'assets/md{i}.rgb').write_bytes(button(de.title().replace(' W', ' w'), rect))
