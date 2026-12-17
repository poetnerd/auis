/* playback_none.c -- backend for platforms with no audio backend yet.
	playback_Open fails, so play loads and stays silent.  */

#include <playback.h>

int playback_Open(void)
{
	return 0;
}

void playback_Submit(short *pcm, long nframes, int rate)
{
}

void playback_Overlay(short *pcm, long nframes, int rate)
{
}

void playback_Stop(void)
{
}

void playback_Wait(void)
{
}
