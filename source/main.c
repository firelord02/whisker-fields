#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "game.h"
#include "levels.h"
#include "make.h"
#include "audio.h"
#include "sprites.h"

#define RGB(h) C2D_Color32((h) >> 16 & 255, (h) >> 8 & 255, (h) & 255, 255)
#define RGBA(h, a) C2D_Color32((h) >> 16 & 255, (h) >> 8 & 255, (h) & 255, a)
#define INKHEX 0x5E3423
#define INK RGB(INKHEX)
#define CREAM RGB(0xFFF8EC)
#define MINT RGB(0xBFE3DB)
#define WHITE RGB(0xFFFFFF)
#define RUST RGB(0xB8482A)
#define SOFT RGB(0x86604E)
// button colors
#define PINK RGB(0xF9B4C0)
#define LEAF RGB(0x9BDDB0)
#define BUTTER RGB(0xFFDF85)
#define LILAC RGB(0xCFC0F5)
#define PEACH RGB(0xFFC48C)
#define ALERT RGB(0xF07F7F)

static const char *TIER[NUM_TIERS] = {"Kitten", "House Cat", "Alley Cat", "Bobcat", "Tiger"};
static const u32 TIERCOL[NUM_TIERS] = {0x9BDDB0, 0x9FD6F2, 0xCFC0F5, 0xF9B4C0, 0xFFC48C};
#define ENDLESSCOL 0xFFDF85
#define PENALTY 30          // seconds added to an endless time per hint or wrong cat
#define TOP_TIMES 5
static const u32 REGCOL[MAXN] = {0xF28B82, 0xFBC46D, 0xFFF09A, 0xA8D672, 0x4DB6A4, 0x8FD8F2, 0x7F9DF0, 0xC49AEE, 0xF7AFD3, 0xC9B49C};
static const int CELL[] = {44, 37, 32, 28, 25, 22};

enum { SC_TITLE, SC_LEVELS, SC_GAME, SC_OPTIONS, SC_HELP, SC_ENDLESS, SC_MAKING };

// ---- save data -------------------------------------------------------------
#define SAVE_DIR "sdmc:/3ds/whisker-fields"
#define SAVE_FILE SAVE_DIR "/save.dat"
#define SAVE_TMP SAVE_DIR "/save.tmp"
typedef struct {            // an unfinished board
	u8 active, hearts, mistakes, hints;
	float time;
	u8 mark[MAXC];
} Slot;
typedef struct { u16 time; u8 mistakes, hints; } Score;
typedef struct {
	char magic[4];
	u32 version;
	u8 hearts, autoX, cycle, muted;
	u8 stars[NUM_LEVELS];
	u16 best[NUM_LEVELS];
	s16 last;               // last level opened
	Slot lv;                // unfinished level
	Slot en;                // unfinished endless puzzle, described by reg and sol
	char reg[MAXC + 1], sol[MAXN + 1];
	Score top[TOP_TIMES];   // best endless times, fastest first; time 0 = empty
	u32 solved, totalTime;  // endless totals
	u16 lastTime;
} Save;
static Save sv;

// Version 1 had 150 levels and one board.
#define OLD_LEVELS 150
typedef struct {
	char magic[4];
	u32 version;
	u8 hearts, autoX, cycle, muted, stars[OLD_LEVELS];
	u16 best[OLD_LEVELS];
	s16 last;
	u8 resume, gHearts, gMistakes, gHints;
	float gTime;
	u8 mark[MAXC];
} SaveV1;
static int newId(int old) { return old / 30 * PER_TIER + old % 30; }

static void saveDefaults(void) {
	memset(&sv, 0, sizeof sv);
	memcpy(sv.magic, "WHSK", 4);
	sv.version = 3;
	sv.hearts = 1;
}
static bool endlessValid(void) {
	int n = ENDLESS_N;
	if (strnlen(sv.reg, sizeof sv.reg) != (size_t)(n * n) || strnlen(sv.sol, sizeof sv.sol) != (size_t)n) return false;
	for (int i = 0; i < n * n; i++) if (sv.reg[i] < 'a' || sv.reg[i] >= 'a' + n) return false;
	for (int i = 0; i < n; i++) if (sv.sol[i] < '0' || sv.sol[i] >= '0' + n) return false;
	return true;
}
static void saveLoad(void) {
	static union { Save now; SaveV1 v1; } b;
	FILE *f = fopen(SAVE_FILE, "rb");
	if (!f) f = fopen(SAVE_TMP, "rb"); // power was lost between the two steps of a save
	size_t got = f ? fread(&b, 1, sizeof b, f) : 0;
	if (f) fclose(f);
	saveDefaults();
	if (got < 8 || memcmp(b.v1.magic, "WHSK", 4)) return;
	if ((b.v1.version == 2 || b.v1.version == 3) && got == sizeof(Save) && b.now.last >= 0 && b.now.last < NUM_LEVELS) {
		sv = b.now;
		if (sv.version == 2) { sv.version = 3; sv.autoX = 0; } // X marks became the player's job
		if (sv.en.active && !endlessValid()) sv.en.active = 0;
	} else if (b.v1.version == 1 && got == sizeof(SaveV1) && b.v1.last >= 0 && b.v1.last < OLD_LEVELS) {
		const SaveV1 *o = &b.v1;
		sv.hearts = o->hearts; sv.cycle = o->cycle; sv.muted = o->muted;
		for (int i = 0; i < OLD_LEVELS; i++) { sv.stars[newId(i)] = o->stars[i]; sv.best[newId(i)] = o->best[i]; }
		sv.last = newId(o->last);
		sv.lv = (Slot){ .active = o->resume, .hearts = o->gHearts, .mistakes = o->gMistakes, .hints = o->gHints, .time = o->gTime };
		memcpy(sv.lv.mark, o->mark, MAXC);
	}
}

