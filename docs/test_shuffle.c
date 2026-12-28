/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mahjong.h"
#include <assert.h>
#include <stdio.h>
int main(void){Tile t[TILE_COUNT],old[TILE_COUNT];int l,i,j,a,b,c[TILE_COUNT/2],d[TILE_COUNT/2],n=0;for(l=1;l<=LEVEL_COUNT;l++){assert(MahjongInitLevel(t,l));for(j=0;j<20 && MahjongRemaining(t)>2;j++){assert(MahjongFindHint(t,&a,&b));assert(MahjongRemove(t,a,b));}for(i=0;i<TILE_COUNT;i++)old[i]=t[i];assert(MahjongShuffle(t,l*12345UL));assert(MahjongValidateLevel(t));for(i=0;i<TILE_COUNT/2;i++)c[i]=d[i]=0;for(i=0;i<TILE_COUNT;i++){assert(t[i].removed==old[i].removed && t[i].x==old[i].x && t[i].y==old[i].y && t[i].layer==old[i].layer);if(!t[i].removed){c[t[i].type]++;d[old[i].type]++;}}for(i=0;i<TILE_COUNT/2;i++)assert(c[i]==d[i]);n++;}printf("%d shuffle tests passed\n",n);return 0;}
