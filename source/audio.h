#pragma once
#include <stdbool.h>
enum { SND_TICK, SND_UNTICK, SND_CLICK, SND_MEOW, SND_HISS, SND_WIN, SND_LOSE, SND_COUNT };
void audioInit(void);
void audioExit(void);
void audioPlay(int snd);
extern bool audioReady, audioMuted; // ready: false without a DSP firmware dump
