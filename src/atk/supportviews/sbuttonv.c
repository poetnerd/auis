/* ********************************************************************* *\
 *         Copyright IBM Corporation 1991 - All Rights Reserved           *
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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/supportviews/RCS/sbuttonv.c,v 1.30 1993/12/17 15:41:27 rr2b Exp $";
#endif


#include <andrewos.h>
#include <stdio.h>
#include <class.h>

#include <environ.ih>
#include <fontdesc.ih>
#include <graphic.ih>
#include <im.ih>
#include <observe.ih>
#include <owatch.ih>
#include <cursor.ih>
#include <view.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>

#include "sbutton.ih"
#include "sbuttonv.eh"
static void DrawLabel(struct view *self, char *text, boolean lit, struct sbutton_prefs *prefs, double *fg, double *bg, long x, long y, long flags);
static void DrawText(struct view *self, struct fontdesc *font, long x, long y, char *text, int len, long flags);
static void EnsureInfo(struct sbuttonv *self);
static void InitFGBG(struct view *self, struct sbutton_prefs *prefs, double *fg, double *bg);
static void MyNewComputeColor(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color, double *result);
static void MyNewSetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color);
static void MyOldComputeColor(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color, double *result);
static void MyOldSetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color);
static void MySetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color);
static void OutputLabel(FILE *f, char *l);
static int RectEnclosesXY(struct rectangle *r, long x, long y);
static boolean definetriggers(struct sbutton *b, int i, struct sbutton_info *si, struct sbuttonv *self);

/* Defined constants and macros */
#if 0
#define DEBUG 1			/* turn on debugging */
#endif
#ifdef DEBUG
#define DBG(x) fprintf(stderr, "\nDebug: %s.", x);fflush(stderr);
#else
#define DBG(x) ;
#endif

#define NO_MSG "Push Me"

#define PROMPTFONT "andysans12b"
#define FONT "andysans"
#define FONTTYPE fontdesc_Bold
#define FONTSIZE 12
#define BUTTONDEPTH 4
#define ULSHADE 0.25 /* upper & left sides */
#define LRSHADE 0.75 /* lower & right sides */
#define TOPSHADE 0.50 /* face of button */
#define MOTIFBUTTONDEPTH 2
#define MOTIFULSHADE 0.10
#define MOTIFLRSHADE 0.50
#define MOTIFTOPSHADE 0.25
#define BUTTONPRESSDEPTH 2
#define TEXTPAD 2
#define EXTRATEXTPAD 3

#define TEXTINMIDDLE (graphic_BETWEENLEFTANDRIGHT | graphic_BETWEENTOPANDBOTTOM)
#define TEXTATLEFTMIDDLE (graphic_ATLEFT | graphic_BETWEENTOPANDBOTTOM)

#define DEFAULTSTYLE(style) ((style<0 || style>sbutton_MOTIF)?sbutton_MOTIF:(style))

#define BUTTONS(self) (sbuttonv_ButtonData(self)->buttons)

/* External Declarations */

/* Global Variables */
static struct atom *buttonpushed=NULL;
static boolean newcolors=TRUE;

static void InitFGBG(struct view *self, struct sbutton_prefs *prefs, double *fg, double *bg)
{

    char *bgcolor=sbutton_GetBackground(prefs);
    char *fgcolor=sbutton_GetForeground(prefs);
    char *deffg, *defbg;

    graphic_GetDefaultColors(&deffg, &defbg);

    if(bgcolor==NULL) bgcolor=defbg?defbg:"white";
    if(fgcolor==NULL) fgcolor=deffg?deffg:"black";

    /* This is necessary for consistent results on monochrome machines, the color setting functions try to pick a stipple on monochrome screens and they determine which stipple to use based on the fg (or bg for setfg) color in effect */ 
    /* The RGB after a name is only what the window system uses if it
       cannot parse the name: an unknown background is white, as for
       pushbutton, not black (which hid black text). */
    view_SetBackgroundColor(self, bgcolor, 65535L, 65535L, 65535L);
    view_SetForegroundColor(self, fgcolor, 0, 0, 0);
    view_SetBackgroundColor(self, bgcolor, 65535L, 65535L, 65535L);

    view_GetBGColor(self, &bg[0], &bg[1], &bg[2]);
    view_GetFGColor(self, &fg[0], &fg[1], &fg[2]);
    if((!(view_DisplayClass(self) & graphic_Monochrome)) && sbutton_GetBackground(prefs)==NULL && DEFAULTSTYLE(prefs->style)==sbutton_MOTIF && newcolors) {
	if(bg[0]==0.0 && bg[1]==0.0 && bg[2]==0.0) {
	    bg[0]=0.40;
	    bg[1]=0.40;
	    bg[2]=0.40;
	} else if(bg[0]==1.0 && bg[1]==1.0 && bg[2]==1.0) {
	    bg[0]=0.80;
	    bg[1]=0.80;
	    bg[2]=0.80;
	}
    }
}

static void MyOldComputeColor(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color, double *result)
{
    double pct=0.0;
    int style=DEFAULTSTYLE(prefs->style);
    switch(color) {
	case sbutton_LABELBG:
	case sbutton_BACKGROUND:
	    pct=0.0;
	    break;
	case sbutton_TOPSHADOW:
	    if(style==sbutton_MOTIF) pct=MOTIFULSHADE;
	    else pct=ULSHADE;
	    break;
	case sbutton_TOP:
	    switch(style) {
		case sbutton_MOTIF:
		    pct=MOTIFTOPSHADE;
		    break;
		case sbutton_THREEDEE:
		    pct=TOPSHADE;
		    break;
		default:
		    pct=0.0;
		    break;
	    }
	    break;
	case sbutton_BOTTOMSHADOW:
	    if(style==sbutton_MOTIF) pct=MOTIFLRSHADE;
	    else pct=LRSHADE;
	    break;
	case sbutton_LABELFG:
	case sbutton_FOREGROUND:
	    pct=1.0;
    }
    result[0]=foreground[0]*pct 
      + background[0]*(1.0-pct);
    result[1]=foreground[1]*pct 
      + background[1]*(1.0-pct);
    result[2]=foreground[2]*pct 
      + background[2]*(1.0-pct);
}

static void MyOldSetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color)
{
    double result[3];
    int style=DEFAULTSTYLE(prefs->style);
    
    if(prefs->colors[color]) view_SetForegroundColor(self, prefs->colors[color], 0, 0, 0);
    else {
	MyOldComputeColor(self, prefs, foreground, background, color, result);
	view_SetFGColor(self, result[0], 
			result[1], 
			result[2]);
    }
}


/* The new shadow colors, for a monochrome display or not; printing asks
   for color. */
static void NewComputeColor(boolean mono, double *foreground, double *background, int color, double *result)
{
    long br, bg, bb;
    long rr=0, rg=0, rb=0;

    br=(long)(background[0]*65535.0);
    bg=(long)(background[1]*65535.0);
    bb=(long)(background[2]*65535.0);
    
    switch(color) {
	case sbutton_LABELFG:
	case sbutton_FOREGROUND:
	    result[0]=foreground[0];
	    result[1]=foreground[1];
	    result[2]=foreground[2];
	    break;
	case sbutton_BOTTOMSHADOW:
	    if(mono && background[0]==background[1] && background[1]==background[2] && (background[2]==1.0 || background[2]==0.0)) {
		result[0]=1.0-background[0];
		result[1]=1.0-background[1];
		result[2]=1.0-background[2];
	    } else {
		graphic_ComputeShadow(br, bg, bb, &rr, &rg, &rb, shadows_BOTTOMSHADOW);
		result[0] = ((double)rr)/65535.0;
		result[1] = ((double)rg)/65535.0;
		result[2] = ((double)rb)/65535.0;
	    }
	    break;
	case sbutton_TOPSHADOW:
	    if(mono && background[0]==background[1] && background[1]==background[2] && (background[2]==1.0 || background[2]==0.0)) {
		result[0]=0.5;
		result[1]=0.5;
		result[2]=0.5;
	    } else {
		graphic_ComputeShadow(br, bg, bb, &rr, &rg, &rb, shadows_TOPSHADOW);
		result[0] = ((double)rr)/65535.0;
		result[1] = ((double)rg)/65535.0;
		result[2] = ((double)rb)/65535.0;
	    }
	    break;
	case sbutton_TOP:
	case sbutton_LABELBG:
	case sbutton_BACKGROUND:
	    result[0]=background[0];
	    result[1]=background[1];
	    result[2]=background[2];
	    break;
    }
}

static void MyNewComputeColor(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color, double *result)
{
    NewComputeColor((view_DisplayClass(self)&graphic_Monochrome)?TRUE:FALSE, foreground, background, color, result);
}

static void MyNewSetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color)
{
    double pct;
    double result[3];
    int style=DEFAULTSTYLE(prefs->style);
    
    if(prefs->colors[color]) view_SetForegroundColor(self, prefs->colors[color], 0, 0, 0);
    else {
	MyNewComputeColor(self, prefs, foreground, background, color, result);
	view_SetFGColor(self, result[0], result[1], result[2]);
    }
}

static void MySetShade(struct view *self, struct sbutton_prefs *prefs, double *foreground, double *background, int color)
{
    if(newcolors && DEFAULTSTYLE(prefs->style)==sbutton_MOTIF) MyNewSetShade(self, prefs, foreground, background, color);
    else MyOldSetShade(self, prefs, foreground, background, color);
}

void sbuttonv__SaveViewState(struct classheader *classID, struct view *self, struct sbuttonv_view_info *vi)
{
    vi->transfermode=view_GetTransferMode(self);
    view_GetFGColor(self, &vi->fgr, &vi->fgg, &vi->fgb);
    view_GetBGColor(self, &vi->bgr, &vi->bgg, &vi->bgb);
    vi->font=view_GetFont(self);
}

