/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
 * eqprint.c
 * Printing of equations through a printdev.
 *
 * The layout follows the rules of the screen formatter in draweqv.c
 * (groups, scripts, piles, Knuth spacing, extendables) but works on a
 * private tree of boxes measured in points with AFM font metrics, so it
 * needs no window and never touches the geometry stored in the
 * formulas of the data object.  The numeric tables (spacing, h_space,
 * v_thin_space, v_thick_space, enscript, enpile and the font sizes in
 * fonts) are shared with draweqv.c; keep the structure of the routines
 * below in step with eqview_FormatGroup, eqview_FormatSimple and
 * eqview_FormatExtendable there.
 *
 * Coordinates inside a box: x grows right from the box's left edge, y
 * grows up from the box's baseline.  printdev uses the same orientation.
 */

#include <andrewos.h>
#include <class.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <eq.ih>
#include <exfont.h>
#include <view.ih>
#include <graphic.ih>
#include <rect.h>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>
#define AUXMODULE 1
#include <eqv.eh>

extern char *AndrewDir(char *str);

/* tables defined in draweqv.c */
extern enum space spacing[(int)MAX_genre][(int)MAX_genre];
extern int h_space[(int)MAX_space][(int)MAX_eqstyle];
extern int v_thin_space[(int)MAX_eqstyle];
extern int v_thick_space[(int)MAX_eqstyle];
extern enum eqstyle enscript[];
extern enum eqstyle enpile[];
extern struct {
    char *fontfamily;
    long fontstyle;
    long fontsize;
    struct fontdesc *font;
} fonts[(int)MAX_simple][(int)MAX_eqstyle];

#define MAXDEPTH 40

/* the four faces an equation prints with */
enum { FID_ROMAN, FID_ITALIC, FID_BOLD, FID_SYMBOL, NFID };

static char *fontnames[NFID] = {
    "Times-Roman", "Times-Italic", "Times-Bold", "Symbol"
};

struct fmet {
    boolean tried;
    struct printfont *pf;
    short lly[256], ury[256];	/* glyph extents in 1/1000 em */
};

static struct fmet fmets[NFID];

/*
 * Load the glyph extents of one face from its AFM file.  Codes that the
 * file does not give keep a generic extent, so a missing file still
 * lays out.
 */
static struct fmet *EpMet(int id)
{
    struct fmet *m = &fmets[id];
    char *dir, path[1024], line[512];
    FILE *fp;
    int c;

    if (m->tried)
	return m;
    m->tried = TRUE;
    for (c = 0; c < 256; c++) {
	m->lly[c] = -200;
	m->ury[c] = 700;
    }
    m->pf = printfont_LookupByName(fontnames[id]);
    dir = getenv("PRINTFONT_AFMDIR");
    if (dir == NULL || *dir == '\0')
	dir = AndrewDir("/lib/afm");
    snprintf(path, sizeof(path), "%s/%s.afm", dir, fontnames[id]);
    fp = fopen(path, "r");
    if (fp == NULL)
	return m;
    while (fgets(line, sizeof(line), fp) != NULL) {
	char *p, *q;
	long code, lly, ury;

	if (strncmp(line, "C ", 2) != 0)
	    continue;
	code = strtol(line + 2, NULL, 10);
	p = strstr(line, " B ");
	if (code < 0 || code > 255 || p == NULL)
	    continue;
	q = p + 3;
	strtol(q, &q, 10);
	lly = strtol(q, &q, 10);
	strtol(q, &q, 10);
	ury = strtol(q, &q, 10);
	m->lly[code] = (short) lly;
	m->ury[code] = (short) ury;
    }
    fclose(fp);
    return m;
}

static double EpWidth(int id, double size, char *s, long len)
{
    struct fmet *m = EpMet(id);

    if (m->pf == NULL)
	return 0.5 * size * len;
    return printfont_StringWidth(m->pf, s, len, size);
}

/* ---- boxes ------------------------------------------------------- */

enum optype { OP_TEXT, OP_LINE, OP_BRACKET, OP_RADICAL, OP_ELLIPSE };

struct op {
    int type;
    int font, len;
    double size;
    double x, y, x2, y2, w, h;
    int kind;
    char text[12];
};

struct ebox {
    double w, asc, desc;	/* asc and desc describe the ink only once set */
    int set;
    struct op *ops;
    int n, cap;
};

static boolean oom;	/* set when a box could not grow */

static void BoxInit(struct ebox *b)
{
    b->w = b->asc = b->desc = 0.0;
    b->set = 0;
    b->ops = NULL;
    b->n = b->cap = 0;
}

static void BoxFree(struct ebox *b)
{
    if (b->ops != NULL)
	free(b->ops);
    BoxInit(b);
}

static void BoxAdd(struct ebox *b, struct op *o)
{
    if (b->n >= b->cap) {
	int ncap = b->cap ? b->cap * 2 : 8;
	struct op *nops = (struct op *) realloc(b->ops, ncap * sizeof(struct op));

	if (nops == NULL) {
	    oom = TRUE;
	    return;
	}
	b->ops = nops;
	b->cap = ncap;
    }
    b->ops[b->n++] = *o;
}

