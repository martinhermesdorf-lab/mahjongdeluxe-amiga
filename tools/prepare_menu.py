from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
im=Image.open('tools/marble-source.png').convert('RGB'); print(im.size)
# exact approved artwork as main panel, scaled to existing menu geometry; individual button positions remapped below
im.resize((470,450),Image.Resampling.LANCZOS).save('assets/menu.png');Path('assets/menu.rgb').write_bytes(im.resize((470,450),Image.Resampling.LANCZOS).tobytes())
# reusable texture sampled from left margin, and bitmap buttons for submenus
tex=im.crop((30,270,120,1190)).resize((470,450),Image.Resampling.BICUBIC); tex=Image.blend(tex,Image.new('RGB',tex.size,(8,25,17)),.45);Path('assets/panel.rgb').write_bytes(tex.tobytes())
font='/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-BoldItalic.ttf'
labels=['BACK','CLASSIC BLUE','JADE CLASSIC','CLASSIC LILAC','WINDOW MODE','FULLSCREEN','YES - EXIT','EASY','MEDIUM','HARD','PREVIOUS','NEXT','RELAX','TIMED','START LEVEL']
for i,label in enumerate(labels):
 b=im.crop((130,288,1015,426)).resize((300,48),Image.Resampling.LANCZOS); # replace central original lettering with marble texture
 b.paste(tex.resize((230,36)),(35,6)); d=ImageDraw.Draw(b); f=ImageFont.truetype(font,24 if len(label)<13 else 20); box=d.textbbox((0,0),label.title(),font=f); x=(300-(box[2]-box[0]))//2;y=(48-(box[3]-box[1]))//2-box[1];d.text((x+1,y+2),label.title(),font=f,fill=(10,15,8));d.text((x,y),label.title(),font=f,fill=(255,211,91));Path(f'assets/mb{i}.rgb').write_bytes(b.tobytes())
p=Path('src/main.c');s=p.read_text();s=s.replace('0.9.20 ASM','0.9.20.1 ASM').replace('0.9.20"','0.9.20.1"');a=s.index('static void DrawPlayMode');b=s.index('static int menu_page',a);s=s[:a]+s[b:];a=s.index('static void MenuButton');s=s[:a]+'''static int MenuArt(struct RastPort *rp,const char *name,int aw,int ah,int x,int y,int w,int h){
 UBYTE *art,*row; int xx,yy,pw=sx(x+w)-sx(x),ph=sy(y+h)-sy(y); char path[100];
 if(!rtg||pw<=0||ph<=0||pw>16000)return 0;
 sprintf(path,"PROGDIR:assets/%s",name);art=ReadAsset(path,(ULONG)aw*ah*3);if(!art)return 0;
 row=AllocMem((ULONG)pw*3,MEMF_PUBLIC);if(!row){FreeMem(art,(ULONG)aw*ah*3);return 0;}
 for(yy=0;yy<ph;yy++){UBYTE *src=art+((ULONG)yy*ah/ph)*aw*3;for(xx=0;xx<pw;xx++)memcpy(row+3*xx,src+3*((ULONG)xx*aw/pw),3);RGBWrite(rp,row,pw*3,sx(x),sy(y)+yy,pw,1);WaitBlit();}
 FreeMem(row,(ULONG)pw*3);FreeMem(art,(ULONG)aw*ah*3);return 1;
}
'''+s[a:];s=s.replace(' Pen(rp,53);Fill(rp,x+3', ''' const char *labels[]={"BACK","CLASSIC BLUE","JADE CLASSIC","CLASSIC LILAC","WINDOW MODE","FULLSCREEN","YES - EXIT","EASY","MEDIUM","HARD","PREVIOUS","NEXT","RELAX","TIMED","START LEVEL"};int i;char name[24];
 for(i=0;i<15;i++)if(!strcmp(label,labels[i])){sprintf(name,"mb%d.rgb",i);if(MenuArt(rp,name,300,48,x,y,w,h))return;break;}
 Pen(rp,53);Fill(rp,x+3''',1)
s=s.replace(' if(menu_page==1){DrawPlayMode(w,1);MenuButton(rp,20,20,100,30,"BACK");return;}','')
s=s.replace(' Background(w,rp);Pen(rp,53);',' Background(w,rp);if(menu_page==0&&MenuArt(rp,"menu.rgb",470,450,145,55,470,450))return;Pen(rp,53);',1)
s=s.replace(' if(menu_page==0){const char *names[]=', ''' if(menu_page!=0)MenuArt(rp,"panel.rgb",470,450,148,58,465,445);
 if(menu_page==1){MenuButton(rp,180,140,125,40,"EASY");MenuButton(rp,317,140,125,40,"MEDIUM");MenuButton(rp,454,140,125,40,"HARD");MenuButton(rp,180,195,125,45,"PREVIOUS");MenuButton(rp,454,195,125,45,"NEXT");sprintf(line,"LEVEL %03d %s",current_level,solved[current_level-1]?"DONE":"");Pen(rp,53);Say(rp,320,220,line);MenuButton(rp,180,265,190,45,"RELAX");MenuButton(rp,390,265,189,45,"TIMED");sprintf(line,"MODE: %s",timed?"TIMED":"RELAX");Say(rp,320,320,line);MenuButton(rp,230,340,300,55,"START LEVEL");MenuButton(rp,230,450,300,35,"BACK");return;}
 if(menu_page==0){const char *names[]=''')
s=s.replace('if(x>=230&&x<530&&y>=110&&y<455&&(y-110)%60<45)return 128+(y-110)/60;', 'if(x>=198&&x<562){int i;for(i=0;i<6;i++){int top=55+(288+i*155)*450/1307;if(y>=top&&y<top+48)return 128+i;}}')
s=s.replace('if(x>=20&&x<120&&y>=20&&y<50)return 134;','if(x>=230&&x<530&&y>=450&&y<485)return 134;').replace(" if(y>=405&&y<440){if(x>=180&&x<370)return 'g';if(x>=390&&x<579)return 'f';}", '').replace('if(y>=445&&y<475)return 27;','')
p.write_text(s);p=Path('Makefile');p.write_text(p.read_text().replace('0.9.20','0.9.20.1'))