// ---- state -------------------------------------------------------------------
static Game g;
static Hint hint;
static int screen, level, page, selLevel, helpPage, curCell;
#define NUM_PAGES (NUM_LEVELS / PER_PAGE)
static bool endless;        // the open board is an endless puzzle
static Puzzle ePuz;
static int newRank = -1;    // place of the time just set, or -1
static bool useCursor;
static double now, animAt, wrongAt, missAt = -9, endAt, resetArm;
static int animCell = -1;
static char msg[200];
static int mood;            // sprite index of the big cat
static u32 kDown, kHeld;
static touchPosition tp, tpPrev;
static bool touchDown;

static C3D_RenderTarget *top, *bot;
static C2D_SpriteSheet sheet;
static C2D_Font font;
static C2D_TextBuf tbuf;

static void saveWrite(void) {
	if (g.p) {
		Slot *s = endless ? &sv.en : &sv.lv;
		bool touched = endless || g.mistakes || g.hints; // an endless puzzle is kept from the start
		for (int i = 0; i < MAXC; i++) touched |= g.mark[i] != M_NONE;
		s->active = g.status == ST_PLAY && touched;
		s->hearts = g.hearts; s->mistakes = g.mistakes; s->hints = g.hints; s->time = g.time;
		memcpy(s->mark, g.mark, MAXC);
		if (!endless) sv.last = level;
	}
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	FILE *f = fopen(SAVE_TMP, "wb");
	if (!f) return;
	bool ok = fwrite(&sv, sizeof sv, 1, f) == 1;
	ok = fclose(f) == 0 && ok;
	if (ok) { remove(SAVE_FILE); rename(SAVE_TMP, SAVE_FILE); }
}

// Keep the board safe if the player goes to HOME or shuts the lid.
static void onApt(APT_HookType h, void *arg) {
	(void)arg;
	if (h == APTHOOK_ONSUSPEND || h == APTHOOK_ONSLEEP) saveWrite();
}

static void say(int cat, const char *s) { mood = cat; snprintf(msg, sizeof msg, "%s", s); }
static Rules rules(void) { return (Rules){sv.hearts, sv.autoX, sv.cycle}; }

static void openBoard(const Puzzle *p, bool isEndless, const Slot *resume) {
	Rules r = rules();
	if (isEndless) r.hearts = true; // keeps the times comparable
	endless = isEndless;
	gameStart(&g, p, r);
	if (resume) {
		g.hearts = resume->hearts; g.mistakes = resume->mistakes; g.hints = resume->hints; g.time = resume->time;
		if (g.hearts < 1 || g.hearts > MAX_HEARTS) g.hearts = MAX_HEARTS;
		memcpy(g.mark, resume->mark, MAXC);
		gameDropWrongX(&g);
	}
	hint.active = false;
	animCell = -1; wrongAt = missAt = -9; endAt = 0; resetArm = -9; curCell = 0; newRank = -1;
	say(sprites_big_normal_idx, resume ? "Welcome back! Your board is just how you left it."
		: endless ? "The clock is ticking! Every hint or mistake adds 30 seconds."
		: sv.cycle ? "Tap once for an X. Tap again to place a cat." : "Tap once for an X. Double-tap to place a cat.");
	screen = SC_GAME;
}
static void openLevel(int i, bool resume) {
	level = sv.last = i;
	openBoard(&LEVELS[i], false, resume ? &sv.lv : NULL);
}
static void openEndless(void) {
	ePuz = (Puzzle){ .n = ENDLESS_N, .tier = 4, .reg = sv.reg, .sol = sv.sol };
	openBoard(&ePuz, true, &sv.en);
}
static void startMaking(void) {
	g.p = NULL; sv.en.active = 0;
	makeSeed(osGetTime() ^ (u64)sv.solved << 40 ^ svcGetSystemTick());
	screen = SC_MAKING;
}
static void clearBoard(void) { // the endless clock keeps running, or Reset would erase a slow start
	double t = g.time; int mi = g.mistakes, hi = g.hints;
	gameReset(&g);
	if (endless) { g.time = t; g.mistakes = mi; g.hints = hi; }
}
static int clock_(void) { return g.time + (endless ? PENALTY * (g.mistakes + g.hints) : 0); }