/* Append src's marks, moved by (dx, dy), and grow dst to hold it. */
static void BoxMerge(struct ebox *dst, struct ebox *src, double dx, double dy)
{
    int i;

    for (i = 0; i < src->n; i++) {
	struct op o = src->ops[i];

	o.x += dx;
	o.y += dy;
	if (o.type == OP_LINE || o.type == OP_BRACKET || o.type == OP_RADICAL) {
	    o.x2 += dx;
	    o.y2 += dy;
	}
	if (o.type == OP_RADICAL)
	    o.h += dx;
	BoxAdd(dst, &o);
    }
    if (dx + src->w > dst->w)
	dst->w = dx + src->w;
    if (src->set) {
	if (!dst->set) {
	    dst->asc = dy + src->asc;
	    dst->desc = src->desc - dy;
	    dst->set = 1;
	} else {
	    if (dy + src->asc > dst->asc)
		dst->asc = dy + src->asc;
	    if (src->desc - dy > dst->desc)
		dst->desc = src->desc - dy;
	}
    }
}

/* Add a run of text; the box grows to its advance width and glyph extents. */
static void BoxText(struct ebox *b, int font, double size, double x, double y, char *s, long len)
{
    struct op o;
    struct fmet *m = EpMet(font);
    long i;
    double hi = -1e9, lo = 1e9, w;

    if (len <= 0)
	return;
    if (len > 11)
	len = 11;
    memset(&o, 0, sizeof(o));
    o.type = OP_TEXT;
    o.font = font;
    o.size = size;
    o.x = x;
    o.y = y;
    o.len = (int) len;
    memcpy(o.text, s, len);
    BoxAdd(b, &o);
    for (i = 0; i < len; i++) {
	unsigned char c = (unsigned char) s[i];

	if (m->ury[c] > hi)
	    hi = m->ury[c];
	if (m->lly[c] < lo)
	    lo = m->lly[c];
    }
    w = EpWidth(font, size, s, len);
    if (x + w > b->w)
	b->w = x + w;
    if (!b->set) {
	b->asc = y + hi * size / 1000.0;
	b->desc = -(y + lo * size / 1000.0);
	b->set = 1;
    } else {
	if (y + hi * size / 1000.0 > b->asc)
	    b->asc = y + hi * size / 1000.0;
	if (-(y + lo * size / 1000.0) > b->desc)
	    b->desc = -(y + lo * size / 1000.0);
    }
}

static void BoxLine(struct ebox *b, double x1, double y1, double x2, double y2, double lw)
{
    struct op o;

    memset(&o, 0, sizeof(o));
    o.type = OP_LINE;
    o.x = x1;
    o.y = y1;
    o.x2 = x2;
    o.y2 = y2;
    o.w = lw;
    BoxAdd(b, &o);
}

/* the center of a glyph's extent, in points above the baseline */
static double GlyphCenter(int font, double size, char c)
{
    struct fmet *m = EpMet(font);
    unsigned char u = (unsigned char) c;

    return (m->ury[u] + m->lly[u]) * 0.5 * size / 1000.0;
}

/* ---- sizes ------------------------------------------------------- */

static double StyleSize(enum eqstyle st)
{
    return (double) fonts[(int)ITALIC][(int)st].fontsize;
}

static double Axis(enum eqstyle st)
{
    return 0.26 * StyleSize(st);
}

static double Thick(enum eqstyle st)
{
    return 0.045 * StyleSize(st);
}

/* ---- atoms ------------------------------------------------------- */

#define BIGOPSCALE 1.4

static boolean IsBigOp(struct symbol *sy)
{
    char c;

    if (sy->type != SIMPLE || (enum simple) sy->what != SYM || sy->string == NULL)
	return FALSE;
    c = sy->string[0];
    return strchr("SPUVWXIC", c) != NULL && c != '\0';
}

/* Symbol-font code for one character of a symbol's string; -1 for none. */
static int SymbolCode(struct symbol *sy, unsigned char c)
{
    switch ((enum simple) sy->what) {
	case SYMBOL:
	    if (strcmp(sy->name, "dot") == 0)
		return 0xD7;
	    return c;
	case SYMBOLA:
	    switch (c) {
		case '9': return 0xB9;
		case '.': return 0xBB;
		case 'Y': return 0xD9;
		case 'Z': return 0xDA;
	    }
	    return c;
	case SYM:
	    switch (c) {
		case 'S': return 0xE5;
		case 'P': return 0xD5;
		case 'U': return 0xC8;
		case 'V': return 0xDA;
		case 'W': return 0xC7;
		case 'X': return 0xD9;
		case 'I': return 0xF2;
		case 'C': return 0xF2;
		case '%': return 0xA5;
		case 'p': return 0xB1;
		case '*': return 0xB4;
		case 'l': return 0xA3;
		case 'g': return 0xB3;
		case '\\': return 0xAF;
		case ']': return 0xAE;
		case '^': return 0xAD;
		case '_': return 0xAC;
		case '\'': return 0xA2;
		case 'z': return -1;
	    }
	    return c;
	default:
	    return c;
    }
}

