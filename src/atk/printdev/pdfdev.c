/* pdfdev: PDF writer for the printdev interface.

   Object numbers 1 (catalog), 2 (page tree) and 3 (info) are reserved
   and written when the job closes. Everything else is numbered as it is
   written. Page content is built in memory, compressed at EndPage and
   written together with its page object; image XObjects are written
   when the image is drawn; font objects are written at Close. The
   cross-reference table is built from the recorded offsets. Numbers are
   formatted by hand with a fixed number of decimals so the output does
   not depend on locale. */

#include <andrewos.h>
#include <class.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <math.h>
#include <zlib.h>

#include <printfont.ih>
#include <printdev.ih>
#include <pdfdev.eh>
#include "pdfimp.h"

#define OBJ_CATALOG 1
#define OBJ_PAGES 2
#define OBJ_INFO 3
#define FIRST_FREE_OBJ 4
#define MAXFONTS 32

struct dbuf {
    unsigned char *p;
    size_t len, cap;
};

struct fontent {
    struct printfont *f;
    long obj;
};

struct pdfstate {
    FILE *fp;
    long pos;
    boolean err;
    char *title;
    char date[32];
    long *off;			/* byte offset of object n */
    long offcap;
    long nextobj;
    struct dbuf cur;		/* content of the page being built */
    boolean inpage;
    long pw, ph;
    struct fontent fonts[MAXFONTS];
    int nfonts;
    int pagefonts[MAXFONTS];	/* indices into fonts used on this page */
    int npagefonts;
    long *pageimgs;		/* image object numbers used on this page */
    int npageimgs, imgcap;
    long *pages;		/* page object numbers */
    long npages, pagecap;
    struct printfont *curfont;
    double cursize;
    char numbuf[40];
};

/* ---- low-level output ---- */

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

static void wr(struct pdfstate *st, const void *d, size_t n)
{
    if (st->fp == NULL || st->err)
	return;
    if (n > 0 && fwrite(d, 1, n, st->fp) != n)
	st->err = TRUE;
    st->pos += (long)n;
}

static void wrs(struct pdfstate *st, const char *s)
{
    wr(st, s, strlen(s));
}

static void wrf(struct pdfstate *st, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    wrs(st, buf);
}

/* Formats v with up to four decimals, trailing zeros removed. */
static char *fmtnum(struct pdfstate *st, double v)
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

/* Appends "n1 n2 ... op\n" to the page content. */
static void cnums(struct pdfstate *st, int n, double *v, const char *op)
{
    int i;

    if (!st->inpage)
	return;
    for (i = 0; i < n; i++) {
	dputs(&st->cur, fmtnum(st, v[i]));
	dputs(&st->cur, " ");
    }
    dputs(&st->cur, op);
    dputs(&st->cur, "\n");
}

static void cop(struct pdfstate *st, const char *op)
{
    if (st->inpage) {
	dputs(&st->cur, op);
	dputs(&st->cur, "\n");
    }
}

static long newobj(struct pdfstate *st)
{
    return st->nextobj++;
}

static void beginobj(struct pdfstate *st, long n)
{
    if (n >= st->offcap) {
	long nc = st->offcap ? st->offcap * 2 : 64;
	long *no;

	while (nc <= n)
	    nc *= 2;
	no = (long *)realloc(st->off, sizeof(long) * nc);
	if (no == NULL) {
	    st->err = TRUE;
	    return;
	}
	st->off = no;
	st->offcap = nc;
    }
    st->off[n] = st->pos;
    wrf(st, "%ld 0 obj\n", n);
}

/* Writes "n 0 obj << extra /Length len >> stream ... endstream endobj". */
static void streamobj(struct pdfstate *st, long n, const char *extra, const void *data, size_t len)
{
    beginobj(st, n);
    wrf(st, "<< %s /Length %lu >>\nstream\n", extra, (unsigned long)len);
    wr(st, data, len);
    wrs(st, "\nendstream\nendobj\n");
}

/* Deflates src into a malloc'd buffer. Returns NULL on failure. */
static unsigned char *deflatebuf(const unsigned char *src, size_t len, size_t *outlen)
{
    uLongf dl = compressBound((uLong)len);
    unsigned char *dst = (unsigned char *)malloc(dl ? dl : 1);

    if (dst == NULL)
	return NULL;
    if (compress2(dst, &dl, src, (uLong)len, 6) != Z_OK) {
	free(dst);
	return NULL;
    }
    *outlen = (size_t)dl;
    return dst;
}

