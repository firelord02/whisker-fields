#include "logic.h"
#include <string.h>
#include <stdlib.h>

bool cellsConflict(const Puzzle *p, int a, int b) {
	if (a == b) return false;
	int n = p->n, ra = a / n, ca = a % n, rb = b / n, cb = b % n;
	if (ra == rb || ca == cb) return true;
	if (p->reg[a] == p->reg[b]) return true;
	return abs(ra - rb) <= 1 && abs(ca - cb) <= 1;
}

void propagate(const Puzzle *p, uint8_t *st) {
	int N = p->n * p->n;
	for (int a = 0; a < N; a++)
		if (st[a] == C_CAT)
			for (int b = 0; b < N; b++)
				if (st[b] == C_OPEN && cellsConflict(p, a, b)) st[b] = C_OUT;
}

static bool finish(Step *s, int tech, int N) {
	s->nelim = 0;
	for (int i = 0; i < N; i++) s->nelim += s->elim[i];
	s->tech = tech;
	return s->nelim > 0;
}

static void clearStep(Step *s) {
	memset(s, 0, sizeof *s);
	s->place = -1;
}

// k units of kind A whose open cells all lie in k units of kind B: those B
// units are used up, so every other cell in them is out.
static bool findSubset(const Puzzle *p, const uint8_t *st, uint16_t cover[3][3][MAXN],
                       int k, int tech, Step *s) {
	int n = p->n, N = n * n;
	for (int ka = 0; ka < 3; ka++) for (int kb = 0; kb < 3; kb++) {
		if (ka == kb) continue;
		for (int m = 1; m < (1 << n); m++) {
			if (__builtin_popcount(m) != k) continue;
			int cov = 0;
			bool ok = true;
			for (int u = 0; u < n && ok; u++) if (m >> u & 1) {
				if (!cover[ka][kb][u]) ok = false;
				cov |= cover[ka][kb][u];
			}
			if (!ok || __builtin_popcount(cov) != k) continue;
			clearStep(s);
			for (int c = 0; c < N; c++) if (st[c] == C_OPEN) {
				bool inA = m >> unitOf(p, ka, c) & 1, inB = cov >> unitOf(p, kb, c) & 1;
				if (inA) s->focus[c] = 1;
				else if (inB) s->elim[c] = 1;
			}
			if (finish(s, tech, N)) {
				s->kindA = ka; s->kindB = kb; s->idxA = __builtin_ctz(m);
				return true;
			}
		}
	}
	return false;
}

bool findStep(const Puzzle *p, const uint8_t *st, int maxTech, Step *s) {
	int n = p->n, N = n * n;
	int cnt[3][MAXN] = {{0}}, last[3][MAXN];
	bool done[3][MAXN] = {{0}};
	uint16_t cover[3][3][MAXN];
	memset(cover, 0, sizeof cover);
	clearStep(s);

	for (int c = 0; c < N; c++) for (int k = 0; k < 3; k++) {
		int u = unitOf(p, k, c);
		if (st[c] == C_CAT) done[k][u] = true;
		if (st[c] != C_OPEN) continue;
		cnt[k][u]++; last[k][u] = c;
		for (int j = 0; j < 3; j++) cover[k][j][u] |= 1 << unitOf(p, j, c);
	}

	for (int k = 0; k < 3; k++) for (int u = 0; u < n; u++)
		if (!done[k][u] && cnt[k][u] == 1) {
			s->tech = T_SINGLE; s->place = last[k][u];
			s->kindA = k; s->idxA = u;
			for (int c = 0; c < N; c++) if (unitOf(p, k, c) == u) s->focus[c] = 1;
			return true;
		}
	if (maxTech < T_LINE) return false;
	if (findSubset(p, st, cover, 1, T_LINE, s)) return true;

	if (maxTech < T_SQUEEZE) return false;
	// Prefer the unit with the fewest open cells: easiest for a person to spot.
	for (int want = 2; want <= n; want++)
		for (int k = 0; k < 3; k++) for (int u = 0; u < n; u++) {
			if (done[k][u] || cnt[k][u] != want) continue;
			clearStep(s);
			for (int c = 0; c < N; c++) {
				if (st[c] != C_OPEN) continue;
				if (unitOf(p, k, c) == u) { s->focus[c] = 1; continue; }
				bool kills = true;
				for (int d = 0; d < N && kills; d++)
					if (st[d] == C_OPEN && unitOf(p, k, d) == u && !cellsConflict(p, c, d)) kills = false;
				if (kills) s->elim[c] = 1;
			}
			if (finish(s, T_SQUEEZE, N)) { s->kindA = k; s->idxA = u; return true; }
		}

	if (maxTech < T_PAIR) return false;
	if (findSubset(p, st, cover, 2, T_PAIR, s)) return true;
	if (maxTech < T_TRIPLE) return false;
	if (findSubset(p, st, cover, 3, T_TRIPLE, s)) return true;
	clearStep(s);
	return false;
}

bool solveLogic(const Puzzle *p, int maxTech, int *used, int *score) {
	static const int weight[T_COUNT] = {0, 1, 3, 6, 12, 25};
	uint8_t st[MAXC] = {0};
	int N = p->n * p->n, cats = 0, sc = 0;
	int cntUsed[T_COUNT] = {0};
	Step s;
	while (cats < p->n && findStep(p, st, maxTech, &s)) {
		cntUsed[s.tech]++;
		sc += weight[s.tech];
		if (s.place >= 0) { st[s.place] = C_CAT; cats++; propagate(p, st); }
		else for (int c = 0; c < N; c++) if (s.elim[c]) st[c] = C_OUT;
	}
	if (used) memcpy(used, cntUsed, sizeof cntUsed);
	if (score) *score = sc;
	return cats == p->n;
}

typedef struct { const Puzzle *p; int limit, found; int cur[MAXN]; int *other; } Search;

static void search(Search *s, int r, int cols, int regs) {
	const Puzzle *p = s->p;
	int n = p->n;
	if (r == n) {
		s->found++;
		if (s->other) for (int i = 0; i < n; i++) if (s->cur[i] != p->sol[i] - '0') {
			memcpy(s->other, s->cur, sizeof(int) * n);
			break;
		}
		return;
	}
	for (int c = 0; c < n && s->found < s->limit; c++) {
		int g = regOf(p, r * n + c);
		if ((cols >> c & 1) || (regs >> g & 1)) continue;
		if (r && abs(c - s->cur[r - 1]) <= 1) continue;
		s->cur[r] = c;
		search(s, r + 1, cols | 1 << c, regs | 1 << g);
	}
}

int countSolutions(const Puzzle *p, int limit, int *other) {
	Search s = { .p = p, .limit = limit, .other = other };
	search(&s, 0, 0, 0);
	return s.found;
}
