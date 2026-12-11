/* pdfimp.c -- renders a PostScript program with Ghostscript and reads
   back the page it makes, so pdfdev can draw it as a form XObject.

   Ghostscript is asked for a plain PDF 1.4: an xref table, no object
   streams, uncompressed page content. The reader below handles only
   that shape, and refuses anything else: incremental updates, a
   missing or unreadable object, a stream whose length does not check
   out, a page that is rotated or has no MediaBox or Resources. Nothing
   is written until the page and every object its resources reference
   have been read, so a refusal leaves the output untouched.

   The objects are copied as they are, renumbered; stream data keeps
   its filters and is not decoded. The page content becomes the form's
   stream. Ghostscript's Info dictionary, metadata and file ID (which
   carry dates) are not referenced by the page and are not copied. */

#include <andrewos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "pdfimp.h"

#define PI_MAXOBJS 20000	/* objects one page may pull in */
#define PI_MAXXREF 1000000
#define PI_MAXDEPTH 64		/* nesting of arrays and dictionaries */
#define PI_TIMEOUT 60		/* seconds Ghostscript may take */

enum { PN_ATOM, PN_REF, PN_ARRAY, PN_DICT };

struct pnode {
    int type;
    const unsigned char *raw;	/* PN_ATOM: its text in the file */
    size_t rawlen;
    long num;			/* PN_REF: the object number */
    struct pnode **kid;		/* PN_ARRAY: items; PN_DICT: key, value, key, ... */
    int nkid, kidcap;
    struct pnode *nextalloc;
};

struct impobj {
    long newnum;
    struct pnode *val;
    const unsigned char *data;	/* stream data, or NULL */
    size_t datalen;
};

struct pdfimp {
    const unsigned char *buf;
    size_t len;
    long *xoff;			/* byte offset of object n; 0 if none */
    long xsize;
    int *map;			/* object n -> index in objs, or -1 */
    struct impobj **objs;
    int nobjs, objcap;
    struct pnode *allocs;
    struct pnode *resources;
    struct pnode *filter, *decodeparms;
    const unsigned char *content;
    size_t contentlen;
    unsigned char *contentcopy;	/* content joined from several streams */
};

struct lex {
    const unsigned char *p, *end;
};

/* ---- Ghostscript ---- */

static int WriteAll(const char *path, const char *s1, const char *code, long len, const char *s2)
{
    FILE *f = fopen(path, "w");
    int ok;

    if (f == NULL)
	return 0;
    fputs(s1, f);
    fwrite(code, 1, (size_t)len, f);
    fputs(s2, f);
    ok = !ferror(f);
    if (fclose(f) != 0)
	ok = 0;
    return ok;
}

static unsigned char *ReadAll(const char *path, size_t *outlen)
{
    FILE *f = fopen(path, "rb");
    unsigned char *b = NULL, *nb;
    size_t n = 0, cap = 0, got;

    if (f == NULL)
	return NULL;
    for (;;) {
	if (n == cap) {
	    cap = cap ? cap * 2 : 65536;
	    nb = (unsigned char *)realloc(b, cap);
	    if (nb == NULL) {
		free(b);
		fclose(f);
		return NULL;
	    }
	    b = nb;
	}
	got = fread(b + n, 1, cap - n, f);
	if (got == 0)
	    break;
	n += got;
    }
    if (ferror(f)) {
	free(b);
	b = NULL;
    }
    fclose(f);
    *outlen = n;
    return b;
}

/* Runs argv, its output thrown away. Returns its exit status (127 if it
   could not be started), or -1 if it could not be run or was stopped
   at the time limit. */
