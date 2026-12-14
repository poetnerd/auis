/* txtvps.c -- lays out a text object for printing and draws it on a
   printdev. This is a separate formatter from the screen one in
   drawtxtv.c. It lexes the text into words, tracks the style
   environment stack, breaks lines, assigns lines to columns and pages,
   and draws each column.

   Internal units are 1/10 point (RESOLUTION per point); the printdev
   interface takes points. Font metrics come from printfont.

   An inset that can draw itself (it answers "generic") is sized,
   placed and drawn inside its line; one that cannot gets a dashed
   placeholder naming its class, and the number of them is left on the
   data object as the "printinsetsskipped" property. A document can also
   print a table of contents before its body and an index after it. */

#include <andrewos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <class.h>
#include <util.h>
#include <text.ih>
#include <envrment.ih>
#include <style.ih>
#include <fontdesc.ih>
#include <view.ih>
#include <dict.ih>
#include <viewref.ih>
#include <matte.ih>
#include <fnote.ih>
#include <dataobj.ih>
#include <atom.ih>
#include <environ.ih>
#include <print.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <txtvpse.h>
#include <txtvps.h>
#define AUXMODULE 1
#include <textv.eh>

static void AddFootnote(struct textps_simple_layout_state *stat, struct textps_tmp_word *wd, long columnwidth);
static void SimpleLayoutText(struct textps_simple_layout_state *stat, struct textview *txtv, boolean isnew, long layoutwidth, char *prependstring, struct style *prependstyle, char *titlestring, struct style *titlestyle, char *bodystring, struct style *bodystyle);

/* ---- fonts and widths ---- */

static struct printfont fallbackfont;
static boolean fallbackready = FALSE;

/* Never returns NULL: if the metrics cannot be had, a static font with
   Courier widths stands in. */
static struct printfont *FontFor(char *family, long faces)
{
    struct printfont *f;
    int c;

    f = printfont_Lookup(family, faces & (printfont_BOLD | printfont_ITALIC));
    if (f != NULL)
	return f;
    if (!fallbackready) {
	memset(&fallbackfont, 0, sizeof(fallbackfont));
	fallbackfont.basefont = "Courier";
	fallbackfont.family = "Courier";
	fallbackfont.fallback = TRUE;
	for (c = 32; c < 256; c++)
	    fallbackfont.widths[c] = 600;
	fallbackfont.ascender = 629;
	fallbackfont.descender = -157;
	fallbackfont.capheight = 562;
	fallbackfont.xheight = 426;
	fallbackfont.underlinepos = -100;
	fallbackfont.underlinethick = 50;
	fallbackready = TRUE;
    }
    return &fallbackfont;
}

/* font units (1/1000 em) of a run of text, to RESOLUTION units */
#define UnitsToRes(units, size) ((((long)(units)) * (long)(size) * RESOLUTION + 500) / 1000)
#define AFMToPS(val, size) (((val) * (size)) / 1000.0)

/* ---- styles ---- */

/* a style attribute operand to RESOLUTION units */
static long ParseUnit(long oper, enum style_Unit unit)
{
    if (oper == 0)
	return 0;
    switch (unit) {
	case style_Points:
	case style_RawDots:
	    return oper * RESOLUTION;
	case style_Inches:
	    return (oper * (long)(9 * RESOLUTION)) / 8192;
	case style_CM:
	    return (oper * (long)(28 * RESOLUTION)) / 64735;
	default:
	    return 0;
    }
}

/* the style is also put on the heap list; the caller puts it in the
   stylestack and fills in every field */
static struct textps_style *AllocStyle(struct textps_slurp *slurp)
{
    struct textps_style *res;

    res = (struct textps_style *) malloc(sizeof(struct textps_style));
    res->usage = 0;
    res->fontfamily = NULL;
    res->tabfill = NULL;
    res->tabs = NULL;
    res->next = slurp->styleheap;
    slurp->styleheap = res;
    return res;
}

static void FreeStyle(struct textps_style *ts)
{
    if (ts->fontfamily)
	free(ts->fontfamily);
    if (ts->tabfill)
	free(ts->tabfill);
    if (ts->tabs) {
	ts->tabs->refcount--;
	if (ts->tabs->refcount <= 0) {
	    free(ts->tabs->list);
	    free(ts->tabs);
	}
    }
    free(ts);
}

static void PurgeStyleStack(struct textps_slurp *slurp)
{
    struct textps_style *ts, *next;

    for (ts = slurp->styleheap; ts != NULL; ts = next) {
	next = ts->next;
	FreeStyle(ts);
    }
    slurp->styleheap = NULL;
}

static void DefaultStyle(struct textps_style *ts)
{
    char namebuf[256];
    long fontSize, fontStyle;
    char *font = NULL;
    int ix;

    ts->pushtype = textps_pushtype_None;
    ts->env = NULL;
    ts->endpos = -1;
    ts->runnum = 0;
    ts->lexlevel = -1;
    ts->leftmargin = 0;
    ts->rightmargin = 0;
    ts->paraindent = 0;
    ts->baselineoffset = 0;
    ts->linespacing = 0;
    ts->paraspacing = 0;
    ts->hascolor = FALSE;
    ts->cr = ts->cg = ts->cb = 0.0;
    if (environ_GetProfileSwitch("justified", TRUE))
	ts->justification = style_LeftAndRightJustified;
    else
	ts->justification = style_LeftJustified;
    ts->miscflags = 0;

    if (environ_ProfileEntryExists("print.bodyfont", FALSE))
	font = environ_GetProfile("print.bodyfont");
    else
	font = environ_GetProfile("bodyfont");
    if (font == NULL
	|| !fontdesc_ExplodeFontName(font, namebuf, (long) sizeof(namebuf), &fontStyle, &fontSize)) {
	strcpy(namebuf, "Andy");
	fontSize = 12;
	fontStyle = fontdesc_Plain;
    }
    ts->fontfamily = NewString(namebuf);
    ts->fontsize = fontSize;
    ts->realfontsize = ts->fontsize;
    ts->fontfaces = fontStyle;
    ts->tabfill = NULL;

    ts->tabs = (struct textps_tablist *) malloc(sizeof(struct textps_tablist));
    ts->tabs->refcount = 1;
    ts->tabs->listsize = 32;	/* 16 inches, a tab every half inch */
    ts->tabs->list = (struct textps_tabentry *) malloc(ts->tabs->listsize * sizeof(struct textps_tabentry));
    for (ix = 0; ix < ts->tabs->listsize; ix++) {
	ts->tabs->list[ix].pos = (ix + 1) * 36 * RESOLUTION;
	ts->tabs->list[ix].kind = style_LeftAligned;
    }
    ts->font = FontFor(ts->fontfamily, ts->fontfaces);
}

static int tabsortsplot(const void *p1, const void *p2)
{
    const struct textps_tabentry *e1 = (const struct textps_tabentry *) p1;
    const struct textps_tabentry *e2 = (const struct textps_tabentry *) p2;
    long res = e1->pos - e2->pos;

    if (res)
	return res < 0 ? -1 : 1;
    if (e1->kind == style_TabClear)
	return -1;
    if (e2->kind == style_TabClear)
	return 1;
    return 0;
}

static void copy_textps_style(struct textps_style *tsnew, struct textps_style *ts)
{
    tsnew->fontfamily = NewString(ts->fontfamily);
    tsnew->realfontsize = ts->realfontsize;
    tsnew->fontfaces = ts->fontfaces;
    tsnew->fontsize = tsnew->realfontsize < 1 ? 1 : tsnew->realfontsize;
    tsnew->font = ts->font;
    tsnew->miscflags = ts->miscflags;
    tsnew->justification = ts->justification;
    tsnew->paraindent = ts->paraindent;
    tsnew->baselineoffset = ts->baselineoffset;
    tsnew->linespacing = ts->linespacing;
    tsnew->paraspacing = ts->paraspacing;
    tsnew->leftmargin = ts->leftmargin;
    tsnew->rightmargin = ts->rightmargin;
    tsnew->hascolor = ts->hascolor;
    tsnew->cr = ts->cr;
    tsnew->cg = ts->cg;
    tsnew->cb = ts->cb;
    tsnew->tabfill = ts->tabfill ? NewString(ts->tabfill) : NULL;
    tsnew->tabs = ts->tabs;
    tsnew->tabs->refcount++;
}

static void SetStyleRun(struct textps_stylerun *srun, struct textps_style *ts)
{
    srun->font = ts->font;
    srun->fontsize = ts->fontsize;
    srun->baselineoffset = ts->baselineoffset;
    srun->hascolor = ts->hascolor;
    srun->cr = ts->cr;
    srun->cg = ts->cg;
    srun->cb = ts->cb;
    if (ts->pushtype == textps_pushtype_View) {
	srun->miscflags = 0;
	srun->tabfill[0] = '\0';
	srun->tabfillwidth = 0;
    }
    else {
	srun->miscflags = ts->miscflags;
	if (ts->tabfill) {
	    unsigned char *cx;
	    long units = 0;

	    strncpy(srun->tabfill, ts->tabfill, MAXTABFILLLEN);
	    srun->tabfill[MAXTABFILLLEN] = '\0';
	    for (cx = (unsigned char *) srun->tabfill; *cx; cx++)
		units += srun->font->widths[*cx];
	    srun->tabfillwidth = UnitsToRes(units, srun->fontsize);
	}
	else {
	    srun->tabfill[0] = '\0';
	    srun->tabfillwidth = 0;
	}
    }
}

/* Pushes a style or environment onto the stylestack and makes it the
   current style. slurp->lexernum must already be set to the current
   lexer. */
static void PushStyle(struct textps_slurp *slurp, void *pushval, int pushtype)
{
    struct textps_style *ts, *tsnew;
    char *cx;
    enum style_MarginValue RefBasis;
    long RefOperand;
    enum style_Unit RefUnit;
    enum style_Justification Just;
    enum style_FontSize RefBasisFS;
    enum style_ScriptMovement RefBasisSM;
    enum style_SpacingValue RefBasisSV;
    long RefNumTabChanges;
    struct tabentry **RefTabChanges;
    boolean afm_changed;
    char namebuf[256];
    struct style *sty = NULL;

    if (slurp->stylestack_num + 1 >= slurp->stylestack_size) {
	slurp->stylestack_size *= 2;
	slurp->stylestack = (struct textps_style **) realloc(slurp->stylestack, sizeof(struct textps_style *) * slurp->stylestack_size);
    }

    ts = slurp->stylestack[slurp->stylestack_num];
    slurp->stylestack_num++;
    tsnew = AllocStyle(slurp);
    slurp->stylestack[slurp->stylestack_num] = tsnew;
    tsnew->lexlevel = slurp->lexernum;
    tsnew->usage |= textps_style_instack;
    slurp->curstyle = tsnew;

    switch (pushtype) {
	case textps_pushtype_Env: {
	    struct environment *env = (struct environment *) pushval;

	    tsnew->env = env;
	    tsnew->endpos = environment_Eval(env) + environment_GetLength(env);
	    if (env->type == environment_View)
		pushtype = textps_pushtype_View;
	    else if (env->type == environment_Style && env->data.style != NULL) {
		pushtype = textps_pushtype_Style;
		sty = env->data.style;
	    }
	    else
		pushtype = textps_pushtype_None;
	    break;
	}
	case textps_pushtype_Style:
	    tsnew->endpos = slurp->lexers[slurp->lexernum].len;
	    tsnew->env = NULL;
	    sty = (struct style *) pushval;
	    break;
	default:
	    tsnew->endpos = slurp->lexers[slurp->lexernum].len;
	    tsnew->env = NULL;
	    break;
    }
    tsnew->pushtype = pushtype;

    if (pushtype == textps_pushtype_None || pushtype == textps_pushtype_View) {
	copy_textps_style(tsnew, ts);
    }
    else {
	afm_changed = FALSE;

	style_GetFontSize(sty, &RefBasisFS, &RefOperand);
	if (RefBasisFS == style_PreviousFontSize)
	    tsnew->realfontsize = ts->realfontsize + RefOperand;
	else
	    tsnew->realfontsize = RefOperand;
	tsnew->fontsize = tsnew->realfontsize < 1 ? 1 : tsnew->realfontsize;

	style_GetFontFamily(sty, namebuf, 254);
	if (namebuf[0]) {
	    tsnew->fontfamily = NewString(namebuf);
	    afm_changed = TRUE;
	}
	else
	    tsnew->fontfamily = NewString(ts->fontfamily);

	tsnew->fontfaces = (ts->fontfaces | style_GetAddedFontFaces(sty)) & style_GetRemovedFontFaces(sty);
	if (tsnew->fontfaces != ts->fontfaces)
	    afm_changed = TRUE;
	if (afm_changed)
	    tsnew->font = FontFor(tsnew->fontfamily, tsnew->fontfaces);
	else
	    tsnew->font = ts->font;

	tsnew->miscflags = (ts->miscflags | sty->AddMiscFlags) & sty->OutMiscFlags;
	cx = style_GetName(sty);
	if (cx != NULL && strcmp(cx, "indexi") == 0)
	    tsnew->miscflags |= style_Hidden;	/* invisible index entries never print */
	if (tsnew->miscflags & style_PassThru)
	    tsnew->miscflags |= style_Hidden;	/* formatnote: raw troff, meant for the formatter only */

	Just = style_GetJustification(sty);
	if (Just == style_PreviousJustification)
	    tsnew->justification = ts->justification;
	else
	    tsnew->justification = Just;

	style_GetNewLeftMargin(sty, &RefBasis, &RefOperand, &RefUnit);
	switch (RefBasis) {
	    case style_LeftMargin:
		tsnew->leftmargin = ts->leftmargin + ParseUnit(RefOperand, RefUnit);
		break;
	    case style_LeftEdge:
		tsnew->leftmargin = ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->leftmargin = ts->leftmargin;
		break;
	}
	style_GetNewRightMargin(sty, &RefBasis, &RefOperand, &RefUnit);
	switch (RefBasis) {
	    case style_RightMargin:
		tsnew->rightmargin = ts->rightmargin + ParseUnit(RefOperand, RefUnit);
		break;
	    case style_RightEdge:
		tsnew->rightmargin = ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->rightmargin = ts->rightmargin;
		break;
	}
	style_GetNewIndentation(sty, &RefBasis, &RefOperand, &RefUnit);
	switch (RefBasis) {
	    case style_LeftMargin:
	    case style_LeftEdge:
		/* what the screen does: an offset from the left margin,
		   not a delta from the previous indent */
		tsnew->paraindent = ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->paraindent = ts->paraindent;
		break;
	}
	style_GetFontScript(sty, &RefBasisSM, &RefOperand, &RefUnit);
	switch (RefBasisSM) {
	    case style_PreviousScriptMovement:
		tsnew->baselineoffset = ts->baselineoffset + ParseUnit(RefOperand, RefUnit);
		break;
	    case style_ConstantScriptMovement:
		tsnew->baselineoffset = ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->baselineoffset = ts->baselineoffset;
		break;
	}
	style_GetNewInterlineSpacing(sty, &RefBasisSV, &RefOperand, &RefUnit);
	switch (RefBasisSV) {
	    case style_ConstantSpacing:
		tsnew->linespacing = ParseUnit(RefOperand, RefUnit);
		break;
	    case style_InterlineSpacing:
		tsnew->linespacing = ts->linespacing + ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->linespacing = ts->linespacing;
		break;
	}
	style_GetNewInterparagraphSpacing(sty, &RefBasisSV, &RefOperand, &RefUnit);
	switch (RefBasisSV) {
	    case style_ConstantSpacing:
		tsnew->paraspacing = ParseUnit(RefOperand, RefUnit);
		break;
	    case style_InterparagraphSpacing:
		tsnew->paraspacing = ts->paraspacing + ParseUnit(RefOperand, RefUnit);
		break;
	    default:
		tsnew->paraspacing = ts->paraspacing;
		break;
	}

	cx = style_GetAttribute(sty, "tabfill");
	if (cx)
	    tsnew->tabfill = NewString(cx);
	else
	    tsnew->tabfill = ts->tabfill ? NewString(ts->tabfill) : NULL;

	tsnew->hascolor = ts->hascolor;
	tsnew->cr = ts->cr;
	tsnew->cg = ts->cg;
	tsnew->cb = ts->cb;
	cx = style_GetAttribute(sty, "color");
	if (cx != NULL && *cx != '\0') {
	    double r, g, b;

	    if (print_LookUpColor(cx, &r, &g, &b)) {
		tsnew->hascolor = TRUE;
		tsnew->cr = r;
		tsnew->cg = g;
		tsnew->cb = b;
	    }
	}

	style_GetTabChangeList(sty, &RefNumTabChanges, &RefTabChanges);
	if (RefNumTabChanges == 0) {
	    tsnew->tabs = ts->tabs;
	    tsnew->tabs->refcount++;
	}
	else {
	    int numold = ts->tabs->listsize;
	    int oldpos, newpos;
	    struct textps_tabentry *baby, *newlist;
	    int babysize;
	    long val;

	    newlist = (struct textps_tabentry *) malloc(RefNumTabChanges * sizeof(struct textps_tabentry));
	    for (newpos = 0; newpos < RefNumTabChanges; newpos++) {
		if (RefTabChanges[newpos]->TabOpcode == style_AllClear)
		    val = -999999;
		else
		    val = ParseUnit(RefTabChanges[newpos]->Location, RefTabChanges[newpos]->LocationUnit);
		newlist[newpos].pos = val;
		newlist[newpos].kind = RefTabChanges[newpos]->TabOpcode;
	    }
	    free(RefTabChanges);
	    qsort((void *) newlist, RefNumTabChanges, sizeof(struct textps_tabentry), tabsortsplot);

	    oldpos = 0;
	    newpos = 0;
	    while (newpos < RefNumTabChanges && newlist[newpos].kind == style_AllClear) {
		newpos++;
		numold = 0;
	    }
	    baby = (struct textps_tabentry *) malloc((numold + RefNumTabChanges) * sizeof(struct textps_tabentry));
	    babysize = 0;
	    while (oldpos < numold || newpos < RefNumTabChanges) {
		if (oldpos >= numold || (newpos < RefNumTabChanges && newlist[newpos].pos <= ts->tabs->list[oldpos].pos)) {
		    val = newlist[newpos].pos;
		    if (newlist[newpos].kind != style_TabClear) {
			baby[babysize] = newlist[newpos];
			babysize++;
		    }
		    while (oldpos < numold && ts->tabs->list[oldpos].pos <= val)
			oldpos++;
		    while (newpos < RefNumTabChanges && newlist[newpos].pos <= val)
			newpos++;
		}
		else {
		    baby[babysize] = ts->tabs->list[oldpos];
		    babysize++;
		    oldpos++;
		}
	    }
	    free(newlist);
	    tsnew->tabs = (struct textps_tablist *) malloc(sizeof(struct textps_tablist));
	    tsnew->tabs->list = baby;
	    tsnew->tabs->listsize = babysize;
	    tsnew->tabs->refcount = 1;
	}
    }

    if (slurp->runs.num >= slurp->runs.size) {
	slurp->runs.size *= 2;
	slurp->runs.r = (struct textps_stylerun *) realloc(slurp->runs.r, sizeof(struct textps_stylerun) * slurp->runs.size);
    }
    SetStyleRun(&(slurp->runs.r[slurp->runs.num]), tsnew);
    tsnew->runnum = slurp->runs.num;
    slurp->runs.num++;
}