// ---- drawing helpers -----------------------------------------------------------
static float textW(const char *s, float sc) {
	C2D_Text t; float w, h;
	C2D_TextFontParse(&t, font, tbuf, s);
	C2D_TextGetDimensions(&t, sc, sc, &w, &h);
	return w;
}
// align: 0 left, 1 center. (y is the top of the line)
static void text(float x, float y, float sc, u32 col, int align, const char *fmt, ...) {
	char b[256]; va_list a;
	va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
	C2D_Text t;
	C2D_TextFontParse(&t, font, tbuf, b);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | (align ? C2D_AlignCenter : 0), roundf(x), roundf(y), 0.5f, sc, sc, col);
}
static void wrapped(float x, float y, float w, float sc, u32 col, const char *s) {
	C2D_Text t;
	C2D_TextFontParse(&t, font, tbuf, s);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, 0.5f, sc, sc, col, w);
}
static void box(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.5f, w, h, c); }
static void rbox(float x, float y, float w, float h, float r, u32 c) {
	box(x + r, y, w - 2 * r, h, c);
	box(x, y + r, r, h - 2 * r, c);
	box(x + w - r, y + r, r, h - 2 * r, c);
	for (int i = 0; i < 4; i++) C2D_DrawCircleSolid(i & 1 ? x + w - r : x + r, i & 2 ? y + h - r : y + r, 0.5f, r, c);
}
static void panel(float x, float y, float w, float h, float r, u32 c) {
	rbox(x - 2, y - 2, w + 4, h + 4, r + 2, INK);
	rbox(x, y, w, h, r, c);
}
static void sprite(int i, float cx, float cy, float sc) {
	C2D_Image im = C2D_SpriteSheetGetImage(sheet, i);
	C2D_DrawImageAt(im, roundf(cx - im.subtex->width * sc / 2), roundf(cy - im.subtex->height * sc / 2), 0.5f, NULL, sc, sc);
}
static void tinted(int i, float cx, float cy, float sc, u32 col) {
	C2D_ImageTint t;
	C2D_PlainImageTint(&t, col, 1);
	C2D_Image im = C2D_SpriteSheetGetImage(sheet, i);
	C2D_DrawImageAt(im, roundf(cx - im.subtex->width * sc / 2), roundf(cy - im.subtex->height * sc / 2), 0.5f, &t, sc, sc);
}
static bool hit(float x, float y, float w, float h) {
	return touchDown && tp.px >= x && tp.px < x + w && tp.py >= y && tp.py < y + h;
}
static bool button(float x, float y, float w, float h, u32 col, int icon, const char *label) {
	bool p = hit(x, y, w, h), held = (kHeld & KEY_TOUCH) && tp.px >= x && tp.px < x + w && tp.py >= y && tp.py < y + h;
	panel(x, y + (held ? 1 : 0), w, h, 7, col);
	float o = held ? 1 : 0;
	if (icon >= 0) {
		tinted(icon, x + w / 2, y + h / 2 - 8 + o, 1, INK);
		text(x + w / 2, y + h / 2 + 3 + o, .5f, INK, 1, "%s", label);
	} else text(x + w / 2, y + h / 2 - 9.5f + o, .62f, INK, 1, "%s", label);
	if (p) { useCursor = false; audioPlay(SND_CLICK); }
	return p;
}
static void dotPattern(float w) {
	for (int y = 0; y < 7; y++) for (int x = 0; x * 40 < w + 40; x++)
		tinted(sprites_dot_idx, x * 40 + (y & 1 ? 20 : 0), y * 40, 1, WHITE);
}
static void clockText(char *b, size_t n, int t) { snprintf(b, n, "%d:%02d", t / 60, t % 60); }
static void bubble(float x, float y, float w, float h) {
	panel(x, y, w, h, 12, WHITE);
	C2D_DrawTriangle(x - 16, y + h / 2 + 10, INK, x + 1, y + h / 2 - 8, INK, x + 1, y + h / 2 + 12, INK, 0.5f);
	C2D_DrawTriangle(x - 11, y + h / 2 + 8, WHITE, x + 2, y + h / 2 - 5, WHITE, x + 2, y + h / 2 + 9, WHITE, 0.5f);
}