void sbuttonv__RestoreViewState(struct classheader *classID, struct view *self, struct sbuttonv_view_info *vi)
{
    view_SetTransferMode(self, vi->transfermode);
    view_SetBGColor(self, vi->bgr, vi->bgg, vi->bgb);
    view_SetFGColor(self, vi->fgr, vi->fgg, vi->fgb);
    view_SetBGColor(self, vi->bgr, vi->bgg, vi->bgb);
    view_SetFont(self, vi->font);
}

void sbuttonv__SafeDrawButton(struct classheader *classID, struct view *self, struct sbutton_info *si, struct rectangle *r)
{
    struct sbuttonv_view_info vi;
    sbuttonv_SaveViewState(self, &vi);
    sbuttonv_DrawButton(self, si, r);
    sbuttonv_RestoreViewState(self, &vi);
}

void sbuttonv__SizeForBorder(struct classheader *classID, struct view *self, enum sbuttonv_conv dir, int style, boolean lit, long w, long h, long *rw, long *rh)
{
    style=DEFAULTSTYLE(style);
    
    switch(style) {
	case sbutton_BOXEDRECT:
	    if(dir==sbuttonv_Enclosing) {
		*rw=w + 2*BUTTONDEPTH + 3;
		*rh=h + 2*BUTTONDEPTH + 3;
	    } else {
		*rw=w - (2*BUTTONDEPTH + 3);
		*rh=h - (2*BUTTONDEPTH + 3);
	    }
	    break;
	case sbutton_THREEDEE:
	    if(dir==sbuttonv_Enclosing) {
		*rw=w + 2*BUTTONDEPTH;
		*rh=h + 2*BUTTONDEPTH;
	    } else {
		*rw=w - 2*BUTTONDEPTH;
		*rh=h - 2*BUTTONDEPTH;
	    }
	    break;
	case sbutton_MOTIF:
	    if(dir==sbuttonv_Enclosing) {
		*rw=w + 2*MOTIFBUTTONDEPTH +4;
		*rh=h + 2*MOTIFBUTTONDEPTH +4;
	    } else {
		*rw=w - 2*MOTIFBUTTONDEPTH -4;
		*rh=h - 2*MOTIFBUTTONDEPTH -4;
	    }
	    break;
	case sbutton_PLAINBOX:
	    if(dir==sbuttonv_Enclosing) {
		*rw=w + 2;
		*rh=h + 2;
	    } else {
		*rw=w - 2;
		*rh=h - 2;
	    }
	    break;
	default:
	    *rw=w;
	    *rh=h;
	    break;
    }
}

void sbuttonv__DrawRectBorder(struct classheader *classID, struct view *self, struct rectangle *enclosing, struct sbutton_prefs *prefs, boolean inout, boolean draw, struct rectangle *interior)
{
    sbuttonv_DrawBorder(self, enclosing->left, enclosing->top, enclosing->width, enclosing->height, prefs, inout, draw, interior);
}

