/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
 * Permission to use, copy, modify, and distribute this software and its 
 * documentation for any purpose is hereby granted without fee, 
 * provided that the above copyright notice appear in all copies and that 
 * both that copyright notice, this permission notice, and the following 
 * disclaimer appear in supporting documentation, and that the names of 
 * IBM, Carnegie Mellon University, and other copyright holders, not be 
 * used in advertising or publicity pertaining to distribution of the software 
 * without specific, written prior permission.
 * 
 * IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
 * DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
 * SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
 * DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
 * ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
 * OF THIS SOFTWARE.
 *  $
*/

#ifndef NORCSID
#define NORCSID
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/music/RCS/play.c,v 1.16 1992/12/15 21:37:21 rr2b R6tape $";
#endif

/* play.c
	play notes, as a proctable entry and as class procedures

	Tempo is expressed in the number of quarter notes per minute.
	Note durations are computed in milliseconds.
	At a tempo of 120, a quarter note takes 500 milliseconds.
	The Retard value is applied after all other duration computations.

	Notes are rendered into a buffer of samples by the current voice,
	then handed to the platform backend (playback.h) in one piece, so
	the caller never waits for the sound to finish.  The 1988 code wrote
	one note at a time to the IBM RT's /dev/speaker or the RS/6000 HFT;
	see revival/doc/play-sound-design.md.

	Volume: global volume and note volume are each 0...9, 3 dB a step.
	The gain is the product of the two.
*/

#include <stdio.h>
#include <system.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <class.h>
#include <proctbl.ih>
#include <play.eh>

#include <playback.h>

#define WHOLENOTE  2000	/* milliseconds in a whole note at tempo 120 */
#define RATE	44100	/* samples per second */
#define MASTER	0.8	/* gain of a single note at full volume */
#define NOTEVOL	6	/* default note volume */
#define TWOPI	6.28318530717958647692

static double freq[85];		/* frequencies for various notes (0 is rest) */

static long Retard;		/* slow down the music
			Applied after all other note duration computation.
			The note length becomes  length(1+Retard/50) */
static long Volume;		/* global volume */

static int Ready = -1;		/* backend: -1 not yet opened, 0 none, 1 open */


/* ---------------------------------------------------------------- voices

	A voice adds one note to the buffer.  out is the note's first
	sample; the note sounds for nsound samples, then releases over the
	rest of ntotal (its tail), ending at exactly zero.  amp is the peak
	gain.  Each voice adds into out, so notes and tails overlap.
*/

typedef void (*voicefn)(float *out, long nsound, long ntotal, double f, double amp);

/* release gain at sample i of a tail of n samples: 1 down to 0 */
static double release(long i, long n)
{
	double r = 1.0 - (double) i / (double) n;
	return r * r * r;
}

/* piano: two-oscillator FM, 1:1, after the DX7 electric piano.
	The modulation index decays faster than the amplitude, so the
	note starts bright and mellows.  A quickly fading partial at 14
	times the pitch gives the strike, on notes low enough for it to
	stay below 15 kHz.  Low notes ring longer than high ones. */
static void piano(float *out, long nsound, long ntotal, double f, double amp)
{
	double tau, itau, index0, w, t, a, ix, phase, y, tine;
	long i, attack;

	tau = 1.2 * sqrt(261.63 / f);		/* amplitude decay, seconds */
	if (tau < 0.25) tau = 0.25;
	if (tau > 4.0) tau = 4.0;
	itau = tau * 0.25;			/* brightness decays faster */
	index0 = (f <= 500.0) ? 1.8 : 1.8 * sqrt(500.0 / f);
	tine = (14.0 * f < 15000.0) ? 0.15 : 0.0;
	attack = RATE / 500;			/* 2 ms */
	w = TWOPI * f / RATE;

	for (i = 0; i < ntotal; i++) {
		t = (double) i / RATE;
		a = exp(-t / tau);
		if (i < attack)
			a *= (double) i / attack;
		if (i >= nsound)
			a *= release(i - nsound, ntotal - nsound);
		ix = index0 * exp(-t / itau);
		phase = w * i;
		y = sin(phase + ix * sin(phase));
		if (tine > 0.0)
			y += tine * exp(-t / 0.05) * sin(14.0 * phase);
		out[i] += (float) (amp * a * y);
	}
}

/* organ: a sine and its 2nd, 3rd and 4th harmonics, held for the
	note's length.  Harmonics above 18 kHz are left out. */