/* the box of a SIMPLE symbol (eqview_FormatSimple) */
static void AtomBox(struct ebox *b, struct symbol *sy, enum eqstyle style)
{
    int what = (int) sy->what;
    double size = (double) fonts[what][(int)style].fontsize;
    char *s = sy->string;
    unsigned char buf[12];
    int font, n = 0;

    BoxInit(b);
    if (s == NULL || *s == '\0')
	return;
    switch ((enum simple) what) {
	case ITALIC:
	    font = FID_ITALIC;
	    break;
	case BOLD:
	    font = FID_BOLD;
	    break;
	case ROMAN:
	    font = FID_ROMAN;
	    break;
	default:
	    font = FID_SYMBOL;
	    break;
    }
    if (font == FID_SYMBOL) {
	/* minus-or-plus has no glyph: a minus stacked over a plus */
	if ((enum simple) what == SYM && s[0] == 'm' && s[1] == '\0') {
	    double sz = 0.85 * size;

	    BoxText(b, FID_SYMBOL, sz, 0.0, 0.17 * size, "-", 1);
	    BoxText(b, FID_SYMBOL, sz, 0.0, -0.17 * size, "+", 1);
	    return;
	}
	for (; *s != '\0' && n < 11; s++) {
	    int code = SymbolCode(sy, (unsigned char) *s);

	    if (code >= 0)
		buf[n++] = (unsigned char) code;
	}
	if (n == 0)
	    return;
	if (IsBigOp(sy)) {
	    double big = size * BIGOPSCALE;
	    double dy = Axis(style) - GlyphCenter(FID_SYMBOL, big, (char) buf[0]);

	    BoxText(b, FID_SYMBOL, big, 0.0, dy, (char *) buf, n);
	    if (sy->string[0] == 'C') {
		/* circular integral: a ring across the integral sign */
		struct op o;
		double cx = EpWidth(FID_SYMBOL, big, (char *) buf, n) * 0.5;
		double cy = Axis(style);

		memset(&o, 0, sizeof(o));
		o.type = OP_ELLIPSE;
		o.x = cx - 0.17 * size;
		o.y = cy - 0.1 * size;
		o.x2 = 0.34 * size;
		o.y2 = 0.2 * size;
		o.w = 0.04 * size;
		BoxAdd(b, &o);
	    }
	    return;
	}
	BoxText(b, FID_SYMBOL, size, 0.0, 0.0, (char *) buf, n);
	return;
    }
    n = (int) strlen(s);
    BoxText(b, font, size, 0.0, 0.0, s, n);
}

/* ---- brackets, roots, rules (eqview_FormatExtendable) ------------- */

static boolean IsOpenBracket(int what)
{
    return what == EX_LPAREN || what == EX_LSQUARE || what == EX_LBRACE || what == EX_LANGLE;
}

static boolean IsCloseBracket(int what)
{
    return what == EX_RPAREN || what == EX_RSQUARE || what == EX_RBRACE || what == EX_RANGLE;
}

/* The height a bracket must cover for a neighbouring box, about the axis. */
static double CoverHeight(struct ebox *nb, enum eqstyle style)
{
    double axis = Axis(style), s = StyleSize(style), half, a, b;

    if (nb == NULL)
	return s;
    a = nb->asc - axis;
    b = nb->desc + axis;
    half = a > b ? a : b;
    if (half < 0.0)
	half = 0.0;
    return 2.0 * half + 0.1 * s;
}

/* A bracket of the family `what` covering height h, centered on the axis. */
static void BracketBox(struct ebox *b, int what, double h, enum eqstyle style)
{
    double s = StyleSize(style), axis = Axis(style);
    double w, pad = 0.04 * s;
    int fam = what;
    char code = 0;
    struct op o;

    BoxInit(b);
    if (h <= 1.3 * s) {
	switch (what) {
	    case EX_LPAREN: code = '('; break;
	    case EX_RPAREN: code = ')'; break;
	    case EX_LSQUARE: code = '['; break;
	    case EX_RSQUARE: code = ']'; break;
	    case EX_LBRACE: code = '{'; break;
	    case EX_RBRACE: code = '}'; break;
	    case EX_LANGLE: code = (char) 0xE1; break;
	    case EX_RANGLE: code = (char) 0xF1; break;
	    case EX_SLASH: code = '/'; break;
	}
	if (code != 0) {
	    BoxText(b, FID_SYMBOL, s, 0.0, 0.0, &code, 1);
	    return;
	}
    }
    switch (what) {
	case EX_LBRACE:
	case EX_RBRACE:
	    w = 0.4 * s;
	    break;
	case EX_SLASH:
	    w = 0.2 * s + 0.12 * h;
	    break;
	default:
	    w = 0.28 * s + 0.02 * h;
	    if (w > 0.5 * s)
		w = 0.5 * s;
	    break;
    }
    memset(&o, 0, sizeof(o));
    o.type = OP_BRACKET;
    o.kind = fam;
    o.x = pad;
    o.x2 = pad + w;
    o.y = axis - h / 2.0;
    o.y2 = axis + h / 2.0;
    o.w = 0.055 * s;
    BoxAdd(b, &o);
    b->w = w + 2.0 * pad;
    b->asc = o.y2;
    b->desc = -o.y;
    b->set = 1;
}

