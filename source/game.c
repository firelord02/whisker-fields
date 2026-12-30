#include "game.h"
#include <string.h>
#include <stdio.h>

static bool isSol(const Puzzle *p, int c) { return p->sol[c / p->n] - '0' == c % p->n; }

static void push(Game *g) {
	if (g->undoCount == UNDO_MAX) {
		memmove(g->undo[0], g->undo[1], sizeof g->undo[0] * (UNDO_MAX - 1));
		g->undoCount--;
	}
	memcpy(g->undo[g->undoCount++], g->mark, MAXC);
}

void gameStart(Game *g, const Puzzle *p, Rules r) {
	memset(g, 0, sizeof *g);
	g->p = p; g->rules = r;
	g->hearts = MAX_HEARTS;
	g->lastCell = g->wrongCell = g->missCell = g->pending = g->strokeMode = -1;
}

bool gameCovered(const Game *g, int c) {
	if (g->mark[c] == M_CAT) return false;
	for (int i = 0; i < g->p->n * g->p->n; i++)
		if (g->mark[i] == M_CAT && cellsConflict(g->p, i, c)) return true;
	return false;
}

bool gameConflict(const Game *g, int c) {
	if (g->mark[c] != M_CAT) return false;
	for (int i = 0; i < g->p->n * g->p->n; i++)
		if (g->mark[i] == M_CAT && cellsConflict(g->p, i, c)) return true;
	return false;
}

int gameCats(const Game *g) {
	int k = 0;
	for (int i = 0; i < g->p->n * g->p->n; i++) k += g->mark[i] == M_CAT;
	return k;
}

static int place(Game *g, int c) {
	if (g->rules.hearts && !isSol(g->p, c)) {
		g->mark[c] = M_X;
		g->wrongCell = c;
		g->mistakes++;
		if (--g->hearts <= 0) { g->hearts = 0; g->status = ST_LOST; return EV_LOST; }
		return EV_WRONG;
	}
	g->mark[c] = M_CAT;
	if (gameCats(g) < g->p->n) return EV_CAT;
	for (int i = 0; i < g->p->n * g->p->n; i++)
		if (g->mark[i] == M_CAT && !isSol(g->p, i)) return EV_CAT;
	g->status = ST_WON;
	return EV_WON;
}

static int wrongX(Game *g, int c) {
	g->mark[c] = M_NONE;
	g->missCell = c;
	g->pending = g->lastCell = g->strokeMode = -1;
	g->mistakes++;
	if (--g->hearts <= 0) { g->hearts = 0; g->status = ST_LOST; return EV_LOST; }
	return EV_WRONGX;
}

int gameSettle(Game *g, int except) {
	int c = g->pending;
	if (g->status != ST_PLAY || c < 0 || c == except) return EV_NONE;
	if (g->undoCount) g->undoCount--; // that undo step would change nothing
	return wrongX(g, c);
}

int gameTick(Game *g, double now) {
	// in cycle mode a slow second tap still places the cat, so wait for the next move
	return !g->rules.cycle && now - g->lastTap >= DOUBLE_TAP ? gameSettle(g, -1) : EV_NONE;
}

void gameDropWrongX(Game *g) {
	for (int c = 0; g->rules.hearts && c < g->p->n * g->p->n; c++)
		if (g->mark[c] == M_X && isSol(g->p, c)) g->mark[c] = M_NONE;
}

int gameTouch(Game *g, int c, double now) {
	if (g->status != ST_PLAY) return EV_NONE;
	if (gameSettle(g, c) == EV_LOST) return EV_LOST;
	g->pending = -1;
	bool dbl = c == g->lastCell && now - g->lastTap < DOUBLE_TAP;
	g->lastCell = -1;
	g->strokeMode = -1;
	g->strokePushed = false;

	if (g->mark[c] == M_CAT) {
		push(g);
		g->mark[c] = M_NONE;
		return EV_REMOVE;
	}
	if (dbl) return place(g, c); // the first tap already saved an undo point
	if (g->rules.autoX && gameCovered(g, c)) {
		g->strokeMode = M_X;
		return EV_BLOCKED;
	}
	if (g->rules.cycle && g->mark[c] == M_X) {
		push(g);
		return place(g, c);
	}
	push(g);
	g->strokePushed = true;
	g->mark[c] = g->mark[c] == M_X ? M_NONE : M_X;
	g->strokeMode = g->mark[c];
	g->lastCell = c;
	g->lastTap = now;
	if (g->rules.hearts && g->mark[c] == M_X && isSol(g->p, c)) g->pending = c;
	return g->mark[c] == M_X ? EV_MARK : EV_UNMARK;
}