static void organ(float *out, long nsound, long ntotal, double f, double amp)
{
	static double level[] = { 1.0, 0.5, 0.3, 0.15 };
	double w, a, y, norm;
	long i, h, nh, attack;

	norm = 0.0;
	for (nh = 0; nh < 4 && (nh + 1) * f < 18000.0; nh++)
		norm += level[nh];
	if (nh == 0)
		return;
	attack = RATE / 100;			/* 10 ms */
	w = TWOPI * f / RATE;

	for (i = 0; i < ntotal; i++) {
		a = 1.0;
		if (i < attack)
			a = (double) i / attack;
		if (i >= nsound)
			a *= release(i - nsound, ntotal - nsound);
		y = 0.0;
		for (h = 0; h < nh; h++)
			y += level[h] * sin(w * (h + 1) * i);
		out[i] += (float) (amp * a * y / norm);
	}
}

static struct voice {
	char *name;
	voicefn fn;
	double tail;		/* release, seconds */
} Voices[] = {
	{ "piano", piano, 0.08 },
	{ "organ", organ, 0.04 },
};

static struct voice *CurVoice = &Voices[0];


/* ---------------------------------------------------------------- buffer

	Buf[0..BufLen) holds the mix so far; Buf[BufLen..BufCap) is always
	zero, so a note can be added anywhere without clearing first.
*/

static float *Buf = NULL;
static long BufLen = 0, BufCap = 0;

static int bufEnsure(long n)
{
	long newcap;
	float *nb;

	if (n <= BufCap)
		return TRUE;
	newcap = (BufCap * 2 > n) ? BufCap * 2 : n;
	nb = (float *) realloc(Buf, newcap * sizeof(float));
	if (nb == NULL)
		return FALSE;
	memset(nb + BufCap, 0, (newcap - BufCap) * sizeof(float));
	Buf = nb;
	BufCap = newcap;
	return TRUE;
}

static void bufReset(void)
{
	if (Buf != NULL)
		memset(Buf, 0, BufLen * sizeof(float));
	BufLen = 0;
}

/* gain for a volume 0...9:  0 is silent, then 3 dB a step up to 1.0 */
static double gain(long v)
{
	if (v <= 0) return 0.0;
	if (v > 9) v = 9;
	return pow(10.0, -(9 - v) * 3.0 / 20.0);
}

/* convert milliseconds at the given tempo to samples, applying Retard */
static long toSamples(long ms, long tempo)
{
	long d = ms * 120 / tempo;
	d += d * Retard / 50;
	return d * RATE / 1000;
}

/* add one note at sample position at: it sounds for nsound samples,
	then the voice's tail follows */
static void addNote(long at, long nsound, double f, double amp)
{
	long ntail;

	if (f <= 0.0 || amp <= 0.0 || nsound <= 0)
		return;
	ntail = (long) (CurVoice->tail * RATE);
	if ( ! bufEnsure(at + nsound + ntail))
		return;
	CurVoice->fn(Buf + at, nsound, nsound + ntail, f, amp);
	if (at + nsound + ntail > BufLen)
		BufLen = at + nsound + ntail;
}

/* is there a backend to play on?  Opened at the first note, not at
	class load, so a document that only mentions play opens no device */
static boolean ready(void)
{
	if (Ready < 0)
		Ready = playback_Open() ? 1 : 0;
	return Ready == 1;
}

/* hand the first len samples of the mix to the backend, then clear it.
	overlay: start it now over whatever is playing, rather than after */
static void flush(long len, boolean overlay)
{
	short *pcm;
	long i;
	double y;

	if (len > BufLen) {
		if ( ! bufEnsure(len)) {
			bufReset();
			return;
		}
		BufLen = len;
	}
	pcm = (short *) malloc(BufLen * sizeof(short));
	if (pcm != NULL) {
		for (i = 0; i < BufLen; i++) {
			y = Buf[i];
			if (y > 1.0) y = 1.0;
			else if (y < -1.0) y = -1.0;
			pcm[i] = (short) (y * 32767.0);
		}
		if (overlay)
			playback_Overlay(pcm, BufLen, RATE);
		else
			playback_Submit(pcm, BufLen, RATE);
		free(pcm);
	}
	bufReset();
}


enum interval {I76, I77, I90, I92, I100, I112, I114, I117};

	/* cent: 1.00057778950655485929   1200'th root of 2 */
static double Ifactor[] = {
	1.04487715286087075242,		/* cent ^ 76 */
	1.04548087191543268121,		/* cent ^ 77 */
	1.05336103595483586152,		/* cent ^ 90 */
	1.05457862951601300325,		/* cent ^ 92 */
	1.05946309435929526455,		/* cent ^ 100  12'th root of 2 */
	1.06683224294535754535,		/* cent ^ 112 */
	1.06806540804785154947,		/* cent ^ 114 */
	1.06991782890027806748,		/* cent ^ 117 */
};

