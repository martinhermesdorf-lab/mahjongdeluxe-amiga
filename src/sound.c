/* SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission for the PFPlayer object file: see LICENSE-EXCEPTION.txt.
 * Music and sound effects. Playback by PFPlayer (PaulaFrame) by Foxman (third_party/paulaframe), which reserves
 * the channels with audio.device and the timers with ciab.resource. */
#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <stdio.h>
#include <string.h>
#define __OSCOMPAT
#include "../third_party/paulaframe/paulaframe.h"
#include "sound.h"
#define CUSTOM ((void *)0xdff000)
#define CHIP_RESERVE 65536UL                    /* leave this much Chip RAM to the system */
int sound_on=1,music_on=1;
static int installed;
static const struct { const char *name; UBYTE volume,priority; } files[SND_COUNT]={
 {"pick",60,30},{"unmatch",64,40},{"button",48,30},{"match",64,100},{"win",64,120},{"shuffle",64,60}
};
static PtSfx fx[SND_COUNT];
static UBYTE *module; static ULONG module_size;
static char state[48]="not started";
const char *SoundState(void){return state;}
static ULONG Long(const UBYTE *p){return (ULONG)p[0]<<24|(ULONG)p[1]<<16|(ULONG)p[2]<<8|p[3];}
/* Whole file into the given kind of memory. */
static UBYTE *Load(const char *path,ULONG kind,ULONG *size){
 FILE *f=fopen(path,"rb"); long n; UBYTE *p=NULL;
 if(!f)return NULL;
 if(!fseek(f,0,SEEK_END)&&(n=ftell(f))>0&&n<=400000L&&!fseek(f,0,SEEK_SET)&&(!(kind&MEMF_CHIP)||AvailMem(MEMF_CHIP|MEMF_LARGEST)>(ULONG)n+CHIP_RESERVE)){
  p=AllocMem(n,kind);
  if(p&&fread(p,1,n,f)!=(size_t)n){FreeMem(p,n);p=NULL;}
  *size=n;
 }
 fclose(f);return p;
}
/* 8 bit mono IFF 8SVX, uncompressed; the sample goes to Chip RAM and starts with a zero word. */
static void LoadEffect(int id){
 char path[80]; ULONG size,pos,len=0,rate=0,n; UBYTE *file,*body=NULL,*chip;
 sprintf(path,"PROGDIR:assets/%s.8svx",files[id].name);
 if(!(file=Load(path,MEMF_PUBLIC,&size)))return;
 if(size>12&&!memcmp(file,"FORM",4)&&!memcmp(file+8,"8SVX",4))for(pos=12;pos+8<=size;pos+=8+n+(n&1)){
  n=Long(file+pos+4);if(n>size-pos-8)break;
  if(!memcmp(file+pos,"VHDR",4)&&n>=20&&!file[pos+8+15])rate=(ULONG)file[pos+20]<<8|file[pos+21];
  if(!memcmp(file+pos,"BODY",4)){body=file+pos+8;len=n&~1UL;}
 }
 if(body&&len>=4&&len<=131070UL&&rate>=4000&&rate<=28000&&AvailMem(MEMF_CHIP|MEMF_LARGEST)>len+CHIP_RESERVE&&(chip=AllocMem(len,MEMF_CHIP))){
  CopyMem(body,chip,len);chip[0]=chip[1]=0;
  fx[id].ptr=chip;fx[id].len=len/2;fx[id].period=3546895UL/rate;fx[id].volume=files[id].volume;fx[id].channel=-1;fx[id].priority=files[id].priority;
 }
 FreeMem(file,size);
}
int SoundInit(void){
 int i,n=0;
 if(installed)return 1;
 if(!mt_install()){sprintf(state,"audio hardware in use (code %d)",(int)pf_oserr);return 0;}
 installed=1;
 for(i=0;i<SND_COUNT;i++){LoadEffect(i);if(fx[i].ptr)n++;}
 module=Load("PROGDIR:assets/music.mod",MEMF_CHIP,&module_size);
 if(module&&(module_size<1084||memcmp(module+1080,"M.K.",4))){FreeMem(module,module_size);module=NULL;}
 if(module)mt_init(CUSTOM,module,NULL,0);
 mt_musicmask(CUSTOM,3);                        /* effects never interrupt the melody and the zither */
 pf_duck(40,100);                               /* music steps back for the bells */
 SoundMusic();
 sprintf(state,"%d effects, music %s",n,module?"OK":"unavailable");
 return 1;
}
void SoundMusic(void){
 if(!installed||!module)return;
 mt_channelmask(CUSTOM,music_on?15:0);
 mt_Enable=music_on?1:0;
}
void SoundPlay(int id){
 if(installed&&sound_on&&id>=0&&id<SND_COUNT&&fx[id].ptr)pf_playfx(CUSTOM,&fx[id]);
}
void SoundExit(void){
 int i;
 if(installed){mt_Enable=0;mt_end(CUSTOM);mt_remove();installed=0;}
 for(i=0;i<SND_COUNT;i++)if(fx[i].ptr){FreeMem(fx[i].ptr,(ULONG)fx[i].len*2);fx[i].ptr=NULL;}
 if(module){FreeMem(module,module_size);module=NULL;}
}
