/* psdev: PostScript (DSC 3.0, level 2) writer for the printdev
   interface.

   Page bodies are accumulated in memory and the file is written at
   Close, because the header comments (page count, bounding box, fonts
   used) and the prolog (font definitions) depend on the whole job. Each
   font is re-encoded with an encoding array built from the same
   WinAnsi table pdfdev relies on, so both devices show the same glyph
   for every byte. Symbol and ZapfDingbats are used with their built-in
   encodings. Numbers are formatted by hand with a fixed number of
   decimals so the output does not depend on locale. */

#include <andrewos.h>
#include <class.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#include <printfont.ih>
#include <printdev.ih>
#include <psdev.eh>
#include "winansi.h"
#include "pdfimp.h"

#define MAXFONTS 32

struct dbuf {
    unsigned char *p;
    size_t len, cap;
};

struct psstate {
    FILE *fp;
    boolean err;
    char *title;
    char date[48];
    struct dbuf body;		/* every page, in order */
    boolean inpage;
    long npages;
    long maxw, maxh;
    struct printfont *fonts[MAXFONTS];
    int nfonts;
    struct printfont *curfont;
    double cursize;
    char numbuf[40];
};

static void dput(struct dbuf *b, const void *d, size_t n)
{
    if (b->len + n + 1 > b->cap) {
	size_t nc = b->cap ? b->cap : 4096;
	unsigned char *np;

	while (nc < b->len + n + 1)
	    nc *= 2;
	np = (unsigned char *)realloc(b->p, nc);
	if (np == NULL)
	    return;
	b->p = np;
	b->cap = nc;
    }
    memcpy(b->p + b->len, d, n);
    b->len += n;
}

static void dputs(struct dbuf *b, const char *s)
{
    dput(b, s, strlen(s));
}

/* Formats v with up to four decimals, trailing zeros removed. */
static char *fmtnum(struct psstate *st, double v)
{
    char *b = st->numbuf, *p;

    if (v != v || v > 1e9 || v < -1e9)
	v = 0.0;
    snprintf(b, sizeof(st->numbuf), "%.4f", v);
    p = b + strlen(b);
    while (p > b && p[-1] == '0')
	*--p = '\0';
    if (p > b && p[-1] == '.')
	*--p = '\0';
    if (strcmp(b, "-0") == 0)
	strcpy(b, "0");
    return b;
}

/* Appends "n1 n2 ... op\n" to the page body. */
static void cnums(struct psstate *st, int n, double *v, const char *op)
{
    int i;

    if (!st->inpage)
	return;
    for (i = 0; i < n; i++) {
	dputs(&st->body, fmtnum(st, v[i]));
	dputs(&st->body, " ");
    }
    dputs(&st->body, op);
    dputs(&st->body, "\n");
}

static void cop(struct psstate *st, const char *op)
{
    if (st->inpage) {
	dputs(&st->body, op);
	dputs(&st->body, "\n");
    }
}

/* Writes bytes as a PostScript string; parentheses and backslashes are
   escaped and everything outside printable ASCII is octal. */
static void putstring(struct dbuf *b, const char *s, long len)
{
    long i;
    char tmp[8];

    dputs(b, "(");
    for (i = 0; i < len; i++) {
	unsigned char c = (unsigned char)s[i];

	if (c == '(' || c == ')' || c == '\\') {
	    tmp[0] = '\\';
	    tmp[1] = (char)c;
	    dput(b, tmp, 2);
	} else if (c < 32 || c > 126) {
	    snprintf(tmp, sizeof(tmp), "\\%03o", c);
	    dputs(b, tmp);
	} else
	    dput(b, &c, 1);
    }
    dputs(b, ")");
}

