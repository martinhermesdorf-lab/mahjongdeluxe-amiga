/* SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission for the PFPlayer object file: see LICENSE-EXCEPTION.txt. */
#include <exec/types.h>
#include <exec/exec.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <graphics/gfx.h>
#include <graphics/rastport.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <libraries/asl.h>
#include <proto/asl.h>
#include <proto/dos.h>
#include <proto/locale.h>
#include <proto/icon.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>
#include <graphics/modeid.h>
#include <graphics/displayinfo.h>
#include <intuition/screens.h>
#include <utility/hooks.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#include <time.h>
/* libnix: referencing __stkinit moves the program to a stack of __stack bytes. */
unsigned long __stack=131072;
extern void __stkinit(void);
void *__stkinit_ref=(void *)__stkinit;
__attribute__((used)) static const char version_tag[]="$VER: MahjongDeluxe 1.4beta (2.1.2027)";
#include <graphics/view.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
static FILE *debug_log;
static void LogOpen(void) { debug_log=fopen("PROGDIR:MahjongDeluxe.log","w"); }
static void LogClose(void) { if(debug_log){fclose(debug_log);debug_log=NULL;} }
static void Logf(const char *fmt, ...) { va_list ap; if(!debug_log)return; va_start(ap,fmt); vfprintf(debug_log,fmt,ap); va_end(ap); fflush(debug_log); }
static void Log(const char *s) { Logf("%s\n",s); }
#include "background.h"
#include "glyphs.h"
#include "uifont.h"
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;
#include "mahjong.h"
#include "sound.h"
struct Library *CyberGfxBase;
struct Library *AslBase;
struct LocaleBase *LocaleBase;
struct Library *IconBase;
/* Texts stand in both languages where they are used; the build converts them to Latin-1. */
static int german=0;
static const char *T(const char *en,const char *de){return german?de:en;}
/* First start: German if it is the preferred language of the system. */
static void SystemLanguage(void){
 struct Locale *l;
 if(!(LocaleBase=(struct LocaleBase *)OpenLibrary("locale.library",38)))return;
 if((l=OpenLocale(NULL))){if(l->loc_PrefLanguages[0])german=!strncmp((const char *)l->loc_PrefLanguages[0],"deutsch",7);CloseLocale(l);}
 CloseLibrary((struct Library *)LocaleBase);LocaleBase=NULL;
}
/* Place in the bitmap fonts: ASCII 32..126, then the German letters. */
#define GLYPHS 102
static int Glyph(int c){
 static const unsigned char extra[]={196,214,220,228,246,252,223}; int i;
 c&=255;if(c>=32&&c<=126)return c-32;
 for(i=0;i<7;i++)if(c==extra[i])return 95+i;
 return '?'-32;
}
extern ULONG CgxIsCyberModeID(struct Library *,ULONG);
/* All arguments are longwords on the stack; see scale.s. */
extern ULONG CgxWritePixelArray(struct Library *,APTR,ULONG,ULONG,ULONG,struct RastPort *,ULONG,ULONG,ULONG,ULONG,ULONG);
extern void ScaleRow68k(const UBYTE *asm("a0"),UBYTE *asm("a1"),ULONG asm("d0"),ULONG asm("d1"),ULONG asm("d2"),ULONG asm("d3"),ULONG asm("d4"));
static int asm_ok=0;
static void ScaleRow(const UBYTE *src,UBYTE *dst,int out,int in,int start,int count,int bpp){int x;if(asm_ok)ScaleRow68k(src,dst,out,in,(ULONG)start*in,count,bpp);else for(x=0;x<count;x++)memcpy(dst+x*bpp,src+4*((long)(start+x)*in/out),bpp);}
static void TestScale(void){UBYTE src[28],a[52],b[52];int i,w,k,n;for(i=0;i<28;i++)src[i]=(UBYTE)(i*19);asm_ok=1;for(w=1;w<=13;w++)for(k=3;k<=4;k++)for(n=0;n<w;n++){memset(a,0x55,sizeof a);memset(b,0x55,sizeof b);ScaleRow68k(src,a,w,7,n*7,w-n,k);for(i=n;i<w;i++)memcpy(b+(i-n)*k,src+4*(i*7/w),k);if(memcmp(a,b,sizeof a))asm_ok=0;}Log(asm_ok?"ASM scale self-test OK":"ASM scale self-test FAILED; C fallback");}
static UBYTE *rgb=NULL,*atlas=NULL;
static UBYTE *rgbscaled=NULL;
static ULONG rgbsize=0;
static int rgbrows=0;
static void FreeScaledRGB(void){if(rgbscaled){ULONG *g=(ULONG *)(rgbscaled+rgbsize);if(g[0]!=0x4d443914UL || g[1]!=0xabcdef01UL) Log("ERROR: scaled RGB guard damaged");FreeMem(rgbscaled,rgbsize+8);rgbscaled=NULL;}}
static UBYTE *AllocScaledRGB(ULONG n){UBYTE *p=AllocMem(n+8,MEMF_FAST|MEMF_PUBLIC);if(!p)p=AllocMem(n+8,MEMF_PUBLIC);if(p){ULONG *g=(ULONG *)(p+n);g[0]=0x4d443914UL;g[1]=0xabcdef01UL;}return p;}
static int tileset=0,rtg=0,maximized=0,restore_x,restore_y,restore_w,restore_h;
/* Large files go straight from dos.library to their place in memory, not through the buffer of stdio. */
static int ReadPart(const char *name,ULONG offset,UBYTE *p,ULONG size){
 BPTR f=Open((STRPTR)name,MODE_OLDFILE); int ok;
 if(!f)return 0;
 ok=(!offset||Seek(f,offset,OFFSET_BEGINNING)>=0)&&Read(f,p,size)==(LONG)size;
 Close(f);return ok;
}
static UBYTE *ReadAsset(const char *name,ULONG size){UBYTE *p=AllocMem(size,MEMF_PUBLIC);if(p&&!ReadPart(name,0,p,size)){FreeMem(p,size);p=NULL;}return p;}
/* A tile set as stored: 256 RGB colours, then 34 pictures with one colour number per pixel, 0 is
 * transparent (tools/generate_tiles.py). Faces() reduces them to the size on the screen. */
#define FACE_W 96
#define FACE_H 120
#define ATLAS_SIZE (768UL+34UL*FACE_W*FACE_H)
#define TILESETS 5
static const char *const tileset_name[TILESETS]={"CLASSIC BLUE","JADE CLASSIC","CLASSIC LILAC","LIGHT JADE","DARK JADE"};
static UBYTE *atlases[TILESETS];
/* A tile set is read when it is first needed. */
static UBYTE *Atlas(int i){
 char name[80];
 if(!atlases[i]){sprintf(name,"PROGDIR:assets/tileset%d.dat",i+1);atlases[i]=ReadAsset(name,ATLAS_SIZE);Logf("Tile set %d: %s\n",i+1,atlases[i]?"OK":"unavailable");}
 return atlases[i];
}
static void LoadAtlases(void){int i;for(i=0;i<TILESETS;i++)if(Atlas((tileset+i)%TILESETS)){tileset=(tileset+i)%TILESETS;break;}atlas=atlases[tileset];}
static void SwitchAtlas(void){int i,next;WaitBlit();for(i=1;i<=TILESETS;i++){next=(tileset+i)%TILESETS;if(!rtg||Atlas(next)){tileset=next;atlas=atlases[next];break;}}Log("Tile set switch complete");}
static void FreeFaces(void);
static void FreeAtlases(void){int i;WaitBlit();FreeFaces();atlas=NULL;for(i=0;i<TILESETS;i++)if(atlases[i]){FreeMem(atlases[i],ATLAS_SIZE);atlases[i]=NULL;}}
/* Selectable background pictures, 4:3, RGBA. Only the current one is kept in memory. */
#define BACKGROUNDS 6
#define BACK_W 768
#define BACK_H 576
#define BACKGROUND_SIZE ((ULONG)BACK_W*BACK_H*4)
static const char *const background_name[BACKGROUNDS]={"KOI POND","RIVER VALLEY","STONE GARDEN","OLD SHRINE","FOX PRIESTESS","GOLDEN DRAGON"};
static int background=0;
static int shadows=1;                          /* tiles throw shadows, D switches */
static int ReadBackground(int n){
 char name[40]; int ok=0; BPTR f;
 if(n)sprintf(name,"PROGDIR:assets/background%d.rgba",n+1);else strcpy(name,"PROGDIR:assets/background.rgba");
 /* a file of another size is not one of ours */
 if((f=Open((STRPTR)name,MODE_OLDFILE))){ok=Seek(f,0,OFFSET_END)>=0&&Seek(f,0,OFFSET_BEGINNING)==(LONG)BACKGROUND_SIZE&&Read(f,rgb,BACKGROUND_SIZE)==(LONG)BACKGROUND_SIZE;Close(f);}
 Logf("Background picture %d: %s\n",n+1,ok?"OK":"unavailable");
 return ok;
}
/* Load the picture n or, if it is missing, the next one that can be read. */
static int LoadBackground(int n){int i;for(i=0;i<BACKGROUNDS;i++)if(ReadBackground((n+i)%BACKGROUNDS)){background=(n+i)%BACKGROUNDS;return 1;}return 0;}
/* Screen without graphics card: AGA, 640 x 512 with 256 colours. The pictures stay 24 bit in
 * memory; they are dithered and mapped to the palette when they are written to the screen.
 * assets/agaN.pal (tools/aga_palettes.py): 256 colours, then the pen for each 15 bit colour. */
