/* txtvps.c -- lays out a text object for printing and draws it on a
   printdev. This is a separate formatter from the screen one in
   drawtxtv.c. It lexes the text into words, tracks the style
   environment stack, breaks lines, assigns lines to columns and pages,
   and draws each column.

   Internal units are 1/10 point (RESOLUTION per point); the printdev
   interface takes points. Font metrics come from printfont.

   Insets other than page breaks are not printed; a dashed placeholder
   naming the inset's class takes their place, and the number of them is
   left on the data object as the "printinsetsskipped" property. */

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

static struct textps_slurp *InitWordSlurper(struct textview *txtv)
{
    struct textps_slurp *slurp;
    struct textps_lexstate_text *clex;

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
    slurp->history = NULL;

    slurp->stylestack_num = 0;
    slurp->stylestack[0] = AllocStyle(slurp);
    DefaultStyle(slurp->stylestack[0]);
    slurp->stylestack[0]->usage = textps_style_instack;
    slurp->curstyle = slurp->stylestack[0];

    slurp->lexers_size = 2;
    slurp->lexers = (struct textps_lexstate_text *) malloc(sizeof(struct textps_lexstate_text) * slurp->lexers_size);
    slurp->lexernum = -1;

    if (txtv) {
	clex = AddNewLexer(slurp);
	clex->type = textps_lexer_Text;
	clex->txt = (struct text *) view_GetDataObject((struct view *) txtv);
	clex->txtv = txtv;
	clex->len = text_GetLength(clex->txt);
	InitLexer(slurp, clex);
    }
    return slurp;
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

/* Classifies the inset in the current view environment: returns TRUE if
   it is a page break. Nothing is created for any other kind of inset. */
static boolean InsetIsPageBreak(struct textps_slurp *slurp, struct viewref *vref, struct textview_insetdata *insdat)
{
    struct view *v = NULL;
    struct textview_insetdata *dat;
    struct textview *parview = slurp->lexers[slurp->lexernum].txtv;

    if (vref == NULL)
	return FALSE;
    v = (struct view *) dictionary_LookUp(parview, (char *) vref);
    if (v != NULL && v != (struct view *) textview_UNKNOWNVIEW) {
	dat = (struct textview_insetdata *) view_GetDevPrintInterface(v, "text");
	if (dat != NULL && dat->type == textview_NewPage) {
	    *insdat = *dat;
	    return TRUE;
	}
	return FALSE;
    }
    if (vref->viewType != NULL && strcmp(vref->viewType, "bpv") == 0) {
	insdat->type = textview_NewPage;
	insdat->u.NewPage = NULL;
	return TRUE;
    }
    return FALSE;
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
			ex = environment_GetChild(slurp->curstyle->env, clex->pos);
		    }
		}
		LexerGetNext(slurp, clex, clex->pos);
	    }
	    else
		clex->nextenvpos = clex->len + 2;
	}

	thisword = slurp->numwords;
	wordpt = &slurp->tmpwords[thisword];
	wordpt->placeholder = 0;
	wordpt->inset.type = textview_Header;
	wordpt->inset.u.NewPage = NULL;
	hidden = FALSE;
	breakable = 0;

	if (slurp->curstyle->lexlevel == slurp->lexernum
	    && slurp->curstyle->pushtype == textps_pushtype_View) {
	    /* an inset */
	    struct viewref *vref = NULL;
	    struct textview_insetdata insdat;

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
	    else if (InsetIsPageBreak(slurp, vref, &insdat)) {
		wordpt->start = wordflag_Spec;
		wordpt->len = 0;
		wordpt->width = 0;
		wordpt->spaces = 0;
		wordpt->inset = insdat;
		breakable = 4;
	    }
	    else {
		/* cannot be printed here: a placeholder line stands in */
		char msg[300];
		char *name = NULL;
		size_t mlen;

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
		wordpt->width = 0;	/* set to the line width while measuring */
		wordpt->spaces = 0;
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

static struct textps_line *LayoutOneLine(struct textps_slurp *slurp, long columnwidth, int *wordatptr, boolean firstlineinpara, boolean *lastlineinparaptr, int *breakableptr, int *eattowordptr)
{
    int wordat;
    boolean lastlineinpara;
    int ix, jx, lix;
    int tabnum;
    long copyletstart, copyletend;
    struct textps_line *ln;
    struct textps_tmp_word *thiswd;
    int firstwordat, eattoword, lasttabpos;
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
	while (breakable == 0 && widthsofar + unbrokenlength < linewidth) {
	    while (wordat >= slurp->numwords)
		SlurpWord(slurp);
	    thiswd = &(slurp->tmpwords[wordat]);
	    breakable = thiswd->breakable;
	    thiswd->tmppos = widthsofar + unbrokenlength;
	    if (thiswd->start >= 0) {
		if (thiswd->placeholder) {
		    thiswd->width = linewidth;
		    wordwidth = linewidth;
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
		    default:
			wordwidth = 0;
			break;
		}
	    }
	    unbrokenlength += wordwidth;
	    wordat++;
	    if (breakable == 0) {
		/* a placeholder starts a line, so the words before it may break */
		while (wordat >= slurp->numwords)
		    SlurpWord(slurp);
		thiswd = &(slurp->tmpwords[wordat - 1]);	/* SlurpWord may have moved the array */
		if (slurp->tmpwords[wordat].placeholder)
		    breakable = 1;
	    }
	}

	if (widthsofar + unbrokenlength >= linewidth) {
	    if (eattoword == firstwordat) {
		/* the first unbreakable string does not fit: break it here */
		if (slurp->tmpwords[wordat - 1].start == wordflag_Tab
		    || slurp->tmpwords[wordat - 1].placeholder) {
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
		beforeplaceholder = slurp->tmpwords[eattoword].placeholder;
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
	    if (slurp->tmpwords[ix].start < 0) {
		tmpabove = 0;
		tmpbelow = 0;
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
	ln->words[lix].inset = wd->inset;
	if (wd->start >= 0) {
	    ln->words[lix].start = wd->start - copyletstart;
	    ln->words[lix].len = wd->len;
	    ln->words[lix].xpos = wix + wd->tmppos;
	    ln->words[lix].run = wd->run;
	    ln->words[lix].width = wd->width - wd->spaces;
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
    free(ly);
}

/* Lays the text out into the columns the history supplies. *skipped
   gets the number of insets that were replaced by placeholders. */
static struct textps_layout *LayoutText(struct textview *txtv, struct textps_layout_history *history, long *skipped)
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

    ly = Layout_New();
    History_NextColumn(history);	/* the first column */
    partnum = 0;
    partheightabove = 0;
    colypos = 0;
    extraparts = 0;
    firstlineinpara = TRUE;
    lastlineinpara = TRUE;
    wordat = 0;

    slurp = InitWordSlurper(txtv);
    slurp->history = history;

    while (TRUE) {
	thiscol = history->cols[history->numcols - 1];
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
	ln = LayoutOneLine(slurp, colwidth, &newwordat, firstlineinpara, &newlastline, &breakable, &eattoword);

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
		if (breakable < 3)
		    breakable = 3;
		clipline = colheight;
		usethisline = TRUE;
	    }
	    else if (overend) {
		breakable = 3;
		usethisline = FALSE;
	    }
	    else {
		getnextpart = numnewpart - partnum;
		usethisline = TRUE;
	    }
	}

	if (usethisline) {
	    ln->clipline = clipline;
	    ln->colnum = history->numcols - 1;
	    for (ix = 0; ix < ln->numwords; ix++)
		ln->words[ix].xpos += partstart;
	    colypos += ln->lineheight;
	    wordat = newwordat;
	    lastlineinpara = newlastline;

	    if (ly->numlines >= ly->lines_size) {
		ly->lines_size *= 2;
		ly->lines = (struct textps_line **) realloc(ly->lines, sizeof(struct textps_line *) * ly->lines_size);
	    }
	    ly->lines[ly->numlines] = ln;
	    ly->numlines++;

	    wordat -= PurgeSlurpedWords(slurp, eattoword);
	    firstlineinpara = lastlineinpara;
	}
	else
	    DestroyLine(ln);

	if (breakable >= 3 || getnextpart > 0) {
	    if (breakable < 3 && partnum + getnextpart < thiscol->numparts) {
		for (ix = 0; ix < getnextpart; ix++) {
		    partheightabove += RESOLUTION * thiscol->parts[partnum].height;
		    partnum++;
		}
	    }
	    else {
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
	    }
	    extraparts = 0;
	}
    }

    ly->runs = slurp->runs;	/* the layout takes the run list */
    slurp->runs.r = NULL;
    slurp->runs.num = 0;
    slurp->runs.size = 0;
    if (skipped)
	*skipped = slurp->skipped;
    FinalizeWordSlurper(slurp);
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
   inset that cannot be printed */
static void DrawPlaceholder(struct printdev *d, double x, double y, double w, int size, char *msg, long len)
{
    struct printfont *f = FontFor("andy", printfont_ITALIC);
    double top = y + size, bottom = y - size / 6.0;

    printdev_Save(d);
    printdev_SetRGB(d, 0.6, 0.6, 0.6);
    printdev_SetLineWidth(d, 0.75);
    printdev_SetDash(d, 3.0, 2.0);
    printdev_Rect(d, x + 0.5, bottom + 0.5, w - 1.0, top - bottom - 1.0);
    printdev_Stroke(d);
    printdev_SetDash(d, 0.0, 0.0);
    printdev_ClipRect(d, x, bottom, w, top - bottom);
    printdev_SetRGB(d, 0.35, 0.35, 0.35);
    printdev_SetFont(d, f, (double) size);
    printdev_ShowText(d, x + 4.0, y, msg, len);
    printdev_Restore(d);
}

/* Draws the lines of one column, starting at line startline; returns
   the index of the first line after it. */
static long PrintColumn(struct printdev *d, long startline, struct textps_layout *ly, long colnum, struct textps_layout_column *col)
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

	for (wx = 0; wx < tlin->numwords; wx++) {
	    srun = &ly->runs.r[tlin->words[wx].run];
	    y = ToPS(pageposy - (tlin->baseline + srun->baselineoffset));
	    miscflags = srun->miscflags;
	    SetRunColor(d, &st, srun);

	    if (tlin->words[wx].start < 0) {
		if (tlin->words[wx].start == wordflag_Tab)
		    miscflags = 0;	/* underlines break at tabs */
	    }
	    else if (tlin->words[wx].placeholder) {
		DrawPlaceholder(d, ToPS(pageposx + tlin->words[wx].xpos), y, ToPS(tlin->words[wx].width), srun->fontsize, tlin->letters + tlin->words[wx].start, tlin->words[wx].len);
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
		    for (reppos = tmp2; reppos + srun_tTab->tabfillwidth <= tmp; reppos += srun_tTab->tabfillwidth)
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

/* The default page number, "- N -", centred at the bottom of the page.
   Kept separate so that running footers can replace it. */
static void DrawDefaultFooter(struct printdev *d, long width, long pagenum)
{
    char buf[40];
    struct printfont *f = FontFor("andy", printfont_PLAIN);
    double w;

    snprintf(buf, sizeof(buf), "- %ld -", pagenum);
    w = printfont_StringWidth(f, buf, (long) strlen(buf), 10.0);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_SetFont(d, f, 10.0);
    printdev_ShowText(d, ((double) width - w) / 2.0, 36.0, buf, (long) strlen(buf));
}

/* ---- the textview methods ---- */

static struct atom *A_skipped = NULL;

void textview__PrintDevDoc(struct textview *self, struct printdev *d, long width, long height)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;
    struct dataobject *dobj;
    long colnum, lx, pagenum, margin, skipped = 0;

    if (A_skipped == NULL)
	A_skipped = atom_Intern("printinsetsskipped");
    dobj = view_GetDataObject((struct view *) self);
    if (dobj == NULL)
	return;
    dataobject_Put(dobj, A_skipped, atom_Intern("printoption"), 0L);

    margin = textps_DefaultMargin;
    if (width < 4 * margin || height < 4 * margin)
	margin = 0;
    layoutplan = CreateColumnPlan(margin, height - margin, width - 2 * margin, height - 2 * margin, 1);
    history = History_New(width, height);
    History_PushNewPlan(history, layoutplan);

    ly = LayoutText(self, history, &skipped);

    if (ly->numlines <= 0) {
	/* an empty text prints one blank page */
	print_NewPage(print_UsualPageNumbering);
	DrawDefaultFooter(d, width, 1);
    }
    else {
	lx = 0;
	colnum = 0;
	pagenum = 1;
	while (lx < ly->numlines && colnum < history->numcols) {
	    print_NewPage(print_UsualPageNumbering);
	    while (lx < ly->numlines && colnum < history->numcols) {
		lx = PrintColumn(d, lx, ly, colnum, history->cols[colnum]);
		colnum++;
		if (colnum < history->numcols && (history->cols[colnum]->coltags & textview_coltag_NewPage))
		    break;
	    }
	    DrawDefaultFooter(d, width, pagenum);
	    pagenum++;
	}
    }

    dataobject_Put(dobj, A_skipped, atom_Intern("printoption"), skipped);
    if (skipped > 0)
	fprintf(stderr, "print: %ld inset%s could not be printed\n", skipped, skipped == 1 ? "" : "s");

    Layout_Free(ly);
    History_Free(history);
    Plan_Free(layoutplan);
}

void textview__PrintDevRect(struct textview *self, struct printdev *d, long width, long height, struct rectangle *visrect)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;

    if (view_GetDataObject((struct view *) self) == NULL)
	return;
    layoutplan = CreateColumnPlan(0, height, width, height, 0);
    history = History_New(width, height);
    History_PushNewPlan(history, layoutplan);

    ly = LayoutText(self, history, NULL);
    if (history->numcols > 0)
	PrintColumn(d, 0, ly, 0, history->cols[0]);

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

/* The size the text needs when laid out at the given width. */
void textview__DesiredPrintSize(struct textview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    struct textps_layout *ly;
    struct textps_layout_plan *layoutplan;
    struct textps_layout_history *history;
    long total = 0;
    int lx;

    *dw = width;
    *dh = 0;
    if (view_GetDataObject((struct view *) self) == NULL || width <= 0)
	return;
    layoutplan = CreateColumnPlan(0, 100000, width, 100000, 0);
    history = History_New(width, 100000);
    History_PushNewPlan(history, layoutplan);
    ly = LayoutText(self, history, NULL);
    for (lx = 0; lx < ly->numlines; lx++)
	total += ly->lines[lx]->lineheight;
    *dh = (total + RESOLUTION - 1) / RESOLUTION;
    Layout_Free(ly);
    History_Free(history);
    Plan_Free(layoutplan);
}