/* A radical over the box r (moved into the result), eqview's root atom. */
static void RootBox(struct ebox *b, struct ebox *r, enum eqstyle style)
{
    double s = StyleSize(style), radw = 0.55 * s, t = 0.05 * s;
    double top = r->asc + 0.12 * s, bot = -(r->desc + 0.1 * s);
    double pad = 0.05 * s;
    struct op o;

    BoxInit(b);
    memset(&o, 0, sizeof(o));
    o.type = OP_RADICAL;
    o.x = 0.0;
    o.y = bot;
    o.x2 = radw;
    o.y2 = top;
    o.h = radw + pad + r->w + 0.1 * s;
    o.w = t;
    BoxAdd(b, &o);
    b->w = o.h;
    b->asc = top + t;
    b->desc = -bot;
    b->set = 1;
    BoxMerge(b, r, radw + pad, 0.0);
}

/* ---- the formula tree -------------------------------------------- */

struct lctx {
    struct eq *eq;
    long n;
    boolean bad;
    int depth;
};

struct item {
    boolean isext;
    int state;			/* 0 pending, 1 done, 2 consumed by a root */
    boolean bigop;
    struct symbol *sym;
    enum genre genre;
    struct ebox box;
    struct ebox sc[(int)MAX_script];
    boolean hassc[(int)MAX_script];
    boolean hasbar[(int)MAX_script];
};

static void ItemInit(struct item *it)
{
    int k;

    memset(it, 0, sizeof(*it));
    BoxInit(&it->box);
    for (k = 0; k < (int)MAX_script; k++)
	BoxInit(&it->sc[k]);
}

static void ItemFree(struct item *it)
{
    int k;

    BoxFree(&it->box);
    for (k = 0; k < (int)MAX_script; k++)
	BoxFree(&it->sc[k]);
}

static void LayoutGroup(struct lctx *c, long *pos, enum eqstyle style, struct ebox *out, enum genre *genre);

/*
 * Attach the item's scripts to its box.  sup and sub go at the right
 * (at the corners of a big operator); above and below are centered.
 */
static void ApplyScripts(struct item *it, enum eqstyle cur)
{
    int k;
    boolean any = FALSE;
    struct ebox base, out;
    double s = StyleSize(cur), ss = StyleSize(enscript[(int)cur]);
    double W, bx, gap, cx, u, v, pad;

    for (k = 0; k < (int)MAX_script; k++)
	if (it->hassc[k] || it->hasbar[k])
	    any = TRUE;
    if (!any)
	return;
    base = it->box;
    BoxInit(&it->box);
    BoxInit(&out);
    for (k = 0; k < (int)MAX_script; k++)
	if (it->hasbar[k] && !it->hassc[k]) {
	    double t = Thick(cur);

	    it->sc[k].w = base.w;
	    it->sc[k].asc = it->sc[k].desc = t / 2.0;
	    it->sc[k].set = 1;
	    BoxLine(&it->sc[k], 0.0, 0.0, base.w, 0.0, t);
	    it->hassc[k] = TRUE;
	}
    W = base.w;
    if (it->hassc[(int)ABOVE] && it->sc[(int)ABOVE].w > W)
	W = it->sc[(int)ABOVE].w;
    if (it->hassc[(int)BELOW] && it->sc[(int)BELOW].w > W)
	W = it->sc[(int)BELOW].w;
    bx = (W - base.w) / 2.0;
    gap = v_thin_space[(int)cur] * s / 12.0 + 0.03 * s;
    BoxMerge(&out, &base, bx, 0.0);
    if (it->hassc[(int)ABOVE]) {
	struct ebox *a = &it->sc[(int)ABOVE];

	BoxMerge(&out, a, (W - a->w) / 2.0, base.asc + gap + a->desc);
    }
    if (it->hassc[(int)BELOW]) {
	struct ebox *a = &it->sc[(int)BELOW];

	BoxMerge(&out, a, (W - a->w) / 2.0, -(base.desc + gap + a->asc));
    }
    cx = W + 0.03 * s;
    pad = 0.0;
    u = v = 0.0;
    if (it->hassc[(int)SUP]) {
	struct ebox *a = &it->sc[(int)SUP];

	if (it->bigop)
	    u = base.asc - 0.25 * (a->asc + a->desc) - (a->asc - a->desc) / 2.0;
	else {
	    u = base.asc - 0.39 * ss;
	    if (u < 0.42 * s)
		u = 0.42 * s;
	}
	BoxMerge(&out, a, cx, u);
    }
    if (it->hassc[(int)SUB]) {
	struct ebox *a = &it->sc[(int)SUB];

	if (it->bigop)
	    v = base.desc - 0.25 * (a->asc + a->desc) + (a->asc - a->desc) / 2.0;
	else {
	    v = base.desc + 0.05 * ss;
	    if (v < 0.17 * s)
		v = 0.17 * s;
	}
	if (it->hassc[(int)SUP]) {
	    struct ebox *p = &it->sc[(int)SUP];
	    double room = (u - p->desc) - (a->asc - v);

	    if (room < 0.15 * ss)
		v += 0.15 * ss - room;
	}
	BoxMerge(&out, a, cx, -v);
    }
    (void) pad;
    BoxFree(&base);
    it->box = out;
}