#define AGA_W 640
#define AGA_H 512
#define AGA_LUT 32768UL
static int aga=0,aga_forced=0,aga_palette=-1;   /* aga_forced: chosen by the player */
static int aga_direct=0;                       /* the screen has ordinary planes */
static UBYTE *aga_lut=NULL;
static UWORD *aga_quant=NULL;                  /* [y&3][channel][256][x&3] parts of the 15 bit colour, dithered */
static UBYTE aga_colour[768];
#define AGA_QUANT (4UL*3*256*4*sizeof(UWORD))
static void PackFree(void);
static void AgaFree(void){if(aga_lut)FreeMem(aga_lut,AGA_LUT);if(aga_quant)FreeMem(aga_quant,AGA_QUANT);aga_lut=NULL;aga_quant=NULL;aga_palette=-1;PackFree();}
static int AgaTables(void){
 static const UBYTE order[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 int c,d,v,q,x,y; UWORD *t;
 if(!aga_lut)aga_lut=AllocMem(AGA_LUT,MEMF_PUBLIC);
 if(!aga_quant&&(aga_quant=AllocMem(AGA_QUANT,MEMF_PUBLIC)))
  for(t=aga_quant,y=0;y<4;y++)for(c=0;c<3;c++)for(v=0;v<256;v++)for(x=0;x<4;x++){d=order[y][x];q=v+4+((2*d-15)*3)/8;if(q<0)q=0;if(q>255)q=255;*t++=(q>>3)<<(10-5*c);}
 return aga_lut&&aga_quant;
}
static int AgaRead(int n){
 char name[40];
 sprintf(name,"PROGDIR:assets/aga%d.pal",n);
 return ReadPart(name,0,aga_colour,768)&&ReadPart(name,768,aga_lut,AGA_LUT);
}
/* assets/aga.pack (tools/aga_pack.py): the title screen as pens and the pictures of the menu, all
 * in exactly the size the AGA screen needs. What is missing there is scaled as on other screens. */
struct PackEntry { char name[16]; UWORD w,h; ULONG offset; };
#define PACK_FILE "PROGDIR:assets/aga.pack"
#define PACK_MAX 1000
static struct PackEntry *pack=NULL;
static ULONG pack_count=0;
static int pack_tried=0;
static void PackFree(void){if(pack)FreeMem(pack,pack_count*sizeof *pack);pack=NULL;pack_tried=0;}
static int PackRead(const char *name,int w,int h,int bpp,UBYTE *to){
 ULONG head[2],i;
 if(!pack_tried){
  pack_tried=1;
  if(ReadPart(PACK_FILE,0,(UBYTE *)head,8)&&head[0]==0x4d445031UL&&head[1]>0&&head[1]<=PACK_MAX){
   pack_count=head[1];pack=(struct PackEntry *)AllocMem(pack_count*sizeof *pack,MEMF_PUBLIC);
   if(pack&&!ReadPart(PACK_FILE,8,(UBYTE *)pack,pack_count*sizeof *pack)){FreeMem(pack,pack_count*sizeof *pack);pack=NULL;}
  }
  Logf("AGA pictures: %s\n",pack?"OK":"unavailable, scaling instead");
 }
 if(pack)for(i=0;i<pack_count;i++)if(pack[i].w==w&&pack[i].h==h&&!strncmp(pack[i].name,name,16))return ReadPart(PACK_FILE,pack[i].offset,to,(ULONG)w*h*bpp);
 return 0;
}
static UBYTE AgaPen(int r,int g,int b){return aga_lut[(ULONG)(r>>3)<<10|(g>>3)<<5|b>>3];}
extern void AgaMap3(const UBYTE *asm("a0"),UBYTE *asm("a1"),const UWORD *asm("a2"),const UBYTE *asm("a3"),LONG asm("d0"));
extern void AgaMap4(const UBYTE *asm("a0"),UBYTE *asm("a1"),const UWORD *asm("a2"),const UBYTE *asm("a3"),LONG asm("d0"));
/* One line of w pixels for column x of line y as pens. */
static void AgaMapRow(const UBYTE *s,UBYTE *d,int x,int y,int w,int bpp){
 const UWORD *t=aga_quant+(y&3)*(3*256*4),*q; int n;
 for(;w>0&&(x&3);w--,x++,s+=bpp){q=t+(x&3);*d++=aga_lut[q[s[0]*4]|q[1024+s[1]*4]|q[2048+s[2]*4]];}
 if((n=w>>2)>0){if(bpp==3)AgaMap3(s,d,t,aga_lut,n);else AgaMap4(s,d,t,aga_lut,n);s+=n*4*bpp;d+=n*4;}
 for(w&=3,x=0;w>0;w--,x++,s+=bpp){q=t+x;*d++=aga_lut[q[s[0]*4]|q[1024+s[1]*4]|q[2048+s[2]*4]];}
}
/* The screen is the game's own and its window covers all of it: if its bitmap has ordinary
 * planes, the pens are turned into planes here, 32 pixels at a time. WriteChunkyPixels of the
 * original system takes several times as long. first and last tell which pixels of the outer
 * longwords belong to the picture. */
#define SWAPBITS(a,b,n,m) t=((b>>n)^a)&m;a^=t;b^=t<<n;
static void AgaPlanes(const ULONG *s,PLANEPTR *plane,ULONG offset,int longs,ULONG first,ULONG last){
 ULONG *p0=(ULONG *)(plane[0]+offset),*p1=(ULONG *)(plane[1]+offset),*p2=(ULONG *)(plane[2]+offset),*p3=(ULONG *)(plane[3]+offset),
  *p4=(ULONG *)(plane[4]+offset),*p5=(ULONG *)(plane[5]+offset),*p6=(ULONG *)(plane[6]+offset),*p7=(ULONG *)(plane[7]+offset);
 int i; ULONG a,b,c,d,e,f,g,h,t,m;
 for(i=0;i<longs;i++,s+=8){
  a=s[0];e=s[4];SWAPBITS(a,e,16,0xffffUL)
  c=s[2];g=s[6];SWAPBITS(c,g,16,0xffffUL)
  SWAPBITS(a,c,8,0xff00ffUL)SWAPBITS(e,g,8,0xff00ffUL)
  b=s[1];f=s[5];SWAPBITS(b,f,16,0xffffUL)
  d=s[3];h=s[7];SWAPBITS(d,h,16,0xffffUL)
  SWAPBITS(b,d,8,0xff00ffUL)SWAPBITS(f,h,8,0xff00ffUL)
  /* a..h hold the pixels 0 8 16 24, 4 12 .., 1 9 .. etc: name them by their first pixel */
#define L0 a
#define L1 c
#define L2 e
#define L3 g
#define L4 b
#define L5 d
#define L6 f
#define L7 h
  SWAPBITS(L0,L4,4,0x0f0f0f0fUL)SWAPBITS(L1,L5,4,0x0f0f0f0fUL)SWAPBITS(L2,L6,4,0x0f0f0f0fUL)SWAPBITS(L3,L7,4,0x0f0f0f0fUL)
  SWAPBITS(L0,L2,2,0x33333333UL)SWAPBITS(L1,L3,2,0x33333333UL)SWAPBITS(L4,L6,2,0x33333333UL)SWAPBITS(L5,L7,2,0x33333333UL)
  SWAPBITS(L0,L1,1,0x55555555UL)SWAPBITS(L2,L3,1,0x55555555UL)SWAPBITS(L4,L5,1,0x55555555UL)SWAPBITS(L6,L7,1,0x55555555UL)
  m=~0UL;if(!i)m=first;if(i==longs-1)m&=last;
  if(m==~0UL){*p7++=L0;*p6++=L1;*p5++=L2;*p4++=L3;*p3++=L4;*p2++=L5;*p1++=L6;*p0++=L7;}
  else{
#define EDGE(p,v) *p=(*p&~m)|(v&m);p++;
   EDGE(p7,L0)EDGE(p6,L1)EDGE(p5,L2)EDGE(p4,L3)EDGE(p3,L4)EDGE(p2,L5)EDGE(p1,L6)EDGE(p0,L7)
  }
 }
}
/* With bpp 1 the picture already consists of pens. */
static void AgaWrite(struct RastPort *rp,const UBYTE *p,int stride,int x,int y,int w,int h,int bpp){
 static ULONG block[AGA_W/4*16]; struct BitMap *bm=rp->BitMap; int row,rows,left=x&31,longs; UBYTE *d;
 if(x<0||y<0)return;
 if(x+w>AGA_W)w=AGA_W-x;if(y+h>AGA_H)h=AGA_H-y;
 if(w<=0||h<=0)return;
 /* The CPU writes the planes. A RectFill before this may still be running: without the wait
  * the blitter would overwrite the last plane and the colours would be wrong. */
 WaitBlit();
 if(aga_direct){
  longs=(left+w+31)>>5;d=(UBYTE *)block+left;
  for(;h>0;h--,y++,p+=stride){
   if(bpp==1)CopyMem((APTR)p,d,w);else AgaMapRow(p,d,x,y,w,bpp);
   AgaPlanes(block,bm->Planes,(ULONG)y*bm->BytesPerRow+((x>>5)<<2),longs,~0UL>>left,~0UL<<((32-((left+w)&31))&31));
  }
  return;
 }
 for(;h>0;h-=rows,y+=rows){
  rows=h>16?16:h;
  for(row=0;row<rows;row++,p+=stride){
   d=(UBYTE *)block+(ULONG)row*AGA_W;
   if(bpp==1)CopyMem((APTR)p,d,w);else AgaMapRow(p,d,x,y+row,w,bpp);
  }
  WriteChunkyPixels(rp,x,y,x+w-1,y+rows-1,(UBYTE *)block,AGA_W);
 }
}
static void RGBWrite(struct RastPort *rp,UBYTE *p,int stride,int x,int y,int w,int h){ULONG bw,bh;if(!p||!rp||!rp->BitMap||x<0||y<0||w<=0||h<=0||stride<w*3||stride>65535)return;if(aga){AgaWrite(rp,p,stride,x,y,w,h,3);return;}bw=GetBitMapAttr(rp->BitMap,BMA_WIDTH);bh=GetBitMapAttr(rp->BitMap,BMA_HEIGHT);/* Window RastPort coordinates are layer-relative. */if(!rp->Layer&&((ULONG)x+w>bw||(ULONG)y+h>bh))return;CgxWritePixelArray(CyberGfxBase,p,0,0,stride,rp,x,y,w,h,0);}
static void RGBAWrite(struct RastPort *rp,UBYTE *p,int stride,int x,int y,int w,int h){ULONG bw,bh;if(!p||!rp||!rp->BitMap||x<0||y<0||w<=0||h<=0||stride<w*4||stride>65535)return;if(aga){AgaWrite(rp,p,stride,x,y,w,h,4);return;}bw=GetBitMapAttr(rp->BitMap,BMA_WIDTH);bh=GetBitMapAttr(rp->BitMap,BMA_HEIGHT);/* Window RastPort coordinates are layer-relative. */if(!rp->Layer&&((ULONG)x+w>bw||(ULONG)y+h>bh))return;CgxWritePixelArray(CyberGfxBase,p,0,0,stride,rp,x,y,w,h,1);}



#define WIN_W 760
#define WIN_H 560
#define TILE_DRAW_W 34
#define TILE_DRAW_H 38
#define ORIGIN_X 92
#define ORIGIN_Y 116

static Tile tiles[TILE_COUNT];
static int selected=-1, current_level=1, screen_mode=0;
static int timed=0, undo_count=0, ua[TILE_COUNT/2], ub[TILE_COUNT/2], expired=0, finished=0;
static ULONG started, elapsed, score;
static int shuffles=0, no_moves=0;
static unsigned long shuffle_seed=1234567UL;
static unsigned long deal_seed=0;              /* of the board, 0 = the fixed one of 1.3 and before */
static unsigned char solved[LEVEL_COUNT];
static unsigned long best[LEVEL_COUNT];
static int pref_x=20,pref_y=10,pref_w=760,pref_h=560;
static int save_error=0,pref_full=0;
/* Fullscreen mode chosen in the requester; INVALID_ID = use the desktop's screen. */
static ULONG pref_mode=INVALID_ID,pref_mw=0,pref_mh=0,pref_md=0;
static struct Screen *own_screen=NULL;
/* 1.2 has other levels, so it keeps its progress in files of its own. Without them it takes the
 * settings from the files of 1.1 (201 levels) and leaves those alone; of the progress only
 * level 1, the turtle, is still the same. */
#define SAVE_FILE "PROGDIR:MahjongDeluxe12.save"
#define SAVE_BAK "PROGDIR:MahjongDeluxe12.bak"
#define SAVE_TMP "PROGDIR:MahjongDeluxe12.tmp"
static void LoadPrefs(void){
 FILE *f=fopen(SAVE_FILE,"r"); int i,old=0,t,l,x,y,w,h,v; unsigned long b; char magic[16];
 unsigned char done[LEVEL_COUNT]; unsigned long scores[LEVEL_COUNT];
 if(!f)f=fopen(SAVE_BAK,"r");
 if(!f){old=1;f=fopen("PROGDIR:MahjongDeluxe0921.save","r");if(!f)f=fopen("PROGDIR:MahjongDeluxe0921.bak","r");}
 if(!f)return;
 if(fscanf(f,"%15s%d%d%d%d%d%d",magic,&t,&l,&x,&y,&w,&h)!=7 || strcmp(magic,old?"MD0921":"MD0120") || t<0||t>1||l<1||l>LEVEL_COUNT+old||x<0||y<0||x>8192||y>8192||w<640||h<480||w>8192||h>8192){fclose(f);return;}
 for(i=0;i<LEVEL_COUNT+old;i++){if(fscanf(f,"%d%lu",&v,&b)!=2||v<0||v>1||b>1000000UL){fclose(f);return;}if(i<LEVEL_COUNT){done[i]=old&&i?0:v;scores[i]=old&&i?0:b;}}
 if(fscanf(f,"%d",&v)==1 && (v>=0 && v<TILESETS))tileset=v; if(fscanf(f,"%d",&v)==1&&(v==0||v==1))pref_full=v;
 {unsigned long m,mw,mh,md; if(fscanf(f,"%lu%lu%lu%lu",&m,&mw,&mh,&md)==4&&mw>=640&&mh>=480&&mw<=8192&&mh<=8192&&md>=15&&md<=32){pref_mode=m;pref_mw=mw;pref_mh=mh;pref_md=md;}}
 {char key[8];int m,s;fseek(f,0,SEEK_SET);while(fgets(key,sizeof key,f))if(!strncmp(key,"AUDIO ",6)){m=key[6];if(fscanf(f,"%d",&s)==1){music_on=m!='0';sound_on=s!=0;}}else if(!strncmp(key,"SCENE ",6)){if(key[6]>='0'&&key[6]<'0'+BACKGROUNDS)background=key[6]-'0';}else if(!strncmp(key,"LANG ",5))german=key[5]=='1';else if(!strncmp(key,"SHADE ",6))shadows=key[6]!='0';else if(!strncmp(key,"AGA ",4))aga_forced=key[4]=='1';}
 fclose(f); timed=t;current_level=old?1:l;pref_x=x;pref_y=y;pref_w=w;pref_h=h;memcpy(solved,done,sizeof solved);memcpy(best,scores,sizeof best);
}
static void SavePrefs(struct Window *w){
 FILE *f; int i,ok=1; save_error=0;
 f=fopen(SAVE_TMP,"w");if(!f){save_error=1;return;}
 if(fprintf(f,"MD0120 %d %d %d %d %d %d\n",timed,current_level,maximized?restore_x:w->LeftEdge,maximized?restore_y:w->TopEdge,maximized?restore_w:w->Width,maximized?restore_h:w->Height)<0)ok=0;
 for(i=0;i<LEVEL_COUNT;i++)if(fprintf(f,"%d %lu\n",(int)solved[i],best[i])<0)ok=0;
 if(fprintf(f,"%d\n%d\n",tileset,aga?pref_full:maximized)<0)ok=0; if(pref_mode!=INVALID_ID&&fprintf(f,"%lu %lu %lu %lu\n",pref_mode,pref_mw,pref_mh,pref_md)<0)ok=0; if(fprintf(f,"AUDIO %d %d\nSCENE %d\nLANG %d\nAGA %d\nSHADE %d\n",music_on,sound_on,background,german,aga_forced,shadows)<0)ok=0; if(fclose(f)!=0)ok=0;
 if(ok){remove(SAVE_BAK);rename(SAVE_FILE,SAVE_BAK);if(rename(SAVE_TMP,SAVE_FILE)!=0){rename(SAVE_BAK,SAVE_FILE);ok=0;}}
 if(!ok){save_error=1;puts("WARNING: cannot save progress");}
}
/* First level and number of levels of a difficulty; the last entry is all levels, for the relax mode. */
#define ALL_LEVELS 3
static const int group_first[4]={1,71,141,1},group_count[4]={70,70,60,LEVEL_COUNT};
static int Group(int level){return level<=70?0:level<=140?1:2;}
static ULONG TimeLimit(void){return 900-Group(current_level)*180;}
/* Statistics of all games, in a file of their own. A game counts from its first pair on. */
#define STAT_FILE "PROGDIR:MahjongDeluxe.stats"
#define STAT_TMP "PROGDIR:MahjongDeluxe.stmp"
struct LevelStat { unsigned long played,solved,unaided,measured,total,best; }; /* times in seconds, of the measured games */
static struct LevelStat stats[LEVEL_COUNT];
static unsigned long streak=0,longest=0,open_game=0; /* open_game: the last counted game is not finished */
static int stats_dirty=0;
static int game_counted=0,game_aided=0,game_measured=1; /* of the game on the board */
static ULONG play_base=0,play_since=0;         /* its time: seconds before it was continued, and when that was */
static unsigned long GameSum(unsigned long sum,long v){return ((sum*33)^(unsigned long)v)&0xffffffUL;}
static ULONG PlayTime(void){ULONG s,u;CurrentTime(&s,&u);s=s>play_since?s-play_since+play_base:play_base;return s>359999UL?359999UL:s;}
static void PlayClock(ULONG base){ULONG u;play_base=base;CurrentTime(&play_since,&u);}
static void LoadStats(void){
 static struct LevelStat in[LEVEL_COUNT]; /* 0 at the start, read only once */
 FILE *f=fopen(STAT_FILE,"r"); char magic[12]; long v[7],n=0; unsigned long sum=0,want; int i,ok;
 if(!f)return;
 ok=fscanf(f,"%11s%ld%ld%ld",magic,&v[0],&v[1],&v[2])==4&&!strcmp(magic,"MDSTAT1")&&v[0]>=0&&v[1]>=v[0]&&(v[2]==0||v[2]==1);
 for(i=0;ok&&i<3;i++)sum=GameSum(sum,v[i]);
 if(ok){streak=v[0];longest=v[1];open_game=v[2];}
 while(ok&&(ok=fscanf(f,"%ld",&n)==1)&&n){
  ok=n>0&&n<=LEVEL_COUNT;sum=GameSum(sum,n);
  for(i=0;ok&&i<6;i++){ok=fscanf(f,"%ld",&v[i])==1&&v[i]>=0;sum=GameSum(sum,v[i]);}
  if(ok&&(v[1]>v[0]||v[2]>v[1]||v[3]>v[1]))ok=0;
  if(ok){struct LevelStat *s=&in[n-1];s->played=v[0];s->solved=v[1];s->unaided=v[2];s->measured=v[3];s->total=v[4];s->best=v[5];}
 }
 ok=ok&&fscanf(f,"%lu",&want)==1&&want==sum;
 fclose(f);
 if(ok)memcpy(stats,in,sizeof stats);else{streak=longest=open_game=0;Log("Statistics are damaged and start afresh");}
}
static void SaveStats(void){
 FILE *f; int i,k,ok; unsigned long sum=0; long v[7];
 if(!stats_dirty)return;
 if(!(f=fopen(STAT_TMP,"w"))){Log("WARNING: cannot save the statistics");return;}
 ok=fprintf(f,"MDSTAT1 %lu %lu %lu\n",streak,longest,open_game)>0;
 sum=GameSum(GameSum(GameSum(sum,streak),longest),open_game);
 for(i=0;i<LEVEL_COUNT;i++)if(stats[i].played){
  v[0]=i+1;v[1]=stats[i].played;v[2]=stats[i].solved;v[3]=stats[i].unaided;v[4]=stats[i].measured;v[5]=stats[i].total;v[6]=stats[i].best;
  for(k=0;k<7;k++){sum=GameSum(sum,v[k]);if(fprintf(f,"%ld%c",v[k],k<6?' ':'\n')<0)ok=0;}
 }
 if(fprintf(f,"0 %lu\n",sum)<0)ok=0;
 if(fclose(f)!=0)ok=0;
 if(ok){remove(STAT_FILE);ok=!rename(STAT_TMP,STAT_FILE);}
 if(ok)stats_dirty=0;else{remove(STAT_TMP);Log("WARNING: cannot save the statistics");}
}
/* After each pair: the first one makes it a game. Another game left unfinished ends the streak. */
static void CountGame(void){
 if(game_counted)return;
 if(open_game)streak=0;
 game_counted=1;open_game=1;stats[current_level-1].played++;stats_dirty=1;
}
static void CountEnd(int won){
 struct LevelStat *s=&stats[current_level-1]; ULONG t=PlayTime();
 if(!game_counted)return;
 open_game=0;stats_dirty=1;
 if(!won)streak=0;
 else{
  s->solved++;if(!game_aided)s->unaided++;
  if(++streak>longest)longest=streak;
  if(game_measured){if(!s->measured||t<s->best)s->best=t;s->measured++;s->total+=t;}
 }
 SaveStats();
}
/* One unfinished game in its own file, written when the player leaves the board. */
#define GAME_FILE "PROGDIR:MahjongDeluxe.game"
#define GAME_TMP "PROGDIR:MahjongDeluxe.gtmp"
static int game_saved=0;                       /* the file holds the game on the board */
static int resume_level=0,resume_tiles=0;      /* contents of the file, 0 = none */
static int board_count;
#define GAME_HEAD 11                           /* numbers at the start of the file; 8 in 1.3 and before */
static void DeleteGame(void){remove(GAME_FILE);game_saved=resume_level=0;}
static void SaveGame(void){
 FILE *f; int i,ok,rem=MahjongRemaining(tiles); unsigned long sum=0; long head[GAME_HEAD];
 SaveStats();
 if(finished||expired){if(game_saved)DeleteGame();return;}
 if(!game_saved&&rem==board_count)return;     /* nothing played: keep an older saved game */
 if(!(f=fopen(GAME_TMP,"w"))){Log("WARNING: cannot save the game");return;}
 head[0]=current_level;head[1]=timed;head[2]=elapsed;head[3]=score;head[4]=shuffles;head[5]=shuffle_seed&0x7fffffffUL;head[6]=undo_count;head[7]=board_count;
 head[8]=deal_seed;head[9]=PlayTime();head[10]=game_counted|game_aided<<1|game_measured<<2;
 ok=fprintf(f,"MDGAME3\n")>0;
 for(i=0;i<GAME_HEAD;i++){sum=GameSum(sum,head[i]);if(fprintf(f,"%ld\n",head[i])<0)ok=0;}
 for(i=0;i<undo_count;i++){sum=GameSum(GameSum(sum,ua[i]),ub[i]);if(fprintf(f,"%d %d\n",ua[i],ub[i])<0)ok=0;}
 for(i=0;i<board_count;i++){sum=GameSum(GameSum(sum,tiles[i].type),tiles[i].removed);if(fprintf(f,"%d %d\n",tiles[i].type,tiles[i].removed)<0)ok=0;}
 if(fprintf(f,"%lu\n",sum)<0)ok=0;
 if(fclose(f)!=0)ok=0;
 if(ok){remove(GAME_FILE);ok=!rename(GAME_TMP,GAME_FILE);}
 if(ok){game_saved=1;resume_level=current_level;resume_tiles=rem;Logf("Game saved: level %d, %d tiles left\n",current_level,rem);}
 else{remove(GAME_TMP);Log("WARNING: cannot save the game");}
}
/* Read the saved game; with apply it is put on the board. A damaged file is ignored. */
static int LoadGame(int apply){
 static int la[TILE_COUNT/2],lb[TILE_COUNT/2],type[TILE_COUNT],gone[TILE_COUNT],faces[TILE_COUNT/2];
 FILE *f=fopen(GAME_FILE,"r"); char magic[12]; long head[GAME_HEAD]; unsigned long sum=0,want; int i,n=0,ok,heads=8; const unsigned char (*xyz)[3];
 resume_level=0;
 if(!f)return 0;
 ok=fscanf(f,"%11s",magic)==1&&(!strcmp(magic,"MDGAME3")||!strcmp(magic,"MDGAME2"));
 if(ok&&magic[6]=='3')heads=GAME_HEAD;
 head[8]=head[9]=head[10]=0;                  /* 1.3 and before: the fixed board, its time is not known */
 for(i=0;ok&&i<heads;i++){ok=fscanf(f,"%ld",&head[i])==1;if(ok)sum=GameSum(sum,head[i]);}
 ok=ok&&head[0]>=1&&head[0]<=LEVEL_COUNT&&(head[1]==0||head[1]==1)&&head[2]>=0&&head[2]<=900-Group(head[0])*180&&head[3]>=0&&head[3]<=1000000&&head[4]>=0&&head[4]<=5&&head[7]==MahjongGeometry(head[0],&xyz)&&head[6]>=0&&head[6]*2<=head[7]&&head[8]>=0&&head[9]>=0&&head[9]<360000&&head[10]>=0&&head[10]<8;
 for(i=0;ok&&i<head[6];i++){ok=fscanf(f,"%d%d",&la[i],&lb[i])==2&&la[i]>=0&&la[i]<head[7]&&lb[i]>=0&&lb[i]<head[7]&&la[i]!=lb[i];if(ok)sum=GameSum(GameSum(sum,la[i]),lb[i]);}
 memset(faces,0,sizeof faces);
 for(i=0;ok&&i<head[7];i++){ok=fscanf(f,"%d%d",&type[i],&gone[i])==2&&type[i]>=0&&type[i]<34&&(gone[i]==0||gone[i]==1);if(ok){sum=GameSum(GameSum(sum,type[i]),gone[i]);if(!gone[i]){n++;faces[type[i]]++;}}}
 ok=ok&&fscanf(f,"%lu",&want)==1&&want==sum&&n>0;
 fclose(f);
 for(i=0;ok&&i<TILE_COUNT/2;i++)if(faces[i]&1)ok=0;
 for(i=0;ok&&i<head[6];i++)if(!gone[la[i]]||!gone[lb[i]])ok=0;
 if(!ok){Log("Saved game is damaged and is ignored");return 0;}
 resume_level=head[0];resume_tiles=n;
 if(!apply)return 1;
 if(!MahjongLayout(tiles,head[0]))return 0;
 current_level=head[0];timed=head[1];elapsed=head[2];score=head[3];shuffles=head[4];shuffle_seed=head[5];undo_count=head[6];board_count=head[7];
 deal_seed=head[8];PlayClock(head[9]);game_counted=head[10]&1;game_aided=head[10]>>1&1;game_measured=head[10]>>2&1;
 for(i=0;i<undo_count;i++){ua[i]=la[i];ub[i]=lb[i];}
 for(i=0;i<board_count;i++){tiles[i].type=type[i];tiles[i].removed=gone[i];}
 selected=-1;expired=finished=no_moves=0;game_saved=1;
 if(timed){ULONG us;CurrentTime(&started,&us);started-=TimeLimit()-elapsed;}
 Logf("Game resumed: level %d, %d tiles left\n",current_level,n);
 return 1;
}
#define PENS 57
#define PEN_BLACK 56
static LONG pens[PENS];
static UBYTE pixels[760*560];
static int bgready=0;
static int hint_a=-1,hint_b=-1;
static int ox,oy,sw=760,sh=560;
static UBYTE *scaled=NULL;
static ULONG scaled_size=0;
static struct BitMap *frame=NULL;
static struct RastPort frame_rp;
static void FreeFrame(void){if(frame){WaitBlit(); FreeBitMap(frame); frame=NULL;}}
static void MakeFrame(struct Window *w){
 FreeFrame();
 if(rtg)return; /* Diagnostic: avoid RTG offscreen bitmap path. */
 frame=AllocBitMap(w->Width,w->Height,GetBitMapAttr(w->RPort->BitMap,BMA_DEPTH),BMF_MINPLANES|BMF_DISPLAYABLE,w->RPort->BitMap);
 if(frame){InitRastPort(&frame_rp); frame_rp.BitMap=frame; SetFont(&frame_rp,w->RPort->Font); SetDrMd(&frame_rp,JAM1);}
}

#define TILE_SCALE_X 16
#define TILE_SCALE_Y 18
static int board_minx,board_miny,board_step=16,board_x,board_y;
static int tilex(int i){return board_x+(tiles[i].x-board_minx)*board_step+tiles[i].layer*3;}
static int tiley(int i){return board_y+(tiles[i].y-board_miny)*board_step-tiles[i].layer*3;}
static void BoardLayout(void){int i,minx=999,miny=999,maxx=-999,maxy=-999,z=0,w,h;for(i=0;i<TILE_COUNT;i++)if(i<board_count){if(tiles[i].x<minx)minx=tiles[i].x;if(tiles[i].y<miny)miny=tiles[i].y;if(tiles[i].x>maxx)maxx=tiles[i].x;if(tiles[i].y>maxy)maxy=tiles[i].y;if(tiles[i].layer>z)z=tiles[i].layer;}board_minx=minx;board_miny=miny;w=maxx-minx+3;h=maxy-miny+3;board_step=24;if(w*board_step+z*3>720)board_step=(720-z*3)/w;if(h*board_step+z*3>435)board_step=(435-z*3)/h;board_x=(760-w*board_step-z*3)/2;board_y=105+z*3+(435-h*board_step-z*3)/2;}
static int tile_transform=0,tx0,ty0;
static int sx(int x){if(tile_transform)x=tx0+(x-tx0)*board_step/TILE_SCALE_X;return ox+(long)x*sw/760;}
static int sy(int y){if(tile_transform)y=ty0+(y-ty0)*board_step/TILE_SCALE_Y;return oy+(long)y*sh/560;}
static void FreeMenuCache(void);
static int last_menu=-1;
/* Pen-mapped background, only needed when no RGB background is available. */
static void MakePixels(void){unsigned long j;if(bgready)return;for(j=0;j<sizeof(pixels);j++){LONG p=pens[picture[j]];pixels[j]=(UBYTE)(p<0?0:p);}bgready=1;}
static UBYTE *BackRow(int y){return rgb+4*((ULONG)((long)y*BACK_H/sh)*BACK_W);} /* row y of the screen in the original */
static void ScaleBackground(void){int y;if(rgbscaled&&rgbrows==sh)for(y=0;y<sh;y++)ScaleRow(BackRow(y),rgbscaled+4*(ULONG)y*sw,sw,BACK_W,0,sw,4);}
/* Without RTG there is only the pen-mapped first picture. */
static int SwitchBackground(void){if(!rtg||!rgb)return 0;LoadBackground((background+1)%BACKGROUNDS);ScaleBackground();return 1;}
static void Layout(struct Window *w){
 int cw=w->Width-w->BorderLeft-w->BorderRight, ch=w->Height-w->BorderTop-w->BorderBottom;
 int x,y; ULONG need; UBYTE *q;
 if(cw<1||ch<1)return;
 FreeMenuCache();
 MakeFrame(w);
 /* The picture is 4:3. It fills screens of 5:4 as well (640 x 512, 1280 x 1024): on a 4:3 monitor
  * their pixels are not square. Wider or higher ones get margins. */
 if((long)cw*3>(long)ch*4){sh=ch;sw=(long)ch*4/3;}else{sw=cw;sh=(long)cw*100>=(long)ch*124?ch:(long)cw*3/4;}
 ox=w->BorderLeft+(cw-sw)/2;oy=w->BorderTop+(ch-sh)/2;
 need=(ULONG)sw*sh;
 WaitBlit();
 if(scaled){FreeMem(scaled,scaled_size);scaled=NULL;}
 scaled_size=need; scaled=NULL;
 WaitBlit();
 FreeScaledRGB();
 rgbrows=0;
 if(rtg&&rgb&&sw<=16383){
   rgbrows=sh;
   rgbsize=(ULONG)sw*rgbrows*4;
   Logf("Fast RAM free %lu, largest %lu; requested %lu\n",AvailMem(MEMF_FAST),AvailMem(MEMF_FAST|MEMF_LARGEST),rgbsize);
   rgbscaled=AllocScaledRGB(rgbsize);
   while(!rgbscaled && rgbrows>1){rgbrows=(rgbrows+1)/2;rgbsize=(ULONG)sw*rgbrows*4;rgbscaled=AllocScaledRGB(rgbsize);}
   ScaleBackground();
   Logf("Background: %ld x %ld, RGB rows %ld, buffer %ld bytes, %s\n",(long)sw,(long)sh,(long)rgbrows,(long)rgbsize,rgbscaled?"OK":"unavailable");
 }
 if(!rgbscaled)scaled=AllocMem(need,MEMF_PUBLIC);
 if(scaled){MakePixels();q=scaled;for(y=0;y<sh;y++){UBYTE *row=pixels+(long)y*560/sh*760;for(x=0;x<sw;x++)*q++=row[(long)x*760/sw];}}
}
static void Fill(struct RastPort *rp,int a,int b,int c,int d){a=sx(a);b=sy(b);c=sx(c+1)-1;d=sy(d+1)-1;if(c>=a&&d>=b)RectFill(rp,a,b,c,d);}
static void M(struct RastPort *rp,int x,int y){Move(rp,sx(x),sy(y));}
static void D(struct RastPort *rp,int x,int y){Draw(rp,sx(x),sy(y));}
static void E(struct RastPort *rp,int x,int y,int a,int b){DrawEllipse(rp,sx(x),sy(y),(long)a*sw/760,(long)b*sh/560);}


static void Say(struct RastPort *rp,int x,int y,const char *s) {
 int row,col,start,c,a,b,d,e; SetDrMd(rp,JAM1);
 while(*s && x+7<760){c=Glyph(*s++);
 for(row=0;row<10;row++){col=0;while(col<7){if(!(ui_font[c][row]&(64>>col))){col++;continue;}start=col;while(col<7&&(ui_font[c][row]&(64>>col)))col++;
 a=sx(x+start);b=sy(y-9+row);d=sx(x+col)-1;e=sy(y-8+row)-1;if(d>=a&&e>=b)RectFill(rp,a,b,d,e);}}
 x+=7;}
}
static void Pen(struct RastPort *rp,int n) { SetAPen(rp,pens[n]<0?0:pens[n]); }
static void Background(struct Window *w,struct RastPort *rp) {
    Pen(rp,PEN_BLACK); RectFill(rp,w->BorderLeft,w->BorderTop,w->Width-w->BorderRight-1,w->Height-w->BorderBottom-1);
    if(rtg&&rgbscaled&&rgbrows>0){
        int base,y,rows;
        for(base=0;base<sh;base+=rgbrows){
            rows=sh-base;if(rows>rgbrows)rows=rgbrows;
            if(rgbrows!=sh){for(y=0;y<rows;y++){UBYTE *src=BackRow(base+y);UBYTE *dst=rgbscaled+4*(ULONG)y*sw;ScaleRow(src,dst,sw,BACK_W,0,sw,4);}}
            RGBAWrite(rp,rgbscaled,sw*4,ox,oy+base,sw,rows);WaitBlit();
        }
    }
    else if(bgready && scaled) WriteChunkyPixels(rp,ox,oy,ox+sw-1,oy+sh-1,scaled,sw);
}
/* Only the part outside the menu frame, so that the open menu does not flicker. */
static void BackgroundAroundMenu(struct Window *w){
 struct RastPort *rp=w->RPort; int l=sx(145)-ox,r=sx(616)-ox,t=sy(55)-oy,b=sy(506)-oy;
 if(!rgbscaled||rgbrows!=sh){last_menu=-1;return;}
 RGBAWrite(rp,rgbscaled,sw*4,ox,oy,sw,t);
 RGBAWrite(rp,rgbscaled+4*(ULONG)t*sw,sw*4,ox,oy+t,l,b-t);
 RGBAWrite(rp,rgbscaled+4*((ULONG)t*sw+r),sw*4,ox+r,oy+t,sw-r,b-t);
 RGBAWrite(rp,rgbscaled+4*(ULONG)b*sw,sw*4,ox,oy+b,sw,sh-b);WaitBlit();
}
/* The parts of the window that the picture leaves free. */
static void FillMargins(struct Window *w,struct RastPort *rp){
 int l=w->BorderLeft,t=w->BorderTop,r=w->Width-w->BorderRight,b=w->Height-w->BorderBottom;
 Pen(rp,PEN_BLACK);
 if(oy>t)RectFill(rp,l,t,r-1,oy-1);
 if(oy+sh<b)RectFill(rp,l,oy+sh,r-1,b-1);
 if(ox>l)RectFill(rp,l,oy,ox-1,oy+sh-1);
 if(ox+sw<r)RectFill(rp,ox+sw,oy,r-1,oy+sh-1);
}
static ULONG Since(ULONG sec,ULONG us){ULONG s,u;CurrentTime(&s,&u);return (s-sec)*1000000UL+u-us;}
/* The tiles of the current set in the size in which the board shows them, RGBA. All tiles of a board
 * have the same size, rounded up: only their places are rounded, so no line of a symbol gets lost or
 * doubled on some tiles. face_w and face_h are smaller than tile_w and tile_h only without memory. */
static UBYTE *faces=NULL;
static ULONG faces_size=0;
static const UBYTE *faces_set=NULL;
static int face_w,face_h,tile_w,tile_h;
#define SOLID_H 1024
static struct {UWORD from[SOLID_H],to[SOLID_H];} solid; /* covered columns of each line of a tile, see SolidPart */
static void FreeFaces(void){if(faces){FreeMem(faces,faces_size);faces=NULL;}faces_set=NULL;}
static const UBYTE *FacePicture(int type){return faces+(ULONG)(type%34)*face_w*face_h*4;}
/* Average the stored picture src over the pixels of a w x h picture, n x n samples each (n 2 or 3).
 * sums: for each colour number red and blue, then green and 1, in the halves of two longwords. */
static void ReduceFace(const UBYTE *src,UBYTE *out,int w,int h,int n,const ULONG (*sums)[2],const UBYTE *mean){
 static UWORD col[3*SOLID_H]; const UBYTE *p0,*p1,*p2; const UWORD *q; const ULONG *v; int x,y,c,all=n*n;
#define FACE_ROW(j) src+(2L*(y*n+j)+1)*FACE_H/(2L*h*n)*FACE_W
#define ADD(i) v=sums[i];a+=v[0];b+=v[1]
 for(x=0;x<w*n;x++)col[x]=(2L*x+1)*FACE_W/(2L*w*n);
 for(y=0;y<h;y++){
  p0=FACE_ROW(0);p1=FACE_ROW(1);p2=n==3?FACE_ROW(2):p1;
  for(x=w,q=col;x>0;x--,out+=4){
   ULONG a=0,b=0;
   c=q[0];ADD(p0[c]);ADD(p1[c]);if(n==3){ADD(p2[c]);}
   c=q[1];ADD(p0[c]);ADD(p1[c]);if(n==3){ADD(p2[c]);c=q[2];ADD(p0[c]);ADD(p1[c]);ADD(p2[c]);}
   q+=n;c=b&0xffff;
   if(c==all)*(ULONG *)out=(ULONG)mean[a>>16]<<24|(ULONG)mean[b>>16]<<16|(ULONG)mean[a&0xffff]<<8|255;
   else if(2*c>=all){out[0]=(a>>16)/c;out[1]=(b>>16)/c;out[2]=(a&0xffff)/c;out[3]=255;}
   else *(ULONG *)out=0;
  }
 }
}
/* Make the edges in a reduced picture crisp again: move each pixel away from its four neighbours,
 * c+(4c-neighbours)*strength/16, two colours at a time. 192*16 keeps the sums positive. */
static void SharpenFace(const UBYTE *src,UBYTE *out,int w,int h,int strength){
 static UBYTE clip[192+255+192+1]; int x,y; const ULONG *p=(const ULONG *)src; ULONG *o=(ULONG *)out; const ULONG own=16+4*strength;
#define RB(v) ((v)>>8&0xff00ffUL)
#define GA(v) ((v)&0xff00ffUL)
 for(x=0;x<(int)sizeof clip;x++)clip[x]=x<192?0:x>447?255:x-192;
 memcpy(out,src,(ULONG)w*h*4);
 for(y=1,p+=w,o+=w;y<h-1;y++,p+=w,o+=w){
  ULONG a=p[0],c=p[1],b;
  for(x=1;x<w-1;x++,a=c,c=b){
   ULONG d=p[x-w],e=p[x+w],u,v;
   b=p[x+1];
   if((a==c&&b==c&&d==c&&e==c)||!(a&b&c&d&e&255))continue;
   u=RB(c)*own+0x0c000c00UL-(RB(a)+RB(b)+RB(d)+RB(e))*strength;
   v=GA(c)*own+0x0c000c00UL-(GA(a)+GA(b)+GA(d)+GA(e))*strength;
   o[x]=(ULONG)clip[u>>20]<<24|(ULONG)clip[v>>20]<<16|(ULONG)clip[(u&0xffff)>>4]<<8|255;
  }
 }
}
/* For every line of a tile the columns that it covers, from and to (exclusive). There it hides its own
 * shadow, and no pixel needs a test. All motifs have the same outline. */
static void SolidPart(void){
 int y,a,b; const UBYTE *p;
 for(y=0;y<tile_h;y++){
  p=faces+(ULONG)((long)y*face_h/tile_h)*face_w*4+3;
  for(a=tile_w/2;a>0&&p[4*((long)(a-1)*face_w/tile_w)];a--);
  for(b=tile_w/2;b<tile_w&&p[4*((long)b*face_w/tile_w)];b++);
  solid.from[y]=a;solid.to[y]=b;
 }
}
/* Fit the pictures to the board and the screen; quick if nothing has changed. */
static int Faces(void){
 static ULONG sums[256][2]; static UBYTE mean[9*255+1];
 int w=((long)34*board_step*sw+TILE_SCALE_X*760L-1)/(TILE_SCALE_X*760L),h=((long)38*board_step*sh+TILE_SCALE_Y*560L-1)/(TILE_SCALE_Y*560L);
 int i,fw,fh,n; UBYTE *temp; const UBYTE *p; ULONG s0,u0;
 if(!atlas||w<1||h<1||w>SOLID_H||h>SOLID_H)return 0;
 if(faces&&faces_set==atlas&&tile_w==w&&tile_h==h)return 1;
 CurrentTime(&s0,&u0);FreeFaces();
 for(fw=w,fh=h;;fw/=2,fh/=2){
  if(fw<8||fh<8){Log("Tiles: no memory");return 0;}
  temp=AllocMem((ULONG)fw*fh*4,MEMF_PUBLIC);faces_size=34UL*fw*fh*4;
  if(temp&&(faces=AllocMem(faces_size,MEMF_PUBLIC)))break;
  if(temp)FreeMem(temp,(ULONG)fw*fh*4);
 }
 for(i=0,p=atlas;i<256;i++,p+=3){sums[i][0]=i?(ULONG)p[0]<<16|p[2]:0;sums[i][1]=i?(ULONG)p[1]<<16|1:0;}
 n=fw>=40?2:3;for(i=0;i<=n*n*255;i++)mean[i]=i/(n*n);
 for(i=0;i<34;i++){
  ReduceFace(atlas+768+(ULONG)i*FACE_W*FACE_H,temp,fw,fh,n,(const ULONG (*)[2])sums,mean);
  SharpenFace(temp,faces+(ULONG)i*fw*fh*4,fw,fh,fw<56?3:2);
 }
 FreeMem(temp,(ULONG)fw*fh*4);
 faces_set=atlas;face_w=fw;face_h=fh;tile_w=w;tile_h=h;SolidPart();
 Logf("Tiles: %d x %d pixels, pictures %d x %d, %lu us\n",w,h,fw,fh,Since(s0,u0));
 return 1;
}
static void DrawTile(struct RastPort *rp,int idx,int highlight) {
    int x=tilex(idx);
    int y=tiley(idx);
    int t=tiles[idx].type, face=t%34, n=face%9+1, k,xx,yy,g=-1,row,col,start;
    tx0=x;ty0=y;tile_transform=1;
    if(rtg&&atlas&&Faces()){
      int px=sx(x),py=sy(y),ww=tile_w,hh=tile_h,xx2,yy2,run,a2; static UBYTE line[1024*3]; const UBYTE *src=FacePicture(t);
      if(ww>0&&ww<=1024&&hh>0){for(yy2=0;yy2<hh;yy2++){xx2=0;while(xx2<ww){while(xx2<ww&&src[4*((long)yy2*face_h/hh*face_w+(long)xx2*face_w/ww)+3]<128)xx2++;run=xx2;while(xx2<ww){a2=4*((long)yy2*face_h/hh*face_w+(long)xx2*face_w/ww);if(src[a2+3]<128)break;memcpy(line+3*(xx2-run),src+a2,3);xx2++;}if(xx2>run){RGBWrite(rp,line,(xx2-run)*3,px+run,py+yy2,xx2-run,1);WaitBlit();}}}
      if(highlight||idx==hint_a||idx==hint_b){Pen(rp,53);M(rp,x,y);D(rp,x+33,y);D(rp,x+33,y+37);D(rp,x,y+37);D(rp,x,y);}tile_transform=0;return;}
    }
    Pen(rp,48); Fill(rp,x+3,y+4,x+34,y+38);
    Pen(rp,49); Fill(rp,x+1,y+1,x+32,y+35);
    Pen(rp,52); Fill(rp,x+2,y+32,x+31,y+34);
    Pen(rp,highlight?53:50); Fill(rp,x,y,x+29,y+31);
    Pen(rp,51); M(rp,x,y); D(rp,x+29,y); M(rp,x,y); D(rp,x,y+31);
    Pen(rp,49); M(rp,x+29,y+1); D(rp,x+29,y+31); D(rp,x+1,y+31);
    if(face<9){
      for(k=0;k<n;k++){xx=x+7+(k%3)*8; yy=y+6+(k/3)*8; Pen(rp,k%2?54:52); E(rp,xx,yy,3,3); E(rp,xx,yy,1,1);}
    }else if(face<18){
      for(k=0;k<n;k++){xx=x+5+(k%3)*8; yy=y+3+(k/3)*8; Pen(rp,52); Fill(rp,xx,yy,xx+2,yy+5); Pen(rp,54); M(rp,xx-1,yy+2); D(rp,xx+3,yy+2);}
    }else{
      g=face<27?face-18:face-27+9;
      Pen(rp,face==31?54:face==32?52:55);
      for(row=0;row<24;row++){col=0;while(col<24){if(!(glyphs[g][row]&(1UL<<(23-col)))){col++;continue;}start=col;while(col<24&&(glyphs[g][row]&(1UL<<(23-col))))col++;Fill(rp,x+3+start,y+1+row,x+2+col,y+1+row);}}
    }
    if(idx==hint_a||idx==hint_b){Pen(rp,53); M(rp,x,y);D(rp,x+29,y);D(rp,x+29,y+31);D(rp,x,y+31);D(rp,x,y);M(rp,x+1,y+1);D(rp,x+28,y+1);D(rp,x+28,y+30);D(rp,x+1,y+30);D(rp,x+1,y+1);}
    tile_transform=0;
}
static void Button(struct RastPort *rp,int x,int y,int w,int h,const char *label,int active){
 Pen(rp,active?52:49); Fill(rp,x,y,x+w-1,y+h-1); Pen(rp,51); M(rp,x,y+h-1);D(rp,x,y);D(rp,x+w-1,y); Pen(rp,50); Say(rp,x+8,y+h/2+4,label);
}
static int menu_page=0, splash=1;
static int AgaPalette(struct Window *,int);
static void GoldSay(struct RastPort *,int,int,const char *);
/* One line of a smoothly enlarged or reduced RGB picture. col: place of the left pixel and
 * weight of the right one (of 256) for each x; ay weight of the line below. */
struct Column { UWORD off,ax; };
static void SmoothColumns(struct Column *col,int aw,int pw){
 int x,den=pw>1?pw-1:1; ULONG fx=0,step=(ULONG)(aw-1)*256/den,rem=(ULONG)(aw-1)*256%den,err=0;
 for(x=0;x<pw;x++){col[x].off=(fx>>8)*3;col[x].ax=fx&255;fx+=step;err+=rem;if(err>=den){fx++;err-=den;}}
}
static void SmoothAcross(const UBYTE *src,UWORD *to,const struct Column *col,int pw){
 for(;pw>0;pw--,col++,to+=3){
  const UBYTE *s=src+col->off; WORD ax=col->ax;
  if(!ax){to[0]=s[0]<<8;to[1]=s[1]<<8;to[2]=s[2]<<8;}
  else{to[0]=(s[0]<<8)+(WORD)(s[3]-s[0])*ax;to[1]=(s[1]<<8)+(WORD)(s[4]-s[1])*ax;to[2]=(s[2]<<8)+(WORD)(s[5]-s[2])*ax;}
 }
}
/* Lines y0 to y0+rows-1 of the picture art (aw x ah) at the size pw x ph. */
static int SmoothScale(const UBYTE *art,int aw,int ah,UBYTE *to,int pw,int ph,int y0,int rows){
 ULONG size=(ULONG)pw*(sizeof(struct Column)+12),fy,ay; UBYTE *mem=AllocMem(size,MEMF_PUBLIC); struct Column *col=(struct Column *)mem;
 UWORD *a,*b,*t; int n,iy,ia=-1,ib=-1;
 if(!mem)return 0;
 a=(UWORD *)(col+pw);b=a+3*pw;SmoothColumns(col,aw,pw);
 for(;rows>0;rows--,y0++){
  fy=(ULONG)y0*(ah-1)*256/(ph>1?ph-1:1);iy=fy>>8;ay=fy&255;
  if(ia!=iy){
   if(ib==iy){t=a;a=b;b=t;ib=ia;ia=iy;}
   else{SmoothAcross(art+(ULONG)iy*aw*3,a,col,pw);ia=iy;}
  }
  if(!ay)for(t=a,n=3*pw;n>0;n--)*to++=(*t+++128)>>8;
  else{
   UWORD *u=b;
   if(ib!=iy+1){SmoothAcross(art+(ULONG)(iy+1)*aw*3,b,col,pw);ib=iy+1;}
   for(t=a,n=3*pw;n>0;n--){LONG v=*t++;*to++=((ULONG)((v<<8)+((LONG)*u++-v)*(LONG)ay)+32768)>>16;}
  }
 }
 FreeMem(mem,size);return 1;
}
/* Title on the AGA screen: ready made pens. At the start it is shown before anything else is read. */
#define TITLE_W AGA_W
#define TITLE_H AGA_H
static int title_early=0;
static int AgaTitle(struct Window *w){
 UBYTE *p; int ok;
 if(!(p=AllocMem((ULONG)TITLE_W*TITLE_H,MEMF_PUBLIC)))return 0;
 if((ok=PackRead("title",TITLE_W,TITLE_H,1,p)&&AgaPalette(w,0)))AgaWrite(w->RPort,p,TITLE_W,0,0,TITLE_W,TITLE_H,1);
 FreeMem(p,(ULONG)TITLE_W*TITLE_H);return ok;
}
static void DrawSplash(struct Window *w){
 UBYTE *art=NULL,*buf=NULL; int base,rows,n,tw=sw,th=sh,tx=ox,ty=oy; ULONG bytes=0;
 ULONG s0,u0,s1,u1,s2,u2,load=0,scale=0,output=0; int native=0,ok=0;
 if(title_early||(aga&&AgaTitle(w))){title_early=0;Log("Splash: ready made");return;}
 FillMargins(w,w->RPort);
 CurrentTime(&s0,&u0);
 if(rtg&&tw>0&&th>0&&tw<=16000)art=ReadAsset("PROGDIR:assets/title.rgb",1024UL*768*3);
 CurrentTime(&s1,&u1);load=(s1-s0)*1000000UL+u1-u0;
 if(art){
  if(tw==1024&&th==768){native=1;rows=th;RGBWrite(w->RPort,art,3072,tx,ty,tw,th);WaitBlit();CurrentTime(&s2,&u2);output=(s2-s1)*1000000UL+u2-u1;ok=1;}
  else {
   rows=th; if((ULONG)tw*rows*3>2UL*1024*1024)rows=(2UL*1024*1024)/((ULONG)tw*3);
   while(rows>0){bytes=(ULONG)tw*rows*3;if(AvailMem(MEMF_FAST)>bytes+1024UL*1024)buf=AllocMem(bytes,MEMF_FAST|MEMF_PUBLIC);if(buf)break;rows/=2;}
   if(!buf){rows=1;bytes=(ULONG)tw*3;buf=AllocMem(bytes,MEMF_PUBLIC);}
   if(buf){
    for(base=0;base<th;base+=rows){n=th-base;if(n>rows)n=rows;CurrentTime(&s1,&u1);
     if(!SmoothScale(art,1024,768,buf,tw,th,base,n))memset(buf,0,(ULONG)tw*n*3);
     CurrentTime(&s2,&u2);scale+=(s2-s1)*1000000UL+u2-u1;RGBWrite(w->RPort,buf,tw*3,tx,ty+base,tw,n);WaitBlit();CurrentTime(&s1,&u1);output+=(s1-s2)*1000000UL+u1-u2;
    }ok=1;
   }
  }
 }
 if(!ok){Background(w,w->RPort);Pen(w->RPort,53);Say(w->RPort,331,220,"MAHJONG DELUXE");Say(w->RPort,303,450,"PRESS ANY KEY TO START");}
 if(buf)FreeMem(buf,bytes);if(art)FreeMem(art,1024UL*768*3);
 Logf("Splash: %d x %d native %d rows %d load %lu us scale %lu us output %lu us ok %d\n",tw,th,native,ok?rows:0,load,scale,output,ok);
}
/* Bounded Fast RAM cache; dimensions are invalidated by Layout. */
#define GOLD_SIZE (384UL*48*7)   /* 16 x 7 cells of 24 x 48 */
#define MENU_CACHE_LIMIT (2UL*1024*1024)
#define MENU_RESERVE (1024UL*1024)
struct MenuCacheEntry { char name[24]; int w,h; UBYTE *data; ULONG size,stamp; };
#define MENU_ENTRIES 40
static struct MenuCacheEntry menu_cache[MENU_ENTRIES];
static ULONG menu_cache_bytes,menu_stamp;
static UBYTE *menu_comp;
static int mcx,mcy,mcw,mch,mcfailed;
static ULONG mcsize;
static int last_timed=-1,last_set=-1,last_audio=-1,last_background=-1;
/* While a round button is drawn: its top and height on screen and the width of the plain margin
 * around its frame. Outside the frame the panel stays visible. Returns the columns to skip. */
static int pill_y,pill_h=0,pill_edge;
static int PillInset(int row){
 int h=pill_h-2*pill_edge,r=h/2,d,k;
 row-=pill_y+pill_edge;if(row<0||row>=h)return 16000;
 d=row<r?r-row:row>=h-r?row-(h-r)+1:0;
 for(k=0;k<r&&(r-k)*(r-k)+d*d>r*r+r;k++);
 return k+pill_edge;
}
static void MenuWrite(struct RastPort *rp,UBYTE *p,int stride,int x,int y,int w,int h){int i,in;if(menu_comp){if(x<mcx||y<mcy||x+w>mcx+mcw||y+h>mcy+mch){mcfailed=1;return;}for(i=0;i<h;i++){in=pill_h?PillInset(y+i):0;if(2*in<w)memcpy(menu_comp+((ULONG)(y-mcy+i)*mcw+x+in-mcx)*3,p+(ULONG)i*stride+in*3,(w-2*in)*3);}}else{RGBWrite(rp,p,stride,x,y,w,h);WaitBlit();}}
static void DropMenuEntry(int i){if(menu_cache[i].data){FreeMem(menu_cache[i].data,menu_cache[i].size);menu_cache_bytes-=menu_cache[i].size;menu_cache[i].data=NULL;}}
static int MenuVictim(void){int i,v=-1;for(i=0;i<MENU_ENTRIES;i++)if(menu_cache[i].data&&strcmp(menu_cache[i].name,"panel.rgb")&&(v<0||menu_cache[i].stamp<menu_cache[v].stamp))v=i;return v;}

static UBYTE *menu_font=NULL,*menu_panel=NULL,*header_font=NULL;
static int menu_hits,menu_misses,menu_scaled;
static void FreeMenuCache(void){int i;WaitBlit();for(i=0;i<MENU_ENTRIES;i++)if(menu_cache[i].data){FreeMem(menu_cache[i].data,menu_cache[i].size);menu_cache[i].data=NULL;}menu_cache_bytes=0;last_menu=-1;if(menu_font){FreeMem(menu_font,GOLD_SIZE);menu_font=NULL;}if(menu_panel){FreeMem(menu_panel,465UL*445*3);menu_panel=NULL;}if(header_font){FreeMem(header_font,GOLD_SIZE);header_font=NULL;}}
static UBYTE *MenuSource(const char *name,ULONG size,UBYTE **slot){UBYTE *p;if(*slot)return *slot;p=ReadAsset(name,size);if(p&&AvailMem(MEMF_FAST)>MENU_RESERVE)*slot=p;return p;}
static int MenuArt(struct RastPort *rp,const char *name,int aw,int ah,int x,int y,int w,int h){
 UBYTE *art,*buf=NULL; int pw=sx(x+w)-sx(x),ph=sy(y+h)-sy(y),i,slot=-1,rows,base,ok=1; ULONG size,bytes; char path[100];
 if(!rtg||pw<=0||ph<=0||pw>16000)return 0;
 for(i=0;i<MENU_ENTRIES;i++){if(!menu_cache[i].data){if(slot<0)slot=i;continue;}if(menu_cache[i].w==pw&&menu_cache[i].h==ph&&!strcmp(menu_cache[i].name,name)){menu_hits++;menu_cache[i].stamp=++menu_stamp;MenuWrite(rp,menu_cache[i].data,pw*3,sx(x),sy(y),pw,ph);return 1;}}
 menu_misses++;size=(ULONG)pw*ph*3;
 while(size<=MENU_CACHE_LIMIT&&(slot<0||size>MENU_CACHE_LIMIT-menu_cache_bytes)){i=MenuVictim();if(i<0)break;DropMenuEntry(i);slot=i;}
 if(slot>=0&&size<=MENU_CACHE_LIMIT-menu_cache_bytes&&AvailMem(MEMF_FAST)>size+MENU_RESERVE)buf=AllocMem(size,MEMF_FAST|MEMF_PUBLIC);
 if(!(buf&&aga&&PackRead(name,pw,ph,3,buf))){
  menu_scaled++;sprintf(path,"PROGDIR:assets/%s",name);art=ReadAsset(path,(ULONG)aw*ah*3);
  if(!art){if(buf)FreeMem(buf,size);return 0;}
  if(buf)ok=SmoothScale(art,aw,ah,buf,pw,ph,0,ph);
  else{                                         /* no memory to keep it: in strips */
   for(rows=ph>32?32:ph;rows>0;rows/=2)if((buf=AllocMem((ULONG)pw*rows*3,MEMF_PUBLIC)))break;
   if(!buf){FreeMem(art,(ULONG)aw*ah*3);return 0;}
   bytes=(ULONG)pw*rows*3;
   for(base=0;base<ph&&ok;base+=rows){int count=ph-base;if(count>rows)count=rows;if((ok=SmoothScale(art,aw,ah,buf,pw,ph,base,count)))MenuWrite(rp,buf,pw*3,sx(x),sy(y)+base,pw,count);}
   FreeMem(buf,bytes);buf=NULL;
  }
  FreeMem(art,(ULONG)aw*ah*3);
  if(!ok){if(buf)FreeMem(buf,size);return 0;}
 }
 if(buf){
  MenuWrite(rp,buf,pw*3,sx(x),sy(y),pw,ph);
  strcpy(menu_cache[slot].name,name);menu_cache[slot].w=pw;menu_cache[slot].h=ph;menu_cache[slot].data=buf;menu_cache[slot].size=size;menu_cache[slot].stamp=++menu_stamp;menu_cache_bytes+=size;
 }
 return 1;
}
/* v/255 for 0 <= v < 65535 */
#define DIV255(v) (((v)+1+((v)>>8))>>8)
struct GoldColumn { ULONG cell; UBYTE n,blank; };  /* place in the lettering, width of the source area */
/* The text on the plain panel: strength is the mean of the lettering mask over the source area of
 * one screen pixel, so that thin strokes survive. block holds the panel already. */
/* colour: red, green and blue at the top, and how much green and blue lose per row of the mask. */
static const UBYTE gold_ink[4]={255,235,140,1};
#define LETTER_COLUMNS 2048
static void Letters(UBYTE *block,int stride,const UBYTE *ink,const UBYTE *font,const char *str,int n,int pw,int ph){
 static struct GoldColumn col[LETTER_COLUMNS]; const struct GoldColumn *q; const UBYTE *cell; UBYTE *row; int xx,yy,k,c,gx,m,x,y,gy,rows,sum,alpha,v,g0,g1,g2;
 for(xx=0;xx<pw;xx++){
  k=xx*n*24/pw;c=Glyph(str[k/24]);gx=k%24;m=(xx+1)*n*24/pw-k;if(m<1)m=1;if(gx+m>24)m=24-gx;
  col[xx].cell=(c/16*48)*384+(c%16)*24+gx;col[xx].n=m;col[xx].blank=!c;
 }
 for(yy=0;yy<ph;yy++){
  gy=yy*48/ph;rows=(yy+1)*48/ph-gy;if(rows<1)rows=1;g0=ink[0];g1=ink[1]-gy*ink[3];g2=ink[2]-gy*ink[3];
  for(xx=0,q=col,row=block+(ULONG)yy*stride;xx<pw;xx++,q++,row+=3){
   if(q->blank)continue;
   cell=font+(ULONG)gy*384+q->cell;m=q->n;sum=0;
   for(y=rows;y>0;y--,cell+=384)for(x=0;x<m;x++)sum+=cell[x];
   if(!sum||!(alpha=(UWORD)sum/(UWORD)(m*rows)))continue;
   c=255-alpha;
   v=(UWORD)row[0]*(UWORD)c+(UWORD)g0*(UWORD)alpha+127;row[0]=DIV255(v);
   v=(UWORD)row[1]*(UWORD)c+(UWORD)g1*(UWORD)alpha+127;row[1]=DIV255(v);
   v=(UWORD)row[2]*(UWORD)c+(UWORD)g2*(UWORD)alpha+127;row[2]=DIV255(v);
  }
 }
}
/* Mean of the lettering mask over the source area of one screen pixel, so that thin strokes survive. */
static int GoldAlpha(const UBYTE *cell,int x0,int x1,int y0,int y1){
 int x,y,sum=0;
 if(x1<=x0)x1=x0+1;if(y1<=y0)y1=y0+1;if(x1>24)x1=24;
 for(y=y0;y<y1;y++)for(x=x0;x<x1;x++)sum+=cell[y*384+x];
 return sum/((x1-x0)*(y1-y0));
}
static void GoldSay(struct RastPort *rp,int x,int y,const char *str){
 UBYTE *font,*row,*panel,*block,*scaledpanel=NULL; int pi,pstride=0; int n=strlen(str),w=n*10,h=20,pw,ph,xx,yy,c,gx,gy,k,alpha,px,py,ch,off; ULONG fx,fy,ax,ay,a,b; int gold[3];
 if(!n)return;if(w>420)w=420;if(x+w>600)x=600-w;if(x<155)x=155;
 pw=sx(x+w)-sx(x);ph=sy(y)-sy(y-h);if(!rtg||pw<=0||ph<=0)return;
 font=MenuSource("PROGDIR:assets/goldfont.mask",GOLD_SIZE,&menu_font);block=AllocMem((ULONG)pw*ph*3,MEMF_PUBLIC);row=block?block:AllocMem((ULONG)pw*3,MEMF_PUBLIC);
 for(pi=0;pi<MENU_ENTRIES;pi++)if(menu_cache[pi].data&&!strcmp(menu_cache[pi].name,"panel.rgb")&&menu_cache[pi].w==sx(613)-sx(148)&&menu_cache[pi].h==sy(503)-sy(58)){scaledpanel=menu_cache[pi].data;pstride=menu_cache[pi].w*3;break;}
 panel=scaledpanel&&block&&pw<=1024?NULL:MenuSource("PROGDIR:assets/panel.rgb",465UL*445*3,&menu_panel);
 if(font&&block&&scaledpanel&&pw<=1024){
  for(yy=0;yy<ph;yy++)memcpy(block+(ULONG)yy*pw*3,scaledpanel+(ULONG)(sy(y-h)+yy-sy(58))*pstride+3*(sx(x)-sx(148)),pw*3);
  Letters(block,pw*3,gold_ink,font,str,n,pw,ph);MenuWrite(rp,block,pw*3,sx(x),sy(y-h),pw,ph);
 }else if(font&&panel&&row){for(yy=0;yy<ph;yy++){if(block)row=block+(ULONG)yy*pw*3;gy=yy*48/ph;gold[0]=255;gold[1]=235-gy;gold[2]=140-gy;for(xx=0;xx<pw;xx++){
 k=xx*n*24/pw;c=Glyph(str[k/24]);gx=k%24;alpha=GoldAlpha(font+(c/16*48)*384UL+(c%16)*24,gx,gx+(xx+1)*n*24/pw-k,gy,(yy+1)*48/ph);
 if(scaledpanel){UBYTE *bg=scaledpanel+(ULONG)(sy(y-h)+yy-sy(58))*pstride+3*(sx(x)+xx-sx(148));for(ch=0;ch<3;ch++)row[xx*3+ch]=(bg[ch]*(255-alpha)+gold[ch]*alpha+127)/255;continue;}
 fx=(ULONG)(sx(x)+xx-sx(148))*464*256/(sx(613)-sx(148)-1);fy=(ULONG)(sy(y-h)+yy-sy(58))*444*256/(sy(503)-sy(58)-1);px=fx>>8;py=fy>>8;ax=fx&255;ay=fy&255;if(px>463){px=463;ax=255;}if(py>443){py=443;ay=255;}off=(py*465+px)*3;
 for(ch=0;ch<3;ch++){a=panel[off+ch]*(256-ax)+panel[off+3+ch]*ax;b=panel[off+1395+ch]*(256-ax)+panel[off+1398+ch]*ax;row[xx*3+ch]=(((a*(256-ay)+b*ay+32768)>>16)*(255-alpha)+gold[ch]*alpha+127)/255;}}
 if(!block){MenuWrite(rp,row,pw*3,sx(x),sy(y-h)+yy,pw,1);}}if(block){MenuWrite(rp,block,pw*3,sx(x),sy(y-h),pw,ph);}}
 if(menu_comp&&(!font||!row||(!panel&&!(scaledpanel&&block&&pw<=1024))))mcfailed=1;
 if(block)FreeMem(block,(ULONG)pw*ph*3);else if(row)FreeMem(row,(ULONG)pw*3);if(panel&&panel!=menu_panel)FreeMem(panel,465UL*445*3);if(font&&font!=menu_font)FreeMem(font,GOLD_SIZE);
}
/* Buttons are pictures: assets/mbN.rgb in English, assets/mdN.rgb in German (tools/menu_buttons.py). */
static const char *const button_text[][2]={
 {"BACK","ZURÜCK"},{"CLASSIC BLUE","KLASSISCH BLAU"},{"JADE CLASSIC","KLASSISCH JADE"},{"CLASSIC LILAC","KLASSISCH LILA"},
 {"WINDOW MODE","FENSTER"},{"FULLSCREEN","VOLLBILD"},{"YES - EXIT","JA - BEENDEN"},{"EASY","LEICHT"},{"MEDIUM","MITTEL"},{"HARD","SCHWER"},
 {"PREVIOUS","VORIGE"},{"NEXT","NÄCHSTE"},{"RELAX","ENTSPANNT"},{"TIMED","AUF ZEIT"},{"GAME SETTINGS","SPIELOPTIONEN"},
 {"PLAY","SPIELEN"},{"OPTIONS","OPTIONEN"},{"HIGHSCORES","BESTENLISTE"},{"HELP","HILFE"},{"CREDITS","MITWIRKENDE"},{"EXIT","BEENDEN"},
 {"NEXT LEVEL","NÄCHSTES LEVEL"},{"REPLAY LEVEL","LEVEL WIEDERHOLEN"},{"MAIN MENU","HAUPTMENÜ"},{"SCREEN MODE","BILDSCHIRMMODUS"},
 {"MUSIC: ON","MUSIK: AN"},{"MUSIC: OFF","MUSIK: AUS"},{"SOUND: ON","EFFEKTE: AN"},{"SOUND: OFF","EFFEKTE: AUS"},
 {"KOI POND","KOI-TEICH"},{"RIVER VALLEY","FLUSSTAL"},{"STONE GARDEN","STEINGARTEN"},{"OLD SHRINE","ALTER SCHREIN"},{"FOX PRIESTESS","FUCHSPRIESTERIN"},
 {"CONTINUE","FORTSETZEN"},{"CHOOSE LEVEL","LEVEL WÄHLEN"},{"LANGUAGE: ENGLISH","SPRACHE: DEUTSCH"},{"LIGHT JADE","HELLE JADE"},{"DARK JADE","DUNKLE JADE"},{"GOLDEN DRAGON","GOLDDRACHE"},
 {"STATISTICS","STATISTIK"},{"LEVEL 1","LEVEL 1"},{"LEVEL 71","LEVEL 71"},{"LEVEL 141","LEVEL 141"}};
#define BUTTONS ((int)(sizeof button_text/sizeof button_text[0]))
/* label is the English text; ph is the height of the picture where it differs from 2*h. */
static void MenuButtonAs(struct RastPort *rp,int x,int y,int w,int h,int ph,const char *label){
 int i,ok; char name[24];
 for(i=0;i<BUTTONS;i++)if(!strcmp(label,button_text[i][0])){
  sprintf(name,"m%c%d.rgb",german?'d':'b',i);pill_y=sy(y);pill_h=sy(y+h)-pill_y;pill_edge=(pill_h*2+ph/2)/ph;ok=MenuArt(rp,name,w*2,ph,x,y,w,h);pill_h=0;
  if(ok)return;
  label=button_text[i][german];break;
 }
 if(menu_comp){mcfailed=1;return;}
 Pen(rp,53);Fill(rp,x+3,y,x+w-4,y+h-1);Fill(rp,x,y+3,x+w-1,y+h-4);
 Pen(rp,52);Fill(rp,x+3,y+3,x+w-4,y+h-4);Pen(rp,51);M(rp,x+4,y+3);D(rp,x+w-5,y+3);Pen(rp,53);Say(rp,x+(w-7*strlen(label))/2,y+h/2+4,label);
}
static void MenuButton(struct RastPort *rp,int x,int y,int w,int h,const char *label){MenuButtonAs(rp,x,y,w,h,h*2,label);}
/* Three fanned out tiles of the current set (as on the title screen) and the set's button. */
static void TileSetChoice(struct RastPort *rp){
 char name[24];
 sprintf(name,"preview%d.rgb",tileset+1);MenuArt(rp,name,350,196,200,113,175,98);
 MenuButton(rp,200,216,175,40,tileset_name[tileset]);
}
/* Small picture of the current background and its button, right of the tile set. */
static void BackgroundChoice(struct RastPort *rp){
 char name[24]; int n=rgb?background:0;
 sprintf(name,"scene%d.rgb",n+1);MenuArt(rp,name,266,196,406,113,133,98);
 MenuButton(rp,385,216,175,40,background_name[n]);
}
static void AudioButtons(struct RastPort *rp){
 MenuButton(rp,200,264,175,40,music_on?"MUSIC: ON":"MUSIC: OFF");MenuButton(rp,385,264,175,40,sound_on?"SOUND: ON":"SOUND: OFF");
}
/* Main menu: entry i with its text, menu code, top and height. An unfinished game adds one entry. */
#define MENU_CONTINUE 141
#define MENU_LEVELS 142
#define MENU_LANGUAGE 140
#define MENU_STATS 148
static int MainEntry(int i,const char **name,int *code,int *y,int *h){
 static const char *const names[]={"CONTINUE","PLAY","CHOOSE LEVEL","OPTIONS","HIGHSCORES","HELP","CREDITS","EXIT"};
 static const int codes[]={MENU_CONTINUE,128,MENU_LEVELS,129,130,131,132,133};
 int k=resume_level?i:i+1;
 if(k>=8)return 0;
 *name=names[k];*code=codes[k];
 if(resume_level){*y=102+i*47;*h=42;}else{*y=106+i*55;*h=45;}
 return 1;
}
/* Level selection: 4 x 3 small pictures of the layouts. */
#define CHOOSE_COLS 4
#define CHOOSE_ROWS 3
#define CHOOSE_CELLS (CHOOSE_COLS*CHOOSE_ROWS)
#define CHOOSE_PREV 143
#define CHOOSE_NEXT 144
#define CHOOSE_GROUP 145
#define CHOOSE_CELL 150
static int choose_group=0,choose_page=0;
static int ChoosePages(void){return (group_count[choose_group]+CHOOSE_CELLS-1)/CHOOSE_CELLS;}
static void ChooseCurrent(void){choose_group=timed?Group(current_level):ALL_LEVELS;choose_page=(current_level-group_first[choose_group])/CHOOSE_CELLS;}
static void ChooseTurn(int d){int n=ChoosePages();choose_page=(choose_page+d+n)%n;}
/* Level shown in a cell, 0 if the cell is empty. */
static int ChooseLevel(int cell){int i=choose_page*CHOOSE_CELLS+cell;return i<group_count[choose_group]?group_first[choose_group]+i:0;}
static void ChooseBox(int cell,int *x,int *y){*x=182+cell%CHOOSE_COLS*100;*y=140+cell/CHOOSE_COLS*86;}
static UBYTE *pic; static int pic_w,pic_h;
static void PicBox(int x0,int y0,int x1,int y1,int r,int g,int b){
 int x,y;UBYTE *p;
 if(x0<0)x0=0;if(y0<0)y0=0;if(x1>pic_w)x1=pic_w;if(y1>pic_h)y1=pic_h;
 for(y=y0;y<y1;y++)for(p=pic+3*((ULONG)y*pic_w+x0),x=x0;x<x1;x++){*p++=r;*p++=g;*p++=b;}
}
/* Layout seen from above, higher layers brighter; tick = solved, bright frame = current level. */
static void LevelPicture(struct RastPort *rp,int level,int x,int y,int w,int h){
 const unsigned char (*xyz)[3]; int i,k,z,n=MahjongGeometry(level,&xyz),mx=0,my=0,mz=0,t,lift,u,v,bx,by,x0,y0,x1,y1,c; ULONG size;
 pic_w=sx(x+w)-sx(x);pic_h=sy(y+h)-sy(y);
 if(!rtg||pic_w<16||pic_h<16)return;
 size=(ULONG)pic_w*pic_h*3;
 if(!(pic=AllocMem(size,MEMF_PUBLIC))){if(menu_comp)mcfailed=1;return;}
 t=pic_w/64;if(t<1)t=1;lift=pic_w/90;if(lift<1)lift=1;
 if(level==current_level)PicBox(0,0,pic_w,pic_h,255,224,121);else PicBox(0,0,pic_w,pic_h,128,90,34);
 PicBox(t,t,pic_w-t,pic_h-t,6,28,20);
 for(i=0;i<n;i++){if(xyz[i][0]>mx)mx=xyz[i][0];if(xyz[i][1]>my)my=xyz[i][1];if(xyz[i][2]>mz)mz=xyz[i][2];}
 mx+=2;my+=2;
 u=(long)(pic_w-6*t-mz*lift)*256/mx;v=(long)(pic_h-6*t-mz*lift)*256/my;if(v<u)u=v;if(u>pic_w*256/22)u=pic_w*256/22;
 bx=(pic_w-((long)mx*u>>8)-mz*lift)/2;by=(pic_h-((long)my*u>>8)-mz*lift)/2+mz*lift;
 for(z=0;z<=mz;z++)for(i=0;i<n;i++)if(xyz[i][2]==z){
  x0=bx+((long)xyz[i][0]*u>>8)+z*lift;x1=bx+((long)(xyz[i][0]+2)*u>>8)+z*lift;
  y0=by+((long)xyz[i][1]*u>>8)-z*lift;y1=by+((long)(xyz[i][1]+2)*u>>8)-z*lift;
  c=175+z*20;if(c>255)c=255;
  PicBox(x0,y0,x1,y1,c/3,c*3/8,c/4);PicBox(x0,y0,x1-1,y1-1,c,c*31/32,c*13/16);
 }
 if(solved[level-1]){
  n=pic_h/4;bx=pic_w-t-n-n/2-2;by=pic_h-t-n/3-3;
  for(k=2;k>=0;k-=2)for(i=0;i<=n+n/2;i++){
   x0=bx+i;y0=i<n/2?by-n/2+i:by-(i-n/2);
   if(k)PicBox(x0-k,y0-k-n/4,x0+n/4+k,y0+k+1,0,24,10);else PicBox(x0,y0-n/4,x0+n/4,y0+1,96,236,120);
  }
 }
 MenuWrite(rp,pic,pic_w*3,sx(x),sy(y),pic_w,pic_h);FreeMem(pic,size);pic=NULL;
}
static const char *GroupName(int g){return g==0?T("EASY","LEICHT"):g==1?T("MEDIUM","MITTEL"):T("HARD","SCHWER");}
static void GoldCenter(struct RastPort *,int,const char *);
static void DrawChooser(struct RastPort *rp){
 static const char *const tab[2][3]={{"LEVEL 1","LEVEL 71","LEVEL 141"},{"EASY","MEDIUM","HARD"}}; char line[48]; int i,j,x,y,l;
 for(i=0;i<3;i++)MenuButtonAs(rp,180+i*137,96,125,36,80,tab[choose_group!=ALL_LEVELS][i]);
 for(j=0;j<CHOOSE_ROWS;j++){
  line[0]=0;
  for(i=0;i<CHOOSE_COLS;i++){
   l=ChooseLevel(j*CHOOSE_COLS+i);if(!l)break;
   ChooseBox(j*CHOOSE_COLS+i,&x,&y);LevelPicture(rp,l,x,y,96,62);
   sprintf(line+strlen(line),"   %03d    ",l);
  }
  if(line[0])GoldSay(rp,183,224+j*86,line);
 }
 MenuButtonAs(rp,180,403,125,40,90,"PREVIOUS");MenuButtonAs(rp,454,403,125,40,90,"NEXT");
 sprintf(line,"%s %d/%d",choose_group==ALL_LEVELS?T("PAGE","SEITE"):GroupName(choose_group),choose_page+1,ChoosePages());GoldCenter(rp,433,line);
}
/* Panel, buttons and headings share the centre line x=380. */
static void GoldCenter(struct RastPort *rp,int y,const char *str){GoldSay(rp,380-5*(int)strlen(str),y,str);}
/* All levels and the one played last. */
static void StatTime(char *out,unsigned long games,unsigned long sec){if(!games)strcpy(out,"-");else if(sec<3600)sprintf(out,"%lu:%02lu",sec/60,sec%60);else sprintf(out,"%lu:%02lu:%02lu",sec/3600,sec/60%60,sec%60);}
static void DrawStats(struct RastPort *rp){
 struct LevelStat all,*s; char line[64],value[6][2][16]; int i,k;
 const char *name[6]={T("GAMES PLAYED","GESPIELT"),T("SOLVED","GELÖST"),T("SOLVED IN %","GELÖST IN %"),T("WITHOUT HELP","OHNE HILFE"),T("BEST TIME","BESTE ZEIT"),T("AVERAGE TIME","IM SCHNITT")};
 memset(&all,0,sizeof all);
 for(i=0;i<LEVEL_COUNT;i++){
  s=&stats[i];all.played+=s->played;all.solved+=s->solved;all.unaided+=s->unaided;all.total+=s->total;
  if(s->measured&&(!all.measured||s->best<all.best))all.best=s->best;
  all.measured+=s->measured;
 }
 for(k=0;k<2;k++){
  s=k?&stats[current_level-1]:&all;
  sprintf(value[0][k],"%lu",s->played);sprintf(value[1][k],"%lu",s->solved);
  if(s->played)sprintf(value[2][k],"%lu",(s->solved*100+s->played/2)/s->played);else strcpy(value[2][k],"-");
  sprintf(value[3][k],"%lu",s->unaided);StatTime(value[4][k],s->measured,s->best);StatTime(value[5][k],s->measured,s->measured?s->total/s->measured:0);
 }
 GoldCenter(rp,112,T("STATISTICS","STATISTIK"));
 sprintf(line,"%-14s%10s   LEVEL %03d","",T("ALL LEVELS","ALLE LEVEL"),current_level);GoldSay(rp,200,152,line);
 for(i=0;i<6;i++){sprintf(line,"%-14.14s%10.15s%12.15s",name[i],value[i][0],value[i][1]);GoldSay(rp,200,188+i*32,line);}
 sprintf(line,T("SOLVED IN A ROW: %lu   LONGEST: %lu","IN FOLGE GELÖST: %lu   REKORD: %lu"),streak,longest);GoldCenter(rp,396,line);
 GoldCenter(rp,428,T("WITHOUT HELP: NO HINT, NO SHUFFLE","OHNE HILFE: OHNE TIPP UND MISCHEN"));
}
/* Fixed lengths: a new text covers the old one. */
static const char *ModeText(void){return timed?T("MODE: TIMED","MODUS: AUF ZEIT "):T("MODE: RELAX","MODUS: ENTSPANNT");}
static void DrawTitleContent(struct Window *w,int full){
 struct RastPort *rp=w->RPort;char line[80];int i;
 if(splash){DrawSplash(w);return;}

 if(!menu_comp){Background(w,rp);Pen(rp,53);Fill(rp,145,55,615,505);Pen(rp,48);Fill(rp,148,58,612,502);}Pen(rp,53);
 if(!MenuArt(rp,"panel.rgb",465,445,148,58,465,445)&&menu_comp){mcfailed=1;return;}GoldCenter(rp,90,"MAHJONG DELUXE");
 if(menu_page==7){
  GoldCenter(rp,130,T("LEVEL COMPLETE","GESCHAFFT!"));sprintf(line,T("LEVEL %03d COMPLETED","LEVEL %03d ABGERÄUMT"),current_level);GoldCenter(rp,165,line);
  if(current_level==LEVEL_COUNT)GoldCenter(rp,195,T("FINAL LEVEL - CONGRATULATIONS!","LETZTES LEVEL - GLÜCKWUNSCH!"));
  if(timed){sprintf(line,T("SCORE: %lu","PUNKTE: %lu"),score);GoldCenter(rp,220,line);sprintf(line,T("TIME BONUS: %lu","ZEITBONUS: %lu"),elapsed);GoldCenter(rp,245,line);}
  if(save_error)GoldCenter(rp,270,T("SAVE FAILED","SPEICHERN FEHLGESCHLAGEN"));
  if(current_level<LEVEL_COUNT)MenuButton(rp,230,285,300,45,"NEXT LEVEL");MenuButton(rp,230,350,300,45,"REPLAY LEVEL");MenuButton(rp,230,415,300,45,"MAIN MENU");return;
 }
 if(menu_page==1){
  GoldCenter(rp,125,T("GAME SETTINGS","SPIELOPTIONEN"));
  MenuButton(rp,180,230,190,45,"RELAX");MenuButton(rp,390,230,189,45,"TIMED");GoldCenter(rp,300,ModeText());MenuButton(rp,230,450,300,35,"BACK");return;
 }
 if(menu_page==0){
  const char *name; int code,y,h;
  for(i=0;MainEntry(i,&name,&code,&y,&h);i++)MenuButtonAs(rp,230,y,300,h,90,name);
  if(resume_level){sprintf(line,T("LEVEL %03d - %d TILES LEFT","LEVEL %03d - NOCH %d STEINE"),resume_level,resume_tiles);GoldCenter(rp,499,line);}
 }
 else {MenuButton(rp,230,450,300,35,"BACK");Pen(rp,53);
 if(menu_page==2){GoldCenter(rp,112,T("OPTIONS","OPTIONEN"));TileSetChoice(rp);BackgroundChoice(rp);AudioButtons(rp);if(!aga||CyberGfxBase){MenuButton(rp,200,312,175,40,maximized?"WINDOW MODE":"FULLSCREEN");MenuButton(rp,385,312,175,40,"SCREEN MODE");}
  if(aga)strcpy(line,T("RESOLUTION: 640 X 512 X 8 - AGA","AUFLÖSUNG: 640 X 512 X 8 - AGA"));else if(pref_mode==INVALID_ID)strcpy(line,T("RESOLUTION: AS DESKTOP","AUFLÖSUNG: WIE WORKBENCH"));else sprintf(line,T("RESOLUTION: %lu X %lu X %lu","AUFLÖSUNG: %lu X %lu X %lu"),pref_mw,pref_mh,pref_md);
  GoldCenter(rp,378,line);MenuButton(rp,200,392,175,40,"GAME SETTINGS");MenuButton(rp,385,392,175,40,"LANGUAGE: ENGLISH");}
 if(menu_page==3){GoldCenter(rp,130,T("HIGHSCORES","BESTENLISTE"));for(i=0;i<3;i++){int j,top=group_first[i]-1,end=top+group_count[i];for(j=top+1;j<end;j++)if(best[j]>best[top])top=j;sprintf(line,"%s: %lu (LEVEL %03d)",GroupName(i),best[top],top+1);GoldSay(rp,245,180+i*55,line);}}
 if(menu_page==9)DrawStats(rp);
 if(menu_page==3)MenuButton(rp,230,385,300,45,"STATISTICS");
 if(menu_page==4){
  GoldCenter(rp,130,T("HELP","HILFE"));
  GoldSay(rp,225,180,T("REMOVE TWO MATCHING FREE TILES.","ZWEI GLEICHE FREIE STEINE ABRÄUMEN."));
  GoldSay(rp,225,220,T("H HINT   U UNDO   S SHUFFLE","H TIPP   U ZURÜCK   S MISCHEN"));
  GoldSay(rp,225,260,T("F FULLSCREEN   K SOUND   D SHADOWS","F VOLLBILD   K EFFEKTE   D SCHATTEN"));
  GoldSay(rp,225,300,T("IN GAME: M MUSIC   B BACKGROUND","IM SPIEL: M MUSIK   B HINTERGRUND"));
  GoldSay(rp,225,340,T("IN MENU: J MUSIC   M SCREEN MODE","IM MENÜ: J MUSIK   M BILDSCHIRM"));
  GoldSay(rp,225,380,T("ESC SAVES THE GAME FOR LATER.","ESC SPEICHERT DAS SPIEL FÜR SPÄTER."));
  GoldSay(rp,225,420,T("CTRL+A GRAPHICS CARD OR AGA SCREEN","STRG+A GRAFIKKARTE ODER AGA-SCHIRM"));
 }
 if(menu_page==5){
  GoldCenter(rp,130,T("CREDITS","MITWIRKENDE"));GoldCenter(rp,180,"MAHJONG DELUXE - AMIGA EDITION");GoldCenter(rp,220,"CODE: GPL-3.0-OR-LATER");
  GoldCenter(rp,260,T("ORIGINAL ART: CC BY-SA 4.0","GRAFIK: CC BY-SA 4.0"));GoldCenter(rp,320,"VERSION 1.4 BETA");
  GoldCenter(rp,380,T("SOUND PLAYER: PFPLAYER BY FOXMAN","SOUNDPLAYER: PFPLAYER VON FOXMAN"));
 }
 if(menu_page==6){GoldCenter(rp,160,T("QUIT MAHJONG DELUXE?","MAHJONG DELUXE BEENDEN?"));MenuButton(rp,230,230,300,45,"YES - EXIT");}
 if(menu_page==8)DrawChooser(rp);}
}
static void DrawTitleMode(struct Window *w,int full){
 ULONG sec0,us0,sec1,us1;int composed=0,dirty=0;struct RastPort *rp=w->RPort;
 CurrentTime(&sec0,&us0);menu_hits=menu_misses=menu_scaled=0;
 if(!full&&!splash&&rtg&&last_menu==menu_page){
 if(menu_page==1){if(last_timed!=timed)GoldCenter(rp,300,ModeText());dirty=1;}
 else if(menu_page==2){if(last_set!=tileset){TileSetChoice(rp);dirty=1;}if(last_background!=background){BackgroundChoice(rp);dirty=1;}if(last_audio!=music_on*2+sound_on){AudioButtons(rp);dirty=1;}}}
 if(!dirty&&!splash&&rtg){mcx=sx(148);mcy=sy(58);mcw=sx(613)-mcx;mch=sy(503)-mcy;mcsize=(ULONG)mcw*mch*3;
 if(mcw>0&&mch>0&&mcsize<=2UL*1024*1024&&AvailMem(MEMF_FAST)>mcsize+MENU_RESERVE)menu_comp=AllocMem(mcsize,MEMF_FAST|MEMF_PUBLIC);
 if(menu_comp){UBYTE *p;mcfailed=0;DrawTitleContent(w,full);p=menu_comp;menu_comp=NULL;if(!mcfailed){if(last_menu<0){if(rgbscaled&&rgbrows==sh){FillMargins(w,rp);BackgroundAroundMenu(w);}else Background(w,rp);Pen(rp,53);Fill(rp,145,55,615,505);}RGBWrite(rp,p,mcw*3,mcx,mcy,mcw,mch);WaitBlit();composed=1;}FreeMem(p,mcsize);}}
 if(!dirty&&!composed)DrawTitleContent(w,full);
 last_menu=(composed||dirty)?menu_page:-1;last_timed=timed;last_set=tileset;last_background=background;last_audio=music_on*2+sound_on;
 CurrentTime(&sec1,&us1);Logf("Menu page %d: hits %d misses %d scaled %d cache %lu bytes, composed %d dirty %d, elapsed %lu us\n",menu_page,menu_hits,menu_misses,menu_scaled,menu_cache_bytes,composed,dirty,(sec1-sec0)*1000000UL+us1-us0);
}
static void DrawTitle(struct Window *w){DrawTitleMode(w,1);}
static int MenuHit(int x,int y){
 if(menu_page==7){if(x>=230&&x<530){if(y>=285&&y<330&&current_level<LEVEL_COUNT)return 137;if(y>=350&&y<395)return 138;if(y>=415&&y<460)return 139;}return 0;}
 if(menu_page==0){const char *name;int i,code,top,h;if(x>=230&&x<530)for(i=0;MainEntry(i,&name,&code,&top,&h);i++)if(y>=top&&y<top+h)return code;return 0;}
 if(menu_page==8){
  int i,cx,cy;
  if(y>=96&&y<132)for(i=0;i<3;i++)if(x>=180+i*137&&x<305+i*137)return CHOOSE_GROUP+i;
  if(y>=403&&y<443){if(x>=180&&x<305)return CHOOSE_PREV;if(x>=454&&x<579)return CHOOSE_NEXT;}
  for(i=0;i<CHOOSE_CELLS;i++){ChooseBox(i,&cx,&cy);if(x>=cx&&x<cx+96&&y>=cy&&y<cy+84&&ChooseLevel(i))return CHOOSE_CELL+i;}
 }
 if(menu_page==3&&x>=230&&x<530&&y>=385&&y<430)return MENU_STATS;
 if(menu_page!=1){if(x>=230&&x<530&&y>=450&&y<485)return 134;if(menu_page==2&&x>=200&&x<560){if(y>=113&&y<256)return x<375?'g':x>=385?'b':0;if(y>=264&&y<304)return x<375?'j':x>=385?'k':0;if(y>=312&&y<352&&(!aga||CyberGfxBase))return x<375?'f':x>=385?'m':0;if(y>=392&&y<432)return x<375?136:x>=385?MENU_LANGUAGE:0;}if(menu_page==6&&x>=230&&x<530&&y>=230&&y<275)return 135;return 0;}
 if(x>=230&&x<530&&y>=450&&y<485)return 134;
 if(y>=230&&y<275){if(x>=180&&x<370)return 'a';if(x>=390&&x<579)return 'b';}

 return 0;
}
/* Update only the HUD, never the tiles, on clock ticks. */
/* Compose each HUD region offscreen; publish once, without touching tiles. */
#include "gameplay_ui.h"
static UBYTE *hud_buf;
static int hud_w,hud_h;
/* Marble (raised and brighter for a button) with a gold frame, light at the top and on the left. */
static void HudBox(int x,int y,int w,int h,int button){
 static const UBYTE raise[3]={24,15,28}; int i,j,k,n; UBYTE *p,*row; const UBYTE *m;
 for(j=0;j<h;j++){
  row=p=hud_buf+3*((ULONG)(y+j)*hud_w+x);
  if(j==0||j==h-1)for(i=0;i<w;i++){*p++=151;*p++=111;*p++=53;}
  else if(j==1)for(i=0;i<w;i++){*p++=239;*p++=204;*p++=127;}
  else for(i=0;i<w;i+=n,p+=3*n){
   k=(x+i)&127;n=128-k;if(n>w-i)n=w-i;
   m=(const UBYTE *)hud_marble+3*(((y+j)&127)*128+k);
   if(button)for(k=0;k<3*n;k+=3){p[k]=m[k]+raise[0];p[k+1]=m[k+1]+raise[1];p[k+2]=m[k+2]+raise[2];}
   else memcpy(p,m,3*n);
  }
  row[3]=239;row[4]=204;row[5]=127;if(j==0||j==h-1){row[3]=151;row[4]=111;row[5]=53;}
  row[0]=151;row[1]=111;row[2]=53;row+=3*(w-1);row[0]=151;row[1]=111;row[2]=53;
 }
}
static void HudText(int x,int y,const char *s,int step){
 int i,j,a,v,top=y<0?-y:0,end=y+17>hud_h?hud_h-y:17; UBYTE *p; const UBYTE *g; UBYTE col[32];
 if(step>32)step=32;
 for(i=0;i<step;i++)col[i]=i*10/step;
 for(;*s&&x+step<=hud_w;s++,x+=step){
  if(x<0||*s==' ')continue;
  g=(const UBYTE *)hud_font+Glyph(*s)*170+top*10;
  for(j=top;j<end;j++,g+=10)for(i=0,p=hud_buf+3*((ULONG)(y+j)*hud_w+x);i<step;i++,p+=3){
   if(!(a=g[col[i]]))continue;
   v=p[0]*(255-a)+255*a+127;p[0]=DIV255(v);
   v=p[1]*(255-a)+(225-j)*a+127;p[1]=DIV255(v);
   v=p[2]*(255-a)+(155-j)*a+127;p[2]=DIV255(v);
  }
 }
}
static int HudBegin(int w,int h){hud_w=w;hud_h=h;hud_buf=AllocMem((ULONG)w*h*3,MEMF_FAST|MEMF_PUBLIC);if(!hud_buf)return 0;HudBox(0,0,w,h,0);return 1;}
/* One line of the HUD at its size on screen. A column that is left out leaves its brighter
 * parts to its neighbour, so that the thin strokes of the letters survive; the same goes for
 * lines that are left out (merge). */
static void HudRow(UBYTE *dst,const UBYTE *src,int pw,int merge){
 int i,n,acc=0,whole=hud_w/pw,part=hud_w%pw;
 for(i=0;i<pw;i++,dst+=3){
  n=whole;acc+=part;if(acc>=pw){acc-=pw;n++;}
  if(merge){if(src[0]>dst[0])dst[0]=src[0];if(src[1]>dst[1])dst[1]=src[1];if(src[2]>dst[2])dst[2]=src[2];}
  else{dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];}
  for(;n>1;n--){src+=3;if(src[0]>dst[0])dst[0]=src[0];if(src[1]>dst[1])dst[1]=src[1];if(src[2]>dst[2])dst[2]=src[2];}
  if(n)src+=3;
 }
}
static int HudEnd(struct RastPort *rp,int x,int y){int pw=sx(x+hud_w)-sx(x),ph=sy(y+hud_h)-sy(y),j,yy,end,last=-1;UBYTE *out,*dst,*src;ULONG size;if(pw<=0||ph<=0||pw>21845){FreeMem(hud_buf,(ULONG)hud_w*hud_h*3);return 0;}size=(ULONG)pw*ph*3;out=AllocMem(size,MEMF_FAST|MEMF_PUBLIC);if(!out){FreeMem(hud_buf,(ULONG)hud_w*hud_h*3);return 0;}for(j=0;j<ph;j++){yy=(long)j*hud_h/ph;src=hud_buf+(ULONG)yy*hud_w*3;dst=out+(ULONG)j*pw*3;if(yy==last){memcpy(dst,dst-pw*3,pw*3);continue;}last=yy;HudRow(dst,src,pw,0);end=(long)(j+1)*hud_h/ph;while(++yy<end)HudRow(dst,src+=hud_w*3,pw,1);}RGBWrite(rp,out,pw*3,sx(x),sy(y),pw,ph);WaitBlit();FreeMem(out,size);FreeMem(hud_buf,(ULONG)hud_w*hud_h*3);return 1;}
/* What the header and the line below it show now; the same text is not drawn again. DrawBoard,
 * which draws over both, forgets it. */
