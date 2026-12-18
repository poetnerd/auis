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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/music/RCS/playtest.c,v 1.8 1992/12/15 21:37:21 rr2b R6tape $";
#endif


 

/*
 * P_R_P_Q_# (C) COPYRIGHT IBM CORPORATION 1987, 1988
 * LICENSED MATERIALS - PROPERTY OF IBM
 * REFER TO COPYRIGHT INSTRUCTIONS FORM NUMBER G120-2083
 */
/*
playtest.c

	test the play package

	playtest [options] [file]
		file		a text file of note codes (see play.ch)
		-n codes	note codes given on the command line
		-t		file holds tones: "freq msec volume" per line
		-s		file holds a piano score in pcontrol's format
				("volume,length,freq name", RT units), played
				with pcontrol's conversions through Sequence
		-c		C, F, G, C chords through Chord
		-k		the same chords through Strike (overlaid)
		-f		print the tuning table (NoteFreq 0...85) and exit
		-p -o		piano or organ voice
		-E -J -M -P	Equal, Just, Meantone or Pythagorean tuning
	With no file and no -n, -c, -k or -f: Three Blind Mice.
	revival/tests/play-tests drives this with a file backend.
*/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <class.h>
#include <text.ih>

#include <play.ih>	

#include <filetype.ih>
#include <attribs.h>

#define class_StaticEntriesOnly
#include <observe.ih>
#include <proctbl.ih>
#include <dataobj.ih>
#undef class_StaticEntriesOnly


struct text *text;	/* the source text */

extern char *AndrewDir(char *str);	/* returns a pointer: must be declared */


/* the C, F, G, C major triads from middle C, equal temperament */
static void chords(boolean strike)
{
	static long roots[] = { 60, 65, 67, 60 };	/* MIDI note numbers */
	double f[3];
	long r;

	for (r = 0; r < 4; r++) {
		f[0] = 440.0 * pow(2.0, (roots[r] - 69) / 12.0);
		f[1] = f[0] * pow(2.0, 4 / 12.0);
		f[2] = f[0] * pow(2.0, 7 / 12.0);
		if (strike)
			play_Strike(f, 3, 800, 6);
		else
			play_Chord(f, 3, 800, 6);
	}
}

/* a pcontrol score: the same conversions as pcontrol.c's Replay
	(length 1/128 s to ms, volume 0...3 to 0...9, Speed 0) */
static void score(FILE *f)
{
	static double freqs[1000];
	static long durs[1000], vols[1000];
	char line[256];
	long n = 0, vol, len128;
	double hz;

	while (n < 1000 && fgets(line, sizeof(line), f) != NULL)
		if (sscanf(line, "%ld,%ld,%lf", &vol, &len128, &hz) == 3) {
			if (vol < 0) vol = 0;
			if (vol > 3) vol = 3;
			freqs[n] = hz;
			durs[n] = len128 * 1000 / 128;
			vols[n] = vol * 3;
			n++;
		}
	play_Sequence(n, freqs, durs, vols);
}

int main(int argc, char **argv)
{
	FILE *inputfile;

	long objectID;
	char *objectType;
	struct attributes *attributes;
	char tuning[2];		/* writable: -E/-J/-M/-P overwrite it */
	boolean playtones = FALSE, playscore = FALSE, dumpfreqs = FALSE;
	boolean playchords = FALSE, strikechords = FALSE;
	char *voice = "piano";
	char *codes = NULL;

	char buf[500];
	long i, max;

	strcpy(tuning, "E");
	class_Init(AndrewDir("/dlib/atk"));	/* installed classes */

	observable_StaticEntry;
	proctable_StaticEntry;
	dataobject_StaticEntry;

	while (argc > 1  &&  *(argv[1]) == '-') {
		argv++;
		argc --;
		switch (*(argv[0]+1)) {
		case 't':	playtones = TRUE;   break;
		case 's':	playscore = TRUE;   break;
		case 'c':	playchords = TRUE;   break;
		case 'k':	strikechords = TRUE;   break;
		case 'f':	dumpfreqs = TRUE;   break;
		case 'n':
			if (argc > 1) {
				codes = argv[1];
				argv++;
				argc--;
			}
			break;
		case 'p':  voice = "piano";  break;
		case 'o':  voice = "organ";  break;
		case 'E':  *tuning = 'E';  break;
		case 'J':  *tuning = 'J';  break;
		case 'M':  *tuning = 'M';  break;
		case 'P':  *tuning = 'P';  break;
		}
	}

	play_Volume(9);
	play_Tuning((unsigned char *)tuning);
	play_Voice((unsigned char *)voice);

	if (dumpfreqs) {
		for (i = 0; i <= 85; i++)
			printf("%ld %.6f\n", i, play_NoteFreq(i));
		return 0;
	}
	if (codes != NULL || playchords || strikechords) {
		if (codes != NULL)
			play_Notes((unsigned char *)codes);
		if (playchords)
			chords(FALSE);
		if (strikechords)
			chords(TRUE);
		play_Wait();
		return 0;
	}

	inputfile = NULL;
	if (argc >= 2 && (inputfile=fopen(argv[1], "r" )) == NULL) {
		printf("File %s not found\n", argv[1]);
		return 1;
	}

	if (inputfile && playtones) {
		/* each line of input file specifies a tone with
			frequency duration(msec) volume(0..9) */
		double freq;
		long dura, vol;
		while (fscanf(inputfile, "%lf %ld %ld", &freq, &dura, &vol) == 3) {
			play_Tone(freq, dura, vol);
		}
	}
	else if (inputfile && playscore)
		score(inputfile);
	else if (inputfile) {
		text = text_New();
		attributes = NULL;
		if ((objectType = filetype_Lookup(inputfile, argv[1], &objectID, &attributes))
					!= NULL) 
			/* NULL means use default object. Text in this case. */
			/* If not default, make sure that the object type of the file is compatible
			 * with text.  */
			if (!class_IsTypeByName(objectType, "text")) {
				fprintf(stderr, "File is not a text object, its a %s\n", objectType);
				exit(1);
			}
		if (attributes != NULL)
			/* Gets things like readonly and others. Omit if you don't need the
			 * attributes. (You can pass NULL into filetype_Lookup instead of the
			 * attributes parameter.  */
			text_SetAttributes(text, attributes);
		text_Read(text, inputfile, objectID);
		max = text_GetLength(text);
		if (max > sizeof(buf) - 2) max = sizeof(buf) -2;
		for (i = 0; i < max; i ++)
			buf[i] = text_GetChar(text, i);
		buf[i] = '\0';
		play_Notes((unsigned char *)buf);
	}
	else
		/* play three blind mice */
		play_Notes((unsigned char *)"T180 L2 E D C  P4     E D C P4  \
			G L4 F F L2 E P4    G L4 F F L2 E P4  \
			L4 G >C   C < B A B  >C<  G G P4  \
			G >C   C < B A B  >C<   G G P4  \
			G L1 E D C");
	play_Wait();	/* the sound plays asynchronously; let it finish */
	return 0;
}