/* One atom: a group, a simple symbol, or (as scripts) a bar. */
static void LayoutItem(struct lctx *c, long *pos, enum eqstyle cur, struct item *it)
{
    struct formula *f = eq_Access(c->eq, *pos);

    if (f == NULL) {
	c->bad = TRUE;
	return;
    }
    it->sym = f->symbol;
    it->genre = f->symbol->genre;
    switch (f->symbol->type) {
	case BEGIN:
	    LayoutGroup(c, pos, cur, &it->box, &it->genre);
	    break;
	case SIMPLE:
	    AtomBox(&it->box, f->symbol, cur);
	    it->bigop = IsBigOp(f->symbol);
	    (*pos)++;
	    break;
	case EXTEND:
	    it->isext = TRUE;
	    (*pos)++;
	    break;
	default:
	    c->bad = TRUE;
	    return;
    }
    /* scripts */
    for (;;) {
	struct formula *sf = eq_Access(c->eq, *pos), *of;
	int kind;
	struct ebox sb;
	enum genre g;
	boolean isbar;

	if (c->bad || sf == NULL || sf->symbol->type != SCRIPT)
	    break;
	kind = (int) sf->symbol->what;
	(*pos)++;
	of = eq_Access(c->eq, *pos);
	if (of == NULL) {
	    c->bad = TRUE;
	    break;
	}
	BoxInit(&sb);
	isbar = FALSE;
	switch (of->symbol->type) {
	    case BEGIN:
		LayoutGroup(c, pos, enscript[(int)cur], &sb, &g);
		break;
	    case SIMPLE:
		AtomBox(&sb, of->symbol, enscript[(int)cur]);
		(*pos)++;
		break;
	    case EXTEND:
		if (of->symbol->what == EX_BAR)
		    isbar = TRUE;
		else if (IsOpenBracket(of->symbol->what) || IsCloseBracket(of->symbol->what))
		    BracketBox(&sb, of->symbol->what, StyleSize(enscript[(int)cur]), enscript[(int)cur]);
		(*pos)++;
		break;
	    default:
		c->bad = TRUE;
		break;
	}
	if (c->bad) {
	    BoxFree(&sb);
	    break;
	}
	if (isbar) {
	    it->hasbar[kind] = TRUE;
	    BoxFree(&sb);
	    continue;
	}
	if (it->hassc[kind])
	    BoxFree(&it->sc[kind]);
	it->sc[kind] = sb;
	it->hassc[kind] = TRUE;
    }
    if (!it->isext && !c->bad) {
	ApplyScripts(it, cur);
	it->state = 1;
    }
}

/* Size a pending extendable from its neighbours. */
static void ResolveExt(struct lctx *c, struct item *items, int n, int i, enum eqstyle style, enum eqstyle cur)
{
    struct item *it = &items[i];
    struct item *l = NULL, *r = NULL;
    int what = (int) it->sym->what;
    double s = StyleSize(cur);

    if (it->state != 0)
	return;
    it->state = 1;
    if (i > 0 && items[i - 1].state == 1)
	l = &items[i - 1];
    if (i + 1 < n && items[i + 1].state != 2) {
	if (items[i + 1].isext && items[i + 1].state == 0 &&
	    (IsOpenBracket((int)items[i + 1].sym->what) || (int)items[i + 1].sym->what == EX_ROOT ||
	     (int)items[i + 1].sym->what == EX_SLASH))
	    ResolveExt(c, items, n, i + 1, style, cur);
	if (items[i + 1].state == 1)
	    r = &items[i + 1];
    }
    BoxFree(&it->box);
    BoxInit(&it->box);
    if (what >= EX_CTHIN && what <= EX_THICK) {
	it->box.w = h_space[what - EX_SPACE][(int)style] * s / 12.0;
    } else if (IsOpenBracket(what)) {
	BracketBox(&it->box, what, CoverHeight(r ? &r->box : NULL, cur), cur);
    } else if (IsCloseBracket(what)) {
	BracketBox(&it->box, what, CoverHeight(l ? &l->box : NULL, cur), cur);
    } else if (what == EX_SLASH) {
	double h1 = CoverHeight(l ? &l->box : NULL, cur);
	double h2 = CoverHeight(r ? &r->box : NULL, cur);

	BracketBox(&it->box, what, h1 > h2 ? h1 : h2, cur);
    } else if (what == EX_ROOT) {
	if (r != NULL) {
	    struct ebox rb = r->box;

	    BoxInit(&r->box);
	    r->state = 2;
	    RootBox(&it->box, &rb, cur);
	    BoxFree(&rb);
	} else {
	    BracketBox(&it->box, EX_LPAREN, s, cur);
	}
    }
    ApplyScripts(it, cur);
}

