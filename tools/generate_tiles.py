# SPDX-License-Identifier: GPL-3.0-or-later
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import math, hashlib
ROOT=Path(__file__).resolve().parents[1]
S=4
FONT='/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc'
styles=[('Classic Blue',(249,249,245),(32,64,151)),('Jade Classic',(255,235,174),(31,112,65)),('Classic Lilac',(224,183,241),(79,39,130))]
red=(175,24,31); green=(15,105,47); blue=(24,43,125)
patterns={1:[(24,25)],2:[(24,15),(24,35)],3:[(13,13),(24,25),(35,37)],4:[(14,15),(34,15),(14,35),(34,35)],5:[(13,13),(35,13),(24,25),(13,37),(35,37)],6:[(14,y) for y in (11,25,39)]+[(34,y) for y in (11,25,39)],7:[(12,10),(24,10),(36,10),(15,24),(33,24),(15,38),(33,38)],8:[(x,y) for x in (14,34) for y in (9,20,31,42)],9:[(x,y) for y in (11,25,39) for x in (12,24,36)]}
def tile(i,face,base):
 im=Image.new('RGBA',(48*S,60*S)); d=ImageDraw.Draw(im)
 def box(b):return tuple(round(v*S) for v in b)
 def rr(b,r,c):d.rounded_rectangle(box(b),radius=round(r*S),fill=c)
 def ellipse(b,c):d.ellipse(box(b),fill=c)
 def poly(p,c):d.polygon([(round(x*S),round(y*S)) for x,y in p],fill=c)
 def line(p,c,w=1):d.line([(round(x*S),round(y*S)) for x,y in p],fill=c,width=round(w*S))
 def text(ch,x,y,size,c):
  f=ImageFont.truetype(FONT,size*S,index=3); d.text((x*S,y*S),ch,font=f,fill=c,anchor='mm')
 rr((2,5,46,58),6,tuple(int(v*.65) for v in base));rr((1,3,44,55),6,base)
 rr((1,1,44,51),6,tuple(int(v*.79) for v in face));rr((1,1,43,48),6,face)
 for y in range(5,46):
  k=1-.065*(y/46); line([(4 if y<8 or y>43 else 3,y),(40 if y<8 or y>43 else 41,y)],tuple(int(v*k) for v in face),1)
 line([(5,6),(8,3),(37,3)],(255,255,255),1)
 if i<9:
  n=i+1;r=12 if n==1 else 4.5 if n>=7 else 5.5
  for j,(x,y) in enumerate(patterns[n]):
   x-=2;c=blue if n in (1,3,6,9) else red if n in (4,7) or n==5 and j==2 else green
   ellipse((x-r,y-r,x+r,y+r),c)
   for a in range(6):
    xx=x+math.cos(a*math.pi/3)*r*.48; yy=y+math.sin(a*math.pi/3)*r*.48; q=r*.24
    ellipse((xx-q,yy-q,xx+q,yy+q),face)
   ellipse((x-r*.18,y-r*.18,x+r*.18,y+r*.18),red if n==1 else face)
 elif i<18:
  n=i-8
  if n==1:
   line([(7,42),(36,30)],(119,78,36),2);poly([(13,33),(7,44),(21,36)],blue);ellipse((13,15,31,36),blue);ellipse((20,16,31,31),face);ellipse((23,9,35,20),red);poly([(34,13),(40,15),(34,17)],(211,143,36));ellipse((30,12,32,14),blue);poly([(15,19),(25,23),(14,33)],green);poly([(26,37),(38,39),(33,32)],green)
  else:
   for j,(x,y) in enumerate(patterns[n]):
    x-=2;c=red if n in (5,7,9) and j==0 else green;h=4 if n>=7 else 5
    rr((x-2.2,y-h,x+2.2,y+h),1,c);line([(x-3,y-h),(x+3,y-h)],c,1.4);line([(x-3,y+h),(x+3,y+h)],c,1.4);line([(x-.8,y-h+1),(x-.8,y+h-1)],(100,166,91),.7)
 elif i<27:
  text('一二三四五六七八九'[i-18],22,13,19,blue);text('萬',22,34,23,red)
 elif i<33:
  text('東南西北中發'[i-27],22,24,34,red if i==31 else green if i==32 else blue)
 else:
  rr((8,8,36,42),2,blue);rr((10,10,34,40),1,face);rr((12,12,32,38),1,blue);rr((13,13,31,37),1,face)
 return im.resize((48,60),Image.Resampling.LANCZOS)
def main():
 masks=None; previews=[]
 for k,(name,face,base) in enumerate(styles,1):
  tiles=[tile(i,face,base) for i in range(34)]
  raw=b''.join(t.tobytes() for t in tiles);assert len(raw)==391680
  assert len(set(t.tobytes() for t in tiles))==34
  m=[t.getchannel('A').tobytes() for t in tiles];assert all(x==m[0] for x in m)
  if masks is not None:assert m==masks
  masks=m
  (ROOT/'assets'/f'tileset{k}.rgba').write_bytes(raw)
  sheet=Image.new('RGBA',(9*48,4*60));preview=Image.new('RGB',(9*58,4*70),(43,51,60))
  for i,t in enumerate(tiles):
   x=i%9;y=i//9;sheet.paste(t,(x*48,y*60));preview.paste(t,(x*58+5,y*70+5),t)
  sheet.save(ROOT/'assets'/f'tileset{k}.png');preview.resize((1044,560),Image.Resampling.NEAREST).save(ROOT/'previews'/f'tileset{k}.png')
  print(name,len(raw),hashlib.sha256(raw).hexdigest())
if __name__=='__main__':main()
