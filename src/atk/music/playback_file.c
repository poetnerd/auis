/* playback_file.c -- test backend: samples go to files, not speakers.

	Not built by the Imakefile.  revival/tests/play-tests links it
	with play.o into a play.do of its own and puts that ahead of the
	installed one on CLASSPATH, so play can be checked with no sound.

	Submit appends 16-bit native-endian samples to the file named by
	$PLAYRAW; Overlay appends to $PLAYRAW.ovl.  With PLAYRAW unset,
	Open fails and play stays silent, as with playback_none.c.
*/

#include <stdio.h>
#include <stdlib.h>

#include <playback.h>

static void put(const char *suffix, short *pcm, long nframes)
{
	char name[1024];
	FILE *f;

	snprintf(name, sizeof(name), "%s%s", getenv("PLAYRAW"), suffix);
	if ((f = fopen(name, "ab")) == NULL)
		return;
	fwrite(pcm, sizeof(short), nframes, f);
	fclose(f);
}

int playback_Open(void)
{
	return getenv("PLAYRAW") != NULL;
}

void playback_Submit(short *pcm, long nframes, int rate)
{
	put("", pcm, nframes);
}

void playback_Overlay(short *pcm, long nframes, int rate)
{
	put(".ovl", pcm, nframes);
}

void playback_Stop(void)
{
}

void playback_Wait(void)
{
}