static void MakeDate(struct psstate *st)
{
    char *e = getenv("SOURCE_DATE_EPOCH");
    time_t t = time(NULL);
    struct tm *tm;

    if (e != NULL && *e != '\0')
	t = (time_t)strtol(e, NULL, 10);
    tm = gmtime(&t);
    if (tm == NULL) {
	strcpy(st->date, "1970-01-01 00:00:00 UTC");
	return;
    }
    snprintf(st->date, sizeof(st->date), "%04d-%02d-%02d %02d:%02d:%02d UTC",
	     tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
	     tm->tm_hour, tm->tm_min, tm->tm_sec);
}

static void out(struct psstate *st, const void *d, size_t n)
{
    if (st->fp == NULL || st->err)
	return;
    if (n > 0 && fwrite(d, 1, n, st->fp) != n)
	st->err = TRUE;
}

static void outs(struct psstate *st, const char *s)
{
    out(st, s, strlen(s));
}

/* ---- class ---- */

boolean psdev__InitializeObject(struct classheader *classID, struct psdev *self)
{
    self->st = (struct psstate *)calloc(1, sizeof(struct psstate));
    return self->st != NULL;
}

void psdev__FinalizeObject(struct classheader *classID, struct psdev *self)
{
    struct psstate *st = self->st;

    if (st == NULL)
	return;
    if (st->fp != NULL)
	fclose(st->fp);
    free(st->title);
    free(st->body.p);
    free(st);
    self->st = NULL;
}

boolean psdev__Open(struct psdev *self, char *filename, char *title)
{
    struct psstate *st = self->st;
    char *p;

    if (st->fp != NULL)
	return FALSE;
    st->fp = fopen(filename, "wb");
    if (st->fp == NULL)
	return FALSE;
    st->err = FALSE;
    st->npages = 0;
    st->nfonts = 0;
    st->maxw = st->maxh = 0;
    st->body.len = 0;
    st->title = strdup(title != NULL ? title : "");
    if (st->title != NULL)
	for (p = st->title; *p != '\0'; p++)
	    if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
		*p = ' ';
    MakeDate(st);
    return TRUE;
}

static int fontindex(struct psstate *st, struct printfont *f)
{
    int i;

    for (i = 0; i < st->nfonts; i++)
	if (st->fonts[i] == f)
	    return i;
    if (st->nfonts >= MAXFONTS)
	return 0;
    st->fonts[st->nfonts] = f;
    return st->nfonts++;
}

void psdev__BeginPage(struct psdev *self, long width, long height)
{
    struct psstate *st = self->st;
    char buf[200];

    if (st->fp == NULL)
	return;
    if (st->inpage)
	psdev_EndPage(self);
    st->inpage = TRUE;
    st->npages++;
    if (width > st->maxw)
	st->maxw = width;
    if (height > st->maxh)
	st->maxh = height;
    st->curfont = NULL;
    snprintf(buf, sizeof(buf),
	     "%%%%Page: %ld %ld\n%%%%PageBoundingBox: 0 0 %ld %ld\n%%%%BeginPageSetup\n"
	     "<< /PageSize [%ld %ld] >> setpagedevice\n/pgsave save def\n%%%%EndPageSetup\n",
	     st->npages, st->npages, width, height, width, height);
    dputs(&st->body, buf);
}

void psdev__EndPage(struct psdev *self)
{
    struct psstate *st = self->st;

    if (!st->inpage)
	return;
    st->inpage = FALSE;
    dputs(&st->body, "showpage\npgsave restore\n%%PageTrailer\n%%EndPage\n");
}

