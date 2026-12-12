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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/annot/RCS/psview.c,v 1.17 1993/12/07 02:15:37 rr2b Exp $";
#endif


 

/*
  Still needs to be done:

  - fixed UI to refer to the point (not pixel) size, but code is
    still confused about point .vs. pixel
  - there's too much whitespace before the PostScript
  - showpages are wiped out in print and view modes
  - AskOrCancel leaves the input focus in the frameview on ^G
  - Still have a problem with dpstextview sucking up input focus
    and losing the menus....

*/

#include <andrewos.h>		/* for DPS_ENV */
#include <class.h>
#include <stdio.h>
#include <signal.h>

#include <view.ih>
#include <textv.ih>
#include <note.ih>
#include <iconview.ih>
#include <ps.ih>
#include <psview.eh>
#include <bind.ih>
#include <menulist.ih>
#include <keymap.ih>
#include <text.ih>
#include <proctbl.ih>
#include <fontdesc.ih>
#include <style.ih>
#include <txttroff.ih>
#include <message.ih>
#include <search.ih>
#include <atom.ih>
#include <dataobj.ih>
#include <print.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
static void Close(struct psview *v, long l);
static void autobounds(struct psview *self, long rock);
static void closeall(struct view *v, long l);
static void display(struct psview *self, long rock);
static void edit(struct psview *self, long rock);
static void inchsize(struct psview *self);
static void insert(struct textview *tv, long l);
static void openall(struct view *v, long l);
static void pixelsize(struct psview *self);
static void ps_open(struct psview *v, long l);
static void update_dpstextview(struct psview *self);

#ifdef DPS_ENV
#include <dpstextv.ih>
#include <X11/X.h>
#include <X11/Xlib.h>
#include <xgraphic.ih>
#endif /* DPS_ENV */


#define DEBUG 1
#ifdef DEBUG
#define DBG(x) fprintf(stderr, "%s\n", (x))
#else
#define DBG(x) 
#endif

#define ICONFONT "icon"
#define ICONSTYLE fontdesc_Plain
#define ICONPTS 12
#define ICONCHAR '\151'
#define TITLEFONT "andysans"
#define TITLESTYLE fontdesc_Plain
#define TITLEPTS 12

#ifdef DPS_ENV
#define EDIT_MODE 0x1
#define VIEW_MODE 0x2
#endif /* DPS_ENV */

struct menulist *psviewMenus;
static struct keymap *psviewKeyMap;

#define DisplayAndReturn(self, String) {message_DisplayString(self, 0, String); return;}

#define AskOrCancel(self, string, buf) \
	{if (message_AskForString(self, 0, string, "", buf, sizeof buf - 1) < 0) \
	{message_DisplayString(self, 0, "Cancelled."); \
	return;}}

/****************************************************************/
/*		private functions				*/
/****************************************************************/

static void Close(struct psview *v, long l)
{
    psview_Close(v);
}
static void ps_open(struct psview *v, long l)
{
    psview_Open(v);
}
static void closeall(struct view *v, long l)
{
    iconview_CloseRelated(v);
}
static void openall(struct view *v, long l)
{
    iconview_OpenRelated(v);
}

static void insert(struct textview *tv, long l)
{
    struct text *t;
    long pos;
    t = (struct text *) textview_GetDataObject(tv);
    pos = textview_GetDotPosition(tv) + textview_GetDotLength(tv);
    tv->currentViewreference = text_InsertObject(t, pos,"ps", NULL);
    text_NotifyObservers(t,0);
}

static void update_dpstextview(struct psview *self)
{
#ifdef DPS_ENV
    struct ps *psobj = (struct ps *)psview_GetDataObject(self);
    long w = ps_GetPixelWidth(psobj);
    long h = ps_GetPixelHeight(psobj);
    double dpi_x, dpi_y;
    long pix_w, pix_h;
    struct xgraphic *xgr=(struct xgraphic *)psview_GetDrawable(self);

    if (!(self->interpret) || xgr==NULL) return;
    dpi_x = xgraphic_GetHorizontalResolution(xgr);
    dpi_y = xgraphic_GetVerticalResolution(xgr);
    pix_w = w / 72.0 * dpi_x;
    pix_h = h / 72.0 * dpi_y;
    dpstextview_SetDesired((struct dpstextview *)(((struct iconview *)self)->child), pix_w, pix_h);

#endif /* DPS_ENV */

    return;
} /* update_dpstextview */