// ---- top screen ------------------------------------------------------------------
static void drawTop(void) {
	C2D_TargetClear(top, MINT);
	C2D_SceneBegin(top);
	dotPattern(400);
	float bob = sinf(now * 2.2f) * 2;
	if (screen == SC_GAME) {
		const Puzzle *p = g.p;
		box(0, 0, 400, 36, RGB(endless ? ENDLESSCOL : TIERCOL[p->tier]));
		box(0, 36, 400, 2, INK);
		if (endless) text(12, 7, .75f, INK, 0, "Endless 10x10");
		else text(12, 7, .75f, INK, 0, "%s %d", TIER[p->tier], level % PER_TIER + 1);
		char b[16]; clockText(b, sizeof b, clock_());
		text(388 - textW(b, .75f), 7, .75f, INK, 0, "%s", b);
		if (g.rules.hearts) for (int i = 0; i < MAX_HEARTS; i++) {
			sprite(i < g.hearts ? sprites_heart_idx : sprites_heart_off_idx, 28 + i * 34, 60, 1);
		}
		char c[24]; snprintf(c, sizeof c, "%d / %d cats", gameCats(&g), p->n);
		text(388 - textW(c, .65f), 50, .65f, INK, 0, "%s", c);
		if (endless && (g.mistakes || g.hints)) text(196, 51, .55f, RUST, 1, "+%ds", PENALTY * (g.mistakes + g.hints));
		sprite(mood, 76, 160 + bob, 1);
		bubble(152, 92, 236, 126);
		wrapped(164, 101, 214, .62f, INK, hint.active ? hint.text : msg);
		if (hint.active) text(164, 194, .5f, RUST, 0, "Press Hint again to do it.");
	} else if (screen == SC_HELP) {
		static const char *H[] = {
			"Give every color exactly one cat. Every row and every column gets exactly one cat too.",
			"Cats need their space! No cat may sit in the 8 cells around another cat, not even corner to corner.",
			"Tap: X    Double-tap: cat\nTap again: clear\nSwipe: many X marks\nD-pad + A works too.",
			"A wrong cat or a wrong X costs a heart. You never have to guess, so look for the next sure step. Stuck? Tap Hint!"};
		static const int M[] = {sprites_big_happy_idx, sprites_big_angry_idx, sprites_big_normal_idx, sprites_big_think_idx};
		text(200, 14, .95f, INK, 1, "How to play");
		sprite(M[helpPage], 76, 140 + bob, 1);
		bubble(152, 68, 236, 140);
		wrapped(164, 78, 214, .65f, INK, H[helpPage]);
	} else if (screen == SC_ENDLESS || screen == SC_MAKING) {
		text(200, 8, .95f, INK, 1, "Endless 10x10");
		if (screen == SC_MAKING) {
			sprite(sprites_big_think_idx, 76, 146 + bob, 1);
			bubble(152, 84, 236, 100);
			wrapped(164, 96, 214, .65f, INK, "Let me draw you a brand new puzzle...");
			return;
		}
		panel(16, 46, 226, 182, 12, CREAM);
		text(129, 52, .65f, RUST, 1, "Best times");
		for (int i = 0; i < TOP_TIMES; i++) {
			const Score *s = &sv.top[i];
			float y = 78 + i * 29;
			if (i == newRank) rbox(22, y - 3, 214, 27, 6, BUTTER);
			text(32, y, .65f, INK, 0, "%d.", i + 1);
			if (!s->time) { text(62, y, .65f, SOFT, 0, "--:--"); continue; }
			char b[16]; clockText(b, sizeof b, s->time);
			text(62, y, .65f, INK, 0, "%s", b);
			if (s->mistakes || s->hints) text(130, y + 4, .45f, SOFT, 0, "%d wrong, %d hints", s->mistakes, s->hints);
			else text(130, y + 4, .45f, SOFT, 0, "purrfect");
		}
		sprite(sprites_mid_cream_idx, 322, 92 + bob, 1);
		text(322, 140, .55f, INK, 1, "Solved: %lu", (unsigned long)sv.solved);
		if (sv.solved) {
			char a[16], l[16]; clockText(a, sizeof a, sv.totalTime / sv.solved); clockText(l, sizeof l, sv.lastTime);
			text(322, 162, .55f, INK, 1, "Average: %s", a);
			text(322, 184, .55f, INK, 1, "Last: %s", l);
		}
	} else {
		int total = 0, done = 0;
		for (int i = 0; i < NUM_LEVELS; i++) { total += sv.stars[i]; done += sv.stars[i] > 0; }
		sprite(sprites_logo_idx, 200, 44, 1);
		text(200, 70, .62f, INK, 1, "One cat for every color");
		sprite(sprites_mid_gray_idx, 66, 164 - bob, 1);
		sprite(sprites_mid_black_idx, 338, 164 - bob, 1);
		sprite(sprites_big_happy_idx, 204, 151 + bob, 1);
		rbox(128, 214, 148, 22, 10, CREAM);
		sprite(sprites_star_idx, 144, 225, .55f);
		text(158, 216, .55f, INK, 0, "%d     %d / %d solved", total, done, NUM_LEVELS);
	}
}

// ---- game screen -------------------------------------------------------------------
static void onEvent(int ev, int cell) {
	hint.active = hint.active && ev == EV_NONE;
	switch (ev) {
		case EV_MARK: audioPlay(SND_TICK); break;
		case EV_UNMARK: audioPlay(SND_UNTICK); break;
		case EV_REMOVE: audioPlay(SND_UNTICK); say(sprites_big_normal_idx, "Off it goes. That cell is free again."); break;
		case EV_BLOCKED: say(sprites_big_think_idx, "Another cat already blocks that cell."); break;
		case EV_CAT: {
			static const char *P[] = {"Meow! Nice spot.", "Purrfect. Next one!", "A comfy place to nap.", "Good thinking!"};
			animCell = cell; animAt = now; audioPlay(SND_MEOW);
			if (gameConflict(&g, cell)) say(sprites_big_sad_idx, "Hmm, those cats are in each other's way.");
			else say(sprites_big_happy_idx, P[cell % 4]);
			break;
		}
		case EV_WRONG:
			wrongAt = now; audioPlay(SND_HISS);
			say(sprites_big_angry_idx, "Hiss! Not there. You lost a heart, but now you know that cell is an X.");
			break;
		case EV_WRONGX:
			wrongAt = missAt = now; audioPlay(SND_HISS);
			say(sprites_big_angry_idx, "Hey, a cat belongs there! That X was wrong and cost you a heart.");
			break;
		case EV_LOST:
			if (g.missCell == cell) missAt = now;
			wrongAt = endAt = now; audioPlay(SND_LOSE);
			say(sprites_big_sad_idx, "Out of hearts. Every puzzle can be solved without guessing. Try again!");
			saveWrite();
			break;
		case EV_WON: {
			animCell = cell; animAt = endAt = now; audioPlay(SND_WIN);
			int s = gameStars(&g), t = clock_() > 65535 ? 65535 : clock_() < 1 ? 1 : clock_();
			if (endless) {
				sv.solved++; sv.totalTime += t; sv.lastTime = t;
				for (int i = 0; i < TOP_TIMES && newRank < 0; i++) if (!sv.top[i].time || t < sv.top[i].time) {
					memmove(&sv.top[i + 1], &sv.top[i], sizeof(Score) * (TOP_TIMES - 1 - i));
					sv.top[i] = (Score){t, g.mistakes, g.hints};
					newRank = i;
				}
				say(sprites_big_happy_idx, newRank == 0 ? "A new best time! You're the cat's whiskers!" : newRank > 0 ? "Fast paws! That time made the top five." : "Solved! All ten cats are happy.");
				saveWrite();
				break;
			}
			if (s > sv.stars[level]) sv.stars[level] = s;
			if (!sv.best[level] || t < sv.best[level]) sv.best[level] = t;
			say(sprites_big_happy_idx, s == 3 ? "Purrfect! No mistakes and no help. All cats are happy." : "You did it! Every cat has its own place to nap.");
			saveWrite();
		}
	}
}