boolean psdev__Close(struct psdev *self)
{
    struct psstate *st = self->st;
    char buf[400];
    int i, c;

    if (st->fp == NULL)
	return FALSE;
    if (st->inpage)
	psdev_EndPage(self);

    outs(st, "%!PS-Adobe-3.0\n%%Title: ");
    outs(st, st->title);
    outs(st, "\n%%Creator: AUIS printdev\n%%CreationDate: ");
    outs(st, st->date);
    snprintf(buf, sizeof(buf), "\n%%%%BoundingBox: 0 0 %ld %ld\n%%%%Pages: %ld\n%%%%LanguageLevel: 2\n",
	     st->maxw, st->maxh, st->npages);
    outs(st, buf);
    if (st->nfonts > 0) {
	outs(st, "%%DocumentFonts:");
	for (i = 0; i < st->nfonts; i++) {
	    outs(st, " ");
	    outs(st, st->fonts[i]->basefont);
	}
	outs(st, "\n");
    }
    outs(st, "%%EndComments\n%%BeginProlog\n/WinAnsi [\n");
    for (c = 0; c < 256; c++) {
	outs(st, "/");
	outs(st, winansi_names[c] != NULL ? winansi_names[c] : ".notdef");
	outs(st, (c % 8 == 7) ? "\n" : " ");
    }
    outs(st, "] def\n");
    for (i = 0; i < st->nfonts; i++) {
	struct printfont *f = st->fonts[i];

	if (f->symbolic)
	    continue;
	snprintf(buf, sizeof(buf),
		 "/F%d /%s findfont dup length dict begin\n"
		 "{1 index /FID ne {def} {pop pop} ifelse} forall\n"
		 "/Encoding WinAnsi def currentdict end definefont pop\n",
		 i + 1, f->basefont);
	outs(st, buf);
    }
    outs(st, "%%EndProlog\n");
    if (st->body.p != NULL)
	out(st, st->body.p, st->body.len);
    outs(st, "%%Trailer\n");
    snprintf(buf, sizeof(buf), "%%%%Pages: %ld\n%%%%EOF\n", st->npages);
    outs(st, buf);

    if (fflush(st->fp) != 0)
	st->err = TRUE;
    if (fclose(st->fp) != 0)
	st->err = TRUE;
    st->fp = NULL;
    return !st->err;
}

/* ---- graphics state ---- */

void psdev__Save(struct psdev *self)
{
    cop(self->st, "gsave");
}

void psdev__Restore(struct psdev *self)
{
    cop(self->st, "grestore");
}

void psdev__Translate(struct psdev *self, double x, double y)
{
    double v[2];

    v[0] = x; v[1] = y;
    cnums(self->st, 2, v, "translate");
}

void psdev__Scale(struct psdev *self, double sx, double sy)
{
    double v[2];

    v[0] = sx; v[1] = sy;
    cnums(self->st, 2, v, "scale");
}

void psdev__Rotate(struct psdev *self, double degrees)
{
    cnums(self->st, 1, &degrees, "rotate");
}

void psdev__ClipRect(struct psdev *self, double x, double y, double w, double h)
{
    double v[4];

    v[0] = x; v[1] = y; v[2] = w; v[3] = h;
    cnums(self->st, 4, v, "rectclip");
}

void psdev__Clip(struct psdev *self)
{
    cop(self->st, "clip newpath");
}

void psdev__SetRGB(struct psdev *self, double r, double g, double b)
{
    double v[3];

    v[0] = r; v[1] = g; v[2] = b;
    cnums(self->st, 3, v, "setrgbcolor");
}

void psdev__SetLineWidth(struct psdev *self, double w)
{
    cnums(self->st, 1, &w, "setlinewidth");
}

void psdev__SetDash(struct psdev *self, double on, double off)
{
    struct psstate *st = self->st;
    double v[2];

    if (!st->inpage)
	return;
    if (on <= 0 && off <= 0) {
	cop(st, "[] 0 setdash");
	return;
    }
    dputs(&st->body, "[");
    v[0] = on; v[1] = off;
    cnums(st, 2, v, "] 0 setdash");
}

/* ---- paths ---- */

void psdev__MoveTo(struct psdev *self, double x, double y)
{
    double v[2];

    v[0] = x; v[1] = y;
    cnums(self->st, 2, v, "moveto");
}

void psdev__LineTo(struct psdev *self, double x, double y)
{
    double v[2];

    v[0] = x; v[1] = y;
    cnums(self->st, 2, v, "lineto");
}

