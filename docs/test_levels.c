/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include "mahjong.h"
int main(void){Tile t[TILE_COUNT];int l,n=0;for(l=1;l<=LEVEL_COUNT;l++){if(!MahjongInitLevel(t,l)||!MahjongValidateLevel(t))printf("FAIL %d\n",l);else n++;}printf("%d/%d passed\n",n,LEVEL_COUNT);return n!=LEVEL_COUNT;}