static void inchsize(struct psview *self)
{
    struct ps *psobj = (struct ps *)psview_GetDataObject(self);
    long w = ps_GetPixelWidth(psobj);
    long h = ps_GetPixelHeight(psobj);
    double dpi_x, dpi_y;
    double newdw = 0.0, newdh = 0.0;
    char newxsize[75], newysize[75], request[150];

    dpi_x = 72.0;
    dpi_y = 72.0;

    /* ask for height */
    sprintf(request, "Print height %0.2f  width %0.2f in.   New height: ", h / dpi_y, w / dpi_x);
    AskOrCancel(self, request, newysize);
    if (*newysize) {
	/* height specified.  parse it and set width request */
	if (sscanf(newysize, "%lf", &newdh) != 1)		
	    DisplayAndReturn(self,
			     "Value must be digits with at most one decimal point."); }
    h = (long) (newdh * dpi_y);
    sprintf(request, "Print height %0.2f in.   New width [%0.2f] ", h / dpi_y, w / dpi_x);

    /* request new width */
    AskOrCancel(self, request, newxsize);
    if (*newxsize && sscanf(newxsize, "%lf", &newdw) != 1)
	DisplayAndReturn(self, "Value must be digits with at most one decimal point.");
    w = (long) (newdw * dpi_x);

    /* display the new size */
    sprintf(request, "Print size is now height %0.2f width %0.2f in. ", h / dpi_y, w / dpi_x );
    message_DisplayString(self, 0, request);
    ps_SetPixelWidth(psobj, w);
    ps_SetPixelHeight(psobj, h);
    update_dpstextview(self);
}

static void pixelsize(struct psview *self)
{
    struct ps *psobj = (struct ps *)psview_GetDataObject(self);
    long w = ps_GetPixelWidth(psobj);
    long h = ps_GetPixelHeight(psobj);

    long newdw = 0.0, newdh = 0.0;
    char newxsize[75], newysize[75], request[150];

    /* ask for height */
    sprintf(request, "Print height %ld  width %ld points.   New height: ", h, w);
    AskOrCancel(self, request, newysize);
    if (*newysize) {
	/* height specified.  parse it and set width request */
	if (sscanf(newysize, "%ld", &newdh) != 1)		
	    DisplayAndReturn(self,
			     "Value must be digits with no decimal point."); }
    h = newdh;
    sprintf(request, "Print height %ld points.   New width [%ld] ", h, w);

    /* request new width */
    AskOrCancel(self, request, newxsize);
    if (*newxsize && sscanf(newxsize, "%ld", &newdw) != 1)
	DisplayAndReturn(self, "Value must be digits with no decimal point.");
    w = newdw;

    /* display the new size */
    sprintf(request, "Print size is now height %ld points width %ld points. ", h, w);
    message_DisplayString(self, 0, request);
    ps_SetPixelWidth(psobj, w);
    ps_SetPixelHeight(psobj, h);
    update_dpstextview(self);
}


#ifdef DPS_ENV
static void display(struct psview *self, long rock)
{
    struct ps *psobj = (struct ps *)psview_GetDataObject(self);
    long w = ps_GetPixelWidth(psobj);
    long h = ps_GetPixelHeight(psobj);

    self->interpret = !0;

    if(menulist_SetMask(self->menus, (menulist_GetMask(self->menus) & ~EDIT_MODE) | VIEW_MODE)) {
	psview_PostMenus(self, NULL);
    }
    psview_SetChild(self, "dpstextview");
    update_dpstextview(self);
} /* display */

static void edit(struct psview *self, long rock)
{
    struct style * ds;

    self->interpret = 0;

    if(menulist_SetMask(self->menus, (menulist_GetMask(self->menus) & ~VIEW_MODE) | EDIT_MODE)) {
	psview_PostMenus(self, NULL);
    }
    psview_SetChild(self, "textview");
    ds = textview_GetDefaultStyle((struct textview *)
				  self->header.iconview.bottomview);
    style_SetFontFamily(ds, "AndyType");
    style_SetFontSize(ds, style_ConstantFontSize, 10);

} /* edit */
#endif /* DPS_ENV */

