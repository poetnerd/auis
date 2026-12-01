/* crlffilter.h
 *
 * The .ez datastream reader (lset.c/cel.c and their many siblings' Read()
 * routines) parses \begindata{...}...\enddata{...} framing byte-by-byte
 * assuming Unix LF-only line endings: the "eat the newline after a closing
 * brace" checks look for a bare '\n', and several classes locate field
 * boundaries with strchr(...,'\n'). A file saved with CRLF (e.g. touched
 * by a PC/Windows tool somewhere in its history -- see
 * Andrew-Girl-Scout-Sale.ez, August 2026) desyncs all of that: stray '\r'
 * bytes get vacuumed up as ordinary data, shifting field extraction and
 * corrupting things like lset refnames.
 *
 * Rather than patch every one of those copy-pasted parsing loops, this
 * filters CRLF down to LF at the two places a named datastream file is
 * actually opened for reading (bufferlist.c and buffer.c). A lone '\r'
 * not followed by '\n' is left untouched, since it isn't a line ending.
 *
 * The stream returned is always a real, seekable FILE: the file itself
 * when it has no CRLF (nearly always), else an anonymous tmpfile()
 * holding the normalized text. The first version filtered through a
 * funopen() wrapper with no seek function, and readers that rewind --
 * image__Read copies its data to a temp file, then fseek()s back to
 * parse it -- silently failed: every .ez with an image inset broke
 * (2026-11-30, found merging trunk into html).
 *
 * Included (not compiled separately) into each of the two callers so
 * there's no cross-.do symbol dependency between the two dynamically
 * loaded modules -- see revival notes on .do silent underlinking.
 */
#ifndef crlffilter_DEFINED
#define crlffilter_DEFINED 1

#include <stdio.h>
#include <stdlib.h>

/* Opens filename for datastream reading, normalizing CRLF to LF so the
 * LF-only \begindata/\enddata parsers don't desync on a PC-saved file.
 * Returns NULL (errno set by fopen) on failure, exactly like a plain
 * fopen(filename, "r"); the caller fclose()s the result either way. */
static FILE *crlffilter_fopen(char *filename)
{
    FILE *real, *tmp;
    int c, prev = EOF;
    long stripped = 0;

    real = fopen(filename, "r");
    if (real == NULL)
	return NULL;

    /* The common case: no CRLF anywhere, so hand back the file itself. */
    while ((c = getc(real)) != EOF) {
	if (c == '\n' && prev == '\r')
	    break;
	prev = c;
    }
    if (c == EOF) {
	rewind(real);
	return real;
    }

    tmp = tmpfile();
    if (tmp == NULL) {	/* can't normalize; read it as it is */
	rewind(real);
	return real;
    }
    rewind(real);
    while ((c = getc(real)) != EOF) {
	if (c == '\r') {
	    int c2 = getc(real);
	    if (c2 == '\n') {
		++stripped;
		c = '\n';
	    } else if (c2 != EOF)
		ungetc(c2, real);
	}
	putc(c, tmp);
    }
    fclose(real);
    rewind(tmp);
    fprintf(stderr,
	"%s: normalized %ld CRLF line ending%s while reading (file has \\r\\n, ATK datastreams expect \\n)\n",
	filename, stripped, stripped == 1 ? "" : "s");
    return tmp;
}

#endif /* crlffilter_DEFINED */