static void MakeDate(struct pdfstate *st)
{
    char *e = getenv("SOURCE_DATE_EPOCH");
    time_t t = time(NULL);
    struct tm *tm;

    if (e != NULL && *e != '\0')
	t = (time_t)strtol(e, NULL, 10);
    tm = gmtime(&t);
    if (tm == NULL) {
	strcpy(st->date, "D:19700101000000Z");
	return;
    }
    snprintf(st->date, sizeof(st->date), "D:%04d%02d%02d%02d%02d%02dZ",
	     tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
	     tm->tm_hour, tm->tm_min, tm->tm_sec);
}

/* Writes bytes as a PDF literal string, with parentheses and
   backslashes escaped and everything outside printable ASCII in octal. */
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

static void wrstring(struct pdfstate *st, const char *s)
{
    struct dbuf b;

    memset(&b, 0, sizeof(b));
    putstring(&b, s, (long)strlen(s));
    if (b.p != NULL)
	wr(st, b.p, b.len);
    else
	st->err = TRUE;
    free(b.p);
}

/* ---- class ---- */

boolean pdfdev__InitializeObject(struct classheader *classID, struct pdfdev *self)
{
    self->st = (struct pdfstate *)calloc(1, sizeof(struct pdfstate));
    return self->st != NULL;
}

void pdfdev__FinalizeObject(struct classheader *classID, struct pdfdev *self)
{
    struct pdfstate *st = self->st;

    if (st == NULL)
	return;
    if (st->fp != NULL)
	fclose(st->fp);
    free(st->title);
    free(st->off);
    free(st->cur.p);
    free(st->pageimgs);
    free(st->pages);
    free(st);
    self->st = NULL;
}

