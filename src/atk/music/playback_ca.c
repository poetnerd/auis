/* playback_ca.c -- CoreAudio backend for play (macOS).

	One AudioQueue output queue, 16-bit signed mono.  Submit copies
	the samples into buffers of at most one second each and enqueues
	them; the queue plays them back to back on CoreAudio's own thread.

	Threading: the queue's callback runs on CoreAudio's thread.  It
	touches no ATK state: it only puts the used buffer on a done list,
	under a mutex.  The next Submit, on the caller's thread, frees the
	done buffers.

	Stop disposes of the queue, which frees every buffer it holds; the
	next Submit makes a new queue.

	No AUIS headers here: AudioToolbox and andrewos.h both define
	common names.  See revival/doc/play-sound-design.md, section 2.6.
*/

#include <AudioToolbox/AudioToolbox.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include <playback.h>

static AudioQueueRef queue = NULL;
static int queueRate = 0;
static int started = 0;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static long pending = 0;			/* buffers enqueued, not yet returned */
static AudioQueueBufferRef doneList = NULL;	/* returned, not yet freed;
						   linked through mUserData */

/* Called on CoreAudio's thread when the queue has finished with b. */
static void bufferDone(void *userData, AudioQueueRef q, AudioQueueBufferRef b)
{
	pthread_mutex_lock(&lock);
	b->mUserData = doneList;
	doneList = b;
	pending--;
	pthread_mutex_unlock(&lock);
}

/* Free the buffers the queue has returned.  Caller's thread only. */
static void reap(void)
{
	AudioQueueBufferRef b, next;

	pthread_mutex_lock(&lock);
	b = doneList;
	doneList = NULL;
	pthread_mutex_unlock(&lock);
	for ( ; b != NULL; b = next) {
		next = (AudioQueueBufferRef) b->mUserData;
		AudioQueueFreeBuffer(queue, b);
	}
}

static void disposeQueue(void)
{
	if (queue == NULL)
		return;
	AudioQueueDispose(queue, true);	/* stops at once; frees all buffers */
	queue = NULL;
	started = 0;
	pthread_mutex_lock(&lock);
	pending = 0;
	doneList = NULL;
	pthread_mutex_unlock(&lock);
}

static int makeQueue(int rate)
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
	if (AudioQueueNewOutput(&fmt, bufferDone, NULL, NULL, NULL, 0, &queue)
			!= noErr) {
		queue = NULL;
		return 0;
	}
	queueRate = rate;
	started = 0;
	return 1;
}

int playback_Open(void)
{
	if (queue != NULL)
		return 1;
	return makeQueue(44100);
}

void playback_Submit(short *pcm, long nframes, int rate)
{
	long chunk, n, busy;
	AudioQueueBufferRef b;

	if (nframes <= 0)
		return;
	if (queue != NULL && rate != queueRate)
		disposeQueue();
	if (queue == NULL && ! makeQueue(rate))
		return;
	reap();

	/* If everything earlier has played, restart the queue so the new
	   sound starts now rather than relying on an idle queue to resume. */
	pthread_mutex_lock(&lock);
	busy = pending;
	pthread_mutex_unlock(&lock);
	if (started && busy == 0) {
		AudioQueueStop(queue, true);
		started = 0;
	}

	chunk = rate;		/* one second per buffer */
	for ( ; nframes > 0; nframes -= n, pcm += n) {
		n = (nframes < chunk) ? nframes : chunk;
		if (AudioQueueAllocateBuffer(queue, (UInt32) (n * 2), &b) != noErr)
			break;
		memcpy(b->mAudioData, pcm, n * 2);
		b->mAudioDataByteSize = (UInt32) (n * 2);
		pthread_mutex_lock(&lock);
		pending++;
		pthread_mutex_unlock(&lock);
		if (AudioQueueEnqueueBuffer(queue, b, 0, NULL) != noErr) {
			pthread_mutex_lock(&lock);
			pending--;
			pthread_mutex_unlock(&lock);
			AudioQueueFreeBuffer(queue, b);
			break;
		}
	}

	if ( ! started && AudioQueueStart(queue, NULL) == noErr)
		started = 1;
}

void playback_Stop(void)
{
	disposeQueue();
}

void playback_Wait(void)
{
	long busy;

	if (queue == NULL || ! started)
		return;
	for (;;) {
		pthread_mutex_lock(&lock);
		busy = pending;
		pthread_mutex_unlock(&lock);
		if (busy <= 0)
			break;
		usleep(10000);
	}
	/* a returned buffer may still be in the output device */
	usleep(150000);
	reap();
}
