from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
# Recolour the existing fractal marble, retaining its vein structure.
im=Image.frombytes('RGB',(465,445),Path('assets/panel.rgb').read_bytes()).crop((20,20,445,425)).resize((128,128),Image.Resampling.LANCZOS).convert('L')
tex=[]
for v in im.getdata():
    tex.extend((min(255,17+v*3//5),min(255,9+v*2//5),min(255,30+v*4//5)))
f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',13)
mask=[]
for c in [*range(32,127),*map(ord,'ÄÖÜäöüß')]: # order of Glyph() in main.c
    g=Image.new('L',(10,17)); d=ImageDraw.Draw(g); d.text((5,8),chr(c),font=f,fill=255,anchor='mm');mask.extend(g.getdata())
def arr(name,data):
    return 'static const unsigned char '+name+'['+str(len(data))+']={\n'+',\n'.join(','.join(map(str,data[i:i+32])) for i in range(0,len(data),32))+'\n};\n'
Path('src/gameplay_ui.h').write_text('/* Original recoloured marble; bitmap glyphs rasterized from DejaVu Sans Bold. */\n'+arr('hud_marble',tex)+arr('hud_font',mask))