void sbuttonv__DrawBorder(struct classheader *classID, struct view *self, long x, long y, long w, long h, struct sbutton_prefs *prefs, boolean inout, boolean draw, struct rectangle *interior)
{
    struct rectangle Rect2;
    int bdepth, r_bot, r2_bot;
    struct rectangle r;
    int style;
    double foreground[3], background[3];
    int ts, bs;

    style=DEFAULTSTYLE(prefs->style);
    
    r.left=x;
    r.top=y;
    r.width=w;
    r.height=h;

    if(interior!=NULL) *interior=r;

    if(draw) {
	InitFGBG(self, prefs, &foreground[0], &background[0]);
	view_SetTransferMode(self, graphic_SOURCE);
	if ((style != sbutton_THREEDEE) && (style != sbutton_MOTIF)) {
	    /* Erase with TOP color, only if style is not 3-D (3-D draws all bits) */
	    MySetShade(self, prefs,  foreground, background, sbutton_TOP);
	    view_FillRectSize(self, r.left, r.top, r.width, r.height, NULL);
	}
	MySetShade(self, prefs,  foreground, background, sbutton_FOREGROUND);
    }
    
    switch (style) {
	case sbutton_BOXEDRECT:
	    /* Rect2 is the inner rect */
	    bdepth = (prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
	    Rect2.top = r.top + bdepth;
	    Rect2.left = r.left + bdepth;
	    Rect2.width = r.width - 2*bdepth - 1;
	    Rect2.height = r.height - 2*bdepth - 1;
	    if(draw) {
		view_DrawRectSize(self, r.left, r.top, r.width -1, r.height - 1);
		view_DrawRect(self, &Rect2);
	    }
	    if(interior) {
		interior->top=Rect2.top+1;
		interior->left=Rect2.left+1;
		interior->width=Rect2.width-2;
		interior->height=Rect2.height-2;
	    }
	    if(inout && draw) {
		view_SetTransferMode(self, graphic_INVERT);
		view_FillRect(self, &r, view_BlackPattern(self));
		view_FillRect(self, &Rect2, view_BlackPattern(self));
	    }

	    break;

	case sbutton_THREEDEE:
	case sbutton_MOTIF:
	    ts=sbutton_TOPSHADOW;
	    bs=sbutton_BOTTOMSHADOW;
	    if (style == sbutton_MOTIF) {
		bdepth = (prefs->bdepth > 0 ? prefs->bdepth : MOTIFBUTTONDEPTH);
		if(inout) {
		    ts=sbutton_BOTTOMSHADOW;
		    bs=sbutton_TOPSHADOW;
		}
	    } else bdepth = (prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
	    /* Rect2 is the inner (Text) region */
	    Rect2.top = r.top + bdepth;
	    Rect2.left = r.left + bdepth;
	    Rect2.width = r.width - 2*bdepth;
	    Rect2.height = r.height - 2*bdepth;
	    if(interior) *interior=Rect2;
	    r2_bot = (Rect2.top)+(Rect2.height);
	    r_bot = (r.top)+(r.height);

	    if(draw) {
		{
		    view_SetTransferMode(self, graphic_SOURCE);
		    MySetShade(self, prefs, foreground, background, ts);
		    view_FillRectSize(self, r.left, r.top, bdepth, r.height, NULL);	/* left bar */

		    MySetShade(self, prefs, foreground, background, bs);
		    view_FillRectSize(self, r.left + r.width - bdepth, r.top, bdepth, r.height, NULL); /* right bar */
		    view_FillTrapezoid(self, Rect2.left, r2_bot, Rect2.width, r.left, r_bot, r.width, NULL); /* lower trapz */

		    MySetShade(self, prefs,  foreground, background, ts);
		    view_FillTrapezoid(self, r.left, r.top, r.width, Rect2.left, Rect2.top, Rect2.width, NULL); /* upper trapz */
	
		    MySetShade(self, prefs,  foreground, background, sbutton_TOP);
		    view_FillRect(self, &Rect2, NULL); /* the middle box */
		}
	    }
	    break;

	case sbutton_PLAINBOX:
	    if(draw) view_DrawRectSize(self, r.left, r.top, r.width-1, r.height-1);
	    if(interior) {
		interior->left=r.left+1;
		interior->width=r.width-2;
		interior->top=r.top+1;
		interior->height=r.height-2;
	    }
	    /* FALLTHROUGH */
	default: ;
    } /* switch (style) */
    if(interior && interior->width<=0) interior->width=1;
    if(interior && interior->height<=0) interior->height=1;
}

void sbuttonv__InteriorBGColor(struct classheader *classID, struct view *self, struct sbutton_prefs *prefs, boolean lit, double *result)
{
    double topshade;
    double fore[3], back[3];
    struct sbuttonv_view_info vi;
    int style;
    
    sbuttonv_SaveViewState(self, &vi);
    
    InitFGBG(self, prefs, &fore[0], &back[0]);

    if(prefs->colors[sbutton_TOP]) {
	view_SetForegroundColor(self, prefs->colors[sbutton_TOP], 0, 0, 0);
	view_GetFGColor(self, result, result+1, result+2);
    } else {
	style=DEFAULTSTYLE(prefs->style);
	switch(style) {
	    case sbutton_MOTIF:
		if(newcolors) MyNewComputeColor(self, prefs, fore, back, sbutton_TOP, result);
		else MyOldComputeColor(self, prefs, fore, back, sbutton_TOP, result);
		break;
	    case sbutton_THREEDEE:
	    default:
		result[0]=back[0];
		result[1]=back[1];
		result[2]=back[2];
		break;
	}
    }
    sbuttonv_RestoreViewState(self, &vi);
}

static void DrawText(struct view *self, struct fontdesc *font, long x, long y, char *text, int len, long flags)
{
    if(flags==TEXTINMIDDLE && len==1 && font!=NULL) {
	long tx, ty;
	struct fontdesc_charInfo ci;
	fontdesc_CharSummary(font, view_GetDrawable(self), *text, &ci);
	tx = ci.width + 4;
	ty = ci.height + 4;
	view_MoveTo(self, x - tx/2 + ci.xOriginOffset + 2, y - ty/2 + ci.yOriginOffset +2);
	view_DrawText(self, text, len, 0);
    } else {
	view_MoveTo(self, x, y);
	view_DrawText(self, text, len, flags);
    }
}

#define SOMEFONT(prefs) (sbutton_GetFont(prefs)?sbutton_GetFont(prefs):fontdesc_Create(FONT, FONTTYPE, FONTSIZE))

static void DrawLabel(struct view *self, char *text, boolean lit, struct sbutton_prefs *prefs, double *fg, double *bg, long x, long y, long flags)
{
    int style;
    int len;
    int slb, slf;
    struct fontdesc *my_fontdesc;

    if(*text=='\0') return;

    len=strlen(text);
    
    style = DEFAULTSTYLE(sbutton_GetStyle(prefs));

    if (!(my_fontdesc = sbutton_GetFont(prefs))) {
	my_fontdesc= fontdesc_Create(FONT, FONTTYPE, FONTSIZE);
    }
    if (my_fontdesc) {
	view_SetFont(self, my_fontdesc);
    }

    slb=sbutton_LABELBG;
    slf=sbutton_LABELFG;
    view_SetTransferMode(self, graphic_BLACK);
    switch(style) {
	case sbutton_THREEDEE:
	    if(lit) {
		slb=sbutton_LABELFG;
		slf=sbutton_LABELBG;
	    }
	    /* FALLTHROUGH */
	case sbutton_MOTIF:
	    MySetShade(self, prefs, fg, bg, slb);
	    DrawText(self, my_fontdesc, x+1, y, text, len, flags);
	    DrawText(self, my_fontdesc, x, y+1, text, len, flags);
	    DrawText(self, my_fontdesc, x+1, y+1, text, len, flags);

	    MySetShade(self, prefs, fg, bg,  slf);
	    DrawText(self, my_fontdesc, x, y, text, len, flags);
	    break;
	case sbutton_PLAINBOX:
	case sbutton_BOXEDRECT:
	default:
	    MySetShade(self, prefs, fg, bg, sbutton_LABELFG);
	    DrawText(self, my_fontdesc, x, y, text, len, flags);
    }
}
    
void sbuttonv__DrawLabel(struct classheader *classID, struct view *self, char *text, long x, long y, struct sbutton_prefs *prefs, boolean lit, long flags)
{
    
    double fg[3], bg[3];

    if(text==NULL || *text=='\0') return;
    
    InitFGBG(self, prefs, fg, bg);

    if(flags<0) flags=TEXTINMIDDLE;
    DrawLabel(self, text, lit, prefs, fg, bg, x, y, flags);
}

void sbuttonv__DrawButtonLabel(struct classheader *classID, struct view *self, char *text, struct rectangle *interior, struct sbutton_prefs *prefs, boolean lit)
{
    long tx, ty;
    int style=DEFAULTSTYLE(sbutton_GetStyle(prefs));
    if(style==sbutton_BOXEDRECT) {
	tx = TEXTPAD + interior->left + ((interior->width-1) / 2);
	ty = TEXTPAD + interior->top + ((interior->height-1) /2);
    } else {
	tx = interior->left + ((interior->width-1) / 2);
	ty = interior->top + ((interior->height-1) / 2);
    }
    sbuttonv_DrawLabel(self, text, tx, ty, prefs, lit, -1);
}

void sbuttonv__DrawButton(struct classheader *classID, struct view *self, struct sbutton_info *si, struct rectangle *r)
{
    int style;
    struct rectangle Rect2;
    int tx, ty;
    int bdepth, r_bot, r2_bot;
    char *text=si->label?si->label:NO_MSG;
    double fg[3], bg[3];
    struct fontdesc *my_fontdesc=SOMEFONT(si->prefs);
    struct graphic *my_graphic=view_GetDrawable(self);
    long lwidth=0, lheight=0;
    unsigned long flags=TEXTINMIDDLE;
    
    if(my_fontdesc==NULL || my_graphic==NULL) return;
    
    if(strlen(text)==1) {
	struct fontdesc_charInfo ci;
	fontdesc_CharSummary(my_fontdesc, my_graphic, *text, &ci);
	lwidth=ci.width+4;
    } else {
	fontdesc_StringSize(my_fontdesc, my_graphic, text, &lwidth, &lheight);
    }
    style = DEFAULTSTYLE(sbutton_GetStyle(si->prefs));
    
    InitFGBG(self, si->prefs, fg, bg);
       
    view_SetTransferMode(self, graphic_SOURCE);
    if ((style != sbutton_THREEDEE) && (style != sbutton_MOTIF)) {
	/* Erase with top color, only if style is not 3-D (3-D draws all bits) */
	MySetShade(self, si->prefs,  fg, bg, sbutton_TOP);
	view_FillRectSize(self, r->left, r->top, r->width, r->height, NULL);
    }
    MySetShade(self, si->prefs,  fg, bg, sbutton_FOREGROUND);
    switch (style) {
	case sbutton_BOXEDRECT:
	    /* Rect2 is the inner rect */
	    bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth - 1;
	    Rect2.height = r->height - 2*bdepth - 1;
	    if(lwidth>Rect2.width) {
		tx = TEXTPAD + Rect2.left;
		flags=TEXTATLEFTMIDDLE;
	    } else tx = TEXTPAD + Rect2.left + ((Rect2.width-1) / 2);
	    ty = TEXTPAD + Rect2.top + ((Rect2.height-1) /2);
	    view_SetTransferMode(self, graphic_COPY);
	    view_DrawRectSize(self, r->left, r->top, r->width -1, r->height - 1);
	    view_DrawRect(self, &Rect2);
	    break;

	case sbutton_MOTIF:
	case sbutton_THREEDEE:
	    if (style == sbutton_MOTIF) {
		bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : MOTIFBUTTONDEPTH);
	    } else {
		bdepth = (si->prefs->bdepth > 0? si->prefs->bdepth : BUTTONDEPTH);
	    }


	    /* Rect2 is the inner (Text) region */
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth;
	    Rect2.height = r->height - 2*bdepth;

	    r2_bot = (Rect2.top)+(Rect2.height);
	    r_bot = (r->top)+(r->height);


	    view_SetTransferMode(self, graphic_COPY);
	    MySetShade(self, si->prefs,  fg, bg, sbutton_TOPSHADOW);
	    view_FillRectSize(self, r->left, r->top, bdepth, r->height, NULL);	/* left bar */

	    MySetShade(self, si->prefs,  fg, bg, sbutton_BOTTOMSHADOW);
	    view_FillRectSize(self, r->left + r->width - bdepth, r->top, bdepth, r->height, NULL); /* right bar */
	    view_FillTrapezoid(self, Rect2.left, r2_bot, Rect2.width, r->left, r_bot, r->width, NULL); /* lower trapz */

	    MySetShade(self, si->prefs,  fg, bg, sbutton_TOPSHADOW);
	    view_FillTrapezoid(self, r->left, r->top, r->width, Rect2.left, Rect2.top, Rect2.width, NULL); /* upper trapz */

	    MySetShade(self, si->prefs,  fg, bg, sbutton_TOP);
	    view_FillRect(self, &Rect2, NULL); /* the middle box */

	    MySetShade(self, si->prefs,  fg, bg, sbutton_FOREGROUND);

	    if(lwidth>Rect2.width) {
		tx = Rect2.left + TEXTPAD;
		flags=TEXTATLEFTMIDDLE;
	    } else tx = Rect2.left + ((Rect2.width-1) / 2);
	    ty = Rect2.top + ((Rect2.height-1) / 2);
	    
	    break;

	case sbutton_PLAINBOX:
	    
	    view_SetTransferMode(self, graphic_BLACK);
	    view_DrawRectSize(self, r->left, r->top, r->width-1, r->height-1);

	    if(lwidth>r->width) {
		tx = r->left + TEXTPAD;
		flags=TEXTATLEFTMIDDLE;
	    } else tx = r->left + ((r->width-1) / 2);
	    ty = r->top + ((r->height-1) / 2);

	    
	    break;

	default: /* PLAIN */
	    if(lwidth>r->width) {
		tx= r->left + TEXTPAD;
		flags=TEXTATLEFTMIDDLE;
	    } else tx = r->left + ((r->width-1) / 2);
	    ty = r->top + ((r->height-1) / 2);
	    break;
    } /* switch (style) */
    DrawLabel(self, text, FALSE, si->prefs, fg, bg, tx, ty, flags);
    if(si->lit) sbuttonv_HighlightButton(self, si, r);
}

boolean sbuttonv__InitializeClass(struct classheader *c)
{
    buttonpushed=atom_Intern("buttonpushed");
    if(buttonpushed==NULL) return FALSE;
    newcolors = environ_GetProfileSwitch("UseNewShadows", FALSE);
    newcolors = environ_GetProfileSwitch("SButtonUseNewShadows", newcolors);
    return(TRUE);
}

boolean sbuttonv__InitializeObject(struct classheader *c, struct sbuttonv *self)
{
/*
  Set up the data for each instance of the object.
*/
    self->lwidth=self->lheight=(-1);
    
    self->bcount=0;
    
    self->info=NULL;
    
    self->dotriggers=TRUE;
    
    self->activebuttons=sbuttonv_LEFTBUTTON | sbuttonv_RIGHTBUTTON;
    
    self->vborder=environ_GetProfileInt("sbuttonvborder", 5);
    self->hborder=environ_GetProfileInt("sbuttonhborder", 5);

    self->hspacing=environ_GetProfileInt("sbuttonhspacing", 5);
    self->vspacing=environ_GetProfileInt("sbuttonvspacing", 5);
    self->needredraw=FALSE;
    self->lastbutton=0;
    self->forceupdate=FALSE;
    self->lasthighlight=(-1);
    self->awaitingUpdate = 0;
    observable_DefineTrigger(self, buttonpushed);
    return(TRUE);
}

unsigned char sbuttonv__SetActiveMouseButtons(struct sbuttonv *self, unsigned char active, unsigned char deactive)
{
    unsigned char oldbs=self->activebuttons;
    self->activebuttons|=active;
    self->activebuttons&=~deactive;
    return oldbs;
}

void sbuttonv__LinkTree(struct sbuttonv *self, struct view *parent)
{
    super_LinkTree(self, parent);

} /* sbuttonv__LinkTree */



void sbuttonv__FinalizeObject(struct classheader *c, struct sbuttonv *self)
{
    if(self->info) free(self->info);
}

static void EnsureInfo(struct sbuttonv *self)
{
    struct sbutton *b=sbuttonv_ButtonData(self);
    long ocount=self->bcount;
    if(b->count!=self->bcount) {
	self->bcount=b->count;

	if(self->info) self->info=(struct sbuttonv_info *)realloc(self->info, self->bcount*sizeof(struct sbuttonv_info));
	else self->info=(struct sbuttonv_info *)malloc(self->bcount*sizeof(struct sbuttonv_info));
	if(!self->info) self->bcount=0;
	while(ocount<self->bcount) {
	    self->info[ocount].drawflag=sbutton_LABELCHANGED;
	    ocount++;
	}
    }
}

#define MAXWIDTH(col, max, left) ((col)<(left)?max+1:max)
#define MAXHEIGHT(row, max, left) ((row)<(left)?max+1:max)

/* The rectangle of every button in the box vr, into info[i].rect: rows and
   columns from the top left, the last button first; a short last row
   shares out the whole width.  Gives the column width, the width in the
   last row, and the row height. */
static void LayoutButtons(struct sbuttonv *self, struct sbutton *b, struct rectangle *vr, struct sbuttonv_info *info, int *pmaxwidth, int *pspecialwidth, int *pmaxheight)
{
    int count=b->count;
    int maxwidth=(rectangle_Width(vr) - 2*self->hborder + self->hspacing)/b->cols;
    int maxheight=(rectangle_Height(vr) - 2*self->vborder + self->vspacing)/b->rows;
    int x=rectangle_Left(vr) + self->hborder, y=rectangle_Top(vr) + self->vborder;
    int vleftovers=(rectangle_Height(vr)  - 2*self->vborder + self->vspacing) % b->rows;
    int hleftovers=(rectangle_Width(vr) - 2*self->hborder + self->hspacing) % b->cols;
    int col=0;
    int row=0;

    *pmaxwidth=*pspecialwidth=maxwidth;
    *pmaxheight=maxheight;
    while(--count>=0) {
	rectangle_SetRectSize( &info[count].rect, x, y, MAXWIDTH(col, maxwidth, hleftovers) - self->hspacing, MAXHEIGHT(row, maxheight, vleftovers) - self->vspacing);
	x+=MAXWIDTH(col, maxwidth, hleftovers);
	col++;
	if(x + MAXWIDTH(col, maxwidth-1, hleftovers) + self->hborder - self->hspacing> rectangle_Right(vr)) {
	    col=0;
	    x=rectangle_Left(vr) + self->hborder;
	    if(count>0 && count<b->cols) {
		/* a short last row shares out the same width the full rows
		   do; its leftover pixels are of that width, not of the whole
		   box (which could push its last button off the bottom) */
		*pspecialwidth = maxwidth = (rectangle_Width(vr) - 2*self->hborder + self->hspacing)/count;
		hleftovers=(rectangle_Width(vr) - 2*self->hborder + self->hspacing)%count;
	    }
	    y+=MAXHEIGHT(row, maxheight, vleftovers);
	    row++;
	}
    }
}

void sbuttonv__FullUpdate(struct sbuttonv *self, enum view_UpdateType type, long left, long top, long width, long height)
{
/*
  Redisplay this object.  Specifically, set my font, and put my text label
  in the center of my display box. */
  struct rectangle vr;
  struct sbutton *b =  sbuttonv_ButtonData(self);
  int redraw;
  
  sbuttonv_GetLogicalBounds(self, &vr);

  self->lwidth=vr.width;
  self->lheight=vr.height;
  
  if(sbutton_GetMattePrefs(b)) sbuttonv_DrawRectBorder((struct view *)self, &vr, sbutton_GetMattePrefs(b), TRUE, TRUE, &vr);
  
  switch (type) {
    case view_FullRedraw:
    case view_LastPartialRedraw:
      redraw = 1;
      break;
    case view_MoveNoRedraw:
      redraw = 0;
      break;
  case view_PartialRedraw:
      return;
    case view_Remove:
     return;
    default:
      redraw = 1;
  }


  if (b) {
      int count;
      int maxwidth, specialwidth, maxheight;
      struct sbuttonv_view_info v;

      if(redraw) sbuttonv_SaveViewState((struct view *)self, &v);
      EnsureInfo(self);

      LayoutButtons(self, b, &vr, self->info, &maxwidth, &specialwidth, &maxheight);
      self->maxwidth=maxwidth;
      self->specialwidth=specialwidth;
      self->maxheight=maxheight;
      if(redraw) {
	  for(count=b->count-1;count>=0;count--) {
	      self->info[count].drawflag=0;
	      sbuttonv_DrawButton((struct view *)self, &BUTTONS(self)[count], &self->info[count].rect);
	  }
      }
      if(redraw) sbuttonv_RestoreViewState((struct view *)self, &v);
  } /* if (b && redraw) */
}


void sbuttonv__Update(struct sbuttonv *self)
{

    struct sbutton *b=sbuttonv_ButtonData(self);
    struct rectangle r;
    int i;
    sbuttonv_GetLogicalBounds(self, &r);

    self->awaitingUpdate=FALSE;

    if(self->needredraw || self->bcount!=b->count || r.width!=self->lwidth || r.height!=self->lheight) {
	self->needredraw=FALSE;
	sbuttonv_EraseRect(self, &r);
	sbuttonv_FullUpdate(self, view_FullRedraw, r.left, r.top, r.width, r.height);
	return;
    }

    for(i=0;i<self->bcount;i++) {
	if(self->info[i].drawflag&sbutton_LABELCHANGED) sbuttonv_DrawButton((struct view *)self, &BUTTONS(self)[i], &self->info[i].rect);
	else if(self->info[i].drawflag&sbutton_ACTIVATIONCHANGED) {
	    if(sbutton_GetLit(b, i))
		sbuttonv_HighlightButton(self, &sbutton_GetButtons(b)[i], &self->info[i].rect);
	    else sbuttonv_UnHighlightButton(self, &sbutton_GetButtons(b)[i], &self->info[i].rect);
	}
	self->info[i].drawflag=0;
    }
    im_FlushGraphics(sbuttonv_GetIM(self));
}


static int RectEnclosesXY(struct rectangle *r, long x, long y)
{
  return(   ( ((r->top)  <= y) && ((r->top + r->height) >= y) )
	 && ( ((r->left) <= x) && ((r->left + r->width) >= x) )
	 );
}


void sbuttonv__HighlightButton(struct classheader *classID, struct view *self, struct sbutton_info *si, struct rectangle *r)
{
    struct rectangle Rect2;
    struct fontdesc *my_fontdesc;
    int tx, ty;
    int bdepth, r2_bot, r_bot;
    struct sbuttonv_view_info vi;
    int style=DEFAULTSTYLE(sbutton_GetStyle(si->prefs));
    char *text=si->label?si->label:NO_MSG;
    double fg[3], bg[3];
    
    sbuttonv_SaveViewState(self, &vi);

    InitFGBG(self, si->prefs, fg, bg);

    switch (style) {
	case sbutton_PLAIN:
	case sbutton_PLAINBOX:
	    view_SetTransferMode(self, graphic_INVERT);
	    view_FillRect(self, r, view_BlackPattern(self));
	    break;

	case sbutton_BOXEDRECT:
	    /* Rect2 is the inner si->r */
	    bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth;
	    Rect2.height = r->height - 2*bdepth;

	    view_SetTransferMode(self, graphic_INVERT);
	    view_FillRect(self, r, view_BlackPattern(self));
	    view_FillRect(self, &Rect2, view_BlackPattern(self));

	    break;

	case sbutton_MOTIF:
	case sbutton_THREEDEE:
	    if (style == sbutton_MOTIF) {
		bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : MOTIFBUTTONDEPTH);
	    } else {
		bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    }

	    /* Rect2 is the inner (Text) region */
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth;
	    Rect2.height = r->height - 2*bdepth;
	    r2_bot = (Rect2.top)+(Rect2.height);
	    r_bot = (r->top)+(r->height);

	    if (style == sbutton_MOTIF) {
		view_SetTransferMode(self, graphic_COPY);
		MySetShade(self, si->prefs,  fg, bg, sbutton_BOTTOMSHADOW);
		view_FillRectSize(self, r->left, r->top, bdepth, r->height, NULL);	/* left bar */

		MySetShade(self, si->prefs,  fg, bg, sbutton_TOPSHADOW);
		view_FillRectSize(self, r->left + r->width - bdepth, r->top, bdepth, r->height, NULL); /* right bar */
		view_FillTrapezoid(self, Rect2.left, r2_bot, Rect2.width, r->left, r_bot, r->width, NULL); /* lower trapz */

		MySetShade(self, si->prefs,  fg, bg, sbutton_BOTTOMSHADOW);
		view_FillTrapezoid(self, r->left, r->top, r->width, Rect2.left, Rect2.top, Rect2.width, NULL); /* upper trapz */

		MySetShade(self, si->prefs,  fg, bg, sbutton_FOREGROUND);

	    } else {
		if (!(my_fontdesc = sbutton_GetFont(si->prefs))) {
		    my_fontdesc= fontdesc_Create(FONT, FONTTYPE, FONTSIZE);
		}
		if (my_fontdesc) {
		    view_SetFont(self, my_fontdesc);
		}

		tx = r->left + ((r->width-1) / 2);
		ty = r->top + ((r->height-1) / 2);
		DrawLabel(self, text, TRUE, si->prefs, fg, bg, tx, ty, TEXTINMIDDLE);
	    } /* MOTIF? */

	    break;
    }
    sbuttonv_RestoreViewState(self, &vi);
    si->lit = 1;
}


