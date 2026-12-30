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
#include "music.h"
#include <stddef.h>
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

enum { SC_TITLE, SC_LEVELS, SC_GAME, SC_OPTIONS, SC_HELP, SC_ENDLESS, SC_MAKING, SC_JUKEBOX };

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
	u8 song, musicOff, order, volume; // added in version 4
} Save;
#define SAVE3_SIZE ((offsetof(Save, song) + 3) & ~3u) // versions 2 and 3 stop before the music settings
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
	sv.version = 4;
	sv.hearts = 1;
	sv.volume = 1;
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
	bool v3 = (b.v1.version == 2 || b.v1.version == 3) && got == SAVE3_SIZE;
	if ((v3 || (b.v1.version == 4 && got == sizeof(Save))) && b.now.last >= 0 && b.now.last < NUM_LEVELS) {
		sv = b.now;
		if (sv.version == 2) sv.autoX = 0; // X marks became the player's job
		if (v3) { sv.song = sv.musicOff = sv.order = 0; sv.volume = 1; }
		sv.version = 4;
		if (sv.song >= NUM_TRACKS) sv.song = 0;
		if (sv.order >= NUM_ORDERS) sv.order = 0;
		if (sv.volume >= NUM_VOLUMES) sv.volume = 1;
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
static int jukeFrom, jukeSel;  // the screen to go back to, and the song under the cursor
static double now, animAt, wrongAt, endAt, resetArm;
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
	sv.song = musicTrack; sv.musicOff = musicPaused; sv.order = musicOrder;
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

static void openJukebox(void) {
	jukeFrom = screen; jukeSel = musicTrack;
	g.strokeMode = -1;         // the finger that comes back must not draw on the board
	screen = SC_JUKEBOX;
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
	}
	hint.active = false;
	animCell = -1; wrongAt = -9; endAt = 0; resetArm = -9; curCell = 0; newRank = -1;
	say(sprites_big_normal_idx, resume ? "Welcome back! Your board is just how you left it."
		: endless ? "The clock is ticking! Hints and wrong cats each add 30 seconds."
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
// The colorful jukebox button.
static bool jukeButton(float x, float y, float w, float h) {
	bool p = button(x, y, w, h, CREAM, -1, "");
	sprite(sprites_juke_s_idx, x + w / 2, y + h / 2 - 7 + (musicPaused ? 0 : sinf(now * 5) * 1.2f), 1);
	text(x + w / 2, y + h / 2 + 5, .5f, INK, 1, "Jukebox");
	return p || (kDown & KEY_SELECT);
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
static void drawTopJukebox(void) {
	const Track *t = &TRACKS[musicTrack];
	bool on = !musicPaused && musicWorks();
	float beat = on ? now * 5.5f : 0;
	sprite(sprites_juke_idx, 78, 88, 1);
	// the record turns and the lights run around the arch
	for (int i = 0; i < 2; i++) C2D_DrawCircleSolid(78 + cosf(beat * .4f + i * 3.1416f) * 9, 75 + sinf(beat * .4f + i * 3.1416f) * 9, 0.5f, 2, CREAM);
	static const u32 L[] = {0xF07F7F, 0x9BDDB0, 0x7F9DF0, 0xFFFFFF};
	for (int i = 0; i < 9; i++) {
		float a = 3.1416f * (1 + i / 8.f);
		C2D_DrawCircleSolid(78 + cosf(a) * 40, 78 + sinf(a) * 40, 0.5f, 3.2f, RGB(L[(i + (int)(beat / 3)) % 4]));
	}
	if (on) for (int i = 0; i < 3; i++) { // notes float up
		float k = fmodf(now * .35f + i / 3.f, 1);
		tinted(sprites_i_note_idx, 24 + i * 52 + sinf(k * 9 + i) * 6, 70 - k * 62, .9f, RGBA(INKHEX, (int)(200 * (1 - k))));
	}
	sprite(on ? sprites_mid_cream_idx : sprites_mid_gray_idx, 352 + sinf(beat) * 4, 128 - fabsf(sinf(beat)) * 5, 1);
	panel(150, 12, 238, 74, 12, WHITE);
	text(162, 16, .5f, RUST, 0, !musicWorks() ? "No sound" : on ? "Now playing" : "Paused");
	text(162, 31, .75f, INK, 0, "%s", t->title);
	text(162, 58, .55f, SOFT, 0, "by %s", t->artist);
	if (musicWorks()) {
		float pos, len; char a[16], b[16];
		musicClock(&pos, &len);
		clockText(a, sizeof a, pos); clockText(b, sizeof b, len);
		rbox(154, 108, 150, 10, 5, INK);
		float w = len > 0 ? 146 * fminf(1, pos / len) : 0;
		rbox(156, 110, 146, 6, 3, CREAM);
		if (w > 6) rbox(156, 110, w, 6, 3, RGB(0xEE8093));
		text(156, 121, .5f, INK, 0, "%s", a);
		text(302 - textW(b, .5f), 121, .5f, INK, 0, "%s", b);
	} else wrapped(154, 94, 156, .45f, INK, "On a 3DS, open Rosalina (L + Down + Select), then Miscellaneous options, Dump DSP firmware.");
	rbox(0, 178, 400, 62, 0, CREAM); box(0, 176, 400, 2, INK);
	char c[96]; snprintf(c, sizeof c, "%s by %s | %s", t->title, t->artist, t->bySa ? "https://purrplecat.com" : "freemusicarchive.org/music/holiznacc0");
	text(200, 180, .46f, INK, 1, "%s", c);
	text(200, 193, .46f, INK, 1, t->bySa ? "Music promoted by https://www.free-stock-music.com" : "From the album \"Lo-Fi And Chill\", shared with everyone. Thank you!");
	text(200, 206, .46f, INK, 1, t->bySa ? "Creative Commons Attribution-ShareAlike 3.0 Unported (CC BY-SA 3.0)" : "Creative Commons Zero (CC0 1.0)");
	text(200, 219, .46f, SOFT, 1, t->bySa ? "https://creativecommons.org/licenses/by-sa/3.0/deed.en_US" : "https://creativecommons.org/publicdomain/zero/1.0/");
}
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
	} else if (screen == SC_JUKEBOX) {
		drawTopJukebox();
	} else if (screen == SC_HELP) {
		static const char *H[] = {
			"Give every color exactly one cat. Every row and every column gets exactly one cat too.",
			"Cats need their space! No cat may sit in the 8 cells around another cat, not even corner to corner.",
			"Tap: X    Double-tap: cat\nTap again: clear\nSwipe: many X marks\nD-pad + A works too.",
			"A wrong cat costs a heart. You never have to guess, so look for the next sure step. Stuck? Tap Hint!"};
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
		case EV_LOST:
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

static void doHint(void) {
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
			onEvent(gameTouch(&g, c, now), c);
		} else if (touchDown) g.strokeMode = -1;
		else if (kHeld & KEY_TOUCH) { // swipe: visit every cell between the two samples
			int dx = tp.px - tpPrev.px, dy = tp.py - tpPrev.py, k = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) / 4 + 1;
			for (int i = 1; i <= k; i++)
				if ((c = cellAt(tpPrev.px + dx * i / (float)k, tpPrev.py + dy * i / (float)k, bx, by, cs, n)) >= 0) {
					int ev = gameSwipe(&g, c);
					if (ev) onEvent(ev, c);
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
		if (kDown & KEY_A) { if (useCursor) onEvent(gameTouch(&g, curCell, now), curCell); useCursor = true; }
		if (kDown & KEY_B) doUndo();
		if (kDown & KEY_X) doHint();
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
	if (button(246, 6, 66, 40, LEAF, sprites_i_undo_idx, "Undo") && play) doUndo();
	if (button(246, 53, 66, 40, BUTTER, sprites_i_bulb_idx, "Hint") && play) doHint();
	bool armed = now - resetArm < 2.5;
	if (button(246, 100, 66, 40, armed ? ALERT : LILAC, sprites_i_reset_idx, armed ? "Sure?" : "Reset") && play) doReset();
	if (jukeButton(246, 194, 66, 40) && play) { openJukebox(); return; }
	if ((button(246, 147, 66, 40, PINK, sprites_i_menu_idx, endless ? "Scores" : "Levels") || (kDown & KEY_START)) && play) { leaveGame(); return; }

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
	bool hp = button(40, 181, 72, 44, LILAC, sprites_i_help_idx, "How to");
	bool jk = jukeButton(124, 181, 72, 44);
	bool op = button(208, 181, 72, 44, PINK, sprites_i_gear_idx, "Options");
	if (a) openLevel(next, sv.lv.active);
	else if (lv) { page = next / PER_PAGE; selLevel = next % PER_PAGE; screen = SC_LEVELS; }
	else if (en) { newRank = -1; screen = SC_ENDLESS; }
	else if (hp) { helpPage = 0; screen = SC_HELP; }
	else if (jk) openJukebox();
	else if (op) screen = SC_OPTIONS;
}

static void drawJukebox(void) {
	dotPattern(320);
	int pick = -1;
	u32 rep = hidKeysDownRepeat();
	if (rep & (KEY_UP | KEY_DOWN)) {
		if (useCursor) jukeSel = (jukeSel + (rep & KEY_DOWN ? 1 : NUM_TRACKS - 1)) % NUM_TRACKS;
		useCursor = true;
	}
	for (int i = 0; i < NUM_TRACKS; i++) {
		const Track *t = &TRACKS[i];
		float y = 7 + i * 29;
		bool cur = i == musicTrack;
		if (useCursor && i == jukeSel) rbox(4, y - 4, 312, 31, 8, RGB(0xD64545));
		panel(8, y, 304, 23, 6, cur ? BUTTER : CREAM);
		if (cur) sprite(sprites_cat8_orange_idx + i % 4, 23, y + 11 - (musicPaused ? 0 : fabsf(sinf(now * 5.5f)) * 3), .9f);
		else tinted(sprites_i_note_idx, 23, y + 12, .7f, SOFT);
		text(40, y + 2, .6f, INK, 0, "%s", t->title);
		text(302 - textW(t->artist, .5f), y + 5, .5f, SOFT, 0, "%s", t->artist);
		if (hit(8, y, 304, 23)) { useCursor = false; pick = i; }
	}
	if (kDown & KEY_A) { pick = useCursor ? jukeSel : musicTrack; useCursor = true; }
	if (pick >= 0) {
		if (pick == musicTrack) musicPause(!musicPaused);
		else musicPlay(pick);
	}
	static const char *ORDER[NUM_ORDERS] = {"In order", "Shuffle", "One song"}, *VOLUME[NUM_VOLUMES] = {"Low", "Mid", "High"};
	static const int OICON[NUM_ORDERS] = {sprites_i_order_idx, sprites_i_shuffle_idx, sprites_i_repeat_idx};
	bool prev = button(8, 189, 40, 44, LEAF, sprites_i_prev_idx, "Prev") || (kDown & KEY_L);
	bool play = button(56, 189, 48, 44, PEACH, musicPaused ? sprites_i_play_idx : sprites_i_pause_idx, musicPaused ? "Play" : "Pause") || (kDown & KEY_START);
	bool next = button(112, 189, 40, 44, LEAF, sprites_i_next_idx, "Next") || (kDown & KEY_R);
	bool ord = button(160, 189, 62, 44, LILAC, OICON[musicOrder], ORDER[musicOrder]) || (kDown & KEY_X);
	bool vol = button(230, 189, 36, 44, BUTTER, sprites_i_volume_idx, VOLUME[sv.volume]) || (kDown & KEY_Y);
	bool back = button(274, 189, 38, 44, PINK, sprites_i_back_idx, "Back") || (kDown & (KEY_B | KEY_SELECT));
	if (prev || next) { musicSkip(next ? 1 : -1); jukeSel = musicTrack; }
	else if (play) musicPause(!musicPaused);
	else if (ord) musicOrder = (musicOrder + 1) % NUM_ORDERS;
	else if (vol) { sv.volume = (sv.volume + 1) % NUM_VOLUMES; musicVolume(sv.volume); }
	else if (back) { screen = jukeFrom; saveWrite(); }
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
	text(160, 159, .5f, SOFT, 1, "Hint: +%ds   Wrong cat: +%ds", PENALTY, PENALTY);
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
	toggle(8, "Hearts", "A wrong cat costs one of 3 hearts", &sv.hearts, "On", "Off");
	toggle(54, "Auto X", "Cross out cells blocked by a cat", &sv.autoX, "On", "Off");
	toggle(100, "Tap an X to", sv.cycle ? "Any second tap places the cat" : "Quick double-tap places the cat", &sv.cycle, "Cat", "Clear");
	u8 snd = !sv.muted;
	toggle(146, "Sound effects", "Meows and jingles", &snd, "On", "Off");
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
	musicInit();
	musicTrack = sv.song; musicOrder = sv.order;
	musicVolume(sv.volume);
	if (!sv.musicOff) musicPlay(sv.song);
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

		musicUpdate();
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
			case SC_JUKEBOX: drawJukebox(); break;
		}
		drawTop();
		C3D_FrameEnd(0);
	}
	aptUnhook(&hook);
	saveWrite();
	musicExit();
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