void psdev__CurveTo(struct psdev *self, double x1, double y1, double x2, double y2, double x3, double y3)
{
    double v[6];

    v[0] = x1; v[1] = y1; v[2] = x2; v[3] = y2; v[4] = x3; v[5] = y3;
    cnums(self->st, 6, v, "curveto");
}

void psdev__ClosePath(struct psdev *self)
{
    cop(self->st, "closepath");
}

void psdev__Stroke(struct psdev *self)
{
    cop(self->st, "stroke");
}

void psdev__Fill(struct psdev *self)
{
    cop(self->st, "fill");
}

void psdev__FillStroke(struct psdev *self)
{
    cop(self->st, "gsave fill grestore stroke");
}

/* A rectangle subpath, closed, like PDF's "re". */
void psdev__Rect(struct psdev *self, double x, double y, double w, double h)
{
    struct psstate *st = self->st;
    double v[4];

    if (!st->inpage)
	return;
    v[0] = x; v[1] = y;
    cnums(st, 2, v, "moveto");
    v[0] = w; v[1] = 0;
    cnums(st, 2, v, "rlineto");
    v[0] = 0; v[1] = h;
    cnums(st, 2, v, "rlineto");
    v[0] = -w; v[1] = 0;
    cnums(st, 2, v, "rlineto");
    cop(st, "closepath");
}

void psdev__Ellipse(struct psdev *self, double x, double y, double w, double h)
{
    double k = 0.5522847498, rx = w / 2.0, ry = h / 2.0;
    double cx = x + rx, cy = y + ry, v[6];

    v[0] = cx + rx; v[1] = cy;
    cnums(self->st, 2, v, "moveto");
    v[0] = cx + rx; v[1] = cy + k * ry; v[2] = cx + k * rx; v[3] = cy + ry; v[4] = cx; v[5] = cy + ry;
    cnums(self->st, 6, v, "curveto");
    v[0] = cx - k * rx; v[1] = cy + ry; v[2] = cx - rx; v[3] = cy + k * ry; v[4] = cx - rx; v[5] = cy;
    cnums(self->st, 6, v, "curveto");
    v[0] = cx - rx; v[1] = cy - k * ry; v[2] = cx - k * rx; v[3] = cy - ry; v[4] = cx; v[5] = cy - ry;
    cnums(self->st, 6, v, "curveto");
    v[0] = cx + k * rx; v[1] = cy - ry; v[2] = cx + rx; v[3] = cy - k * ry; v[4] = cx + rx; v[5] = cy;
    cnums(self->st, 6, v, "curveto");
    cop(self->st, "closepath");
}

/* ---- text ---- */

void psdev__SetFont(struct psdev *self, struct printfont *f, double size)
{
    self->st->curfont = f;
    self->st->cursize = size;
}

void psdev__ShowText(struct psdev *self, double x, double y, char *bytes, long len)
{
    struct psstate *st = self->st;
    int k;
    double v[2];
    char tmp[64];

    if (!st->inpage || st->curfont == NULL || len <= 0)
	return;
    k = fontindex(st, st->curfont);
    dputs(&st->body, "gsave newpath ");
    if (st->curfont->symbolic) {
	dputs(&st->body, "/");
	dputs(&st->body, st->curfont->basefont);
	dputs(&st->body, " ");
    } else {
	snprintf(tmp, sizeof(tmp), "/F%d ", k + 1);
	dputs(&st->body, tmp);
    }
    dputs(&st->body, fmtnum(st, st->cursize));
    dputs(&st->body, " selectfont ");
    v[0] = x; v[1] = y;
    cnums(st, 2, v, "moveto");
    putstring(&st->body, bytes, len);
    dputs(&st->body, " show grestore\n");
}

/* ---- images ---- */

