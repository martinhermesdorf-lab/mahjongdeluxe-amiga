#!/usr/bin/env python3
"""Menu lettering (goldfont.mask) and the title strip of the menu panel (panel.rgb).

Run from the repository root; needs Pillow and DejaVu Serif Condensed Bold Italic.
The panel is always taken from the commit before this change, so running it again is safe.
"""
import subprocess
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-BoldItalic.ttf'
CW, CH, BASE = 24, 48, 35          # cell size, common baseline
CHARS = [chr(c) for c in range(32, 127)] + list('ÄÖÜäöüß')     # order of Glyph() in main.c

font = ImageFont.truetype(FONT, 30)
mask = Image.new('L', (16 * CW, 7 * CH))
for i, char in enumerate(CHARS):
    big = Image.new('L', (96, CH))
    ImageDraw.Draw(big).text((32, BASE), char, font=font, fill=255, anchor='ls')
    box = big.getbbox()
    if not box:
        continue
    glyph = big.crop((box[0], 0, box[2], CH))
    if glyph.width > CW - 1:       # M, W, ...: narrow instead of cutting off
        glyph = glyph.resize((CW - 1, CH), Image.Resampling.LANCZOS)
    mask.paste(glyph, (i % 16 * CW + (CW - glyph.width) // 2, i // 16 * CH))
Path('assets/goldfont.mask').write_bytes(mask.tobytes())

# Bright marble veins ran into the title and looked like a dash in front of it.
W, H = 465, 445
raw = subprocess.check_output(['git', 'show', '35fd68f:assets/panel.rgb'])
panel = Image.frombytes('RGB', (W, H), raw)
calm = panel.filter(ImageFilter.MedianFilter(9)).filter(ImageFilter.GaussianBlur(9))
strip = Image.new('L', (W, H))
ImageDraw.Draw(strip).rounded_rectangle((146, 8, 318, 36), radius=12, fill=235)
panel.paste(calm, (0, 0), strip.filter(ImageFilter.GaussianBlur(5)))
Path('assets/panel.rgb').write_bytes(panel.tobytes())