/*
 * One group: "{" [align] [eqstyle] item... "}"  (eqview_FormatGroup).
 * *pos is at the "{" on entry and after the "}" on exit.
 */
static void LayoutGroup(struct lctx *c, long *pos, enum eqstyle style, struct ebox *out, enum genre *genre)
{
    struct formula *f = eq_Access(c->eq, *pos);
    enum align align = HLIST;
    enum eqstyle cur = style;
    struct item *items = NULL;
    int n = 0, cap = 0, i;

    BoxInit(out);
    if (f == NULL || f->symbol->type != BEGIN || c->depth >= MAXDEPTH) {
	c->bad = TRUE;
	return;
    }
    c->depth++;
    *genre = f->symbol->genre;
    (*pos)++;
    f = eq_Access(c->eq, *pos);
    if (f != NULL && f->symbol->type == ALIGN) {
	align = (enum align) f->symbol->what;
	cur = enpile[(int)style];
	(*pos)++;
	f = eq_Access(c->eq, *pos);
    }
    if (f != NULL && f->symbol->type == EQSTYLE) {
	cur = (enum eqstyle) f->symbol->what;
	(*pos)++;
    }
    for (;;) {
	f = eq_Access(c->eq, *pos);
	if (f == NULL) {
	    c->bad = TRUE;
	    break;
	}
	if (f->symbol->type == END) {
	    (*pos)++;
	    break;
	}
	if (n >= cap) {
	    int ncap = cap ? cap * 2 : 16;
	    struct item *ni = (struct item *) realloc(items, ncap * sizeof(struct item));

	    if (ni == NULL) {
		c->bad = TRUE;
		break;
	    }
	    items = ni;
	    cap = ncap;
	}
	ItemInit(&items[n]);
	n++;
	LayoutItem(c, pos, cur, &items[n - 1]);
	if (c->bad)
	    break;
    }
    if (!c->bad) {
	double s = StyleSize(style);

	for (i = 0; i < n; i++)
	    if (items[i].isext && align == HLIST)
		ResolveExt(c, items, n, i, style, cur);
	if (align == HLIST) {
	    double x = 0.0;
	    int prev = -1;

	    for (i = 0; i < n; i++) {
		if (items[i].state == 2)
		    continue;
		if (prev >= 0)
		    x += h_space[(int)spacing[(int)items[prev].genre][(int)items[i].genre]][(int)style] * s / 12.0;
		BoxMerge(out, &items[i].box, x, 0.0);
		x += items[i].box.w;
		prev = i;
	    }
	    out->w = x;
	} else {
	    /* a pile: rows from top to bottom; over and bar are rules */
	    double sc = StyleSize(cur) / 12.0, pw = 0.0, ytop = 0.0, axisTop = -1.0, H, B;
	    double *top = (double *) calloc(n > 0 ? n : 1, sizeof(double));
	    int rule = 0;

	    if (top == NULL) {
		c->bad = TRUE;
	    } else {
		double t = Thick(cur), pad = 0.1 * StyleSize(cur);
		int lastrow = -1;

		for (i = 0; i < n; i++) {
		    if (items[i].isext) {
			int what = (int) items[i].sym->what;

			if (what == EX_OVER || what == EX_BAR) {
			    double lw = (i > 0) ? items[i - 1].box.w : 0.0;
			    double rw = (i + 1 < n) ? items[i + 1].box.w : 0.0;

			    BoxFree(&items[i].box);
			    items[i].box.w = (lw > rw ? lw : rw) + 2.0 * pad;
			    items[i].box.asc = items[i].box.desc = t / 2.0;
			    items[i].box.set = 1;
			    BoxLine(&items[i].box, 0.0, 0.0, items[i].box.w, 0.0, t);
			    items[i].state = 1;
			    rule = 1;
			} else {
			    ResolveExt(c, items, n, i, style, cur);
			}
		    }
		}
		for (i = 0; i < n; i++) {
		    double hr;

		    if (items[i].state == 2)
			continue;
		    if (items[i].box.w > pw)
			pw = items[i].box.w;
		    if (lastrow >= 0) {
			int either = items[i].isext || items[lastrow].isext;

			ytop += (either ? v_thin_space[(int)cur] : v_thick_space[(int)cur]) * sc;
		    }
		    top[i] = ytop;
		    hr = items[i].box.asc + items[i].box.desc;
		    if (items[i].isext && (items[i].sym->what == EX_OVER || items[i].sym->what == EX_BAR))
			axisTop = ytop + hr / 2.0;
		    ytop += hr;
		    lastrow = i;
		}
		H = ytop;
		if (axisTop < 0.0)
		    axisTop = H / 2.0;
		B = axisTop + Axis(style);
		for (i = 0; i < n; i++) {
		    double dx = 0.0, dy;

		    if (items[i].state == 2)
			continue;
		    if (align == CPILE)
			dx = (pw - items[i].box.w) / 2.0;
		    else if (align == RPILE)
			dx = pw - items[i].box.w;
		    dy = B - (top[i] + items[i].box.asc);
		    BoxMerge(out, &items[i].box, dx, dy);
		}
		out->w = pw;
		out->asc = B;
		out->desc = H - B;
		out->set = 1;
		(void) rule;
		free(top);
	    }
	}
    }
    for (i = 0; i < n; i++)
	ItemFree(&items[i]);
    if (items != NULL)
	free(items);
    c->depth--;
}

