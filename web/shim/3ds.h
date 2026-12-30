// Browser stand-in for the parts of libctru, citro2d and citro3d the game uses,
// so the laptop version runs the same source files as the 3DS version.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int16_t s16; typedef int32_t Result;
#define R_FAILED(r) ((r) < 0)
#define BIT(n) (1u << (n))
enum {
	KEY_A = BIT(0), KEY_B = BIT(1), KEY_SELECT = BIT(2), KEY_START = BIT(3), KEY_RIGHT = BIT(4), KEY_LEFT = BIT(5),
	KEY_UP = BIT(6), KEY_DOWN = BIT(7), KEY_R = BIT(8), KEY_L = BIT(9), KEY_X = BIT(10), KEY_Y = BIT(11), KEY_TOUCH = BIT(20)
};
typedef struct { u16 px, py; } touchPosition;
void hidScanInput(void);
u32 hidKeysDown(void), hidKeysHeld(void), hidKeysDownRepeat(void);
void hidTouchRead(touchPosition *t);
void hidSetRepeatParameters(u32 delay, u32 interval);

typedef enum { APTHOOK_ONSUSPEND, APTHOOK_ONRESTORE, APTHOOK_ONSLEEP } APT_HookType;
typedef struct { int unused; } aptHookCookie;
void aptHook(aptHookCookie *c, void (*fn)(APT_HookType, void *), void *arg);
static inline void aptUnhook(aptHookCookie *c) { (void)c; }
static inline bool aptMainLoop(void) { return true; }
u64 osGetTime(void);
#define svcGetSystemTick() ((u64)(rand()))
static inline void gfxInitDefault(void) {}
static inline void gfxExit(void) {}
Result romfsInit(void);
static inline void romfsExit(void) {}
static inline void cfguInit(void) {}
static inline void cfguExit(void) {}
#define USERBREAK_PANIC 0
#define svcBreak(r) abort()

// Saves live in memory, then get copied to the browser's storage.
int webRename(const char *from, const char *to);
#define rename webRename

typedef struct { const void *data_vaddr; u32 nsamples; } ndspWaveBuf;
#define NDSP_OUTPUT_STEREO 0
#define NDSP_INTERP_LINEAR 0
#define NDSP_FORMAT_MONO_PCM16 0
#define ndspInit() 0
#define ndspExit() ((void)0)
#define ndspSetOutputMode(m) ((void)0)
#define ndspChnReset(c) ((void)0)
#define ndspChnSetInterp(c, i) ((void)0)
#define ndspChnSetRate(c, r) ((void)0)
#define ndspChnSetFormat(c, f) ((void)0)
#define ndspChnSetMix(c, m) ((void)(m))
#define ndspChnWaveBufClear(c) ((void)0)
void ndspChnWaveBufAdd(int c, ndspWaveBuf *b);
#define DSP_FlushDataCache(p, n) ((void)0)
#define linearAlloc malloc
#define linearFree free
