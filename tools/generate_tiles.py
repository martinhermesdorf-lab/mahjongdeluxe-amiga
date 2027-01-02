# SPDX-License-Identifier: GPL-3.0-or-later
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import math, hashlib
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
S=8                 # drawing scale
TW,TH=96,120        # size of a stored picture; the game reduces it to the size on the screen
FONT='/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc'
# Marbled jade: colours of the stone from dark to light, light vein, dark crack; inks for red, green, blue
JADE=dict(stone=((120,178,142),(168,212,180),(214,238,218),(240,250,240),(70,136,102)),side=(60,118,84),
 ink=((172,18,28),(4,74,38),(20,34,118)),rim=(245,255,245,150))
DARK_JADE=dict(stone=((8,70,48),(22,110,74),(66,158,112),(150,212,172),(4,44,32)),side=(84,96,88),
 ink=((255,150,120),(206,246,196),(255,222,130)),rim=(0,30,20,170))
# name and the arguments face, base, jade of tile()
styles=[('Classic Blue',(249,249,245),(32,64,151)),('Jade Classic',(255,235,174),(31,112,65)),('Classic Lilac',(224,183,241),(79,39,130)),('Light Jade',None,None,JADE),('Dark Jade',None,None,DARK_JADE)]
INK=(175,24,31),(15,105,47),(24,43,125)   # red, green, blue
patterns={1:[(24,25)],2:[(24,15),(24,35)],3:[(13,13),(24,25),(35,37)],4:[(14,15),(34,15),(14,35),(34,35)],5:[(13,13),(35,13),(24,25),(13,37),(35,37)],6:[(14,y) for y in (11,25,39)]+[(34,y) for y in (11,25,39)],7:[(12,10),(24,10),(36,10),(15,24),(33,24),(15,38),(33,38)],8:[(x,y) for x in (14,34) for y in (9,20,31,42)],9:[(x,y) for y in (11,25,39) for x in (12,24,36)]}
def noise(u,v,seed,octaves):
 """Smooth fractal noise, about -1..1, at the points u,v."""
 total=np.zeros_like(u);amp=1;norm=0
 for o in range(octaves):
  grid=np.random.default_rng(seed*16+o).uniform(-1,1,(256,256))
  x0=np.floor(u).astype(int);y0=np.floor(v).astype(int);fx=u-x0;fy=v-y0
  fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);x0&=255;y0&=255;x1=x0+1&255;y1=y0+1&255
  total+=amp*((grid[y0,x0]*(1-fx)+grid[y0,x1]*fx)*(1-fy)+(grid[y1,x0]*(1-fx)+grid[y1,x1]*fx)*fy)
  norm+=amp;amp*=.5;u=u*2.03;v=v*2.03
 return total/norm*1.7
