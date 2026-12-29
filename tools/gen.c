// Level generator (runs on a PC). Prints the C rows for one block of levels.
// Usage: gen <block>. Blocks 0-9 are levels 1-30 of each group, 10-14 are levels 31-60.
#include "../source/make.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int n, score; char reg[MAXC + 1], sol[MAXN + 1]; } Lv;
static int cmp(const void *a, const void *b) { return ((const Lv *)a)->score - ((const Lv *)b)->score; }

int main(int argc, char **argv) {
	// size, count and required techniques. hard = use only the harder half of the pool.
	static const struct { int tier, n, cnt, max, need, needCnt, hard; } plan[] = {
		{0, 5, 15, T_LINE, T_SINGLE, 1, 0}, {0, 6, 15, T_LINE, T_LINE, 1, 0},
		{1, 6, 12, T_SQUEEZE, T_SQUEEZE, 1, 0}, {1, 7, 18, T_SQUEEZE, T_SQUEEZE, 1, 0},
		{2, 7, 12, T_SQUEEZE, T_SQUEEZE, 3, 0}, {2, 8, 18, T_PAIR, T_SQUEEZE, 3, 0},
		{3, 8, 12, T_PAIR, T_PAIR, 1, 0}, {3, 9, 18, T_PAIR, T_PAIR, 1, 0},
		{4, 9, 12, T_TRIPLE, T_PAIR, 2, 0}, {4, 10, 18, T_TRIPLE, T_TRIPLE, 1, 0},
		{0, 6, 30, T_LINE, T_LINE, 1, 1}, {1, 7, 30, T_SQUEEZE, T_SQUEEZE, 1, 1},
		{2, 8, 30, T_PAIR, T_SQUEEZE, 3, 1}, {3, 9, 30, T_PAIR, T_PAIR, 1, 1},
		{4, 10, 30, T_TRIPLE, T_PAIR, 2, 1},
	};
	unsigned b = argc > 1 ? atoi(argv[1]) : 99;
	if (b >= sizeof plan / sizeof *plan) return 1;
	makeSeed(1000 + b);
	static Lv pool[400];
	int have = 0, want = plan[b].cnt * 4, n = plan[b].n;
	while (have < want) {
		Lv *l = &pool[have];
		if (!makePuzzle(n, l->reg, l->sol)) continue;
		int sz[MAXN] = {0}, ones = 0, used[T_COUNT], got = 0;
		for (int i = 0; i < n * n; i++) sz[l->reg[i] - 'a']++;
		for (int i = 0; i < n; i++) ones += sz[i] == 1;
		if (ones > (plan[b].tier < 2 ? 1 : 0)) continue;
		Puzzle p = { .n = n, .reg = l->reg, .sol = l->sol };
		if (!solveLogic(&p, plan[b].max, used, &l->score)) continue;
		for (int t = plan[b].need; t < T_COUNT; t++) got += used[t];
		if (got < plan[b].needCnt) continue;
		l->n = n; have++;
	}
	qsort(pool, have, sizeof *pool, cmp);
	int from = plan[b].hard ? have / 2 : 0;
	for (int i = 0; i < plan[b].cnt; i++) {
		Lv *l = &pool[from + i * (have - 1 - from) / (plan[b].cnt - 1)];
		printf("\t{%d, %d, %d, \"%s\", \"%s\"},\n", l->n, plan[b].tier, l->score, l->reg, l->sol);
	}
}
