/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MAHJONG_H
#define MAHJONG_H

#define TILE_COUNT 200
#define LEVEL_COUNT 200
#define LEVELS_PER_DIFFICULTY 70

#define BOARD_W 16
#define BOARD_H 12
#define MAX_LAYERS 4

typedef struct Tile {
    int id;
    int type;
    int x, y;
    int layer;
    int removed;
} Tile;

typedef struct LevelInfo {
    int number;       /* 1..200 */
    int difficulty;   /* 0 easy, 1 medium, 2 hard */
    unsigned long seed;
} LevelInfo;

void MahjongGetLevelInfo(int level, LevelInfo *info);
int MahjongInitLevel(Tile tiles[TILE_COUNT], int level);
/* A level with its tiles dealt by seed; the same seed gives the same board, which can always be
 * solved. Seed 0 is the board of MahjongInitLevel. */
int MahjongDeal(Tile tiles[TILE_COUNT], int level, unsigned long seed);
/* All tiles in their places, without faces. */
int MahjongLayout(Tile tiles[TILE_COUNT], int level);
int MahjongIsFree(const Tile tiles[TILE_COUNT], int idx);
int MahjongMatch(const Tile tiles[TILE_COUNT], int a, int b);
int MahjongRemove(Tile tiles[TILE_COUNT], int a, int b);
int MahjongFindHint(const Tile tiles[TILE_COUNT], int *a, int *b);
int MahjongRemaining(const Tile tiles[TILE_COUNT]);
int MahjongValidateLevel(const Tile tiles[TILE_COUNT]);
int MahjongGetSolutionPair(const Tile tiles[TILE_COUNT], int step, int *a, int *b);

/* Positions x, y, layer of a level; returns the number of tiles. */
int MahjongGeometry(int level, const unsigned char (**xyz)[3]);
int MahjongShuffle(Tile tiles[TILE_COUNT], unsigned long seed);

#endif
