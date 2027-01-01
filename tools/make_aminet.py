#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds the Aminet package: drawer with icons, LHA archive and .readme.

Run from the repository root after `make`; needs Pillow and a C compiler.
  python3 tools/make_aminet.py OUTDIR [--author NAME] [--uploader EMAIL]
Nothing is uploaded. Without --author and --uploader the .readme keeps the
marks @AUTHOR@ and @UPLOADER@, which must be filled in before an upload.
"""
import argparse, shutil, struct, subprocess, tempfile
from pathlib import Path
from PIL import Image, ImageDraw
from icon_art import glow, magicwb

NAME = 'MahjongDeluxe'
VERSION = '1.2beta'
WB = [(170, 170, 170), (0, 0, 0), (255, 255, 255), (102, 136, 187)]   # Workbench 2.x+ pens
SIZE = 56


def tile(index):
    raw = Path('assets/tileset1.rgba').read_bytes()
    n = 48 * 60 * 4
    return Image.frombytes('RGBA', (48, 60), raw[index * n:(index + 1) * n])


def picture(kind):
    """RGBA picture with hard transparency."""
    im = Image.new('RGBA', (SIZE, SIZE))
    if kind == 'text':
        d = ImageDraw.Draw(im)
        d.polygon([(12, 4), (36, 4), (45, 13), (45, 52), (12, 52)], fill=(255, 255, 255), outline=(0, 0, 0))
        d.polygon([(36, 4), (36, 13), (45, 13)], fill=(170, 170, 170), outline=(0, 0, 0))
        for y in range(19, 47, 5):
            d.line((17, y, 40 if y % 2 else 34, y), fill=(60, 60, 60))
        return im
    for index, angle, pos in ((32, 9, (1, 5)), (31, -7, (20, 3))):      # green and red dragon
        t = tile(index).resize((33, 42), Image.Resampling.LANCZOS)
        t = t.rotate(angle, Image.Resampling.BICUBIC, expand=True)
        im.alpha_composite(t, pos)
    if kind == 'drawer':
        d = ImageDraw.Draw(im)
        d.rectangle((1, 34, 54, 54), fill=(120, 72, 36), outline=(0, 0, 0))
        d.line((2, 35, 53, 35), fill=(190, 130, 80))
        d.rectangle((20, 41, 35, 46), fill=(214, 172, 74), outline=(0, 0, 0))
    a = im.getchannel('A').point(lambda v: 255 if v >= 128 else 0)
    im.putalpha(a)
    return im


def dark(im):
    d = im.convert('RGB').point(lambda v: int(v * 0.65)).convert('RGBA')
    d.putalpha(im.getchannel('A'))
    return d


def workbench(im):
    """RGBA picture in the four Workbench pens."""
    pal = Image.new('P', (1, 1))
    pal.putpalette(sum((list(c) for c in WB), []) * 64)
    flat = Image.new('RGB', im.size, WB[0])
    flat.paste(im, mask=im.getchannel('A'))
    return flat.quantize(palette=pal, dither=Image.Dither.NONE).point(lambda v: v & 3)


def planar(im, depth):
    """Bitplanes of a picture in pens."""
    px = im.load()
    out = b''
    for bit in range(depth):
        for y in range(im.height):
            row = 0
            for x in range(im.width):
                row = row << 1 | (px[x, y] >> bit & 1)
            pad = -im.width % 16
            out += (row << pad).to_bytes((im.width + pad) // 8, 'big')
    return out


def chunk(tag, data):
    return tag + struct.pack('>I', len(data)) + data + b'\0' * (len(data) & 1)


def color_icon(pictures):
    """OS 3.5 colour icon (FORM ICON) with normal and selected picture; pen 0 is transparent."""
    w, h = pictures[0].size
    n = 128
    body = chunk(b'FACE', struct.pack('>BBBBH', w - 1, h - 1, 0, 0x11, n * 3 - 1))
    for im in pictures:
        q = im.convert('RGB').quantize(n - 1, dither=Image.Dither.NONE)
        palette = bytes(WB[0]) + bytes(q.getpalette()[:(n - 1) * 3]).ljust((n - 1) * 3, b'\0')
        pixels = bytes(p + 1 if a else 0 for p, a in zip(q.tobytes(), im.getchannel('A').tobytes()))
        body += chunk(b'IMAG', struct.pack('>BBBBBBHH', 0, n - 1, 3, 0, 0, 8, len(pixels) - 1, len(palette) - 1)
                      + pixels + palette)
    return chunk(b'FORM', b'ICON' + body)


def icon(kind, style='standard'):
    """Workbench icon. kind: tool, project (text) or drawer; style: standard, magicwb or glow."""
    types = ('(AGA)',) if kind == 'tool' else ()                       # brackets: switched off
    tool = 'SYS:Utilities/MultiView' if kind == 'project' else None
    stack = {'tool': 16384, 'project': 8192, 'drawer': 0}[kind]
    window = (60, 40, 420, 180) if kind == 'drawer' else None
    if style == 'magicwb':                                             # 8 pens, no colour icon
        pens, depth, extra = magicwb(kind), 3, b''
    else:
        if style == 'glow':
            rgba = glow(kind)
        else:
            im = picture({'project': 'text'}.get(kind, kind))
            rgba = [im, dark(im)]
        pens, depth, extra = [workbench(p) for p in rgba], 2, color_icon(rgba)
    w, h = pens[0].size
    none = 0x80000000                                                  # NO_ICON_POSITION
    data = struct.pack('>HH', 0xE310, 1)
    data += struct.pack('>IhhhhHHHIIIiIHI', 0, 0, 0, w, h, 6, 3, 1, 1, 1, 0, 0, 0, 0, 1)
    data += struct.pack('>BBIIIIIII', {'drawer': 2, 'tool': 3, 'project': 4}[kind], 0,
                        1 if tool else 0, 1 if types else 0, none, none, 1 if window else 0, 0, stack)
    assert len(data) == 78
    if window:
        x, y, ww, wh = window
        data += struct.pack('>hhhhBBIIIIIIIhhHHH', x, y, ww, wh, 255, 255, 0, 0x0240027F,
                            0, 0, 0, 0, 0, 90, 40, 65535, 65535, 1) + struct.pack('>ii', 0, 0)
    for image in pens:
        data += struct.pack('>hhhhhIBBI', 0, 0, w, h, depth, 1, (1 << depth) - 1, 0, 0) + planar(image, depth)
    if tool:
        s = tool.encode('latin-1') + b'\0'
        data += struct.pack('>I', len(s)) + s
    if types:
        data += struct.pack('>I', 4 * (len(types) + 1))
        for t in types:
            s = t.encode('latin-1') + b'\0'
            data += struct.pack('>I', len(s)) + s
    if window:
        data += struct.pack('>IH', 1, 1)                               # show icons only, by icon
    return data + extra


def icon_sets(top):
    """The other icon styles, ready to copy; Drawer.info belongs to the drawer itself."""
    for style, name in (('magicwb', 'MagicWB'), ('glow', 'GlowIcons')):
        d = top / 'Icons' / name
        d.mkdir(parents=True)
        for f, kind in ((NAME, 'tool'), ('Drawer', 'drawer'), ('ReadMe.txt', 'project'), ('LiesMich.txt', 'project')):
            (d / f'{f}.info').write_bytes(icon(kind, style))
        (top / 'Icons' / f'{name}.info').write_bytes(icon('drawer', style))
    (top / 'Icons.info').write_bytes(icon('drawer'))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('outdir', type=Path)
    ap.add_argument('--author', default='@AUTHOR@')
    ap.add_argument('--uploader', default='@UPLOADER@')
    a = ap.parse_args()
    out = a.outdir.resolve()
    exe = Path(f'MahjongDeluxe_{VERSION}_GCC.exe')
    top = out / NAME
    if top.exists():
        raise SystemExit(f'{top} already exists')
    (top / 'Licences').mkdir(parents=True)
    shutil.copy(exe, top / NAME)
    shutil.copytree('assets', top / 'assets', ignore=shutil.ignore_patterns('*.png'))
    for f in ('LICENSE', 'LICENSE-EXCEPTION.txt', 'LICENSE-ASSETS.txt'):
        shutil.copy(f, top / 'Licences' / f)
    shutil.copy('docs/FONT-LICENSE.txt', top / 'Licences')
    shutil.copy('third_party/paulaframe/LICENSE.txt', top / 'Licences/PFPlayer-LICENSE.txt')

    # Everything `make` needs, plus the scripts; the pictures they start from are only in the repository.
    src = top / 'Source'
    files = subprocess.check_output(['git', 'ls-files', 'src', 'third_party', 'tools', 'aminet', 'Makefile',
                                     'README.md', 'CHANGELOG.md', 'LICENSE', 'LICENSE-EXCEPTION.txt',
                                     'docs/BUILD-GCC.md'], text=True).split()
    for f in files:
        if f.endswith(('.png', '.jpg')):
            continue
        (src / f).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(f, src / f)

    for f in ('ReadMe.txt', 'LiesMich.txt'):
        (top / f).write_bytes(Path('aminet', f).read_text('utf-8').encode('latin-1'))
        (top / f'{f}.info').write_bytes(icon('project'))
    (top / f'{NAME}.info').write_bytes(icon('tool'))
    (out / f'{NAME}.info').write_bytes(icon('drawer'))

    icon_sets(top)

    text = Path('aminet', f'{NAME}.readme').read_text('ascii')
    assert f'Version:      {VERSION}\n' in text and all(len(l) <= 78 for l in text.splitlines())
    readme = out / f'{NAME}.readme'
    readme.write_text(text.replace('@AUTHOR@', a.author).replace('@UPLOADER@', a.uploader), 'latin-1')

    with tempfile.TemporaryDirectory() as tmp:
        subprocess.check_call(['cc', '-O2', '-o', f'{tmp}/lh5pack', 'tools/lh5pack.c'])
        names = [f'{NAME}.info'] + sorted(str(p.relative_to(out)) for p in top.rglob('*') if p.is_file())
        subprocess.check_call([f'{tmp}/lh5pack', f'{NAME}.lha', *names], cwd=out)
    print(out / f'{NAME}.lha', (out / f'{NAME}.lha').stat().st_size, 'bytes,', len(names), 'files')


main()