static void autobounds(struct psview *self, long rock)
{
    struct textview *tvobj = (struct textview *)(((struct iconview *)self)->bottomview);
    struct ps *psobj = (struct ps *)psview_GetDataObject(self);
    struct text *tobj = (struct text *)ps_GetChild(psobj);
    char *pattern = "\n%%BoundingBox:";
    char *pat = NULL;		/* compiled search pattern */
    long pos, i, c;
    char bbox_buf[200];
    long llx, lly, urx, ury;
    char *translate = "%ld %ld translate %% inserted by ps inset at the request of user to make image visible\n";
    char tr_buf[200];
    char *pattern2 = "translate % inserted by ps inset at the request of user to make image visible\n";

    /* look for "\n%%BoundingBox: llx lly urx ury\n" information */
    if (search_CompilePattern(pattern, &pat) != NULL) {
	message_DisplayString(self, 50, "should not happen:  psview could not compile search pattern.\n");
	return;
    }

    if ((pos = search_MatchPattern(tobj, 0L, pat)) < 0) {
	/* bbox not found, exit */
	message_DisplayString(self, 50, "Could not find %%BoundingBox information.");
	return;
    }

    for (i=0, ++pos; ((c = text_GetChar(tobj, pos)) > 0) && ((char)c != '\n'); ++pos, ++i) {
	bbox_buf[i] = c;
    }
    bbox_buf[i] = '\0';
    if (sscanf(bbox_buf, "%%%%BoundingBox: %ld %ld %ld %ld", &llx, &lly, &urx, &ury) != 4) {
	message_DisplayString(self, 50, "%%BoundingBox was incomplete");
	return;
    }
    /* set the print size dimensions */
    ps_SetPixelWidth(psobj, urx-llx);
    ps_SetPixelHeight(psobj, ury-lly);

    /* insert the funky translate command */
    sprintf(tr_buf, translate, -llx, -lly);
    text_AlwaysInsertCharacters(tobj, 0L, tr_buf, strlen(tr_buf)); 
    text_NotifyObservers(tobj, observable_OBJECTCHANGED);
    textview_SetDotPosition(tvobj, 0L);
    textview_SetDotLength(tvobj, strlen(tr_buf));
    textview_FrameDot(tvobj, 0L);
    textview_WantUpdate(tvobj, tvobj);

    /* did an old translate command exist?  kill it */
    pat = NULL;			/* bug:  should we do this? */
    if (search_CompilePattern(pattern2, &pat) != NULL) {
	message_DisplayString(self, 50, "should not happen:  psview could not compile second search pattern.\n");
	return;
    }

    if ((pos = search_MatchPattern(tobj, strlen(tr_buf), pat)) < 0) {
	/* old not found, okay */
	message_DisplayString(self, 50, "BBox information set.");
	return;
    }
    /* find beginning of old */
    for(i = pos; (c = text_GetChar(tobj, i)) > 0 && c != '\n'; --i){
    }
    text_AlwaysDeleteCharacters(tobj, i+1, pos+strlen(pattern2)-i-1);
    message_DisplayString(self, 50, "BBox information set (and old translate nuked).");

    return;
} /* autobounds */

static struct bind_Description psviewBindings[]={
    {"psview-set-inch-size", NULL, 0, "PostScript,Set Inch Size~10", 0, 0, inchsize, "Set print size in inches", NULL},
    {"psview-set-point-size", NULL, 0, "PostScript,Set Point Size~11", 0, 0, pixelsize, "Set print size in points", NULL},
#ifdef DPS_ENV
    {"psview-edit", NULL, 0, "PostScript,Edit~1", 0, VIEW_MODE, edit, "Edit the PostScript", NULL},
    {"psview-display", NULL, 0, "PostScript,View~1", 0, EDIT_MODE, display, "Display the PostScript as an image", NULL},
#endif /* DPS_ENV */
    {"psview-autobound", NULL, 0, "PostScript,Scan for bounds~20", 0, 0, autobounds, "Suck out the bounding box information and use it to set our bounds", NULL},
    NULL
};