static enum interval *TemperTable;	/* points to one of the following four 
					temper tables */

/* each temper table is a list of the (geometric) intervals between 
   successive keys of the chromatic scale, starting with C. 
An entry in the table is an index into Ifactor, which gives the factor. */

static enum interval Pythagorean[] = {
	I90, I114, I90, I90, I114, I90, I114, I90, I114, I90, I90, I114
}; 

static enum interval JustIntonation[] = {
	I112, I92, I112, I90, I92, I112, I92, I112, I92, I90, I112, I92
}; 	/* also called Ptolmeaic */

static enum interval MeanTone[] = {
	I117, I76, I117, I117, I76, I117, I76, I117, I76, I117, I117, I76
}; 	 /* sum is 1199.  octaves are shorter */

static enum interval EqualTemper[] = {
	I100, I100, I100, I100, I100, I100, I100, I100, I100, I100, I100, I100
}; 

/* InitFreq(tbl)
	initialize frequency table according TemperTable
*/
static void InitFreq(enum interval *tbl)
{
#if 0
	static char *(names[]) = { 
		"","C","C#","D","D#","E","F","F#","G","G#","A","A#","B","C"
	};
#endif /* 0 */

	long note;
	if (tbl == TemperTable) 
		return;
	TemperTable = tbl;
	/* start at A (note 46) = 440 and work in both directions */
	freq[46] = 440.0;
	for (note=47; note <= 84; note++)
		freq[note] = freq[note-1] 
				* Ifactor[(long)TemperTable[(note-2)%12]];
	for (note=45; note>=1; note--)
		freq[note] = freq[note+1] 
				/ Ifactor[(long)TemperTable[(note-1)%12]];
	freq[0] = 0.0;	/* rest */

#if 0
	for (note = 0; note <= 84; note++) 
		printf("%2d  %s \t %.2f\n", 
			note, names[(note-1)%12 +1], freq[note]);
#endif /* 0 */
}

static long getint(unsigned char **codepp, long min, long max)
{
	long v;
	unsigned char c;

	v = 0;
	if (*((*codepp)+1) == '=') {
		/* skip the Basic   =var;   phrase */
		while (TRUE) {
			c = *((*codepp) + 1);
			if (c == '\0'  ||  c == ';') break;
			(*codepp)++;
		}
		return min;
	}
	while (TRUE) {
		c = *((*codepp) + 1);
		if (c == '\0'  ||  c < '0'  ||  c > '9') break;
		v = 10 * v  +  c - '0';
		(*codepp)++;
	}

	if (v < min) return min;
	if (v > max) return max;
	return v;
}

/* here are the possible notes: 
	"C", 1,	"C#", 2,	"C+", 2,
	"D-", 2,	"D", 3,	"D#", 4,	"D+", 4,
	"E-", 4,	"E", 5,
	"F", 6,	"F#", 7,	"F+", 7,
	"G-", 7,	"G", 8,	"G#", 9,	"G+", 9,
	"A-", 9,	"A", 10,	"A#", 11,	"A+", 11,
	"B-", 11,	"B", 12
*/

/* for each letter, this table gives the basic note */
static long NoteVal[] = {
	/* A */	10, 
	/* B */	12, 
	/* C */	1, 
	/* D */	3, 
	/* E */	5, 
	/* F */	6, 
	/* G */	8
};


/* getnote(codepp, lenp)
	*codep points to a note letter
	lenp points to a temporary containing its intended length
	check for subsequent  #, +, -, and .    advancing codepp
	adjust note and length
*/
static long getnote(unsigned char **codepp, long *lenp)
{
	long note;
	unsigned char c;

	note = NoteVal[**codepp - 'A'];
	c = *((*codepp) + 1);
	if (c == '#'  ||  c == '+') {
		note++;
		(*codepp)++;
	}
	else if (c == '-') {
		note--;
		(*codepp)++;
	}

	while (*((*codepp) + 1) == '.') {
		*lenp  =  *lenp * 3 / 2;
		(*codepp)++;
	}
	return note;
}


