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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/table/RCS/print.c,v 1.13 1993/12/06 23:55:39 gk5g Exp $";
#endif

extern char * fcvt();

#include <andrewos.h>
#include <class.h>
#include <table.ih>
#include <txttroff.ih>
#include <view.ih>
#include <math.h>
#include <rect.h>
#include <environ.ih>
#include <dataobj.ih>
#include <atom.ih>
#include <printdev.ih>
#include <printfont.ih>

#define AUXMODULE
#include <spread.eh>
static int CellWidth(struct table *T, int r, int c, int *nextc);
static int NeedNewTabs(struct table *T, int r);
static void PrintChild(struct table *T, FILE *f, int r, int c, struct view *child, char *processor, char *format, int linemacro);
static void PrintEdges(struct table *T, FILE *f, int r);
static void PrintRow(struct spread *V, FILE *f, int r, char *processor, char *format, int linemacro);
static void SetTabs(struct table *T, FILE *f, int r);
static char TabType(struct table *T, int r, int c);
static void printVal(struct table *T, FILE *f, extended_double *value, char format, int prec);

extern struct view *spread_FindSubview(struct spread *V, struct cell *cell);

/* get type of tab stop (Left, Right, Center, None) */

static char TabType(struct table *T, int r, int c)
{
    struct cell *cell = table_GetCell(T, r, c);

    if (table_IsJoinedToAnother(T, r, c))
	return 'N';
    switch (cell->celltype) {
	case table_TextCell:
	    switch(*(cell->interior.TextCell.textstring)) {
		case '\"':
		    return 'R';
		case '^':
		    return 'C';
		case '\'':
		default:
		    return 'L';
	    }
	case table_ImbeddedObject:
	    return 'L';
	default:
	    return 'R';
    }
}

/* determine if a new set of tabs are needed */

static int NeedNewTabs(struct table *T, int r)
{
    int c;

    if (r <= 0)
	return 1;
    for (c = 0; c < table_NumberOfColumns(T); c++) {
	if (TabType(T, r, c) != TabType(T, r-1, c))
	    return 1;
    }
    return 0;
}

/* get end of (combined) cell */

static int CellWidth(struct table *T, int r, int c, int *nextc)
{
    int k;
    int x;

    for (k = c, x = 0; k < table_NumberOfColumns(T); ) {
	x += table_ColumnWidth(T, k++) + spread_SPACING;
	if (TabType(T, r, k) != 'N')
	    break;
    }
    *nextc = k;
    return x;
}

/* set tab stops */

static void SetTabs(struct table *T, FILE *f, int r)
{
    int c;
    int x;
    int prevtab;
    int nexttab;
    char *prefix;
    int c1;
    int x1;

    fprintf(f, ".ta");
    prefix = "";
    prevtab = 0;
    for (c = 0, x = 0; c < table_NumberOfColumns(T); c = c1, x = x1) {
	x1 = x + CellWidth(T, r, c, &c1);
	switch (TabType(T, r, c)) {
	    case 'L':
		nexttab = x + spread_SPACING + spread_CELLMARGIN;
		fprintf(f, " %s%dp", prefix, nexttab - prevtab);
		prevtab = nexttab;
		prefix = "+";
		break;
	    case 'R':
		nexttab = x1 - spread_CELLMARGIN;
		fprintf(f, " %s%dpR", prefix, nexttab - prevtab);
		prevtab = nexttab;
		prefix = "+";
		break;
	    case 'C':
		nexttab = (x + spread_SPACING + x1) / 2;
		fprintf(f, " %s%dpC", prefix, nexttab - prevtab);
		prevtab = nexttab;
		prefix = "+";
		break;
	}
    }
    fprintf(f, "\n");
}

/* print edges to left of and above cell */

/* expects top of cell (contents) in diversion mark */
/* scratches in number register 34 (height of current row) */

