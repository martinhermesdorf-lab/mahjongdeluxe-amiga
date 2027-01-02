/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mahjong.h"
#include "levels.h"
#include <stdlib.h>
#include <string.h>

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

/* The free tiles, kept up to date while tiles are taken away one after the other. Every tile
 * knows the tiles it lies on or touches, so taking it away costs a few steps instead of a
 * comparison of all tiles with all others: on a 68030 that is what makes a new level quick. */
#define GRID_X 36
#define GRID_Y 20
#define GRID_Z 8
#define TOUCHES (TILE_COUNT*(4*(GRID_Z-1)+4))
static unsigned char cover[TILE_COUNT], at_left[TILE_COUNT], at_right[TILE_COUNT], is_free[TILE_COUNT];
static unsigned char touch[TOUCHES], touch_kind[TOUCHES]; /* tile below / tile on its left / on its right */
static short touch_first[TILE_COUNT+1];
static void set_free(int i) { is_free[i]=!cover[i] && (!at_left[i] || !at_right[i]); }

static int free_begin(const Tile tiles[TILE_COUNT])
{
    static unsigned char grid[GRID_Z][GRID_Y][GRID_X]; /* tile number+1 at its corner, 2 and 1 cells margin */
    int i,z,dy,n=0; const unsigned char *p;
    memset(grid,0,sizeof grid);
    memset(cover,0,sizeof cover); memset(at_left,0,sizeof at_left); memset(at_right,0,sizeof at_right); memset(is_free,0,sizeof is_free);
    for (i=0;i<TILE_COUNT;i++) if (!tiles[i].removed) {
        if (tiles[i].x<0 || tiles[i].x>GRID_X-5 || tiles[i].y<0 || tiles[i].y>GRID_Y-3 || tiles[i].layer<0 || tiles[i].layer>=GRID_Z) return 0;
        grid[tiles[i].layer][tiles[i].y+1][tiles[i].x+2]=i+1;
    }
    for (i=0;i<TILE_COUNT;i++) {
        touch_first[i]=n;
        if (tiles[i].removed) continue;
        for (dy=0;dy<3;dy++) {
            p=&grid[tiles[i].layer][tiles[i].y+dy][tiles[i].x+2];
            if (p[-2]) { touch[n]=p[-2]-1; touch_kind[n++]=1; at_right[p[-2]-1]++; }
            if (p[2]) { touch[n]=p[2]-1; touch_kind[n++]=2; at_left[p[2]-1]++; }
            for (z=0;z<tiles[i].layer;z++) {
                p=&grid[z][tiles[i].y+dy][tiles[i].x+2];
                if (p[-1]) { touch[n]=p[-1]-1; touch_kind[n++]=0; cover[p[-1]-1]++; }
                if (p[0]) { touch[n]=p[0]-1; touch_kind[n++]=0; cover[p[0]-1]++; }
                if (p[1]) { touch[n]=p[1]-1; touch_kind[n++]=0; cover[p[1]-1]++; }
            }
        }
    }
    touch_first[TILE_COUNT]=n;
    for (i=0;i<TILE_COUNT;i++) if (!tiles[i].removed) set_free(i);
    return 1;
}

/* Take tile i, which must still be there, away. */
static void free_remove(Tile tiles[TILE_COUNT], int i)
{
    int k,j;
    tiles[i].removed=1; is_free[i]=0;
    for (k=touch_first[i];k<touch_first[i+1];k++) {
        j=touch[k];
        if (touch_kind[k]==0) cover[j]--; else if (touch_kind[k]==1) at_right[j]--; else at_left[j]--;
        if (!tiles[j].removed) set_free(j);
    }
}

/* First free tile that has a free partner, and the first partner after it. */
static int free_pair(const Tile tiles[TILE_COUNT], int *a, int *b)
{
    short first[TILE_COUNT/2]; int i,best=TILE_COUNT,mate=0;
    memset(first,0,sizeof first);
    for (i=0;i<TILE_COUNT;i++) if (is_free[i]) {
        short *f=&first[tiles[i].type];
        if (!*f) *f=i+1;
        else if (*f>0) { if (*f-1<best) { best=*f-1; mate=i; } *f=-1; }
    }
    if (best==TILE_COUNT) return 0;
    *a=best; *b=mate; return 1;
}

