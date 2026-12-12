/* printfont: AFM metrics and the Andrew family table for the PDF
   standard 14 fonts. Text is Latin-1 under /WinAnsiEncoding; Symbol and
   ZapfDingbats use their own built-in encodings.

   The AFM directory is $PRINTFONT_AFMDIR if set, else
   $ANDREWDIR/lib/afm. A missing or unreadable AFM gives Courier
   metrics (every glyph 600 units wide) and one message on stderr. */

#include <andrewos.h>
#include <class.h>
#include <util.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <printfont.eh>
#include "winansi.h"

extern char *AndrewDir(char *str);

#define MAXFONTS 32
#define MAXGLYPHS 600

static struct printfont *cache[MAXFONTS];
static int ncache = 0;
static int nextresid = 1;

/* basefont names, indexed [family][face]; face 0 plain, 1 italic,
   2 bold, 3 bold italic */
#define FAM_TIMES 0
#define FAM_HELV 1
#define FAM_COURIER 2
#define FAM_SYMBOL 3
#define FAM_ZAPF 4

static char *basefonts[5][4] = {
    {"Times-Roman", "Times-Italic", "Times-Bold", "Times-BoldItalic"},
    {"Helvetica", "Helvetica-Oblique", "Helvetica-Bold", "Helvetica-BoldOblique"},
    {"Courier", "Courier-Oblique", "Courier-Bold", "Courier-BoldOblique"},
    {"Symbol", "Symbol", "Symbol", "Symbol"},
    {"ZapfDingbats", "ZapfDingbats", "ZapfDingbats", "ZapfDingbats"}
};
static char *famnames[5] = {"Times", "Helvetica", "Courier", "Symbol", "ZapfDingbats"};

struct famentry {
    char *xname;
    int fam;
};

/* Andrew family names (lower case). Families without a standard-14
   counterpart map to the nearest standard family. */
static struct famentry famtable[] = {
    {"andy", FAM_TIMES},
    {"times", FAM_TIMES},
    {"palatino", FAM_TIMES},
    {"bookman", FAM_TIMES},
    {"newcenturyschlbk", FAM_TIMES},
    {"new century schoolbook", FAM_TIMES},
    {"andysans", FAM_HELV},
    {"helvetica", FAM_HELV},
    {"avantgarde", FAM_HELV},
    {"andytype", FAM_COURIER},
    {"courier", FAM_COURIER},
    {"symbol", FAM_SYMBOL},
    {"andysymbol", FAM_SYMBOL},
    {"symbola", FAM_SYMBOL},
    {"zapfdingbats", FAM_ZAPF},
    {"dingbats", FAM_ZAPF},
    {NULL, FAM_TIMES}
};

struct glyph {
    char name[40];
    short width;
};

static void SetCourierMetrics(struct printfont *f)
{
    int c;

    for (c = 0; c < 256; c++)
	f->widths[c] = (c >= 32) ? 600 : 0;
    f->ascender = 629;
    f->descender = -157;
    f->capheight = 562;
    f->xheight = 426;
    f->underlinepos = -100;
    f->underlinethick = 50;
}

static short RoundShort(double v)
{
    return (short)(v < 0 ? v - 0.5 : v + 0.5);
}

/* Reads one AFM into f. Returns FALSE if the file is missing or has no
   character metrics. The caller falls back to Courier on FALSE. */
static boolean LoadAFM(struct printfont *f, char *path)
{
    FILE *fp;
    char line[512];
    struct glyph *glyphs;
    int nglyphs = 0;
    int c, i, nchars = 0;
    short spacew = 250;

    fp = fopen(path, "r");
    if (fp == NULL)
	return FALSE;
    glyphs = (struct glyph *)malloc(sizeof(struct glyph) * MAXGLYPHS);
    if (glyphs == NULL) {
	fclose(fp);
	return FALSE;
    }
    for (c = 0; c < 256; c++)
	f->widths[c] = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
	if (strncmp(line, "Ascender ", 9) == 0)
	    f->ascender = RoundShort(strtod(line + 9, NULL));
	else if (strncmp(line, "Descender ", 10) == 0)
	    f->descender = RoundShort(strtod(line + 10, NULL));
	else if (strncmp(line, "CapHeight ", 10) == 0)
	    f->capheight = RoundShort(strtod(line + 10, NULL));
	else if (strncmp(line, "XHeight ", 8) == 0)
	    f->xheight = RoundShort(strtod(line + 8, NULL));
	else if (strncmp(line, "UnderlinePosition ", 18) == 0)
	    f->underlinepos = RoundShort(strtod(line + 18, NULL));
	else if (strncmp(line, "UnderlineThickness ", 19) == 0)
	    f->underlinethick = RoundShort(strtod(line + 19, NULL));
	else if (strncmp(line, "C ", 2) == 0) {
	    char *p, *q;
	    long code;
	    short w;
	    size_t n;

	    code = strtol(line + 2, NULL, 10);
	    p = strstr(line, " WX ");
	    if (p == NULL)
		continue;
	    w = RoundShort(strtod(p + 4, NULL));
	    q = strstr(line, " N ");
	    if (q == NULL)
		continue;
	    q += 3;
	    n = 0;
	    while (q[n] != '\0' && q[n] != ' ' && q[n] != ';' && q[n] != '\n')
		n++;
	    nchars++;
	    if (f->symbolic) {
		if (code >= 0 && code < 256)
		    f->widths[code] = w;
	    } else if (nglyphs < MAXGLYPHS && n > 0 && n < sizeof(glyphs[0].name)) {
		memcpy(glyphs[nglyphs].name, q, n);
		glyphs[nglyphs].name[n] = '\0';
		glyphs[nglyphs].width = w;
		nglyphs++;
	    }
	}
    }
    fclose(fp);

    if (nchars == 0) {
	free(glyphs);
	return FALSE;
    }
    if (!f->symbolic) {
	for (i = 0; i < nglyphs; i++)
	    if (strcmp(glyphs[i].name, "space") == 0)
		spacew = glyphs[i].width;
	for (c = 32; c < 256; c++) {
	    char *name = winansi_names[c];

	    f->widths[c] = spacew;
	    for (i = 0; i < nglyphs; i++)
		if (strcmp(glyphs[i].name, name) == 0) {
		    f->widths[c] = glyphs[i].width;
		    break;
		}
	}
    }
    free(glyphs);
    return TRUE;
}