static bool settle(int except) { // true when an earlier X turned out wrong
	int ev = gameSettle(&g, except);
	if (ev) onEvent(ev, g.missCell);
	return ev != EV_NONE;
}
static void doHint(void) {
	if (settle(-1)) return;
	if (hint.active) {
		int c = hint.cell, ev = gameApplyHint(&g, &hint);
		hint.active = false;
		onEvent(ev, c);
		if (ev == EV_MARK) say(sprites_big_normal_idx, "Crossed out. What does that tell you?");
		return;
	}
	if (gameHint(&g, &hint)) mood = sprites_big_think_idx;
}
static void doUndo(void) {
	hint.active = false;
	if (gameUndo(&g)) { audioPlay(SND_UNTICK); say(sprites_big_normal_idx, "Went back one step."); }
}
static void leaveGame(void) {
	gameSettle(&g, -1);
	saveWrite();
	page = level / PER_PAGE; selLevel = level % PER_PAGE;
	screen = endless ? SC_ENDLESS : SC_LEVELS;
}
static void doReset(void) {
	if (now - resetArm < 2.5) {
		clearBoard();
		hint.active = false; resetArm = -9; animCell = -1;
		say(sprites_big_normal_idx, endless ? "All hearts are back, but the clock keeps going." : "A fresh start, with all your hearts back.");
	} else resetArm = now;
}

static int cellAt(float x, float y, float bx, float by, int cs, int n) {
	int cx = floorf((x - bx) / cs), cy = floorf((y - by) / cs);
	return cx < 0 || cy < 0 || cx >= n || cy >= n ? -1 : cy * n + cx;
}

