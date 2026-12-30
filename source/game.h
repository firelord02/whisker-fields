// Game state and rules. No 3DS code in here, so it can be tested on a PC.
#pragma once
#include "logic.h"

#define MAX_HEARTS 3
#define UNDO_MAX 128
#define DOUBLE_TAP 0.45

enum { M_NONE = 0, M_X = 1, M_CAT = 2 };
enum { ST_PLAY, ST_WON, ST_LOST };
enum { EV_NONE, EV_MARK, EV_UNMARK, EV_CAT, EV_REMOVE, EV_WRONG, EV_WRONGX, EV_BLOCKED, EV_WON, EV_LOST };

typedef struct {
	bool hearts;    // wrong cats and wrong X marks cost a heart
	bool autoX;     // cells blocked by a cat are crossed out for you
	bool cycle;     // slow second tap also places a cat (tap: X, cat, clear)
} Rules;

typedef struct {
	const Puzzle *p;
	Rules rules;
	uint8_t mark[MAXC];
	int hearts, mistakes, hints, status;
	double time;
	uint8_t undo[UNDO_MAX][MAXC];
	int undoCount;
	int lastCell;       // for double taps
	double lastTap;
	int strokeMode;     // what a swipe paints: M_X or M_NONE, -1 = nothing
	bool strokePushed;
	int wrongCell;      // last wrong cat, now a red X
	int missCell;       // last wrong X: a cat belongs here
	int pending;        // X on a cat's cell that may still become a double tap, or -1
} Game;

typedef struct {
	bool active;
	int cell;               // cat to place or remove, or -1
	bool fix;               // the hint corrects a mistake
	uint8_t elim[MAXC], focus[MAXC];
	char text[200];
} Hint;

void gameStart(Game *g, const Puzzle *p, Rules r);
bool gameCovered(const Game *g, int c);     // blocked by a placed cat
bool gameConflict(const Game *g, int c);    // this cat breaks a rule
// A first tap on the right cell marks an X too, so a wrong X only counts once it
// can no longer turn into a cat. Call gameTick every frame, and gameSettle before
// acting on anything but the cell "except". Both return EV_NONE, EV_WRONGX or EV_LOST.
int gameTick(Game *g, double now);
int gameSettle(Game *g, int except);
void gameDropWrongX(Game *g);               // free cleanup when a saved board is opened
int gameTouch(Game *g, int c, double now);  // finger down / A button
int gameSwipe(Game *g, int c);              // finger dragged onto a cell
bool gameUndo(Game *g);
void gameReset(Game *g);                    // clear the board; hearts refill
bool gameHint(const Game *g, Hint *h);
int gameApplyHint(Game *g, const Hint *h);
int gameStars(const Game *g);
int gameCats(const Game *g);