static char hud_shown[2][100];
static int HudSame(int i,const char *line){if(!strcmp(hud_shown[i],line))return 1;strcpy(hud_shown[i],line);return 0;}
static void HudForget(void){hud_shown[0][0]=hud_shown[1][0]=0;}
/* The buttons at the right end of the header: label, left edge (760 x 560 coordinates) and width.
 * They are part of the pictures of tools/hud_art.py, which has the same numbers. */
#define HUD_BUTTONS 4
#define HUD_Y 8                                /* two lines of this height from here on */
#define HUD_H 46
static const char *HudButton(int i,int *x,int *w){
 const char *labels[]={T("H HINT","H TIPP"),T("U UNDO","U ZURÜCK"),T("S SHUFFLE","S MISCHEN"),T("ESC MENU","ESC MENÜ")};
 int j;
 *x=740;
 for(j=HUD_BUTTONS-1;j>=i;j--){*w=9*(int)strlen(labels[j])+13;*x-=*w+(j<HUD_BUTTONS-1?5:0);}
 return labels[i];
}
/* Texts in one line of the header, every letter 9 wide. */
struct HudWord { int x; const char *text; };
static int ArtCached(const char *name,int pw,int ph){int i;for(i=0;i<MENU_ENTRIES;i++)if(menu_cache[i].data&&menu_cache[i].w==pw&&menu_cache[i].h==ph&&!strcmp(menu_cache[i].name,name))return 1;return 0;}
/* One line: the picture, kept in its size on screen, and the texts on it. 0 without the memory to
 * keep it, since reading it from disk for every move would take too long. */