void psview__PostMenus(struct psview *self, struct menulist *menulist)
{
    menulist_ClearChain(self->menus);
    if (menulist) menulist_ChainBeforeML(self->menus, menulist, menulist);
    super_PostMenus(self, self->menus);
}


/****************************************************************/
/*		class procedures				*/
/****************************************************************/

boolean psview__InitializeClass(struct classheader *classID)
{
    struct classinfo *textviewtype = class_Load("textview");
    struct classinfo *viewtype = class_Load("view");

    psviewMenus = menulist_New();
    psviewKeyMap =  keymap_New();

    bind_BindList(psviewBindings, psviewKeyMap , psviewMenus, &psview_classinfo);
    return TRUE;
}


boolean psview__InitializeObject(struct classheader *classID, struct psview *self)
{

    self->menus = menulist_DuplicateML(psviewMenus, self);
    self->interpret = 0;

    psview_SetIconFont(self,ICONFONT,ICONSTYLE,ICONPTS); 
    psview_SetIconChar(self,ICONCHAR);
    psview_SetTitleFont(self,TITLEFONT,TITLESTYLE,TITLEPTS);
    return TRUE;
}

void psview__FinalizeObject(struct classheader *classID, struct psview *self)
{
    if(self->menus) menulist_Destroy(self->menus);
}

/****************************************************************/
/*		instance methods				*/
/****************************************************************/
void psview__Print(struct psview *self, FILE *file, char *processor, char *format, boolean toplevel)
{

    static char *PSheader[] = {
	"%s  /width %d def  /height %d def /xScale %0.4f def /yScale %0.4f def\n",
	"%s xScale yScale scale\n",
	"%s /showpage {} def\n",
	NULL };
    struct ps *psobj;
    struct text *textobject;
    register char *text;
    char **psx;
    char *line = (char *)malloc(BUFSIZ);
    long c, pos = 0, textlength = 0;
    char *prefix;
    double xdscale = 1.0, ydscale = 1.0;
    long height, width;

    psobj = (struct ps *) psview_GetDataObject(self);
    width = ps_GetPixelWidth(psobj);
    height = ps_GetPixelHeight(psobj);

    textobject = (struct text *) ps_GetChild(psobj);
    textlength = text_GetLength(textobject);
    if (strcmp(processor, "troff") == 0) {
	if (toplevel)
	    texttroff_BeginDoc(file);
	/*  Put macro to interface to postscript */
	texttroff_BeginPS(file, width, height);
	if ((width != 0) && (height != 0)) {
	    fprintf(file,"\\!  newpath 0 0 moveto %ld 0 lineto ", width);
	    fprintf(file,"%ld %ld lineto 0 %ld lineto closepath clip\n\n",
		    width,height,height);
	}

	prefix = "\\!  ";
    }
    else if (strcmp(format, "troff") == 0)
	prefix = "\\!  ";
    else prefix = "";

    for (psx = PSheader; *psx; psx++)  /*see PSheader def above. */
	fprintf(file, *psx, prefix, width, height, xdscale, ydscale);

    /*print out the file with prefix in front of each line */
    while ((c = text_GetChar(textobject, pos)) != EOF &&
	    pos < textlength){
	if (pos++ == 0) fprintf(file, "%s", prefix);
	if (c == '\n') fprintf(file,"%c%s",(int)c, prefix);
	else fputc(c, file);
    }

    if (strcmp(processor, "troff") == 0) {
	fprintf(file, "\n");
	texttroff_EndPS(file, width, height);
	if (toplevel)
	    texttroff_EndDoc(file); }


}


void psview__SetDataObject(struct psview *self, struct dataobject *dobj)
{
    struct style * ds;
    super_SetDataObject(self,dobj);


#ifdef DPS_ENV
    if(menulist_SetMask(self->menus, (menulist_GetMask(self->menus) & ~VIEW_MODE) | EDIT_MODE)) {
	psview_PostMenus(self, NULL);
    }
#endif /* DPS_ENV */
    ds = textview_GetDefaultStyle((struct textview *)
				 self->header.iconview.bottomview);
    style_SetFontFamily(ds, "AndyType");
    style_SetFontSize(ds, style_ConstantFontSize, 10);
}