boolean pdfdev__Open(struct pdfdev *self, char *filename, char *title)
{
    struct pdfstate *st = self->st;

    if (st->fp != NULL)
	return FALSE;
    st->fp = fopen(filename, "wb");
    if (st->fp == NULL)
	return FALSE;
    st->pos = 0;
    st->err = FALSE;
    st->nextobj = FIRST_FREE_OBJ;
    st->nfonts = 0;
    st->npages = 0;
    st->title = strdup(title != NULL ? title : "");
    MakeDate(st);
    wrs(st, "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
    return !st->err;
}

static int fontindex(struct pdfstate *st, struct printfont *f)
{
    int i;

    for (i = 0; i < st->nfonts; i++)
	if (st->fonts[i].f == f)
	    return i;
    if (st->nfonts >= MAXFONTS)
	return 0;
    st->fonts[st->nfonts].f = f;
    st->fonts[st->nfonts].obj = newobj(st);
    return st->nfonts++;
}

void pdfdev__BeginPage(struct pdfdev *self, long width, long height)
{
    struct pdfstate *st = self->st;

    if (st->fp == NULL)
	return;
    if (st->inpage)
	pdfdev_EndPage(self);
    st->inpage = TRUE;
    st->pw = width;
    st->ph = height;
    st->cur.len = 0;
    st->npagefonts = 0;
    st->npageimgs = 0;
    st->curfont = NULL;
}

void pdfdev__EndPage(struct pdfdev *self)
{
    struct pdfstate *st = self->st;
    unsigned char *z;
    size_t zlen;
    long cobj, pobj;
    int i;

    if (!st->inpage)
	return;
    st->inpage = FALSE;
    z = deflatebuf(st->cur.p ? st->cur.p : (unsigned char *)"", st->cur.len, &zlen);
    if (z == NULL) {
	st->err = TRUE;
	return;
    }
    cobj = newobj(st);
    pobj = newobj(st);
    streamobj(st, cobj, "/Filter /FlateDecode", z, zlen);
    free(z);

    beginobj(st, pobj);
    wrf(st, "<< /Type /Page /Parent %d 0 R /MediaBox [0 0 %ld %ld] /Contents %ld 0 R\n",
	OBJ_PAGES, st->pw, st->ph, cobj);
    wrs(st, "/Resources << /ProcSet [/PDF /Text /ImageB /ImageC]");
    if (st->npagefonts > 0) {
	wrs(st, " /Font <<");
	for (i = 0; i < st->npagefonts; i++) {
	    int k = st->pagefonts[i];

	    wrf(st, " /F%d %ld 0 R", k + 1, st->fonts[k].obj);
	}
	wrs(st, " >>");
    }
    if (st->npageimgs > 0) {
	wrs(st, " /XObject <<");
	for (i = 0; i < st->npageimgs; i++)
	    wrf(st, " /Im%ld %ld 0 R", st->pageimgs[i], st->pageimgs[i]);
	wrs(st, " >>");
    }
    wrs(st, " >> >>\nendobj\n");

    if (st->npages >= st->pagecap) {
	long nc = st->pagecap ? st->pagecap * 2 : 16;
	long *np = (long *)realloc(st->pages, sizeof(long) * nc);

	if (np == NULL) {
	    st->err = TRUE;
	    return;
	}
	st->pages = np;
	st->pagecap = nc;
    }
    st->pages[st->npages++] = pobj;
}

boolean pdfdev__Close(struct pdfdev *self)
{
    struct pdfstate *st = self->st;
    long i, xrefpos, nobj;
    boolean ok;

    if (st->fp == NULL)
	return FALSE;
    if (st->inpage)
	pdfdev_EndPage(self);

    beginobj(st, OBJ_PAGES);
    wrs(st, "<< /Type /Pages /Kids [");
    for (i = 0; i < st->npages; i++)
	wrf(st, " %ld 0 R", st->pages[i]);
    wrf(st, " ] /Count %ld >>\nendobj\n", st->npages);

    for (i = 0; i < st->nfonts; i++) {
	struct printfont *f = st->fonts[i].f;

	beginobj(st, st->fonts[i].obj);
	wrf(st, "<< /Type /Font /Subtype /Type1 /BaseFont /%s", f->basefont);
	if (!f->symbolic)
	    wrs(st, " /Encoding /WinAnsiEncoding");
	wrs(st, " >>\nendobj\n");
    }

    beginobj(st, OBJ_INFO);
    wrs(st, "<< /Title ");
    wrstring(st, st->title);
    wrs(st, " /Producer (AUIS printdev) /CreationDate ");
    wrstring(st, st->date);
    wrs(st, " >>\nendobj\n");

    beginobj(st, OBJ_CATALOG);
    wrf(st, "<< /Type /Catalog /Pages %d 0 R >>\nendobj\n", OBJ_PAGES);

    nobj = st->nextobj;
    xrefpos = st->pos;
    wrf(st, "xref\n0 %ld\n", nobj);
    wrs(st, "0000000000 65535 f \n");
    for (i = 1; i < nobj; i++)
	wrf(st, "%010ld 00000 n \n", st->off[i]);
    wrf(st, "trailer\n<< /Size %ld /Root %d 0 R /Info %d 0 R >>\nstartxref\n%ld\n%%%%EOF\n",
	nobj, OBJ_CATALOG, OBJ_INFO, xrefpos);

    if (fflush(st->fp) != 0)
	st->err = TRUE;
    if (fclose(st->fp) != 0)
	st->err = TRUE;
    st->fp = NULL;
    ok = !st->err;
    return ok;
}

/* ---- graphics state ---- */

void pdfdev__Save(struct pdfdev *self)
{
    cop(self->st, "q");
}

void pdfdev__Restore(struct pdfdev *self)
{
    cop(self->st, "Q");
}

void pdfdev__Translate(struct pdfdev *self, double x, double y)
{
    double v[6];

    v[0] = 1; v[1] = 0; v[2] = 0; v[3] = 1; v[4] = x; v[5] = y;
    cnums(self->st, 6, v, "cm");
}

void pdfdev__Scale(struct pdfdev *self, double sx, double sy)
{
    double v[6];

    v[0] = sx; v[1] = 0; v[2] = 0; v[3] = sy; v[4] = 0; v[5] = 0;
    cnums(self->st, 6, v, "cm");
}

void pdfdev__Rotate(struct pdfdev *self, double degrees)
{
    double v[6], a = degrees * 3.14159265358979323846 / 180.0;

    v[0] = cos(a); v[1] = sin(a); v[2] = -sin(a); v[3] = cos(a); v[4] = 0; v[5] = 0;
    cnums(self->st, 6, v, "cm");
}

void pdfdev__ClipRect(struct pdfdev *self, double x, double y, double w, double h)
{
    double v[4];

    v[0] = x; v[1] = y; v[2] = w; v[3] = h;
    cnums(self->st, 4, v, "re W n");
}

void pdfdev__Clip(struct pdfdev *self)
{
    cop(self->st, "W n");
}

void pdfdev__SetRGB(struct pdfdev *self, double r, double g, double b)
{
    double v[3];

    v[0] = r; v[1] = g; v[2] = b;
    cnums(self->st, 3, v, "rg");
    cnums(self->st, 3, v, "RG");
}

void pdfdev__SetLineWidth(struct pdfdev *self, double w)
{
    cnums(self->st, 1, &w, "w");
}

void pdfdev__SetDash(struct pdfdev *self, double on, double off)
{
    struct pdfstate *st = self->st;
    double v[2];

    if (!st->inpage)
	return;
    if (on <= 0 && off <= 0) {
	cop(st, "[] 0 d");
	return;
    }
    dputs(&st->cur, "[");
    v[0] = on; v[1] = off;
    cnums(st, 2, v, "] 0 d");
}

/* ---- paths ---- */

void pdfdev__MoveTo(struct pdfdev *self, double x, double y)
{
    double v[2];

    v[0] = x; v[1] = y;
    cnums(self->st, 2, v, "m");
}

void pdfdev__LineTo(struct pdfdev *self, double x, double y)
{
    double v[2];

    v[0] = x; v[1] = y;
    cnums(self->st, 2, v, "l");
}

void pdfdev__CurveTo(struct pdfdev *self, double x1, double y1, double x2, double y2, double x3, double y3)
{
    double v[6];

    v[0] = x1; v[1] = y1; v[2] = x2; v[3] = y2; v[4] = x3; v[5] = y3;
    cnums(self->st, 6, v, "c");
}

void pdfdev__ClosePath(struct pdfdev *self)
{
    cop(self->st, "h");
}

void pdfdev__Stroke(struct pdfdev *self)
{
    cop(self->st, "S");
}

void pdfdev__Fill(struct pdfdev *self)
{
    cop(self->st, "f");
}

void pdfdev__FillStroke(struct pdfdev *self)
{
    cop(self->st, "B");
}

void pdfdev__Rect(struct pdfdev *self, double x, double y, double w, double h)
{
    double v[4];

    v[0] = x; v[1] = y; v[2] = w; v[3] = h;
    cnums(self->st, 4, v, "re");
}

void pdfdev__Ellipse(struct pdfdev *self, double x, double y, double w, double h)
{
    double k = 0.5522847498, rx = w / 2.0, ry = h / 2.0;
    double cx = x + rx, cy = y + ry, v[6];

    v[0] = cx + rx; v[1] = cy;
    cnums(self->st, 2, v, "m");
    v[0] = cx + rx; v[1] = cy + k * ry; v[2] = cx + k * rx; v[3] = cy + ry; v[4] = cx; v[5] = cy + ry;
    cnums(self->st, 6, v, "c");
    v[0] = cx - k * rx; v[1] = cy + ry; v[2] = cx - rx; v[3] = cy + k * ry; v[4] = cx - rx; v[5] = cy;
    cnums(self->st, 6, v, "c");
    v[0] = cx - rx; v[1] = cy - k * ry; v[2] = cx - k * rx; v[3] = cy - ry; v[4] = cx; v[5] = cy - ry;
    cnums(self->st, 6, v, "c");
    v[0] = cx + k * rx; v[1] = cy - ry; v[2] = cx + rx; v[3] = cy - k * ry; v[4] = cx + rx; v[5] = cy;
    cnums(self->st, 6, v, "c");
    cop(self->st, "h");
}

/* ---- text ---- */

void pdfdev__SetFont(struct pdfdev *self, struct printfont *f, double size)
{
    self->st->curfont = f;
    self->st->cursize = size;
}

void pdfdev__ShowText(struct pdfdev *self, double x, double y, char *bytes, long len)
{
    struct pdfstate *st = self->st;
    int k, i;
    double v[2];

    if (!st->inpage || st->curfont == NULL || len <= 0)
	return;
    k = fontindex(st, st->curfont);
    for (i = 0; i < st->npagefonts; i++)
	if (st->pagefonts[i] == k)
	    break;
    if (i == st->npagefonts)
	st->pagefonts[st->npagefonts++] = k;

    dputs(&st->cur, "BT /F");
    {
	char tmp[16];

	snprintf(tmp, sizeof(tmp), "%d ", k + 1);
	dputs(&st->cur, tmp);
    }
    dputs(&st->cur, fmtnum(st, st->cursize));
    dputs(&st->cur, " Tf ");
    v[0] = x; v[1] = y;
    cnums(st, 2, v, "Td");
    putstring(&st->cur, bytes, len);
    dputs(&st->cur, " Tj ET\n");
}

/* ---- images ---- */

void pdfdev__Image(struct pdfdev *self, double x, double y, double w, double h, long pixw, long pixh, int ncomp, unsigned char *pixels)
{
    struct pdfstate *st = self->st;
    unsigned char *z;
    size_t zlen, rawlen;
    long obj;
    char extra[256];
    double v[6];

    if (!st->inpage || pixels == NULL || pixw <= 0 || pixh <= 0 || (ncomp != 1 && ncomp != 3))
	return;
    rawlen = (size_t)pixw * (size_t)pixh * (size_t)ncomp;
    z = deflatebuf(pixels, rawlen, &zlen);
    if (z == NULL) {
	st->err = TRUE;
	return;
    }
    obj = newobj(st);
    snprintf(extra, sizeof(extra),
	     "/Type /XObject /Subtype /Image /Width %ld /Height %ld /ColorSpace /%s /BitsPerComponent 8 /Filter /FlateDecode",
	     pixw, pixh, ncomp == 1 ? "DeviceGray" : "DeviceRGB");
    streamobj(st, obj, extra, z, zlen);
    free(z);

    if (st->npageimgs >= st->imgcap) {
	int nc = st->imgcap ? st->imgcap * 2 : 8;
	long *np = (long *)realloc(st->pageimgs, sizeof(long) * nc);

	if (np == NULL) {
	    st->err = TRUE;
	    return;
	}
	st->pageimgs = np;
	st->imgcap = nc;
    }
    st->pageimgs[st->npageimgs++] = obj;

    cop(st, "q");
    v[0] = w; v[1] = 0; v[2] = 0; v[3] = h; v[4] = x; v[5] = y;
    cnums(st, 6, v, "cm");
    {
	char tmp[48];

	snprintf(tmp, sizeof(tmp), "/Im%ld Do", obj);
	cop(st, tmp);
    }
    cop(st, "Q");
}

boolean pdfdev__Passthrough(struct pdfdev *self, char *kind, char *data, long len)
{
    return FALSE;
}

/* ---- embedded PostScript, through Ghostscript ---- */

static long ImpAlloc(void *rock)
{
    return newobj((struct pdfstate *)rock);
}

static void ImpBegin(void *rock, long n)
{
    beginobj((struct pdfstate *)rock, n);
}

static void ImpPut(void *rock, const void *data, size_t len)
{
    wr((struct pdfstate *)rock, data, len);
}

/* Ghostscript renders the program to a one-page PDF, which is copied in
   as a form XObject (still vector) and drawn into the rectangle. Nothing
   is written if gs is missing (EMBEDNOGS) or fails or its output cannot
   be read (EMBEDFAILED). */
long pdfdev__EmbedPostScript(struct pdfdev *self, double x, double y, double w, double h, double *bbox, char *code, long len)
{
    struct pdfstate *st = self->st;
    unsigned char *pdf;
    size_t pdflen;
    struct pdfimp *imp;
    struct pdfimp_out out;
    double bw, bh, v[6];
    long obj;
    char tmp[48];
    int nogs = 0;

    if (!st->inpage || code == NULL || len <= 0 || bbox == NULL)
	return printdev_EMBEDFAILED;
    bw = bbox[2] - bbox[0];
    bh = bbox[3] - bbox[1];
    if (bw <= 0.0 || bh <= 0.0 || w <= 0.0 || h <= 0.0)
	return printdev_EMBEDFAILED;
    if (st->npageimgs >= st->imgcap) {
	int nc = st->imgcap ? st->imgcap * 2 : 8;
	long *np = (long *)realloc(st->pageimgs, sizeof(long) * nc);

	if (np == NULL)
	    return printdev_EMBEDFAILED;
	st->pageimgs = np;
	st->imgcap = nc;
    }
    pdf = pdfimp_Render(code, len, bbox, &pdflen, &nogs);
    if (pdf == NULL)
	return nogs ? printdev_EMBEDNOGS : printdev_EMBEDFAILED;
    imp = pdfimp_Parse(pdf, pdflen);
    if (imp == NULL) {
	free(pdf);
	return printdev_EMBEDFAILED;
    }
    out.alloc = ImpAlloc;
    out.begin = ImpBegin;
    out.put = ImpPut;
    out.rock = (void *)st;
    obj = pdfimp_Write(imp, &out, bw, bh);
    pdfimp_Free(imp);
    free(pdf);
    st->pageimgs[st->npageimgs++] = obj;

    cop(st, "q");
    cop(st, "0 g 0 G 1 w 0 J 0 j 10 M [] 0 d");
    v[0] = w / bw; v[1] = 0; v[2] = 0; v[3] = h / bh; v[4] = x; v[5] = y;
    cnums(st, 6, v, "cm");
    snprintf(tmp, sizeof(tmp), "/Im%ld Do", obj);
    cop(st, tmp);
    cop(st, "Q");
    return printdev_EMBEDDONE;
}