static void PopStyle(struct textps_slurp *slurp)
{
    struct textps_style *ts = slurp->stylestack[slurp->stylestack_num];

    ts->usage &= (~textps_style_instack);
    slurp->stylestack_num--;
    slurp->curstyle = slurp->stylestack[slurp->stylestack_num];
}

/* ---- headings and index terms ---- */

static char *contentnames[48];
static int contentcount = -1;
static char defaultcontentlist[] = "chapter,section,subsection,paragraph,function";

/* the styles that mark a heading, from the ContentsList setting */
static void InitContentNames(void)
{
    char *p, *q;

    if (contentcount >= 0)
	return;
    contentcount = 0;
    p = environ_Get("ContentsList");
    if (p == NULL)
	p = environ_GetProfile("ContentsList");
    if (p == NULL)
	p = defaultcontentlist;
    q = NewString(p);
    while (*q != '\0' && contentcount < 48) {
	contentnames[contentcount++] = q;
	while (*q != '\0' && *q != ',')
	    q++;
	if (*q == ',')
	    *q++ = '\0';
    }
}

/* 1 for the first style of the contents list, and so on; 0 if the style
   is not a heading style */
static int ContentLevel(char *name)
{
    int i;

    if (name == NULL)
	return 0;
    InitContentNames();
    for (i = 0; i < contentcount; i++)
	if (strcmp(contentnames[i], name) == 0)
	    return i + 1;
    return 0;
}

/* 1 for "index", 2 for "indexi", else 0 */
static int IndexLevel(char *name)
{
    if (name == NULL)
	return 0;
    if (strcmp(name, "index") == 0)
	return 1;
    if (strcmp(name, "indexi") == 0)
	return 2;
    return 0;
}

static boolean PrescanEnv(void *rock, struct text *t, long pos, struct environment *env)
{
    int *present = (int *) rock;
    int lev;

    if (env->type == environment_Style && env->data.style != NULL) {
	lev = ContentLevel(style_GetName(env->data.style));
	if (lev > 0 && lev < textps_NUMLEV)
	    present[lev] = 1;
    }
    return FALSE;
}

/* "1" or "1.2" or "1.2.3" from the counters of the levels in use */
static char *ChapNote(long *ip)
{
    static char ret[128];
    char *c = ret;

    snprintf(ret, sizeof(ret), "%ld", *ip++);
    while (*ip > 0 || ip[1] > 0 || ip[2] > 0) {
	while (*c != '\0')
	    c++;
	snprintf(c, sizeof(ret) - (c - ret), ".%ld", *ip++);
    }
    return ret;
}

/* The text of a heading or index term: no leading blanks, cut at the
   first newline, no trailing blanks, no inset characters. NULL if nothing
   is left. */