/* ---- the whole equation ------------------------------------------ */

/* Last resort for data the layout cannot follow: the tokens as one line. */
static void FallbackBox(struct lctx *c, struct ebox *out)
{
    char line[400];
    long i, len = 0;
    int fs = (int) StyleSize(T_EQSTYLE);

    BoxInit(out);
    line[0] = '\0';
    for (i = 0; i < c->n; i++) {
	struct formula *f = eq_Access(c->eq, i);
	char *nm;
	long l;

	if (f == NULL || f->symbol == NULL || f->symbol->name == NULL)
	    continue;
	nm = f->symbol->name;
	l = (long) strlen(nm);
	if (len + l + 2 >= (long) sizeof(line))
	    break;
	if (len > 0)
	    line[len++] = ' ';
	memcpy(line + len, nm, l);
	len += l;
	line[len] = '\0';
    }
    /* BoxText takes short runs, so write the line in pieces */
    for (i = 0; i < len;) {
	long run = len - i > 10 ? 10 : len - i;
	double x = EpWidth(FID_ROMAN, (double) fs, line, i);

	BoxText(out, FID_ROMAN, (double) fs, x, 0.0, line + i, run);
	i += run;
    }
}

/*
 * The box an equation reports to its parent: the ink extents widened to
 * include the baseline, plus a little room above and below.  A text line
 * holding an inset is as tall as the inset's box and no taller (text
 * lines get their slack from the font's nominal ascent and descent), so
 * without the room, two-row equations on neighbouring lines touch.
 */
static void FinishBox(struct ebox *b)
{
    double room = 0.15 * StyleSize(T_EQSTYLE);

    if (b->asc < 0.0)
	b->asc = 0.0;
    if (b->desc < 0.0)
	b->desc = 0.0;
    b->asc += room;
    b->desc += room;
    b->set = 1;
}

/* Lay out an eq; FALSE when it is empty. */
static boolean BuildBox(struct eqview *self, struct ebox *out)
{
    struct eq *e = (struct eq *) self->header.view.dataobject;
    struct lctx c;
    long pos = 0;
    enum genre g;

    BoxInit(out);
    if (e == NULL || eq_Size(e) < 2)
	return FALSE;
    c.eq = e;
    c.n = eq_Size(e);
    c.bad = FALSE;
    c.depth = 0;
    oom = FALSE;
    LayoutGroup(&c, &pos, T_EQSTYLE, out, &g);
    if (c.bad || oom) {
	BoxFree(out);
	oom = FALSE;
	FallbackBox(&c, out);
    }
    FinishBox(out);
    return TRUE;
}

/* ---- drawing ----------------------------------------------------- */

static void DrawBracket(struct printdev *d, struct op *o)
{
    double xl = o->x, xr = o->x2, yb = o->y, yt = o->y2;
    double h = yt - yb, ym = (yb + yt) / 2.0, xm = (xl + xr) / 2.0, w = xr - xl;
    boolean left = IsOpenBracket(o->kind);
    double xa, xb, q, cx;

    printdev_SetLineWidth(d, o->w);
    switch (o->kind) {
	case EX_LPAREN:
	case EX_RPAREN:
	    xa = left ? xr : xl;
	    cx = left ? xl - w / 3.0 : xr + w / 3.0;
	    printdev_MoveTo(d, xa, yt);
	    printdev_CurveTo(d, cx, yt - 0.25 * h, cx, yb + 0.25 * h, xa, yb);
	    break;
	case EX_LSQUARE:
	case EX_RSQUARE:
	    xa = left ? xr : xl;
	    xb = left ? xl : xr;
	    printdev_MoveTo(d, xa, yt);
	    printdev_LineTo(d, xb, yt);
	    printdev_LineTo(d, xb, yb);
	    printdev_LineTo(d, xa, yb);
	    break;
	case EX_LBRACE:
	case EX_RBRACE:
	    xa = left ? xr : xl;
	    xb = left ? xl : xr;
	    q = 0.45 * w;
	    printdev_MoveTo(d, xa, yt);
	    printdev_CurveTo(d, xm, yt, xm, yt - 0.4 * q, xm, yt - q);
	    printdev_LineTo(d, xm, ym + q);
	    printdev_CurveTo(d, xm, ym + 0.4 * q, xm, ym, xb, ym);
	    printdev_CurveTo(d, xm, ym, xm, ym - 0.4 * q, xm, ym - q);
	    printdev_LineTo(d, xm, yb + q);
	    printdev_CurveTo(d, xm, yb + 0.4 * q, xm, yb, xa, yb);
	    break;
	case EX_LANGLE:
	case EX_RANGLE:
	    xa = left ? xr : xl;
	    xb = left ? xl : xr;
	    printdev_MoveTo(d, xa, yt);
	    printdev_LineTo(d, xb, ym);
	    printdev_LineTo(d, xa, yb);
	    break;
	default:
	    printdev_MoveTo(d, xl, yb);
	    printdev_LineTo(d, xr, yt);
	    break;
    }
    printdev_Stroke(d);
}

