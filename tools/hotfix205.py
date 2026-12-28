from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
p=Path('src/main.c');s=p.read_text()
s=s.replace('"START LEVEL");MenuButton(rp,230,450','"START LEVEL");MenuButton(rp,230,450') # remove old button below
s=s.replace('MenuButton(rp,230,340,300,55,"START LEVEL");','GoldSay(rp,310,125,"GAME SETTINGS");')
s=s.replace('"START LEVEL","PLAY"','"GAME SETTINGS","PLAY"')
s=s.replace('GoldSay(rp,220,325,"MUSIC / SOUND: NOT AVAILABLE");','GoldSay(rp,220,325,"MUSIC / SOUND: NOT AVAILABLE");MenuButton(rp,230,340,300,55,"GAME SETTINGS");')
s=s.replace("if(y>=215&&y<255)return 'f';}","if(y>=215&&y<255)return 'f';if(x>=230&&x<530&&y>=340&&y<395)return 136;}")
s=s.replace('if(x>=230&&x<530){if(y>=340&&y<395)return 13;}return 0;','return 0;')
s=s.replace('if(!screen_mode&&code>=128&&code<=135){if(code==135){running=FALSE;break;}menu_page=code==134?0:code-127;DrawTitle(win);continue;}','if(!screen_mode&&code>=128&&code<=136){if(code==135){running=FALSE;break;}if(code==128){SavePrefs(win);screen_mode=1;StartLevel();DrawBoard(win);continue;}if(code==136)menu_page=1;else if(code==134)menu_page=menu_page==1?2:0;else menu_page=code-127;DrawTitle(win);continue;}')
s=s.replace('if(!screen_mode&&code==13&&menu_page==0){menu_page=1;DrawTitle(win);continue;}','if(!screen_mode&&code==13&&menu_page==0){SavePrefs(win);screen_mode=1;StartLevel();DrawBoard(win);continue;}')
s=s.replace('else { menu_page=menu_page?0:6; DrawTitle(win); }','else { menu_page=menu_page==1?2:menu_page?0:6; DrawTitle(win); }')
s=s.replace('} else if(code==13 && menu_page==1) { screen_mode=1; StartLevel(); DrawBoard(win); }','}')
s=s.replace('if(!screen_mode) DrawTitleMode(win,0);','if(!screen_mode) { SavePrefs(win); DrawTitleMode(win,0); }')
s=s.replace('Layout(win);if(screen_mode)DrawBoard(win);else DrawTitle(win);','Layout(win);SavePrefs(win);if(screen_mode)DrawBoard(win);else DrawTitle(win);')
# improve small text by sampling high-resolution glyph mask and blending against exact panel pixels
start=s.index('static void GoldSay(struct RastPort *rp,int x,int y,const char *str){');end=s.index('static void MenuButton',start)
s=s[:start]+'''static void GoldSay(struct RastPort *rp,int x,int y,const char *str){
 UBYTE *font,*row,*panel; int n=strlen(str),w=n*10,h=20,pw,ph,xx,yy,c,gx,gy,k,alpha,px,py,ch,off; ULONG fx,fy,ax,ay,a,b; int gold[3];
 if(!n)return;if(w>420)w=420;if(x+w>600)x=600-w;if(x<155)x=155;
 pw=sx(x+w)-sx(x);ph=sy(y)-sy(y-h);if(!rtg||pw<=0||ph<=0)return;
 font=ReadAsset("PROGDIR:assets/goldfont.mask",384UL*288);panel=ReadAsset("PROGDIR:assets/panel.rgb",465UL*445*3);row=AllocMem((ULONG)pw*3,MEMF_PUBLIC);
 if(font&&panel&&row){for(yy=0;yy<ph;yy++){gy=yy*48/ph;gold[0]=255;gold[1]=235-gy;gold[2]=140-gy;for(xx=0;xx<pw;xx++){
 k=xx*n*24/pw;c=(unsigned char)str[k/24]-32;if(c<0||c>=96)c=0;gx=(c%16)*24+k%24;alpha=font[(c/16*48+gy)*384+gx];
 fx=(ULONG)(sx(x)+xx-sx(148))*464*256/(sx(613)-sx(148)-1);fy=(ULONG)(sy(y-h)+yy-sy(58))*444*256/(sy(503)-sy(58)-1);px=fx>>8;py=fy>>8;ax=fx&255;ay=fy&255;if(px>463){px=463;ax=255;}if(py>443){py=443;ay=255;}off=(py*465+px)*3;
 for(ch=0;ch<3;ch++){a=panel[off+ch]*(256-ax)+panel[off+3+ch]*ax;b=panel[off+1395+ch]*(256-ax)+panel[off+1398+ch]*ax;row[xx*3+ch]=(((a*(256-ay)+b*ay+32768)>>16)*(255-alpha)+gold[ch]*alpha+127)/255;}}
 RGBWrite(rp,row,pw*3,sx(x),sy(y-h)+yy,pw,1);WaitBlit();}}
 if(row)FreeMem(row,(ULONG)pw*3);if(panel)FreeMem(panel,465UL*445*3);if(font)FreeMem(font,384UL*288);
}
'''+s[end:];p.write_text(s)
# new label uses identical dimensions and panel position as old start button
p=Path('tools/hotfix204.py');s=p.read_text().replace("'Start Level'","'Game Settings'");p.write_text(s);exec(compile(s,str(p),'exec'))
im=Image.new('L',(384,288));f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-BoldItalic.ttf',30)
for i in range(96):
 g=Image.new('L',(24,48));d=ImageDraw.Draw(g);b=d.textbbox((0,0),chr(i+32),font=f);d.text(((24-b[2]-b[0])//2,(48-b[3]-b[1])//2),chr(i+32),font=f,fill=255);im.paste(g,(i%16*24,i//16*48))
Path('assets/goldfont.mask').write_bytes(im.tobytes())