static boolean KnownBase(char *basefont, int *famp, int *facep)
{
    int fam, face;

    for (fam = 0; fam < 5; fam++)
	for (face = 0; face < 4; face++)
	    if (strcmp(basefonts[fam][face], basefont) == 0) {
		*famp = fam;
		*facep = face;
		return TRUE;
	    }
    return FALSE;
}

struct printfont *printfont__LookupByName(struct classheader *classID, char *basefont)
{
    struct printfont *f;
    char *dir, path[1024];
    int fam, face, i;

    for (i = 0; i < ncache; i++)
	if (strcmp(cache[i]->basefont, basefont) == 0)
	    return cache[i];
    if (!KnownBase(basefont, &fam, &face))
	return printfont_LookupByName("Courier");
    if (ncache >= MAXFONTS)
	return cache[0];

    f = (struct printfont *)calloc(1, sizeof(struct printfont));
    if (f == NULL)
	return NULL;
    f->basefont = basefonts[fam][face];
    f->family = famnames[fam];
    f->face = face;
    f->symbolic = (fam == FAM_SYMBOL || fam == FAM_ZAPF);
    f->resid = nextresid++;

    dir = getenv("PRINTFONT_AFMDIR");
    if (dir == NULL || *dir == '\0')
	dir = AndrewDir("/lib/afm");
    snprintf(path, sizeof(path), "%s/%s.afm", dir, f->basefont);
    if (!LoadAFM(f, path)) {
	fprintf(stderr, "printfont: cannot read %s; using Courier metrics for %s\n",
		path, f->basefont);
	f->fallback = TRUE;
	SetCourierMetrics(f);
    }
    cache[ncache++] = f;
    return f;
}

/* A family name the table does not know: monospace-looking names get
   Courier, sans-looking names Helvetica, everything else Times. The
   name is already lower case. */
static int GuessFamily(char *name)
{
    static char *mono[] = {"type", "mono", "fixed", "courier", NULL};
    static char *sans[] = {"sans", "helvetica", "arial", NULL};
    int i;

    for (i = 0; mono[i] != NULL; i++)
	if (strstr(name, mono[i]) != NULL)
	    return FAM_COURIER;
    for (i = 0; sans[i] != NULL; i++)
	if (strstr(name, sans[i]) != NULL)
	    return FAM_HELV;
    return FAM_TIMES;
}

struct printfont *printfont__Lookup(struct classheader *classID, char *family, long style)
{
    char buf[128];
    int i, face, fam = FAM_COURIER;
    struct famentry *e;

    for (i = 0; family != NULL && family[i] != '\0' && i < (int)sizeof(buf) - 1; i++)
	buf[i] = tolower((unsigned char)family[i]);
    buf[i] = '\0';
    for (e = famtable; e->xname != NULL; e++)
	if (strcmp(buf, e->xname) == 0)
	    break;
    fam = e->fam;
    if (e->xname == NULL)
	fam = GuessFamily(buf);
    face = 0;
    if (style & printfont_ITALIC)
	face |= 1;
    if (style & printfont_BOLD)
	face |= 2;
    return printfont_LookupByName(basefonts[fam][face]);
}

double printfont__CharWidth(struct classheader *classID, struct printfont *f, int ch, double size)
{
    return f->widths[ch & 255] * size / 1000.0;
}

double printfont__StringWidth(struct classheader *classID, struct printfont *f, char *bytes, long len, double size)
{
    long i, total = 0;

    for (i = 0; i < len; i++)
	total += f->widths[(unsigned char)bytes[i]];
    return total * size / 1000.0;
}

double printfont__Ascent(struct classheader *classID, struct printfont *f, double size)
{
    return f->ascender * size / 1000.0;
}

double printfont__Descent(struct classheader *classID, struct printfont *f, double size)
{
    return -f->descender * size / 1000.0;
}

double printfont__UnderlinePosition(struct classheader *classID, struct printfont *f, double size)
{
    return f->underlinepos * size / 1000.0;
}

double printfont__UnderlineThickness(struct classheader *classID, struct printfont *f, double size)
{
    return f->underlinethick * size / 1000.0;
}