static void PrintEdges(struct table *T, FILE *f, int r)
{
    int c;
    int x;
    int currx, startx;
    int t = (spread_SPACING - spread_LINEWIDTH)/2;
    int k;
    int z;

    /* loop over cells in this row */

    for (c = 0, x = 0, currx = 0; c <= table_NumberOfColumns(T); x += table_ColumnWidth(T, c++) + spread_SPACING) {

	/* draw vertical line to the left of above cell */

	if (r > 0) {
	    if (table_ColorToLeft(T, r-1, c) == BLACK) {
		startx = x + t;
		if (currx != startx) {
		    fprintf(f, "\\h'%dp'", startx - currx);
		    currx = startx;
		}
#ifdef GROFF_ENV
/*		fprintf(f, "\\D'l 0 -\\n(.hu-0.5v+\\n(32u'\\v'\\n(.hu+0.5v-\\n(32u'");*/
		fprintf(f, "\\D'l 0 -\\n(.hu-0.5v+\\n(32u'\\v'\\n(.hu+0.5v-\\n(32u'");
#else /* GROFF_ENV */
		fprintf(f, "\\D'l 0 -\\n(.hu-1v+\\n(32u-3p'\\v'\\n(.hu+1v-\\n(32u+3p'");
#endif /* GROFF_ENV */
	    }
	}

	/* draw the max length horizontal line beginning above this cell */

	if (c < table_NumberOfColumns(T) && table_ColorAbove(T, r, c) == BLACK && !table_IsJoinedToLeft(T, r, c) && (c <= 0 || table_ColorAbove(T, r, c-1) != BLACK)) {
	    startx = x + t;
	    if (currx != startx) {
		fprintf(f, "\\h'%dp'", startx - currx);
		currx = startx;
	    }
	    for (k = c, z = 0; k < table_NumberOfColumns(T) && table_ColorAbove(T, r, k) == BLACK; z += table_ColumnWidth(T, k++) + spread_SPACING) /* continue horizontal */;
	    fprintf(f, "\\D'l %dp 0'", z);
	    currx += z;
	}
    }
    fprintf(f, "\n");
}

/* print the value of a cell as a string */

static void printVal(struct table *T, FILE *f, extended_double *value, char format, int prec)
{
    extended_double newvalue;
    int decpt, sign;

    if (IsBogus(value)) {
	fputs(ExtractBogus(value), f);
	return;
    }
    if (strcmp(fcvt(StandardValue(value), 10, &decpt, &sign), "NAN()") == 0) {
	fputs("ARITH!", f);
	return;
    }

    switch (format) {
	case PERCENTFORMAT:
	    StandardValue(&newvalue) = StandardValue(value) * 100.0;
	    ExtendedType(&newvalue) = extended_STANDARD;
	    printVal(T, f, &newvalue, GENERALFORMAT, prec);
	    fprintf(f, "%%");
	    break;
	case CURRENCYFORMAT:
	    fprintf(f, "$");
	    printVal(T, f, value, FIXEDFORMAT, prec);
	    break;
	case DDMMMYYYYFORMAT: 
	case MMMYYYYFORMAT: 
	case DDMMMFORMAT: 
	    {
		char    buf[20];
		table_FormatDate(T, StandardValue(value), buf, format);
		fputs(buf, f);
		break;
	    }
	default:
	    {
		char buf[1030];
		char *p = buf;

		sprintf(buf, "%.*f", prec, StandardValue(value));
		while (*p)
		    p++;
		p--;
		if (prec > 0 && format == 'G') {
		    while (p >= buf && *p == '0')
			*p-- = ' ';
		}
		if (p >= buf && *p == '.')
		    *p-- = ' ';
		fputs(buf, f);
		break;
	    }
    }
}

/* print imbedded object */

/* uses macros 40... to stack current status */
/* assumes .rt will return to beginning of row */

static void PrintChild(struct table *T, FILE *f, int r, int c, struct view *child, char *processor, char *format, int linemacro)
{
    int k;
    int x;
    int width;
    int dummy;

    for (k = 0, x = 0; k < c; )
	x += table_ColumnWidth(T, k++) + spread_SPACING;
    width = CellWidth(T, r, c, &dummy);

    fprintf(f, ".in \\n(.iu+%dp\n", x + spread_SPACING + spread_CELLMARGIN);
    fprintf(f, ".ll \\n(.iu+%dp\n", width - spread_SPACING - spread_CELLMARGIN * 2);
    fprintf(f, ".fi\n");
    if (child)
	view_Print(child, f, processor, format, 0);
    fprintf(f, ".nf\n");

    fprintf(f, ".%d\n",	linemacro); /* restore line bounds */
    SetTabs(T, f, r);		    /* restore tab stops */
    fprintf(f, ".rt\n");	    /* return to top of cell */
}

