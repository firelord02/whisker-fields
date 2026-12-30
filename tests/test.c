#include "../source/game.h"
#include "../source/levels.h"
#include "../source/make.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static void levels(void) {
	static const int cap[] = {T_LINE, T_SQUEEZE, T_PAIR, T_PAIR, T_TRIPLE};
	double avg[NUM_TIERS] = {0};
	for (int i = 0; i < NUM_LEVELS; i++) {
		const Puzzle *p = &LEVELS[i];
		int n = p->n, N = n * n, regs = 0;
		CHECK((int)strlen(p->reg) == N && (int)strlen(p->sol) == n && p->tier == i / PER_TIER);
		for (int r = 0; r < n; r++) {
			int c = r * n + p->sol[r] - '0';
			regs |= 1 << regOf(p, c);
			for (int q = 0; q < r; q++) CHECK(!cellsConflict(p, c, q * n + p->sol[q] - '0'));
		}
		CHECK(regs == (1 << n) - 1);
		CHECK(countSolutions(p, 3, NULL) == 1);
		CHECK(solveLogic(p, cap[p->tier], NULL, NULL));
		// regions are connected
		for (int g = 0; g < n; g++) {
			int q[MAXC], t = 0, tot = 0; bool seen[MAXC] = {0};
			for (int c = 0; c < N; c++) if (regOf(p, c) == g) { tot++; if (!t) { q[t++] = c; seen[c] = true; } }
			for (int h = 0; h < t; h++) for (int c = 0; c < N; c++)
				if (!seen[c] && regOf(p, c) == g && abs(c / n - q[h] / n) + abs(c % n - q[h] % n) == 1) { seen[c] = true; q[t++] = c; }
			CHECK(tot > 0 && t == tot);
		}
		for (int j = 0; j < i; j++) CHECK(strcmp(p->reg, LEVELS[j].reg));
		avg[p->tier] += p->score / (double)PER_TIER;
	}
	for (int q = 0; q < NUM_TIERS; q++) { int a = 0, b = 0; for (int i = 0; i < 30; i++) { a += LEVELS[q * 60 + i].score; b += LEVELS[q * 60 + 30 + i].score; } CHECK(b > a); }
	for (int t = 1; t < NUM_TIERS; t++) CHECK(avg[t] > avg[t - 1]);
	printf("average difficulty: %.0f %.0f %.0f %.0f %.0f\n", avg[0], avg[1], avg[2], avg[3], avg[4]);
}

static void hintsSolveEverything(void) {
	for (int m = 0; m < 2; m++) for (int i = 0; i < NUM_LEVELS; i++) {
		Game g; Hint h; int k = 0;
		gameStart(&g, &LEVELS[i], (Rules){true, m, false});
		// start from random but truthful X marks, as a player might leave them
		int n = LEVELS[i].n;
		for (int c = 0; c < n * n; c++) if (rand() % 4 == 0 && LEVELS[i].sol[c / n] - '0' != c % n) g.mark[c] = M_X;
		while (g.status == ST_PLAY && gameHint(&g, &h) && k++ < 200) {
			CHECK(!h.fix && strlen(h.text) < 199);
			for (int c = 0; c < n * n; c++) if (h.elim[c]) CHECK(LEVELS[i].sol[c / n] - '0' != c % n);
			gameApplyHint(&g, &h);
		}
		CHECK(g.status == ST_WON && g.mistakes == 0);
	}
}