static void drawGame(void) {
	const Puzzle *p = g.p;
	int n = p->n, cs = CELL[n - 5], w = cs * n, base = sprites_cat5_orange_idx + (n - 5) * 5;
	float bx = (236 - w) / 2 + 2, by = (240 - w) / 2;

	// input
	if (g.status == ST_PLAY) {
		int c;
		if (touchDown && (c = cellAt(tp.px, tp.py, bx, by, cs, n)) >= 0) {
			useCursor = false;
			settle(c);
			onEvent(gameTouch(&g, c, now), c);
		} else if (touchDown) g.strokeMode = -1;
		else if (kHeld & KEY_TOUCH) { // swipe: visit every cell between the two samples
			int dx = tp.px - tpPrev.px, dy = tp.py - tpPrev.py, k = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) / 4 + 1;
			for (int i = 1; i <= k; i++)
				if ((c = cellAt(tpPrev.px + dx * i / (float)k, tpPrev.py + dy * i / (float)k, bx, by, cs, n)) >= 0) {
					int ev = gameSwipe(&g, c);
					if (ev) onEvent(ev, ev == EV_WRONGX || ev == EV_LOST ? g.missCell : c);
				}
		}
		u32 rep = hidKeysDownRepeat();
		if (rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
			if (useCursor) {
				int r = curCell / n, q = curCell % n;
				if (rep & KEY_UP) r = (r + n - 1) % n;
				if (rep & KEY_DOWN) r = (r + 1) % n;
				if (rep & KEY_LEFT) q = (q + n - 1) % n;
				if (rep & KEY_RIGHT) q = (q + 1) % n;
				curCell = r * n + q;
			}
			useCursor = true;
		}
		if (kDown & KEY_A) { if (useCursor) { settle(curCell); onEvent(gameTouch(&g, curCell, now), curCell); } useCursor = true; }
		if (kDown & KEY_B) doUndo();
		if (kDown & KEY_X) doHint();
		int late = gameTick(&g, now);
		if (late) onEvent(late, g.missCell);
	}

	float shake = now - wrongAt < .4 ? sinf((now - wrongAt) * 60) * 4 * (1 - (now - wrongAt) / .4) : 0;
	float X = bx + shake;
	box(X - 3, by - 3, w + 6, w + 6, INK);
	for (int c = 0; c < n * n; c++) {
		float x = X + c % n * cs, y = by + c / n * cs, cx = x + cs / 2.f, cy = y + cs / 2.f;
		box(x, y, cs, cs, RGB(REGCOL[regOf(p, c)]));
		box(x + cs - 1, y, 1, cs, RGBA(INKHEX, 70));
		box(x, y + cs - 1, cs, 1, RGBA(INKHEX, 70));
		if (hint.active) {
			if (hint.elim[c]) box(x, y, cs, cs, RGBA(0xE02020, 150));
			else if (hint.focus[c]) box(x, y, cs, cs, RGBA(0xFFFFFF, 90 + 60 * sinf(now * 6)));
			else box(x, y, cs, cs, RGBA(INKHEX, 90));
		}
		if (c == g.missCell && g.mark[c] != M_CAT) { // the player now knows a cat goes here
			if (now - missAt < .8) box(x, y, cs, cs, RGBA(0xE02020, 200 * (1 - (now - missAt) / .8)));
			for (int i = 0; i < 2; i++) { box(x + 2, y + 2 + i * (cs - 6), cs - 5, 2, RGB(0xD64545)); box(x + 2 + i * (cs - 7), y + 2, 2, cs - 4, RGB(0xD64545)); }
		}
		if (g.mark[c] == M_CAT) {
			float s = 1;
			if (c == animCell && now - animAt < .35) { float t = (now - animAt) / .35; s = 1 + .35f * sinf(t * 3.14159f) * (1 - t) - .5f * (1 - t) * (1 - t); }
			float hop = g.status == ST_WON ? -fabsf(sinf((now - endAt) * 6 + c % n)) * cs * .15f : 0;
			if (gameConflict(&g, c)) box(x + 1, y + 1, cs - 2, cs - 2, RGBA(0xE02020, 170));
			sprite(base + regOf(p, c) % 4, cx, cy + hop, s);
		} else if (g.mark[c] == M_X) tinted(base + 4, cx, cy, 1, g.wrongCell == c && g.mistakes ? RGB(0xC02222) : RGBA(INKHEX, 215));
		else if (g.rules.autoX && gameCovered(&g, c)) tinted(base + 4, cx, cy, .7f, RGBA(INKHEX, 95));
	}
	for (int c = 0; c < n * n; c++) { // thick lines between regions
		float x = X + c % n * cs, y = by + c / n * cs;
		if (c % n < n - 1 && p->reg[c] != p->reg[c + 1]) box(x + cs - 2, y - 1, 3, cs + 2, INK);
		if (c / n < n - 1 && p->reg[c] != p->reg[c + n]) box(x - 1, y + cs - 2, cs + 2, 3, INK);
	}
	if (hint.active && hint.cell >= 0) {
		float x = X + hint.cell % n * cs, y = by + hint.cell / n * cs;
		for (int i = 0; i < 2; i++) { box(x, y + i * (cs - 3), cs, 3, RGB(0xD64545)); box(x + i * (cs - 3), y, 3, cs, RGB(0xD64545)); }
	}
	if (useCursor && g.status == ST_PLAY) {
		float x = X + curCell % n * cs, y = by + curCell / n * cs;
		for (int i = 0; i < 2; i++) { box(x - 1, y - 1 + i * (cs - 2), cs + 2, 4, INK); box(x - 1 + i * (cs - 2), y - 1, 4, cs + 2, INK); }
		for (int i = 0; i < 2; i++) { box(x, y + i * (cs - 2), cs, 2, WHITE); box(x + i * (cs - 2), y, 2, cs, WHITE); }
	}

	bool play = g.status == ST_PLAY;
	if (button(246, 10, 66, 47, LEAF, sprites_i_undo_idx, "Undo") && play) doUndo();
	if (button(246, 68, 66, 47, BUTTER, sprites_i_bulb_idx, "Hint") && play) doHint();
	bool armed = now - resetArm < 2.5;
	if (button(246, 126, 66, 47, armed ? ALERT : LILAC, sprites_i_reset_idx, armed ? "Sure?" : "Reset") && play) doReset();
	if ((button(246, 184, 66, 47, PINK, sprites_i_menu_idx, endless ? "Scores" : "Levels") || (kDown & KEY_START)) && play) { leaveGame(); return; }

	if (!play && now - endAt > 1.1) {
		bool won = g.status == ST_WON, more = level + 1 < NUM_LEVELS;
		box(0, 0, 320, 240, RGBA(INKHEX, 120));
		panel(40, 46, 240, 148, 14, CREAM);
		text(160, 56, 1.0f, won ? INK : RUST, 1, won ? "Solved!" : "Out of hearts");
		if (won && endless) {
			char b[16]; clockText(b, sizeof b, clock_());
			text(160, 90, .95f, RUST, 1, "%s", b);
			text(160, 119, .5f, SOFT, 1, newRank == 0 ? "New best time!" : newRank > 0 ? "Number %d on your list" : "%d wrong, %d hints", newRank > 0 ? newRank + 1 : g.mistakes, g.hints);
		} else if (won) for (int i = 0; i < 3; i++) {
			sprite(i < gameStars(&g) ? sprites_star_idx : sprites_star_off_idx, 118 + i * 42, 110, 1);
		} else sprite(sprites_mid_sad_idx, 162, 112, 1);
		bool a = button(54, 144, 100, 38, won ? LEAF : PEACH, -1, won ? (endless ? "New" : more ? "Next" : "Title") : "Try again");
		bool b = button(166, 144, 100, 38, LILAC, -1, endless ? "Scores" : "Levels");
		if (a || (kDown & KEY_A)) {
			if (!won) { // endless: same puzzle, and the clock goes on
				if (endless) { clearBoard(); endAt = 0; animCell = -1; say(sprites_big_normal_idx, "Same puzzle, and the clock keeps going. You can do it!"); }
				else openLevel(level, false);
			} else if (endless) startMaking();
			else if (more) openLevel(level + 1, false);
			else screen = SC_TITLE;
		} else if (b || (kDown & (KEY_B | KEY_START))) leaveGame();
	}
}

// ---- menus ---------------------------------------------------------------------------
static void drawTitle(void) {
	dotPattern(320);
	int next = sv.last;
	if (!sv.lv.active) for (int i = 0; i < NUM_LEVELS && sv.stars[next]; i++) next = (next + 1) % NUM_LEVELS;
	char b[48];
	snprintf(b, sizeof b, "%s: %s %d", sv.lv.active ? "Continue" : "Play", TIER[next / PER_TIER], next % PER_TIER + 1);
	bool a = button(40, 18, 240, 46, PEACH, -1, b) || (kDown & (KEY_A | KEY_START));
	bool lv = button(40, 76, 240, 40, LEAF, -1, "Choose a level");
	bool en = button(40, 128, 240, 40, BUTTER, -1, "Endless 10x10");
	bool hp = button(40, 182, 114, 38, LILAC, -1, "How to play");
	bool op = button(166, 182, 114, 38, PINK, -1, "Options");
	if (a) openLevel(next, sv.lv.active);
	else if (lv) { page = next / PER_PAGE; selLevel = next % PER_PAGE; screen = SC_LEVELS; }
	else if (en) { newRank = -1; screen = SC_ENDLESS; }
	else if (hp) { helpPage = 0; screen = SC_HELP; }
	else if (op) screen = SC_OPTIONS;
}