int MahjongFindHint(const Tile tiles[TILE_COUNT], int *a, int *b)
{
    if (!a || !b || !free_begin(tiles)) return 0;
    return free_pair(tiles,a,b);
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
    info->difficulty=level<=70?0:level<=140?1:2;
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
static int create_solution_types(Tile tiles[TILE_COUNT], unsigned long seed, int shift, const unsigned char *faces)
{
    Tile work[TILE_COUNT];
    int order[TILE_COUNT];
    int remaining=MahjongRemaining(tiles), step=0, i,j,a,b;
    unsigned long rnd=seed;
    for (i=0;i<TILE_COUNT;i++) work[i]=tiles[i];
    if (!free_begin(work)) return 0;
    while (remaining>0) {
        int free_list[TILE_COUNT], count=0;
        for (i=0;i<TILE_COUNT;i++)
            if (is_free[i]) free_list[count++]=i;
        if (count<2) return 0;
        /* Deterministically vary which currently-free pair is peeled. */
        a=(int)((next_random(&rnd)>>shift)%(unsigned long)count);
        b=(int)((next_random(&rnd)>>shift)%(unsigned long)(count-1));
        if (b>=a) b++;
        i=free_list[a]; j=free_list[b];
        order[step++]=i; order[step++]=j;
        free_remove(work,i); free_remove(work,j);
        remaining-=2;
    }
    /* Pair numbers are assigned in solution order, with level-dependent
       permutation over the 36 standard face identifiers. */
    for (i=0;i<step;i+=2) {
        /* Shared face IDs match the 34 atlas entries. */
        int face=(i/2)%34;
        if (faces) face=faces[face];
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
        if (create_solution_types(tiles,info.seed+(unsigned long)attempt*104729UL,0,NULL) && MahjongValidateLevel(tiles))
            return 1;
    }
    return 0;
}

int MahjongLayout(Tile tiles[TILE_COUNT], int level)
{
    if (level<1 || level>LEVEL_COUNT) return 0;
    make_geometry(tiles,level);
    return 1;
}

/* The tiles are laid in pairs along a way to take them all away, so every board can be solved.
 * Boards that even the first matching pairs solve are preferred, as in the levels of their own;
 * the number of tries is limited, since some layouts need many and a 68030 has to wait. */
#define DEAL_TRIES 24
int MahjongDeal(Tile tiles[TILE_COUNT], int level, unsigned long seed)
{
    unsigned char faces[34], swap;
    unsigned long rnd=seed&0x7fffffffUL;
    int i,j,attempt,built=0;
    if (!seed) return MahjongInitLevel(tiles,level);
    if (!MahjongLayout(tiles,level)) return 0;
    for (i=0;i<34;i++) faces[i]=i;
    for (i=33;i>0;i--) { j=(int)((next_random(&rnd)>>12)%(unsigned long)(i+1)); swap=faces[i]; faces[i]=faces[j]; faces[j]=swap; }
    for (attempt=0;attempt<2048 && (attempt<DEAL_TRIES || !built);attempt++) {
        built=create_solution_types(tiles,next_random(&rnd),12,faces);
        if (built && MahjongValidateLevel(tiles)) break;
    }
    return built;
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
    if (!free_begin(work)) return 0;
    while (steps<TILE_COUNT/2 && free_pair(work,&a,&b)) {
        free_remove(work,a); free_remove(work,b);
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
        if(!free_begin(work))return 0;
        for(k=0;k<remaining;k+=2){
            c=0; for(i=0;i<TILE_COUNT;i++)if(is_free[i])free_list[c++]=i;
            if(c<2)break;
            a=next_random(&seed)%c; b=next_random(&seed)%(c-1); if(b>=a)b++;
            order[k]=free_list[a]; order[k+1]=free_list[b];
            free_remove(work,order[k]); free_remove(work,order[k+1]);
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
