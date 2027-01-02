/* SPDX-License-Identifier: GPL-3.0-or-later
 * Deals every level with many seeds and solves each board: with the first matching pairs, otherwise
 * by playing at random until it works out.
 * cc -O2 -Isrc -o test_deal tests/test_deal.c src/mahjong.c && ./test_deal [SEEDS]
 * Expected: no failures, all boards different. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mahjong.h"
static int play(const Tile *board){
 Tile t[TILE_COUNT]; int a,b,n,pa[2000],pb[2000],open[TILE_COUNT],m,i,left=MahjongRemaining(board);
 memcpy(t,board,sizeof t);
 for(;left;left-=2){
  for(m=i=0;i<TILE_COUNT;i++)if(!t[i].removed&&MahjongIsFree(t,i))open[m++]=i;
  for(n=a=0;a<m;a++)for(b=a+1;b<m;b++)if(t[open[a]].type==t[open[b]].type&&n<2000){pa[n]=open[a];pb[n++]=open[b];}
  if(!n)return 0;
  i=rand()%n;if(!MahjongRemove(t,pa[i],pb[i]))return 0;
 }
 return 1;
}
int main(int argc,char **argv){
 int seeds=argc>1?atoi(argv[1]):20,l,k,i,tries,careful=0,fail=0,same=0,count[34];
 for(l=1;l<=LEVEL_COUNT;l++){
  Tile t[TILE_COUNT],again[TILE_COUNT],last[TILE_COUNT]; memset(last,0,sizeof last);
  for(k=1;k<=seeds;k++){
   unsigned long seed=(k*2654435761UL+l*40503UL)&0x7fffffffUL;
   if(!MahjongDeal(t,l,seed)||!MahjongDeal(again,l,seed)||memcmp(t,again,sizeof t)){printf("level %d seed %lu: not dealt or not repeatable\n",l,seed);fail++;continue;}
   memset(count,0,sizeof count);for(i=0;i<TILE_COUNT;i++)if(!t[i].removed)count[t[i].type]++;
   for(i=0;i<34;i++)if(count[i]&1){printf("level %d seed %lu: odd face\n",l,seed);fail++;}
   if(!memcmp(t,last,sizeof t))same++;
   memcpy(last,t,sizeof t);
   if(MahjongValidateLevel(t))continue;
   careful++;
   for(tries=0;tries<20000&&!play(t);tries++);
   if(tries==20000){printf("level %d seed %lu: no solution found\n",l,seed);fail++;}
  }
 }
 printf("%d boards, %d need care, %d the same twice, %d failures\n",LEVEL_COUNT*seeds,careful,same,fail);return fail!=0||same!=0;
}
