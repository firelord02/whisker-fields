// Puzzle maker, shared by the endless mode and the level generator.
#include "make.h"
#include <stdlib.h>
#include <string.h>

#ifndef TRIES
#define TRIES 28 // measured: the fastest cutoff for 10x10
#endif

static uint64_t rs = 0x9E3779B97F4A7C15ull;
void makeSeed(uint64_t seed) { rs = seed * 0x9E3779B97F4A7C15ull ^ 0xD1B54A32D192ED03ull; if (!rs) rs = 1; for (int i = 0; i < 8; i++) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; } }
static uint32_t rnd(uint32_t m) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (rs >> 16) % m; }

static bool placeSol(int n, int r, int cols, int *sol) {
	if (r == n) return true;
	int o[MAXN];
	for (int i = 0; i < n; i++) o[i] = i;
	for (int i = n - 1; i > 0; i--) { int j = rnd(i + 1), t = o[i]; o[i] = o[j]; o[j] = t; }
	for (int i = 0; i < n; i++) {
		int c = o[i];
		if ((cols >> c & 1) || (r && abs(c - sol[r - 1]) <= 1)) continue;
		sol[r] = c;
		if (placeSol(n, r + 1, cols | 1 << c, sol)) return true;
	}
	return false;
}
static int nbrs(int n, int c, int *o) {
	int k = 0, r = c / n, x = c % n;
	if (r) o[k++] = c - n;
	if (r < n - 1) o[k++] = c + n;
	if (x) o[k++] = c - 1;
	if (x < n - 1) o[k++] = c + 1;
	return k;
}
static int minSize = 1; // regions never shrink below this
static bool connectedWithout(int n, const char *reg, int skip) {
	int N = n * n, start = -1, total = 0;
	for (int i = 0; i < N; i++) if (i != skip && reg[i] == reg[skip]) { start = i; total++; }
	if (total < minSize) return false;
	bool seen[MAXC] = {0};
	int q[MAXC], h = 0, t = 0, o[4];
	q[t++] = start; seen[start] = true;
	while (h < t) {
		int c = q[h++], k = nbrs(n, c, o);
		for (int i = 0; i < k; i++)
			if (o[i] != skip && !seen[o[i]] && reg[o[i]] == reg[skip]) { seen[o[i]] = true; q[t++] = o[i]; }
	}
	return t == total;
}

// Looks for a solution other than sol, trying columns in a random order.
typedef struct { int n, start; const int *sol; uint8_t reg[MAXN][MAXN]; uint16_t due[MAXN]; int cur[MAXN]; } Finder;
static bool findOther(Finder *f, int r, int cols, int regs, bool same) {
	if (r == f->n) return !same;
	for (int k = 0, c = f->start; k < f->n; k++, c = c + 1 == f->n ? 0 : c + 1) {
		int used = regs | 1 << f->reg[r][c];
		if ((cols >> c & 1) || used == regs || (r && abs(c - f->cur[r - 1]) <= 1)) continue;
		if (f->due[r] & ~used) continue; // a region with no rows left would stay empty
		f->cur[r] = c;
		if (findOther(f, r + 1, cols | 1 << c, used, same && c == f->sol[r])) return true;
	}
	return false;
}

bool makePuzzle(int n, char *reg, char *sols) {
	int N = n * n, sol[MAXN], o[4], wt[MAXN];
	placeSol(n, 0, 0, sol);
	memset(reg, 0, MAXC + 1);
	for (int i = 0; i < n; i++) { sols[i] = '0' + sol[i]; reg[i * n + sol[i]] = 'a' + i; wt[i] = 1 + rnd(6); }
	sols[n] = 0;
	int left = N - n;
	if (minSize > 1) for (int i = 0; i < n; i++) {
		int k = nbrs(n, i * n + sol[i], o), s = rnd(k), j = 0;
		while (j < k && reg[o[(s + j) % k]]) j++;
		if (j == k) return false;
		reg[o[(s + j) % k]] = 'a' + i; left--;
	}
	while (left) {
		int c = rnd(N);
		if (reg[c]) continue;
		int k = nbrs(n, c, o), d = o[rnd(k)];
		if (!reg[d] || (int)rnd(6) >= wt[reg[d] - 'a']) continue;
		reg[c] = reg[d]; left--;
	}
	// Repair: break each unwanted solution by moving one of its cells to a neighbour region.
	Finder f = { .n = n, .sol = sol };
	for (int it = 0; it < TRIES; it++) {
		memset(f.due, 0, sizeof f.due);
		for (int g = 0; g < n; g++) {
			int last = 0;
			for (int c = 0; c < N; c++) if (reg[c] - 'a' == g) last = c / n;
			f.due[last] |= 1 << g;
		}
		for (int c = 0; c < N; c++) f.reg[c / n][c % n] = reg[c] - 'a';
		f.start = rnd(n);
		if (!findOther(&f, 0, 0, 0, true)) return true;
		int from[MAXN * 4], to[MAXN * 4], opts = 0;
		for (int r = 0; r < n; r++) {
			int c = r * n + f.cur[r];
			if (f.cur[r] == sol[r] || !connectedWithout(n, reg, c)) continue;
			int k = nbrs(n, c, o);
			for (int i = 0; i < k; i++) if (reg[o[i]] != reg[c]) { from[opts] = c; to[opts++] = o[i]; }
		}
		if (!opts) continue; // stuck on this one, so look for a different unwanted solution
		int i = rnd(opts);
		reg[from[i]] = reg[to[i]];
	}
	return false;
}

bool makeEndless(char *reg, char *sol, Puzzle *out) {
	minSize = 2;
	bool made = makePuzzle(ENDLESS_N, reg, sol);
	minSize = 1;
	if (!made) return false;
	int size[MAXN] = {0}, used[T_COUNT], score;
	for (int i = 0; i < ENDLESS_N * ENDLESS_N; i++) size[reg[i] - 'a']++;
	for (int i = 0; i < ENDLESS_N; i++) if (size[i] < 2) return false;
	*out = (Puzzle){ .n = ENDLESS_N, .tier = 4, .reg = reg, .sol = sol };
	// always solvable by logic, never trivial, and close enough in difficulty to compare times
	if (!solveLogic(out, T_PAIR, used, &score) || used[T_SQUEEZE] + used[T_PAIR] < 2) return false;
	out->score = score;
	return true;
}
