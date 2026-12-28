/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mahjong.h"
#include "levels.h"
#include <stdlib.h>

/*
 * Mahjong Deluxe 0.3 level engine.
 *
 * Geometry: 96 base tiles (12x8), 36 second layer (6x6),
 * 9 third layer (3x3), and 3 top tiles = 144.
 *
 * This milestone uses a deterministic, reproducible solution ordering.
 * A generated pair order is applied to positions in an order that is
 * checked against the Mahjong freedom rule. If a level layout cannot be
 * peeled completely, the validator rejects it and the generator retries.
 */

static unsigned long next_random(unsigned long *s)
{
    *s = (*s * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return *s;
}

static int covered(const Tile tiles[TILE_COUNT], int idx)
{
    int i;
    for (i=0;i<TILE_COUNT;i++) {
        if (i==idx || tiles[i].removed) continue;
        if (tiles[i].layer > tiles[idx].layer &&
            abs(tiles[i].x-tiles[idx].x)<2 && abs(tiles[i].y-tiles[idx].y)<2)
            return 1;
    }
    return 0;
}

static int occupied_side(const Tile tiles[TILE_COUNT], int idx, int side)
{
    int i, tx=tiles[idx].x + 2*side;
    for (i=0;i<TILE_COUNT;i++) {
        if (i==idx || tiles[i].removed) continue;
        if (tiles[i].layer==tiles[idx].layer &&
            tiles[i].x==tx && abs(tiles[i].y-tiles[idx].y)<2)
            return 1;
    }
    return 0;
}

int MahjongIsFree(const Tile tiles[TILE_COUNT], int idx)
{
    if (idx<0 || idx>=TILE_COUNT || tiles[idx].removed) return 0;
    if (covered(tiles,idx)) return 0;
    if (!occupied_side(tiles,idx,-1) || !occupied_side(tiles,idx,1))
        return 1;
    return 0;
}

int MahjongMatch(const Tile tiles[TILE_COUNT], int a, int b)
{
    if (a<0 || b<0 || a>=TILE_COUNT || b>=TILE_COUNT || a==b)
        return 0;
    if (tiles[a].removed || tiles[b].removed) return 0;
    return tiles[a].type == tiles[b].type;
}

int MahjongRemove(Tile tiles[TILE_COUNT], int a, int b)
{
    if (!MahjongMatch(tiles,a,b)) return 0;
    if (!MahjongIsFree(tiles,a) || !MahjongIsFree(tiles,b)) return 0;
    tiles[a].removed=1;
    tiles[b].removed=1;
    return 1;
}

int MahjongFindHint(const Tile tiles[TILE_COUNT], int *a, int *b)
{
    int i,j;
    if (!a || !b) return 0;
    for (i=0;i<TILE_COUNT;i++) {
        if (!MahjongIsFree(tiles,i)) continue;
        for (j=i+1;j<TILE_COUNT;j++) {
            if (MahjongIsFree(tiles,j) && MahjongMatch(tiles,i,j)) {
                *a=i; *b=j; return 1;
            }
        }
    }
    return 0;
}

int MahjongRemaining(const Tile tiles[TILE_COUNT])
{
    int i,n=0;
    for (i=0;i<TILE_COUNT;i++) if (!tiles[i].removed) n++;
    return n;
}

void MahjongGetLevelInfo(int level, LevelInfo *info)
{
    if (!info) return;
    if (level<1) level=1;
    if (level>LEVEL_COUNT) level=LEVEL_COUNT;
    info->number=level;
    info->difficulty=level<=71?0:level<=141?1:2;
    info->seed=0x4D4A0000UL + (unsigned long)level*7919UL;
}

int MahjongGeometry(int level, const unsigned char (**xyz)[3])
{
    *xyz=original_xyz[level-1];
    return original_count[level-1];
}

/* Place the 144 tiles in a compact four-level turtle-like formation. */
static void make_geometry(Tile tiles[TILE_COUNT], int level)
{
 int i,n=original_count[level-1];
 for(i=0;i<TILE_COUNT;i++) { tiles[i].id=i; tiles[i].type=0; tiles[i].removed=i>=n; tiles[i].x=original_xyz[level-1][i][0]; tiles[i].y=original_xyz[level-1][i][1]; tiles[i].layer=original_xyz[level-1][i][2]; }
}

/*
 * Produce a peel order. At each step select two currently free locations.
 * Their faces are assigned identically. The pair is then removed in the
 * temporary board, so the resulting face assignment has a known solution.
 */
static int create_solution_types(Tile tiles[TILE_COUNT], unsigned long seed)
{
    Tile work[TILE_COUNT];
    int order[TILE_COUNT], used[TILE_COUNT];
    int remaining=MahjongRemaining(tiles), step=0, i,j,a,b;
    unsigned long rnd=seed;
    for (i=0;i<TILE_COUNT;i++) { work[i]=tiles[i]; used[i]=0; }
    while (remaining>0) {
        int free_list[TILE_COUNT], count=0;
        for (i=0;i<TILE_COUNT;i++)
            if (!used[i] && MahjongIsFree(work,i)) free_list[count++]=i;
        if (count<2) return 0;
        /* Deterministically vary which currently-free pair is peeled. */
        a=(int)(next_random(&rnd)%(unsigned long)count);
        b=(int)(next_random(&rnd)%(unsigned long)(count-1));
        if (b>=a) b++;
        i=free_list[a]; j=free_list[b];
        order[step++]=i; order[step++]=j;
        used[i]=used[j]=1;
        work[i].removed=1; work[j].removed=1;
        remaining-=2;
    }
    /* Pair numbers are assigned in solution order, with level-dependent
       permutation over the 36 standard face identifiers. */
    for (i=0;i<step;i+=2) {
        /* Shared face IDs match the 34 atlas entries. */
        int face=(i/2)%34;
        tiles[order[i]].type=face;
        tiles[order[i+1]].type=face;
    }
    return 1;
}

int MahjongInitLevel(Tile tiles[TILE_COUNT], int level)
{
    LevelInfo info;
    int attempt;
    MahjongGetLevelInfo(level,&info);
    make_geometry(tiles,info.number);
    for (attempt=0;attempt<2048;attempt++) {
        int i;
        for (i=0;i<TILE_COUNT;i++) tiles[i].removed=i>=original_count[info.number-1];
        if (create_solution_types(tiles,info.seed+(unsigned long)attempt*104729UL) && MahjongValidateLevel(tiles))
            return 1;
    }
    return 0;
}

/* Reconstruct the intended removal path from deterministic generation. */
int MahjongGetSolutionPair(const Tile tiles[TILE_COUNT], int step, int *a, int *b)
{
    int level=1, i;
    unsigned long seed;
    Tile generated[TILE_COUNT];
    /* Infer level from face pattern is not reliable; reserved for next UI milestone. */
    (void)tiles; (void)step; (void)a; (void)b; (void)i; (void)seed; (void)generated; (void)level;
    return 0;
}

/* Validation: every pair must be removable in a complete simulated play.
   Since type pairs are assigned in the generated peel sequence, a matching
   pair must be available at every stage. */
int MahjongValidateLevel(const Tile tiles[TILE_COUNT])
{
    Tile work[TILE_COUNT];
    int i,steps=0,a,b;
    for (i=0;i<TILE_COUNT;i++) work[i]=tiles[i];
    while (MahjongRemaining(work)>0 && steps<TILE_COUNT/2) {
        if (!MahjongFindHint(work,&a,&b)) return 0;
        if (!MahjongRemove(work,a,b)) return 0;
        steps++;
    }
    return MahjongRemaining(work)==0;
}

/* Preserve geometry, removed tiles and the remaining face multiset. */
int MahjongShuffle(Tile tiles[TILE_COUNT], unsigned long seed)
{
    Tile work[TILE_COUNT];
    int counts[TILE_COUNT/2]={0}, faces[TILE_COUNT/2], order[TILE_COUNT], free_list[TILE_COUNT];
    int i,j,n=0,remaining=0,attempt,k,a,b,c,tmp;
    for(i=0;i<TILE_COUNT;i++) if(!tiles[i].removed){
        if(tiles[i].type<0 || tiles[i].type>=TILE_COUNT/2) return 0;
        counts[tiles[i].type]++; remaining++;
    }
    if(!remaining || remaining%2) return 0;
    for(i=0;i<TILE_COUNT/2;i++){if(counts[i]%2)return 0; for(j=0;j<counts[i]/2;j++)faces[n++]=i;}
    for(attempt=0;attempt<128;attempt++){
        for(i=0;i<TILE_COUNT;i++)work[i]=tiles[i];
        for(k=0;k<remaining;k+=2){
            c=0; for(i=0;i<TILE_COUNT;i++)if(MahjongIsFree(work,i))free_list[c++]=i;
            if(c<2)break;
            a=next_random(&seed)%c; b=next_random(&seed)%(c-1); if(b>=a)b++;
            order[k]=free_list[a]; order[k+1]=free_list[b];
            work[order[k]].removed=work[order[k+1]].removed=1;
        }
        if(k!=remaining)continue;
        for(i=n-1;i>0;i--){j=next_random(&seed)%(i+1);tmp=faces[i];faces[i]=faces[j];faces[j]=tmp;}
        for(i=0;i<TILE_COUNT;i++)work[i]=tiles[i];
        for(i=0;i<n;i++)work[order[2*i]].type=work[order[2*i+1]].type=faces[i];
        if(!MahjongValidateLevel(work))continue;
        for(i=0;i<TILE_COUNT;i++)tiles[i]=work[i];
        return 1;
    }
    return 0;
}