/* print one row */

static void PrintRow(struct spread *V, FILE *f, int r, char *processor, char *format, int linemacro)
{
    struct table *T = MyTable(V);
    int c;
    struct cell *cell;
    int k;
    int hadchild;
    int ch,didprint;

    hadchild = didprint = 0;
    fprintf(f, ".mk\n");
    for (c = 0; c < table_NumberOfColumns(T); c++) {
	if (TabType(T, r, c) == 'N')
	    continue;
	didprint++;
	cell = table_GetCell(T, r, c);
	fprintf(f, "\t");
	switch (cell->celltype) {
	    case table_TextCell:
		ch = *cell->interior.TextCell.textstring;
		fputs (cell->interior.TextCell.textstring + (ch == '\'' || ch == '\"' || ch == '^'), f);
		break;
	    case table_ValCell:
		table_ReEval(T, r, c);
		printVal(T, f, &(cell->interior.ValCell.value), cell->format, cell->precision);
		break;
	    case table_ImbeddedObject:
		fprintf(f, "\n.sp -1v\n");	/* get back to beginning of line */
		PrintChild(T, f, r, c, spread_FindSubview(V, cell), processor, format, linemacro);
		for (k = 0; k <= c; k++)	/* tab to column again */
		    if (TabType(T, r, c) != 'N')
			fprintf(f, "\t");
		hadchild = 1;
		break;
	}
    }
    if(didprint == 0) fprintf(f,"\\&");
    fprintf(f, "\n");
    if (hadchild)
	fprintf(f, ".sp |\\n(.hu\n");
}

/* write out printable representation of a table */

/* saves parent state in macros 30, 31, ... */
/* sets line bounds in macros 40, 41, ... */
/* diverts rows to macros 50, 51, ... */
/* number register 31 = trash */
/* number register 32 = top to baseline distance of digits */

int WriteTroff(struct spread *V, FILE *f, char *processor, char *format, int toplevel)
{
    register struct table *T = MyTable(V);
    int r;
    static int saveno = 30;

    /* set up  top-level stuff */

    if (class_Load("texttroff") == NULL)
	printf("Can't load texttroff - document initializtion missing.\n");
    if (toplevel && class_IsLoaded("texttroff"))
	texttroff_BeginDoc(f);

    fprintf(f, "\\\"table begins\n");
    
    /* save state in macro 30, 31, ... */

    fprintf(f, ".de %d\n", saveno++);	/* macro to save & restore state */
    fprintf(f, ".if \\n(.u .fi\n");	/* filling */
    fprintf(f, ".if \\n(.j .ad\n");	/* adjusting */
    fprintf(f, ".if \\n(.j=0 .na\n");
    fprintf(f, "..\n");

    /* set up my state */

    fprintf(f, ".nf\n");		/* no filling */
    fprintf(f, ".br\n");
    fprintf(f, ".nr 31 \\w'0123456789.jJ'\n");
    fprintf(f, ".nr 32 \\n(st\n");	/* \n(32u = top to baseline */

    /* save line bounds in macro 40, 41, ... */

    fprintf(f, ".de %d\n", saveno+9);	/* stack line bounds in macro */
    fprintf(f, ".ft \\n(.f\n");		/* font */
    fprintf(f, ".ps \\n(.s\n");		/* point size */
    fprintf(f, ".ll \\n(.lu\n");	/* line length */
    fprintf(f, ".in \\n(.iu\n");	/* indentation */
    fprintf(f, "..\n");

    /* format the table a row at a time */

    fprintf(f, ".di %d\n", saveno+19);
    for (r = 0; ; r++) {
	PrintEdges(T, f, r);
	fprintf(f, ".di\n");
	fprintf(f, ".if \\n(dn>=\\n(.t .bp\n");
	fprintf(f, ".in 0\n");
	fprintf(f, ".%d\n", saveno+19);
	fprintf(f, ".%d\n", saveno+9);

	if (r >= table_NumberOfRows(T))
	    break;

	if (NeedNewTabs(T, r))
	    SetTabs(T, f, r);
	fprintf(f, ".di %d\n", saveno+19);
	PrintRow(V, f, r, processor, format, saveno+9);
#ifdef GROFF_ENV
	fprintf(f, ".sp -\\n(32u-0.5v\n");
#else /* GROFF_ENV */
	fprintf(f, ".sp -\\n(32u+3p\n");
#endif /* GROFF_ENV */
    }
#ifdef GROFF_ENV
    fprintf(f, ".sp 0.5v\n");
#else /* GROFF_ENV */
    fprintf(f, ".sp 1v\n");
#endif /* GROFF_ENV */

    fprintf(f, ".%d\n",	--saveno);	/* restore state */
    fprintf(f, "\\\"table ends\n");

    if (toplevel && class_IsLoaded("texttroff"))
	texttroff_EndDoc(f);
}






