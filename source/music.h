#pragma once
#include <stdbool.h>
typedef struct { const char *title, *artist, *file; bool bySa; } Track; // bySa: CC BY-SA 3.0, otherwise CC0
#define NUM_TRACKS 6
extern const Track TRACKS[NUM_TRACKS];
enum { ORDER_ALL, ORDER_SHUFFLE, ORDER_ONE, NUM_ORDERS };
#define NUM_VOLUMES 3

void musicInit(void);
void musicExit(void);
void musicPlay(int track);      // from the start
void musicPause(bool pause);    // resuming with nothing loaded starts musicTrack
void musicSkip(int step);       // +1 or -1; follows shuffle when going forward
void musicVolume(int v);
void musicUpdate(void);         // once per frame: moves on when a song ends
void musicClock(float *pos, float *total); // seconds
bool musicWorks(void);
extern int musicTrack, musicOrder;
extern bool musicPaused;