static void drawEndless(void) {
	dotPattern(320);
	bool cont = sv.en.active, go = false, fresh;
	if (cont) {
		char b[32], c[16]; clockText(c, sizeof c, sv.en.time + PENALTY * (sv.en.mistakes + sv.en.hints));
		snprintf(b, sizeof b, "Continue (%s)", c);
		go = button(40, 22, 240, 46, PEACH, -1, b) || (kDown & KEY_A);
		fresh = button(40, 82, 240, 40, BUTTER, -1, "New puzzle");
	} else fresh = button(40, 40, 240, 60, BUTTER, -1, "New puzzle") || (kDown & KEY_A);
	panel(40, 136, 240, 46, 8, CREAM);
	text(160, 141, .5f, INK, 1, "Every puzzle is new. Beat your best time!");
	text(160, 159, .5f, SOFT, 1, "Hint: +%ds   Mistake: +%ds", PENALTY, PENALTY);
	bool back = button(110, 200, 100, 28, LILAC, -1, "Back") || (kDown & KEY_B);
	if (go) openEndless();
	else if (fresh) startMaking();
	else if (back) screen = SC_TITLE;
}

static void drawMaking(void) {
	dotPattern(320);
	for (int i = 0; i < 4; i++)
		sprite(sprites_cat5_orange_idx + i, 85 + i * 50, 104 - fabsf(sinf(now * 4 - i * .7f)) * 18, 1);
	text(160, 140, .65f, INK, 1, "Making a puzzle...");
	if (button(110, 190, 100, 30, LILAC, -1, "Cancel") || (kDown & KEY_B)) { screen = SC_ENDLESS; return; }
	u64 t = osGetTime();
	do {
		if (makeEndless(sv.reg, sv.sol, &ePuz)) {
			openBoard(&ePuz, true, NULL);
			saveWrite();
			return;
		}
	} while (osGetTime() - t < 12);
}

static void drawLevels(void) {
	int tier = page * PER_PAGE / PER_TIER, first = page * PER_PAGE % PER_TIER;
	u32 col = RGB(TIERCOL[tier]);
	box(0, 0, 320, 36, col); box(0, 36, 320, 2, INK);
	text(160, 8, .7f, INK, 1, "%s %d-%d", TIER[tier], first + 1, first + PER_PAGE);
	int d = 0;
	if (button(6, 5, 40, 25, CREAM, -1, "<") || (kDown & KEY_L)) d = NUM_PAGES - 1;
	if (button(274, 5, 40, 25, CREAM, -1, ">") || (kDown & KEY_R)) d = 1;
	int open = -1;
	for (int i = 0; i < PER_PAGE; i++) {
		float x = 9 + i % 6 * 51, y = 45 + i / 6 * 32;
		int id = page * PER_PAGE + i, s = sv.stars[id], num = first + i + 1;
		if (useCursor && i == selLevel) rbox(x - 4, y - 4, 55, 35, 8, RGB(0xD64545));
		panel(x, y, 47, 27, 5, s ? col : CREAM);
		bool here = sv.lv.active && sv.last == id;
		if (s) {
			text(x + 23.5f, y - 1, .55f, INK, 1, here ? "%d ..." : "%d", num);
			for (int k = 0; k < s; k++) tinted(sprites_star_s_idx, x + 23.5f + (k - (s - 1) / 2.f) * 12, y + 20, 1, INK);
		} else text(x + 23.5f, y + 4, .6f, here ? RUST : INK, 1, here ? "%d ..." : "%d", num);
		if (hit(x, y, 47, 27)) { useCursor = false; open = i; }
	}
	bool back = button(110, 208, 100, 26, LILAC, -1, "Back") || (kDown & KEY_B);
	u32 rep = hidKeysDownRepeat();
	if (rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
		if (useCursor) {
			if (rep & KEY_LEFT) selLevel--;
			if (rep & KEY_RIGHT) selLevel++;
			if (rep & KEY_UP) selLevel -= 6;
			if (rep & KEY_DOWN) selLevel += 6;
			selLevel = (selLevel + PER_PAGE) % PER_PAGE;
		}
		useCursor = true;
	}
	if (kDown & KEY_A) { if (useCursor) open = selLevel; useCursor = true; }
	if (d) page = (page + d) % NUM_PAGES;
	else if (open >= 0) {
		int id = page * PER_PAGE + open;
		audioPlay(SND_CLICK);
		openLevel(id, sv.lv.active && sv.last == id);
	} else if (back) screen = SC_TITLE;
}