/* ---- printing through a printdev ----------------------------------
   Units are points, one screen pixel to a point. The table is laid out
   top-down from a font of its own (the screen's body font at 12 pt) and
   drawn with y negative below the top, then scaled down, never up, to fit
   the width offered. Cells holding insets that cannot print through a
   printdev get a placeholder box, and are counted in the table's
   "printinsetsskipped" property and on stderr. Ghost (dotted) edges are
   screen-only and are not printed. */

#define TP_FONTSIZE 12.0

struct tplayout {
    int rows, cols;
    double *colx, *rowy;	/* top-left of each column and row, no scale */
    double w, h;		/* overall size, no scale */
    struct printfont *font;
    double asc, desc;
};

static struct printfont *TPFont(void)
{
    char *fam = environ_GetProfile("bodyfontfamily");
    struct printfont *f = NULL;

    if (fam != NULL && *fam != '\0')
	f = printfont_Lookup(fam, 0);
    if (f == NULL)
	f = printfont_Lookup("andysans", 0);
    return f;
}

/* extent of the cell at (r, c) when it is the head of a joined block */
static void TPSpan(struct table *T, int r, int c, int *rend, int *cend)
{
    int k = c + 1, t = r + 1;

    while (k < table_NumberOfColumns(T) && table_IsJoinedToLeft(T, r, k))
	k++;
    while (t < table_NumberOfRows(T) && table_IsJoinedAbove(T, t, c))
	t++;
    *rend = t;
    *cend = k;
}

static void TPFree(struct tplayout *L)
{
    free(L->colx);
    free(L->rowy);
}