static void DrawBox(struct printdev *d, struct ebox *b)
{
    int i, curfont = -1;
    double cursize = -1.0;

    for (i = 0; i < b->n; i++) {
	struct op *o = &b->ops[i];

	switch (o->type) {
	    case OP_TEXT:
		if (o->font != curfont || o->size != cursize) {
		    printdev_SetFont(d, EpMet(o->font)->pf, o->size);
		    curfont = o->font;
		    cursize = o->size;
		}
		printdev_ShowText(d, o->x, o->y, o->text, o->len);
		break;
	    case OP_LINE:
		printdev_SetLineWidth(d, o->w);
		printdev_MoveTo(d, o->x, o->y);
		printdev_LineTo(d, o->x2, o->y2);
		printdev_Stroke(d);
		break;
	    case OP_BRACKET:
		DrawBracket(d, o);
		break;
	    case OP_RADICAL: {
		double rw = o->x2 - o->x, hh = o->y2 - o->y;

		printdev_SetLineWidth(d, o->w);
		printdev_MoveTo(d, o->x, o->y + 0.42 * hh);
		printdev_LineTo(d, o->x + 0.18 * rw, o->y + 0.5 * hh);
		printdev_LineTo(d, o->x + 0.45 * rw, o->y);
		printdev_LineTo(d, o->x2, o->y2);
		printdev_LineTo(d, o->h, o->y2);
		printdev_Stroke(d);
		break;
	    }
	    case OP_ELLIPSE:
		printdev_SetLineWidth(d, o->w);
		printdev_Ellipse(d, o->x, o->y, o->x2, o->y2);
		printdev_Stroke(d);
		break;
	}
    }
}

/* ---- the view's print methods ------------------------------------ */

void *eqview__GetDevPrintInterface(struct eqview *self, char *type)
{
    if (strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

/* The size an equation reports, whole points; FALSE when it is empty. */
static boolean EqSize(struct eqview *self, long *dw, long *dh)
{
    struct ebox b;

    *dw = 0;
    *dh = 0;
    if (!BuildBox(self, &b))
	return FALSE;
    *dw = (long) ceil(b.w + 1.0);
    *dh = (long) ceil(b.asc) + (long) ceil(b.desc);
    BoxFree(&b);
    return TRUE;
}

void eqview__DesiredPrintSize(struct eqview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    EqSize(self, dw, dh);
}

void eqview__GetPrintOrigin(struct eqview *self, long w, long h, long *x, long *y)
{
    struct ebox b;

    *x = 0;
    *y = 0;
    if (!BuildBox(self, &b))
	return;
    *y = (long) ceil(b.asc);
    BoxFree(&b);
}

void eqview__PrintDevRect(struct eqview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    struct ebox b;

    if (!BuildBox(self, &b))
	return;
    printdev_Save(d);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_SetDash(d, 0.0, 0.0);
    printdev_Translate(d, 0.0, (double) logh - ceil(b.asc));
    DrawBox(d, &b);
    printdev_Restore(d);
    BoxFree(&b);
}

/*
 * A document that is only an equation: one page, the equation at the top
 * left of the margin box, scaled down (never clipped) when it is wider or
 * taller than the box.  An empty equation starts no page.
 */
void eqview__PrintDevDoc(struct eqview *self, struct printdev *d, long pagew, long pageh)
{
    long marginw = (pagew >= 288) ? 72 : 0;	/* the text layout's margins */
    long marginh = (pageh >= 288) ? 72 : 0;
    long areaw = pagew - 2 * marginw;
    long areah = pageh - 2 * marginh;
    long w, h;
    double scale = 1.0, sy;

    if (!EqSize(self, &w, &h) || w <= 0 || h <= 0)
	return;
    if (w > areaw)
	scale = (double) areaw / (double) w;
    sy = (double) areah / (double) h;
    if (sy < scale)
	scale = sy;
    if (!print_NewPage(print_UsualPageNumbering))
	return;
    printdev_Save(d);
    printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
    printdev_Translate(d, (double) marginw, (double) marginh + (double) areah - scale * (double) h);
    if (scale < 1.0)
	printdev_Scale(d, scale, scale);
    eqview_PrintDevRect(self, d, w, h, NULL);
    printdev_Restore(d);
}
