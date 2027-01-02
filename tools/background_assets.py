# SPDX-License-Identifier: GPL-3.0-or-later
"""Game files of the selectable backgrounds, from the pictures in tools/.

Run in the project directory; needs Pillow and DejaVu Serif Bold Italic. Writes
  assets/background.rgba .. background6.rgba the pictures, 768 x 576 RGBA
  assets/scene1.rgb .. scene6.rgb             small pictures for the Options menu
  assets/preview1.rgb .. preview5.rgb         see tileset_preview.py
  assets/mb1.rgb .. mb3.rgb, mb29.rgb .. 33   buttons, see options_buttons.py
"""
import runpy
from pathlib import Path

from PIL import Image, ImageDraw

W, H = 768, 576
X, Y, PW, PH = 406, 113, 133, 98        # menu rectangle, see BackgroundChoice in main.c
Q = 4                                   # supersampling

# source picture and the left and upper edge of the part that is used, in source pixels
PICTURES = (('koi-source.png', 7, 0), ('mountain-source.png', 13, 0),
            ('stonegarden-source.jpg', 80, 0), ('oldshrine-source.png', 0, 0), ('priestess-source.png', 61, 0),
            ('dragon-source.png', 0, 0))
for number, (name, left, top) in enumerate(PICTURES, 1):
    im = Image.open(f'tools/{name}').convert('RGB')
    scale = min(im.width / W, im.height / H)
    im = im.resize((W, H), Image.Resampling.LANCZOS, (left, top, left + W * scale, top + H * scale))
    im.putalpha(255)
    Path(f'assets/background{number if number > 1 else ""}.rgba').write_bytes(im.tobytes())

panel = Image.open('assets/panel.png').convert('RGB')
for number, name in enumerate(['background'] + [f'background{k}' for k in range(2, 7)], 1):
    out = panel.crop((X - 148, Y - 58, X - 148 + PW, Y - 58 + PH)).resize((PW * Q, PH * Q), Image.Resampling.BICUBIC)
    pic = Image.frombytes('RGBA', (W, H), Path(f'assets/{name}.rgba').read_bytes()).convert('RGB')
    pic = pic.resize((PW * Q, PH * Q), Image.Resampling.LANCZOS)
    mask = Image.new('L', out.size)
    ImageDraw.Draw(mask).rounded_rectangle((Q, Q, PW * Q - Q - 1, PH * Q - Q - 1), radius=7 * Q, fill=255)
    out.paste(pic, (0, 0), mask)
    d = ImageDraw.Draw(out)
    # same gold bevel as the buttons
    for j, col in enumerate(((55, 29, 4), (160, 94, 15), (255, 224, 121), (255, 244, 184), (193, 126, 26), (83, 43, 5))):
        a = Q + j * 2
        d.rounded_rectangle((a, a, PW * Q - 1 - a, PH * Q - 1 - a), radius=7 * Q - j * 2, outline=col, width=2)
    Path(f'assets/scene{number}.rgb').write_bytes(out.resize((PW * 2, PH * 2), Image.Resampling.LANCZOS).tobytes())

runpy.run_path('tools/tileset_preview.py')
runpy.run_path('tools/options_buttons.py')