static char *HeadingText(struct text *txt, long pos, long len)
{
    char *buf, *p, *q;

    if (len > 255)
	len = 255;
    if (len <= 0)
	return NULL;
    buf = (char *) malloc(len + 1);
    text_CopySubString(txt, pos, len, buf, FALSE);
    buf[len] = '\0';
    for (p = buf; *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'; p++)
	;
    for (q = p; *q != '\0' && *q != '\n' && *q != '\r'; q++)
	;
    while (q > p && (q[-1] == ' ' || q[-1] == '\t'))
	q--;
    *q = '\0';
    for (q = p; *q != '\0'; q++)
	if ((unsigned char) *q == 0377)
	    *q = ' ';
    if (*p == '\0') {
	free(buf);
	return NULL;
    }
    p = NewString(p);
    free(buf);
    return p;
}

/* A style environment has just been pushed. If it marks a heading or an
   index term of the document's own text, remember it, tied to the style
   run just made. A heading gets its number here when numbering. */
static void NoteTag(struct textps_slurp *slurp, struct environment *env)
{
    struct textps_lexstate_text *clex;
    struct textps_locatag *tag;
    char *nm, *name;
    int lev, ilev, i;

    if (!slurp->contents || env == NULL || env->type != environment_Style || env->data.style == NULL)
	return;
    clex = &(slurp->lexers[slurp->lexernum]);
    if (slurp->lexernum != 0 || clex->type != textps_lexer_Text)
	return;
    nm = style_GetName(env->data.style);
    lev = ContentLevel(nm);
    ilev = lev ? 0 : IndexLevel(nm);
    if (!lev && !ilev)
	return;
    name = HeadingText(clex->txt, environment_Eval(env), environment_GetLength(env));
    if (name == NULL)
	return;
    tag = (struct textps_locatag *) malloc(sizeof(struct textps_locatag));
    tag->type = lev ? locatag_Content : locatag_Index;
    tag->level = lev ? lev : ilev;
    tag->rank = 0;
    tag->waiting = NULL;
    tag->name = name;
    tag->numstr = NULL;
    tag->linenum = locatag_Undef;
    tag->pagenum = locatag_Undef;
    tag->next = NULL;
    *slurp->tagtail = tag;
    slurp->tagtail = &tag->next;
    if (lev) {
	int rank = (lev < textps_NUMLEV) ? slurp->rankof[lev] : 1;

	if (rank < 1)
	    rank = 1;
	tag->rank = rank;
	if (lev != slurp->lastlev) {
	    slurp->curlev = rank - 1;
	    for (i = rank; i < textps_NUMLEV; i++)
		slurp->counters[i] = 0;
	    slurp->lastlev = lev;
	}
	slurp->counters[slurp->curlev]++;
	tag->numstr = NewString(ChapNote(slurp->counters));
	if (slurp->enumerate) {
	    char *num = (char *) malloc(strlen(tag->numstr) + 3);

	    sprintf(num, "%s  ", tag->numstr);
	    free(slurp->pendingnum);
	    slurp->pendingnum = num;
	}
    }
    if (lev) {
	/* a heading belongs to the next word of the text */
	tag->waiting = slurp->pend;
	slurp->pend = tag;
    }
    else if (slurp->numwords > 0) {
	/* an index term marks the word before it */
	tag->waiting = slurp->tmpwords[slurp->numwords - 1].tag;
	slurp->tmpwords[slurp->numwords - 1].tag = tag;
    }
    else
	tag->linenum = (slurp->lastline < 0) ? 0 : slurp->lastline;
}

static void FreeTags(struct textps_locatag *t)
{
    struct textps_locatag *next;

    for (; t != NULL; t = next) {
	next = t->next;
	free(t->name);
	free(t->numstr);
	free(t);
    }
}

/* ---- lexers ---- */

static struct textps_lexstate_text *AddNewLexer(struct textps_slurp *slurp)
{
    struct textps_lexstate_text *clex;

    slurp->lexernum++;
    if (slurp->lexernum >= slurp->lexers_size) {
	while (slurp->lexernum >= slurp->lexers_size)
	    slurp->lexers_size *= 2;
	slurp->lexers = (struct textps_lexstate_text *) realloc(slurp->lexers, sizeof(struct textps_lexstate_text) * slurp->lexers_size);
    }
    clex = &(slurp->lexers[slurp->lexernum]);
    clex->type = 0;
    clex->txt = NULL;
    clex->txtv = NULL;
    clex->str = NULL;
    clex->sty = NULL;
    clex->len = 0;
    clex->pos = 0;
    clex->nextenvpos = 0;
    return clex;
}

static void InitLexer(struct textps_slurp *slurp, struct textps_lexstate_text *clex)
{
    struct environment *ex, *curenv, *nextenv;

    clex->pos = 0;
    switch (clex->type) {
	case textps_lexer_Text:
	    curenv = clex->txt->rootEnvironment;
	    PushStyle(slurp, curenv, textps_pushtype_Env);
	    ex = environment_GetChild(curenv, clex->pos);
	    while (ex) {
		PushStyle(slurp, ex, textps_pushtype_Env);
		NoteTag(slurp, ex);
		curenv = ex;
		ex = environment_GetChild(curenv, clex->pos);
	    }
	    nextenv = environment_GetNextChild(curenv, NULL, clex->pos);
	    if (nextenv)
		clex->nextenvpos = environment_Eval(nextenv);
	    else
		clex->nextenvpos = clex->len + 2;
	    break;
	case textps_lexer_CharArray:
	    if (clex->sty)
		PushStyle(slurp, clex->sty, textps_pushtype_Style);
	    else
		PushStyle(slurp, NULL, textps_pushtype_None);
	    clex->nextenvpos = clex->len + 2;
	    break;
    }
}

static void LexerGetNext(struct textps_slurp *slurp, struct textps_lexstate_text *clex, long startpos)
{
    struct environment *nextenv = NULL;

    switch (clex->type) {
	case textps_lexer_Text:
	    if (slurp->curstyle->env)
		nextenv = environment_GetNextChild(slurp->curstyle->env, NULL, startpos);
	    if (nextenv)
		clex->nextenvpos = environment_Eval(nextenv);
	    else
		clex->nextenvpos = clex->len + 2;
	    break;
	case textps_lexer_CharArray:
	    clex->nextenvpos = clex->len + 2;
	    break;
    }
}

static int LexerGetChar(struct textps_lexstate_text *clex)
{
    if (clex->pos < 0 || clex->pos >= clex->len)
	return 0;
    switch (clex->type) {
	case textps_lexer_Text:
	    return text_GetUnsignedChar(clex->txt, clex->pos);
	case textps_lexer_CharArray:
	    return (unsigned char) clex->str[clex->pos];
	default:
	    return '@';
    }
}

static void StartTextLexer(struct textps_slurp *slurp, struct textview *txtv);
static void PushHeadingNumber(struct textps_slurp *slurp);

static struct textps_slurp *InitWordSlurper(struct textview *txtv)
{
    struct textps_slurp *slurp;

    slurp = (struct textps_slurp *) malloc(sizeof(struct textps_slurp));
    slurp->tmpwords_size = 20;
    slurp->tmpwords = (struct textps_tmp_word *) malloc(sizeof(struct textps_tmp_word) * slurp->tmpwords_size);
    slurp->tmpletters_size = 80;
    slurp->tmpletters = (unsigned char *) malloc(slurp->tmpletters_size);
    slurp->stylestack_size = 4;
    slurp->stylestack = (struct textps_style **) malloc(sizeof(struct textps_style *) * slurp->stylestack_size);
    slurp->styleheap = NULL;
    slurp->numwords = 0;
    slurp->wordseaten = 0;
    slurp->letters_pt = 0;
    slurp->runs.size = 8;
    slurp->runs.r = (struct textps_stylerun *) malloc(sizeof(struct textps_stylerun) * slurp->runs.size);
    slurp->runs.num = 0;
    slurp->skipped = 0;
    slurp->footnotenumber = 0;
    slurp->marktext = NULL;
    slurp->markend = (-1);
    slurp->notesok = FALSE;
    slurp->history = NULL;
    slurp->contents = FALSE;
    slurp->enumerate = FALSE;
    slurp->tags = NULL;
    slurp->tagtail = &slurp->tags;
    slurp->pend = NULL;
    slurp->lastline = (-1);
    memset(slurp->rankof, 0, sizeof(slurp->rankof));
    memset(slurp->counters, 0, sizeof(slurp->counters));
    slurp->lastlev = 0;
    slurp->curlev = 0;
    slurp->pendingnum = NULL;

    slurp->stylestack_num = 0;
    slurp->stylestack[0] = AllocStyle(slurp);
    DefaultStyle(slurp->stylestack[0]);
    slurp->stylestack[0]->usage = textps_style_instack;
    slurp->curstyle = slurp->stylestack[0];

    slurp->lexers_size = 2;
    slurp->lexers = (struct textps_lexstate_text *) malloc(sizeof(struct textps_lexstate_text) * slurp->lexers_size);
    slurp->lexernum = -1;

    if (txtv)
	StartTextLexer(slurp, txtv);
    return slurp;
}

/* Starts the slurper on the text of txtv. */
static void StartTextLexer(struct textps_slurp *slurp, struct textview *txtv)
{
    struct textps_lexstate_text *clex;

    clex = AddNewLexer(slurp);
    clex->type = textps_lexer_Text;
    clex->txt = (struct text *) view_GetDataObject((struct view *) txtv);
    clex->txtv = txtv;
    clex->len = text_GetLength(clex->txt);
    InitLexer(slurp, clex);
    if (slurp->pendingnum != NULL)
	PushHeadingNumber(slurp);
}

static void FinalizeWordSlurper(struct textps_slurp *slurp)
{
    if (slurp->tmpwords)
	free(slurp->tmpwords);
    if (slurp->tmpletters)
	free(slurp->tmpletters);
    PurgeStyleStack(slurp);
    if (slurp->stylestack)
	free(slurp->stylestack);
    if (slurp->runs.r)
	free(slurp->runs.r);
    if (slurp->lexers)
	free(slurp->lexers);
    free(slurp->pendingnum);
    FreeTags(slurp->tags);
    free(slurp);
}

static void GrowLetters(struct textps_slurp *slurp, long need)
{
    if (need >= slurp->tmpletters_size) {
	while (need >= slurp->tmpletters_size)
	    slurp->tmpletters_size *= 2;
	slurp->tmpletters = (unsigned char *) realloc(slurp->tmpletters, slurp->tmpletters_size);
    }
}

/* Finds the "text" interface of the inset in the current view
   environment. Views are created only for the kinds that have one (notes
   and their look-alikes); a page break needs no view. Returns FALSE for
   any other inset. */
#define INSET_NONE 0
#define INSET_TEXT 1
#define INSET_VIEW 2

/* View types that must not be created while printing. Populated only
   if a headless sweep finds a type that fails on creation. */
static char *NoPrintViews[] = { NULL };

static boolean DeniedView(char *vt)
{
    int i;

    for (i = 0; NoPrintViews[i] != NULL; i++)
	if (strcmp(NoPrintViews[i], vt) == 0)
	    return TRUE;
    return FALSE;
}

/* Puts the pending heading number in front of the text, as a lexer of
   its own. */
static void PushHeadingNumber(struct textps_slurp *slurp)
{
    struct textps_lexstate_text *nlex;

    nlex = AddNewLexer(slurp);
    nlex->type = textps_lexer_CharArray;
    nlex->str = slurp->pendingnum;
    slurp->pendingnum = NULL;
    nlex->sty = NULL;
    nlex->len = strlen(nlex->str);
    InitLexer(slurp, nlex);
}

/* Finds what an inset offers the printer: INSET_TEXT with *insdat filled
   in, INSET_VIEW with *vout set to its view (it answers "generic"), or
   INSET_NONE. A view is created through a matte, like the screen does,
   for any viewtype that loads and is a view (this also keeps matte_Create
   from prompting for a view name). */
static int InsetView(struct textps_slurp *slurp, struct viewref *vref, struct textview_insetdata *insdat, struct view **vout)
{
    struct view *v = NULL;
    struct textview_insetdata *dat;
    struct textview *parview = slurp->lexers[slurp->lexernum].txtv;
    char *vt;

    *vout = NULL;
    if (vref == NULL)
	return INSET_NONE;
    vt = vref->viewType;
    v = (struct view *) dictionary_LookUp(parview, (char *) vref);
    if (v == NULL && vt != NULL && parview != NULL && !DeniedView(vt)
	&& class_IsTypeByName(vt, "view")) {
	v = (struct view *) matte_Create(vref, (struct view *) parview);
	if (v != NULL) {
	    dictionary_Insert(parview, (char *) vref, (char *) v);
	    viewref_AddObserver(vref, parview);
	}
	else
	    dictionary_Insert(parview, (char *) vref, (char *) textview_UNKNOWNVIEW);
    }
    if (v != NULL && v != (struct view *) textview_UNKNOWNVIEW) {
	dat = (struct textview_insetdata *) view_GetDevPrintInterface(v, "text");
	if (dat != NULL) {
	    *insdat = *dat;
	    return INSET_TEXT;
	}
	if (view_GetDevPrintInterface(v, "generic") != NULL) {
	    *vout = v;
	    return INSET_VIEW;
	}
	return INSET_NONE;
    }
    if (vt != NULL && strcmp(vt, "bpv") == 0) {
	insdat->type = textview_NewPage;
	insdat->u.NewPage.view = NULL;
	insdat->u.NewPage.haspagenum = 0;
	insdat->u.NewPage.pagenum = 0;
	return INSET_TEXT;
    }
    return INSET_NONE;
}

/* The style of a footnote reference mark in the body: raised, and
   smaller than the surrounding text. If the mark sits inside a
   one-character "footnote" style, that style's own effects are undone. */
static struct style *MagicFootnoteStyle(struct textps_slurp *slurp)
{
    static struct style *sty = NULL;
    struct textps_style *tmpsty = NULL;
    long val;
    enum style_FontSize RefBasis;
    struct style *prevsty;
    char *name;

    if (sty == NULL) {
	sty = style_New();
	style_SetName(sty, "footnotebody");
	style_SetFontScript(sty, style_PreviousScriptMovement, -6, style_Points);
    }
    if (slurp->stylestack_num > 0)
	tmpsty = slurp->stylestack[slurp->stylestack_num - 1];
    if (tmpsty != NULL
	&& tmpsty->pushtype == textps_pushtype_Style
	&& tmpsty->env != NULL
	&& tmpsty->env->type == environment_Style
	&& tmpsty->env->data.style != NULL
	&& environment_GetLength(tmpsty->env) == 1
	&& (name = style_GetName(tmpsty->env->data.style)) != NULL
	&& strcmp(name, "footnote") == 0) {
	prevsty = tmpsty->env->data.style;
	if (style_IsOverBarAdded(prevsty))
	    style_RemoveOverBar(sty);
	else
	    style_UseOldOverBar(sty);
	style_GetFontSize(prevsty, &RefBasis, &val);
	val = (-val) - 4;
	style_SetFontSize(sty, style_PreviousFontSize, val);
    }
    else {
	style_UseOldOverBar(sty);
	style_SetFontSize(sty, style_PreviousFontSize, -4);
    }
    return sty;
}

/* Brings one more word into the slurp buffer. */
static void SlurpWord(struct textps_slurp *slurp)
{
    long endpos, units, unitsum;
    int thisword;
    struct textps_tmp_word *wordpt;
    int thech;
    boolean nextcharnewline, hidden;
    int breakable;
    struct environment *ex;
    struct textps_lexstate_text *clex;

    for (;;) {
	if (slurp->lexernum < 0)
	    return;
	clex = &(slurp->lexers[slurp->lexernum]);

	if (slurp->numwords > 0 && slurp->tmpwords[slurp->numwords - 1].breakable == 5)
	    return;

	if (slurp->numwords >= slurp->tmpwords_size) {
	    slurp->tmpwords_size *= 2;
	    slurp->tmpwords = (struct textps_tmp_word *) realloc(slurp->tmpwords, sizeof(struct textps_tmp_word) * slurp->tmpwords_size);
	}

	if (clex->pos == slurp->curstyle->endpos) {
	    while (clex->pos == slurp->curstyle->endpos)
		PopStyle(slurp);
	    LexerGetNext(slurp, clex, clex->pos - 1);
	}

	if (clex->pos == clex->nextenvpos) {
	    if (clex->type == textps_lexer_Text) {
		if (slurp->curstyle->env) {
		    ex = environment_GetChild(slurp->curstyle->env, clex->pos);
		    while (ex) {
			PushStyle(slurp, ex, textps_pushtype_Env);
			NoteTag(slurp, ex);
			ex = environment_GetChild(slurp->curstyle->env, clex->pos);
		    }
		}
		LexerGetNext(slurp, clex, clex->pos);
	    }
	    else
		clex->nextenvpos = clex->len + 2;
	    if (slurp->pendingnum != NULL) {
		/* a numbered heading starts with its number, in the heading's style */
		PushHeadingNumber(slurp);
		continue;
	    }
	}

	thisword = slurp->numwords;
	wordpt = &slurp->tmpwords[thisword];
	wordpt->placeholder = 0;
	wordpt->v = NULL;
	wordpt->tag = NULL;
	wordpt->inset.type = textview_Header;
	wordpt->inset.u.NewPage.view = NULL;
	hidden = FALSE;
	breakable = 0;

	if (slurp->curstyle->lexlevel == slurp->lexernum
	    && slurp->curstyle->pushtype == textps_pushtype_View) {
	    /* an inset */
	    struct viewref *vref = NULL;
	    struct textview_insetdata insdat;
	    struct view *iview = NULL;
	    int kind = INSET_NONE;

	    clex->pos = slurp->curstyle->endpos;
	    slurp->curstyle->usage |= textps_style_inline;
	    if (slurp->curstyle->env && slurp->curstyle->env->type == environment_View)
		vref = slurp->curstyle->env->data.viewref;

	    if (slurp->curstyle->miscflags & style_Hidden) {
		hidden = TRUE;
		wordpt->start = slurp->letters_pt;
		wordpt->len = 0;
		wordpt->width = 0;
		wordpt->spaces = 0;
	    }
	    else if ((kind = InsetView(slurp, vref, &insdat, &iview)) == INSET_VIEW) {
		/* an inset that draws itself; its size is asked for while the
		   line is measured */
		wordpt->start = wordflag_View;
		wordpt->len = 0;
		wordpt->width = 0;
		wordpt->spaces = 0;
		wordpt->v = iview;
		wordpt->deswidth = 0;
		wordpt->desheight = 0;
		wordpt->askw = (-1);
		wordpt->classw = (-1);
		wordpt->flexible = FALSE;
		wordpt->run = slurp->curstyle->runnum;
		wordpt->style = slurp->curstyle;
		breakable = 1;
	    }
	    else if (kind == INSET_TEXT) {
		wordpt->start = wordflag_Spec;
		wordpt->len = 0;
		wordpt->width = 0;
		wordpt->spaces = 0;
		wordpt->inset = insdat;
		wordpt->run = slurp->curstyle->runnum;
		wordpt->style = slurp->curstyle;
		switch (insdat.type) {
		    case textview_NewPage:
			breakable = 4;
			break;
		    case textview_Header:
			if (slurp->notesok)
			    breakable = 1;
			else
			    hidden = TRUE;
			break;
		    case textview_Footnote:
			if (slurp->notesok) {
			    /* the word itself is a mark: a raised number in the
			       body, from a lexer pushed on top of the text */
			    struct style *styx = MagicFootnoteStyle(slurp);
			    struct textps_lexstate_text *nlex;

			    /* a mark right after another, with no character
			       between, is set off by a raised comma */
			    int adjacent = (clex->type == textps_lexer_Text
					    && slurp->marktext == clex->txt
					    && slurp->markend == clex->pos - 1);

			    slurp->footnotenumber++;
			    wordpt->footnotenumber = slurp->footnotenumber;
			    wordpt->breakable = 0;
			    slurp->numwords++;
			    if (insdat.u.Footnote.text == NULL
				&& insdat.u.Footnote.body != NULL && *insdat.u.Footnote.body != '\0')
				slurp->skipped++;	/* a stand-in line prints for it */
			    slurp->marktext = (clex->type == textps_lexer_Text) ? clex->txt : NULL;
			    slurp->markend = clex->pos;
			    nlex = AddNewLexer(slurp);
			    nlex->type = textps_lexer_CharArray;
			    nlex->str = (char *) malloc(16);
			    snprintf(nlex->str, 16, adjacent ? ",%d" : "%d", slurp->footnotenumber);
			    nlex->sty = styx;
			    nlex->len = strlen(nlex->str);
			    InitLexer(slurp, nlex);
			    return;
			}
			/* not top level: no room for notes, and no mark */
			hidden = TRUE;
			break;
		    default:
			/* anchors and anything else that prints nothing */
			hidden = TRUE;
			break;
		}
		if (hidden) {
		    wordpt->start = slurp->letters_pt;
		    wordpt->inset.type = textview_Header;
		    wordpt->inset.u.NewPage.view = NULL;
		}
	    }
	    else {
		/* cannot be printed here: a box of the inset's screen size
		   stands in, inline like any inset, with a message in it */
		char msg[300];
		char *name = NULL;
		size_t mlen, ix;
		long munits = 0;
		struct printfont *pf = FontFor("andy", printfont_ITALIC);
		int psize = slurp->curstyle->fontsize;

		if (vref != NULL && vref->dataObject != NULL)
		    name = class_GetTypeName(vref->dataObject);
		if (name == NULL && vref != NULL)
		    name = vref->viewType;
		if (name == NULL)
		    name = "unknown";
		snprintf(msg, sizeof(msg), "A %.200s inset could not be printed", name);
		mlen = strlen(msg);
		GrowLetters(slurp, slurp->letters_pt + mlen);
		wordpt->start = slurp->letters_pt;
		memcpy(slurp->tmpletters + slurp->letters_pt, msg, mlen);
		slurp->letters_pt += mlen;
		wordpt->len = mlen;
		wordpt->spaces = 0;
		if (strcmp(name, "noprint") == 0) {
		    /* noprintview's fixed screen size, and its origin 8
		       pixels above the bottom */
		    wordpt->deswidth = 120 * RESOLUTION;
		    wordpt->desheight = 40 * RESOLUTION;
		    wordpt->phoff = 32 * RESOLUTION;
		}
		else {
		    /* no size to go by: the message's own width, one line tall */
		    for (ix = 0; ix < mlen; ix++)
			munits += pf->widths[(unsigned char) msg[ix]];
		    wordpt->deswidth = UnitsToRes(munits, psize) + 8 * RESOLUTION;
		    wordpt->desheight = (long) ((double) psize * 1.1667 * dRESOLUTION);
		    wordpt->phoff = psize * RESOLUTION;
		}
		wordpt->width = wordpt->deswidth;
		wordpt->placeholder = 1;
		slurp->skipped++;
		breakable = 1;
	    }
	    wordpt->run = slurp->curstyle->runnum;
	    wordpt->style = slurp->curstyle;
	}
	else if (LexerGetChar(clex) == '\t') {
	    clex->pos++;
	    wordpt->start = wordflag_Tab;
	    wordpt->len = 0;
	    wordpt->spaces = 0;
	    wordpt->width = 0;
	    wordpt->run = slurp->curstyle->runnum;
	    wordpt->style = slurp->curstyle;
	    slurp->curstyle->usage |= textps_style_inline;
	    breakable = 1;
	}
	else {
	    /* a run of printable characters and the spaces after it */
	    wordpt->start = slurp->letters_pt;
	    unitsum = 0;
	    while (clex->pos < slurp->curstyle->endpos
		   && clex->pos < clex->nextenvpos
		   && clex->pos < clex->len) {
		thech = LexerGetChar(clex);
		if (thech == ' ' || thech == '\t' || thech == '\n' || thech == '\r')
		    break;
		clex->pos++;
		if (thech < 32 || thech == 127)
		    continue;	/* control characters print nothing */
		GrowLetters(slurp, slurp->letters_pt + 1);
		slurp->tmpletters[slurp->letters_pt++] = (unsigned char) thech;
		unitsum += slurp->curstyle->font->widths[thech];
	    }
	    wordpt->len = slurp->letters_pt - wordpt->start;
	    endpos = clex->pos;
	    while (clex->pos < clex->len && !(clex->pos == slurp->curstyle->endpos || clex->pos == clex->nextenvpos) && LexerGetChar(clex) == ' ') {
		breakable = 1;
		clex->pos++;
	    }
	    units = slurp->curstyle->font->widths[' '];
	    wordpt->spaces = UnitsToRes((clex->pos - endpos) * units, slurp->curstyle->fontsize);
	    wordpt->width = UnitsToRes(unitsum, slurp->curstyle->fontsize) + wordpt->spaces;
	    wordpt->run = slurp->curstyle->runnum;
	    wordpt->style = slurp->curstyle;
	    slurp->curstyle->usage |= textps_style_inline;
	}

	if (hidden && clex->pos < clex->len)
	    continue;	/* nothing for a hidden inset; look for the next word */

	thech = LexerGetChar(clex);
	nextcharnewline = (thech == '\n' || thech == '\r');
	if (!(clex->pos == slurp->curstyle->endpos || clex->pos == clex->nextenvpos) && nextcharnewline) {
	    breakable = 2;
	    clex->pos++;
	}
	if (hidden && breakable == 0)
	    breakable = 1;
	wordpt->breakable = breakable;
	slurp->numwords++;

	if (clex->pos >= clex->len) {
	    if (clex->str)
		free(clex->str);
	    clex->str = NULL;
	    if (slurp->lexernum == 0) {
		wordpt->breakable = 5;
	    }
	    else {
		while (slurp->curstyle->lexlevel == slurp->lexernum)
		    PopStyle(slurp);
		slurp->lexernum--;
		wordpt->breakable = 1;
	    }
	}

	hidden = hidden || (wordpt->style->miscflags & style_Hidden);
	if (hidden) {
	    if (wordpt->breakable == 5) {
		/* keep the end-of-file marker, but print nothing */
		if (wordpt->start < 0)
		    wordpt->start = slurp->letters_pt;
		wordpt->len = 0;
		wordpt->width = 0;
		wordpt->spaces = 0;
		wordpt->placeholder = 0;
		return;
	    }
	    slurp->numwords--;
	    continue;
	}
	if (slurp->pend != NULL) {
	    wordpt->tag = slurp->pend;
	    slurp->pend = NULL;
	}
	return;
    }
}

/* Splits word `split` into two so that no more than `width` of it is in
   the first part. Special words are never split. May realloc tmpwords. */
static void SplitSlurped(struct textps_slurp *slurp, int split, long width)
{
    long units, nextunits;
    int thech, chpos, ix;
    struct textps_tmp_word *wd = &(slurp->tmpwords[split]);
    struct printfont *font = wd->style->font;
    int size = wd->style->fontsize;

    if (wd->start < 0 || wd->placeholder) {
	fprintf(stderr, "text formatter: request to split a special word (%d).\n", wd->start);
	return;
    }

    units = 0;
    chpos = 0;
    do {
	thech = slurp->tmpletters[wd->start + chpos];
	nextunits = units + font->widths[thech];
	if (UnitsToRes(nextunits, size) > width && chpos > 0)
	    break;	/* cut at least one letter */
	units = nextunits;
	chpos++;
    } while (chpos < wd->len);

    if (slurp->numwords >= slurp->tmpwords_size) {
	slurp->tmpwords_size *= 2;
	slurp->tmpwords = (struct textps_tmp_word *) realloc(slurp->tmpwords, sizeof(struct textps_tmp_word) * slurp->tmpwords_size);
    }
    for (ix = slurp->numwords - 1; ix >= split; ix--)
	slurp->tmpwords[ix + 1] = slurp->tmpwords[ix];
    slurp->numwords++;

    wd = &(slurp->tmpwords[split]);
    wd[0].len = chpos;
    wd[0].width = UnitsToRes(units, size);
    wd[0].spaces = 0;
    wd[0].breakable = 1;
    wd[1].start += chpos;
    wd[1].len -= chpos;
    wd[1].width -= wd[0].width;
    if (wd[1].width < 0)
	wd[1].width = 0;
}

/* takes words off the beginning of the slurp buffer */
static int PurgeSlurpedWords(struct textps_slurp *slurp, int eattoword)
{
    long eattoletter;
    int ix;

    if (eattoword <= 0)
	return 0;
    if (eattoword > slurp->numwords) {
	fprintf(stderr, "text formatter: request to purge %d more words than there are buffered.\n", eattoword - slurp->numwords);
	eattoword = slurp->numwords;
    }

    eattoletter = 0;
    for (ix = eattoword - 1; ix >= 0; ix--)
	if (slurp->tmpwords[ix].start >= 0) {
	    eattoletter = slurp->tmpwords[ix].start + slurp->tmpwords[ix].len;
	    break;
	}
    for (ix = 0; ix < slurp->numwords - eattoword; ix++) {
	slurp->tmpwords[ix] = slurp->tmpwords[eattoword + ix];
	if (slurp->tmpwords[ix].start >= 0)
	    slurp->tmpwords[ix].start -= eattoletter;
    }
    slurp->numwords -= eattoword;
    slurp->wordseaten += eattoword;
    if (eattoletter) {
	for (ix = 0; ix < slurp->letters_pt - eattoletter; ix++)
	    slurp->tmpletters[ix] = slurp->tmpletters[eattoletter + ix];
	slurp->letters_pt -= eattoletter;
    }
    return eattoword;
}

/* ---- line breaking ---- */

/* The widest a view is offered when asked whether it takes all the width
   it is given (in points). */
#define VIEW_PROBE_MAX 1500

/* Asks a view how big it wants to be when offered width (in RESOLUTION
   units); returns the width in points and sets *hp to the height. The
   view is asked for its print size only; it has already said it can draw
   itself. */
static long AskView(struct textps_slurp *slurp, struct view *v, long width, long *hp)
{
    long w = 0, h = 0, pageh = 792;

    if (slurp->history != NULL && slurp->history->pageh > 0)
	pageh = slurp->history->pageh;
    view_DesiredPrintSize(v, width / RESOLUTION, pageh, view_NoSet, &w, &h);
    if (w < 0)
	w = 0;
    if (h < 0)
	h = 0;
    *hp = h;
    return w;
}

/* Sizes a view word at pos on a line linewidth wide (RESOLUTION units).
   The screen offers an inset the rest of the line and moves it to the
   next line if it wants more. A print inset scales itself down to the
   width it is offered, so it is first asked at the whole line: an answer
   narrower than the line is its fixed size. One that fills the line is
   asked again at a wider width: if it fills that too it takes whatever it
   is given, and is offered the rest of the line; otherwise it is wider
   than the line and goes on a line of its own, scaled to it. */
static void MeasureView(struct textps_slurp *slurp, struct textps_tmp_word *wd, long linewidth, long pos)
{
    long w, h, askw;

    if (wd->classw != linewidth) {
	long probe = 2 * (linewidth / RESOLUTION);

	wd->flexible = FALSE;
	w = AskView(slurp, wd->v, linewidth, &h);
	wd->deswidth = w * RESOLUTION;
	wd->desheight = h * RESOLUTION;
	wd->askw = linewidth;
	if (w >= linewidth / RESOLUTION) {
	    if (probe > VIEW_PROBE_MAX)
		probe = VIEW_PROBE_MAX;
	    if (probe > linewidth / RESOLUTION) {
		wd->flexible = (AskView(slurp, wd->v, probe * RESOLUTION, &h) >= probe);
		wd->askw = (-1);	/* the last answer was the probe's: ask again */
	    }
	}
	wd->classw = linewidth;
    }
    askw = (wd->flexible && pos > 0 && pos < linewidth) ? linewidth - pos : linewidth;
    if (wd->askw != askw) {
	w = AskView(slurp, wd->v, askw, &h);
	wd->deswidth = w * RESOLUTION;
	wd->desheight = h * RESOLUTION;
	wd->askw = askw;
	/* A view that takes any width but wants more than a whole line
	   (a minimum width above it) is offered the line and drawn scaled
	   to it; asked for the rest of a line it answers its minimum, which
	   is wider, and so goes to a line of its own. */
	if (wd->flexible && askw == linewidth && w > linewidth / RESOLUTION)
	    wd->deswidth = linewidth;
    }
    wd->width = wd->deswidth;
}

static struct textps_line *LayoutOneLine(struct textps_slurp *slurp, long columnwidth, int *wordatptr, boolean firstlineinpara, boolean *lastlineinparaptr, int *breakableptr, int *eattowordptr, struct textps_simple_layout_state *stat)
{
    int wordat;
    boolean lastlineinpara;
    int ix, jx, lix;
    int tabnum;
    long copyletstart, copyletend;
    struct textps_line *ln;
    struct textps_tmp_word *thiswd;
    int firstwordat, eattoword, lasttabpos, blankend;
    long leftmargin, rightmargin;
    long lineheight, baseline;
    long wordwidth, wix, linewidth, unbrokenlength;
    long widthsofar, extraspace, totalspace;
    enum style_Justification just;
    struct textps_style *linestyle;
    int breakable;
    boolean beforeplaceholder = FALSE;

    firstwordat = *wordatptr;
    lastlineinpara = *lastlineinparaptr;
    if (columnwidth < 0)
	columnwidth = 0;

    wordat = firstwordat;
    widthsofar = 0;
    tabnum = 0;
    eattoword = firstwordat;
    wordwidth = 0;

    while (wordat >= slurp->numwords)
	SlurpWord(slurp);
    blankend = firstwordat;
    if (!firstlineinpara) {
	/* as on the screen, blanks where a line wraps are taken up by the
	   line before, so a wrapped line never starts with them; they are
	   put back when the line is built, for a layout done again at
	   another width */
	for (;;) {
	    while (blankend >= slurp->numwords)
		SlurpWord(slurp);
	    thiswd = &(slurp->tmpwords[blankend]);
	    if (thiswd->start < 0 || thiswd->placeholder || thiswd->len != 0)
		break;
	    thiswd->blank = thiswd->spaces;
	    thiswd->width = 0;
	    thiswd->spaces = 0;
	    blankend++;
	    if (thiswd->breakable >= 2)
		break;
	}
    }
    linestyle = slurp->tmpwords[firstwordat].style;
    linestyle->usage |= textps_style_inlinestart;

    linewidth = (columnwidth * RESOLUTION) - (linestyle->leftmargin + linestyle->rightmargin);
    if (firstlineinpara)
	linewidth -= linestyle->paraindent;
    if (linewidth <= 0)
	linewidth = 30;

    /* Measure words flush left, placing tabs by alignment. Tabs are
       measured from the start of the line, margin and indent included. */
    thiswd = &(slurp->tmpwords[firstwordat]);
    while (TRUE) {
	breakable = 0;
	unbrokenlength = 0;
	/* a line an inset fills exactly still reads on, for a line end
	   that takes no room (the newline after it) */
	while (breakable == 0 && (widthsofar + unbrokenlength < linewidth
				  || (unbrokenlength == 0 && widthsofar == linewidth && wordat > firstwordat
				      && slurp->tmpwords[wordat - 1].start == wordflag_View))) {
	    while (wordat >= slurp->numwords)
		SlurpWord(slurp);
	    thiswd = &(slurp->tmpwords[wordat]);
	    breakable = thiswd->breakable;
	    thiswd->tmppos = widthsofar + unbrokenlength;
	    if (thiswd->start >= 0) {
		if (thiswd->placeholder) {
		    /* a fixed-size box; one cut at the margin before gets
		       its whole width back for a layout at another width */
		    thiswd->width = thiswd->deswidth;
		    wordwidth = thiswd->width;
		}
		else
		    wordwidth = thiswd->width - thiswd->spaces;
	    }
	    else {
		struct textps_tablist *tabtab;

		switch (thiswd->start) {
		    case wordflag_Tab:
			tabtab = linestyle->tabs;
			while (tabnum < tabtab->listsize && tabtab->list[tabnum].pos <= thiswd->tmppos)
			    tabnum++;
			if (tabnum >= tabtab->listsize) {
			    thiswd->tmptabnum = (-1);
			    wordwidth = 0;
			}
			else {
			    thiswd->tmptabnum = tabnum;
			    switch (tabtab->list[tabnum].kind) {
				default:
				case style_LeftAligned:
				    wix = tabtab->list[tabnum].pos;
				    wordwidth = wix - thiswd->tmppos;
				    break;
				case style_RightAligned:
				    if (tabnum == 0)
					wix = 0;
				    else
					wix = tabtab->list[tabnum - 1].pos;
				    wordwidth = wix - thiswd->tmppos;
				    if (wordwidth < 0)
					wordwidth = 0;
				    tabnum++;
				    break;
				case style_CenteredOnTab:
				    wordwidth = 0;
				    tabnum++;
				    break;
			    }
			}
			break;
		    case wordflag_View:
			MeasureView(slurp, thiswd, linewidth, thiswd->tmppos);
			wordwidth = thiswd->width;
			break;
		    default:
			wordwidth = 0;
			break;
		}
	    }
	    unbrokenlength += wordwidth;
	    wordat++;
	}

	/* an inset that takes exactly the rest of the line fits on it, and
	   so does a line end of no width after it, as on the screen */
	if (widthsofar + unbrokenlength > linewidth
	    || (widthsofar + unbrokenlength == linewidth
		&& !(breakable != 0 && wordat > firstwordat
		     && (slurp->tmpwords[wordat - 1].start == wordflag_View
			 || slurp->tmpwords[wordat - 1].placeholder))
		&& !(breakable >= 2 && unbrokenlength == 0 && wordat > firstwordat))) {
	    if (eattoword <= blankend) {
		/* the first unbreakable string does not fit: break it here */
		if (slurp->tmpwords[wordat - 1].start == wordflag_Tab) {
		    eattoword = wordat;
		    lastlineinpara = FALSE;
		    breakable = 1;
		    widthsofar = linewidth;
		    break;
		}
		else if (slurp->tmpwords[wordat - 1].start == wordflag_View
			 || slurp->tmpwords[wordat - 1].placeholder) {
		    /* an inset wider than the line is cut at the margin, not scaled */
		    long splitlen = linewidth - (widthsofar + unbrokenlength - wordwidth);

		    slurp->tmpwords[wordat - 1].width = splitlen;
		    eattoword = wordat;
		    lastlineinpara = FALSE;
		    breakable = 1;
		    widthsofar = linewidth;
		    break;
		}
		else {
		    long splitlen = linewidth - (widthsofar + unbrokenlength - wordwidth);

		    SplitSlurped(slurp, wordat - 1, splitlen);
		    eattoword = wordat;
		    lastlineinpara = FALSE;
		    breakable = 1;
		    widthsofar -= slurp->tmpwords[wordat].width;
		    break;
		}
	    }
	    else {
		/* break at the last place where it fit */
		lastlineinpara = FALSE;
		breakable = 1;
		/* a line cut short by a placeholder is not stretched to full width */
		/* when the line is full before the next word has been read
		   (its trailing space no longer fits), read that word now:
		   the buffer past numwords holds whatever malloc left there */
		if (eattoword >= slurp->numwords)
		    SlurpWord(slurp);
		beforeplaceholder = eattoword < slurp->numwords
		  && (slurp->tmpwords[eattoword].placeholder
		      || slurp->tmpwords[eattoword].start == wordflag_View);
		if (slurp->tmpwords[eattoword - 1].start >= 0)
		    widthsofar -= slurp->tmpwords[eattoword - 1].spaces;
		break;
	    }
	}

	widthsofar += unbrokenlength + thiswd->spaces;
	eattoword = wordat;
	if (breakable >= 2) {
	    lastlineinpara = TRUE;
	    break;
	}
    }

    wordat = eattoword;

    /* right and centred tab fields */
    {
	long thistword, nexttword, thistab, thispos, thisend, thiscenter, moveforward;
	enum style_TabAlignment kind;

	thistword = firstwordat;
	for (; thistword < eattoword && slurp->tmpwords[thistword].start != wordflag_Tab; thistword++)
	    ;
	for (; thistword < eattoword; thistword = nexttword) {
	    for (nexttword = thistword + 1; nexttword < eattoword && slurp->tmpwords[nexttword].start != wordflag_Tab; nexttword++)
		;
	    if (thistword + 1 == nexttword || thistword + 1 >= eattoword)
		continue;
	    thistab = slurp->tmpwords[thistword].tmptabnum;
	    if (thistab >= 0) {
		kind = linestyle->tabs->list[thistab].kind;
		thispos = linestyle->tabs->list[thistab].pos;
		if (kind == style_RightAligned) {
		    thisend = slurp->tmpwords[nexttword - 1].tmppos + slurp->tmpwords[nexttword - 1].width;
		    moveforward = thispos - thisend;
		    if (moveforward > 0)
			for (ix = thistword + 1; ix < nexttword; ix++)
			    slurp->tmpwords[ix].tmppos += moveforward;
		}
		else if (kind == style_CenteredOnTab) {
		    thisend = slurp->tmpwords[nexttword - 1].tmppos + slurp->tmpwords[nexttword - 1].width;
		    thiscenter = (slurp->tmpwords[thistword + 1].tmppos + thisend) / 2;
		    moveforward = thispos - thiscenter;
		    if (moveforward > 0)
			for (ix = thistword + 1; ix < nexttword; ix++)
			    slurp->tmpwords[ix].tmppos += moveforward;
		}
	    }
	}
    }

    /* justification */
    just = linestyle->justification;
    if (just == style_LeftAndRightJustified && (lastlineinpara || beforeplaceholder))
	just = style_LeftJustified;
    if (just == style_LeftThenRightJustified)
	just = firstlineinpara ? style_LeftJustified : style_RightJustified;

    leftmargin = linestyle->leftmargin;
    rightmargin = linestyle->rightmargin;
    if (firstlineinpara) {
	switch (just) {
	    case style_RightJustified:
		rightmargin -= linestyle->paraindent;
		break;
	    case style_Centered:
		rightmargin -= linestyle->paraindent / 2;
		leftmargin += linestyle->paraindent / 2;
		break;
	    default:
		leftmargin += linestyle->paraindent;
		break;
	}
    }

    /* line height: the fixed heuristic, ascent = size and descent =
       size/6, plus the largest interline spacing (and the interparagraph
       spacing on a paragraph's last line) */
    if (eattoword > firstwordat) {
	long distabove = 0, distbelow = 0, maxspacing = (-999999);
	long tmpabove, tmpbelow;
	struct textps_style *wsty;

	for (ix = firstwordat; ix < eattoword; ix++) {
	    wsty = slurp->tmpwords[ix].style;
	    if (slurp->tmpwords[ix].start == wordflag_View) {
		/* the part of the inset above the baseline comes from the
		   view's print origin (the screen rule: none unless it says
		   so, so an inset hangs below the baseline) */
		struct textps_tmp_word *vw = &(slurp->tmpwords[ix]);
		long xoff = 0, yoff = 0;

		view_GetPrintOrigin(vw->v, vw->deswidth / RESOLUTION, vw->desheight / RESOLUTION, &xoff, &yoff);
		if (yoff < 0)
		    yoff = 0;
		if (yoff * RESOLUTION > vw->desheight)
		    yoff = vw->desheight / RESOLUTION;
		vw->tmptabnum = yoff * RESOLUTION;	/* the voff, kept until the line is built */
		tmpbelow = vw->desheight - vw->tmptabnum + wsty->baselineoffset;
		tmpabove = vw->desheight - tmpbelow;
	    }
	    else if (slurp->tmpwords[ix].start < 0) {
		tmpabove = 0;
		tmpbelow = 0;
	    }
	    else if (slurp->tmpwords[ix].placeholder) {
		tmpbelow = slurp->tmpwords[ix].desheight - slurp->tmpwords[ix].phoff + wsty->baselineoffset;
		tmpabove = slurp->tmpwords[ix].desheight - tmpbelow;
	    }
	    else {
		tmpabove = wsty->fontsize * RESOLUTION - wsty->baselineoffset;
		tmpbelow = (long) ((double) (wsty->fontsize) * 0.1667 * dRESOLUTION) + wsty->baselineoffset;
	    }
	    if (wsty->linespacing > maxspacing)
		maxspacing = wsty->linespacing;
	    if (lastlineinpara && wsty->paraspacing > maxspacing)
		maxspacing = wsty->paraspacing;
	    if (tmpabove > distabove)
		distabove = tmpabove;
	    if (tmpbelow > distbelow)
		distbelow = tmpbelow;
	}
	lineheight = distabove + distbelow + maxspacing;
	baseline = distabove;
    }
    else {
	lineheight = (long) ((double) (linestyle->fontsize) * 1.1667 * dRESOLUTION) + linestyle->linespacing;
	baseline = linestyle->fontsize * RESOLUTION;
    }

    ln = (struct textps_line *) malloc(sizeof(struct textps_line));
    ln->words = (struct textps_word *) malloc((eattoword - firstwordat + 1) * sizeof(struct textps_word));
    totalspace = 0;
    lasttabpos = firstwordat;
    for (ix = firstwordat; ix < eattoword; ix++) {
	if (slurp->tmpwords[ix].start >= 0)
	    totalspace += slurp->tmpwords[ix].spaces;
	else if (slurp->tmpwords[ix].start == wordflag_Tab) {
	    lasttabpos = ix;
	    totalspace = 0;
	}
    }
    if (eattoword > firstwordat && slurp->tmpwords[eattoword - 1].start >= 0)
	totalspace -= slurp->tmpwords[eattoword - 1].spaces;

    extraspace = linewidth - widthsofar;
    if (just == style_RightJustified)
	wix = leftmargin + extraspace;
    else if (just == style_Centered)
	wix = leftmargin + extraspace / 2;
    else
	wix = leftmargin;

    copyletstart = 0;
    copyletend = 0;
    if (eattoword > firstwordat) {
	for (ix = firstwordat; ix < eattoword && slurp->tmpwords[ix].start < 0; ix++)
	    ;
	for (jx = eattoword - 1; jx >= firstwordat && slurp->tmpwords[jx].start < 0; jx--)
	    ;
	if (ix <= jx) {
	    copyletstart = slurp->tmpwords[ix].start;
	    copyletend = slurp->tmpwords[jx].start + slurp->tmpwords[jx].len;
	}
    }

    for (ix = firstwordat, lix = 0; ix < eattoword; ix++) {
	struct textps_tmp_word *wd = &(slurp->tmpwords[ix]);

	wd->style->usage &= (~textps_style_inline);
	ln->words[lix].placeholder = wd->placeholder;
	ln->words[lix].v = NULL;
	ln->words[lix].tag = wd->tag;
	ln->words[lix].viewskip = 0;
	ln->words[lix].inset = wd->inset;
	if (wd->start >= 0) {
	    ln->words[lix].start = wd->start - copyletstart;
	    ln->words[lix].len = wd->len;
	    ln->words[lix].xpos = wix + wd->tmppos;
	    ln->words[lix].run = wd->run;
	    ln->words[lix].width = wd->width - wd->spaces;
	    if (wd->placeholder) {
		ln->words[lix].deswidth = wd->deswidth;
		ln->words[lix].vheight = wd->desheight;
		ln->words[lix].voff = wd->phoff;
	    }
	    if (just == style_LeftAndRightJustified && totalspace && ix >= lasttabpos)
		wix += (extraspace * wd->spaces) / totalspace;
	    lix++;
	}
	else {
	    ln->words[lix].start = wd->start;
	    ln->words[lix].len = 0;
	    ln->words[lix].xpos = wix + wd->tmppos;
	    ln->words[lix].run = wd->run;
	    ln->words[lix].width = wd->width;
	    ln->words[lix].v = wd->v;
	    if (wd->start == wordflag_View) {
		ln->words[lix].deswidth = wd->deswidth;
		ln->words[lix].vheight = wd->desheight;
		ln->words[lix].voff = wd->tmptabnum;
		ln->words[lix].viewskip = 0;
		ln->words[lix].visheight = wd->desheight;
	    }
	    if (wd->start == wordflag_Spec && wd->inset.type == textview_Footnote && stat != NULL)
		AddFootnote(stat, wd, columnwidth);
	    lix++;
	}
    }
    ln->firstword = slurp->wordseaten + firstwordat;
    ln->numwords = lix;
    ln->lineheight = lineheight;
    ln->baseline = baseline;
    ln->clipline = -1;
    ln->colnum = -1;

    if (copyletstart < copyletend) {
	ln->letters = (char *) malloc(copyletend - copyletstart);
	for (lix = 0, ix = copyletstart; ix < copyletend; ix++, lix++)
	    ln->letters[lix] = slurp->tmpletters[ix];
    }
    else
	ln->letters = (char *) malloc(1);

    for (ix = firstwordat; ix < blankend; ix++) {
	slurp->tmpwords[ix].spaces = slurp->tmpwords[ix].blank;
	slurp->tmpwords[ix].width = slurp->tmpwords[ix].blank;
    }

    *breakableptr = breakable;
    *eattowordptr = eattoword;
    *wordatptr = wordat;
    *lastlineinparaptr = lastlineinpara;
    return ln;
}

static void DestroyLine(struct textps_line *ln)
{
    if (ln->words)
	free(ln->words);
    if (ln->letters)
	free(ln->letters);
    free(ln);
}

/* ---- plans, history, layout ---- */

static struct textps_layout_history *History_New(long pagew, long pageh)
{
    struct textps_layout_history *h;

    h = (struct textps_layout_history *) malloc(sizeof(struct textps_layout_history));
    h->cols_size = 8;
    h->numcols = 0;
    h->cols = (struct textps_layout_column **) malloc(h->cols_size * sizeof(struct textps_layout_column *));
    h->numplans = 0;
    h->plans_size = 2;
    h->plans = (struct textps_layout_history_unit *) malloc(h->plans_size * sizeof(struct textps_layout_history_unit));
    h->pagew = pagew;
    h->pageh = pageh;
    return h;
}

static void History_Free(struct textps_layout_history *h)
{
    free(h->cols);
    free(h->plans);
    free(h);
}

static struct textps_layout_history_unit *History_CurPlan(struct textps_layout_history *h)
{
    if (h->numplans == 0)
	return NULL;
    return &h->plans[h->numplans - 1];
}

static void History_PushNewPlan(struct textps_layout_history *h, struct textps_layout_plan *newplan)
{
    struct textps_layout_history_unit *curplan;

    if (h->numplans == h->plans_size) {
	h->plans_size *= 2;
	h->plans = (struct textps_layout_history_unit *) realloc(h->plans, h->plans_size * sizeof(struct textps_layout_history_unit));
    }
    h->numplans++;
    curplan = History_CurPlan(h);
    curplan->plan = newplan;
    curplan->coltyp = -1;
    curplan->colnum = -1;
}

/* the next column of the plan; NULL when the plans are used up */
static struct textps_layout_column *History_NextColumn(struct textps_layout_history *h)
{
    struct textps_layout_history_unit *curplan;
    struct textps_layout_column *newcol;

    for (;;) {
	curplan = History_CurPlan(h);
	if (!curplan)
	    return NULL;
	curplan->colnum++;
	curplan->coltyp++;
	if (curplan->coltyp >= curplan->plan->numcols) {
	    if (!curplan->plan->repeat) {
		h->numplans--;
		curplan = History_CurPlan(h);
		if (!curplan)
		    return NULL;
		curplan->coltyp = 0;
		curplan->colnum = 0;
	    }
	    else
		curplan->coltyp -= curplan->plan->repeat;
	}
	newcol = &curplan->plan->cols[curplan->coltyp];
	if (h->numcols >= h->cols_size) {
	    h->cols_size *= 2;
	    h->cols = (struct textps_layout_column **) realloc(h->cols, h->cols_size * sizeof(struct textps_layout_column *));
	}
	h->cols[h->numcols] = newcol;
	h->numcols++;
	if (newcol->numparts != 0)
	    return newcol;
    }
}

static void SumColumnSizes(struct textps_layout_plan *lp)
{
    int ix, jx;
    long hgt;

    for (ix = 0; ix < lp->numcols; ix++) {
	hgt = 0;
	for (jx = 0; jx < lp->cols[ix].numparts; jx++)
	    hgt += lp->cols[ix].parts[jx].height;
	lp->cols[ix].h = hgt;
    }
}

static void Plan_Free(struct textps_layout_plan *pl)
{
    int ix;

    if (pl == NULL)
	return;
    if (pl->cols) {
	for (ix = 0; ix < pl->numcols; ix++)
	    if (pl->cols[ix].parts)
		free(pl->cols[ix].parts);
	free(pl->cols);
    }
    free(pl);
}

/* a one-column plan: the page of a document (repeating) or a rectangle
   (not repeating). y is the top edge of the column. */
static struct textps_layout_plan *CreateColumnPlan(long x, long y, long w, long h, long repeat)
{
    struct textps_layout_plan *lp;

    lp = (struct textps_layout_plan *) malloc(sizeof(struct textps_layout_plan));
    lp->planid = 0;
    lp->numcols = 1;
    lp->repeat = repeat;
    lp->cols = (struct textps_layout_column *) malloc(sizeof(struct textps_layout_column));
    lp->cols[0].coltags = textview_coltag_NewPage | textview_coltag_FootNotes | textview_coltag_PageBreak;
    lp->cols[0].numparts = 1;
    lp->cols[0].x = x;
    lp->cols[0].y = y;
    lp->cols[0].w = w;
    lp->cols[0].parts = (struct textps_layout_block *) malloc(sizeof(struct textps_layout_block));
    lp->cols[0].parts[0].x1 = 0;
    lp->cols[0].parts[0].x2 = w;
    lp->cols[0].parts[0].height = h;
    SumColumnSizes(lp);
    return lp;
}

static struct textps_layout *Layout_New(void)
{
    struct textps_layout *ly;

    ly = (struct textps_layout *) malloc(sizeof(struct textps_layout));
    ly->runs.r = NULL;
    ly->runs.size = 0;
    ly->runs.num = 0;
    ly->numlines = 0;
    ly->lines_size = 32;
    ly->lines = (struct textps_line **) malloc(sizeof(struct textps_line *) * ly->lines_size);
    ly->tags = NULL;
    ly->owned = NULL;
    ly->numowned = 0;
    ly->ownedsize = 0;
    return ly;
}

static void Layout_Free(struct textps_layout *ly)
{
    int lx;

    if (ly == NULL)
	return;
    for (lx = 0; lx < ly->numlines; lx++)
	DestroyLine(ly->lines[lx]);
    free(ly->lines);
    if (ly->runs.r)
	free(ly->runs.r);
    FreeTags(ly->tags);
    for (lx = 0; lx < ly->numowned; lx++)
	textview_Destroy(ly->owned[lx]);
    if (ly->owned != NULL)
	free(ly->owned);
    free(ly);
}

/* ---- notes ---- */

/* ---- closing and reopening notes ---- */

/* an EnumerateEnvironments callback: notes that are open */
static boolean RecordOpenNote(struct textps_openlist *ol, struct text *text, long pos, struct environment *env)
{
    struct viewref *vr;
    char *name;

    if (env->type != environment_View)
	return FALSE;
    vr = env->data.viewref;
    if (vr == NULL || vr->dataObject == NULL)
	return FALSE;
    name = class_GetTypeName(vr->dataObject);
    if (name == NULL || !class_IsTypeByName(name, "fnote"))
	return FALSE;
    if (!fnote_IsOpen((struct fnote *) vr->dataObject))
	return FALSE;
    if (ol->numopen >= ol->openalloc) {
	ol->openalloc = ol->openalloc ? ol->openalloc * 2 : 8;
	ol->open = (struct textps_openrec *) realloc(ol->open, sizeof(struct textps_openrec) * ol->openalloc);
    }
    ol->open[ol->numopen].note = vr->dataObject;
    ol->open[ol->numopen].owner = text;
    ol->numopen++;
    return FALSE;
}

/* Closes every note in text (an open note is part of the text's own
   characters, which layout must not see), remembering which were open
   and whether the text counted as modified. */
static void CloseNotes(struct textps_openlist *ol, struct text *text)
{
    if (ol->numowners >= ol->owneralloc) {
	ol->owneralloc = ol->owneralloc ? ol->owneralloc * 2 : 8;
	ol->owners = (struct textps_ownerrec *) realloc(ol->owners, sizeof(struct textps_ownerrec) * ol->owneralloc);
    }
    ol->owners[ol->numowners].owner = text;
    ol->owners[ol->numowners].modified = text_GetModified(text);
    ol->numowners++;
    text_EnumerateEnvironments(text, 0, text_GetLength(text), (procedure) RecordOpenNote, (void *) ol);
    fnote_CloseAll(text);
}

/* Reopens the notes that CloseNotes closed, last first, and restores the
   modified state of the texts. */
static void ReopenNotes(struct textps_openlist *ol)
{
    int ix;

    for (ix = ol->numopen - 1; ix >= 0; ix--)
	fnote_Open((struct fnote *) ol->open[ix].note, ol->open[ix].owner);
    for (ix = ol->numowners - 1; ix >= 0; ix--)
	text_RestoreModified(ol->owners[ix].owner, ol->owners[ix].modified);
    if (ol->open)
	free(ol->open);
    if (ol->owners)
	free(ol->owners);
    ol->open = NULL;
    ol->owners = NULL;
    ol->numopen = ol->numowners = 0;
}

static struct textps_simple_layout_state *SimpleLayoutTextInit(void)
{
    struct textps_simple_layout_state *stat;

    stat = (struct textps_simple_layout_state *) malloc(sizeof(struct textps_simple_layout_state));
    stat->slurp = InitWordSlurper(NULL);
    stat->footnotes = NULL;
    stat->owned = NULL;
    stat->numowned = 0;
    stat->ownedsize = 0;
    memset(&stat->reopen, 0, sizeof(stat->reopen));
    return stat;
}

/* A layout of the lines of the notes so far, at layoutwidth points.
   With isnew, the text txtv (if any) and the string prependstring (if
   any, in prependstyle, laid out ahead of the text) are added after
   what is there. Without it, the words still pending are laid out
   again, as when the column width changes. prependstring is freed by
   the layout. */
static void SimpleLayoutText(struct textps_simple_layout_state *stat, struct textview *txtv, boolean isnew, long layoutwidth, char *prependstring, struct style *prependstyle, char *titlestring, struct style *titlestyle, char *bodystring, struct style *bodystyle)
{
    struct textps_slurp *slurp = stat->slurp;
    struct textps_layout *ly;
    struct textps_line *ln;
    boolean lastlineinpara, firstlineinpara;
    int wordat, breakable, eattoword, newwordat;
    boolean newlastline;

    if (!isnew && slurp->numwords == 0) {
	if (stat->footnotes != NULL) {
	    Layout_Free(stat->footnotes);
	    stat->footnotes = NULL;
	}
	return;
    }

    if (!isnew || stat->footnotes == NULL) {
	if (stat->footnotes != NULL)
	    Layout_Free(stat->footnotes);
	stat->footnotes = Layout_New();
    }
    ly = stat->footnotes;

    lastlineinpara = TRUE;
    firstlineinpara = TRUE;
    if (isnew) {
	wordat = slurp->numwords;
	if (wordat > 0)
	    slurp->tmpwords[wordat - 1].breakable = 2;	/* the previous note ended a line */
	if (txtv != NULL) {
	    struct textps_lexstate_text *clex = AddNewLexer(slurp);

	    clex->type = textps_lexer_Text;
	    clex->txt = (struct text *) view_GetDataObject((struct view *) txtv);
	    clex->txtv = txtv;
	    clex->len = text_GetLength(clex->txt);
	    InitLexer(slurp, clex);
	}
	if (bodystring != NULL) {
	    struct textps_lexstate_text *clex = AddNewLexer(slurp);

	    clex->type = textps_lexer_CharArray;
	    clex->str = bodystring;
	    clex->sty = bodystyle;
	    clex->len = strlen(bodystring);
	    InitLexer(slurp, clex);
	}
	if (titlestring != NULL) {
	    struct textps_lexstate_text *clex = AddNewLexer(slurp);

	    clex->type = textps_lexer_CharArray;
	    clex->str = titlestring;
	    clex->sty = titlestyle;
	    clex->len = strlen(titlestring);
	    InitLexer(slurp, clex);
	}
	if (prependstring != NULL) {
	    struct textps_lexstate_text *clex = AddNewLexer(slurp);

	    clex->type = textps_lexer_CharArray;
	    clex->str = prependstring;
	    clex->sty = prependstyle;
	    clex->len = strlen(prependstring);
	    InitLexer(slurp, clex);
	}
    }
    else
	wordat = 0;

    for (;;) {
	newwordat = wordat;
	newlastline = lastlineinpara;
	ln = LayoutOneLine(slurp, layoutwidth, &newwordat, firstlineinpara, &newlastline, &breakable, &eattoword, NULL);
	ln->clipline = (-1);
	ln->colnum = 0;
	wordat = newwordat;
	lastlineinpara = newlastline;
	if (ly->numlines >= ly->lines_size) {
	    ly->lines_size *= 2;
	    ly->lines = (struct textps_line **) realloc(ly->lines, sizeof(struct textps_line *) * ly->lines_size);
	}
	ly->lines[ly->numlines] = ln;
	ly->numlines++;
	firstlineinpara = lastlineinpara;
	if (breakable >= 3)
	    break;
    }
}

/* Frees the notes layout state. The temporary textviews on the note
   bodies hold the views of any insets in the notes, which the copied
   lines still refer to, so when keep is given the textviews pass to that
   layout (freed with it) instead of being destroyed here. */
static void SimpleLayoutTextFinal(struct textps_simple_layout_state *stat, struct textps_layout *keep)
{
    int ix;

    FinalizeWordSlurper(stat->slurp);
    stat->slurp = NULL;
    if (stat->footnotes != NULL) {
	Layout_Free(stat->footnotes);
	stat->footnotes = NULL;
    }
    for (ix = 0; ix < stat->numowned; ix++) {
	if (keep != NULL) {
	    if (keep->numowned >= keep->ownedsize) {
		keep->ownedsize = keep->ownedsize ? keep->ownedsize * 2 : 8;
		keep->owned = (struct textview **) realloc(keep->owned, sizeof(struct textview *) * keep->ownedsize);
	    }
	    keep->owned[keep->numowned++] = stat->owned[ix];
	}
	else
	    textview_Destroy(stat->owned[ix]);
    }
    if (stat->owned != NULL)
	free(stat->owned);
    free(stat);
}

static void AddFootnote(struct textps_simple_layout_state *stat, struct textps_tmp_word *wd, long columnwidth)
{
    struct dataobject *fn = wd->inset.u.Footnote.text;
    char *title = wd->inset.u.Footnote.title;
    char *body = wd->inset.u.Footnote.body;
    struct textview *tv = NULL;
    char *numbuf;
    char *titlebuf = NULL;
    static struct style *fstyle = NULL;
    static struct style *fstyle_titled = NULL;
    static struct style *tstyle = NULL;
    static struct style *bstyle = NULL;

    if (fn == NULL && (body == NULL || *body == '\0') && (title == NULL || *title == '\0'))
	return;
    if (fstyle == NULL) {
	fstyle = style_New();
	style_SetName(fstyle, "footnotetag");
	style_SetFontSize(fstyle, style_PreviousFontSize, -4);
	style_SetFontScript(fstyle, style_PreviousScriptMovement, -6, style_Points);
    }
    if (fstyle_titled == NULL) {
	/* the mark is read last but pushed after the title, so it would
	   inherit the title's bold */
	fstyle_titled = style_New();
	style_SetName(fstyle_titled, "footnotetag");
	style_SetFontSize(fstyle_titled, style_PreviousFontSize, -4);
	style_SetFontScript(fstyle_titled, style_PreviousScriptMovement, -6, style_Points);
	style_RemoveOldFontFace(fstyle_titled, fontdesc_Bold);
    }
    if (tstyle == NULL) {
	tstyle = style_New();
	style_SetName(tstyle, "footnotetitle");
	style_AddNewFontFace(tstyle, fontdesc_Bold);
    }
    if (bstyle == NULL) {
	/* a body string is read after the title, whose bold it would inherit */
	bstyle = style_New();
	style_SetName(bstyle, "footnotetext");
	style_RemoveOldFontFace(bstyle, fontdesc_Bold);
    }
    if (fn != NULL) {
	tv = (struct textview *) class_NewObject("textview");
	if (tv == NULL)
	    return;
	view_SetDataObject((struct view *) tv, fn);
	if (stat->numowned >= stat->ownedsize) {
	    stat->ownedsize = stat->ownedsize ? stat->ownedsize * 2 : 8;
	    stat->owned = (struct textview **) realloc(stat->owned, sizeof(struct textview *) * stat->ownedsize);
	}
	stat->owned[stat->numowned++] = tv;
	CloseNotes(&stat->reopen, (struct text *) fn);
    }
    numbuf = (char *) malloc(24);
    snprintf(numbuf, 24, "%ld", wd->footnotenumber);
    if (title != NULL && *title != '\0') {
	size_t tlen = strlen(title) + 3;

	titlebuf = (char *) malloc(tlen);
	snprintf(titlebuf, tlen, "%s: ", title);
    }
    SimpleLayoutText(stat, tv, TRUE, columnwidth, numbuf, titlebuf != NULL ? fstyle_titled : fstyle, titlebuf, tstyle,
		     (fn == NULL && body != NULL && *body != '\0') ? strdup(body) : NULL, bstyle);
}

/* deletes the lines from endln on, and the words they came from */
static void DeleteLinesFromFootThing(struct textps_simple_layout_state *stat, long endln)
{
    struct textps_slurp *slurp = stat->slurp;
    struct textps_line *ln;
    int eatat, ix;
    long eatletterat;
    long lx;

    if (stat->footnotes == NULL || endln >= stat->footnotes->numlines)
	return;
    ln = stat->footnotes->lines[endln];
    eatat = ln->firstword - slurp->wordseaten;
    if (eatat < 0)
	eatat = 0;
    eatletterat = (-1);
    for (ix = eatat; ix < slurp->numwords; ix++)
	if (slurp->tmpwords[ix].start >= 0) {
	    eatletterat = slurp->tmpwords[ix].start;
	    break;
	}
    if (eatletterat >= 0)
	slurp->letters_pt = eatletterat;
    slurp->numwords = eatat;
    if (eatat > 0)
	slurp->tmpwords[eatat - 1].breakable = 5;
    for (lx = endln; lx < stat->footnotes->numlines; lx++) {
	DestroyLine(stat->footnotes->lines[lx]);
	stat->footnotes->lines[lx] = NULL;
    }
    stat->footnotes->numlines = endln;
}

/* drops the words of the lines before startln */
static void DeleteWordsFromFootThing(struct textps_simple_layout_state *stat, long startln)
{
    int numtoeat;

    if (startln >= stat->footnotes->numlines)
	numtoeat = stat->slurp->numwords;
    else
	numtoeat = stat->footnotes->lines[startln]->firstword - stat->slurp->wordseaten;
    PurgeSlurpedWords(stat->slurp, numtoeat);
}

/* a line with no words: lineflag_Footnote, or 0 for blank space */
static void AddSpecialLineToLayout(struct textps_layout *dest, long lineflag, long lineheight, long colnum)
{
    struct textps_line *destln;

    destln = (struct textps_line *) malloc(sizeof(struct textps_line));
    destln->colnum = colnum;
    destln->lineheight = lineheight;
    destln->baseline = 0;
    destln->clipline = (-1);
    destln->firstword = 0;
    destln->numwords = lineflag;
    destln->words = NULL;
    destln->letters = NULL;
    if (dest->numlines >= dest->lines_size) {
	dest->lines_size *= 2;
	dest->lines = (struct textps_line **) realloc(dest->lines, dest->lines_size * sizeof(struct textps_line *));
    }
    dest->lines[dest->numlines++] = destln;
}

/* Copies lines startline..endline-1 of src onto the end of dest, into
   column colnum. The style runs go onto destrunlist and the copied words
   refer to them. A line that would pass trimpt (when not negative) from
   the first copied line is clipped. */
static void CopyLinesToLayout(struct textps_layout *dest, struct textps_srunlist *destrunlist, struct textps_layout *src, struct textps_srunlist *srcrunlist, long startline, long endline, long colnum, long trimpt)
{
    long runnew, lx, wx, sx, letsize, letend, hgtsofar;
    struct textps_line *destln, *srcln;

    if (destrunlist->size == 0) {
	destrunlist->size = 4;
	destrunlist->r = (struct textps_stylerun *) malloc(destrunlist->size * sizeof(struct textps_stylerun));
	destrunlist->num = 0;
    }
    runnew = destrunlist->num;

    hgtsofar = 0;
    for (lx = startline; lx < endline; lx++) {
	if (dest->numlines >= dest->lines_size) {
	    dest->lines_size *= 2;
	    dest->lines = (struct textps_line **) realloc(dest->lines, dest->lines_size * sizeof(struct textps_line *));
	}
	destln = (struct textps_line *) malloc(sizeof(struct textps_line));
	dest->lines[dest->numlines++] = destln;
	srcln = src->lines[lx];
	*destln = *srcln;
	destln->colnum = colnum;
	if (trimpt >= 0 && hgtsofar + destln->lineheight > trimpt) {
	    destln->clipline = trimpt - hgtsofar;
	    if (destln->clipline < 0)
		destln->clipline = 0;
	}
	hgtsofar += destln->lineheight;
	if (srcln->numwords > 0) {
	    destln->words = (struct textps_word *) malloc(srcln->numwords * sizeof(struct textps_word));
	    letsize = 0;
	    for (wx = 0; wx < srcln->numwords; wx++) {
		destln->words[wx] = srcln->words[wx];
		destln->words[wx].run += runnew;
		if (destln->words[wx].start >= 0) {
		    letend = destln->words[wx].start + destln->words[wx].len;
		    if (letend > letsize)
			letsize = letend;
		}
	    }
	    destln->letters = (char *) malloc(letsize > 0 ? letsize : 1);
	    if (letsize)
		memcpy(destln->letters, srcln->letters, letsize);
	}
	else {
	    destln->words = NULL;
	    destln->letters = NULL;
	}
    }

    for (sx = 0; sx < srcrunlist->num; sx++) {
	if (sx + runnew >= destrunlist->size) {
	    destrunlist->size *= 2;
	    destrunlist->r = (struct textps_stylerun *) realloc(destrunlist->r, destrunlist->size * sizeof(struct textps_stylerun));
	}
	destrunlist->r[sx + runnew] = srcrunlist->r[sx];
	destrunlist->num++;
    }
}

static struct atom *A_endnotes = NULL;

/* notes at the end instead of the bottom of each page */
static boolean UseEndnotes(struct textview *txtv)
{
    struct dataobject *dobj = view_GetDataObject((struct view *) txtv);
    struct atom *type = NULL;
    long value = 0;

    if (A_endnotes == NULL)
	A_endnotes = atom_Intern("endnotes");
    if (dobj != NULL && dataobject_Get(dobj, A_endnotes, &type, &value))
	return value != 0;
    return environ_GetProfileSwitch("Endnotes", FALSE);
}

/* The heading of the pages of endnotes: bold, 14 pt, flush left. */
static struct style *NotesHeadingStyle(void)
{
    static struct style *sty = NULL;

    if (sty == NULL) {
	sty = style_New();
	style_SetName(sty, "notesheading");
	style_AddNewFontFace(sty, fontdesc_Bold);
	style_SetFontSize(sty, style_ConstantFontSize, 14);
	style_SetJustification(sty, style_LeftJustified);
    }
    return sty;
}

/* A yes/no print option: the property on the data object, else the
   environment variable (n or N means no), else the preference. */
static boolean BoolOption(struct dataobject *dobj, char *optname, char *envname, boolean dflt)
{
    struct atom *type = NULL;
    long value = 0;
    char *str;

    if (dobj != NULL && dataobject_Get(dobj, atom_Intern(optname), &type, &value))
	return value != 0;
    str = environ_Get(envname);
    if (str != NULL)
	return !(*str == 'n' || *str == 'N');
    return environ_GetProfileSwitch(envname, dflt);
}

/* number the headings: the enumcontents option, else AutoEnumerate or
   InitialChapNumber being set */
static boolean EnumerateOption(struct textview *txtv)
{
    struct dataobject *dobj = view_GetDataObject((struct view *) txtv);
    struct atom *type = NULL;
    long value = 0;

    if (dobj != NULL && dataobject_Get(dobj, atom_Intern("enumcontents"), &type, &value))
	return value != 0;
    return environ_Get("AutoEnumerate") != NULL || environ_GetProfileSwitch("AutoEnumerate", FALSE)
	|| environ_Get("InitialChapNumber") != NULL || environ_GetProfileSwitch("InitialChapNumber", FALSE);
}

/* One more slice of an inset taller than a column: a line holding only
   that inset, showing the part of it from `shown` down, as much as fits a
   column. *breakable is 3 while more remains (the next slice starts a
   column), else endbreak (5 when the text ended with the inset). */
static struct textps_line *SliceLine(struct textps_word *wd, long shown, long remaining, long colheight, int endbreak, int *breakable)
{
    struct textps_line *ln;
    long h = (remaining < colheight) ? remaining : colheight;

    ln = (struct textps_line *) malloc(sizeof(struct textps_line));
    ln->words = (struct textps_word *) malloc(sizeof(struct textps_word));
    ln->words[0] = *wd;
    ln->words[0].viewskip = shown;
    ln->words[0].voff = 0;
    ln->words[0].visheight = h;
    ln->numwords = 1;
    ln->lineheight = h;
    ln->baseline = 0;
    ln->clipline = (-1);
    ln->colnum = (-1);
    ln->firstword = 0;
    ln->letters = (char *) malloc(1);
    *breakable = (remaining > h) ? 3 : endbreak;
    return ln;
}

/* Lays the text out into the columns the history supplies. *skipped
   gets the number of insets that were replaced by placeholders. A top
   level text also lays out its notes: at the foot of the pages that
   refer to them, or after the text when the endnotes option is on. */
static struct textps_layout *LayoutText(struct textview *txtv, struct textps_layout_history *history, long *skipped, boolean toplevel)
{
    int ix;
    struct textps_slurp *slurp;
    struct textps_layout *ly;
    struct textps_line *ln;
    boolean lastlineinpara, firstlineinpara;
    int wordat, breakable, eattoword;
    int newwordat;
    boolean newlastline;
    long partnum, partstart, extraparts;
    struct textps_layout_column *thiscol;
    long colheight, colypos, partheightsofar, partheightabove, colwidth;
    long thisx1, thisx2;
    struct textps_layout_block *tmppart;
    long clipline;
    boolean usethisline;
    long getnextpart;
    struct textps_simple_layout_state *stat = NULL;
    boolean useendnotes = FALSE, footsthispage = FALSE;
    long footlines = 0, footheight = 0, oldfootlines = 0, oldfootheight = 0;
    long footlimnum = (-1);
    long sliceremain = 0, sliceshown = 0;	/* a tall inset still being shown, a column at a time */
    int sliceend = 0;
    struct textps_word slicewd;
    boolean isslice, slicestart;

    ly = Layout_New();
    History_NextColumn(history);	/* the first column */
    partnum = 0;
    partheightabove = 0;
    colypos = 0;
    extraparts = 0;
    firstlineinpara = TRUE;
    lastlineinpara = TRUE;
    wordat = 0;

    slurp = InitWordSlurper(NULL);
    slurp->history = history;
    if (toplevel) {
	int present[textps_NUMLEV], lev, rank = 0, ix2;
	char *p;
	struct text *doc = (struct text *) view_GetDataObject((struct view *) txtv);

	stat = SimpleLayoutTextInit();
	CloseNotes(&stat->reopen, doc);
	slurp->notesok = TRUE;
	useendnotes = UseEndnotes(txtv);

	/* headings and index terms are collected for the contents, the
	   index and the running $chapter and $section; the rank of each
	   heading level counts only the levels the document uses */
	slurp->contents = TRUE;
	slurp->enumerate = EnumerateOption(txtv);
	memset(present, 0, sizeof(present));
	text_EnumerateEnvironments(doc, 0, text_GetLength(doc), PrescanEnv, present);
	for (lev = 1; lev < textps_NUMLEV; lev++) {
	    if (present[lev])
		rank++;
	    slurp->rankof[lev] = rank;
	}
	p = environ_Get("InitialChapNumber");
	if (p == NULL)
	    p = environ_GetProfile("InitialChapNumber");
	if (p != NULL && *p >= '1' && *p <= '9') {
	    ix2 = (int) strtol(p, NULL, 10);
	    slurp->counters[0] = ix2 - 1;
	}
    }
    StartTextLexer(slurp, txtv);

    while (TRUE) {
	thiscol = history->cols[history->numcols - 1];
	footsthispage = (!useendnotes && (thiscol->coltags & textview_coltag_FootNotes));
	colheight = RESOLUTION * thiscol->h;
	tmppart = &(thiscol->parts[partnum]);
	partheightsofar = partheightabove + RESOLUTION * tmppart->height;
	thisx1 = tmppart->x1;
	thisx2 = tmppart->x2;
	if (extraparts) {
	    /* this line may cross several bands: use the intersection */
	    for (ix = 1; ix <= extraparts; ix++) {
		tmppart = &(thiscol->parts[partnum + ix]);
		if (tmppart->x1 > thisx1)
		    thisx1 = tmppart->x1;
		if (tmppart->x2 < thisx2)
		    thisx2 = tmppart->x2;
	    }
	}
	colwidth = thisx2 - thisx1;
	partstart = thisx1 * RESOLUTION;

	newwordat = wordat;
	newlastline = lastlineinpara;
	clipline = (-1);
	slicestart = FALSE;
	isslice = (sliceremain > 0);
	if (isslice) {
	    ln = SliceLine(&slicewd, sliceshown, sliceremain, colheight, sliceend, &breakable);
	    eattoword = 0;
	}
	else
	    ln = LayoutOneLine(slurp, colwidth, &newwordat, firstlineinpara, &newlastline, &breakable, &eattoword, stat);
	oldfootlines = footlines;
	oldfootheight = footheight;
	if (stat == NULL || stat->footnotes == NULL)
	    footlines = 0;
	else
	    footlines = stat->footnotes->numlines;
	if (footlines > oldfootlines) {
	    for (ix = oldfootlines; ix < footlines; ix++) {
		if (ix == 0)
		    footheight += textps_FootnoteGap * RESOLUTION;	/* room for the rule */
		footheight += stat->footnotes->lines[ix]->lineheight;
	    }
	}

	usethisline = TRUE;
	getnextpart = 0;
	extraparts = 0;

	if (colypos + ln->lineheight >= partheightsofar) {
	    /* the line does not fit vertically in this band */
	    long partheightplus;
	    long sectx1, sectx2;
	    long numnewpart;
	    boolean overend;

	    partheightplus = partheightsofar;
	    sectx1 = thisx1;
	    sectx2 = thisx2;
	    for (numnewpart = partnum + 1; numnewpart < thiscol->numparts; numnewpart++) {
		tmppart = &(thiscol->parts[numnewpart]);
		partheightplus += RESOLUTION * tmppart->height;
		if (tmppart->x1 > sectx1)
		    sectx1 = tmppart->x1;
		if (tmppart->x2 < sectx2)
		    sectx2 = tmppart->x2;
		if (colypos + ln->lineheight < partheightplus)
		    break;
	    }
	    overend = (numnewpart >= thiscol->numparts);

	    if ((sectx1 > thisx1) || (sectx2 < thisx2)) {
		/* does not fit horizontally in all the bands it crosses: retry narrower */
		usethisline = FALSE;
		if (overend)
		    extraparts = (thiscol->numparts - 1) - partnum;
		else
		    extraparts = numnewpart - partnum;
		getnextpart = 0;
		breakable = 0;
	    }
	    else if (overend && partnum == 0 && colypos == 0) {
		/* first line of the column: keep it, clipped, and move on */
		if (!isslice && ln->lineheight > colheight) {
		    /* an inset taller than a column: show it a column at a time */
		    int wx;

		    for (wx = 0; wx < ln->numwords; wx++)
			if (ln->words[wx].start == wordflag_View && ln->words[wx].vheight > 0
			    && ln->words[wx].vheight - (colheight - ln->baseline + ln->words[wx].voff) > 0) {
			    long shown = colheight - ln->baseline + ln->words[wx].voff;

			    ln->words[wx].visheight = shown;
			    slicewd = ln->words[wx];
			    sliceshown = shown;
			    sliceremain = ln->words[wx].vheight - shown;
			    sliceend = (breakable == 5) ? 5 : 0;
			    breakable = 3;	/* the rest follows in the next column, even at the end of the text */
			    break;
			}
		}
		if (breakable < 3)
		    breakable = 3;
		clipline = colheight;
		usethisline = TRUE;
	    }
	    else if (overend) {
		/* An inset taller than a whole column would only be sliced at
		   the top of the next one, leaving the rest of this column
		   empty: start it here instead, showing what fits above the
		   notes (at least an inch of it), and go on a column at a
		   time. A line that would fit in a fresh column moves there. */
		long avail = colheight - colypos - (footsthispage ? footheight : 0);
		int wx = ln->numwords;

		if (!isslice && ln->lineheight > colheight && avail >= 72 * RESOLUTION)
		    for (wx = 0; wx < ln->numwords; wx++)
			if (ln->words[wx].start == wordflag_View && ln->words[wx].vheight > 0
			    && ln->words[wx].vheight - (avail - ln->baseline + ln->words[wx].voff) > 0
			    && avail - ln->baseline + ln->words[wx].voff >= 72 * RESOLUTION)
			    break;
		if (wx < ln->numwords) {
		    long shown = avail - ln->baseline + ln->words[wx].voff;

		    ln->words[wx].visheight = shown;
		    slicewd = ln->words[wx];
		    sliceshown = shown;
		    sliceremain = ln->words[wx].vheight - shown;
		    sliceend = (breakable == 5) ? 5 : 0;
		    breakable = 3;
		    clipline = avail;
		    slicestart = TRUE;
		    usethisline = TRUE;
		}
		else {
		    breakable = 3;
		    usethisline = FALSE;
		}
	    }
	    else {
		getnextpart = numnewpart - partnum;
		usethisline = TRUE;
	    }
	}

	/* the notes would collide with this line (a slice started mid-column
	   already stops above them) */
	if (footsthispage && usethisline && footlines && !slicestart
	    && colypos + ln->lineheight >= colheight - footheight) {
	    if ((partnum == 0 && colypos == 0)
		|| (footlimnum < 0
		    && (colheight - (colypos + oldfootheight) > 2 * 72 * RESOLUTION)
		    && (colypos + ln->lineheight + textps_FootnoteGap * RESOLUTION + stat->footnotes->lines[0]->lineheight) < colheight)) {
		/* Keep the line and cut the notes: leave a grace distance (3 in
		   for the first line of a column, 1 in otherwise, at least a
		   line) between the line and the notes, and at least one note
		   line. The rest of the notes goes on to the next column. */
		long grace, footsofar;
		int flx;

		if (partnum == 0 && colypos == 0)
		    grace = 3 * 72 * RESOLUTION;
		else
		    grace = 1 * 72 * RESOLUTION;
		if (grace < ln->lineheight)
		    grace = ln->lineheight;
		grace = colypos + grace;
		footsofar = textps_FootnoteGap * RESOLUTION;
		for (flx = 0;
		     flx < footlines && grace + footsofar + stat->footnotes->lines[flx]->lineheight < colheight;
		     flx++)
		    footsofar += stat->footnotes->lines[flx]->lineheight;
		if (flx == 0) {
		    footsofar += stat->footnotes->lines[flx]->lineheight;
		    flx++;
		}
		if (footlimnum < 0) {
		    footheight = footsofar;
		    footlimnum = flx;
		}
	    }
	    else {
		breakable = 3;
		usethisline = FALSE;
	    }
	}

	if (usethisline) {
	    ln->clipline = clipline;
	    ln->colnum = history->numcols - 1;
	    if (isslice) {
		sliceshown += ln->lineheight;
		sliceremain -= ln->lineheight;
	    }
	    for (ix = 0; ix < ln->numwords; ix++)
		ln->words[ix].xpos += partstart;
	    colypos += ln->lineheight;
	    wordat = newwordat;
	    lastlineinpara = newlastline;

	    if (ly->numlines >= ly->lines_size) {
		ly->lines_size *= 2;
		ly->lines = (struct textps_line **) realloc(ly->lines, sizeof(struct textps_line *) * ly->lines_size);
	    }
	    if (toplevel) {
		/* a heading or index term lives on the line of the word it
		   belongs to */
		int wx;
		struct textps_locatag *tg;

		for (wx = 0; wx < ln->numwords; wx++)
		    for (tg = ln->words[wx].tag; tg != NULL; tg = tg->waiting)
			if (tg->linenum == locatag_Undef)
			    tg->linenum = ly->numlines;
		slurp->lastline = ly->numlines;
	    }
	    ly->lines[ly->numlines] = ln;
	    ly->numlines++;

	    wordat -= PurgeSlurpedWords(slurp, eattoword);
	    firstlineinpara = lastlineinpara;
	}
	else {
	    DestroyLine(ln);
	    footlines = oldfootlines;
	    footheight = oldfootheight;
	    if (stat != NULL)
		DeleteLinesFromFootThing(stat, footlines);
	}

	if (breakable >= 3 || getnextpart > 0) {
	    if (breakable < 3 && partnum + getnextpart < thiscol->numparts) {
		for (ix = 0; ix < getnextpart; ix++) {
		    partheightabove += RESOLUTION * thiscol->parts[partnum].height;
		    partnum++;
		}
	    }
	    else {
		/* end of the column: set out the notes that belong on this page */
		if (footsthispage && footheight > 0) {
		    long gapwid, trimpt;

		    if (footlimnum < 0)
			footlimnum = stat->footnotes->numlines;
		    footheight = 0;
		    for (ix = 0; ix < footlimnum; ix++)
			footheight += stat->footnotes->lines[ix]->lineheight;
		    gapwid = (colheight - colypos) - footheight;
		    if (gapwid < textps_FootnoteGap * RESOLUTION)
			gapwid = textps_FootnoteGap * RESOLUTION;
		    AddSpecialLineToLayout(ly, lineflag_Footnote, gapwid, history->numcols - 1);
		    trimpt = colheight - (gapwid + colypos);
		    if (trimpt < 0)
			trimpt = 0;
		    CopyLinesToLayout(ly, &(slurp->runs), stat->footnotes, &(stat->slurp->runs), 0, footlimnum, history->numcols - 1, trimpt);
		    DeleteWordsFromFootThing(stat, footlimnum);
		}

		if (breakable == 5)
		    break;

		/* on to the next column; a page break skips to a PageBreak column */
		do {
		    thiscol = History_NextColumn(history);
		    if (!thiscol)
			breakable = 5;
		} while (breakable == 4 && !(thiscol->coltags & textview_coltag_PageBreak));
		if (breakable == 5)
		    break;
		partnum = 0;
		partheightabove = 0;
		colypos = 0;

		/* the notes that did not fit are laid out again at this column's width */
		footlimnum = (-1);
		footlines = 0;
		footheight = 0;
		if (stat != NULL) {
		    SimpleLayoutText(stat, NULL, FALSE, thiscol->w, NULL, NULL, NULL, NULL, NULL, NULL);
		    if (stat->footnotes != NULL) {
			footlines = stat->footnotes->numlines;
			for (ix = 0; ix < stat->footnotes->numlines; ix++) {
			    if (ix == 0)
				footheight += RESOLUTION * textps_FootnoteGap;
			    footheight += stat->footnotes->lines[ix]->lineheight;
			}
		    }
		}
	    }
	    extraparts = 0;
	}
    }

    /* Notes still waiting after the text: endnotes, and notes that did
       not fit on the last page. Each extra column starts a new page; the
       first one of endnotes begins with a heading. */
    if (stat != NULL) {
	boolean heading = useendnotes;
	struct textps_simple_layout_state *hstat = NULL;

	while (stat->slurp->numwords > 0) {
	    long footypos, headheight = 0, nl;

	    thiscol = History_NextColumn(history);
	    if (!thiscol)
		break;
	    colheight = RESOLUTION * thiscol->h;
	    SimpleLayoutText(stat, NULL, FALSE, thiscol->w, NULL, NULL, NULL, NULL, NULL, NULL);
	    if (stat->footnotes == NULL || stat->footnotes->numlines == 0)
		break;
	    if (heading) {
		heading = FALSE;
		hstat = SimpleLayoutTextInit();
		SimpleLayoutText(hstat, NULL, TRUE, thiscol->w, strdup("Notes"), NotesHeadingStyle(), NULL, NULL, NULL, NULL);
		for (nl = 0; nl < hstat->footnotes->numlines; nl++)
		    headheight += hstat->footnotes->lines[nl]->lineheight;
		CopyLinesToLayout(ly, &(slurp->runs), hstat->footnotes, &(hstat->slurp->runs), 0, hstat->footnotes->numlines, history->numcols - 1, -1);
		AddSpecialLineToLayout(ly, 0, 6 * RESOLUTION, history->numcols - 1);
		headheight += 6 * RESOLUTION;
		SimpleLayoutTextFinal(hstat, NULL);
	    }
	    footypos = headheight;
	    for (footlimnum = 0; footlimnum < stat->footnotes->numlines; footlimnum++) {
		if (footypos + stat->footnotes->lines[footlimnum]->lineheight >= colheight)
		    break;
		footypos += stat->footnotes->lines[footlimnum]->lineheight;
	    }
	    if (footlimnum == 0)
		footlimnum++;
	    CopyLinesToLayout(ly, &(slurp->runs), stat->footnotes, &(stat->slurp->runs), 0, footlimnum, history->numcols - 1, colheight - headheight);
	    DeleteWordsFromFootThing(stat, footlimnum);
	}
    }

    ly->runs = slurp->runs;	/* the layout takes the run list */
    slurp->runs.r = NULL;
    slurp->runs.num = 0;
    slurp->runs.size = 0;
    if (skipped)
	*skipped = slurp->skipped;
    ly->tags = slurp->tags;	/* the layout takes the headings and index terms */
    slurp->tags = NULL;
    FinalizeWordSlurper(slurp);
    if (stat != NULL) {
	ReopenNotes(&stat->reopen);
	SimpleLayoutTextFinal(stat, ly);
    }
    return ly;
}

/* ---- drawing ---- */

struct drawstate {
    double r, g, b;
};

static void SetRunColor(struct printdev *d, struct drawstate *st, struct textps_stylerun *srun)
{
    double r = srun->hascolor ? srun->cr : 0.0;
    double g = srun->hascolor ? srun->cg : 0.0;
    double b = srun->hascolor ? srun->cb : 0.0;

    if (st->r == r && st->g == g && st->b == b)
	return;
    printdev_SetRGB(d, r, g, b);
    st->r = r;
    st->g = g;
    st->b = b;
}

/* a horizontal rule across [x0, x1] centred at y */
static void DrawRule(struct printdev *d, double x0, double x1, double y, double thick)
{
    if (thick <= 0.0)
	thick = 0.5;
    printdev_Rect(d, x0, y - thick / 2.0, x1 - x0, thick);
    printdev_Fill(d);
}

/* a dashed gray box with the message in italic, standing in for an
   inset that cannot be printed. (x, y) is the box's left edge and the
   baseline; the box is w wide (vw of it shown, the rest is past the
   margin), h tall, above of it over the baseline. The message is made
   smaller to fit the box, down to 6 points, and clipped past that. */
static void DrawPlaceholder(struct printdev *d, double x, double y, double w, double vw, double h, double above, int size, char *msg, long len)
{
    struct printfont *f = FontFor("andy", printfont_ITALIC);
    double top = y + above, bottom = top - h;
    double fs = (double) size, tw, ty;
    long units = 0, ix;

    for (ix = 0; ix < len; ix++)
	units += f->widths[(unsigned char) msg[ix]];
    tw = (double) units * fs / 1000.0;
    if (tw > w - 8.0 && units > 0)
	fs = (w - 8.0) * 1000.0 / (double) units;
    if (fs > h / 1.1667)
	fs = h / 1.1667;
    if (fs < 6.0)
	fs = 6.0;
    /* the message centred top to bottom (cap height about 0.7 em); in a
       box one line tall, that is on the line's baseline */
    ty = bottom + (h - 0.7 * fs) / 2.0;
    if (h - fs * 1.1667 < 1.0)
	ty = y;

    printdev_Save(d);
    printdev_ClipRect(d, x, bottom, vw, h);
    printdev_SetRGB(d, 0.6, 0.6, 0.6);
    printdev_SetLineWidth(d, 0.75);
    printdev_SetDash(d, 3.0, 2.0);
    printdev_Rect(d, x + 0.5, bottom + 0.5, w - 1.0, h - 1.0);
    printdev_Stroke(d);
    printdev_SetDash(d, 0.0, 0.0);
    printdev_ClipRect(d, x + 1.0, bottom + 1.0, vw - 2.0, h - 2.0);
    printdev_SetRGB(d, 0.35, 0.35, 0.35);
    printdev_SetFont(d, f, fs);
    printdev_ShowText(d, x + 4.0, ty, msg, len);
    printdev_Restore(d);
}

/* Draws an inset that prints itself. (x, y) is the word's left edge and
   the baseline; ytop and lineh give the line's box, all in points. The
   view gets its whole logical size and the part to show as the visrect;
   the clip trims a view that ignores the visrect, and the part cut off
   at the right margin is simply outside the clip. Nothing is scaled. */
/* Placeholders a child view drew inside itself (a table cell, say) are
   reported by the child as its "printinsetsskipped" property, which it
   resets on every PrintDevRect call. A view drawn in several page slices
   reports its whole count each time, so the last report per view is kept
   and the document total adds one entry per distinct view. */
struct childskip { struct view *v; long n; };
static struct childskip *childskips = NULL;
static long nchildskips = 0, maxchildskips = 0;

static void NoteChildSkips(struct view *v)
{
    static struct atom *A = NULL;
    long n, i;

    if (A == NULL)
	A = atom_Intern("printinsetsskipped");
    n = view_GetPrintOption(v, A);
    for (i = 0; i < nchildskips; i++)
	if (childskips[i].v == v) {
	    childskips[i].n = n;
	    return;
	}
    if (n == 0)
	return;
    if (nchildskips >= maxchildskips) {
	maxchildskips = maxchildskips ? 2 * maxchildskips : 16;
	childskips = (struct childskip *) realloc(childskips, maxchildskips * sizeof(*childskips));
    }
    childskips[nchildskips].v = v;
    childskips[nchildskips++].n = n;
}

static void DrawViewWord(struct printdev *d, struct textps_word *w, double x, double y, double ytop, double lineh)
{
    double logw = ToPS(w->deswidth), logh = ToPS(w->vheight), cutw = ToPS(w->width);
    struct rectangle vis;

    if (w->v == NULL || logw < 1.0 || logh < 1.0 || cutw <= 0.0)
	return;
    printdev_Save(d);
    if (w->viewskip > 0)
	printdev_ClipRect(d, x, ytop - lineh, cutw, lineh);
    printdev_Translate(d, x, y - (logh - ToPS(w->voff)) + ToPS(w->viewskip));
    printdev_ClipRect(d, 0.0, 0.0, cutw, logh);
    vis.left = 0;
    vis.top = (long) (logh - ToPS(w->viewskip) + 0.5);
    vis.width = (long) (cutw + 0.5);
    vis.height = (long) (ToPS(w->visheight) + 0.5);
    view_PrintDevRect(w->v, d, (long) (logw + 0.5), (long) (logh + 0.5), &vis);
    NoteChildSkips(w->v);
    printdev_Restore(d);
}

/* Draws the lines of one column, starting at line startline; returns
   the index of the first line after it. */
/* What changes as a document is printed page by page: the number of the
   next page, and the strings of the running header and footer (index 0
   and 1; left, centre and right). */
struct textps_pagestate {
    long nextpagenum;
    char *strings[2][3];
    int titlepages;			/* leading pages that carry no number and are not counted */
    boolean defaultfooter;		/* the footer is the default "- N -" */
    struct textps_locatag *nexttag;	/* the next heading not yet passed */
    char *chapter, *section;		/* the headings in force: $chapter and $section */
};

/* Takes in the headings of every line before line lx. The chapter is the
   top-level heading; a new one clears the section. */
static void AdvanceHeadings(struct textps_pagestate *ps, long lx)
{
    struct textps_locatag *t;

    while ((t = ps->nexttag) != NULL && (t->linenum == locatag_Undef || t->linenum < lx)) {
	if (t->type == locatag_Content && t->linenum != locatag_Undef) {
	    if (t->rank == 1) {
		free(ps->chapter);
		ps->chapter = NewString(t->name);
		free(ps->section);
		ps->section = NULL;
	    }
	    else if (t->rank == 2) {
		free(ps->section);
		ps->section = NewString(t->name);
	    }
	}
	ps->nexttag = t->next;
    }
}

/* A page break with a number, or a header or footer, met while a column
   is printed. */
static void HandleSpecWord(struct textps_pagestate *ps, struct textps_word *w)
{
    int part, haspage, which;
    char *str;

    switch (w->inset.type) {
	case textview_NewPage:
	    if (w->inset.u.NewPage.haspagenum)
		ps->nextpagenum = w->inset.u.NewPage.pagenum;
	    break;
	case textview_Header:
	    if (w->inset.u.Header.func == NULL)
		break;
	    which = w->inset.u.Header.isfooter ? 1 : 0;
	    for (part = 0; part < 3; part++) {
		/* a part left empty keeps what was there; "$blank" clears it */
		str = (*w->inset.u.Header.func)(w->inset.u.Header.rock, part, &haspage);
		if (str != NULL) {
		    free(ps->strings[which][part]);
		    ps->strings[which][part] = str;
		}
	    }
	    break;
	default:
	    break;
    }
}

/* Draws the three parts of the running header (which 0) or footer
   (which 1): 10 pt Times, baselines 36 pt from the page edge, left part
   at the left margin, centre part centred on the page, right part ending
   at the right margin. */
static void DrawHeaderFooter(struct printdev *d, struct textps_pagestate *ps, int which, long width, long height, long pagenum)
{
    struct printfont *f = FontFor("andy", printfont_PLAIN);
    double y = which ? 36.0 : (double) height - 36.0;
    double left = textps_DefaultMargin, right = (double) width - textps_DefaultMargin;
    char num[24];
    int part;
    boolean any = FALSE;

    for (part = 0; part < 3; part++)
	if (ps->strings[which][part] != NULL && ps->strings[which][part][0] != '\0')
	    any = TRUE;
    if (!any)
	return;
    snprintf(num, sizeof(num), "%ld", pagenum);
    printdev_Save(d);
    printdev_ClipRect(d, left, y - 6.0, right - left, 20.0);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_SetFont(d, f, 10.0);
    for (part = 0; part < 3; part++) {
	char *str = ps->strings[which][part], *buf, *q;
	size_t n, cap;
	double w, x;

	if (str == NULL || str[0] == '\0')
	    continue;
	cap = strlen(str) * (strlen(num) + (ps->chapter ? strlen(ps->chapter) : 0) + (ps->section ? strlen(ps->section) : 0)) + 1;
	buf = (char *) malloc(cap);
	if (buf == NULL)
	    continue;
	q = buf;
	for (n = 0; str[n] != '\0'; n++) {
	    unsigned char c = (unsigned char) str[n];

	    if (c == (unsigned char) textview_PAGENUMCHAR) {
		strcpy(q, num);
		q += strlen(num);
	    }
	    else if (c == (unsigned char) textview_CHAPTERCHAR || c == (unsigned char) textview_SECTIONCHAR) {
		unsigned char *hp = (unsigned char *) (c == (unsigned char) textview_CHAPTERCHAR ? ps->chapter : ps->section);

		for (; hp != NULL && *hp != '\0'; hp++)
		    if (*hp >= 32 && *hp != 127)
			*q++ = (char) *hp;
	    }
	    else if (c >= 32 && c != 127)
		*q++ = (char) c;
	}
	*q = '\0';
	w = printfont_StringWidth(f, buf, (long) (q - buf), 10.0);
	if (part == 0)
	    x = left;
	else if (part == 1)
	    x = ((double) width - w) / 2.0;
	else
	    x = right - w;
	if (q > buf)
	    printdev_ShowText(d, x, y, buf, (long) (q - buf));
	free(buf);
    }
    printdev_Restore(d);
}

static long PrintColumn(struct printdev *d, long startline, struct textps_layout *ly, long colnum, struct textps_layout_column *col, struct textps_pagestate *ps)
{
    long lx, wx;
    long tmp, tmp2, miscflags;
    double dtmp, dtmp2, y;
    long start_tBox, end_tBox;
    struct textps_stylerun *srun_tBox;
    long start_tTab, end_tTab;
    struct textps_stylerun *srun_tTab;
    struct printfont *curfont;
    int curfontsize;
    long pageposx, pageposy;
    struct textps_line *tlin;
    struct textps_stylerun *srun;
    struct drawstate st;

    lx = startline;
    pageposx = col->x * RESOLUTION;
    pageposy = col->y * RESOLUTION;
    curfont = NULL;
    curfontsize = NULLINT;
    st.r = st.g = st.b = 0.0;

    while (lx < ly->numlines && ly->lines[lx]->colnum == colnum) {
	tlin = ly->lines[lx];
	start_tBox = NULLINT;
	srun_tBox = NULL;
	start_tTab = NULLINT;
	srun_tTab = NULL;
	end_tBox = end_tTab = 0;

	if (tlin->clipline >= 0) {
	    /* clip the vertical extent of this line */
	    printdev_Save(d);
	    printdev_ClipRect(d, 0.0, ToPS(pageposy - tlin->clipline), (double) col->x + (double) col->w + 1000.0, ToPS(tlin->clipline));
	}

	if (tlin->numwords == lineflag_Footnote) {
	    /* the rule above the notes: 72 pt long, just above the bottom of the gap line */
	    double ry = ToPS(pageposy - tlin->lineheight) + 1.0;

	    printdev_SetRGB(d, 0.0, 0.0, 0.0);
	    st.r = st.g = st.b = 0.0;
	    DrawRule(d, ToPS(pageposx), ToPS(pageposx) + 72.0, ry, 1.0);
	}

	for (wx = 0; wx < tlin->numwords; wx++) {
	    srun = &ly->runs.r[tlin->words[wx].run];
	    y = ToPS(pageposy - (tlin->baseline + srun->baselineoffset));
	    miscflags = srun->miscflags;
	    SetRunColor(d, &st, srun);

	    if (tlin->words[wx].start < 0) {
		if (tlin->words[wx].start == wordflag_Tab)
		    miscflags = 0;	/* underlines break at tabs */
		else if (tlin->words[wx].start == wordflag_Spec && ps != NULL)
		    HandleSpecWord(ps, &tlin->words[wx]);
		else if (tlin->words[wx].start == wordflag_View) {
		    DrawViewWord(d, &tlin->words[wx], ToPS(pageposx + tlin->words[wx].xpos), y, ToPS(pageposy), ToPS(tlin->lineheight));
		    miscflags = 0;	/* no such thing as an underlined inset */
		    curfont = NULL;	/* the view may have set its own font */
		}
	    }
	    else if (tlin->words[wx].placeholder) {
		DrawPlaceholder(d, ToPS(pageposx + tlin->words[wx].xpos), y, ToPS(tlin->words[wx].deswidth), ToPS(tlin->words[wx].width), ToPS(tlin->words[wx].vheight), ToPS(tlin->words[wx].voff), srun->fontsize, tlin->letters + tlin->words[wx].start, tlin->words[wx].len);
		miscflags = 0;
		curfont = NULL;	/* the box used its own font */
	    }
	    else if (tlin->words[wx].len != 0) {
		if (srun->font != curfont || srun->fontsize != curfontsize) {
		    curfont = srun->font;
		    curfontsize = srun->fontsize;
		    printdev_SetFont(d, curfont, (double) curfontsize);
		}
		printdev_ShowText(d, ToPS(pageposx + tlin->words[wx].xpos), y, tlin->letters + tlin->words[wx].start, tlin->words[wx].len);
	    }

	    if (miscflags & style_Underline) {
		tmp2 = tlin->words[wx].xpos;
		tmp = (wx + 1 == tlin->numwords) ? tlin->words[wx].xpos + tlin->words[wx].width : tlin->words[wx + 1].xpos;
		if (tmp2 != tmp) {
		    dtmp = srun->font->underlinepos;
		    DrawRule(d, ToPS(pageposx + tmp2), ToPS(pageposx + tmp), y + AFMToPS(dtmp, srun->fontsize), AFMToPS(srun->font->underlinethick, srun->fontsize));
		}
	    }
	    if (miscflags & style_OverBar) {
		tmp2 = tlin->words[wx].xpos;
		tmp = (wx + 1 == tlin->numwords) ? tlin->words[wx].xpos + tlin->words[wx].width : tlin->words[wx + 1].xpos;
		if (tmp2 != tmp) {
		    if (srun->font->ascender == 0)
			dtmp = 1000.0 - srun->font->underlinethick;
		    else
			dtmp = srun->font->ascender + srun->font->underlinethick;
		    DrawRule(d, ToPS(pageposx + tmp2), ToPS(pageposx + tmp), y + AFMToPS(dtmp, srun->fontsize), AFMToPS(srun->font->underlinethick, srun->fontsize));
		}
	    }
	    if (miscflags & style_StrikeThrough) {
		tmp2 = tlin->words[wx].xpos;
		tmp = (wx + 1 == tlin->numwords) ? tlin->words[wx].xpos + tlin->words[wx].width : tlin->words[wx + 1].xpos;
		if (tmp2 != tmp) {
		    dtmp = srun->font->xheight / 2.0;
		    if (dtmp == 0.0)
			dtmp = 500.0;
		    DrawRule(d, ToPS(pageposx + tmp2), ToPS(pageposx + tmp), y + AFMToPS(dtmp, srun->fontsize), AFMToPS(srun->font->underlinethick, srun->fontsize));
		}
	    }

	    /* tab leaders: a run of tabs in one style gets its tabfill string repeated */
	    if (tlin->words[wx].start == wordflag_Tab) {
		if (start_tTab == NULLINT) {
		    start_tTab = tlin->words[wx].xpos;
		    srun_tTab = srun;
		    end_tTab = tlin->words[wx].xpos;
		}
		else
		    end_tTab = tlin->words[wx].xpos;
	    }
	    if ((start_tTab != NULLINT)
		&& ((wx + 1 == tlin->numwords)
		    || (tlin->words[wx + 1].start != wordflag_Tab)
		    || (srun != &ly->runs.r[tlin->words[wx + 1].run]))) {
		tmp = (wx + 1 == tlin->numwords) ? end_tTab : tlin->words[wx + 1].xpos;
		tmp2 = start_tTab;
		start_tTab = NULLINT;
		if (srun_tTab->tabfillwidth && (tmp2 != tmp)) {
		    long reppos;
		    short tabfilllen = strlen(srun_tTab->tabfill);

		    if (srun_tTab->font != curfont || srun_tTab->fontsize != curfontsize) {
			curfont = srun_tTab->font;
			curfontsize = srun_tTab->fontsize;
			printdev_SetFont(d, curfont, (double) curfontsize);
		    }
		    SetRunColor(d, &st, srun_tTab);
		    y = ToPS(pageposy - (tlin->baseline + srun_tTab->baselineoffset));
		    /* the fill sits on a grid of its own width from the line's
		       left edge, as typesetters do, so the leaders of
		       different lines line up */
		    reppos = ((tmp2 + srun_tTab->tabfillwidth - 1) / srun_tTab->tabfillwidth) * srun_tTab->tabfillwidth;
		    for (; reppos + srun_tTab->tabfillwidth <= tmp; reppos += srun_tTab->tabfillwidth)
			printdev_ShowText(d, ToPS(pageposx + reppos), y, srun_tTab->tabfill, tabfilllen);
		}
	    }

	    /* dotted box around a run */
	    if (miscflags & style_DottedBox) {
		if (start_tBox == NULLINT) {
		    start_tBox = tlin->words[wx].xpos;
		    srun_tBox = srun;
		}
		end_tBox = tlin->words[wx].xpos + tlin->words[wx].width;
	    }
	    if ((start_tBox != NULLINT)
		&& ((wx + 1 == tlin->numwords)
		    || (srun != &ly->runs.r[tlin->words[wx + 1].run]))) {
		tmp = (wx + 1 == tlin->numwords) ? end_tBox : tlin->words[wx + 1].xpos;
		tmp2 = start_tBox;
		start_tBox = NULLINT;
		if (tmp2 != tmp) {
		    double x0 = ToPS(pageposx + tmp2), x1 = ToPS(pageposx + tmp);
		    double yb, yt;

		    if (srun_tBox->font->ascender == 0)
			dtmp = 1000.0 - srun_tBox->font->underlinethick;
		    else
			dtmp = srun_tBox->font->ascender + srun_tBox->font->underlinethick;
		    dtmp2 = srun_tBox->font->underlinepos;
		    y = ToPS(pageposy - (tlin->baseline + srun_tBox->baselineoffset));
		    yb = y + AFMToPS(dtmp2, srun_tBox->fontsize);
		    yt = y + AFMToPS(dtmp, srun_tBox->fontsize);
		    SetRunColor(d, &st, srun_tBox);
		    printdev_Save(d);
		    printdev_SetLineWidth(d, AFMToPS(srun_tBox->font->underlinethick, srun_tBox->fontsize));
		    printdev_SetDash(d, 1.0, 2.0);
		    printdev_MoveTo(d, x0, yb);
		    printdev_LineTo(d, x1, yb);
		    printdev_LineTo(d, x1, yt);
		    printdev_LineTo(d, x0, yt);
		    printdev_ClosePath(d);
		    printdev_Stroke(d);
		    printdev_Restore(d);
		}
	    }
	}
	if (tlin->clipline >= 0) {
	    printdev_Restore(d);
	    /* put the colour back to a known value */
	    st.r = st.g = st.b = 0.0;
	    printdev_SetRGB(d, 0.0, 0.0, 0.0);
	}

	pageposy -= tlin->lineheight;
	lx++;
    }
    return lx;
}

/* ---- the textview methods ---- */


/* ---- contents and index ---- */

/* The page each heading and index term is printed on, as its page number
   is printed: the pages are counted as the page loop does, a page ending
   where a column asks for a new page, a numbered page break fixing the
   number of the page after it. Also finds the end of a title page: a page
   break before the first heading. *titlepages gets the number of pages
   up to and including the page that holds that break, or 0. The first
   `skip` pages are left out of the numbering. */
static void AssignPageNumbers(struct textps_layout *ly, struct textps_layout_history *history, long *titlepages, long skip)
{
    struct textps_locatag *tag = ly->tags, *firstc = NULL;
    long lx = 0, colnum = 0, pagenum, nextnum = 1, pages = 0, wx;
    long firstbpline = (-1), bppage = 0;

    *titlepages = 0;
    for (tag = ly->tags; tag != NULL; tag = tag->next)
	if (tag->type == locatag_Content && tag->linenum != locatag_Undef) {
	    firstc = tag;
	    break;
	}
    tag = ly->tags;
    while (lx < ly->numlines && colnum < history->numcols) {
	pagenum = nextnum;
	if (pages >= skip)		/* the first `skip` pages (a title page) are not counted */
	    nextnum = pagenum + 1;
	pages++;
	while (lx < ly->numlines && colnum < history->numcols) {
	    while (lx < ly->numlines && ly->lines[lx]->colnum == colnum) {
		struct textps_line *tlin = ly->lines[lx];

		for (wx = 0; wx < tlin->numwords; wx++)
		    if (tlin->words[wx].start == wordflag_Spec && tlin->words[wx].inset.type == textview_NewPage) {
			if (firstbpline < 0) {
			    firstbpline = lx;
			    bppage = pages;
			}
			if (tlin->words[wx].inset.u.NewPage.haspagenum)
			    nextnum = tlin->words[wx].inset.u.NewPage.pagenum;
		    }
		lx++;
	    }
	    while (tag != NULL && (tag->linenum == locatag_Undef || tag->linenum < lx)) {
		tag->pagenum = (tag->linenum == locatag_Undef) ? locatag_Undef : pagenum;
		tag = tag->next;
	    }
	    colnum++;
	    if (colnum < history->numcols && (history->cols[colnum]->coltags & textview_coltag_NewPage))
		break;
	}
    }
    if (firstc != NULL && firstbpline >= 0 && firstbpline < firstc->linenum)
	*titlepages = bppage;
}

/* The styles of the contents and index pages. */
static struct style *MakeStyle(char *name, long size, int bold, long leftpt, long righttab)
{
    struct style *sty = style_New();

    style_SetName(sty, name);
    if (size > 0)
	style_SetFontSize(sty, style_ConstantFontSize, size);
    if (bold)
	style_AddNewFontFace(sty, fontdesc_Bold);
    style_SetJustification(sty, style_LeftJustified);
    if (leftpt > 0)
	style_SetNewLeftMargin(sty, style_LeftEdge, leftpt, style_Points);
    if (righttab > 0) {
	/* the page number ends on a right tab at the right margin, with a
	   dotted leader running up to it */
	style_AddTabChange(sty, style_AllClear, 0, style_Points);
	style_AddTabChange(sty, style_RightAligned, righttab, style_Points);
	style_AddAttribute(sty, "tabfill", ". ");
    }
    return sty;
}

/* Appends str to t, in sty when given. */
static void AppendStyled(struct text *t, char *str, struct style *sty)
{
    long pos = text_GetLength(t), len = strlen(str);
    struct environment *env;

    text_InsertCharacters(t, pos, str, len);
    if (sty != NULL && len > 0) {
	env = text_AlwaysAddStyle(t, pos, len, sty);
	if (env != NULL)
	    environment_SetStyle(env, FALSE, FALSE);
    }
}

/* The table of contents: "Contents", then a line for each heading, indented
   by its rank, with its number when numbering, a tab and its page, which
   ends at the right margin (linewidth points from the left one).
   Returns NULL when there are no headings. */
static struct text *BuildContentsText(struct textps_locatag *tags, boolean enumerate, long linewidth)
{
    static struct style *headstyle = NULL, *entrystyle[6];
    static long stylewidth = 0;
    struct textps_locatag *t;
    struct text *res;
    char buf[300];
    int n = 0, r;

    if (headstyle == NULL || stylewidth != linewidth) {
	stylewidth = linewidth;
	headstyle = MakeStyle("contentshead", 14, 1, 0, 0);
	for (r = 0; r < 6; r++)
	    entrystyle[r] = MakeStyle("contentsentry", 12, 0, 14 * r, linewidth - 14 * r);	/* tabs count from the indent */
    }
    for (t = tags; t != NULL; t = t->next)
	if (t->type == locatag_Content && t->pagenum != locatag_Undef)
	    n++;
    if (n == 0)
	return NULL;
    res = text_New();
    AppendStyled(res, "Contents\n", headstyle);
    AppendStyled(res, "\n", NULL);
    for (t = tags; t != NULL; t = t->next) {
	if (t->type != locatag_Content || t->pagenum == locatag_Undef)
	    continue;
	r = t->rank - 1;
	if (r < 0)
	    r = 0;
	if (r > 5)
	    r = 5;
	if (enumerate && t->numstr != NULL)
	    snprintf(buf, sizeof(buf), "%s  %s\t%ld\n", t->numstr, t->name, t->pagenum);
	else
	    snprintf(buf, sizeof(buf), "%s\t%ld\n", t->name, t->pagenum);
	AppendStyled(res, buf, entrystyle[r]);
    }
    return res;
}

struct indexent {
    struct textps_locatag *tag;
    char *term, *subterm;
};

static int IndexEntCompare(const void *p1, const void *p2)
{
    const struct indexent *a = (const struct indexent *) p1, *b = (const struct indexent *) p2;
    int res = strcasecmp(a->term, b->term);

    if (res != 0)
	return res;
    if (a->subterm == NULL && b->subterm != NULL)
	return -1;
    if (a->subterm != NULL && b->subterm == NULL)
	return 1;
    if (a->subterm != NULL) {
	res = strcasecmp(a->subterm, b->subterm);
	if (res != 0)
	    return res;
    }
    if (a->tag->pagenum != b->tag->pagenum)
	return (a->tag->pagenum < b->tag->pagenum) ? -1 : 1;
    return 0;
}

/* The index: "Index", a "- A -" head for each initial letter, one line
   for each term with its pages, "term, 3, 5-7" (consecutive pages merged,
   a page once), subterms (written term++subterm) indented under a line
   for the term. Returns NULL when there are no index terms. */
static struct text *BuildIndexText(struct textps_locatag *tags)
{
    static struct style *headstyle = NULL, *bodystyle = NULL, *letterstyle = NULL, *substyle = NULL;
    struct textps_locatag *t;
    struct indexent *ents;
    struct text *res;
    int n = 0, i, j, k, kk, cap = 8;
    char curchar = 0, thischar, *curterm = NULL, buf[300], *cx;

    ents = (struct indexent *) malloc(sizeof(struct indexent) * cap);
    for (t = tags; t != NULL; t = t->next) {
	char *term, *subterm = NULL;

	if (t->type != locatag_Index || t->pagenum == locatag_Undef)
	    continue;
	if (n >= cap) {
	    cap *= 2;
	    ents = (struct indexent *) realloc(ents, sizeof(struct indexent) * cap);
	}
	cx = strstr(t->name, "++");
	if (cx == NULL)
	    term = NewString(t->name);
	else {
	    term = (char *) malloc(cx - t->name + 1);
	    memcpy(term, t->name, cx - t->name);
	    term[cx - t->name] = '\0';
	    subterm = NewString(cx + 2);
	}
	if (islower((unsigned char) *term))
	    *term = toupper((unsigned char) *term);
	ents[n].tag = t;
	ents[n].term = term;
	ents[n].subterm = subterm;
	n++;
    }
    if (n == 0) {
	free(ents);
	return NULL;
    }
    qsort(ents, n, sizeof(struct indexent), IndexEntCompare);
    if (headstyle == NULL) {
	headstyle = MakeStyle("indexhead", 14, 1, 0, 0);
	bodystyle = MakeStyle("indexbody", 10, 0, 0, 0);
	letterstyle = MakeStyle("indexletter", 11, 1, 0, 0);
	substyle = MakeStyle("indexsub", 10, 0, 18, 0);
    }
    res = text_New();
    AppendStyled(res, "Index\n", headstyle);
    for (i = 0; i < n;) {
	thischar = ents[i].term[0];
	if (!isupper((unsigned char) thischar))
	    thischar = 0;
	if (thischar != curchar) {
	    curchar = thischar;
	    if (curchar) {
		snprintf(buf, sizeof(buf), "\n- %c -\n", curchar);
		AppendStyled(res, buf, letterstyle);
	    }
	}
	if (curterm == NULL || strcasecmp(ents[i].term, curterm) != 0) {
	    curterm = ents[i].term;
	    if (ents[i].subterm != NULL) {
		/* a term that has only subterms gets a line of its own, no pages */
		snprintf(buf, sizeof(buf), "%s\n", curterm);
		AppendStyled(res, buf, bodystyle);
	    }
	}
	for (j = i + 1; j < n; j++)
	    if (strcasecmp(ents[i].term, ents[j].term) != 0
		|| (ents[i].subterm == NULL) != (ents[j].subterm == NULL)
		|| (ents[i].subterm != NULL && strcasecmp(ents[i].subterm, ents[j].subterm) != 0))
		break;
	buf[0] = '\0';
	snprintf(buf, sizeof(buf), "%s", ents[i].subterm != NULL ? ents[i].subterm : ents[i].term);
	for (k = i; k < j;) {
	    long beg = ents[k].tag->pagenum, end = beg;
	    char piece[48];

	    kk = k;
	    while (kk < j && ents[kk].tag->pagenum <= end + 1) {
		end = ents[kk].tag->pagenum;
		kk++;
	    }
	    if (beg == end)
		snprintf(piece, sizeof(piece), ", %ld", beg);
	    else
		snprintf(piece, sizeof(piece), ", %ld-%ld", beg, end);
	    if (strlen(buf) + strlen(piece) + 2 < sizeof(buf))
		strcat(buf, piece);
	    k = kk;
	}
	strcat(buf, "\n");
	AppendStyled(res, buf, ents[i].subterm != NULL ? substyle : bodystyle);
	i = j;
    }
    for (i = 0; i < n; i++) {
	free(ents[i].term);
	free(ents[i].subterm);
    }
    free(ents);
    return res;
}

/* ---- the document ---- */

/* the column plan and history of a document's pages */
static struct textps_layout_history *DocHistory(long width, long height, struct textps_layout_plan **planp)
{
    struct textps_layout_history *history;
    long margin = textps_DefaultMargin;

    if (width < 4 * margin || height < 4 * margin)
	margin = 0;
    *planp = CreateColumnPlan(margin, height - margin, width - 2 * margin, height - 2 * margin, 1);
    history = History_New(width, height);
    History_PushNewPlan(history, *planp);
    return history;
}

struct textps_pageloop {
    long lx, colnum;
};

/* Prints up to maxpages pages (all of them when maxpages is negative) of a
   layout from where pl left off. The header is drawn before the page's
   columns and the footer after them. */
static void PrintPages(struct printdev *d, struct textps_layout *ly, struct textps_layout_history *history, struct textps_pagestate *ps, long width, long height, struct textps_pageloop *pl, long maxpages)
{
    long done = 0, pagenum;

    while (pl->lx < ly->numlines && pl->colnum < history->numcols && (maxpages < 0 || done < maxpages)) {
	boolean title = (ps->titlepages > 0);

	pagenum = ps->nextpagenum;
	if (title)
	    ps->titlepages--;		/* a leading title page is not counted */
	else
	    ps->nextpagenum = pagenum + 1;	/* a break with a number may change it below */
	print_NewPage(pagenum);
	AdvanceHeadings(ps, pl->lx);
	DrawHeaderFooter(d, ps, 0, width, height, pagenum);
	while (pl->lx < ly->numlines && pl->colnum < history->numcols) {
	    pl->lx = PrintColumn(d, pl->lx, ly, pl->colnum, history->cols[pl->colnum], ps);
	    pl->colnum++;
	    if (pl->colnum < history->numcols && (history->cols[pl->colnum]->coltags & textview_coltag_NewPage))
		break;
	}
	AdvanceHeadings(ps, pl->lx);
	if (!(title && ps->defaultfooter))	/* and carries no default page number */
	    DrawHeaderFooter(d, ps, 1, width, height, pagenum);
	done++;
    }
}

/* Lays out and prints a built text (the contents or the index) as pages
   of its own. With cont NULL they carry no running header or footer and no
   page number (the contents); otherwise they carry on the document's. */
static void PrintBuiltText(struct printdev *d, struct text *t, long width, long height, struct textps_pagestate *cont)
{
    struct textview *tv = (struct textview *) class_NewObject("textview");
    struct textps_layout_plan *plan;
    struct textps_layout_history *history;
    struct textps_layout *ly;
    struct textps_pagestate blank, *use = cont;
    struct textps_pageloop pl;

    if (tv == NULL)
	return;
    view_SetDataObject((struct view *) tv, (struct dataobject *) t);
    history = DocHistory(width, height, &plan);
    ly = LayoutText(tv, history, NULL, FALSE);
    if (use == NULL) {
	memset(&blank, 0, sizeof(blank));
	blank.nextpagenum = 1;
	use = &blank;
    }
    pl.lx = 0;
    pl.colnum = 0;
    PrintPages(d, ly, history, use, width, height, &pl, -1);
    Layout_Free(ly);
    History_Free(history);
    Plan_Free(plan);
    textview_Destroy(tv);
}

static struct atom *A_skipped = NULL;

void textview__PrintDevDoc(struct textview *self, struct printdev *d, long width, long height)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;
    struct dataobject *dobj;
    long skipped = 0, titlepages = 0;
    struct textps_pagestate ps;
    struct textps_pageloop pl;
    struct text *contentstext = NULL, *indextext = NULL;

    if (A_skipped == NULL)
	A_skipped = atom_Intern("printinsetsskipped");
    dobj = view_GetDataObject((struct view *) self);
    if (dobj == NULL)
	return;
    dataobject_Put(dobj, A_skipped, atom_Intern("printoption"), 0L);
    nchildskips = 0;

    history = DocHistory(width, height, &layoutplan);
    ly = LayoutText(self, history, &skipped, TRUE);

    memset(&ps, 0, sizeof(ps));
    ps.nextpagenum = 1;
    ps.nexttag = ly->tags;
    /* Without a footer of its own a document gets "- N -" at the foot of
       every page. A document that has a footer object anywhere gets no
       default at all, so a title page before the object stays clean. */
    {
	boolean anyfooter = FALSE;
	long ix, wx;

	for (ix = 0; ix < ly->numlines && !anyfooter; ix++)
	    for (wx = 0; wx < ly->lines[ix]->numwords; wx++) {
		struct textps_word *w = &ly->lines[ix]->words[wx];

		if (w->start == wordflag_Spec && w->inset.type == textview_Header && w->inset.u.Header.isfooter)
		    anyfooter = TRUE;
	    }
	if (!anyfooter) {
	    char dflt[8];

	    snprintf(dflt, sizeof(dflt), "- %c -", textview_PAGENUMCHAR);
	    ps.strings[1][1] = NewString(dflt);
	    ps.defaultfooter = TRUE;
	}
    }

    /* the pages of the headings and index terms, then the two built texts */
    AssignPageNumbers(ly, history, &titlepages, 0);
    if (BoolOption(dobj, "docontents", "PrintContents", FALSE)) {
	long linew = (width < 4 * textps_DefaultMargin || height < 4 * textps_DefaultMargin) ? width : width - 2 * textps_DefaultMargin;

	contentstext = BuildContentsText(ly->tags, EnumerateOption(self), linew);
	if (contentstext != NULL && titlepages > 0) {
	    /* The title page that the contents follow carries no page number
	       and is not counted: the page after the contents is page 1. */
	    long dummy;

	    AssignPageNumbers(ly, history, &dummy, titlepages);
	    text_Destroy(contentstext);
	    contentstext = BuildContentsText(ly->tags, EnumerateOption(self), linew);
	    ps.titlepages = (int) titlepages;
	}
    }
    if (BoolOption(dobj, "doindex", "PrintIndex", FALSE))
	indextext = BuildIndexText(ly->tags);

    if (ly->numlines <= 0) {
	/* an empty text prints one blank page */
	print_NewPage(print_UsualPageNumbering);
	DrawHeaderFooter(d, &ps, 1, width, height, 1);
    }
    else {
	pl.lx = 0;
	pl.colnum = 0;
	/* a title page, if the text starts with one, comes before the contents */
	PrintPages(d, ly, history, &ps, width, height, &pl, contentstext != NULL ? titlepages : -1);
	if (contentstext != NULL) {
	    PrintBuiltText(d, contentstext, width, height, NULL);
	    PrintPages(d, ly, history, &ps, width, height, &pl, -1);
	}
	if (indextext != NULL) {
	    /* the index is a chapter of its own for the running header */
	    free(ps.chapter);
	    ps.chapter = NewString("Index");
	    free(ps.section);
	    ps.section = NULL;
	    PrintBuiltText(d, indextext, width, height, &ps);
	}
    }
    if (contentstext != NULL)
	text_Destroy(contentstext);
    if (indextext != NULL)
	text_Destroy(indextext);
    {
	int wh, pt;

	for (wh = 0; wh < 2; wh++)
	    for (pt = 0; pt < 3; pt++)
		free(ps.strings[wh][pt]);
	free(ps.chapter);
	free(ps.section);
    }

    {
	long i;

	for (i = 0; i < nchildskips; i++)
	    skipped += childskips[i].n;
	nchildskips = 0;
    }
    dataobject_Put(dobj, A_skipped, atom_Intern("printoption"), skipped);
    if (skipped > 0)
	fprintf(stderr, "print: %ld inset%s could not be printed\n", skipped, skipped == 1 ? "" : "s");

    Layout_Free(ly);
    History_Free(history);
    Plan_Free(layoutplan);
}