void sbuttonv__UnHighlightButton(struct classheader *classID, struct view *self, struct sbutton_info *si, struct rectangle *r)
{
    struct rectangle Rect2;
    int tx, ty;
    int bdepth, r2_bot, r_bot;
    char *text=si->label?si->label:NO_MSG;
    double fg[3], bg[3];
    int style=DEFAULTSTYLE(sbutton_GetStyle(si->prefs));
    
    struct sbuttonv_view_info vi;
    sbuttonv_SaveViewState(self, &vi);
    InitFGBG(self, si->prefs, fg, bg);
    
    switch (style) {
	case sbutton_PLAIN:
	case sbutton_PLAINBOX:
	    view_SetTransferMode(self, graphic_INVERT);
	    view_FillRect(self, r, view_BlackPattern(self));
	    break;

	case sbutton_BOXEDRECT:
	    /* Rect2 is the inner rect */
	    bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth;
	    Rect2.height = r->height - 2*bdepth;

	    view_SetTransferMode(self, graphic_INVERT);
	    view_FillRect(self, r, view_BlackPattern(self));
	    view_FillRect(self, &Rect2, view_BlackPattern(self));

	    break;

	case sbutton_MOTIF:
	case sbutton_THREEDEE:
	    if (style == sbutton_MOTIF) {
		bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : MOTIFBUTTONDEPTH);
	    } else {
		bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    }


	    /* Rect2 is the inner (Text) region */
	    Rect2.top = r->top + bdepth;
	    Rect2.left = r->left + bdepth;
	    Rect2.width = r->width - 2*bdepth;
	    Rect2.height = r->height - 2*bdepth;
	    r2_bot = (Rect2.top)+(Rect2.height);
	    r_bot = (r->top)+(r->height);

	    if (style == sbutton_MOTIF) {
		view_SetTransferMode(self, graphic_COPY);
		MySetShade(self, si->prefs,  fg, bg, sbutton_TOPSHADOW);
		view_FillRectSize(self, r->left, r->top, bdepth, r->height, NULL);	/* left bar */

		MySetShade(self, si->prefs,  fg, bg, sbutton_BOTTOMSHADOW);
		view_FillRectSize(self, r->left + r->width - bdepth, r->top, bdepth, r->height, NULL); /* right bar */
		view_FillTrapezoid(self, Rect2.left, r2_bot, Rect2.width, r->left, r_bot, r->width, NULL); /* lower trapz */

		MySetShade(self, si->prefs,  fg, bg, sbutton_TOPSHADOW);
		view_FillTrapezoid(self, r->left, r->top, r->width, Rect2.left, Rect2.top, Rect2.width, NULL); /* upper trapz */

		MySetShade(self, si->prefs,  fg, bg, sbutton_FOREGROUND);

	    } else {
		tx = r->left + ((r->width-1) / 2);
		ty = r->top + ((r->height-1) / 2);
		
		DrawLabel(self, text, FALSE, si->prefs, fg, bg, tx, ty, TEXTINMIDDLE);
	    } /* MOTIF? */

	    break;
    }
    sbuttonv_RestoreViewState(self, &vi);
    si->lit=FALSE;
}


