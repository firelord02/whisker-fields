#include "shim/citro2d.h"
#undef rename
#include <emscripten.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>

int webDummy;
static C3D_RenderTarget targets[2] = {0, 1};

// ---- drawing: everything goes to W.*, defined in page.html ----
EM_JS(void, jsClear, (int s, u32 c), { W.clear(s, c >>> 0); });
EM_JS(void, jsScene, (int s), { W.g = W.ctx[s]; });
EM_JS(void, jsRect, (float x, float y, float w, float h, u32 c), { W.rect(x, y, w, h, c >>> 0); });
EM_JS(void, jsCircle, (float x, float y, float r, u32 c), { W.circle(x, y, r, c >>> 0); });
EM_JS(void, jsTri, (float a, float b, float c, float d, float e, float f, u32 k), { W.tri(a, b, c, d, e, f, k >>> 0); });
EM_JS(void, jsImage, (int i, float x, float y, float s, int tint, u32 c), { W.image(i, x, y, s, tint, c >>> 0); });
EM_JS(int, jsImageSize, (int i), { return W.img[i].width << 16 | W.img[i].height; });
EM_JS(float, jsTextWidth, (const char *s, float sc), { return W.textWidth(UTF8ToString(s), sc); });
EM_JS(void, jsText, (const char *s, float x, float y, float sc, u32 c, int center, float wrap), { W.text(UTF8ToString(s), x, y, sc, c >>> 0, center, wrap); });
EM_ASYNC_JS(void, jsFrame, (void), { await new Promise(requestAnimationFrame); });
EM_JS(int, jsKeys, (int what), { return W.keys(what); });
EM_JS(void, jsSound, (const s16 *p, int n), { W.sound(HEAP16.slice(p >> 1, (p >> 1) + n)); });
EM_JS(void, jsStore, (const u8 *p, int n), { W.store(HEAPU8.slice(p, p + n)); });
EM_JS(int, jsLoad, (u8 *p, int max), { const d = W.load(); if (!d || d.length > max) return 0; HEAPU8.set(d, p); return d.length; });

C3D_RenderTarget *C2D_CreateScreenTarget(int screen, int side) { (void)side; return &targets[screen]; }
void C2D_TargetClear(C3D_RenderTarget *t, u32 c) { jsClear(*t, c); }
void C2D_SceneBegin(C3D_RenderTarget *t) { jsScene(*t); }
void C3D_FrameEnd(int f) { (void)f; jsFrame(); }
void C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) { (void)z; jsRect(x, y, w, h, c); }
void C2D_DrawCircleSolid(float x, float y, float z, float r, u32 c) { (void)z; jsCircle(x, y, r, c); }
void C2D_DrawTriangle(float x0, float y0, u32 c0, float x1, float y1, u32 c1, float x2, float y2, u32 c2, float z) {
	(void)c1; (void)c2; (void)z; jsTri(x0, y0, x1, y1, x2, y2, c0);
}
C2D_Image C2D_SpriteSheetGetImage(C2D_SpriteSheet s, int i) {
	static Tex3DS_SubTexture st[96];
	(void)s;
	int wh = jsImageSize(i);
	st[i] = (Tex3DS_SubTexture){wh >> 16, wh & 0xFFFF, i};
	return (C2D_Image){&st[i]};
}
void C2D_DrawImageAt(C2D_Image im, float x, float y, float z, const C2D_ImageTint *t, float sx, float sy) {
	(void)z; (void)sy; jsImage(im.subtex->id, x, y, sx, t != NULL, t ? t->col : 0);
}
static char pool[16384];
static size_t used;
void webTextClear(void) { used = 0; }
void C2D_TextFontParse(C2D_Text *t, C2D_Font f, C2D_TextBuf b, const char *s) {
	(void)f; (void)b;
	size_t n = strlen(s) + 1;
	if (used + n > sizeof pool) { t->s = ""; return; }
	t->s = memcpy(pool + used, s, n);
	used += n;
}
void C2D_TextGetDimensions(const C2D_Text *t, float sx, float sy, float *w, float *h) { *w = jsTextWidth(t->s, sx); *h = 30 * sy; }
void C2D_DrawText(const C2D_Text *t, u32 flags, float x, float y, float z, float sx, double sy, ...) {
	(void)z; (void)sy;
	va_list a; va_start(a, sy);
	u32 col = va_arg(a, u32);
	float wrap = flags & C2D_WordWrap ? va_arg(a, double) : 0;
	va_end(a);
	jsText(t->s, x, y, sx, col, !!(flags & C2D_AlignCenter), wrap);
}

// ---- input ----
static u32 down, held, repeat, heldBefore;
static double nextRepeat;
static u32 repDelay = 16, repEvery = 6;
void hidSetRepeatParameters(u32 d, u32 i) { repDelay = d; repEvery = i; }
void hidScanInput(void) {
	jsKeys(0);
	held = jsKeys(1); down = jsKeys(2);
	repeat = down;
	double t = emscripten_get_now();
	if (down || held != heldBefore) nextRepeat = t + repDelay * 1000. / 60;
	else if (held && t >= nextRepeat) { repeat = held; nextRepeat = t + repEvery * 1000. / 60; }
	heldBefore = held;
}
u32 hidKeysDown(void) { return down; }
u32 hidKeysHeld(void) { return held; }
u32 hidKeysDownRepeat(void) { return repeat; }
void hidTouchRead(touchPosition *t) { t->px = jsKeys(3); t->py = jsKeys(4); }

// ---- system ----
u64 osGetTime(void) { return (u64)emscripten_get_now(); }
static void (*hookFn)(APT_HookType, void *);
static void *hookArg;
void aptHook(aptHookCookie *c, void (*fn)(APT_HookType, void *), void *arg) { (void)c; hookFn = fn; hookArg = arg; }
EMSCRIPTEN_KEEPALIVE void webSuspend(void) { if (hookFn) hookFn(APTHOOK_ONSUSPEND, hookArg); }
void ndspChnWaveBufAdd(int c, ndspWaveBuf *b) { (void)c; jsSound(b->data_vaddr, b->nsamples); }

#define SAVE "sdmc:/3ds/whisker-fields/save.dat"
Result romfsInit(void) {
	static u8 buf[4096];
	mkdir("sdmc:", 0777); mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/whisker-fields", 0777);
	int n = jsLoad(buf, sizeof buf);
	FILE *f = n ? fopen(SAVE, "wb") : NULL;
	if (f) { fwrite(buf, 1, n, f); fclose(f); }
	return 0;
}
int webRename(const char *from, const char *to) {
	static u8 buf[4096];
	int r = rename(from, to);
	FILE *f = fopen(to, "rb");
	if (f) { jsStore(buf, fread(buf, 1, sizeof buf, f)); fclose(f); }
	return r;
}
