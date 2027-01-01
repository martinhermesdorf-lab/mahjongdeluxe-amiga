/* SPDX-License-Identifier: GPL-3.0-or-later
 * Prints a checksum of all levels, hints and shuffles. It must not change when the engine is made
 * faster: players know the levels, and saved games depend on the shuffles.
 * cc -Isrc -o test_engine tests/test_engine.c src/mahjong.c && ./test_engine
 * Expected: 200 levels, sum 237f3424 (levels of version 1.2; 1.0 and 1.1 had 201 levels, sum 1fcdaf44). */
#include <stdio.h>
#include "mahjong.h"
static unsigned long sum=5381;
static void add(long v){sum=(sum*33^(unsigned long)v)&0xffffffffUL;}
static void board(const Tile *t){int i;for(i=0;i<TILE_COUNT;i++){add(t[i].type);add(t[i].removed);add(MahjongIsFree(t,i));}}
int main(void){
 Tile t[TILE_COUNT]; int l,s,a,b,ok;
 for(l=1;l<=LEVEL_COUNT;l++){
  add(MahjongInitLevel(t,l));board(t);
  for(s=0;MahjongRemaining(t)>0;s++){
   if(s%9==4){ok=MahjongShuffle(t,l*12345UL+s);add(ok);board(t);}
   ok=MahjongFindHint(t,&a,&b);add(ok);if(!ok)break;
   add(a);add(b);add(MahjongRemove(t,a,b));
  }
  /* wasteful play: matching tiles from the other end, until nothing goes any more */
  MahjongInitLevel(t,l);
  for(ok=1;ok;){ok=0;for(a=TILE_COUNT-1;a>0&&!ok;a--)for(b=a-1;b>=0&&!ok;b--)if(MahjongRemove(t,a,b))ok=1;add(MahjongFindHint(t,&a,&b));}
  add(MahjongValidateLevel(t));add(MahjongShuffle(t,l*777UL));board(t);
 }
 printf("%d levels, sum %08lx\n",LEVEL_COUNT,sum);return 0;
}