static void controls(void) {
	const Puzzle *p = &LEVELS[0]; int n = p->n, good = p->sol[0] - '0', bad = good ? 0 : 1;
	Game g; Hint h;
	gameStart(&g, p, (Rules){true, true, false});
	CHECK(gameTouch(&g, bad, 1) == EV_MARK && g.mark[bad] == M_X);
	CHECK(gameTouch(&g, bad, 3) == EV_UNMARK && g.mark[bad] == M_NONE);   // slow tap clears
	CHECK(gameTouch(&g, good, 5) == EV_MARK && gameTick(&g, 5.1) == EV_NONE);
	CHECK(gameTouch(&g, good, 5.2) == EV_CAT && g.mark[good] == M_CAT);   // double tap places
	CHECK(gameTouch(&g, bad, 6) == EV_BLOCKED && g.mark[bad] == M_NONE);  // same row is locked
	CHECK(gameUndo(&g) && g.mark[good] == M_NONE);                        // one undo for both taps
	gameTouch(&g, good, 7); gameTouch(&g, good, 7.2);
	CHECK(gameTouch(&g, good, 9) == EV_REMOVE && g.mark[good] == M_NONE); // tap removes a cat
	gameReset(&g);
	CHECK(gameCats(&g) == 0 && g.hearts == 3 && !gameUndo(&g));
	// hearts
	gameTouch(&g, bad, 1); CHECK(gameTouch(&g, bad, 1.1) == EV_WRONG && g.hearts == 2 && g.mark[bad] == M_X);
	int b2 = n + (p->sol[1] == '0' ? 1 : 0), b3 = 2 * n + (p->sol[2] == '0' ? 1 : 0);
	gameTouch(&g, b2, 2); CHECK(gameTouch(&g, b2, 2.1) == EV_WRONG);
	gameTouch(&g, b3, 3); CHECK(gameTouch(&g, b3, 3.1) == EV_LOST && g.status == ST_LOST);
	CHECK(gameTouch(&g, good, 4) == EV_NONE);
	// swipe
	gameReset(&g);
	g.rules.hearts = false; // swipes across a cat's cell are tested below
	gameTouch(&g, 0, 1); gameSwipe(&g, 1); gameSwipe(&g, 2);
	CHECK(g.mark[0] == M_X && g.mark[1] == M_X && g.mark[2] == M_X);
	gameTouch(&g, 1, 1.2); // quick tap after a swipe is not a double tap
	CHECK(g.mark[1] == M_NONE);
	gameSwipe(&g, 2); CHECK(g.mark[2] == M_NONE);
	gameUndo(&g); CHECK(g.mark[1] == M_X && g.mark[2] == M_X);
	gameUndo(&g); CHECK(g.mark[0] == M_NONE && g.mark[2] == M_NONE);
	// hints point out mistakes
	g.rules.hearts = false;
	gameTouch(&g, good, 1); CHECK(gameHint(&g, &h) && h.fix && h.cell == good);
	gameApplyHint(&g, &h); CHECK(g.mark[good] == M_NONE);
	// cycle mode, and hearts off
	gameStart(&g, p, (Rules){false, false, true});
	CHECK(gameTouch(&g, bad, 1) == EV_MARK && gameTouch(&g, bad, 5) == EV_CAT && g.hearts == 3);
	gameTouch(&g, good, 6); CHECK(gameTouch(&g, good, 9) == EV_CAT && gameConflict(&g, good) && gameConflict(&g, bad));
	CHECK(gameTouch(&g, bad, 12) == EV_REMOVE);
	// a wrong X costs a heart, but only when it is not the first half of a double tap
	gameStart(&g, p, (Rules){true, false, false});
	gameTouch(&g, bad, 1); CHECK(gameTick(&g, 9) == EV_NONE && g.hearts == 3);
	gameTouch(&g, good, 10); CHECK(gameTick(&g, 10.3) == EV_NONE && g.hearts == 3);
	CHECK(gameTick(&g, 10.5) == EV_WRONGX && g.hearts == 2 && g.mark[good] == M_NONE && g.missCell == good);
	CHECK(gameTick(&g, 11) == EV_NONE && g.hearts == 2);                  // charged once
	gameTouch(&g, good, 12); CHECK(gameTouch(&g, good, 12.3) == EV_CAT && gameTick(&g, 20) == EV_NONE && g.hearts == 2);
	CHECK(gameTouch(&g, bad, 21) == EV_UNMARK);                           // no automatic X marks
	for (int c = 0; c < n * n; c++) CHECK(g.mark[c] == (c == good ? M_CAT : M_NONE));
	CHECK(gameTouch(&g, bad, 22) == EV_MARK);                             // blocked cells take an X by hand
	int g2 = n + p->sol[1] - '0';
	gameTouch(&g, g2, 30); CHECK(gameSettle(&g, g2) == EV_NONE && gameSettle(&g, bad) == EV_WRONGX && g.hearts == 1);
	gameTouch(&g, g2, 40); CHECK(gameUndo(&g) && gameTick(&g, 50) == EV_NONE && g.hearts == 1);
	gameTouch(&g, g2, 60); CHECK(gameTick(&g, 61) == EV_LOST && g.status == ST_LOST);
	// swiping over a cat's cell costs one heart and ends the swipe
	gameStart(&g, p, (Rules){true, false, false});
	int side = good ? good - 1 : 1, far = good ? good : 2;
	gameTouch(&g, side, 1);
	if (good) CHECK(gameSwipe(&g, far) == EV_WRONGX && gameSwipe(&g, side + n) == EV_NONE && g.hearts == 2);
	gameStart(&g, p, (Rules){true, false, false});
	gameTouch(&g, good, 1); CHECK(gameSwipe(&g, side) == EV_WRONGX && g.mark[side] == M_NONE && g.hearts == 2);
	// cycle mode waits for the next move; hearts off never charges
	gameStart(&g, p, (Rules){true, false, true});
	gameTouch(&g, good, 1); CHECK(gameTick(&g, 9) == EV_NONE && gameTouch(&g, good, 9) == EV_CAT && g.hearts == 3);
	gameTouch(&g, g2, 20); CHECK(gameSettle(&g, bad) == EV_WRONGX);
	gameStart(&g, p, (Rules){false, false, false});
	gameTouch(&g, good, 1); CHECK(gameTick(&g, 9) == EV_NONE && g.mark[good] == M_X && g.hearts == 3);
	g.rules.hearts = true; gameDropWrongX(&g); CHECK(g.mark[good] == M_NONE);
	// a perfect game wins with three stars
	gameStart(&g, p, (Rules){true, true, false});
	int ev = 0;
	for (int r = 0; r < n; r++) { int c = r * n + p->sol[r] - '0'; gameTouch(&g, c, r * 9); ev = gameTouch(&g, c, r * 9 + .1); }
	CHECK(ev == EV_WON && gameStars(&g) == 3);
	for (int i = 0; i < 300; i++) { gameStart(&g, p, g.rules); }
	for (int i = 0; i < 300; i++) gameTouch(&g, bad, i * 5);
	CHECK(g.undoCount == UNDO_MAX);
}
static void endless(void) {
	static char seen[200][MAXC + 1]; int made = 0; long tries = 0;
	for (int k = 0; k < 200; k++) {
		char reg[MAXC + 1], sol[MAXN + 1]; Puzzle p; Game g; Hint h;
		makeSeed(k * 977 + 5);
		while (!makeEndless(reg, sol, &p)) tries++;
		CHECK(strlen(reg) == 100 && strlen(sol) == 10 && countSolutions(&p, 3, NULL) == 1);
		for (int j = 0; j < made; j++) CHECK(strcmp(seen[j], reg));
		strcpy(seen[made++], reg);
		gameStart(&g, &p, (Rules){true, true, false});
		for (int n = 0; n < 200 && g.status == ST_PLAY && gameHint(&g, &h); n++) gameApplyHint(&g, &h);
		CHECK(g.status == ST_WON && !g.mistakes);
	}
	printf("endless: %d puzzles, %ld tries each\n", made, tries / made);
}
int main(void) { levels(); endless(); hintsSolveEverything(); controls(); printf("%d checks, %d failed\n", checks, fails); return fails > 0; }