static int HudPicture(struct RastPort *rp,int y,const char *name,const struct HudWord *word,int words){
 static const UBYTE light[4]={255,246,216,1},dark[4]={16,6,10,0};
 int pw,ph,ok,k,n,x0,x1,y0,y1,d,stride; ULONG size; UBYTE *buf;
 if(!rtg||menu_comp)return 0;
 mcx=sx(8);mcy=sy(y);mcw=pw=sx(752)-mcx;mch=ph=sy(y+HUD_H)-mcy;if(pw<=0||ph<=0||pw>16000)return 0;
 size=(ULONG)pw*ph*3;stride=pw*3;
 if(!ArtCached(name,pw,ph)&&AvailMem(MEMF_FAST)<2*size+MENU_RESERVE+GOLD_SIZE+1488UL*92*3)return 0;
 if(!MenuSource("PROGDIR:assets/hudfont.mask",GOLD_SIZE,&header_font)||!header_font)return 0;
 if(!(buf=AllocMem(size,MEMF_FAST|MEMF_PUBLIC)))return 0;
 menu_comp=buf;mcfailed=0;ok=MenuArt(rp,name,1488,92,8,y,744,HUD_H)&&!mcfailed;menu_comp=NULL;
 if(ok){
  d=sh/560;if(d<1)d=1;
  for(k=0;k<words;k++)if((n=strlen(word[k].text))){
   x0=sx(word[k].x)-mcx;x1=sx(word[k].x+9*n)-mcx;y0=sy(y+13)-mcy;y1=sy(y+33)-mcy;
   if(x0<0||x1+d>pw||y1+d>ph||x1-x0>LETTER_COLUMNS||x1<=x0)continue;
   Letters(buf+((ULONG)(y0+d)*pw+x0+d)*3,stride,dark,header_font,word[k].text,n,x1-x0,y1-y0);
   Letters(buf+((ULONG)y0*pw+x0)*3,stride,light,header_font,word[k].text,n,x1-x0,y1-y0);
  }
  RGBWrite(rp,buf,stride,mcx,mcy,pw,ph);WaitBlit();
 }
 FreeMem(buf,size);return ok;
}
/* The same with little memory: marble and plain letters only. */
static void HudPlain(struct RastPort *rp,int y,const struct HudWord *word,int words,int buttons){
 int b,k,x,w; const char *t;
 if(rtg&&HudBegin(744,HUD_H)){
  for(k=0;k<words;k++)HudText(word[k].x-8,15,word[k].text,9);
  for(b=0;b<buttons;b++){t=HudButton(b,&x,&w);HudBox(x-8,7,w,33,1);HudText(x-1,15,t,9);}
  if(HudEnd(rp,8,y))return;
 }
 Pen(rp,48);Fill(rp,8,y,751,y+HUD_H-1);
 for(k=0;k<words;k++){Pen(rp,50);Say(rp,word[k].x,y+28,word[k].text);}
 for(b=0;b<buttons;b++){t=HudButton(b,&x,&w);Button(rp,x,y+7,w,33,t,0);}
}
static int level_failed=0;
static void DrawHeader(struct RastPort *rp){
 char level[16],pairs[32],all[100],name[16]; const char *group=GroupName(Group(current_level)); struct HudWord word[3];
 sprintf(level,"LEVEL %03d",current_level);sprintf(pairs,T("PAIRS LEFT: %d","NOCH %d PAARE"),MahjongRemaining(tiles)/2);
 sprintf(all,"%s %s %s",level,pairs,timed?group:"");if(HudSame(0,all))return;
 word[0].x=26;word[0].text=level;
 word[1].x=timed?231:146;word[1].text=pairs;
 word[2].x=146+(76-9*(int)strlen(group))/2;word[2].text=group;
 sprintf(name,"hud%c%c.rgb",german?'d':'b',timed?'t':'r');
 if(!HudPicture(rp,HUD_Y,name,word,timed?3:2))HudPlain(rp,HUD_Y,word,timed?3:2,HUD_BUTTONS);
}
static void DrawMode(struct RastPort *rp){
 char line[100]; struct HudWord word;
 if(level_failed)strcpy(line,T("LEVEL GENERATION FAILED - PLEASE REPORT THIS","LEVEL NICHT ERZEUGT - BITTE MELDEN"));
 else if(expired)sprintf(line,T("TIME UP - R: RESTART   SCORE: %lu","ZEIT UM - R: NEU STARTEN   PUNKTE: %lu"),score);
 else if(timed)sprintf(line,T("TIME: %2lu:%02lu   SCORE: %lu   SHUFFLE: %d/5","ZEIT: %2lu:%02lu   PUNKTE: %lu   MISCHEN: %d/5"),elapsed/60,elapsed%60,score,5-shuffles);
 else strcpy(line,T("RELAX MODE - NO TIME OR SCORE","ENTSPANNT - OHNE ZEIT UND PUNKTE"));
 if(HudSame(1,line))return;
 word.x=380-9*(int)strlen(line)/2;word.text=line;
 if(!HudPicture(rp,HUD_Y+HUD_H,"hud2.rgb",&word,1))HudPlain(rp,HUD_Y+HUD_H,&word,1,0);
}
static void DrawClock(struct Window *w){DrawMode(w->RPort);}
static void HudCenter(int x,int w,int y,const char *t){HudText(x+(w-10*(int)strlen(t))/2,y,t,10);}
static void DrawNoMoves(struct RastPort *rp){
 const char *head=T("NO MORE MOVES","KEIN ZUG MEHR"),*limit=T("SHUFFLE LIMIT REACHED","KEIN MISCHEN MEHR FREI"),*keys=T("U: UNDO   R: RESTART","U: ZURÜCK   R: NEU STARTEN"),*none=T("NO MATCHING FREE TILES AVAILABLE","KEINE GLEICHEN STEINE SIND FREI"),*mix=T("SHUFFLE","MISCHEN");
 int locked=timed&&shuffles>=5;
 if(!no_moves||expired||finished)return;
 if(rtg&&HudBegin(391,181)){
  HudCenter(0,391,20,head);
  if(locked){HudCenter(0,391,55,limit);HudCenter(0,391,85,keys);}else{HudCenter(0,391,55,none);HudBox(45,100,300,45,1);HudCenter(45,300,113,mix);}
  if(HudEnd(rp,185,185))return;
 }
 Pen(rp,48);Fill(rp,185,185,575,365);Pen(rp,53);Say(rp,335,220,head);
 if(locked){Say(rp,275,250,limit);Say(rp,255,280,keys);}else{Say(rp,250,250,none);Button(rp,230,285,300,45,mix,1);}
}
static void HintOutline(struct RastPort *rp,int i){
 int x,y,a,b,c,d,k;
 if(i<0||i>=TILE_COUNT||tiles[i].removed)return;
 x=tilex(i);y=tiley(i);tx0=x;ty0=y;tile_transform=1;
 a=sx(x);b=sy(y);c=sx(x+30)-1;d=sy(y+33)-1;tile_transform=0;
 if(c-a<8||d-b<8)return;
 SetDrMd(rp,JAM1);
 for(k=0;k<4;k++){
   Pen(rp,k==0?55:53);
   Move(rp,a+k,b+k);Draw(rp,c-k,b+k);Draw(rp,c-k,d-k);Draw(rp,a+k,d-k);Draw(rp,a+k,b+k);
 }
}
static int DirtyBoardRegion(struct Window *w,int oldsel,int olda,int oldb,int hit,int single);
/* Compose the whole board off screen; with little contiguous memory in up to 32 horizontal bands. */
static int band_t,band_b;
static int ComposeBoard(struct Window *w){
 int n,i;
 for(n=1;n<=32;n*=2){
  for(i=0;i<n;i++){band_t=(long)sh*i/n;band_b=(long)sh*(i+1)/n;if(!DirtyBoardRegion(w,-1,-1,-1,-1,-2))break;}
  if(i==n){if(n>1)Logf("Board composed in %d bands\n",n);return 1;}
  if(!rtg||!rgb||!atlas||frame)return 0;
  if(n==1)FreeMenuCache();
 }
 Log("Board composition failed; direct drawing");return 0;
}
static void DrawBoard(struct Window *w)
{
    struct RastPort *rp=frame?&frame_rp:w->RPort;
    int i,z;
    int composed; ULONG s0,u0;
    CurrentTime(&s0,&u0);HudForget();
    composed=ComposeBoard(w); if(!composed) Background(w,rp); else FillMargins(w,rp); DrawHeader(rp); DrawMode(rp);
    if(!composed)for(z=0;z<32;z++) for(i=0;i<TILE_COUNT;i++) if(!tiles[i].removed && tiles[i].layer==z) DrawTile(rp,i,i==selected);
    if(composed)HintOutline(rp,selected);
    HintOutline(rp,hint_a);HintOutline(rp,hint_b);
    DrawNoMoves(rp);
    if(frame){
        int x=w->BorderLeft,y=w->BorderTop;
        BltBitMapRastPort(frame,x,y,w->RPort,x,y,w->Width-x-w->BorderRight,w->Height-y-w->BorderBottom,0xc0);
        WaitBlit();
    }
    Logf("Board: %lu us\n",Since(s0,u0));
}
/* Shadows of the tiles, light from the top left like the sides of the tiles. All shadows of a
 * layer are drawn before its tiles: they fall on the layers below and on the background, never
 * on neighbours of the same height, so that every step in height gets a dark edge. */
