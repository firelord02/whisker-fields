// Lofi jukebox. The 3DS streams Ogg Opus from romfs on its own thread; the laptop version uses an <audio> element.
#include "music.h"
#include "audio.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const Track TRACKS[NUM_TRACKS] = { // web/build.py reads the file names from here
	{"Field Of Fireflies", "Purrple Cat", "fireflies", true},
	{"Wishing Well", "Purrple Cat", "wishing-well", true},
	{"Gentle Breeze", "Purrple Cat", "gentle-breeze", true},
	{"Morning Coffee", "HoliznaCC0", "morning-coffee", false},
	{"Glad To Be Stuck Inside", "HoliznaCC0", "stuck-inside", false},
	{"Vintage", "HoliznaCC0", "vintage", false},
};
int musicTrack, musicOrder;
bool musicPaused = true;
static bool loaded;
static const float VOL[NUM_VOLUMES] = {.3f, .6f, 1};

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
EM_JS(void, platPlay, (int i), { W.music.play(i); });
EM_JS(void, platPause, (int p), { W.music.pause(p); });
EM_JS(void, platVolume, (float v), { W.music.el.volume = v * .8; });
EM_JS(int, platEnded, (void), { return W.music.el.ended; });
EM_JS(int, platWorks, (void), { return !W.music.broken; });
EM_JS(float, platClock, (int total), { return (total ? W.music.el.duration : W.music.el.currentTime) || 0; });
static void platInit(void) {}
static void platExit(void) {}
#else
#include <opusfile.h>
#define CHAN 8                   // sound effects use 0-7
#define BUFS 4
#define SAMPLES (48000 / 10)     // per buffer
static ndspWaveBuf wb[BUFS];
static s16 *pcm;
static Thread thread;
static LightEvent wake;
static volatile bool quit;
static volatile int want, wantId, endedId; // song to play; the id changes with every request
static volatile float posSec, totalSec;

static void onFrame(void *arg) { (void)arg; LightEvent_Signal(&wake); }

static void stream(void *arg) {
	(void)arg;
	OggOpusFile *f = NULL;
	int id = 0;
	bool drained = false;        // the decoder reached the end of the song
	while (!quit) {
		if (id != wantId) {
			id = wantId;
			ndspChnWaveBufClear(CHAN);
			memset(wb, 0, sizeof wb);
			for (int i = 0; i < BUFS; i++) { wb[i].data_pcm16 = pcm + i * SAMPLES * 2; wb[i].status = NDSP_WBUF_DONE; }
			if (f) op_free(f);
			char path[64];
			snprintf(path, sizeof path, "romfs:/music/%s.opus", TRACKS[want].file);
			f = op_open_file(path, NULL);
			posSec = 0; totalSec = f ? op_pcm_total(f, -1) / 48000.f : 0;
			drained = false;
		}
		int busy = 0;
		for (int i = 0; i < BUFS && f; i++) {
			if (wb[i].status != NDSP_WBUF_DONE) { busy++; continue; }
			if (drained) continue;
			int n = 0;
			while (n < SAMPLES) {
				int r = op_read_stereo(f, wb[i].data_pcm16 + n * 2, (SAMPLES - n) * 2);
				if (r == OP_HOLE) continue;
				if (r <= 0) { drained = true; break; }
				n += r;
			}
			if (!n) continue;
			DSP_FlushDataCache(wb[i].data_pcm16, n * 4);
			wb[i].nsamples = n;
			ndspChnWaveBufAdd(CHAN, &wb[i]);
			posSec = op_pcm_tell(f) / 48000.f;
			busy++;
		}
		if (drained && !busy) endedId = id;
		LightEvent_Wait(&wake);
	}
	if (f) op_free(f);
}
static void platInit(void) { // audioInit has started ndsp, unless there is no DSP firmware
	if (!audioReady) return;
	pcm = linearAlloc(BUFS * SAMPLES * 4);
	if (!pcm) return;
	ndspChnReset(CHAN);
	ndspChnSetInterp(CHAN, NDSP_INTERP_LINEAR);
	ndspChnSetRate(CHAN, 48000);
	ndspChnSetFormat(CHAN, NDSP_FORMAT_STEREO_PCM16);
	LightEvent_Init(&wake, RESET_ONESHOT);
	ndspSetCallback(onFrame, NULL);
	s32 pr = 0x30;
	svcGetThreadPriority(&pr, CUR_THREAD_HANDLE);
	thread = threadCreate(stream, NULL, 64 * 1024, pr > 0x19 ? pr - 1 : 0x18, -2, false); // just above the drawing, so songs never stutter
	if (!thread) ndspSetCallback(NULL, NULL);
}
static void platExit(void) {
	if (thread) {
		quit = true;
		LightEvent_Signal(&wake);
		threadJoin(thread, U64_MAX);
		threadFree(thread);
		ndspSetCallback(NULL, NULL);
		ndspChnWaveBufClear(CHAN);
	}
	thread = NULL;
}
static void platPlay(int i) {
	if (!thread) return;
	want = i; wantId++;
	LightEvent_Signal(&wake);
}
static void platPause(int p) { if (thread) ndspChnSetPaused(CHAN, p); }
static void platVolume(float v) {
	float mix[12] = {v * .8f, v * .8f};
	if (thread) ndspChnSetMix(CHAN, mix);
}
static int platEnded(void) { return thread && endedId == wantId; }
static int platWorks(void) { return thread != NULL; }
static float platClock(int total) { return total ? totalSec : posSec; }
#endif

void musicInit(void) { platInit(); }
void musicExit(void) { platExit(); }
bool musicWorks(void) { return platWorks(); }
void musicVolume(int v) { platVolume(VOL[v]); }
void musicPlay(int t) {
	musicTrack = t; musicPaused = false; loaded = true;
	platPlay(t);
	platPause(0);
}
void musicPause(bool p) {
	if (!p && !loaded) { musicPlay(musicTrack); return; }
	musicPaused = p;
	platPause(p);
}
void musicSkip(int step) {
	int t = (musicTrack + step + NUM_TRACKS) % NUM_TRACKS;
	if (step > 0 && musicOrder == ORDER_SHUFFLE) t = (musicTrack + 1 + (unsigned)(svcGetSystemTick() >> 4) % (NUM_TRACKS - 1)) % NUM_TRACKS;
	musicPlay(t);
}
void musicUpdate(void) {
	if (!loaded || musicPaused || !platEnded()) return;
	if (musicOrder == ORDER_ONE) musicPlay(musicTrack);
	else musicSkip(1);
}
void musicClock(float *pos, float *total) { *pos = platClock(0); *total = platClock(1); }
