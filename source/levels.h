#pragma once
#include "logic.h"
#define NUM_TIERS 5
#define PER_PAGE 30
#define PER_TIER 60
#define NUM_LEVELS (NUM_TIERS * PER_TIER)
// Sorted by group, then by number within the group.
extern const Puzzle LEVELS[NUM_LEVELS];