static void toggle(float y, const char *name, const char *desc, u8 *v, const char *on, const char *off) {
	text(14, y, .62f, INK, 0, "%s", name);
	text(14, y + 19, .45f, SOFT, 0, "%s", desc);
	if (button(236, y + 3, 72, 28, *v ? LEAF : LILAC, -1, *v ? on : off)) *v = !*v;
}
static void drawOptions(void) {
	panel(6, 5, 308, 186, 10, CREAM);
	toggle(8, "Hearts", "A wrong cat or X costs one of 3 hearts", &sv.hearts, "On", "Off");
	toggle(54, "Auto X", "Cross out cells blocked by a cat", &sv.autoX, "On", "Off");
	toggle(100, "Tap an X to", sv.cycle ? "Any second tap places the cat" : "Quick double-tap places the cat", &sv.cycle, "Cat", "Clear");
	u8 snd = !sv.muted;
	toggle(146, "Sound", "Meows and jingles", &snd, "On", "Off");
	sv.muted = !snd; audioMuted = sv.muted;
	if (button(110, 200, 100, 30, PEACH, -1, "Done") || (kDown & KEY_B)) { g.p = NULL; screen = SC_TITLE; }
}

static void demoCell(float x, float y, int cs, u32 col, int what) {
	box(x, y, cs, cs, INK); box(x + 1, y + 1, cs - 2, cs - 2, RGB(col));
	if (what == 1) tinted(sprites_x5_idx, x + cs / 2.f, y + cs / 2.f, .8f, RGBA(INKHEX, 200));
	if (what == 2) sprite(sprites_cat6_orange_idx, x + cs / 2.f, y + cs / 2.f, 1);
	if (what == 3) { box(x + 1, y + 1, cs - 2, cs - 2, RGBA(0xE02020, 150)); sprite(sprites_cat6_gray_idx, x + cs / 2.f, y + cs / 2.f, 1); }
}
static void drawHelp(void) {
	dotPattern(320);
	const int cs = 38;
	if (helpPage == 2) {
		for (int i = 0; i < 3; i++) {
			demoCell(52 + i * 89, 66, cs, REGCOL[5], i);
			text(71 + i * 89, 112, .6f, INK, 1, i == 0 ? "Empty" : i == 1 ? "X" : "Cat");
			if (i < 2) text(116 + i * 89, 72, .8f, RUST, 1, ">");
		}
	} else {
		// a solved 4x4, a touching pair, or a deduction
		static const char *R = "aabbacbbccdbcddd";
		static const u8 W[3][16] = {{1,2,1,1, 1,1,1,2, 2,1,1,1, 1,1,2,1}, {0,0,0,0, 0,2,0,0, 0,0,3,0, 0,0,0,0}, {1,2,1,1, 1,1,1,0, 0,1,0,0, 0,1,0,0}};
		const u8 *m = W[helpPage == 3 ? 2 : helpPage];
		for (int c = 0; c < 16; c++) demoCell(84 + c % 4 * cs, 18 + c / 4 * cs, cs, REGCOL[(R[c] - 'a') * 2 + 1], m[c]);
	}
	bool pv = button(14, 194, 86, 34, LILAC, -1, helpPage ? "Back" : "Close") || (kDown & (KEY_B | KEY_LEFT | KEY_L));
	bool nx = button(220, 194, 86, 34, LEAF, -1, helpPage < 3 ? "Next" : "Done") || (kDown & (KEY_A | KEY_RIGHT | KEY_R));
	text(160, 201, .6f, INK, 1, "%d / 4", helpPage + 1);
	if (pv && helpPage-- == 0) { helpPage = 0; screen = SC_TITLE; }
	else if (nx && ++helpPage == 4) { helpPage = 3; screen = SC_TITLE; }
}

int main(void) {
	gfxInitDefault();
	romfsInit();
	cfguInit();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();
	top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	sheet = C2D_SpriteSheetLoad("romfs:/gfx/sprites.t3x");
	font = C2D_FontLoad("romfs:/font.bcfnt");
	tbuf = C2D_TextBufNew(4096);
	if (!sheet || !font) svcBreak(USERBREAK_PANIC);
	saveLoad();
	aptHookCookie hook;
	aptHook(&hook, onApt, NULL);
	audioMuted = sv.muted;
	audioInit();
	hidSetRepeatParameters(16, 6);
	mood = sprites_big_normal_idx;
	u64 t0 = osGetTime();
	double prev = 0;

	while (aptMainLoop()) {
		hidScanInput();
		kDown = hidKeysDown(); kHeld = hidKeysHeld();
		tpPrev = tp;
		if (kHeld & KEY_TOUCH) hidTouchRead(&tp);
		touchDown = kDown & KEY_TOUCH;
		if (touchDown) tpPrev = tp;
		now = (osGetTime() - t0) / 1000.0 + 10;
		double dt = now - prev; prev = now;
		if (screen == SC_GAME && g.status == ST_PLAY && dt < 1) g.time += dt; // ignore time spent asleep

		C2D_TextBufClear(tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(bot, MINT);
		C2D_SceneBegin(bot);
		switch (screen) {
			case SC_TITLE: drawTitle(); break;
			case SC_LEVELS: drawLevels(); break;
			case SC_GAME: drawGame(); break;
			case SC_OPTIONS: drawOptions(); break;
			case SC_HELP: drawHelp(); break;
			case SC_ENDLESS: drawEndless(); break;
			case SC_MAKING: drawMaking(); break;
		}
		drawTop();
		C3D_FrameEnd(0);
	}
	aptUnhook(&hook);
	saveWrite();
	audioExit();
	C2D_TextBufDelete(tbuf);
	C2D_FontFree(font);
	C2D_SpriteSheetFree(sheet);
	C2D_Fini();
	C3D_Fini();
	cfguExit();
	romfsExit();
	gfxExit();
	return 0;
}