/* play_notes(s)
	 Play the sequence of notes in the string s.
	The string has codes as defined for Microsoft BASIC:

		Ox		(capital Oh) choose octave
				each octave starts at C and ascends to B
				O3 starts with middle C
				(0 <= x <= 6)  default 4
		<		change to next lower octave
		>		change to next higher octave

		Lx		length of note is 1/x
				x is any value with 1 <= x <= 64
				default 4
			L1	whole note
			L2	half note
			L4	quarter note
			L8	eighth note
			L16 L32 L64  etc.

		Px		(Pause) rest for length x,
				where x is as for Lx

		C, C#, D, D#, E, F, F#, G, G#, A, A#, B
				play the note in the current octave
				with the current volume and duration.
				C# may be written as C+ or D-
				and similarly for E#, F#, G#, and A#

		. 		immediately after a note, multiples its duration
				by 3/2 (multiple dots repeat the multiplication)

		Tx		Tempo.  sets the number of quarter notes in a
				minute (32 <= x <= 255)  default 120

		Nx		Note.  plays x'th note  (0 <= x <= 84)
				n=0 is rest.  Notes 1-12 are in octave 0,
				13-24 in octave 1, ...,  73-84 in octave 6
				middle C is note 37

		Vx		relative volume for subsequent notes
				(0 <= x <= 9)  default 6

		MN		normal: notes sound 7/8 of their length (default)
		ML		legato: notes sound their full length
		MS		staccato: notes sound 3/4 of their length
		MF MB		(foreground, background) ignored

		Xvariable;	ignored

	spaces newlines tabs and other undefined characters are ignored
	if any x above is of form  =variable;  it is ignored
 */
static void play_notes(unsigned char *s)
{
	unsigned char *codep;	/* points to string being sounded */
	long 	length;		/* milliseconds per note */
	long	octave;		/* 0 <= octave <= 6:  3 C is middle C */
	long	vol;		/* note volume   0 <= vol <= 9 */
	long	tempo;		/* number of quarter notes per minute */
	long	artic;		/* eighths of its length a note sounds */
	long	at;		/* sample position of the next note */
	long	n, t, tlen;	/* temporaries */
	double	amp;

	if (s == NULL || ! ready())
		return;

	tempo = 120;
	length = WHOLENOTE / 4;	/* at tempo 120, a quarter note is 500 milliseconds */
	octave = 4;
	vol = NOTEVOL;
	artic = 7;
	at = 0;
	amp = MASTER * gain(Volume) * gain(vol);

	for (codep = s; *codep != '\0'; codep ++) {
		switch (*codep) {

		case 'O':	octave = getint(&codep, 0, 6);	break;

		case '>':	if (octave < 6) octave++;  		break;
		case '<':	if (octave >0 ) octave--;  		break;

		case 'L': length = WHOLENOTE
				 / getint(&codep, 1, 64);	break;

		case 'P': at += toSamples(WHOLENOTE
					/ getint(&codep, 1, 64), tempo);
				break;

		case 'C':  case 'D':  case 'E':  case 'F':
		case 'G':  case 'A':  case 'B':
			tlen = length;
			t = getnote(&codep, &tlen) + 12 * octave;
			if (t < 1) t = 1;	/* C- in octave 0 */
			n = toSamples(tlen, tempo);
			addNote(at, n * artic / 8, freq[t], amp);
			at += n;
			break;

		case 'T':	 tempo = getint(&codep, 32, 255);	break;

		case 'N':
			n = toSamples(length, tempo);
			addNote(at, n * artic / 8,
				freq[getint(&codep, 0, 84)], amp);
			at += n;
			break;

		case 'V':
			vol = getint(&codep, 0, 9);
			amp = MASTER * gain(Volume) * gain(vol);
			break;

		case 'M':
			switch (*(codep+1)) {
			case 'N':	artic = 7;	break;
			case 'L':	artic = 8;	break;
			case 'S':	artic = 6;	break;
			}
			if (*(codep+1))	/* (1988: skipped past a final NUL) */
				codep++;
			break;

		case 'X':  while (*(codep+1) && *(codep+1) != ';')
					codep++;		break;
		}
	}
	flush(at, FALSE);
}

static void chord(double *freqs, long n, long duration, long volume, boolean overlay)
{
	long i, ns;
	double amp;

	if (freqs == NULL || n <= 0 || duration < 0 || ! ready())
		return;
	if (duration > 10000)
		/* if more than 10 seconds, give 5 seconds */
		duration = 5000;
	if (volume < 0) volume = 0;
	else if (volume > 9) volume = 9;
	ns = toSamples(duration, 120);
	amp = MASTER * gain(Volume) * gain(volume) / sqrt((double) n);
	for (i = 0; i < n; i++)
		addNote(0, ns, freqs[i], amp);
	flush(0, overlay);
}

/* sequence: n notes back to back, each sounding its full length;
	freqs[i] Hz (0 is a rest) for durations[i] ms at volumes[i] */