static boolean TPLayout(struct spread *V, struct tplayout *L)
{
    struct table *T = MyTable(V);
    int r, c, r2, c2, t;
    double *rh;

    L->rows = table_NumberOfRows(T);
    L->cols = table_NumberOfColumns(T);
    L->font = TPFont();
    L->asc = L->font != NULL ? printfont_Ascent(L->font, TP_FONTSIZE) : TP_FONTSIZE * 0.75;
    L->desc = L->font != NULL ? -printfont_Descent(L->font, TP_FONTSIZE) : TP_FONTSIZE * 0.25;
    if (L->desc < 0)
	L->desc = -L->desc;
    L->colx = (double *) malloc((L->cols + 1) * sizeof(double));
    L->rowy = (double *) malloc((L->rows + 1) * sizeof(double));
    rh = (double *) malloc((L->rows + 1) * sizeof(double));
    if (L->colx == NULL || L->rowy == NULL || rh == NULL) {
	free(L->colx);
	free(L->rowy);
	free(rh);
	return FALSE;
    }
    L->colx[0] = 0.0;
    for (c = 0; c < L->cols; c++)
	L->colx[c + 1] = L->colx[c] + table_ColumnWidth(T, c) + spread_SPACING;
    for (r = 0; r < L->rows; r++)
	rh[r] = L->asc + L->desc + 2 * spread_CELLMARGIN + spread_SPACING;
    for (r = 0; r < L->rows; r++)
	for (c = 0; table_RowHeight(T, r) <= 0 && c < L->cols; c++) {	/* a set row height is used as is, as on screen */
	    struct cell *cell = table_GetCell(T, r, c);

	    if (cell->celltype == table_ImbeddedObject && !table_IsJoinedToAnother(T, r, c)) {
		struct view *child = spread_FindSubview(V, cell);
		long dw = 0, dh = 0;
		double need;

		if (child == NULL || view_GetDevPrintInterface(child, "generic") == NULL)
		    continue;
		TPSpan(T, r, c, &r2, &c2);
		view_DesiredPrintSize(child, (long) (L->colx[c2] - L->colx[c] - spread_SPACING - 2 * spread_CELLMARGIN), 0, view_WidthSet, &dw, &dh);
		need = dh + 2 * spread_CELLMARGIN + spread_SPACING;
		for (t = r + 1; t < r2; t++)
		    need -= rh[t];
		if (rh[r] < need)
		    rh[r] = need;
	    }
	}
    for (r = 0; r < L->rows; r++)
	if (table_RowHeight(T, r) > 0)
	    rh[r] = table_RowHeight(T, r);
    L->rowy[0] = 0.0;
    for (r = 0; r < L->rows; r++)
	L->rowy[r + 1] = L->rowy[r] + rh[r];
    free(rh);
    /* the screen keeps spread_BORDER above and left of cell (0,0) for the labels */
    L->w = spread_BORDER + L->colx[L->cols] + 2 * spread_LINEWIDTH;
    L->h = spread_BORDER + L->rowy[L->rows] + 2 * spread_LINEWIDTH;
    return TRUE;
}

