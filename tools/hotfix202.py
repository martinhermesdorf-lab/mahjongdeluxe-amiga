from PIL import Image,ImageDraw,ImageFont
import numpy as np
from pathlib import Path
from scipy.ndimage import gaussian_filter
rng=np.random.default_rng(42)
def marble(w,h):
 n=np.zeros((h,w));
 for k in [4,8,16,32,64,128]:
  a=rng.random((k,k)); n+=np.asarray(Image.fromarray(a.astype('float32')).resize((w,h),Image.Resampling.BICUBIC))/k**.55
 y,x=np.mgrid[:h,:w]; v=np.abs(np.sin(18*n+ x/w*5+y/h*3)); veins=np.exp(-v*22); fine=np.exp(-np.abs(np.sin(67*n+x/w*8))*35); z=np.clip(n*2,0,1); return Image.fromarray(np.uint8(np.clip(np.stack([5+12*z+65*veins+15*fine,22+47*z+115*veins+35*fine,12+29*z+72*veins+22*fine],-1),0,255)))
font='/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-BoldItalic.ttf'
def text(im,label,size):
 d=ImageDraw.Draw(im); f=ImageFont.truetype(font,size); b=d.textbbox((0,0),label,font=f); x=(im.width-b[2]+b[0])//2;y=(im.height-b[3]+b[1])//2-b[1]; d.text((x+1,y+2),label,font=f,fill=(4,12,7));d.text((x,y),label,font=f,fill=(255,214,99))
labels=['Back','Classic Blue','Jade Classic','Classic Lilac','Window Mode','Fullscreen','Yes - Exit','Easy','Medium','Hard','Previous','Next','Relax','Timed','Start Level','Play','Options','Highscores','Help','Credits','Exit']
sizes=[(300,35)]+[(360,40)]*5+[(300,45)]+[(125,40)]*3+[(125,45)]*2+[(190,45),(189,45),(300,55)]+[(300,45)]*6
for i,(label,(w,h)) in enumerate(zip(labels,sizes)):
 im=marble(w,h);d=ImageDraw.Draw(im);d.rounded_rectangle((1,1,w-2,h-2),radius=h//2-1,outline=(226,168,53),width=3);d.rounded_rectangle((4,4,w-5,h-5),radius=h//2-4,outline=(255,226,137),width=1);text(im,label,min(25,h-10));Path(f'assets/mb{i}.rgb').write_bytes(im.tobytes())
panel=marble(465,445);Path('assets/panel.rgb').write_bytes(panel.tobytes())
# glyph atlas: opaque gold letters on dark green plaque, fixed cells; dynamic strings use bitmap glyphs
im=Image.new('RGB',(16*12,6*24),(9,30,19))
for i in range(96):
 g=Image.new('RGB',(12,24),(9,30,19));text(g,chr(i+32),17);im.paste(g,((i%16)*12,(i//16)*24))
Path('assets/goldfont.rgb').write_bytes(im.tobytes())
im=Image.open('assets/title.png').convert('RGB');d=ImageDraw.Draw(im);d.rectangle((292,249,468,271),fill=(104,22,12));im.save('assets/title.png');Path('assets/title.rgb').write_bytes(im.tobytes())
p=Path('src/main.c');s=p.read_text().replace('0.9.20.1','0.9.20.2');s=s.replace('static int save_error=0;','static int save_error=0,pref_full=0;').replace('tileset=v; fclose(f);','tileset=v; if(fscanf(f,"%d",&v)==1&&(v==0||v==1))pref_full=v; fclose(f);').replace('fprintf(f,"%d\\n",tileset)','fprintf(f,"%d\\n%d\\n",tileset,maximized)')
s=s.replace('static void DrawSplash','static void GoldSay(struct RastPort *,int,int,const char *);\nstatic void DrawSplash',1).replace('Say(w->RPort,338,267,"V0.9.20.2 ASM")','GoldSay(w->RPort,302,271,"V0.9.20.2 ASM")')
a=s.index('static void MenuButton');s=s[:a]+'''static void GoldSay(struct RastPort *rp,int x,int y,const char *str){
 UBYTE *font,*row; int n=strlen(str),w=n*10,h=20,pw,ph,xx,yy,c,gx,gy,k; if(!n)return; if(w>420){w=420;} if(x+w>600)x=600-w; if(x<155)x=155;
 pw=sx(x+w)-sx(x);ph=sy(y)-sy(y-h);if(!rtg||pw<=0||ph<=0)return;
 font=ReadAsset("PROGDIR:assets/goldfont.rgb",192UL*144*3);if(!font)return;row=AllocMem((ULONG)pw*3,MEMF_PUBLIC);if(row){for(yy=0;yy<ph;yy++){gy=yy*24/ph;for(xx=0;xx<pw;xx++){k=xx*n*12/pw;c=(unsigned char)str[k/12]-32;if(c<0||c>=96)c=0;gx=(c%16)*12+k%12;memcpy(row+3*xx,font+3*((c/16*24+gy)*192+gx),3);}RGBWrite(rp,row,pw*3,sx(x),sy(y-h)+yy,pw,1);WaitBlit();}FreeMem(row,(ULONG)pw*3);}FreeMem(font,192UL*144*3);
}
'''+s[a:];s=s.replace('"START LEVEL"};int i;char name[24];','"START LEVEL","PLAY","OPTIONS","HIGHSCORES","HELP","CREDITS","EXIT"};int i;char name[24];').replace('for(i=0;i<15;i++)','for(i=0;i<21;i++)').replace('MenuArt(rp,name,300,48,x,y,w,h)','MenuArt(rp,name,w,h,x,y,w,h)');a=s.index('static void DrawTitleMode');b=s.index('static void DrawTitle(',a);q=s[a:b].replace('Say(rp,','GoldSay(rp,').replace('if(menu_page==0){menu_art_ok=MenuArt(rp,"menu.rgb",470,450,145,55,470,450);if(menu_art_ok)return;}','menu_art_ok=0;').replace('if(menu_page!=0)MenuArt(rp,"panel.rgb",470,450,148,58,465,445);','MenuArt(rp,"panel.rgb",465,445,148,58,465,445);GoldSay(rp,255,90,"MAHJONG DELUXE 0.9.20.2");').replace('GoldSay(rp,270,90,"MAHJONG DELUXE 0.9.20.2");','');s=s[:a]+q+s[b:];s=s.replace('    printf("Window OK:', '''    if(pref_full){struct Window *nw;restore_x=win->LeftEdge;restore_y=win->TopEdge;restore_w=win->Width;restore_h=win->Height;
    nw=OpenWindowTags(NULL,WA_CustomScreen,win->WScreen,WA_Left,0,WA_Top,0,WA_Width,win->WScreen->Width,WA_Height,win->WScreen->Height,WA_Borderless,TRUE,WA_Activate,TRUE,WA_SimpleRefresh,TRUE,WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_VANILLAKEY|IDCMP_INTUITICKS|IDCMP_REFRESHWINDOW|IDCMP_NEWSIZE,TAG_END);
    if(nw){CloseWindow(win);win=nw;maximized=1;}else Log("Saved fullscreen unavailable; using window");}
    printf("Window OK:''');p.write_text(s);p=Path('Makefile');p.write_text(p.read_text().replace('0.9.20.1','0.9.20.2'))