def marble(i,colours):
 """Slice i of a marbled stone, 48x60 units at scale S: clouds from dark to light, veins in two colours."""
 dark,mid,light,vein,crack=(np.array(c,float) for c in colours)
 y,x=np.mgrid[0:60*S,0:48*S]/S
 u=(x+(i%6)*61)/30;v=(y+(i//6)*73)/30
 wx=noise(u,v,1,2);wy=noise(u,v,2,2)
 cloud=np.clip(.5+.75*noise(u*.9+wx,v*.9+wy,3,3),0,1)[...,None]
 out=np.where(cloud<.5,dark+(mid-dark)*cloud*2,mid+(light-mid)*(cloud*2-1))
 a=np.clip(1-np.abs(noise(u*.7+v*.5+wx*.8,v*.7-u*.4+wy*.8,4,2))/.13,0,1)[...,None]
 b=np.clip(1-np.abs(noise(u*.6-v*.5+wy*.7,v*.6+u*.4+wx*.7,5,2))/.07,0,1)[...,None]
 out=out+(vein-out)*a*.8
 return out+(crack-out)*b*.55
def stone(im,i,colours):
 """Give the neutral body im the marbling of slice i; 200 is full brightness, all else is shading."""
 px=np.array(im,float);px[...,:3]=np.clip(marble(i,colours)*px[...,:3]/200,0,255)
 return Image.fromarray(px.round().astype(np.uint8),'RGBA')
def tile(i,face,base,jade=None):
 red,green,blue=INK if jade is None else jade['ink']
 if jade is not None:face=(200,)*3;base=jade['side']   # neutral body, see stone()
 im=Image.new('RGBA',(48*S,60*S)); d=ImageDraw.Draw(im)
 def box(b):return tuple(round(v*S) for v in b)
 def rr(b,r,c):d.rounded_rectangle(box(b),radius=round(r*S),fill=c)
 def ellipse(b,c):d.ellipse(box(b),fill=c)
 def poly(p,c):d.polygon([(round(x*S),round(y*S)) for x,y in p],fill=c)
 def line(p,c,w=1):d.line([(round(x*S),round(y*S)) for x,y in p],fill=c,width=round(w*S))
 def text(ch,x,y,size,c):
  f=ImageFont.truetype(FONT,size*S,index=3);b=d.textbbox((0,0),ch,font=f)   # centred by its ink, a little bolder than the font
  d.text((x*S-(b[0]+b[2])/2,y*S-(b[1]+b[3])/2),ch,font=f,fill=c,stroke_width=round(.3*S),stroke_fill=c)
 rr((2,5,46,58),6,tuple(int(v*.65) for v in base));rr((1,3,44,55),6,base)
 rr((1,1,44,51),6,tuple(int(v*.79) for v in face));rr((1,1,43,48),6,face)
 for y in range(5,46):
  k=1-.065*(y/46); line([(4 if y<8 or y>43 else 3,y),(40 if y<8 or y>43 else 41,y)],tuple(int(v*k) for v in face),1)
 line([(5,6),(8,3),(37,3)],(255,255,255),1)
 if jade is not None:
  body=stone(im,i,jade['stone']);im=Image.new('RGBA',im.size);d=ImageDraw.Draw(im);face=(0,0,0,0)   # symbols on a layer of their own
 if i<9:
  n=i+1;r=14 if n==1 else 5.4 if n>=7 else 6.6
  for j,(x,y) in enumerate(patterns[n]):
   x-=2;c=blue if n in (1,3,6,9) else red if n in (4,7) or n==5 and j==2 else green
   ellipse((x-r,y-r,x+r,y+r),c)
   if n>1:   # small circles: a plain ring with a dot stays clear when the game reduces it
    ellipse((x-r*.58,y-r*.58,x+r*.58,y+r*.58),face);ellipse((x-r*.24,y-r*.24,x+r*.24,y+r*.24),c);continue
   for a in range(6):
    xx=x+math.cos(a*math.pi/3)*r*.48; yy=y+math.sin(a*math.pi/3)*r*.48; q=r*.24
    ellipse((xx-q,yy-q,xx+q,yy+q),face)
   ellipse((x-r*.18,y-r*.18,x+r*.18,y+r*.18),red)
 elif i<18:
  n=i-8
  if n==1:
   line([(7,42),(36,30)],(119,78,36),2);poly([(13,33),(7,44),(21,36)],blue);ellipse((13,15,31,36),blue);ellipse((20,16,31,31),face);ellipse((23,9,35,20),red);poly([(34,13),(40,15),(34,17)],(211,143,36));ellipse((30,12,32,14),blue);poly([(15,19),(25,23),(14,33)],green);poly([(26,37),(38,39),(33,32)],green)
  else:
   for j,(x,y) in enumerate(patterns[n]):
    x-=2;c=red if n in (5,7,9) and j==0 else green;h=4.2 if n>=7 else 6
    rr((x-2.6,y-h,x+2.6,y+h),1,c);line([(x-4,y-h),(x+4,y-h)],c,1.8);line([(x-4,y+h),(x+4,y+h)],c,1.8);line([(x-.6,y-h+1.5),(x-.6,y+h-1.5)],(100,166,91),1)
 elif i<27:
  text('一二三四五六七八九'[i-18],22,11.5,18,blue);text('萬',22,34,25,red)
 elif i<33:
  text('東南西北中發'[i-27],22,24.5,40,red if i==31 else green if i==32 else blue)
 else:
  rr((7,7,37,43),2,blue);rr((10,10,34,40),1,face);rr((12.5,12.5,31.5,37.5),1,blue);rr((14.5,14.5,29.5,35.5),1,face)
 if jade is not None:
  # carved: a light rim at the lower right of each symbol
  rim=Image.new('RGBA',im.size);rim.paste(jade['rim'],(S//2,S//2),im.getchannel('A').point(lambda a:a*jade['rim'][3]//255))
  body.alpha_composite(rim);body.alpha_composite(im);im=body
 return im.resize((TW,TH),Image.Resampling.LANCZOS)
def pack(tiles):
 """One set as the game reads it: 256 RGB colours, then 34 pictures of TW x TH colour numbers; 0 is transparent."""
 px=np.array([np.array(t) for t in tiles]);rgb=px[...,:3].reshape(-1,3);inside=px[...,3].reshape(-1)>=128
 im=Image.fromarray(rgb[inside].reshape(1,-1,3)).quantize(255,Image.Quantize.MEDIANCUT,kmeans=3,dither=Image.Dither.NONE)
 pal=(im.getpalette()+[0]*768)[:765]
 out=np.zeros(len(rgb),np.uint8);out[inside]=np.array(im).reshape(-1)+1
 return bytes(3)+bytes(pal)+out.tobytes()
def unpack(path):
 """The 34 pictures of a stored set, RGBA."""
 raw=np.frombuffer(Path(path).read_bytes(),np.uint8);pal=raw[:768].reshape(-1,3);px=raw[768:].reshape(-1,TH,TW)
 return [Image.fromarray(np.dstack([pal[p],np.where(p>0,255,0).astype(np.uint8)]),'RGBA') for p in px]
def main():
 masks=None;(ROOT/'previews').mkdir(exist_ok=True)
 for k,(name,*look) in enumerate(styles,1):
  tiles=[tile(i,*look) for i in range(34)]
  raw=pack(tiles);assert len(raw)==768+34*TW*TH
  assert len(set(t.tobytes() for t in tiles))==34
  m=[t.getchannel('A').point(lambda a:255*(a>=128)).tobytes() for t in tiles];assert all(x==m[0] for x in m)
  if masks is not None:assert m==masks
  masks=m
  (ROOT/'assets'/f'tileset{k}.dat').write_bytes(raw)
  sheet=Image.new('RGBA',(9*TW,4*TH))
  for i,t in enumerate(tiles):
   x=i%9;y=i//9;sheet.paste(t,(x*TW,y*TH))
  sheet.save(ROOT/'previews'/f'tileset{k}.png')
  print(name,len(raw),hashlib.sha256(raw).hexdigest())
if __name__=='__main__':main()
