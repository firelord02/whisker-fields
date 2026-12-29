// Puzzle rules and a human-style logic solver.
// Shared by the game (hints), the level generator and the tests.
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define MAXN 10
#define MAXC (MAXN * MAXN)

typedef struct {
	uint8_t n;              // board is n x n with n regions
	uint8_t tier;           // 0..4
	uint16_t score;         // difficulty score from the solver
	const char *reg;        // n*n letters, 'a' = region 0
	const char *sol;        // n digits: column of the cat in each row
} Puzzle;

enum { C_OPEN = 0, C_OUT = 1, C_CAT = 2 };
enum { U_REGION = 0, U_ROW = 1, U_COL = 2 };

// Techniques, easiest first.
enum {
	T_NONE = 0,
	T_SINGLE,   // a region/row/column has one open cell left
	T_LINE,     // all of a unit's open cells sit inside one other unit
	T_SQUEEZE,  // a cat here would leave some unit with no open cell
	T_PAIR,     // two units share the same two units of another kind
	T_TRIPLE,   // three units share the same three units of another kind
	T_COUNT
};

typedef struct {
	int tech;
	int place;              // cell to put a cat in, or -1
	int nelim;              // number of cells ruled out
	uint8_t elim[MAXC];     // 1 = ruled out by this step
	uint8_t focus[MAXC];    // 1 = the cells the reasoning is about
	int kindA, kindB;       // unit kinds involved (U_*)
	int idxA;               // first unit of kind A
} Step;

static inline int regOf(const Puzzle *p, int c) { return p->reg[c] - 'a'; }
static inline int unitOf(const Puzzle *p, int kind, int c) {
	return kind == U_REGION ? regOf(p, c) : kind == U_ROW ? c / p->n : c % p->n;
}
// True when cats in a and b would break a rule.
bool cellsConflict(const Puzzle *p, int a, int b);
// Rule out every open cell that an existing cat already blocks.
void propagate(const Puzzle *p, uint8_t *st);
// Find the easiest deduction available. st must already be propagated.
bool findStep(const Puzzle *p, const uint8_t *st, int maxTech, Step *out);
// Solve by logic only. used[t] counts steps per technique. Returns true if solved.
bool solveLogic(const Puzzle *p, int maxTech, int *used, int *score);
// Count solutions by brute force up to limit. If other != NULL it receives a
// solution different from p->sol when there is one.
int countSolutions(const Puzzle *p, int limit, int *other);