static int RunQuietly(char **argv)
{
    pid_t pid, r;
    int status, fd;
    long waited = 0;
    struct timespec ts;

    pid = fork();
    if (pid < 0)
	return -1;
    if (pid == 0) {
	fd = open("/dev/null", O_RDWR);
	if (fd >= 0) {
	    dup2(fd, 0);
	    dup2(fd, 1);
	    dup2(fd, 2);
	    if (fd > 2)
		close(fd);
	}
	execvp(argv[0], argv);
	_exit(127);
    }
    ts.tv_sec = 0;
    ts.tv_nsec = 20000000;
    for (;;) {
	r = waitpid(pid, &status, WNOHANG);
	if (r == pid)
	    break;
	if (r < 0 && errno != EINTR)
	    return -1;
	if (waited >= PI_TIMEOUT * 50) {
	    kill(pid, SIGTERM);
	    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	    return -1;
	}
	nanosleep(&ts, NULL);
	waited++;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Runs the program through Ghostscript, to a PDF (*pdf set) or, with pdf
   NULL, to no output at all, just to see that it runs. Returns 1 if it
   ran, 0 if it failed, -1 if gs could not be started. */
static int Ghostscript(const char *code, long len, const double *bbox, unsigned char **pdf, size_t *outlen)
{
    char dir[1024], inpath[1100], outpath[1100], outarg[1200], warg[64], harg[64];
    char head[512];
    const char *tmp = getenv("TMPDIR");
    double bw = bbox[2] - bbox[0], bh = bbox[3] - bbox[1];
    char *argv[20];
    int ac = 0, st, res = 0;

    if (code == NULL || len <= 0 || bw <= 0.0 || bh <= 0.0 || bw > 14400.0 || bh > 14400.0)
	return 0;
    if (tmp == NULL || *tmp == '\0')
	tmp = "/tmp";
    snprintf(dir, sizeof(dir), "%s/auisps.XXXXXX", tmp);
    if (mkdtemp(dir) == NULL)
	return 0;
    snprintf(inpath, sizeof(inpath), "%s/in.ps", dir);
    snprintf(outpath, sizeof(outpath), "%s/out.pdf", dir);
    snprintf(head, sizeof(head),
	     "%%!PS\n/AUISpsState save def /AUISpsDicts countdictstack def /AUISpsOps count 1 sub def\n"
	     "userdict begin /showpage {} def\n%.4f %.4f translate\n",
	     -bbox[0], -bbox[1]);
    if (WriteAll(inpath, head, code, len,
		 "\ncount AUISpsOps sub {pop} repeat countdictstack AUISpsDicts sub {end} repeat\n"
		 "AUISpsState restore\nshowpage\n")) {
	snprintf(outarg, sizeof(outarg), "-sOutputFile=%s", outpath);
	snprintf(warg, sizeof(warg), "-dDEVICEWIDTHPOINTS=%ld", (long)ceil(bw));
	snprintf(harg, sizeof(harg), "-dDEVICEHEIGHTPOINTS=%ld", (long)ceil(bh));
	argv[ac++] = "gs";
	argv[ac++] = "-q";
	argv[ac++] = "-dSAFER";
	argv[ac++] = "-dBATCH";
	argv[ac++] = "-dNOPAUSE";
	if (pdf != NULL) {
	    argv[ac++] = "-sDEVICE=pdfwrite";
	    argv[ac++] = "-dCompatibilityLevel=1.4";
	    argv[ac++] = "-dCompressPages=false";
	    argv[ac++] = "-dWriteObjStms=false";
	    argv[ac++] = "-dWriteXRefStm=false";
	    argv[ac++] = "-dAutoRotatePages=/None";
	    argv[ac++] = "-dParseDSCComments=false";
	    argv[ac++] = outarg;
	}
	else
	    argv[ac++] = "-sDEVICE=nullpage";
	argv[ac++] = warg;
	argv[ac++] = harg;
	argv[ac++] = "-dFIXEDMEDIA";
	argv[ac++] = inpath;
	argv[ac] = NULL;
	st = RunQuietly(argv);
	if (st == 127)
	    res = -1;
	else if (st == 0) {
	    res = 1;
	    if (pdf != NULL && (*pdf = ReadAll(outpath, outlen)) == NULL)
		res = 0;
	}
    }
    unlink(inpath);
    unlink(outpath);
    rmdir(dir);
    return res;
}

unsigned char *pdfimp_Render(const char *code, long len, const double *bbox, size_t *outlen, int *nogs)
{
    unsigned char *pdf = NULL;
    int res = Ghostscript(code, len, bbox, &pdf, outlen);

    *nogs = (res == -1);
    if (res != 1)
	return NULL;
    return pdf;
}

int pdfimp_Check(const char *code, long len, const double *bbox)
{
    return Ghostscript(code, len, bbox, NULL, NULL);
}

/* ---- lexer ---- */

static int IsWhite(int c)
{
    return c == 0 || c == 9 || c == 10 || c == 12 || c == 13 || c == 32;
}

static int IsDelim(int c)
{
    return c != 0 && strchr("()<>[]{}/%", c) != NULL;
}

static void SkipWhite(struct lex *L)
{
    while (L->p < L->end) {
	if (IsWhite(*L->p))
	    L->p++;
	else if (*L->p == '%') {
	    while (L->p < L->end && *L->p != '\n' && *L->p != '\r')
		L->p++;
	}
	else
	    break;
    }
}

/* The next token; 0 at the end or on a malformed one. */
static int Token(struct lex *L, const unsigned char **t, size_t *tl)
{
    const unsigned char *s;
    int c, depth;

    SkipWhite(L);
    if (L->p >= L->end)
	return 0;
    s = L->p;
    c = *s;
    if (c == '(') {
	L->p++;
	depth = 1;
	while (depth > 0 && L->p < L->end) {
	    c = *L->p++;
	    if (c == '\\') {
		if (L->p < L->end)
		    L->p++;
	    }
	    else if (c == '(')
		depth++;
	    else if (c == ')')
		depth--;
	}
	if (depth > 0)
	    return 0;
    }
    else if (c == '<') {
	if (s + 1 < L->end && s[1] == '<')
	    L->p += 2;
	else {
	    while (L->p < L->end && *L->p != '>')
		L->p++;
	    if (L->p >= L->end)
		return 0;
	    L->p++;
	}
    }
    else if (c == '>') {
	if (s + 1 < L->end && s[1] == '>')
	    L->p += 2;
	else
	    return 0;
    }
    else if (c == '[' || c == ']' || c == '{' || c == '}')
	L->p++;
    else if (c == ')')
	return 0;
    else {
	if (c == '/')
	    L->p++;
	while (L->p < L->end && !IsWhite(*L->p) && !IsDelim(*L->p))
	    L->p++;
    }
    *t = s;
    *tl = (size_t)(L->p - s);
    return 1;
}

static int TokIs(const unsigned char *t, size_t tl, const char *s)
{
    return tl == strlen(s) && memcmp(t, s, tl) == 0;
}

static int IsInt(const unsigned char *t, size_t tl)
{
    size_t i = 0;

    if (tl > 0 && (t[0] == '+' || t[0] == '-'))
	i = 1;
    if (i >= tl || tl > 20)
	return 0;
    for (; i < tl; i++)
	if (t[i] < '0' || t[i] > '9')
	    return 0;
    return 1;
}

static long ToLong(const unsigned char *t, size_t tl)
{
    char b[32];

    if (tl >= sizeof(b))
	return -1;
    memcpy(b, t, tl);
    b[tl] = '\0';
    return strtol(b, NULL, 10);
}

/* ---- objects ---- */

static struct pnode *NewNode(struct pdfimp *imp, int type)
{
    struct pnode *n = (struct pnode *)calloc(1, sizeof(struct pnode));

    if (n == NULL)
	return NULL;
    n->type = type;
    n->nextalloc = imp->allocs;
    imp->allocs = n;
    return n;
}

static int AddKid(struct pnode *n, struct pnode *k)
{
    struct pnode **nk;

    if (k == NULL)
	return 0;
    if (n->nkid >= n->kidcap) {
	int nc = n->kidcap ? n->kidcap * 2 : 8;

	nk = (struct pnode **)realloc(n->kid, sizeof(struct pnode *) * nc);
	if (nk == NULL)
	    return 0;
	n->kid = nk;
	n->kidcap = nc;
    }
    n->kid[n->nkid++] = k;
    return 1;
}

static struct pnode *ParseValue(struct pdfimp *imp, struct lex *L, int depth)
{
    const unsigned char *t, *t2, *t3, *save;
    size_t tl, tl2, tl3;
    struct pnode *n, *k;

    if (depth > PI_MAXDEPTH || !Token(L, &t, &tl))
	return NULL;
    if (TokIs(t, tl, "<<") || TokIs(t, tl, "[")) {
	int isdict = (t[0] == '<');

	n = NewNode(imp, isdict ? PN_DICT : PN_ARRAY);
	if (n == NULL)
	    return NULL;
	for (;;) {
	    save = L->p;
	    if (!Token(L, &t2, &tl2))
		return NULL;
	    if (TokIs(t2, tl2, isdict ? ">>" : "]"))
		return n;
	    if (isdict) {
		if (t2[0] != '/' || (k = NewNode(imp, PN_ATOM)) == NULL)
		    return NULL;
		k->raw = t2;
		k->rawlen = tl2;
		if (!AddKid(n, k))
		    return NULL;
	    }
	    else
		L->p = save;
	    if (!AddKid(n, ParseValue(imp, L, depth + 1)))
		return NULL;
	}
    }
    if (TokIs(t, tl, "]") || TokIs(t, tl, ">>") || TokIs(t, tl, "{") || TokIs(t, tl, "}"))
	return NULL;
    if (IsInt(t, tl)) {
	save = L->p;
	if (Token(L, &t2, &tl2) && IsInt(t2, tl2) && Token(L, &t3, &tl3) && TokIs(t3, tl3, "R")) {
	    if ((n = NewNode(imp, PN_REF)) == NULL)
		return NULL;
	    n->num = ToLong(t, tl);
	    return n;
	}
	L->p = save;
    }
    if ((n = NewNode(imp, PN_ATOM)) == NULL)
	return NULL;
    n->raw = t;
    n->rawlen = tl;
    return n;
}

static struct pnode *DictGet(struct pnode *d, const char *key)
{
    int i;

    if (d == NULL || d->type != PN_DICT)
	return NULL;
    for (i = 0; i + 1 < d->nkid; i += 2)
	if (TokIs(d->kid[i]->raw, d->kid[i]->rawlen, key))
	    return d->kid[i + 1];
    return NULL;
}

static int AtomIs(struct pnode *n, const char *s)
{
    return n != NULL && n->type == PN_ATOM && TokIs(n->raw, n->rawlen, s);
}

static int HasRef(struct pnode *n, int depth)
{
    int i;

    if (n == NULL || depth > PI_MAXDEPTH)
	return 1;
    if (n->type == PN_REF)
	return 1;
    for (i = 0; i < n->nkid; i++)
	if (HasRef(n->kid[i], depth + 1))
	    return 1;
    return 0;
}

/* Reads object n: its value and, for a stream, its data. A stream's
   length may itself be an indirect object (lendepth stops a loop). */
static int ParseObj(struct pdfimp *imp, long n, struct pnode **val, const unsigned char **data, size_t *dlen, int lendepth)
{
    struct lex L;
    const unsigned char *t, *save;
    size_t tl;
    struct pnode *v, *lnode;
    long len;

    *val = NULL;
    *data = NULL;
    *dlen = 0;
    if (n <= 0 || n >= imp->xsize || imp->xoff[n] <= 0 || (size_t)imp->xoff[n] >= imp->len)
	return 0;
    L.p = imp->buf + imp->xoff[n];
    L.end = imp->buf + imp->len;
    if (!Token(&L, &t, &tl) || !IsInt(t, tl) || ToLong(t, tl) != n
	|| !Token(&L, &t, &tl) || !IsInt(t, tl) || !Token(&L, &t, &tl) || !TokIs(t, tl, "obj"))
	return 0;
    if ((v = ParseValue(imp, &L, 0)) == NULL)
	return 0;
    save = L.p;
    if (Token(&L, &t, &tl) && TokIs(t, tl, "stream")) {
	if (v->type != PN_DICT || lendepth > 0)
	    return 0;
	lnode = DictGet(v, "/Length");
	if (lnode != NULL && lnode->type == PN_REF) {
	    struct pnode *lv;
	    const unsigned char *ld;
	    size_t ll;

	    if (!ParseObj(imp, lnode->num, &lv, &ld, &ll, lendepth + 1) || ld != NULL)
		return 0;
	    lnode = lv;
	}
	if (lnode == NULL || lnode->type != PN_ATOM || !IsInt(lnode->raw, lnode->rawlen))
	    return 0;
	len = ToLong(lnode->raw, lnode->rawlen);
	if (L.p < L.end && *L.p == '\r')
	    L.p++;
	if (L.p < L.end && *L.p == '\n')
	    L.p++;
	if (len < 0 || (size_t)(L.end - L.p) < (size_t)len)
	    return 0;
	*data = L.p;
	*dlen = (size_t)len;
	L.p += len;
	if (!Token(&L, &t, &tl) || !TokIs(t, tl, "endstream"))
	    return 0;
    }
    else
	L.p = save;
    *val = v;
    return 1;
}

/* An object that is not a stream, through any reference. */
static struct pnode *Resolve(struct pdfimp *imp, struct pnode *n)
{
    struct pnode *v;
    const unsigned char *d;
    size_t dl;

    if (n == NULL || n->type != PN_REF)
	return n;
    if (!ParseObj(imp, n->num, &v, &d, &dl, 0) || d != NULL)
	return NULL;
    return v;
}

static int AddObj(struct pdfimp *imp, long n)
{
    struct impobj *o, **no;
    struct pnode *type;

    if (n <= 0 || n >= imp->xsize)
	return 0;
    if (imp->map[n] >= 0)
	return 1;
    if (imp->nobjs >= PI_MAXOBJS)
	return 0;
    if ((o = (struct impobj *)calloc(1, sizeof(struct impobj))) == NULL)
	return 0;
    if (imp->nobjs >= imp->objcap) {
	int nc = imp->objcap ? imp->objcap * 2 : 32;

	no = (struct impobj **)realloc(imp->objs, sizeof(struct impobj *) * nc);
	if (no == NULL) {
	    free(o);
	    return 0;
	}
	imp->objs = no;
	imp->objcap = nc;
    }
    imp->objs[imp->nobjs] = o;
    imp->map[n] = imp->nobjs++;
    if (!ParseObj(imp, n, &o->val, &o->data, &o->datalen, 0))
	return 0;
    /* resources never lead back into the page tree */
    type = DictGet(o->val, "/Type");
    if (AtomIs(type, "/Page") || AtomIs(type, "/Pages") || AtomIs(type, "/Catalog"))
	return 0;
    return 1;
}

/* Adds every object n refers to; a stream's /Length is written afresh. */
static int Collect(struct pdfimp *imp, struct pnode *n, int depth, int skiplength)
{
    int i;

    if (n == NULL || depth > PI_MAXDEPTH)
	return 0;
    if (n->type == PN_REF)
	return AddObj(imp, n->num);
    if (n->type == PN_ARRAY) {
	for (i = 0; i < n->nkid; i++)
	    if (!Collect(imp, n->kid[i], depth + 1, 0))
		return 0;
    }
    else if (n->type == PN_DICT) {
	for (i = 0; i + 1 < n->nkid; i += 2)
	    if (!(skiplength && AtomIs(n->kid[i], "/Length")) && !Collect(imp, n->kid[i + 1], depth + 1, 0))
		return 0;
    }
    return 1;
}

static int ReadXref(struct pdfimp *imp, struct pnode **trailer)
{
    const unsigned char *b = imp->buf, *t;
    size_t tl, i, k;
    long off, start, count, o, *nx;
    struct lex L;

    if (imp->len < 20)
	return 0;
    for (i = imp->len - 9; ; i--) {
	if (memcmp(b + i, "startxref", 9) == 0)
	    break;
	if (i == 0 || imp->len - i > 2048)
	    return 0;
    }
    L.p = b + i + 9;
    L.end = b + imp->len;
    if (!Token(&L, &t, &tl) || !IsInt(t, tl) || (off = ToLong(t, tl)) <= 0 || (size_t)off >= imp->len)
	return 0;
    L.p = b + off;
    if (!Token(&L, &t, &tl) || !TokIs(t, tl, "xref"))
	return 0;
    for (;;) {
	if (!Token(&L, &t, &tl))
	    return 0;
	if (TokIs(t, tl, "trailer"))
	    break;
	if (!IsInt(t, tl) || (start = ToLong(t, tl)) < 0 || !Token(&L, &t, &tl) || !IsInt(t, tl)
	    || (count = ToLong(t, tl)) < 0 || start + count > PI_MAXXREF)
	    return 0;
	if (start + count > imp->xsize) {
	    nx = (long *)realloc(imp->xoff, sizeof(long) * (start + count));
	    if (nx == NULL)
		return 0;
	    for (o = imp->xsize; o < start + count; o++)
		nx[o] = 0;
	    imp->xoff = nx;
	    imp->xsize = start + count;
	}
	for (k = 0; k < (size_t)count; k++) {
	    if (!Token(&L, &t, &tl) || !IsInt(t, tl))
		return 0;
	    o = ToLong(t, tl);
	    if (!Token(&L, &t, &tl) || !IsInt(t, tl) || !Token(&L, &t, &tl))
		return 0;
	    if (TokIs(t, tl, "n"))
		imp->xoff[start + k] = o;
	    else if (!TokIs(t, tl, "f"))
		return 0;
	}
    }
    *trailer = ParseValue(imp, &L, 0);
    if (*trailer == NULL || (*trailer)->type != PN_DICT || DictGet(*trailer, "/Prev") != NULL)
	return 0;
    return 1;
}

static int ReadContent(struct pdfimp *imp, struct pnode *c)
{
    struct pnode *v;
    const unsigned char *d;
    size_t dl, total = 0;
    int i;

    if (c == NULL)
	return 0;
    if (c->type == PN_REF) {
	if (!ParseObj(imp, c->num, &v, &d, &dl, 0) || d == NULL)
	    return 0;
	imp->filter = DictGet(v, "/Filter");
	imp->decodeparms = DictGet(v, "/DecodeParms");
	if ((imp->filter != NULL && HasRef(imp->filter, 0)) || (imp->decodeparms != NULL && HasRef(imp->decodeparms, 0)))
	    return 0;
	imp->content = d;
	imp->contentlen = dl;
	return 1;
    }
    if (c->type != PN_ARRAY || c->nkid == 0)
	return 0;
    /* several streams are joined, which needs them unfiltered */
    for (i = 0; i < c->nkid; i++) {
	if (c->kid[i]->type != PN_REF || !ParseObj(imp, c->kid[i]->num, &v, &d, &dl, 0) || d == NULL
	    || DictGet(v, "/Filter") != NULL)
	    return 0;
	total += dl + 1;
    }
    if ((imp->contentcopy = (unsigned char *)malloc(total + 1)) == NULL)
	return 0;
    imp->contentlen = 0;
    for (i = 0; i < c->nkid; i++) {
	ParseObj(imp, c->kid[i]->num, &v, &d, &dl, 0);
	memcpy(imp->contentcopy + imp->contentlen, d, dl);
	imp->contentlen += dl;
	imp->contentcopy[imp->contentlen++] = '\n';
    }
    imp->content = imp->contentcopy;
    return 1;
}

struct pdfimp *pdfimp_Parse(const unsigned char *pdf, size_t len)
{
    struct pdfimp *imp;
    struct pnode *trailer, *root, *pages, *kids, *node = NULL, *rot;
    long i;
    int depth, ok = 0;

    if (pdf == NULL || (imp = (struct pdfimp *)calloc(1, sizeof(struct pdfimp))) == NULL)
	return NULL;
    imp->buf = pdf;
    imp->len = len;
    if (!ReadXref(imp, &trailer))
	goto done;
    if ((imp->map = (int *)malloc(sizeof(int) * (imp->xsize + 1))) == NULL)
	goto done;
    for (i = 0; i <= imp->xsize; i++)
	imp->map[i] = -1;
    root = Resolve(imp, DictGet(trailer, "/Root"));
    pages = Resolve(imp, DictGet(root, "/Pages"));
    for (depth = 0; pages != NULL && depth < 32; depth++) {
	kids = Resolve(imp, DictGet(pages, "/Kids"));
	if (kids == NULL || kids->type != PN_ARRAY || kids->nkid == 0)
	    break;
	node = Resolve(imp, kids->kid[0]);
	if (node == NULL || !AtomIs(DictGet(node, "/Type"), "/Pages"))
	    break;
	pages = node;
	node = NULL;
    }
    if (node == NULL || node->type != PN_DICT || !AtomIs(DictGet(node, "/Type"), "/Page"))
	goto done;
    rot = DictGet(node, "/Rotate");
    if (rot != NULL && !AtomIs(rot, "0"))
	goto done;
    imp->resources = DictGet(node, "/Resources");
    if (imp->resources == NULL || !Collect(imp, imp->resources, 0, 0))
	goto done;
    for (i = 0; i < imp->nobjs; i++)
	if (!Collect(imp, imp->objs[i]->val, 0, imp->objs[i]->data != NULL))
	    goto done;
    if (!ReadContent(imp, DictGet(node, "/Contents")))
	goto done;
    ok = 1;
done:
    if (!ok) {
	pdfimp_Free(imp);
	return NULL;
    }
    return imp;
}

/* ---- writing ---- */

static void Put(struct pdfimp_out *out, const char *s)
{
    out->put(out->rock, s, strlen(s));
}

static void WriteNode(struct pdfimp *imp, struct pdfimp_out *out, struct pnode *n, int skiplength)
{
    char b[48];
    int i;

    switch (n->type) {
	case PN_ATOM:
	    out->put(out->rock, n->raw, n->rawlen);
	    break;
	case PN_REF:
	    snprintf(b, sizeof(b), "%ld 0 R", imp->objs[imp->map[n->num]]->newnum);
	    Put(out, b);
	    break;
	case PN_ARRAY:
	    Put(out, "[");
	    for (i = 0; i < n->nkid; i++) {
		if (i > 0)
		    Put(out, " ");
		WriteNode(imp, out, n->kid[i], 0);
	    }
	    Put(out, "]");
	    break;
	case PN_DICT:
	    Put(out, "<<");
	    for (i = 0; i + 1 < n->nkid; i += 2) {
		if (skiplength && AtomIs(n->kid[i], "/Length"))
		    continue;
		Put(out, " ");
		WriteNode(imp, out, n->kid[i], 0);
		Put(out, " ");
		WriteNode(imp, out, n->kid[i + 1], 0);
	    }
	    if (!skiplength)
		Put(out, " >>");
	    break;
    }
}

static void WriteStream(struct pdfimp_out *out, const unsigned char *data, size_t len)
{
    char b[64];

    snprintf(b, sizeof(b), " /Length %lu >>\nstream\n", (unsigned long)len);
    Put(out, b);
    out->put(out->rock, data, len);
    Put(out, "\nendstream\nendobj\n");
}

long pdfimp_Write(struct pdfimp *imp, struct pdfimp_out *out, double bw, double bh)
{
    long form;
    int i;
    char b[160];

    form = out->alloc(out->rock);
    for (i = 0; i < imp->nobjs; i++)
	imp->objs[i]->newnum = out->alloc(out->rock);
    out->begin(out->rock, form);
    snprintf(b, sizeof(b), "<< /Type /XObject /Subtype /Form /BBox [0 0 %.4f %.4f] /Resources ", bw, bh);
    Put(out, b);
    WriteNode(imp, out, imp->resources, 0);
    if (imp->filter != NULL) {
	Put(out, " /Filter ");
	WriteNode(imp, out, imp->filter, 0);
    }
    if (imp->decodeparms != NULL) {
	Put(out, " /DecodeParms ");
	WriteNode(imp, out, imp->decodeparms, 0);
    }
    WriteStream(out, imp->content, imp->contentlen);
    for (i = 0; i < imp->nobjs; i++) {
	struct impobj *o = imp->objs[i];

	out->begin(out->rock, o->newnum);
	if (o->data != NULL) {
	    WriteNode(imp, out, o->val, 1);
	    WriteStream(out, o->data, o->datalen);
	}
	else {
	    WriteNode(imp, out, o->val, 0);
	    Put(out, "\nendobj\n");
	}
    }
    return form;
}

void pdfimp_Free(struct pdfimp *imp)
{
    struct pnode *n, *next;
    int i;

    if (imp == NULL)
	return;
    for (n = imp->allocs; n != NULL; n = next) {
	next = n->nextalloc;
	free(n->kid);
	free(n);
    }
    for (i = 0; i < imp->nobjs; i++)
	free(imp->objs[i]);
    free(imp->objs);
    free(imp->xoff);
    free(imp->map);
    free(imp->contentcopy);
    free(imp);
}