int sbuttonv__WhichButton(struct sbuttonv *self, long x, long y)
{
    int row, col, spill, button;
    int i;
    struct sbutton *b=sbuttonv_ButtonData(self);
    row=(y-self->vborder)/(self->maxheight);
    if(row<0 || row>=b->rows) return -1;
    spill=b->count-(row+1)*b->cols;
    if(spill<0) {
	col=(x-self->hborder)/self->specialwidth;
    } else col = (x - self->hborder)/self->maxwidth;
    if(col<0 ||col>=b->cols) return -1;
   
    button=b->count - row*b->cols - col -1;
   
    if(button>=0 && button<b->count) {
	if(x>=rectangle_Left(&self->info[button].rect) && x<rectangle_Right(&self->info[button].rect) && y>=rectangle_Top(&self->info[button].rect) && y<rectangle_Bottom(&self->info[button].rect)) return button;
	else for(i=0;i<b->count;i++) { if(x>=rectangle_Left(&self->info[i].rect) && x<rectangle_Right(&self->info[i].rect) && y>=rectangle_Top(&self->info[i].rect) && y<rectangle_Bottom(&self->info[i].rect)) return i;
	}
	return button;
    } else return -1;
}

boolean sbuttonv__Touch(struct sbuttonv *self, int ind, enum view_MouseAction action)
{
    struct cursor *wait_cursor;
    struct sbutton *b=sbuttonv_ButtonData(self);
    struct owatch_data *w1, *w2;
    if(action!=view_LeftUp && action!=view_RightUp) return TRUE;
    w1=owatch_Create(self);
    w2=owatch_Create(b);
    if (ind>=0 && ind<b->count && BUTTONS(self)[ind].lit && (self->activebuttons&sbuttonv_LEFTBUTTON) || (action==view_RightUp && self->activebuttons&sbuttonv_RIGHTBUTTON)) {
	if (wait_cursor = cursor_Create(self)) {
	    cursor_SetStandard(wait_cursor, Cursor_Wait);
	    im_SetProcessCursor(wait_cursor);
	    sbutton_Actuate(b, self->lastbutton);
	    if(owatch_Check(w1) && self->dotriggers) {
		
		if(owatch_Check(w2) && sbutton_GetTrigger(b, ind)) {
		    sbuttonv_PullTrigger(self, sbutton_GetTrigger(b, ind));
		} else {
		    sbuttonv_PullTrigger(self, buttonpushed);
		}
	    }
	    im_SetProcessCursor(NULL);
	    cursor_Destroy(wait_cursor);
	}
    }
    return owatch_CheckAndDelete(w1) && owatch_CheckAndDelete(w2);
}


struct view * sbuttonv__Hit(struct sbuttonv *self, enum view_MouseAction action, long x, long y, long numclicks)
{
    /*
      Handle the button event.  Currently, semantics are:

      Left/Right Down  -- Draw button pressed
      Left/Right Up    -- draw button at rest, pull trigger
      Left/Right Movement     -- unhighlight if moved off, highlight if moved on
	  */
    struct sbutton *b=sbuttonv_ButtonData(self);
    struct rectangle r;
    sbuttonv_GetLogicalBounds(self, &r);
    if(!b->count) return((struct view *)self);

    if(!RectEnclosesXY(&r, x, y)) {
	if( self->lasthighlight>=0 && self->lasthighlight<b->count) {
	    
	    sbutton_DeActivateButton(b, self->lasthighlight);
	    self->lasthighlight=(-1);
	}
	return((struct view *)self);
    }
    self->lastbutton=sbuttonv_WhichButton(self, x, y);
    if(self->lastbutton<0) {
	if(self->lasthighlight>=0 && self->lasthighlight<b->count) { 
	    sbutton_DeActivateButton(b, self->lasthighlight);
	    
	    self->lasthighlight=(-1);
	}
	return((struct view *)self);
    }
    if(self->lastbutton>=self->bcount) {
	return ((struct view *)self);
    }
    if(sbuttonv_Touch(self, self->lastbutton, action)) {
	switch (action) {
	    case view_RightMovement:
	    case view_RightDown:
	    case view_LeftDown:
	    case view_LeftMovement: {

		if(self->lasthighlight!=self->lastbutton && self->lasthighlight>=0 && self->lasthighlight<b->count) { 
		    sbutton_DeActivateButton(b, self->lasthighlight);
		   
		    self->lasthighlight=(-1);
		}


		self->lasthighlight=self->lastbutton;

		if(!sbutton_GetLit(b, self->lastbutton)) sbutton_ActivateButton(b, self->lastbutton);
		}
		break;
	    case view_RightUp:
	    case view_LeftUp: {
		if(self->lasthighlight>=0 && self->lasthighlight<b->count) { 
		    sbutton_DeActivateButton(b, self->lasthighlight);
		    
		    self->lasthighlight=(-1);
		}
		}
		break;
	}
    }
    return((struct view *)self);
}


void sbuttonv__ObservedChanged(struct sbuttonv *self, struct observable *b, long v)
{
    struct sbutton *b2=sbuttonv_ButtonData(self);
    long bchange=(v>=sbutton_CHANGEBASE && v<sbutton_CHANGEBASE+self->bcount)?v-sbutton_CHANGEBASE:-1;
    long change=sbutton_GetChangeType(b2);
    int i;
	
    if(b2!=b || v==observable_OBJECTDESTROYED) return;

    self->needredraw=FALSE;
    
    if(self->bcount != b2->count || change & sbutton_SIZECHANGED || change&(sbutton_LABELCHANGED | sbutton_FONTCHANGED | sbutton_SIZECHANGED | sbutton_STYLECHANGED)) {
	self->needredraw=TRUE;
	sbuttonv_WantNewSize(self, self);
    }

    if(change&sbutton_ALLCHANGED) {
	for(i=0;i<self->bcount;i++) self->info[i].drawflag|=sbutton_LABELCHANGED;
    }
    
    if(bchange<0) {
	super_ObservedChanged(self, b, observable_OBJECTCHANGED);
	return;
    }
    
    if(change&sbutton_TRIGGERCHANGED) {
	if(sbutton_GetTrigger(b2, bchange)) {
	    observable_DefineTrigger(self, sbutton_GetTrigger(b2, bchange));
	    return;
	}
    }

    if(change&(sbutton_LABELCHANGED | sbutton_FONTCHANGED | sbutton_STYLECHANGED)) self->info[bchange].drawflag|=sbutton_LABELCHANGED;

    if(change&sbutton_ACTIVATIONCHANGED) {
	self->forceupdate=TRUE;
	self->info[bchange].drawflag|=sbutton_ACTIVATIONCHANGED;
    }
	
    super_ObservedChanged(self, b, observable_OBJECTCHANGED);
}


enum view_DSattributes sbuttonv__DesiredSize(struct sbuttonv *self, long width, long height, enum view_DSpass pass, long *desired_width, long *desired_height)
{
    /* 
      Tell parent that this object  wants to be as big as the box around its
      text string.  For some reason IM allows resizing of this object. (BUG)
      */
    long maxheight=0;
    long maxwidth=0;
    struct fontdesc *my_fontdesc;
    struct FontSummary *my_FontSummary = NULL;
    struct graphic *my_graphic;
    struct sbutton *b = sbuttonv_ButtonData(self);
    int style;
    int count=b->count;
    
    my_graphic = (struct graphic *)sbuttonv_GetDrawable(self);
    if(!b || my_graphic == NULL) {
	*desired_width=256;
	*desired_height=256;
	return view_HeightFlexible|view_WidthFlexible;
    }
    