#define SHADOW_STEPS 16
static UBYTE shadow_dark[SHADOW_STEPS+1][256];
/* Strength 0..SHADOW_STEPS at distance d (in pixels) outside an edge with the given reach. */
static int ShadowEdge(int d,int reach){return d<=0?SHADOW_STEPS:d>=reach?0:SHADOW_STEPS*(reach-d)/reach;}
/* How far a shadow reaches beyond a tile of w x h pixels. */
static void ShadowReach(int w,int h,int *left,int *top,int *right,int *bottom){*left=w/14+1;*top=h/16+1;*right=w/4+1;*bottom=h/5+1;}
/* The board lies below the header; shadows must not touch it. */
static int ShadowTop(void){return sy(101)-oy;}
static int ShadowBottom(void){return sh;}
static void TileBox(int i,int *px,int *py,int *w,int *h){
 int x=tilex(i),y=tiley(i);
 tx0=x;ty0=y;tile_transform=1;*px=sx(x)-ox;*py=sy(y)-oy;*w=tile_w;*h=tile_h;tile_transform=0;
}
static void ShadowTable(void){int s,v;if(!shadow_dark[0][255])for(s=0;s<=SHADOW_STEPS;s++)for(v=0;v<256;v++)shadow_dark[s][v]=v*(256-s*10)/256;}
/* Darken the region l,t,r,b of the picture in buf by the shadows of one layer. line has r-l bytes,
 * all 0. Each row collects the strongest shadow of every pixel in line, then darkens the picture. */