/* ---- printing through a printdev ----

   The inset prints the picture its PostScript draws, at its print size
   (pwidth by pheight points, scaled down to fit the column). The
   program's %%BoundingBox, if it has one, is the part of its space that
   fills that rectangle; without one the rectangle is 0 0 pwidth pheight
   of its space, as in the troff output. The device draws it (psdev
   copies it in, pdfdev has Ghostscript render it); if it cannot, or
   there is no program, a placeholder is drawn and counted as an inset
   that could not be printed. */

/* the line "Scan for bounds" puts before the program to move its
   bounding box to the origin */
#define AUTOBOUNDS_MARK "translate % inserted by ps inset at the request of user to make image visible"

static void PrintSize(struct psview *self, double *w, double *h)
{
    struct ps *psobj = (struct ps *) psview_GetDataObject(self);

    *w = (double) ps_GetPixelWidth(psobj);
    *h = (double) ps_GetPixelHeight(psobj);
    if (*w < 1.0) *w = 1.0;
    if (*h < 1.0) *h = 1.0;
}

/* The program, copied out of the child text; NULL if it is missing or
   only white space. */
static char *PSCode(struct psview *self, long *lenp)
{
    struct ps *psobj = (struct ps *) psview_GetDataObject(self);
    struct text *t = (psobj != NULL) ? (struct text *) ps_GetChild(psobj) : NULL;
    long len, i;
    char *code;

    if (t == NULL || (len = text_GetLength(t)) <= 0)
	return NULL;
    if ((code = (char *) malloc(len + 1)) == NULL)
	return NULL;
    text_CopySubString(t, 0, len, code, FALSE);
    for (i = 0; i < len && isspace((unsigned char) code[i]); i++)
	;
    if (i == len) {
	free(code);
	return NULL;
    }
    *lenp = len;
    return code;
}

/* The part of the program's space to print: its first complete
   %%BoundingBox line, else 0 0 by the print size. */
static void PSBox(struct psview *self, char *code, long len, double *bbox)
{
    char line[256], *p, *q, *e;
    double v[4];
    long n;
    int i;

    bbox[0] = bbox[1] = 0.0;
    PrintSize(self, &bbox[2], &bbox[3]);
    for (p = code; p != NULL && p < code + len; p = (q != NULL) ? q + 1 : NULL) {
	q = strchr(p, '\n');
	if (strncmp(p, "%%BoundingBox:", 14) != 0)
	    continue;
	n = (q != NULL ? q : code + len) - (p + 14);
	if (n >= (long) sizeof(line))
	    n = sizeof(line) - 1;
	memcpy(line, p + 14, n);
	line[n] = '\0';
	e = line;
	for (i = 0; i < 4; i++) {
	    char *s = e;

	    v[i] = strtod(s, &e);
	    if (e == s)
		break;
	}
	if (i < 4 || v[2] <= v[0] || v[3] <= v[1])
	    continue;
	if (strstr(code, AUTOBOUNDS_MARK) != NULL) {
	    v[2] -= v[0];
	    v[3] -= v[1];
	    v[0] = v[1] = 0.0;
	}
	for (i = 0; i < 4; i++)
	    bbox[i] = v[i];
	return;
    }
}

/* Placeholder labels: the plain one, and the two that say why. They go
   on paper, so they state the fact only. */
static char PlainLabel[] = "A ps inset could not be printed";
static char NoGsLabel[] = "PostScript figure not printed: Ghostscript is not installed";
static char FailedLabel[] = "PostScript figure not printed: could not render this PostScript";

/* What ez's message line says, for the person printing (print_JobNotes) */
static char NoGsOne[] = "PostScript inset not printed: install Ghostscript (brew install ghostscript) to print it";
static char NoGsMany[] = "PostScript insets not printed: install Ghostscript (brew install ghostscript) to print them";
static char FailedOne[] = "PostScript inset not printed: Ghostscript could not render its PostScript";
static char FailedMany[] = "PostScript insets not printed: Ghostscript could not render their PostScript";

/* the text printer's placeholder, drawn at the inset's size: a dashed
   gray box, the label in italic at its top left */