    while(--count>=0) {
	long lwidth, lheight=1;
	struct sbutton_prefs *prefs=sbutton_GetPrefs(b, count);
	int bdepth;
	style = DEFAULTSTYLE(sbutton_GetStyle(prefs));
	if (!(my_fontdesc = sbutton_GetFont(prefs))) {
	    my_fontdesc= fontdesc_Create(FONT, FONTTYPE, FONTSIZE);
	}
	if (my_fontdesc) {
	    char *label=sbutton_GetLabel(b, count) ? sbutton_GetLabel(b, count) : NO_MSG;
	    struct fontdesc_charInfo ci;
	    /* every style below reads my_FontSummary: fetch it for a
	       one-letter label too (it was left unset there) */
	    my_FontSummary = fontdesc_FontSummary(my_fontdesc, my_graphic);
	    if(strlen(label)==1) {
		fontdesc_CharSummary(my_fontdesc, my_graphic, *label, &ci);
		lwidth=ci.width+4;
		lheight=ci.height+4;
	    } else {

		fontdesc_StringSize(my_fontdesc, my_graphic, label, &lwidth, &lheight);
		my_FontSummary =  fontdesc_FontSummary(my_fontdesc, my_graphic);
		if(my_FontSummary) lheight=my_FontSummary->maxHeight;
		
	    }
	}
	switch (style) {
	    case sbutton_PLAIN:
	    case sbutton_PLAINBOX:
		lwidth += 2*TEXTPAD + 2*EXTRATEXTPAD;
		if(lwidth>maxwidth) maxwidth=lwidth;
		if (my_FontSummary && lheight + 2*TEXTPAD > maxheight) maxheight = lheight + 2*TEXTPAD;
		break;
	    case sbutton_MOTIF:
		bdepth = (prefs->bdepth > 0 ? prefs->bdepth : MOTIFBUTTONDEPTH);
		lwidth = lwidth + 2*TEXTPAD + 2*bdepth;
		if(lwidth>maxwidth) maxwidth=lwidth;
		if (my_FontSummary) {
		    lheight = lheight + 2*TEXTPAD + 2*bdepth;
		    if(lheight > maxheight) maxheight = lheight;
		}
		break;
	    case sbutton_BOXEDRECT:
	    case sbutton_THREEDEE:
		bdepth = (prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
		lwidth = lwidth + 2*TEXTPAD + 2*bdepth;
		if(lwidth>maxwidth) maxwidth=lwidth;
		if (my_FontSummary) {
		    lheight = lheight + 2*TEXTPAD + 2*bdepth;
		    if(lheight > maxheight) maxheight = lheight;
		}
		break;
	}
    }
   
    *desired_height=(maxheight+self->vspacing)*b->rows + 2*self->vborder - self->vspacing;
    *desired_width=(maxwidth+self->hspacing)*b->cols + 2*self->hborder - self->hspacing;
    return view_Fixed;
}

void sbuttonv__GetOrigin(struct sbuttonv *self, long width, long height, long *originX, long *originY)
{
/*
  We want this object to sit in-line with text, not below the baseline.
  Simply, we could negate the height as the originX, but then our
  text would be too high.  So, instead, we use the height of
  our font above the baseline
*/

  struct FontSummary *my_FontSummary = NULL;
  struct fontdesc *my_fontdesc;
  struct graphic *my_graphic;
  struct sbutton *b = sbuttonv_ButtonData(self);
  int style, bdepth;
  long maxheight = 0, maxbelow=0;
  struct sbutton_prefs *prefs=b->count?sbutton_GetPrefs(b, b->count-1):NULL;

  /* This only really makes sense if there is only one button... should I check and do something different if there is more than one button?  this should at least still do the right thing for one button. */
  style = DEFAULTSTYLE(b->count ? sbutton_GetStyle(prefs) : sbutton_MOTIF);

  my_graphic = (struct graphic *)sbuttonv_GetDrawable(self);
  if (!(my_fontdesc = (prefs?sbutton_GetFont(prefs):NULL))) {
    my_fontdesc= fontdesc_Create(FONT, FONTTYPE, FONTSIZE);
  }
  if (my_fontdesc) {
      /* the styles below read my_FontSummary for a one-letter label
	 too; it was left unset there, and *originY with it */
      my_FontSummary =  fontdesc_FontSummary(my_fontdesc, my_graphic);
      if(b->count && sbutton_GetLabel(b, b->count-1) && strlen(sbutton_GetLabel(b, b->count-1))==1) {
	  struct fontdesc_charInfo ci;
	  fontdesc_CharSummary(my_fontdesc, my_graphic, sbutton_GetLabel(b, b->count-1)[0], &ci);
	  maxheight=ci.height+4;
      } else if (my_FontSummary) {
	  maxheight=my_FontSummary->maxHeight;
	  maxbelow=my_FontSummary->maxBelow;
      }
  }

  *originX = 0;
  *originY = 0;
  switch (style) {
    case sbutton_PLAIN:
    case sbutton_PLAINBOX:
      if (my_FontSummary)
	*originY = maxheight - maxbelow + 1 + sbuttonv_GetVBorder(self);
      break;
    case sbutton_MOTIF:
      bdepth = (prefs && prefs->bdepth > 0 ? prefs->bdepth : MOTIFBUTTONDEPTH);
      if (my_FontSummary)
	*originY = maxheight - maxbelow + 1 + TEXTPAD + bdepth + sbuttonv_GetVBorder(self);
      break;
    case sbutton_BOXEDRECT:
    case sbutton_THREEDEE:
      bdepth = (prefs && prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
      if (my_FontSummary)
	*originY = maxheight - maxbelow + 1 + TEXTPAD + bdepth + sbuttonv_GetVBorder(self);
      break;
  }
  return;
}

static boolean definetriggers(struct sbutton *b, int i, struct sbutton_info *si, struct sbuttonv *self)
{
    if(sbutton_GetTrigger(b, i)) {
	observable_DefineTrigger(self, sbutton_GetTrigger(b, i));
    }
    return FALSE;
}

void sbuttonv__SetDataObject(struct sbuttonv *self, struct dataobject *b)
{
    if(sbutton_GetMaxCount((struct sbutton *)b)==0) sbutton_EnsureSize((struct sbutton *)b, 0);
    sbutton_Enumerate((struct sbutton *)b, definetriggers, self);
    super_SetDataObject(self, b);
}

void sbuttonv__WantUpdate(struct sbuttonv *self, struct view *requestor)
{
    if ((struct view *) self == requestor) {

	if(self->forceupdate && sbuttonv_GetIM(self)) {
	    self->awaitingUpdate = TRUE;
	    im_ForceUpdate();
	    self->forceupdate=FALSE;
	} else {
	    if (self->awaitingUpdate) return;
	    self->awaitingUpdate = TRUE;
	}
    }
    super_WantUpdate(self, requestor);
    /* if this is an activation change make it happen NOW! */
} /* sbuttonv__WantUpdate */

struct sbuttonv * sbuttonv__CreateFilledSButtonv(struct classheader *classID, char *defview, struct sbutton_prefs *prefs, struct sbutton_list *blist)
{
    struct sbutton *data=sbutton_CreateFilledSButton(prefs, blist);
    struct sbuttonv *self;
    
    if(!data) return NULL;

    if(defview) {
	if(!class_IsTypeByName(defview, "sbuttonv")) {
	    sbutton_Destroy(data);
	    return NULL;
	}
    } else defview=sbutton_ViewName(data);
    
    self=(struct sbuttonv *)class_NewObject(defview);
    if(!self) {
	sbutton_Destroy(data);
	return NULL;
    }
    sbuttonv_SetDataObject(self, data);
    return self;
}


/* # # # # # # # # # # # # # # 
 *	PRINTING	
 *  # # # # # # # # # # # # #  */

static void OutputLabel(FILE *f, char *l)
{
    while(*l) {
	if(l[0]=='\\' || l[0]=='\"') fprintf(f, "\\\\");
	else fprintf(f, "%c", l[0]);
	l++;
    }
}

void sbuttonv__Print(struct sbuttonv *self, FILE *file, char *processor, char *format, boolean topLevel)
{
	int count;
	register struct sbutton *dobj = (struct sbutton *)self->header.view.dataobject;

	if (strcmp(processor, "troff") == 0) {
		/* output to troff */
	    if (topLevel) {
		fprintf(stderr, "Warning... sbuttons cannot print as top level objects.\n");
			/* take care of initial troff stream 
			texttroff_BeginDoc(file); */
	    }

		fprintf(file, ".de bx\n\\(br\\|\\\\$1\\|\\(br\\l'|0\\(rn'\\l'|0\\(ul'\n..\n");
		fprintf(file, ".bx \"");
		for(count=sbutton_GetCount(dobj)-1;count>=0;count--) {
		    char *label=sbutton_GetLabel(dobj, count);
		    if(label==NULL) label="Push Me";
		    fprintf(file, "[");
		    OutputLabel(file, label);
		    fprintf(file, "]%s", count>0?" ":"");
		}
		fprintf(file, "\"\\\n");
		    
	} else {
	    /* guess we're trying to write in postscript, no idea how to try this out though... */
	    fprintf(file, "(");
	    for(count=sbutton_GetCount(dobj)-1;count>=0;count--) {
		char *label=sbutton_GetLabel(dobj, count);
		if(label==NULL) label="Push Me";
		fprintf(file, "[");
		OutputLabel(file, label);
		fprintf(file, "]%s", count>0?" ":"");
	    }
	    fprintf(file, ") show");
      }


	if (strcmp(processor, "troff") == 0){
	    fprintf(file, "\n");
		/* if (topLevel)
			texttroff_EndDoc(file); */
	}
}


/* ---- printing through a printdev (no window needed) ----
   The buttons are drawn as FullUpdate draws them, one point to a pixel,
   from the top left of the view's box: the size DesiredSize asks for, the
   same layout (LayoutButtons), and each button as DrawButton and, when it
   is lit, HighlightButton draw it, in its own style, colors and font.  The
   sizes come from the printer font's metrics instead of the screen font's.
   A label is centred to the half point; a one-letter label is centred on
   its capital height, as the screen centres the letter's own ink.  An
   inverted area (a lit plain or simple-box button, the frame of a lit
   boxed one) takes the colors the screen's plane-masked invert gives.
   Too wide a view is scaled down to fit, never up. */

struct sblabel {
    struct printfont *pf;
    double size;
    char *text;
    long len;
    double sw;		/* exact width of the label */
    long lw, lh;	/* the label's size as the screen measures it */
    long asc, desc;	/* ascent and descent of the font */
    long cap;		/* capital height, for a one-letter label */
};

static long SbCeil(double v)
{
    long n = (long) v;

    if ((double) n < v) n++;
    return n;
}

static void SbLabelMetrics(struct sbutton_info *si, struct sblabel *m)
{
    struct fontdesc *fd = sbutton_GetFont(si->prefs);
    char *family = FONT;
    long style = FONTTYPE, pfstyle = 0;

    m->size = (double) FONTSIZE;
    if (fd != NULL) {
	if (fontdesc_GetFontFamily(fd) != NULL) family = fontdesc_GetFontFamily(fd);
	style = fontdesc_GetFontStyle(fd);
	if (fontdesc_GetFontSize(fd) > 0) m->size = (double) fontdesc_GetFontSize(fd);
    }
    if (style & fontdesc_Bold) pfstyle |= printfont_BOLD;
    if (style & fontdesc_Italic) pfstyle |= printfont_ITALIC;
    m->pf = printfont_Lookup(family, pfstyle);
    m->text = si->label ? si->label : NO_MSG;
    m->len = strlen(m->text);
    m->sw = 0.0;
    m->lw = m->lh = 1;
    m->asc = m->desc = m->cap = 0;
    if (m->pf == NULL) return;
    m->sw = printfont_StringWidth(m->pf, m->text, m->len, m->size);
    m->asc = SbCeil(printfont_Ascent(m->pf, m->size));
    m->desc = SbCeil(printfont_Descent(m->pf, m->size));
    m->cap = SbCeil(m->pf->capheight * m->size / 1000.0);
    if (m->len == 1) {
	m->lw = SbCeil(m->sw) + 4;
	m->lh = m->cap + 4;
    } else {
	m->lw = SbCeil(m->sw);
	m->lh = m->asc + m->desc;
    }
}

/* DesiredSize's size for one button */
static void SbButtonSize(struct sbutton_info *si, struct sblabel *m, long *w, long *h)
{
    int bdepth;

    switch (DEFAULTSTYLE(sbutton_GetStyle(si->prefs))) {
	case sbutton_MOTIF:
	    bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : MOTIFBUTTONDEPTH);
	    *w = m->lw + 2*TEXTPAD + 2*bdepth;
	    *h = m->lh + 2*TEXTPAD + 2*bdepth;
	    break;
	case sbutton_BOXEDRECT:
	case sbutton_THREEDEE:
	    bdepth = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    *w = m->lw + 2*TEXTPAD + 2*bdepth;
	    *h = m->lh + 2*TEXTPAD + 2*bdepth;
	    break;
	default:	/* plain, simple box */
	    *w = m->lw + 2*TEXTPAD + 2*EXTRATEXTPAD;
	    *h = m->lh + 2*TEXTPAD;
	    break;
    }
}

/* The size the screen asks for: the widest and tallest button in every
   place of the grid, with the borders and spacing between. */
static void SbNaturalSize(struct sbuttonv *self, struct sbutton *b, long *pw, long *ph)
{
    long maxwidth = 0, maxheight = 0, w, h;
    int i;
    struct sblabel m;

    for (i = b->count - 1; i >= 0; i--) {
	SbLabelMetrics(&BUTTONS(self)[i], &m);
	SbButtonSize(&BUTTONS(self)[i], &m, &w, &h);
	if (w > maxwidth) maxwidth = w;
	if (h > maxheight) maxheight = h;
    }
    *ph = (maxheight + self->vspacing) * b->rows + 2*self->vborder - self->vspacing;
    *pw = (maxwidth + self->hspacing) * b->cols + 2*self->hborder - self->hspacing;
    if (*pw < 1) *pw = 1;
    if (*ph < 1) *ph = 1;
}

/* A named color, as the screen allocates it: an unknown name is white as
   a background, black as anything else. */
static void SbNamedColor(char *name, boolean back, double *rgb)
{
    if (!print_LookUpColor(name, &rgb[0], &rgb[1], &rgb[2]))
	rgb[0] = rgb[1] = rgb[2] = back ? 1.0 : 0.0;
}

/* InitFGBG for print: the button's foreground and background. */
static void SbFGBG(struct sbutton_prefs *prefs, double *fg, double *bg, double *pixfg, double *pixbg)
{
    char *bgcolor = sbutton_GetBackground(prefs);
    char *fgcolor = sbutton_GetForeground(prefs);
    char *deffg, *defbg;
    int i;

    graphic_GetDefaultColors(&deffg, &defbg);
    if (bgcolor == NULL) bgcolor = defbg ? defbg : "white";
    if (fgcolor == NULL) fgcolor = deffg ? deffg : "black";
    SbNamedColor(bgcolor, TRUE, bg);
    SbNamedColor(fgcolor, FALSE, fg);
    for (i = 0; i < 3; i++) {
	pixfg[i] = fg[i];
	pixbg[i] = bg[i];
    }
    if (sbutton_GetBackground(prefs) == NULL && DEFAULTSTYLE(prefs->style) == sbutton_MOTIF && newcolors) {
	if (bg[0] == 0.0 && bg[1] == 0.0 && bg[2] == 0.0)
	    bg[0] = bg[1] = bg[2] = 0.40;
	else if (bg[0] == 1.0 && bg[1] == 1.0 && bg[2] == 1.0)
	    bg[0] = bg[1] = bg[2] = 0.80;
    }
}

struct sbcolors {
    double fg[3], bg[3];	/* the button's colors, after InitFGBG */
    double pixfg[3], pixbg[3];	/* the view's own, whose difference an invert flips */
};

/* MySetShade for print; invert gives the color an invert leaves there. */
static void SbShade(struct printdev *d, struct sbutton_prefs *prefs, struct sbcolors *c, int color, boolean invert)
{
    double rgb[3];

    if (prefs->colors[color])
	SbNamedColor(prefs->colors[color], FALSE, rgb);
    else if (newcolors && DEFAULTSTYLE(prefs->style) == sbutton_MOTIF)
	NewComputeColor(FALSE, c->fg, c->bg, color, rgb);
    else
	MyOldComputeColor(NULL, prefs, c->fg, c->bg, color, rgb);
    if (invert) {
	/* the invert flips the bits in which the view's foreground and
	   background pixels differ */
	int i;

	for (i = 0; i < 3; i++) {
	    long v = (long) (rgb[i] * 255.0 + 0.5);
	    long mask = ((long) (c->pixfg[i] * 255.0 + 0.5)) ^ ((long) (c->pixbg[i] * 255.0 + 0.5));

	    rgb[i] = (double) (v ^ mask) / 255.0;
	}
    }
    printdev_SetRGB(d, rgb[0], rgb[1], rgb[2]);
}

/* A rectangle given from the top left, in a box H tall. */
static void SbRect(struct printdev *d, long H, double x, double y, double w, double h)
{
    printdev_Rect(d, x, (double) H - y - h, w, h);
}

/* The label at (x, y), as DrawText places it: centred both ways, or (left)
   from x and centred up and down. */
static void SbText(struct printdev *d, long H, struct sblabel *m, long x, long y, boolean left)
{
    double px, base;

    if (!left && m->len == 1) {
	px = (double) x - m->sw / 2.0;
	base = (double) y + (double) m->cap / 2.0;
    } else {
	px = left ? (double) x : (double) x - m->sw / 2.0;
	base = (double) (y + m->asc - ((m->asc + m->desc) >> 1));
    }
    printdev_ShowText(d, px, (double) H - base, m->text, m->len);
}

/* DrawLabel for print */
static void SbLabel(struct printdev *d, long H, struct sbutton_prefs *prefs, struct sbcolors *c, struct sblabel *m, boolean lit, boolean invert, long x, long y, boolean left)
{
    int slb = sbutton_LABELBG, slf = sbutton_LABELFG;

    if (*m->text == '\0') return;
    switch (DEFAULTSTYLE(sbutton_GetStyle(prefs))) {
	case sbutton_THREEDEE:
	    if (lit) {
		slb = sbutton_LABELFG;
		slf = sbutton_LABELBG;
	    }
	    /* FALLTHROUGH */
	case sbutton_MOTIF:
	    SbShade(d, prefs, c, slb, invert);
	    SbText(d, H, m, x + 1, y, left);
	    SbText(d, H, m, x, y + 1, left);
	    SbText(d, H, m, x + 1, y + 1, left);
	    SbShade(d, prefs, c, slf, invert);
	    SbText(d, H, m, x, y, left);
	    break;
	default:
	    SbShade(d, prefs, c, sbutton_LABELFG, invert);
	    SbText(d, H, m, x, y, left);
	    break;
    }
}

/* Where DrawButton puts the label of a button in r: (tx, ty) and whether
   it starts at tx rather than being centred on it. */
static void SbLabelPlace(struct sbutton_info *si, struct sblabel *m, struct rectangle *r, long *tx, long *ty, boolean *left)
{
    int style = DEFAULTSTYLE(sbutton_GetStyle(si->prefs));
    long l = r->left, t = r->top, w = r->width, h = r->height, bd;

    *left = FALSE;
    switch (style) {
	case sbutton_BOXEDRECT:
	    bd = (si->prefs->bdepth > 0 ? si->prefs->bdepth : BUTTONDEPTH);
	    l += bd;
	    t += bd;
	    w -= 2*bd + 1;
	    h -= 2*bd + 1;
	    if (m->lw > w) {
		*tx = TEXTPAD + l;
		*left = TRUE;
	    } else *tx = TEXTPAD + l + ((w - 1) / 2);
	    *ty = TEXTPAD + t + ((h - 1) / 2);
	    return;
	case sbutton_MOTIF:
	case sbutton_THREEDEE:
	    bd = (si->prefs->bdepth > 0 ? si->prefs->bdepth : (style == sbutton_MOTIF ? MOTIFBUTTONDEPTH : BUTTONDEPTH));
	    l += bd;
	    t += bd;
	    w -= 2*bd;
	    h -= 2*bd;
	    break;
	default:
	    break;
    }
    if (m->lw > w) {
	*tx = l + TEXTPAD;
	*left = TRUE;
    } else *tx = l + ((w - 1) / 2);
    *ty = t + ((h - 1) / 2);
}

/* DrawButton, then HighlightButton when the button is lit, for print; the
   button's rectangle r is given from the top left of a box H tall. */
static void SbDrawButton(struct printdev *d, long H, struct sbutton_info *si, struct rectangle *r)
{
    struct sbutton_prefs *prefs = si->prefs;
    int style = DEFAULTSTYLE(sbutton_GetStyle(prefs));
    struct sblabel m;
    struct sbcolors c;
    long tx, ty, bd;
    long l = r->left, t = r->top, w = r->width, h = r->height;
    boolean left, inv;

    SbLabelMetrics(si, &m);
    if (m.pf == NULL) return;
    SbFGBG(prefs, c.fg, c.bg, c.pixfg, c.pixbg);
    printdev_SetFont(d, m.pf, m.size);
    /* a lit plain or simple-box button is inverted all over */
    inv = si->lit && (style == sbutton_PLAIN || style == sbutton_PLAINBOX);
    SbLabelPlace(si, &m, r, &tx, &ty, &left);

    if (style != sbutton_THREEDEE && style != sbutton_MOTIF) {
	/* the face is erased to the top color first */
	SbShade(d, prefs, &c, sbutton_TOP, inv);
	SbRect(d, H, (double) l, (double) t, (double) w, (double) h);
	printdev_Fill(d);
    }
    switch (style) {
	case sbutton_BOXEDRECT:
	    bd = (prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
	    SbShade(d, prefs, &c, sbutton_FOREGROUND, FALSE);
	    SbRect(d, H, l + 0.5, t + 0.5, (double) (w - 1), (double) (h - 1));
	    printdev_Stroke(d);
	    SbRect(d, H, l + bd + 0.5, t + bd + 0.5, (double) (w - 2*bd - 1), (double) (h - 2*bd - 1));
	    printdev_Stroke(d);
	    break;

	case sbutton_MOTIF:
	case sbutton_THREEDEE: {
	    int ts = sbutton_TOPSHADOW, bs = sbutton_BOTTOMSHADOW;
	    long x2, y2, w2, h2;

	    bd = (prefs->bdepth > 0 ? prefs->bdepth : (style == sbutton_MOTIF ? MOTIFBUTTONDEPTH : BUTTONDEPTH));
	    x2 = l + bd;
	    y2 = t + bd;
	    w2 = w - 2*bd;
	    h2 = h - 2*bd;
	    if (si->lit && style == sbutton_MOTIF) {
		/* pressed in: the shadows change places */
		ts = sbutton_BOTTOMSHADOW;
		bs = sbutton_TOPSHADOW;
	    }
	    SbShade(d, prefs, &c, ts, FALSE);	/* left bar */
	    SbRect(d, H, (double) l, (double) t, (double) bd, (double) h);
	    printdev_Fill(d);
	    SbShade(d, prefs, &c, bs, FALSE);	/* right bar */
	    SbRect(d, H, (double) (l + w - bd), (double) t, (double) bd, (double) h);
	    printdev_Fill(d);
	    /* lower trapezoid */
	    printdev_MoveTo(d, (double) x2, (double) (H - (y2 + h2)));
	    printdev_LineTo(d, (double) (x2 + w2), (double) (H - (y2 + h2)));
	    printdev_LineTo(d, (double) (l + w), (double) (H - (t + h)));
	    printdev_LineTo(d, (double) l, (double) (H - (t + h)));
	    printdev_ClosePath(d);
	    printdev_Fill(d);
	    SbShade(d, prefs, &c, ts, FALSE);	/* upper trapezoid */
	    printdev_MoveTo(d, (double) l, (double) (H - t));
	    printdev_LineTo(d, (double) (l + w), (double) (H - t));
	    printdev_LineTo(d, (double) (x2 + w2), (double) (H - y2));
	    printdev_LineTo(d, (double) x2, (double) (H - y2));
	    printdev_ClosePath(d);
	    printdev_Fill(d);
	    SbShade(d, prefs, &c, sbutton_TOP, FALSE);	/* the middle box */
	    SbRect(d, H, (double) x2, (double) y2, (double) w2, (double) h2);
	    printdev_Fill(d);
	    break;
	}

	case sbutton_PLAINBOX:
	    SbShade(d, prefs, &c, sbutton_FOREGROUND, inv);
	    SbRect(d, H, l + 0.5, t + 0.5, (double) (w - 1), (double) (h - 1));
	    printdev_Stroke(d);
	    break;

	default:	/* plain */
	    break;
    }
    SbLabel(d, H, prefs, &c, &m, FALSE, inv, tx, ty, left);

    if (!si->lit) return;
    if (style == sbutton_BOXEDRECT) {
	/* the frame between the outer edge and the inner rectangle is
	   inverted: its face and the outer line */
	bd = (prefs->bdepth > 0 ? prefs->bdepth : BUTTONDEPTH);
	SbShade(d, prefs, &c, sbutton_TOP, TRUE);
	SbRect(d, H, (double) l, (double) t, (double) w, (double) bd);
	printdev_Fill(d);
	SbRect(d, H, (double) l, (double) (t + h - bd), (double) w, (double) bd);
	printdev_Fill(d);
	SbRect(d, H, (double) l, (double) (t + bd), (double) bd, (double) (h - 2*bd));
	printdev_Fill(d);
	SbRect(d, H, (double) (l + w - bd), (double) (t + bd), (double) bd, (double) (h - 2*bd));
	printdev_Fill(d);
	SbShade(d, prefs, &c, sbutton_FOREGROUND, TRUE);
	SbRect(d, H, l + 0.5, t + 0.5, (double) (w - 1), (double) (h - 1));
	printdev_Stroke(d);
    } else if (style == sbutton_THREEDEE) {
	/* the label again, in its lit colors, centred on the whole button */
	SbLabel(d, H, prefs, &c, &m, TRUE, FALSE, l + ((w - 1) / 2), t + ((h - 1) / 2), FALSE);
    }
}

/* The scale that fits the natural size into w by h: never more than 1. */
static double SbScale(long W, long H, long w, long h)
{
    double s = 1.0;

    if (w > 0 && W > w) s = (double) w / (double) W;
    if (h > 0 && (double) H * s > (double) h) s = (double) h / (double) H;
    return s;
}

void *sbuttonv__GetDevPrintInterface(struct sbuttonv *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

void sbuttonv__DesiredPrintSize(struct sbuttonv *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    struct sbutton *b = sbuttonv_ButtonData(self);
    long W, H;

    if (b == NULL || b->count <= 0) {
	*dw = *dh = 1;
	return;
    }
    SbNaturalSize(self, b, &W, &H);
    *dw = W;
    *dh = H;
    if (width > 0 && W > width) {
	/* too wide for the column: scaled down to it */
	*dw = width;
	*dh = SbCeil((double) H * (double) width / (double) W);
    }
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}

/* The text baseline is the baseline of the first button's label. */
void sbuttonv__GetPrintOrigin(struct sbuttonv *self, long w, long h, long *x, long *y)
{
    struct sbutton *b = sbuttonv_ButtonData(self);
    struct sbuttonv_info *info;
    struct rectangle vr;
    struct sblabel m;
    long W, H, tx, ty;
    int mw, sw, mh;
    boolean left;
    double base;

    *x = 0;
    *y = 0;
    if (b == NULL || b->count <= 0) return;
    SbNaturalSize(self, b, &W, &H);
    info = (struct sbuttonv_info *) malloc(b->count * sizeof(struct sbuttonv_info));
    if (info == NULL) return;
    rectangle_SetRectSize(&vr, 0, 0, W, H);
    LayoutButtons(self, b, &vr, info, &mw, &sw, &mh);
    SbLabelMetrics(&BUTTONS(self)[b->count - 1], &m);
    SbLabelPlace(&BUTTONS(self)[b->count - 1], &m, &info[b->count - 1].rect, &tx, &ty, &left);
    free(info);
    if (!left && m.len == 1)
	base = (double) ty + (double) m.cap / 2.0;
    else
	base = (double) (ty + m.asc - ((m.asc + m.desc) >> 1));
    *y = (long) (base * SbScale(W, H, w, h) + 0.5);
}

void sbuttonv__PrintDevRect(struct sbuttonv *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    struct sbutton *b = sbuttonv_ButtonData(self);
    struct sbuttonv_info *info;
    struct rectangle vr;
    long W, H;
    int mw, sw, mh, i;
    double s;

    if (b == NULL || b->count <= 0 || logw <= 0 || logh <= 0) return;
    SbNaturalSize(self, b, &W, &H);
    info = (struct sbuttonv_info *) malloc(b->count * sizeof(struct sbuttonv_info));
    if (info == NULL) return;
    rectangle_SetRectSize(&vr, 0, 0, W, H);
    LayoutButtons(self, b, &vr, info, &mw, &sw, &mh);
    s = SbScale(W, H, logw, logh);

    printdev_Save(d);
    printdev_ClipRect(d, 0.0, 0.0, (double) logw, (double) logh);
    printdev_Translate(d, 0.0, (double) logh - (double) H * s);
    if (s != 1.0) printdev_Scale(d, s, s);
    printdev_SetLineWidth(d, 1.0);
    for (i = b->count - 1; i >= 0; i--)
	SbDrawButton(d, H, &BUTTONS(self)[i], &info[i].rect);
    printdev_Restore(d);
    free(info);
}

/* A document that is only buttons: one page, the buttons at the top left
   of the margin box. */
void sbuttonv__PrintDevDoc(struct sbuttonv *self, struct printdev *d, long pagew, long pageh)
{
    long marginw = (pagew >= 288) ? 72 : 0;	/* the text layout's margins */
    long marginh = (pageh >= 288) ? 72 : 0;
    long areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
    long w, h;

    if (areaw <= 0 || areah <= 0) return;
    sbuttonv_DesiredPrintSize(self, areaw, areah, view_NoSet, &w, &h);
    if (h > areah) h = areah;
    if (!print_NewPage(print_UsualPageNumbering)) return;
    printdev_Save(d);
    printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
    printdev_Translate(d, (double) marginw, (double) marginh + (double) areah - (double) h);
    sbuttonv_PrintDevRect(self, d, w, h, NULL);
    printdev_Restore(d);
}