void psdev__Image(struct psdev *self, double x, double y, double w, double h, long pixw, long pixh, int ncomp, unsigned char *pixels)
{
    struct psstate *st = self->st;
    static const char hex[] = "0123456789abcdef";
    size_t rawlen, i;
    char buf[200];
    double v[4];

    if (!st->inpage || pixels == NULL || pixw <= 0 || pixh <= 0 || (ncomp != 1 && ncomp != 3))
	return;
    rawlen = (size_t)pixw * (size_t)pixh * (size_t)ncomp;
    cop(st, "gsave");
    v[0] = x; v[1] = y;
    cnums(st, 2, v, "translate");
    v[0] = w; v[1] = h;
    cnums(st, 2, v, "scale");
    snprintf(buf, sizeof(buf), "%ld %ld 8 [%ld 0 0 -%ld 0 %ld] currentfile /ASCIIHexDecode filter %s\n",
	     pixw, pixh, pixw, pixh, pixh, ncomp == 1 ? "image" : "false 3 colorimage");
    dputs(&st->body, buf);
    for (i = 0; i < rawlen; i++) {
	char two[3];

	two[0] = hex[pixels[i] >> 4];
	two[1] = hex[pixels[i] & 15];
	two[2] = '\0';
	dput(&st->body, two, 2);
	if (i % 32 == 31)
	    dputs(&st->body, "\n");
    }
    dputs(&st->body, ">\ngrestore\n");
}

/* Raw PostScript is copied into the current page inside gsave/grestore. */
boolean psdev__Passthrough(struct psdev *self, char *kind, char *data, long len)
{
    struct psstate *st = self->st;

    if (kind == NULL || strcmp(kind, "PostScript") != 0 || !st->inpage || data == NULL || len < 0)
	return FALSE;
    dputs(&st->body, "gsave\n");
    dput(&st->body, data, (size_t)len);
    dputs(&st->body, "\ngrestore\n");
    return TRUE;
}

/* The program goes in as an encapsulated document: inside save/restore,
   with showpage a no-op, the default graphics state, its bounding box
   mapped onto the rectangle and clipped, and whatever it leaves on the
   operand and dictionary stacks removed afterwards. A program with an
   error would stop the whole job on the printer, so when Ghostscript
   is at hand it runs the program first and nothing is copied if that
   fails; without gs the program is copied in unchecked. */
long psdev__EmbedPostScript(struct psdev *self, double x, double y, double w, double h, double *bbox, char *code, long len)
{
    struct psstate *st = self->st;
    double bw, bh, v[4];

    if (!st->inpage || code == NULL || len <= 0 || bbox == NULL)
	return printdev_EMBEDFAILED;
    bw = bbox[2] - bbox[0];
    bh = bbox[3] - bbox[1];
    if (bw <= 0.0 || bh <= 0.0 || w <= 0.0 || h <= 0.0)
	return printdev_EMBEDFAILED;
    if (pdfimp_Check(code, len, bbox) == 0)
	return printdev_EMBEDFAILED;
    dputs(&st->body, "/AUISpsState save def /AUISpsDicts countdictstack def /AUISpsOps count 1 sub def\n"
	  "userdict begin /showpage {} def\n");
    v[0] = x; v[1] = y;
    cnums(st, 2, v, "translate");
    v[0] = w / bw; v[1] = h / bh;
    cnums(st, 2, v, "scale");
    v[0] = -bbox[0]; v[1] = -bbox[1];
    cnums(st, 2, v, "translate");
    v[0] = bbox[0]; v[1] = bbox[1]; v[2] = bw; v[3] = bh;
    cnums(st, 4, v, "rectclip");
    dputs(&st->body, "newpath 0 setgray 0 setlinecap 1 setlinewidth 0 setlinejoin 10 setmiterlimit\n"
	  "[] 0 setdash false setstrokeadjust false setoverprint\n"
	  "%%BeginDocument: ps-inset\n");
    dput(&st->body, code, (size_t)len);
    if (code[len - 1] != '\n')
	dputs(&st->body, "\n");
    dputs(&st->body, "%%EndDocument\n"
	  "count AUISpsOps sub {pop} repeat countdictstack AUISpsDicts sub {end} repeat\n"
	  "AUISpsState restore\n");
    return printdev_EMBEDDONE;
}
