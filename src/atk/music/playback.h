/* playback.h -- the seam between play.c and a platform audio backend.

	play.c renders notes into 16-bit signed mono samples and hands
	them to exactly one backend file:
		playback_ca.c	CoreAudio AudioQueue (macOS)
		playback_none.c	no audio: Open fails, play stays silent
	See revival/doc/play-sound-design.md, sections 2.5 and 2.6.
*/

#ifndef PLAYBACK_H
#define PLAYBACK_H

/* Open the device.  Called once.  Returns nonzero if sound can play. */
extern int playback_Open(void);

/* Queue nframes samples at rate Hz after whatever is already queued.
   Returns at once; the samples are copied. */
extern void playback_Submit(short *pcm, long nframes, int rate);

/* Start nframes samples now, mixed over whatever is already playing
   (a struck piano key rings with the notes before it).  Returns at
   once; the samples are copied. */
extern void playback_Overlay(short *pcm, long nframes, int rate);

/* Discard everything playing or queued. */
extern void playback_Stop(void);

/* Block until everything queued has played. */
extern void playback_Wait(void);

#endif /* PLAYBACK_H */