static void LayerShadow(UBYTE *buf,int stride,int l,int t,int r,int b,int z,UBYTE *line){
 static struct {int x,y,w,h,right,below;} box[TILE_COUNT]; /* right, below: neighbours that touch, or -1 */
 static struct {int from,to;} span[TILE_COUNT*2];
 static UBYTE left[SHADOW_STEPS+1][128],right[SHADOW_STEPS+1][512]; /* strength at the two edges times that of the line */
 static UBYTE id[TILE_COUNT];
 static UBYTE near[TILE_COUNT];               /* boxes whose shadow reaches the region */
 int i,j,k,n=0,count=0,x,y,e,f,spans,rl,rt,rr,rb; UBYTE *p,*q,*row; const UBYTE *dark,*s;
 for(i=0;i<TILE_COUNT;i++)if(!tiles[i].removed&&tiles[i].layer==z){
  TileBox(i,&box[n].x,&box[n].y,&box[n].w,&box[n].h);
  if(box[n].w>1024||box[n].h>SOLID_H)return;
  id[n++]=i;
 }
 if(!n)return;
 ShadowReach(box[0].w,box[0].h,&rl,&rt,&rr,&rb);
 if(rr>512||2*rl>128)return;
 for(i=0;i<n;i++){
  if(box[i].x-rl>=r||box[i].x+box[i].w+rr<=l||box[i].y-rt>=b||box[i].y+box[i].h+rb<=t)continue;
  near[count++]=i;box[i].right=box[i].below=-1;
  for(k=0;k<n;k++){
   if(tiles[id[k]].y==tiles[id[i]].y&&tiles[id[k]].x==tiles[id[i]].x+2)box[i].right=k;
   if(tiles[id[k]].x==tiles[id[i]].x&&tiles[id[k]].y==tiles[id[i]].y+2)box[i].below=k;
  }
 }
 if(!count)return;
 for(f=0;f<=SHADOW_STEPS;f++){
  for(i=0;i<2*rl;i++)left[f][i]=(ShadowEdge(2*rl-i,2*rl)*f)>>4;
  for(i=0;i<rr;i++)right[f][i]=(ShadowEdge(i+1,rr)*f)>>4;
 }
 y=ShadowTop();if(y<t)y=t;
 if(b>ShadowBottom())b=ShadowBottom();
 for(;y<b;y++){
  spans=0;
  for(j=0;j<count;j++){
   k=near[j];
   int bx=box[k].x,by=box[k].y,bw=box[k].w,bh=box[k].h,x0,x1,in0,in1,from,to;
   if(y<by-rt||y>=by+bh+rb)continue;
   x0=bx-rl;x1=bx+bw+rr;if(x0>=r||x1<=l)continue;
   f=y<by+rt?ShadowEdge(by+rt-y,2*rt):ShadowEdge(y-(by+bh-1),rb);
   if(!f)continue;
   /* Nothing to do where this tile or a neighbour will cover the shadow. */
   i=y<by+bh?k:box[k].below;in0=in1=x1;
   if(i>=0&&y>=box[i].y&&y<box[i].y+box[i].h){from=solid.from[y-box[i].y];to=solid.to[y-box[i].y];if(from<to){in0=box[i].x+from;in1=box[i].x+to;if(in1>x1)in1=x1;}}
   i=box[k].right;
   if(i>=0&&y>=box[i].y&&y<box[i].y+box[i].h){from=box[i].x+solid.from[y-box[i].y];to=box[i].x+solid.to[y-box[i].y];if(from<x1&&x1<=to)x1=from;}
   if(x0<l)x0=l;if(x1>r)x1=r;
   for(i=0;i<2;i++){
    int a=i?in1:x0,c=i?x1:in0,m;
    if(a<x0)a=x0;if(c>x1)c=x1;
    if(a>=c)continue;
    span[spans].from=a;span[spans++].to=c;
    x=a;q=line+a-l;
    m=bx+rl;if(m>c)m=c;for(s=left[f]+x-bx+rl;x<m;x++,q++){e=*s++;if(e>*q)*q=e;}
    m=bx+bw;if(m>c)m=c;for(;x<m;x++,q++)if(f>*q)*q=f;
    for(s=right[f]+x-bx-bw;x<c;x++,q++){e=*s++;if(e>*q)*q=e;}
   }
  }
  row=buf+(ULONG)(y-t)*stride;
  for(k=0;k<spans;k++){
   p=row+3*(span[k].from-l);q=line+span[k].from-l;
   for(i=span[k].to-span[k].from;i>0;i--,p+=3,q++)if((e=*q)){dark=shadow_dark[e];*q=0;p[0]=dark[p[0]];p[1]=dark[p[1]];p[2]=dark[p[2]];}
  }
 }
}
/* Draw tile i into the picture of the region l,t,r,b. */
static void ComposeTile(UBYTE *buf,int stride,int l,int t,int r,int b,int i){
 static UWORD col[1024]; static int col_w=0,col_f=0; /* offset of the source pixel for each x */
 int px,py,ww,hh,x,y,x0,x1,y1,a,c; const UBYTE *face,*line; UBYTE *d; const UWORD *q;
 TileBox(i,&px,&py,&ww,&hh);
 if(ww<=0||hh<=0||ww>1024||px>=r||py>=b||px+ww<=l||py+hh<=t)return;
 if(ww!=col_w||face_w!=col_f){for(x=0;x<ww;x++)col[x]=(long)x*face_w/ww*4;col_w=ww;col_f=face_w;}
 if(hh>SOLID_H)return;
 face=FacePicture(tiles[i].type);
 x0=px<l?l-px:0;x1=px+ww>r?r-px:ww;y=py<t?t-py:0;y1=py+hh>b?b-py:hh;
 for(;y<y1;y++){
  line=face+(ULONG)((long)y*face_h/hh)*face_w*4;d=buf+(ULONG)(py+y-t)*stride+3*(px+x0-l);
  a=solid.from[y];c=solid.to[y];if(a<x0)a=x0;if(c>x1)c=x1;if(a>=c)a=c=x1;
  for(x=x0,q=col+x0;x<a;x++,d+=3){const UBYTE *s=line+*q++;if(s[3]>=128){d[0]=s[0];d[1]=s[1];d[2]=s[2];}}
  /* whole longwords: the next pixel covers the fourth byte */
  for(x=c-a-1;x>0;x--,d+=3)*(ULONG *)d=*(const ULONG *)(line+*q++);
  for(x=c>a?c-1:c;x<x1;x++,d+=3){const UBYTE *s=line+*q++;if(s[3]>=128){d[0]=s[0];d[1]=s[1];d[2]=s[2];}}
 }
}
/* Compose changed tile rectangle in Fast RAM, then publish in one RGB write.
 * No RTG bitmap allocation or per-scanline display updates on mouse clicks. */
