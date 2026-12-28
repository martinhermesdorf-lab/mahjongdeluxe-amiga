from PIL import Image,ImageDraw,ImageFont,ImageFilter
import numpy as np, cv2
from pathlib import Path
from scipy.ndimage import gaussian_filter
root=Path(__file__).resolve().parent
im=Image.open(root/'title-source.png').convert('RGB'); a=np.array(im); mask=np.zeros(a.shape[:2],np.uint8); mask[465:545,535:915]=255
# use surrounding pond pixels to reconstruct the plaque region
out=cv2.inpaint(a,mask,12,cv2.INPAINT_TELEA); im=Image.fromarray(out).resize((1024,768),Image.Resampling.LANCZOS); im.save('assets/title.png'); Path('assets/title.rgb').write_bytes(im.tobytes())
rng=np.random.default_rng(42)
def marble(w,h):
 y,x=np.mgrid[:h,:w]; n=np.zeros((h,w));
 for k,amp in [(4,1),(8,.5),(16,.24),(32,.11),(64,.05),(128,.025)]:
  n+=np.asarray(Image.fromarray(rng.random((k,k)).astype('float32')).resize((w,h),Image.Resampling.BICUBIC))*amp
 v=np.abs(np.sin(10*n+3*x/w+2*y/h)); vein=np.exp(-v*15); fine=np.exp(-np.abs(np.sin(24*n+2*y/h))*28); z=np.clip(n/1.5,0,1)
 return Image.fromarray(np.uint8(np.clip(np.stack([3+10*z+100*vein+32*fine,12+45*z+155*vein+60*fine,8+23*z+92*vein+36*fine],-1),0,255)))
# use actual approved artwork's large text-free bottom band, tiled with reflections, without narrow-strip stretching
source=Image.open(root/'marble-source.png').convert('RGB'); tex=source.crop((45,1225,1130,1290)); # supplemental procedural field instead of stretching this strip
panel=marble(465,445); panel.save('assets/panel.png'); Path('assets/panel.rgb').write_bytes(panel.tobytes())
font='/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-BoldItalic.ttf'
def lettering(im,label,size):
 d=ImageDraw.Draw(im); f=ImageFont.truetype(font,size); b=d.textbbox((0,0),label,font=f); x=(im.width-b[2]+b[0])//2;y=(im.height-b[3]+b[1])//2-b[1]; d.text((x+1,y+2),label,font=f,fill=(4,12,7));d.text((x,y),label,font=f,fill=(255,214,99))
labels=['Back','Classic Blue','Jade Classic','Classic Lilac','Window Mode','Fullscreen','Yes - Exit','Easy','Medium','Hard','Previous','Next','Relax','Timed','Start Level','Play','Options','Highscores','Help','Credits','Exit']
sizes=[(300,35)]+[(360,40)]*5+[(300,45)]+[(125,40)]*3+[(125,45)]*2+[(190,45),(189,45),(300,55)]+[(300,45)]*6
for i,(label,(w,h)) in enumerate(zip(labels,sizes)):
 im=marble(w,h); d=ImageDraw.Draw(im)
 for j,col in enumerate([(18,10,2),(135,75,8),(255,220,110),(255,244,170),(170,105,15),(60,35,5)]):
  d.rounded_rectangle((j,j,w-1-j,h-1-j),radius=h//2-j,outline=col,width=1)
 lettering(im,label,min(25,h-10));Path(f'assets/mb{i}.rgb').write_bytes(im.tobytes())
# alpha mask: only glyph pixels, no opaque plaque
im=Image.new('L',(192,144));d=ImageDraw.Draw(im);f=ImageFont.truetype(font,16)
for i in range(96):
 g=Image.new('L',(12,24));gd=ImageDraw.Draw(g);b=gd.textbbox((0,0),chr(i+32),font=f);gd.text(((12-b[2]+b[0])//2, (24-b[3]+b[1])//2-b[1]),chr(i+32),font=f,fill=255);im.paste(g,((i%16)*12,(i//16)*24))
Path('assets/goldfont.mask').write_bytes(im.tobytes());Path('assets/goldfont.rgb').unlink(missing_ok=True)
