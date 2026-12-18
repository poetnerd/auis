/* playbacktest.c -- drive a playback backend with silence.

	Not built by the Imakefile.  revival/tests/play-tests compiles it
	against playback_ca.o and checks the timings it prints: every
	buffer is all zeros, so nothing is heard.  Each line is
		name seconds
*/

#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

#include <playback.h>

#define RATE 44100

static double now(void)
{
	struct timeval t;

	gettimeofday(&t, NULL);
	return t.tv_sec + t.tv_usec / 1e6;
}

static void report(const char *name, double secs)
{
	printf("%s %.3f\n", name, secs);
	fflush(stdout);
}

int main(void)
{
	short *z = (short *) calloc(RATE * 3, sizeof(short));
	double t, worst;
	int i;

	if (z == NULL || ! playback_Open()) {
		printf("open 0\n");
		return 1;
	}
	printf("open 1\n");

	/* Submit queues; Wait lasts the sound plus the backend's 0.15 s */
	playback_Submit(z, RATE * 2 + 500, RATE);	/* three one-second buffers */
	t = now(); playback_Wait(); report("submit-2s-wait", now() - t);

	/* back to back Submits are gapless: 20 x 0.1 s is 2 s */
	for (i = 0; i < 20; i++)
		playback_Submit(z, RATE / 10, RATE);
	t = now(); playback_Wait(); report("submit-20x0.1s-wait", now() - t);

	/* two 1 s Overlays ring together: about 1 s, not 2 */
	playback_Overlay(z, RATE, RATE);
	playback_Overlay(z, RATE, RATE);
	t = now(); playback_Wait(); report("overlay-2x1s-wait", now() - t);

	/* twelve fast 1 s Overlays: the oldest are cut off; each call is quick */
	worst = 0;
	for (i = 0; i < 12; i++) {
		t = now();
		playback_Overlay(z, RATE, RATE);
		t = now() - t;
		if (t > worst) worst = t;
	}
	report("overlay-12-slowest-call", worst);
	t = now(); playback_Wait(); report("overlay-12-wait", now() - t);

	/* Submit and Overlay together: about 1 s */
	playback_Submit(z, RATE, RATE);
	playback_Overlay(z, RATE, RATE);
	t = now(); playback_Wait(); report("submit-overlay-wait", now() - t);

	/* Stop discards everything: Wait returns at once */
	playback_Overlay(z, RATE * 2, RATE);
	playback_Submit(z, RATE * 2, RATE);
	playback_Stop();
	t = now(); playback_Wait(); report("stop-wait", now() - t);
	playback_Stop();	/* a second Stop is harmless */
	report("double-stop", 0.0);
	return 0;
}