static ULONG fullscreen_scratch[256UL*256*3/4];
static int DirtyBoardRegion(struct Window *w,int oldsel,int olda,int oldb,int hit,int single){
 int ids[7],i,z,x,y,l=sw,r=0,t=sh,b=0,a,c,d,e;
 int width,height,stride; ULONG bytes; UBYTE *buf,*src,*dst,*line_mask=NULL;
 if(!rtg||!rgb||!atlas||frame||!Faces())return 0;
 ids[0]=oldsel;ids[1]=olda;ids[2]=oldb;ids[3]=hit;ids[4]=selected;ids[5]=hint_a;ids[6]=hint_b;
 for(i=0;i<7;i++){int j=ids[i];if(single>=0 && i!=single)continue;if(j<0||j>=TILE_COUNT)continue;
 x=tilex(j);y=tiley(j);tx0=x;ty0=y;tile_transform=1;
 a=sx(x)-ox;c=a+tile_w+1;d=sy(y)-oy;e=d+tile_h+1;tile_transform=0;
 if(shadows){int rl,rt,rr,rb;ShadowReach(c-a,e-d,&rl,&rt,&rr,&rb);a-=rl;c+=rr;if(d-rt>=ShadowTop())d-=rt;else if(d>ShadowTop())d=ShadowTop();if(e+rb<=ShadowBottom())e+=rb;else if(e<ShadowBottom())e=ShadowBottom();}
 if(a<l)l=a;if(c>r)r=c;if(d<t)t=d;if(e>b)b=e;}
 if(single==-2){l=0;r=sw;t=band_t;b=band_b;}
 if(l<0)l=0;if(t<0)t=0;if(r>sw)r=sw;if(b>sh)b=sh;
 width=r-l;height=b-t;if(width<=0||height<=0||width>21845)return 0;
 stride=maximized?((width*3+3)&~3):width*3;
 bytes=(ULONG)stride*height;
 if(maximized && bytes<=sizeof(fullscreen_scratch)){buf=(UBYTE *)fullscreen_scratch;}else{buf=AllocMem(bytes,MEMF_PUBLIC|MEMF_FAST);if(!buf)return 0;}
 for(y=t;y<b;y++){src=BackRow(y);dst=buf+(ULONG)(y-t)*stride;if(rgbscaled&&rgbrows==sh)ScaleRow(rgbscaled+4*(ULONG)y*sw,dst,sw,sw,l,width,3);else ScaleRow(src,dst,sw,BACK_W,l,width,3);}
 if(shadows&&(line_mask=AllocMem(width,MEMF_PUBLIC|MEMF_CLEAR)))ShadowTable(); /* without memory: no shadows */
 for(z=0;z<32;z++){if(line_mask)LayerShadow(buf,stride,l,t,r,b,z,line_mask);
 for(i=0;i<TILE_COUNT;i++)if(!tiles[i].removed&&tiles[i].layer==z)ComposeTile(buf,stride,l,t,r,b,i);
 }
 if(line_mask)FreeMem(line_mask,width);
 RGBWrite(w->RPort,buf,stride,ox+l,oy+t,width,height);WaitBlit();if(buf!=(UBYTE *)fullscreen_scratch)FreeMem(buf,bytes);
 if(single>=0||single==-2)return 1;
 HintOutline(w->RPort,selected);HintOutline(w->RPort,hint_a);HintOutline(w->RPort,hint_b);
 DrawHeader(w->RPort);
 if(timed)DrawClock(w);DrawNoMoves(w->RPort);return 1;
}
/* In fullscreen, avoid a large rectangle spanning distant matching tiles. */
static ULONG click_count,click_us,click_max;     /* time from a click to the finished picture, for the log */
static void LogClicks(void){if(click_count)Logf("Clicks on the board: %lu, on average %lu us, longest %lu us\n",click_count,click_us/click_count,click_max);click_count=click_us=click_max=0;}
static int DirtyBoard(struct Window *w,int oldsel,int olda,int oldb,int hit){
 int ids[7],i,j;
 if(!maximized)return DirtyBoardRegion(w,oldsel,olda,oldb,hit,-1);
 ids[0]=oldsel;ids[1]=olda;ids[2]=oldb;ids[3]=hit;ids[4]=selected;ids[5]=hint_a;ids[6]=hint_b;
 for(i=0;i<7;i++){
   if(ids[i]<0||ids[i]>=TILE_COUNT)continue;
   for(j=0;j<i;j++)if(ids[j]==ids[i])break;
   if(j<i)continue;
   if(!DirtyBoardRegion(w,oldsel,olda,oldb,hit,i)){Log("Fullscreen dirty region failed; full redraw");return 0;}
 }
 HintOutline(w->RPort,selected);HintOutline(w->RPort,hint_a);HintOutline(w->RPort,hint_b);
 DrawHeader(w->RPort);
 if(timed)DrawClock(w);DrawNoMoves(w->RPort);return 1;
}
/* Hit test in actual window pixels, using the same bounds and alpha
 * sampling as DrawTile. Reverse drawing order preserves occlusion. */
static int HitTile(int mx,int my)
{
    int i,x,y,z,px,py,ww,hh,ax,ay;
    const UBYTE *src;
    int shown=rtg&&atlas&&Faces();
    if(mx<ox||my<oy||mx>=ox+sw||my>=oy+sh)return -1;
    for(z=31;z>=0;z--) for(i=TILE_COUNT-1;i>=0;i--) {
        if(tiles[i].removed || tiles[i].layer!=z) continue;
        x=tilex(i); y=tiley(i);
        px=sx(x); py=sy(y);
        ww=sx(x+34*board_step/TILE_SCALE_X)-px;
        hh=sy(y+38*board_step/TILE_SCALE_Y)-py;
        if(shown){ww=tile_w;hh=tile_h;}
        if(ww<=0||hh<=0||mx<px||my<py||mx>=px+ww||my>=py+hh) continue;
        if(shown) {
            ax=(long)(mx-px)*face_w/ww;
            ay=(long)(my-py)*face_h/hh;
            src=FacePicture(tiles[i].type);
            if(!src[4*((long)ay*face_w+ax)+3]) continue;
        }
        return i;
    }
    return -1;
}
static void CheckMoves(void){
    int a,b;
    int old=no_moves;
    no_moves=!finished && !expired && MahjongRemaining(tiles)>0 && !MahjongFindHint(tiles,&a,&b);
    if(no_moves){
        if(!old)Logf("No moves: level %d shuffle count %d\n",current_level,shuffles);
    }
}
static void ShuffleBoard(struct Window *w){
    if(expired || finished)return;
    if(timed && shuffles>=5){SoundPlay(SND_UNMATCH);return;}
    shuffle_seed=shuffle_seed*1103515245UL+12345UL;
    if(MahjongShuffle(tiles,shuffle_seed)){
        if(timed){shuffles++;score=score>=50?score-50:0;}
        undo_count=0; selected=hint_a=hint_b=-1; game_aided=1;
        SoundPlay(SND_SHUFFLE);
    }else SoundPlay(SND_UNMATCH);
    CheckMoves(); DrawBoard(w);
}
/* With again the tiles lie as at the start of the last game, otherwise they are dealt anew. */
static void StartLevel(int again)
{
    ULONG us,us2; game_saved=0; selected=-1; hint_a=hint_b=-1; undo_count=0; expired=finished=no_moves=0; score=0; elapsed=0; shuffles=0;
    if(timed) elapsed=TimeLimit();
    if(!again){ULONG s,u;CurrentTime(&s,&u);deal_seed=(deal_seed*69069UL+s*1000003UL+u+1)&0x7fffffffUL;if(!deal_seed)deal_seed=1;}
    CurrentTime(&us,&us2);
    level_failed=!MahjongDeal(tiles,current_level,deal_seed);
    Logf("Level %d dealt: seed %lu, %lu us\n",current_level,deal_seed,Since(us,us2));
    game_counted=game_aided=0;game_measured=1;PlayClock(0);
    if(timed) CurrentTime(&started,&us);
    if(!level_failed){board_count=MahjongRemaining(tiles);BoardLayout();CheckMoves();}
}
/* From the menu to the board: a new game or, with resume, the saved one. */
static void EnterBoard(struct Window *w,int resume){
 if(resume){
  if(!LoadGame(1)){last_menu=-1;DrawTitle(w);return;}
  level_failed=0;hint_a=hint_b=-1;BoardLayout();CheckMoves();
 }else StartLevel(0);
 SavePrefs(w);screen_mode=1;last_menu=-1;DrawBoard(w);
}
#define WIN_IDCMP (IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_VANILLAKEY|IDCMP_INTUITICKS|IDCMP_REFRESHWINDOW|IDCMP_NEWSIZE)
static const unsigned char extra_colour[27]={15,24,20,110,100,75,238,224,184,255,255,240,30,85,55,255,205,80,155,35,30,35,30,25,0,0,0};
/* Palette 0 belongs to the title screen, n+1 to background n. The screen is black while it changes. */
static int AgaPalette(struct Window *w,int n){
 static ULONG table[1+768+1]; int i;
 if(n==aga_palette)return 1;
 aga_palette=-1;
 if(!AgaRead(n)){Logf("AGA palette %d: unavailable\n",n);return 0;}
 SetAPen(w->RPort,0);RectFill(w->RPort,0,0,w->Width-1,w->Height-1);
 table[0]=256UL<<16;for(i=0;i<768;i++)table[i+1]=aga_colour[i]*0x01010101UL;table[769]=0;
 LoadRGB32(&w->WScreen->ViewPort,table);
 for(i=0;i<PENS;i++){const unsigned char *c=i<48?palette+3*i:extra_colour+3*(i-48);pens[i]=AgaPen(c[0],c[1],c[2]);}
 last_menu=-1;aga_palette=n;
 return 1;
}
static void FreePens(struct Window *w){int i;for(i=0;i<PENS;i++){if(pens[i]>=0&&!aga)ReleasePen(w->WScreen->ViewPort.ColorMap,pens[i]);pens[i]=-1;}bgready=0;}
static int RtgWindow(struct Window *w){return CyberGfxBase&&GetBitMapAttr(w->RPort->BitMap,BMA_DEPTH)>8;}
/* Pens and pixel depth belong to a screen: call whenever the window's screen changes. */
static void AttachDisplay(struct Window *w){
 int i; struct ColorMap *cm=w->WScreen->ViewPort.ColorMap;
 if(!aga)for(i=0;i<PENS;i++){const unsigned char *c=i<48?palette+3*i:extra_colour+3*(i-48);pens[i]=ObtainBestPenA(cm,c[0]*0x01010101UL,c[1]*0x01010101UL,c[2]*0x01010101UL,NULL);}
 bgready=0;
 rtg=aga||RtgWindow(w); /* rtg: the pictures can be shown */
 if(rtg&&!rgb){rgb=AllocMem(BACKGROUND_SIZE,MEMF_PUBLIC);if(rgb&&!LoadBackground(background)){FreeMem(rgb,BACKGROUND_SIZE);rgb=NULL;}LoadAtlases();}
 if(aga){if(!title_early)aga_palette=-1;AgaPalette(w,splash?0:background+1);}
 Logf("Display: %d x %d depth %lu rtg %d aga %d\n",(int)w->WScreen->Width,(int)w->WScreen->Height,GetBitMapAttr(w->RPort->BitMap,BMA_DEPTH),rtg,aga);
}
static struct Window *FullWindow(struct Screen *s){
 return OpenWindowTags(NULL,WA_CustomScreen,(ULONG)s,WA_Left,0,WA_Top,0,WA_Width,s->Width,WA_Height,s->Height,WA_Borderless,TRUE,WA_Activate,TRUE,WA_SimpleRefresh,TRUE,WA_IDCMP,WIN_IDCMP,TAG_END);
}
/* The depth of an RTG mode is a property of the mode. The requester's sm_DisplayDepth may be 8
 * for a true colour mode, and a screen opened that way is drawn as 8 bit but shown as 32 bit. */
static ULONG ModeDepth(ULONG id){
 struct DimensionInfo d;
 memset(&d,0,sizeof d);
 if(GetDisplayInfoData(NULL,(UBYTE *)&d,sizeof d,DTAG_DIMS,id)>0)return d.MaxDepth;
 return 0;
}
/* Open the fullscreen window on a screen of the chosen mode, else on the desktop's screen.
 * *scr receives the new private screen or NULL. The previous window and screen stay open. */
