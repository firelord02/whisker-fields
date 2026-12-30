// Small synthesized sound effects. Silent when the console has no DSP firmware dump.
#include "audio.h"
#include <3ds.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define RATE 22050
#define PI2 6.2831853f
bool audioReady, audioMuted;
static ndspWaveBuf wb[8];
static s16 *data[SND_COUNT];
static int len[SND_COUNT];

static float env(float t, float d, float attack) { return (t < attack ? t / attack : 1) * (1 - t / d); }

static void make(int id, float dur) {
	int n = dur * RATE;
	s16 *b = linearAlloc(n * sizeof(s16));
	if (!b) return;
	float ph = 0, lp = 0;
	for (int i = 0; i < n; i++) {
		float t = (float)i / RATE, v = 0, x = t / dur;
		switch (id) {
			case SND_TICK: ph += PI2 * (900 - 400 * x) / RATE; v = sinf(ph) * env(t, dur, .002f) * .35f; break;
			case SND_UNTICK: ph += PI2 * (500 + 300 * x) / RATE; v = sinf(ph) * env(t, dur, .002f) * .3f; break;
			case SND_CLICK: ph += PI2 * 660 / RATE; v = sinf(ph) * env(t, dur, .002f) * .35f; break;
			case SND_MEOW: {
				float f = x < .3f ? 520 + 330 * x / .3f : 850 - 420 * (x - .3f) / .7f;
				f *= 1 + .015f * sinf(PI2 * 7 * t);
				ph += PI2 * f / RATE;
				float open = sinf(x * 3.14159f); // the mouth opens, then closes
				v = (sinf(ph) + open * .7f * sinf(2 * ph) + open * .45f * sinf(3 * ph) + open * .2f * sinf(5 * ph)) * env(t, dur, .04f) * .22f;
				break;
			}
			case SND_HISS: {
				float w = (rand() % 2001 - 1000) / 1000.f;
				lp += (w - lp) * .35f;
				v = (w - lp) * env(t, dur, .03f) * .45f;
				break;
			}
			case SND_WIN: case SND_LOSE: {
				static const float up[] = {523, 659, 784, 1047}, dn[] = {440, 392, 349, 294};
				const float *f = id == SND_WIN ? up : dn;
				float step = id == SND_WIN ? .12f : .2f;
				for (int k = 0; k < 4; k++) {
					float s = t - k * step;
					if (s > 0) v += (sinf(PI2 * f[k] * s) + .3f * sinf(PI2 * 2 * f[k] * s)) * expf(-5 * s) * .2f;
				}
				v *= 1 - x * x;
			}
		}
		b[i] = (s16)(fmaxf(-1, fminf(1, v)) * 32000);
	}
	DSP_FlushDataCache(b, n * sizeof(s16));
	data[id] = b; len[id] = n;
}

void audioInit(void) {
	if (R_FAILED(ndspInit())) return;
	audioReady = true;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	static const float dur[SND_COUNT] = {.05f, .05f, .06f, .5f, .4f, 1.1f, 1.3f};
	for (int i = 0; i < SND_COUNT; i++) make(i, dur[i]);
	float mix[12] = {.8f, .8f};
	for (int c = 0; c < 8; c++) {
		ndspChnReset(c);
		ndspChnSetInterp(c, NDSP_INTERP_LINEAR);
		ndspChnSetRate(c, RATE);
		ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16);
		ndspChnSetMix(c, mix);
	}
}

void audioPlay(int s) {
	static int next;
	if (!audioReady || audioMuted || !data[s]) return;
	int c = next++ & 7;
	ndspChnWaveBufClear(c);
	memset(&wb[c], 0, sizeof wb[c]);
	wb[c].data_vaddr = data[s];
	wb[c].nsamples = len[s];
	ndspChnWaveBufAdd(c, &wb[c]);
}

void audioExit(void) {
	if (!audioReady) return;
	ndspExit();
	for (int i = 0; i < SND_COUNT; i++) if (data[i]) linearFree(data[i]);
}