static void sequence(long n, double *freqs, long *durations, long *volumes)
{
	long i, at, ns, d;

	if (n <= 0 || freqs == NULL || durations == NULL || volumes == NULL
			|| ! ready())
		return;
	at = 0;
	for (i = 0; i < n; i++) {
		d = durations[i];
		if (d < 0) d = 0;
		if (d > 10000) d = 5000;
		ns = toSamples(d, 120);
		addNote(at, ns, freqs[i],
			MASTER * gain(Volume) * gain(volumes[i]));
		at += ns;
	}
	flush(at, FALSE);
}


	static void
play_volume(long v)
{
	if (v < 0) Volume = 0;
	else if (v > 9) Volume = 9;
	else Volume = v;
}

	void
play__Volume(struct classheader *ClassID, long v)
{
	play_volume(v);
}

	static void
play_retard(long v)
{
	if (v < -30) Retard = -30;
	else if (v > 40) Retard = 40;
	else Retard = v;
}

	void
play__Retard(struct classheader *ClassID, long v)
{
	play_retard(v);
}

	static void
play_tuning(unsigned char *name)
{
	if (name == NULL) return;
	switch (*name) {
	case 'E':		InitFreq(EqualTemper);	break;
	case 'P':		InitFreq(Pythagorean);	break;
	case 'J':		InitFreq(JustIntonation);	break;
	case 'M':	InitFreq(MeanTone);	break;
	}
}

/* play__Tuning(name)
	choose tuning from among Pythagorean, Just, Mean, or Equal
	(only the first letter is tested)
*/
	void
play__Tuning(struct classheader *ClassID, unsigned char *name)
{
	play_tuning(name);
}

	static void
play_voice(unsigned char *name)
{
	int i;

	if (name == NULL) return;
	for (i = 0; i < sizeof(Voices) / sizeof(Voices[0]); i++)
		if (Voices[i].name[0] == *name) {
			CurVoice = &Voices[i];
			return;
		}
}

/* play__Voice(name)
	choose the voice: "piano" or "organ" (only the first letter is tested)
*/
	void
play__Voice(struct classheader *ClassID, unsigned char *name)
{
	play_voice(name);
}

	static void
play_tone(double freq, long duration)
{
	chord(&freq, 1, duration, NOTEVOL, FALSE);
}

	void
play__Tone(struct classheader *ClassID, double freq, long duration, long volume)
{
	chord(&freq, 1, duration, volume, FALSE);
}

	void
play__Chord(struct classheader *ClassID, double *freqs, long n, long duration, long volume)
{
	chord(freqs, n, duration, volume, FALSE);
}

	void
play__Strike(struct classheader *ClassID, double *freqs, long n, long duration, long volume)
{
	chord(freqs, n, duration, volume, TRUE);
}

	void
play__Sequence(struct classheader *ClassID, long n, double *freqs, long *durations, long *volumes)
{
	sequence(n, freqs, durations, volumes);
}

	double
play__NoteFreq(struct classheader *ClassID, long note)
{
	if (note < 1 || note > 84)
		return 0.0;
	return freq[note];
}

	static void
play_stop(void)
{
	if (Ready == 1)
		playback_Stop();
}

	void
play__Stop(struct classheader *ClassID)
{
	play_stop();
}

	void
play__Wait(struct classheader *ClassID)
{
	if (Ready == 1)
		playback_Wait();
}

	void
play__Notes(struct classheader *ClassID, unsigned char *s)
{
	play_notes(s);
}

	boolean
play__InitializeClass(struct classheader *ClassID)
{
	proctable_DefineProc("play-volume", (procedure) play_volume, NULL, NULL,
		"set global volume for playing music   (arg is int)");
	proctable_DefineProc("play-retard", (procedure) play_retard, NULL, NULL,
		"set retard factor for playing music   (arg is int)");
	proctable_DefineProc("play-tuning", (procedure) play_tuning, NULL, NULL,
		"set tuning   (arg is \"E\", \"J\", \"M\", or \"P\")");
	proctable_DefineProc("play-voice", (procedure) play_voice, NULL, NULL,
		"set voice   (arg is \"piano\" or \"organ\")");
	proctable_DefineProc("play-tone", (procedure) play_tone, NULL, NULL,
		"play a single tone (args are {double}freq  &  {long}duration in milliseconds");
	proctable_DefineProc("play-notes", (procedure) play_notes, NULL, NULL,
		"play music   (arg is string of codes)");
	proctable_DefineProc("play-stop", (procedure) play_stop, NULL, NULL,
		"stop the music that is playing");

	Retard = 0;	/* normal speed */
	Volume = 9;	/* the computer's own volume control sets loudness */
	InitFreq(EqualTemper);

	/* Load on every platform: with no audio backend the class stays
	   silent, so a document that uses it still opens. */
	return TRUE;
}