/* The blank the screen leaves at each side of a text in a scroll view
   (its application layer); none when that would leave no room. */
static long SideBorder(struct textview *self, long width)
{
    long bx = self->hasApplicationLayer ? self->bx : 0;

    if (bx < 0 || width - 2 * bx < 1)
	bx = 0;
    return bx;
}

void textview__PrintDevRect(struct textview *self, struct printdev *d, long width, long height, struct rectangle *visrect)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;

    long bx = SideBorder(self, width);

    if (view_GetDataObject((struct view *) self) == NULL)
	return;
    width -= 2 * bx;
    /* a line that exactly fills the rectangle does not "fit" by the
       column rule, so the plan is a point taller than the rectangle; the
       caller's clip trims it */
    layoutplan = CreateColumnPlan(bx, height, width, height + 1, 0);
    history = History_New(width, height + 1);
    History_PushNewPlan(history, layoutplan);

    ly = LayoutText(self, history, NULL, FALSE);
    if (history->numcols > 0)
	PrintColumn(d, 0, ly, 0, history->cols[0], NULL);

    Layout_Free(ly);
    History_Free(history);
    Plan_Free(layoutplan);
}

void *textview__GetDevPrintInterface(struct textview *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

/* An offer at least this wide (points) asks for the text's natural
   width, as the screen's textview_LineRedraw at its UNLIMITED width
   does (lsetv.c's shrink-to-fit leaves use both). */
#define NATURAL_PRINT_PROBE 100000

/* The size the text needs when laid out at the given width. Offered a
   natural-width probe, the width is that of its widest line, words
   only, plus the side borders. */
void textview__DesiredPrintSize(struct textview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;
    long total = 0, bx, widest = 0;
    int lx, wx;

    *dw = width;
    *dh = 0;
    if (view_GetDataObject((struct view *) self) == NULL || width <= 0)
	return;
    bx = SideBorder(self, width);
    width -= 2 * bx;
    layoutplan = CreateColumnPlan(0, 100000, width, 100000, 0);
    history = History_New(width, 100000);
    History_PushNewPlan(history, layoutplan);
    ly = LayoutText(self, history, NULL, FALSE);
    for (lx = 0; lx < ly->numlines; lx++) {
	struct textps_line *ln = ly->lines[lx];
	long x0 = 0, x1 = 0;
	int any = 0;

	total += ln->lineheight;
	for (wx = 0; wx < ln->numwords; wx++) {
	    struct textps_word *wd = &(ln->words[wx]);

	    if (wd->width <= 0)
		continue;
	    if (!any || wd->xpos < x0)
		x0 = wd->xpos;
	    if (!any || wd->xpos + wd->width > x1)
		x1 = wd->xpos + wd->width;
	    any = 1;
	}
	if (any && x1 - x0 > widest)
	    widest = x1 - x0;
    }
    *dh = (total + RESOLUTION - 1) / RESOLUTION;
    /* the least whole width wider than the line: a line of text that
       exactly fills its width does not fit (LayoutOneLine) */
    if (width + 2 * bx >= NATURAL_PRINT_PROBE)
	*dw = widest / RESOLUTION + 1 + 2 * bx;
    Layout_Free(ly);
    History_Free(history);
    Plan_Free(layoutplan);
}