void *spread__GetDevPrintInterface(struct spread *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

void spread__DesiredPrintSize(struct spread *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    struct tplayout L;
    double s = 1.0;

    *dw = 0;
    *dh = 0;
    if (!TPLayout(self, &L))
	return;
    if (width > 0 && L.w > (double) width)
	s = (double) width / L.w;
    *dw = (long) ceil(L.w * s);
    *dh = (long) ceil(L.h * s);
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
    TPFree(&L);
}

static double TPWidth(struct tplayout *L, char *s)
{
    return L->font != NULL ? printfont_StringWidth(L->font, s, (long) strlen(s), TP_FONTSIZE) : 0.0;
}

/* draw s in the box [x, x+w] with its baseline at y (y already negated) */
static void TPString(struct printdev *d, struct tplayout *L, char just, char *s, double x, double w, double y)
{
    double sw;

    if (L->font == NULL || *s == '\0')
	return;
    sw = TPWidth(L, s);
    if (just == '"')
	x = x + w - sw;
    else if (just == '^')
	x = x + (w - sw) / 2.0;
    printdev_ShowText(d, x, y, s, (long) strlen(s));
}

/* a number as the screen shows it: precision shrinks until it fits */
static void TPValue(struct printdev *d, struct tplayout *L, struct table *T, extended_double *value, char format, int precision, double x, double w, double y, double top, double h)
{
    char buf[1030], *p;
    int decpt, sign, ap = precision + 1;
    double sw, val;

    if (IsBogus(value)) {
	TPString(d, L, '^', ExtractBogus(value), x, w, y);
	return;
    }
    if (strcmp(fcvt(StandardValue(value), 10, &decpt, &sign), "NAN()") == 0) {
	TPString(d, L, '^', "ARITH!", x, w, y);
	return;
    }
    val = StandardValue(value);
    switch (format) {
	case PERCENTFORMAT:
	case CURRENCYFORMAT:
	case EXPFORMAT:
	case GENERALFORMAT:
	case FIXEDFORMAT:
	    do {
		ap--;
		p = buf;
		if (format == CURRENCYFORMAT)
		    *p++ = '$';
		sprintf(p, "%.*f", ap, format == PERCENTFORMAT ? val * 100 : val);
		while (*p)
		    p++;
		if (format == PERCENTFORMAT) {
		    *p++ = '%';
		    *p = '\0';
		}
		p--;
		sw = TPWidth(L, buf);
	    } while (ap > 0 && sw > w);
	    if (format == GENERALFORMAT && precision > 0)
		while (p > buf && *p == '0')
		    *p-- = ' ';
	    if (p > buf && *p == '.')
		*p-- = ' ';
	    if (sw > w) {
		strcpy(buf, "*");
		sw = TPWidth(L, buf);
	    }
	    TPString(d, L, '"', buf, x, w, y);
	    break;
	case HORIZONTALBARFORMAT:
	    if (val > 1.0) val = 1.0;
	    if (val < -1.0) val = -1.0;
	    if (val < 0.0)
		printdev_Rect(d, x + w + val * w, -(top + h), -val * w, h);
	    else
		printdev_Rect(d, x, -(top + h), val * w, h);
	    printdev_Fill(d);
	    break;
	case VERTICALBARFORMAT:
	    if (val > 1.0) val = 1.0;
	    if (val < -1.0) val = -1.0;
	    if (val < 0.0)
		printdev_Rect(d, x, -(top + h * -val), w, h * -val);
	    else
		printdev_Rect(d, x, -(top + h), w, h * val);
	    printdev_Fill(d);
	    break;
	case DDMMMYYYYFORMAT:
	case MMMYYYYFORMAT:
	case DDMMMFORMAT:
	    table_FormatDate(T, val, buf, format);
	    TPString(d, L, '^', buf, x, w, y);
	    break;
    }
}

static void TPSkipped(struct table *T)
{
    static struct atom *A_skipped = NULL;
    struct dataobject *dobj = (struct dataobject *) T;
    struct atom *type = NULL;
    long n = 0;

    if (A_skipped == NULL)
	A_skipped = atom_Intern("printinsetsskipped");
    if (!dataobject_Get(dobj, A_skipped, &type, &n))
	n = 0;
    dataobject_Put(dobj, A_skipped, atom_Intern("printoption"), n + 1);
}

void spread__PrintDevRect(struct spread *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    struct table *T = MyTable(self);
    struct tplayout L;
    double s = 1.0;
    int r, c, r2, c2, r0, c0;

    /* every call draws the whole table, so the count restarts each call */
    dataobject_Put((struct dataobject *) T, atom_Intern("printinsetsskipped"), atom_Intern("printoption"), 0L);
    if (logw <= 0 || logh <= 0 || !TPLayout(self, &L))
	return;
    if (L.w > (double) logw)
	s = (double) logw / L.w;
    printdev_Save(d);
    printdev_Translate(d, 0.0, (double) logh);
    printdev_Scale(d, s, s);
    printdev_Translate(d, (double) spread_BORDER, (double) -spread_BORDER);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_SetLineWidth(d, (double) spread_LINEWIDTH);

    /* black edges: horizontal runs, then vertical runs */
    for (r = 0; r <= L.rows; r++)
	for (c = 0; c < L.cols; ) {
	    if (table_ColorAbove(T, r, c) != BLACK) {
		c++;
		continue;
	    }
	    for (c0 = c; c < L.cols && table_ColorAbove(T, r, c) == BLACK; c++)
		;
	    printdev_MoveTo(d, L.colx[c0] + 1, -(L.rowy[r] + 1));
	    printdev_LineTo(d, L.colx[c] + 1, -(L.rowy[r] + 1));
	    printdev_Stroke(d);
	}
    for (c = 0; c <= L.cols; c++)
	for (r = 0; r < L.rows; ) {
	    if (table_ColorToLeft(T, r, c) != BLACK) {
		r++;
		continue;
	    }
	    for (r0 = r; r < L.rows && table_ColorToLeft(T, r, c) == BLACK; r++)
		;
	    printdev_MoveTo(d, L.colx[c] + 1, -(L.rowy[r0] + 1));
	    printdev_LineTo(d, L.colx[c] + 1, -(L.rowy[r] + 1));
	    printdev_Stroke(d);
	}

    /* cell contents */
    if (L.font != NULL)
	printdev_SetFont(d, L.font, TP_FONTSIZE);
    for (r = 0; r < L.rows; r++)
	for (c = 0; c < L.cols; c++) {
	    struct cell *cell = table_GetCell(T, r, c);
	    double x, w, top, h, base;

	    if (table_IsJoinedToAnother(T, r, c) || cell->celltype == table_EmptyCell)
		continue;
	    TPSpan(T, r, c, &r2, &c2);
	    x = L.colx[c] + spread_SPACING + spread_CELLMARGIN;
	    w = L.colx[c2] - L.colx[c] - spread_SPACING - 2 * spread_CELLMARGIN;
	    top = L.rowy[r] + spread_SPACING;
	    h = L.rowy[r2] - L.rowy[r] - spread_SPACING;
	    base = -(top + spread_CELLMARGIN + L.asc);
	    if (w <= 0 || h <= 0)
		continue;
	    printdev_Save(d);
	    printdev_ClipRect(d, x, -(top + h), w, h);
	    switch (cell->celltype) {
		case table_TextCell: {
		    char *str = cell->interior.TextCell.textstring;
		    char ch = *str;

		    if (ch == '\'' || ch == '"' || ch == '^')
			TPString(d, &L, ch, str + 1, x, w, base);
		    else
			TPString(d, &L, '\'', str, x, w, base);
		    break;
		}
		case table_ValCell:
		    table_ReEval(T, r, c);
		    TPValue(d, &L, T, &cell->interior.ValCell.value, cell->format, cell->precision, x, w, base, top, h);
		    break;
		case table_ImbeddedObject: {
		    struct view *child = spread_FindSubview(self, cell);
		    long dw = 0, dh = 0;

		    if (child != NULL && view_GetDevPrintInterface(child, "generic") != NULL) {
			struct rectangle vis;

			view_DesiredPrintSize(child, (long) w, 0, view_WidthSet, &dw, &dh);
			if (dw < 1 || dh < 1)
			    break;
			vis.left = 0;
			vis.top = dh;
			vis.width = dw;
			vis.height = dh;
			printdev_Save(d);
			printdev_Translate(d, x, -(top + dh));
			if ((double) dw > w || (double) dh > h) {
			    double fs = w / (double) dw;

			    if (h / (double) dh < fs)
				fs = h / (double) dh;
			    printdev_Translate(d, 0.0, (double) dh * (1.0 - fs));
			    printdev_Scale(d, fs, fs);
			}
			printdev_ClipRect(d, 0.0, 0.0, (double) dw, (double) dh);
			view_PrintDevRect(child, d, dw, dh, &vis);
			printdev_Restore(d);
			/* the device keeps its font across Save and Restore, and a child may have set its own */
			if (L.font != NULL)
			    printdev_SetFont(d, L.font, TP_FONTSIZE);
			/* placeholders the child drew inside itself (a table or figure in the cell) */
			if (cell->interior.ImbeddedObject.data != NULL) {
			    struct atom *ctype = NULL;
			    long cn = 0;

			    if (dataobject_Get(cell->interior.ImbeddedObject.data, atom_Intern("printinsetsskipped"), &ctype, &cn) && cn > 0) {
				struct atom *type = NULL;
				long n = 0;

				if (!dataobject_Get((struct dataobject *) T, atom_Intern("printinsetsskipped"), &type, &n))
				    n = 0;
				dataobject_Put((struct dataobject *) T, atom_Intern("printinsetsskipped"), atom_Intern("printoption"), n + cn);
			    }
			}
		    }
		    else {
			char *name = cell->interior.ImbeddedObject.data != NULL ? class_GetTypeName(cell->interior.ImbeddedObject.data) : "unknown";
			char msg[120];

			printdev_SetDash(d, 3.0, 2.0);
			printdev_SetLineWidth(d, 0.75);
			printdev_Rect(d, x + 0.5, -(top + h) + 0.5, w - 1.0, h - 1.0);
			printdev_Stroke(d);
			printdev_SetDash(d, 0.0, 0.0);
			printdev_SetLineWidth(d, (double) spread_LINEWIDTH);
			snprintf(msg, sizeof(msg), "A %.60s inset", name);
			TPString(d, &L, '\'', msg, x + 2, w - 4, base);
			TPSkipped(T);
		    }
		    break;
		}
		default:
		    break;
	    }
	    printdev_Restore(d);
	}
    printdev_Restore(d);
    TPFree(&L);
}
