# SPDX-License-Identifier: GPL-3.0-or-later
"""Tile set previews for the Options menu: three tiles fanned out like on the title screen.
Rendered from generate_tiles.py at high resolution onto the matching crop of the menu panel.
Run in the project directory; writes assets/preview1.rgb .. preview3.rgb (2x menu coordinates)."""
import sys; sys.path.insert(0,'tools')
from pathlib import Path
from PIL import Image, ImageFilter
import generate_tiles as g
X,Y,W,H=200,113,175,98            # menu rectangle, see TileSetChoice in main.c
Q=4                               # supersampling
g.S=16
def big(i,face,base):             # tile() without its final reduction to 48x60
    keep=Image.Image.resize
    Image.Image.resize=lambda self,*a,**k:self
    try: return g.tile(i,face,base)
    finally: Image.Image.resize=keep
panel=Image.open('assets/panel.png').convert('RGB')
bg=panel.crop((X-148,Y-58,X-148+W,Y-58+H)).resize((W*Q,H*Q),Image.Resampling.BICUBIC).convert('RGBA')
th=65*Q; tw=th*48//60
# face, centre x, centre y, rotation: red dragon, green dragon, bird
layout=[(31,39,50,9),(9,137,52,-19),(32,87,46,-4)]
for k,(name,face,base) in enumerate(g.styles,1):
    im=bg.copy()
    for f,cx,cy,rot in layout:
        t=big(f,face,base).resize((tw,th),Image.Resampling.LANCZOS)
        t=t.rotate(rot,Image.Resampling.BICUBIC,expand=True)
        p=(cx*Q-t.width//2,cy*Q-t.height//2)
        sh=Image.new('RGBA',im.size); sh.paste((0,0,0,190),(p[0]+3*Q,p[1]+4*Q),t.getchannel('A'))
        im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(2.5*Q)))
        im.alpha_composite(t,p)
    out=im.convert('RGB').resize((W*2,H*2),Image.Resampling.LANCZOS)
    Path(f'assets/preview{k}.rgb').write_bytes(out.tobytes())