static void PSPlaceholder(struct printdev *d, double w, double h, char *msg)
{
    struct printfont *f = printfont_Lookup("andy", printfont_ITALIC);
    double size = 12.0;

    printdev_Save(d);
    printdev_ClipRect(d, 0.0, 0.0, w, h);
    printdev_SetRGB(d, 0.6, 0.6, 0.6);
    printdev_SetLineWidth(d, 0.75);
    printdev_SetDash(d, 3.0, 2.0);
    printdev_Rect(d, 0.5, 0.5, w - 1.0, h - 1.0);
    printdev_Stroke(d);
    printdev_SetDash(d, 0.0, 0.0);
    if (f != NULL) {
	/* the label is wrapped at spaces to the box's width; lines that
	   do not fit below are cut off by the clip */
	char *p = msg, *end = msg + strlen(msg);
	double y = (h > size + 4.0) ? h - size - 2.0 : 2.0;

	printdev_SetRGB(d, 0.35, 0.35, 0.35);
	printdev_SetFont(d, f, size);
	while (p < end && y > -size) {
	    char *brk = NULL, *q;

	    for (q = p; q <= end; q++)
		if (q == end || *q == ' ') {
		    if (brk != NULL && printfont_StringWidth(f, p, q - p, size) > w - 8.0)
			break;
		    brk = q;
		    if (q == end)
			break;
		}
	    printdev_ShowText(d, 4.0, y, p, (long) (brk - p));
	    p = brk;
	    while (p < end && *p == ' ')
		p++;
	    y -= size * 1.2;
	}
    }
    printdev_Restore(d);
}

void *psview__GetDevPrintInterface(struct psview *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

/* the print size, scaled down (never up) to the width offered */
void psview__DesiredPrintSize(struct psview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    double w, h;

    PrintSize(self, &w, &h);
    if (width > 0 && w > (double) width) {
	h = h * (double) width / w;
	w = (double) width;
    }
    *dw = (long) (w + 0.5);
    *dh = (long) (h + 0.5);
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}

/* The picture fills the box, origin bottom left. The number of
   placeholders drawn (0 or 1) is left as "printinsetsskipped". */
void psview__PrintDevRect(struct psview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    struct dataobject *dobj = psview_GetDataObject(self);
    double bbox[4];
    long res = printdev_EMBEDFAILED;
    long len = 0;
    char *code;

    if (logw <= 0 || logh <= 0 || dobj == NULL)
	return;
    code = PSCode(self, &len);
    if (code != NULL) {
	PSBox(self, code, len, bbox);
	res = printdev_EmbedPostScript(d, 0.0, 0.0, (double) logw, (double) logh, bbox, code, len);
	free(code);
    }
    if (res != printdev_EMBEDDONE) {
	if (code == NULL)
	    PSPlaceholder(d, (double) logw, (double) logh, PlainLabel);
	else if (res == printdev_EMBEDNOGS) {
	    PSPlaceholder(d, (double) logw, (double) logh, NoGsLabel);
	    print_NoteUnprinted((void *) dobj, NoGsOne, NoGsMany);
	}
	else {
	    PSPlaceholder(d, (double) logw, (double) logh, FailedLabel);
	    print_NoteUnprinted((void *) dobj, FailedOne, FailedMany);
	}
    }
    dataobject_Put(dobj, atom_Intern("printinsetsskipped"), atom_Intern("printoption"), res == printdev_EMBEDDONE ? 0L : 1L);
}

/* A document that is only a ps inset: one page, the picture at the top
   left of the margin box, scaled down to fit it. */
void psview__PrintDevDoc(struct psview *self, struct printdev *d, long pagew, long pageh)
{
    long marginw = (pagew >= 288) ? 72 : 0;	/* the text layout's margins */
    long marginh = (pageh >= 288) ? 72 : 0;
    long areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
    long w, h;

    if (areaw <= 0 || areah <= 0)
	return;
    psview_DesiredPrintSize(self, areaw, areah, view_NoSet, &w, &h);
    if (h > areah) {
	w = (long) ((double) w * (double) areah / (double) h + 0.5);
	h = areah;
	if (w < 1) w = 1;
    }
    if (!print_NewPage(print_UsualPageNumbering))
	return;
    printdev_Save(d);
    printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
    printdev_Translate(d, (double) marginw, (double) (marginh + areah - h));
    psview_PrintDevRect(self, d, w, h, NULL);
    printdev_Restore(d);
}
