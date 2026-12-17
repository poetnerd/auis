/* playback_ca.c -- CoreAudio backend for play (macOS).

	Each channel is one AudioQueue output queue, 16-bit signed mono.
	Channel 0 plays what Submit gives it, back to back.  Channels 1 to
	NOVERLAY play what Overlay gives them, starting at once; the system
	mixes all running queues, so an overlaid sound rings over whatever
	is already playing.  Overlay takes an idle channel, or else cuts off
	the one that started earliest.  Queues are made when first needed.

	A channel's samples go into buffers of at most one second each,
	enqueued on its queue.

	Threading: a queue's callback runs on CoreAudio's thread.  It
	touches no ATK state: it only puts the used buffer on its channel's
	done list, under a mutex.  The next Submit or Overlay, on the
	caller's thread, frees the done buffers.

	Stop disposes of every queue, which frees every buffer they hold.

	No AUIS headers here: AudioToolbox and andrewos.h both define
	common names.  See revival/doc/play-sound-design.md, section 2.6.
*/

#include <AudioToolbox/AudioToolbox.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include <playback.h>

#define NOVERLAY 8		/* overlay channels: notes that can ring at once */

struct channel {
	AudioQueueRef queue;
	int rate;
	int started;
	long pending;			/* buffers enqueued, not yet returned */
	AudioQueueBufferRef done;	/* returned, not yet freed;
					   linked through mUserData */
	unsigned long startSeq;		/* when this channel's sound began */
};

static struct channel Chan[1 + NOVERLAY];
static unsigned long Seq = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* Called on CoreAudio's thread when the queue has finished with b. */
static void bufferDone(void *userData, AudioQueueRef q, AudioQueueBufferRef b)
{
	struct channel *c = (struct channel *) userData;

	pthread_mutex_lock(&lock);
	b->mUserData = c->done;
	c->done = b;
	c->pending--;
	pthread_mutex_unlock(&lock);
}

static long pendingOf(struct channel *c)
{
	long n;

	pthread_mutex_lock(&lock);
	n = c->pending;
	pthread_mutex_unlock(&lock);
	return n;
}

/* Free the buffers the queue has returned.  Caller's thread only. */
static void reap(struct channel *c)
{
	AudioQueueBufferRef b, next;

	if (c->queue == NULL)
		return;
	pthread_mutex_lock(&lock);
	b = c->done;
	c->done = NULL;
	pthread_mutex_unlock(&lock);
	for ( ; b != NULL; b = next) {
		next = (AudioQueueBufferRef) b->mUserData;
		AudioQueueFreeBuffer(c->queue, b);
	}
}

static void disposeQueue(struct channel *c)
{
	if (c->queue == NULL)
		return;
	AudioQueueDispose(c->queue, true);	/* stops at once; frees all buffers */
	c->queue = NULL;
	c->started = 0;
	pthread_mutex_lock(&lock);
	c->pending = 0;
	c->done = NULL;
	pthread_mutex_unlock(&lock);
}

static int makeQueue(struct channel *c, int rate)
{
	AudioStreamBasicDescription fmt;

	memset(&fmt, 0, sizeof(fmt));
	fmt.mSampleRate = rate;
	fmt.mFormatID = kAudioFormatLinearPCM;
	fmt.mFormatFlags = kLinearPCMFormatFlagIsSignedInteger
			| kLinearPCMFormatFlagIsPacked;	/* native endian */
	fmt.mBytesPerPacket = 2;
	fmt.mFramesPerPacket = 1;
	fmt.mBytesPerFrame = 2;
	fmt.mChannelsPerFrame = 1;
	fmt.mBitsPerChannel = 16;

	/* NULL run loop: callbacks come on the queue's own thread. */
	if (AudioQueueNewOutput(&fmt, bufferDone, c, NULL, NULL, 0, &c->queue)
			!= noErr) {
		c->queue = NULL;
		return 0;
	}
	c->rate = rate;
	c->started = 0;
	return 1;
}

/* Queue nframes samples on channel c, after whatever it is playing. */
static void channelPlay(struct channel *c, short *pcm, long nframes, int rate)
{
	long chunk, n;
	AudioQueueBufferRef b;

	if (nframes <= 0)
		return;
	if (c->queue != NULL && rate != c->rate)
		disposeQueue(c);
	if (c->queue == NULL && ! makeQueue(c, rate))
		return;
	reap(c);

	/* If everything earlier has played, restart the queue so the new
	   sound starts now rather than relying on an idle queue to resume. */
	if (c->started && pendingOf(c) == 0) {
		AudioQueueStop(c->queue, true);
		c->started = 0;
	}
	if ( ! c->started)
		c->startSeq = ++Seq;

	chunk = rate;		/* one second per buffer */
	for ( ; nframes > 0; nframes -= n, pcm += n) {
		n = (nframes < chunk) ? nframes : chunk;
		if (AudioQueueAllocateBuffer(c->queue, (UInt32) (n * 2), &b) != noErr)
			break;
		memcpy(b->mAudioData, pcm, n * 2);
		b->mAudioDataByteSize = (UInt32) (n * 2);
		pthread_mutex_lock(&lock);
		c->pending++;
		pthread_mutex_unlock(&lock);
		if (AudioQueueEnqueueBuffer(c->queue, b, 0, NULL) != noErr) {
			pthread_mutex_lock(&lock);
			c->pending--;
			pthread_mutex_unlock(&lock);
			AudioQueueFreeBuffer(c->queue, b);
			break;
		}
	}

	if ( ! c->started && AudioQueueStart(c->queue, NULL) == noErr)
		c->started = 1;
}

int playback_Open(void)
{
	if (Chan[0].queue != NULL)
		return 1;
	return makeQueue(&Chan[0], 44100);
}

void playback_Submit(short *pcm, long nframes, int rate)
{
	channelPlay(&Chan[0], pcm, nframes, rate);
}

void playback_Overlay(short *pcm, long nframes, int rate)
{
	struct channel *c, *pick = NULL;
	int i;

	/* an idle channel, else the one that started earliest */
	for (i = 1; i <= NOVERLAY; i++) {
		c = &Chan[i];
		if (c->queue == NULL || pendingOf(c) == 0) {
			pick = c;
			break;
		}
		if (pick == NULL || c->startSeq < pick->startSeq)
			pick = c;
	}
	if (pick->queue != NULL && pendingOf(pick) > 0)
		disposeQueue(pick);	/* cut off the oldest sound */
	channelPlay(pick, pcm, nframes, rate);
}

void playback_Stop(void)
{
	int i;

	for (i = 0; i <= NOVERLAY; i++)
		disposeQueue(&Chan[i]);
}

void playback_Wait(void)
{
	int i, any = 0;

	for (i = 0; i <= NOVERLAY; i++) {
		if (Chan[i].queue == NULL || ! Chan[i].started)
			continue;
		any = 1;
		while (pendingOf(&Chan[i]) > 0)
			usleep(10000);
	}
	if ( ! any)
		return;
	/* a returned buffer may still be in the output device */
	usleep(150000);
	for (i = 0; i <= NOVERLAY; i++)
		reap(&Chan[i]);
}