static struct Window *OpenFull(struct Screen *desktop,struct Screen **scr){
 static UWORD dri[]={(UWORD)~0}; struct Window *w; struct Screen *s,*pub=NULL; ULONG err=0;
 *scr=NULL;
 if(pref_mode!=INVALID_ID){
  if(ModeNotAvailable(pref_mode))Logf("Screen mode 0x%08lx not available; using desktop screen\n",pref_mode);
  else {
   ULONG depth=ModeDepth(pref_mode);
   if(depth<15)depth=24;
   if(depth!=pref_md){Logf("Screen depth corrected from %lu to %lu\n",pref_md,depth);pref_md=depth;}
   s=OpenScreenTags(NULL,SA_DisplayID,pref_mode,SA_Width,pref_mw,SA_Height,pref_mh,SA_Depth,pref_md,SA_Type,CUSTOMSCREEN,SA_Title,(ULONG)"Mahjong Deluxe",SA_ShowTitle,FALSE,SA_Quiet,TRUE,SA_SharePens,TRUE,SA_Pens,(ULONG)dri,SA_ErrorCode,(ULONG)&err,TAG_END);
   if(s&&GetBitMapAttr(s->RastPort.BitMap,BMA_DEPTH)<15){Logf("ERROR: private screen has depth %lu; using desktop screen\n",GetBitMapAttr(s->RastPort.BitMap,BMA_DEPTH));CloseScreen(s);}
   else if(s){
    w=FullWindow(s);
    if(w){Logf("Screen mode 0x%08lx opened: %d x %d\n",pref_mode,(int)s->Width,(int)s->Height);*scr=s;return w;}
    Log("ERROR: no window on private screen");CloseScreen(s);
   }else Logf("ERROR: OpenScreen mode 0x%08lx failed, code %lu; using desktop screen\n",pref_mode,err);
  }
 }
 if(!desktop)desktop=pub=LockPubScreen(NULL);
 if(!desktop)return NULL;
 w=FullWindow(desktop);
 if(pub)UnlockPubScreen(NULL,pub);
 return w;
}
static void AgaDirect(struct BitMap *bm){
 int i;
 aga_direct=(GetBitMapAttr(bm,BMA_FLAGS)&BMF_STANDARD)&&bm->Depth==8&&bm->Rows>=AGA_H&&bm->BytesPerRow>=AGA_W/8;
 for(i=0;i<8;i++)if(!bm->Planes[i]||bm->Planes[i]==(PLANEPTR)-1)aga_direct=0;
 Logf("AGA output: %s\n",aga_direct?"direct":"WriteChunkyPixels");
}
/* PAL first; without PAL the default high resolution interlaced mode, which then scrolls. */
static struct Window *OpenAga(struct Screen **scr){
 static const ULONG modes[]={PAL_MONITOR_ID|HIRESLACE_KEY,DEFAULT_MONITOR_ID|HIRESLACE_KEY};
 static UWORD dri[]={(UWORD)~0}; struct Screen *s; struct Window *w; ULONG err; int i;
 *scr=NULL;
 if(!AgaTables()||!AgaRead(0)){Log("AGA screen: tables or palette missing");AgaFree();return NULL;}
 for(i=0;i<2;i++){
  if(ModeNotAvailable(modes[i])){Logf("AGA screen: mode 0x%08lx not available\n",modes[i]);continue;}
  err=0;
  s=OpenScreenTags(NULL,SA_DisplayID,modes[i],SA_Width,AGA_W,SA_Height,AGA_H,SA_Depth,8,SA_Type,CUSTOMSCREEN,SA_Title,(ULONG)"Mahjong Deluxe",SA_ShowTitle,FALSE,SA_Quiet,TRUE,SA_AutoScroll,TRUE,SA_Pens,(ULONG)dri,SA_ErrorCode,(ULONG)&err,TAG_END);
  if(!s){Logf("AGA screen: mode 0x%08lx failed, code %lu\n",modes[i],err);continue;}
  if(GetBitMapAttr(s->RastPort.BitMap,BMA_DEPTH)==8&&(w=FullWindow(s))){Logf("AGA screen: mode 0x%08lx, Chip RAM free %lu, largest %lu\n",modes[i],AvailMem(MEMF_CHIP),AvailMem(MEMF_CHIP|MEMF_LARGEST));AgaDirect(s->RastPort.BitMap);*scr=s;return w;}
  Log("AGA screen: not 256 colours or no window");CloseScreen(s);
 }
 AgaFree();return NULL;
}
/* Is the desktop on a graphics card, with enough colours for the window? */
static int DesktopRtg(void){
 struct Screen *pub=CyberGfxBase?LockPubScreen(NULL):NULL; int ok=0;
 if(pub){ok=GetBitMapAttr(pub->RastPort.BitMap,BMA_DEPTH)>8;UnlockPubScreen(NULL,pub);}
 return ok;
}
static struct Window *OpenNormal(int x,int y,int wd,int ht){
 struct Window *w; struct Screen *pub=LockPubScreen(NULL);
 if(!pub)return NULL;
 if(wd>pub->Width)wd=pub->Width;
 if(ht>pub->Height)ht=pub->Height;
 if(x+wd>pub->Width)x=pub->Width-wd;
 if(y+ht>pub->Height)y=pub->Height-ht;
 w=OpenWindowTags(NULL,WA_PubScreen,(ULONG)pub,WA_Left,x,WA_Top,y,WA_Width,wd,WA_Height,ht,WA_Title,(ULONG)"Mahjong Deluxe 1.4 beta GCC",WA_SizeGadget,TRUE,WA_MinWidth,640,WA_MinHeight,480,WA_MaxWidth,0xffffUL,WA_MaxHeight,0xffffUL,WA_SizeBBottom,TRUE,WA_DragBar,TRUE,WA_DepthGadget,TRUE,WA_CloseGadget,TRUE,WA_Activate,TRUE,WA_SimpleRefresh,TRUE,WA_IDCMP,WIN_IDCMP,TAG_END);
 UnlockPubScreen(NULL,pub);
 return w;
}
/* Replace the current window by nw (on private screen scr or, if NULL, a desktop screen). */
static struct Window *SwitchWindow(struct Window *old,struct Window *nw,struct Screen *scr,int to_aga){
 struct Screen *oldscr=own_screen;
 WaitBlit();FreeFrame();FreeMenuCache();FreePens(old);CloseWindow(old);
 if(oldscr&&!CloseScreen(oldscr))Log("ERROR: private screen could not be closed");
 own_screen=scr;aga=to_aga;if(!aga)AgaFree();AttachDisplay(nw);
 if(scr)ScreenToFront(scr);
 WindowToFront(nw);
 return nw;
}
/* ASL passes the hook in a0, the requester in a2 and the mode ID in a1. */
static ULONG ModeFilter(struct Hook *h asm("a0"),APTR req asm("a2"),ULONG id asm("a1")){
 (void)h;(void)req;
 return CyberGfxBase&&CgxIsCyberModeID(CyberGfxBase,id)?TRUE:FALSE;
}
/* Picasso96/CyberGraphX modes with at least 15 bit; returns 1 if a mode was chosen. */
static int ChooseMode(struct Window *w){
 static struct Hook filter; struct ScreenModeRequester *r; int ok=0; ULONG id=pref_mode,dw=pref_mw,dh=pref_mh,dd=pref_md;
 if(!CyberGfxBase){Log("Screen mode requester: no RTG system");DisplayBeep(w->WScreen);return 0;}
 if(!(AslBase=OpenLibrary("asl.library",38))){Log("ERROR asl.library 38");DisplayBeep(w->WScreen);return 0;}
 if(id==INVALID_ID){id=GetVPModeID(&w->WScreen->ViewPort);dw=w->WScreen->Width;dh=w->WScreen->Height;dd=GetBitMapAttr(w->RPort->BitMap,BMA_DEPTH);}
 if(dd<15)dd=16;
 filter.h_Entry=(ULONG (*)())ModeFilter;
 r=(struct ScreenModeRequester *)AllocAslRequestTags(ASL_ScreenModeRequest,ASLSM_TitleText,(ULONG)T("Select fullscreen mode","Vollbildmodus wählen"),
  ASLSM_InitialDisplayID,id,ASLSM_InitialDisplayWidth,dw,ASLSM_InitialDisplayHeight,dh,ASLSM_InitialDisplayDepth,dd,
  ASLSM_InitialLeftEdge,40,ASLSM_InitialTopEdge,40,ASLSM_InitialWidth,400,ASLSM_InitialHeight,360,
  ASLSM_MinDepth,15,ASLSM_MaxDepth,32,ASLSM_MinWidth,640,ASLSM_MinHeight,480,ASLSM_FilterFunc,(ULONG)&filter,TAG_END);
 if(r){
  if(AslRequestTags(r,ASLSM_Window,(ULONG)w,ASLSM_PrivateIDCMP,TRUE,ASLSM_SleepWindow,TRUE,TAG_END)&&r->sm_DisplayID!=INVALID_ID){
   pref_mode=r->sm_DisplayID;pref_mw=r->sm_DisplayWidth;pref_mh=r->sm_DisplayHeight;pref_md=ModeDepth(pref_mode);if(pref_md<15)pref_md=24;ok=1;
   Logf("Screen mode selected: 0x%08lx %lu x %lu, mode depth %lu, requester depth %lu\n",pref_mode,pref_mw,pref_mh,ModeDepth(pref_mode),(ULONG)r->sm_DisplayDepth);
  }else Logf("Screen mode requester closed without selection (IoErr %ld)\n",IoErr());
  FreeAslRequest(r);
 }else Log("ERROR: AllocAslRequest");
 CloseLibrary(AslBase);AslBase=NULL;
 return ok;
}
/* From the graphics card to the AGA screen or back; the other window must open first. */
static struct Window *ToggleAga(struct Window *w){
 struct Window *nw=NULL; struct Screen *scr=NULL; int full=pref_full;
 if(!aga){
  if(!maximized){restore_x=w->LeftEdge;restore_y=w->TopEdge;restore_w=w->Width;restore_h=w->Height;}
  if(!(nw=OpenAga(&scr))){DisplayBeep(w->WScreen);return w;}
  pref_full=maximized;w=SwitchWindow(w,nw,scr,1);maximized=1;aga_forced=1;
 }else{
  if(full&&CyberGfxBase){nw=OpenFull(NULL,&scr);if(nw&&!RtgWindow(nw)){CloseWindow(nw);if(scr)CloseScreen(scr);nw=NULL;scr=NULL;}}
  if(!nw&&DesktopRtg()){full=0;nw=OpenNormal(restore_x,restore_y,restore_w,restore_h);}
  if(!nw){Log("AGA screen stays: no graphics card display");DisplayBeep(w->WScreen);return w;}
  w=SwitchWindow(w,nw,scr,0);maximized=full;aga_forced=0;
 }
 Layout(w);SavePrefs(w);
 return w;
}
/* AGA as Shell argument or as tool type of the icon. */
static int AgaRequested(int argc,char **argv){
 int i,found=0;
 if(argc){for(i=1;i<argc;i++)if(!strcmp(argv[i],"AGA")||!strcmp(argv[i],"aga"))found=1;}
 else{
  struct WBStartup *wb=(struct WBStartup *)argv; struct DiskObject *icon; char name[48];
  if(wb&&wb->sm_NumArgs>0&&strlen((char *)wb->sm_ArgList[0].wa_Name)<32&&(IconBase=OpenLibrary("icon.library",36))){
   sprintf(name,"PROGDIR:%s",(char *)wb->sm_ArgList[0].wa_Name);
   if((icon=GetDiskObject(name))){if(icon->do_ToolTypes&&FindToolType(icon->do_ToolTypes,"AGA"))found=1;FreeDiskObject(icon);}
   CloseLibrary(IconBase);IconBase=NULL;
  }
 }
 if(found)Log("AGA screen requested by argument or tool type");
 return found;
}
int main(int argc,char **argv)
{
    struct Window *win;
    struct IntuiMessage *msg;
    BOOL running=TRUE;
    LogOpen(); Log("1.4 beta GCC: main entered"); TestScale();
    Log("Opening intuition.library...");
    if(!(IntuitionBase=(struct IntuitionBase *)OpenLibrary("intuition.library",36))) { Log("ERROR intuition.library"); LogClose(); return 10; }
    Log("intuition OK; opening graphics.library...");
    if(!(GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",40))) { Log("ERROR graphics.library"); CloseLibrary((struct Library *)IntuitionBase); LogClose(); return 11; }
    SystemLanguage(); LoadPrefs();LoadStats(); LoadGame(0);
    CyberGfxBase=OpenLibrary("cybergraphics.library",41);
    Log("graphics OK; opening resizable window...");
    restore_x=pref_x;restore_y=pref_y;restore_w=pref_w;restore_h=pref_h;
    if(AgaRequested(argc,argv))aga_forced=1;
    win=NULL;
    if(aga_forced&&(win=OpenAga(&own_screen))!=NULL)aga=1;
    if(!win) win=OpenWindowTags(NULL,WA_Left,pref_x,WA_Top,pref_y,WA_Width,pref_w,WA_Height,pref_h,
        WA_Title,"Mahjong Deluxe 1.4 beta GCC",WA_SizeGadget,TRUE,WA_MinWidth,640,WA_MinHeight,480,WA_MaxWidth,0xffffUL,WA_MaxHeight,0xffffUL,WA_SizeBBottom,TRUE,WA_SimpleRefresh,TRUE,WA_DragBar,TRUE,
        WA_DepthGadget,TRUE,WA_CloseGadget,TRUE,WA_Activate,TRUE,
        WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_VANILLAKEY|IDCMP_INTUITICKS|IDCMP_REFRESHWINDOW|IDCMP_NEWSIZE,TAG_END);
    if(!win) win=OpenWindowTags(NULL,WA_Left,20,WA_Top,10,WA_Width,WIN_W,WA_Height,WIN_H,WA_Title,"Mahjong Deluxe 1.4 beta GCC",WA_SizeGadget,TRUE,WA_MinWidth,640,WA_MinHeight,480,WA_MaxWidth,0xffffUL,WA_MaxHeight,0xffffUL,WA_SizeBBottom,TRUE,WA_SimpleRefresh,TRUE,WA_DragBar,TRUE,WA_DepthGadget,TRUE,WA_CloseGadget,TRUE,WA_Activate,TRUE,WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_VANILLAKEY|IDCMP_INTUITICKS|IDCMP_REFRESHWINDOW|IDCMP_NEWSIZE,TAG_END);
    if(!win) { Log("Resizable window failed; trying fixed window...");
        win=OpenWindowTags(NULL,WA_Left,20,WA_Top,10,WA_Width,WIN_W,WA_Height,WIN_H,WA_Title,"Mahjong 1.4 beta GCC fallback",WA_SizeGadget,FALSE,WA_DragBar,TRUE,WA_DepthGadget,TRUE,WA_CloseGadget,TRUE,WA_Activate,TRUE,WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_VANILLAKEY|IDCMP_INTUITICKS|IDCMP_REFRESHWINDOW,TAG_END); }
    if(!win&&(win=OpenAga(&own_screen))!=NULL)aga=1;
    if(!win) { Log("ERROR both window attempts failed"); if(CyberGfxBase)CloseLibrary(CyberGfxBase); CloseLibrary((struct Library *)GfxBase); CloseLibrary((struct Library *)IntuitionBase); LogClose(); return 12; }
    if(pref_full&&!aga){struct Window *nw;struct Screen *scr;restore_x=win->LeftEdge;restore_y=win->TopEdge;restore_w=win->Width;restore_h=win->Height;
    nw=OpenFull(win->WScreen,&scr);
    if(nw){CloseWindow(win);win=nw;own_screen=scr;maximized=1;}else Log("Saved fullscreen unavailable; using window");}
    if(!aga&&!RtgWindow(win)){                 /* no graphics card display: AGA screen, else the plain window */
        struct Screen *scr; struct Window *nw=OpenAga(&scr);
        if(nw){CloseWindow(win);if(own_screen)CloseScreen(own_screen);win=nw;own_screen=scr;aga=1;}
    }
    if(aga)maximized=1;
    Logf("Window OK: %ld x %ld; screen %ld x %ld\n",(long)win->Width,(long)win->Height,(long)win->WScreen->Width,(long)win->WScreen->Height);
    if(aga)title_early=AgaTitle(win);
    AttachDisplay(win);
    Log("Scaling background..."); Layout(win);
    if(scaled||rgbscaled) Log("Scaling OK"); else Log("WARNING: background allocation failed");
    Log("Drawing title..."); DrawTitle(win); Log("Title OK; starting sound"); SoundInit(); Logf("Sound: %s\n",SoundState());
    Logf("Chip RAM free %lu, largest %lu\n",AvailMem(MEMF_CHIP),AvailMem(MEMF_CHIP|MEMF_LARGEST));
    Logf("Fast RAM free %lu, largest %lu\n",AvailMem(MEMF_FAST),AvailMem(MEMF_FAST|MEMF_LARGEST));
    Log("Entering event loop");
    while(running) {
        Wait(1L<<win->UserPort->mp_SigBit);
        while((msg=(struct IntuiMessage *)GetMsg(win->UserPort))!=NULL) {
            ULONG cls=msg->Class; UWORD code=msg->Code;
            WORD mx=msg->MouseX,my=msg->MouseY;
            ReplyMsg((struct Message *)msg);
            if(splash&&(cls==IDCMP_VANILLAKEY||(cls==IDCMP_MOUSEBUTTONS&&code==SELECTDOWN))){splash=0;if(aga)AgaPalette(win,background+1);SoundPlay(SND_BUTTON);DrawTitle(win);continue;}
            if(cls==IDCMP_MOUSEBUTTONS && code==SELECTDOWN && !screen_mode && sw>0 && sh>0){code=MenuHit((long)(mx-ox)*760/sw,(long)(my-oy)*560/sh); if(code){cls=IDCMP_VANILLAKEY;if(code!='k')SoundPlay(SND_BUTTON);}}
            if(cls==IDCMP_MOUSEBUTTONS && code==SELECTDOWN && screen_mode && my>=sy(14)&&my<sy(50)){
                int bi,bx,bw;for(bi=0;bi<HUD_BUTTONS;bi++){HudButton(bi,&bx,&bw);if(mx>=sx(bx)&&mx<sx(bx+bw)){code=bi==0?'h':bi==1?'u':bi==2?'s':27;cls=IDCMP_VANILLAKEY;if(bi!=2)SoundPlay(SND_BUTTON);break;}}
            }
            if(cls==IDCMP_CLOSEWINDOW) { running=FALSE; break; }
            else if(cls==IDCMP_NEWSIZE) { if(maximized)Log("Fullscreen IDCMP_NEWSIZE"); Layout(win); if(screen_mode) DrawBoard(win); else DrawTitle(win); }
            else if(cls==IDCMP_REFRESHWINDOW) { if(maximized)Log("Fullscreen IDCMP_REFRESHWINDOW"); BeginRefresh(win); last_menu=-1; if(screen_mode) DrawBoard(win); else DrawTitle(win); EndRefresh(win,TRUE); }
            else if(cls==IDCMP_INTUITICKS && screen_mode && timed && !finished && !expired) { ULONG now,us,left,limit=TimeLimit(); CurrentTime(&now,&us); left=now-started>=limit?0:limit-(now-started); if(left!=elapsed){elapsed=left; if(!left){expired=1; no_moves=0; CountEnd(0); SoundPlay(SND_UNMATCH); DrawBoard(win);} DrawClock(win);} }
            else if(cls==IDCMP_VANILLAKEY) {
                if(!screen_mode&&menu_page==7){
                    if(code==139||code==27||code=='q'||code=='Q'){menu_page=0;DrawTitle(win);continue;}
                    if(code==137||code==138||code=='n'||code=='N'||code=='r'||code=='R'||code==13){
                        int next=(code==137||code=='n'||code=='N'||code==13);
                        if(next&&current_level>=LEVEL_COUNT)continue;
                        if(next)current_level++;
                        Logf("Completion action: level %d next %d\n",current_level,next);
                        EnterBoard(win,0);continue;
                    }
                    if(code!='f'&&code!='F'&&code!=1)continue;
                }
                if(!screen_mode&&code>=128&&code<=136){if(code==135){running=FALSE;break;}if(code==128){EnterBoard(win,0);continue;}if(code==136)menu_page=1;else if(code==134)menu_page=menu_page==1?2:menu_page==9?3:0;else menu_page=code-127;DrawTitle(win);continue;}
                if(!screen_mode&&menu_page==0&&(code==13||code==MENU_CONTINUE)){EnterBoard(win,resume_level!=0);continue;}
                if(!screen_mode&&code==MENU_LEVELS){ChooseCurrent();menu_page=8;DrawTitle(win);continue;}
                if(!screen_mode&&menu_page==3&&code==MENU_STATS){menu_page=9;DrawTitle(win);continue;}
                if(!screen_mode&&code==MENU_LANGUAGE){german=!german;SavePrefs(win);DrawTitle(win);continue;}
                if(!screen_mode&&menu_page==8){
                    int l;
                    if(code>=CHOOSE_CELL&&code<CHOOSE_CELL+CHOOSE_CELLS){if((l=ChooseLevel(code-CHOOSE_CELL))){current_level=l;EnterBoard(win,0);}continue;}
                    if(code>='1'&&code<='3')code+=CHOOSE_GROUP-'1';
                    if(code>=CHOOSE_GROUP&&code<CHOOSE_GROUP+3){if(timed){choose_group=code-CHOOSE_GROUP;choose_page=0;}else choose_page=(group_first[code-CHOOSE_GROUP]-1)/CHOOSE_CELLS;DrawTitle(win);continue;}
                    if(code==CHOOSE_PREV||code=='l'||code=='L'||code==CHOOSE_NEXT||code=='r'||code=='R'){ChooseTurn(code==CHOOSE_NEXT||code=='r'||code=='R'?1:-1);DrawTitle(win);continue;}
                    if(!code||!strchr("fFmMjJkKqQ\033\001",code))continue;
                }
                if(screen_mode&&(code=='m'||code=='M'))code='j'; /* in the menu M is the screen mode */
                if(code=='j'||code=='J'||code=='k'||code=='K'){
                    int music=code=='j'||code=='J';
                    if(music)music_on=!music_on;else sound_on=!sound_on;
                    if(music?music_on:sound_on){if(!SoundInit())Logf("Sound: %s\n",SoundState());}
                    if(music)SoundMusic();else SoundPlay(SND_BUTTON);
                    SavePrefs(win);
                    if(!screen_mode)DrawTitleMode(win,0);
                    continue;
                }
                if(code==1){win=ToggleAga(win);if(screen_mode)DrawBoard(win);else DrawTitle(win);break;} /* Ctrl-A */
                if((code=='b'||code=='B')&&(screen_mode||menu_page==2)){
                    if(!SwitchBackground())continue;
                    if(aga)AgaPalette(win,background+1);
                    SavePrefs(win);
                    if(screen_mode)DrawBoard(win);
                    else if(aga)DrawTitle(win);
                    else{BackgroundAroundMenu(win);DrawTitleMode(win,0);}
                    continue;
                }
                if(screen_mode&&(code=='d'||code=='D')){
                    shadows=!shadows;SavePrefs(win);
                    DrawBoard(win);
                    continue;
                }
                if(code=='f'||code=='F'){
                    struct Window *nw; struct Screen *scr=NULL;
                    if(aga){win=ToggleAga(win);if(screen_mode)DrawBoard(win);else DrawTitle(win);break;}
                    if(!maximized){restore_x=win->LeftEdge;restore_y=win->TopEdge;restore_w=win->Width;restore_h=win->Height;nw=OpenFull(win->WScreen,&scr);}
                    else nw=OpenNormal(restore_x,restore_y,restore_w,restore_h);
                    if(nw){Log("Fullscreen window switch OK");win=SwitchWindow(win,nw,scr,0);maximized=!maximized;Layout(win);SavePrefs(win);if(screen_mode)DrawBoard(win);else DrawTitle(win);break;}else Log("ERROR: fullscreen window switch failed");
                } else if((code=='m'||code=='M')&&!screen_mode) {
                    if(ChooseMode(win)){
                        if(maximized){
                            struct Screen *scr=NULL; struct Window *nw=OpenFull(own_screen?NULL:win->WScreen,&scr);
                            if(nw&&aga&&!RtgWindow(nw)){CloseWindow(nw);if(scr)CloseScreen(scr);nw=NULL;}
                            if(nw){win=SwitchWindow(win,nw,scr,0);aga_forced=0;Layout(win);}else Log("ERROR: screen mode switch failed");
                        }
                        SavePrefs(win);DrawTitle(win);break;
                    }
                } else if(code=='q'||code=='Q'||code==27) {
                    if(screen_mode) { LogClicks(); SaveGame(); screen_mode=0; menu_page=0; DrawTitle(win); }
                    else { menu_page=menu_page==1?2:menu_page==9?3:menu_page?0:6; DrawTitle(win); }
                } else if(!screen_mode) {
                    if(code=='g'||code=='G'){SwitchAtlas();} else if(code=='a') timed=0; else if(code=='b') timed=1; else if(code=='t'||code=='T') timed=!timed;
                    if(!screen_mode) { SavePrefs(win); DrawTitleMode(win,0); }
                } else {
                    if((code=='h'||code=='H') && !expired && !finished) {
                        int a,b,os=selected,oa=hint_a,ob=hint_b;
                        selected=-1; hint_a=hint_b=-1;
                        if(MahjongFindHint(tiles,&a,&b)) { hint_a=a;hint_b=b; game_aided=1; if(timed) score=score>25?score-25:0; }
                        else CheckMoves();
                        if(!DirtyBoard(win,os,oa,ob,-1))DrawBoard(win);
                    } else if(code=='s'||code=='S') { ShuffleBoard(win); } else if(code=='r'||code=='R') { StartLevel(1); DrawBoard(win); }
                    else if((code=='u'||code=='U') && undo_count && !expired && !finished) { hint_a=hint_b=-1; --undo_count; tiles[ua[undo_count]].removed=tiles[ub[undo_count]].removed=0; selected=-1; if(timed) score=score>125?score-125:0;SoundPlay(SND_PICK); CheckMoves(); DrawBoard(win); }
                    else if(code=='n'||code=='N') {
                        if(MahjongRemaining(tiles)==0 && current_level<LEVEL_COUNT) {
                            current_level++; StartLevel(0); DrawBoard(win);
                        }
                    }
                }
            } else if(cls==IDCMP_MOUSEBUTTONS && code==SELECTDOWN && screen_mode && !expired && !finished) {
                ULONG click_s,click_u; int hit;
                CurrentTime(&click_s,&click_u);
                hit=HitTile(mx,my);
                int oldsel=selected,olda=hint_a,oldb=hint_b;
                if(no_moves){
                    if(!(timed&&shuffles>=5) && mx>=sx(230)&&mx<sx(530)&&my>=sy(285)&&my<sy(330))ShuffleBoard(win);

                    continue;
                }

                if(hit>=0 && !MahjongIsFree(tiles,hit))SoundPlay(SND_UNMATCH);
                if(hit>=0 && MahjongIsFree(tiles,hit)) {
                    if(selected<0) {selected=hit;SoundPlay(SND_PICK);}
                    else if(selected==hit) {selected=-1;SoundPlay(SND_PICK);}
                    else if(MahjongRemove(tiles,selected,hit)) {
                        if((hint_a>=0 && tiles[hint_a].removed) || (hint_b>=0 && tiles[hint_b].removed)) hint_a=hint_b=-1;
                        ua[undo_count]=selected; ub[undo_count++]=hit; selected=-1; if(timed) score+=100;
                        CountGame();
                        SoundPlay(MahjongRemaining(tiles)?SND_MATCH:SND_WIN);
                        if(MahjongRemaining(tiles)==0) { finished=1; CountEnd(1); if(timed) {score+=elapsed; if(score>best[current_level-1])best[current_level-1]=score;} solved[current_level-1]=1; if(game_saved||resume_level)DeleteGame(); SavePrefs(win); LogClicks(); Logf("Level complete: %d score %lu\n",current_level,score); screen_mode=0;menu_page=7;last_menu=-1;DrawTitle(win);continue; }
                        else CheckMoves();
                    } else {
                        selected=hit;SoundPlay(SND_UNMATCH);
                    }
                    if(no_moves || !DirtyBoard(win,oldsel,olda,oldb,hit))DrawBoard(win);
                    {ULONG n=Since(click_s,click_u);click_count++;click_us+=n;if(n>click_max)click_max=n;}
                }
            }
        }
    }
    LogClicks(); Log("Exit: save preferences"); if(screen_mode)SaveGame(); SavePrefs(win);
    Log("Exit: stop sound"); SoundExit();
    WaitBlit();
    Log("Exit: release pens");
    FreePens(win);
    Log("Exit: close window"); CloseWindow(win); win=NULL;
    if(own_screen){Log("Exit: close screen");CloseScreen(own_screen);own_screen=NULL;}
    WaitBlit();
    AgaFree();
    Log("Exit: free frame"); FreeFrame(); FreeMenuCache();
    Log("Exit: free indexed background"); if(scaled){FreeMem(scaled,scaled_size);scaled=NULL;}
    Log("Exit: free scaled RGB"); FreeScaledRGB();
    Log("Exit: free original RGB"); if(rgb){FreeMem(rgb,BACKGROUND_SIZE);rgb=NULL;}
    Log("Exit: free atlases"); FreeAtlases();
    Log("Exit: close CyberGraphX"); if(CyberGfxBase){CloseLibrary(CyberGfxBase);CyberGfxBase=NULL;}
    Log("Exit: close system libraries");
    CloseLibrary((struct Library *)GfxBase);
    CloseLibrary((struct Library *)IntuitionBase);
    Log("Exit: main complete"); LogClose();
    return 0;
}
