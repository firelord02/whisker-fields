#pragma once
#include "logic.h"
#define ENDLESS_N 10
void makeSeed(uint64_t seed);
// One attempt at a puzzle with a single solution. reg holds MAXC + 1 chars, sol MAXN + 1.
bool makePuzzle(int n, char *reg, char *sol);
// One attempt at a puzzle that suits the endless mode. Call until it returns true.
bool makeEndless(char *reg, char *sol, Puzzle *out);