int gameSwipe(Game *g, int c) {
	if (g->status != ST_PLAY || g->strokeMode < 0) return EV_NONE;
	int late = gameSettle(g, c); // the swipe began on a cat's cell
	if (late) return late;
	if (g->mark[c] == M_CAT || g->mark[c] == g->strokeMode) return EV_NONE;
	if (g->rules.autoX && gameCovered(g, c)) return EV_NONE;
	if (!g->strokePushed) { push(g); g->strokePushed = true; }
	g->lastCell = -1;
	g->mark[c] = g->strokeMode;
	if (g->rules.hearts && g->strokeMode == M_X && isSol(g->p, c)) return wrongX(g, c);
	return g->strokeMode == M_X ? EV_MARK : EV_UNMARK;
}

bool gameUndo(Game *g) {
	if (g->status != ST_PLAY || !g->undoCount) return false;
	memcpy(g->mark, g->undo[--g->undoCount], MAXC);
	g->lastCell = g->strokeMode = g->pending = -1;
	return true;
}

void gameReset(Game *g) { gameStart(g, g->p, g->rules); }

static const char *KIND[] = {"color", "row", "column"};
static const char *KINDS[] = {"colors", "rows", "columns"};

bool gameHint(const Game *g, Hint *h) {
	const Puzzle *p = g->p;
	int N = p->n * p->n;
	memset(h, 0, sizeof *h);
	h->cell = -1;
	if (g->status != ST_PLAY) return false;

	// Mistakes first: reasoning from a wrong mark would mislead.
	for (int c = 0; c < N; c++) {
		bool badCat = g->mark[c] == M_CAT && !isSol(p, c), badX = g->mark[c] == M_X && isSol(p, c);
		if (!badCat && !badX) continue;
		h->active = h->fix = true;
		h->cell = c;
		h->focus[c] = 1;
		snprintf(h->text, sizeof h->text, badCat ? "This cat is in the wrong spot. Let's take it away."
			: "This X is a mistake. A cat could still go here!");
		return true;
	}

	uint8_t st[MAXC];
	for (int c = 0; c < N; c++) st[c] = g->mark[c] == M_CAT ? C_CAT : g->mark[c] == M_X ? C_OUT : C_OPEN;
	propagate(p, st);
	Step s;
	if (!findStep(p, st, T_TRIPLE, &s)) return false;
	h->active = true;
	if (!g->rules.autoX) {
		// The step may rest on cells a cat blocks that the player has not crossed out yet.
		bool need = false;
		for (int c = 0; c < N; c++) if (g->mark[c] == M_NONE && gameCovered(g, c)) {
			h->elim[c] = 1;
			for (int f = 0; f < N && !need; f++) need = s.focus[f] && unitOf(p, s.kindA, f) == unitOf(p, s.kindA, c);
		}
		if (need) {
			for (int c = 0; c < N; c++) h->focus[c] = g->mark[c] == M_CAT;
			snprintf(h->text, sizeof h->text, "Your cats block their row, column, color and every cell around them. Cross out the red cells.");
			return true;
		}
	}
	h->cell = s.place;
	memcpy(h->elim, s.elim, MAXC);
	memcpy(h->focus, s.focus, MAXC);
	const char *a = KIND[s.kindA], *b = KIND[s.kindB];
	switch (s.tech) {
		case T_SINGLE:
			snprintf(h->text, sizeof h->text, "This %s has only one free cell left. The cat must go there!", a);
			break;
		case T_LINE:
			snprintf(h->text, sizeof h->text, "All free cells of this %s are in one %s. No other cat fits in that %s.", a, b, b);
			break;
		case T_SQUEEZE:
			snprintf(h->text, sizeof h->text, "A cat on a red cell would block every free cell of the marked %s. Cross %s out.", a, s.nelim > 1 ? "them" : "it");
			break;
		default: {
			const char *k = s.tech == T_PAIR ? "two" : "three";
			snprintf(h->text, sizeof h->text, "The marked %s %s share just %s %s, so they fill them. Cross out the rest there.", k, KINDS[s.kindA], k, KINDS[s.kindB]);
		}
	}
	return true;
}

int gameApplyHint(Game *g, const Hint *h) {
	if (!h->active || g->status != ST_PLAY) return EV_NONE;
	push(g);
	g->hints++;
	g->lastCell = -1;
	if (h->fix) { g->mark[h->cell] = M_NONE; return EV_REMOVE; }
	if (h->cell >= 0) return place(g, h->cell);
	for (int c = 0; c < g->p->n * g->p->n; c++) if (h->elim[c]) g->mark[c] = M_X;
	return EV_MARK;
}

int gameStars(const Game *g) {
	int s = 3 - g->mistakes - (g->hints + 1) / 2;
	return s < 1 ? 1 : s;
}
