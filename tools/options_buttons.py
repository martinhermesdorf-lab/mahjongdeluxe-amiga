from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
# Composite supersampled button edges against the exact underlying panel crop.
panel=Image.open('assets/panel.png').convert('RGB')
labels=['Back','Classic Blue','Jade Classic','Classic Lilac','Window Mode','Fullscreen','Yes - Exit','Easy','Medium','Hard','Previous','Next','Relax','Timed','Game Settings','Play','Options','Highscores','Help','Credits','Exit']
rects=[(230,450,300,35)]+[(200,216,175,40)]*3+[(200,312,175,40)]*2+[(230,230,300,45),(180,140,125,40),(317,140,125,40),(454,140,125,40),(180,195,125,45),(454,195,125,45),(180,265,190,45),(390,265,189,45),(230,382,300,55)]+[(230,110+i*60,300,45) for i in range(6)]
labels += ['Next Level','Replay Level','Main Menu']
rects += [(230,285,300,45),(230,350,300,45),(230,415,300,45)]
labels += ['Screen Mode']
rects += [(385,312,175,40)]
labels += ['Music: On','Music: Off','Sound: On','Sound: Off']
rects += [(200,264,175,40)]*2+[(385,264,175,40)]*2
labels += ['Koi Pond','River Valley','Stone Garden','Old Shrine','Fox Priestess']
rects += [(385,216,175,40)]*5
S=4
for i,(label,(x,y,w,h)) in enumerate(zip(labels,rects)):
 if i not in (1,2,3,29,30,31,32,33): continue
 W,H=w*S,h*S
 base=panel.crop((x-148,y-58,x-148+w,y-58+h)).resize((W,H),Image.Resampling.BICUBIC)
 # Keep the original dark green interior, with a continuous nested gold bevel.
 old=Image.frombytes('RGB',(w,h),Path(f'assets/mb{i}.rgb').read_bytes()) if False else None
 tex=base.point(lambda v:int(v*.62))
 mask=Image.new('L',(W,H)); d=ImageDraw.Draw(mask);d.rounded_rectangle((S,S,W-S-1,H-S-1),radius=H//2-S,fill=255)
 base.paste(tex,(0,0),mask)
 d=ImageDraw.Draw(base)
 for j,col in enumerate([(55,29,4),(160,94,15),(255,224,121),(255,244,184),(193,126,26),(83,43,5)]):
  a=S+j*3;d.rounded_rectangle((a,a,W-1-a,H-1-a),radius=H//2-a,outline=col,width=3)
 f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSerif-BoldItalic.ttf',min(25,h-10)*S)
 while d.textlength(label,font=f)>W-24*S:f=ImageFont.truetype(f.path,f.size-1)
 b=d.textbbox((0,0),label,font=f);xx=(W-b[2]+b[0])//2;yy=(H-b[3]+b[1])//2-b[1]
 d.text((xx+S,yy+S),label,font=f,fill=(4,12,7));d.text((xx,yy),label,font=f,fill=(255,214,99))
 out=base.resize((w*2,h*2),Image.Resampling.LANCZOS);Path(f'assets/mb{i}.rgb').write_bytes(out.tobytes())
