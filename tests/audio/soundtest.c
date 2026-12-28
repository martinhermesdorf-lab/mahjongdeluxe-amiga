/* SPDX-License-Identifier: GPL-3.0-or-later
 * Plays music, all effects, pause and resume; prints the memory balance. */
#include <proto/exec.h>
#include <proto/dos.h>
#include <exec/memory.h>
#include <stdio.h>
#include "../../src/sound.h"
int main(void){
 int i; ULONG c0=AvailMem(MEMF_CHIP),a0; a0=AvailMem(0);
 printf("init %d: ",SoundInit());printf("%s\nchip used %lu\n",SoundState(),c0-AvailMem(MEMF_CHIP));fflush(stdout);
 Delay(300);
 for(i=0;i<SND_COUNT;i++){SoundPlay(i);Delay(i==SND_WIN?175:125);}
 music_on=0;SoundMusic();Delay(100);
 for(i=0;i<SND_COUNT;i++){SoundPlay(i);Delay(i==SND_WIN?175:125);}
 sound_on=0;SoundPlay(SND_WIN);Delay(50);sound_on=1;
 music_on=1;SoundMusic();Delay(150);
 SoundPlay(SND_MATCH);Delay(10);SoundPlay(SND_PICK);Delay(10);SoundPlay(SND_PICK);Delay(100);
 SoundExit();
 printf("again %d: ",SoundInit());printf("%s\n",SoundState());Delay(50);SoundExit();
 printf("chip lost %ld, all lost %ld\nDONE\n",(long)(c0-AvailMem(MEMF_CHIP)),(long)(a0-AvailMem(0)));
 return 0;
}
