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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/adew/RCS/lsetv.c,v 2.16 1994/04/17 21:52:46 rr2b Exp $";
#endif


 


#include <andrewos.h> /* strings.h */
#include <class.h>
#include <lsetv.eh>
#include <lset.ih>
#include <view.ih>
#include <cursor.ih>
#include <keystate.ih>
#include <keymap.ih>
#include <message.ih>
#include <im.ih>
#include <graphic.ih>
#include <proctbl.ih>
#include <menulist.ih>
#include <filetype.ih>
#include <dataobj.ih>
#include <atom.ih>
#include <atomlist.ih>
#include <rm.ih>
#include <valuev.ih>
#include <text.ih>
#include <textv.ih>
#include <mark.ih>
#include <txtvinfo.h>
#include "adewprt.h"

static int dolink(struct lsetview *self);
static void DropPrintViews(struct lsetview *self);
static int initkids(struct lsetview *self, struct lset *ls);
static int lookuptype(char *ty);
static int lsetview_DestroyView(struct lsetview *self);
static int lsetview_PlaceApplication(struct lsetview *self);
static int lsetview_PlaceCel(struct lsetview *self);
static int lsetview_PlaceValue(struct lsetview *self);
static int lsetview_PlaceView(struct lsetview *self);
static void lsetview_SplitHorz(struct lsetview *self);
static void lsetview_SplitVert(struct lsetview *self);
static struct view * makeview(struct lsetview *self, struct lset *ls);
static int objecttest(struct lsetview *self, char *name, char *desiredname);

static struct keymap *newKeymap;
static struct menulist *newMenus;
static struct lsetview *DeleteMode = NULL;

#define DataObject(A) (A->header.view.dataobject)
#define Data(A) ((struct lset *)DataObject(A) )
#define Islinked(self) (((struct view *)self)->parent != NULL && view_GetIM((struct view *)self))
#define lsetview_NeedLink 10
#define VALUE 10
#define CEL 5
struct types {
    char *str;
    int val;
};
static struct types typearray[] = {
    {"string",STRING},
    {"char *",STRING},
    {"int",LONG},
    {"long",LONG},
    {"float",FLOAT},
    {"",0}
};

static int lookuptype(char *ty)
{
    struct types *tp;
    for(tp = typearray;tp->val != 0; tp++)
	if(*ty == *tp->str && strcmp(ty,tp->str) == 0)
	    return tp->val;
    return 0;
}

static struct view * makeview(struct lsetview *self, struct lset *ls)
{
    char *lv=ls->viewname;
    if(ls->dobj!=NULL && class_IsTypeByName(class_GetTypeName(ls->dobj), "unknown")) {
	if(lv==NULL || !class_IsTypeByName(lv, "unknownv")) lv="unknownv";
    }
    if(lv && *lv!='\0' /* && ls->dobj != NULL */ && (self->child = (struct view *) class_NewObject(lv)))  {
	view_AddObserver(self->child,self);
	lsetview_RetractCursor(self,self->cursor);
	self->mode = lsetview_NoUpdate;
	if(ls && ls->dobj != NULL) 
	    view_SetDataObject(self->child,ls->dobj);
	if(ls->refname && *ls->refname)
	    view_SetName(self->child,atomlist_StringToAtomlist(ls->refname));


	if(ls->application == TRUE){
	    self->app = view_GetApplicationLayer(self->child);
	}
	if(self->app == NULL) self->app = self->child;
	view_LinkTree(self->app,self);
	/* htmlatk.c's HTML table rendering (roadmap.md item 2, added
	   2026-09-25): a real <td bgcolor="..."> or style="background-
	   color:..."> resolves to an X11 color string on this leaf's own
	   lset (lset.ch's bgcolor field). Setting it here, once, on the
	   real content view's own graphic state is the entire fix -- every
	   ordinary WhitePattern-based erase that view already does
	   (drawtxtv.c/textv.c, completely unmodified) fills using the
	   view's CURRENT BACKGROUND pixel, not literally hardcoded white
	   (confirmed in xgraphic.c: a WhitePattern fill sets the fill GC's
	   foreground to self->backgroundpixel before drawing) -- so this
	   one call is enough to recolor every line's erase, the trailing-
	   garbage clear, and the below-last-line fill alike, with no
	   changes to any shared text-rendering code. Every other lset
	   caller in the tree leaves bgcolor empty and gets no call here at
	   all, so this is purely additive.

	   MUST run after view_LinkTree, not before (found live 2026-09-25,
	   crashed on first real use against Book Rack): self->child's own
	   graphic state (self->drawable's X display/colormap wiring) isn't
	   set up until LinkTree actually inserts it into the real view
	   hierarchy -- calling SetBackgroundColor on an unlinked child
	   dereferences a null colormap pointer inside xgraphic's color-
	   allocation code (xgraphic_ApproximateColor). Same root invariant
	   as lsetview__DesiredSize's/lsetscrollcontent__DesiredSize's
	   existing view_GetIM guards elsewhere in this file/lsetscrlc.c --
	   see project memory project_lazy_linking_invariant.md -- just a
	   new call site hitting it instead of a new guard being needed. */
	if(ls->bgcolor[0] != '\0') {
	    view_SetBackgroundColor(self->child, ls->bgcolor, 0, 0, 0);
	    /* The leaf itself too, for the band placechild() erases
	       around a shorter, valign-placed child. */
	    lsetview_SetBackgroundColor(self, ls->bgcolor, 0, 0, 0);
	}
	self->mode = lsetview_FirstUpdate;
	return self->child;
    }
    return NULL;
}

/* A view's natural one-line width, as a browser shrinks a box to fit
   its content, or -1 when it can't be measured: not linked yet (see
   lsetview__DesiredSize's view_GetIM guard) or not a kind known here.
   A text view lays its first line out with no width limit
   (textview_LineRedraw, as its own DesiredSize does for view_HeightSet)
   plus its side margins; a line exactly that wide fits. A leaf adds its
   padding and border; a side-by-side split adds its parts (a fixed one
   by its pixel width), a stacked one takes the wider. */
#define NATURAL_UNLIMITED 3000000	/* textv.c's UNLIMITED */
static long NaturalWidth(struct view *v)
{
    if (v == NULL || view_GetIM(v) == NULL) return -1;
    if (class_IsTypeByName(class_GetTypeName(v), "lsetview")) {
	struct lsetview *lv = (struct lsetview *) v;
	struct lset *ls = Data(lv);
	long a, b, bw;
	if (ls == NULL) return -1;
	if (lv->mode == lsetview_IsSplit) {
	    a = NaturalWidth(lv->header.lpair.obj[0]);
	    b = NaturalWidth(lv->header.lpair.obj[1]);
	    switch (ls->type) {
		case lsetview_MakeHorzFixed: return (b < 0) ? -1 : ls->pct + b;
		case lsetview_MakeHorzFixedRight: return (a < 0) ? -1 : a + ls->pct;
		case lsetview_MakeHorz: return (a < 0 || b < 0) ? -1 : a + b;
		default: return (a < 0 || b < 0) ? -1 : (a > b ? a : b);
	    }
	}
	if (lv->child == NULL || (a = NaturalWidth(lv->child)) < 0) return -1;
	bw = (ls->borderwidth > 0 && ls->bordercolor[0]) ? ls->borderwidth : 0;
	return a + 2 * ls->padding + ls->padleft + ls->padright + 2 * bw;
    }
    if (class_IsTypeByName(class_GetTypeName(v), "textview")) {
	struct textview *tv = (struct textview *) v;
	struct text *t = (struct text *) view_GetDataObject(v);
	struct formattinginfo info;
	struct mark *tm;
	long bx;
	if (t == NULL) return -1;
	bx = tv->hasApplicationLayer ? tv->bx : tv->ebx;
	if (text_GetLength(t) == 0) return 2 * bx;
	if ((tm = mark_New()) == NULL) return -1;
	mark_SetPos(tm, 0);
	textview_LineRedraw(tv, textview_GetHeight, tm, bx, 0, NATURAL_UNLIMITED,
			    NATURAL_UNLIMITED, 0, NULL, NULL, &info);
	mark_Destroy(tm);
	return info.totalWidth + 2 * bx;
    }
    return -1;
}

/* The width an aligned leaf gives its child: contentwidth, or for a
   shrink-to-fit leaf (lset.ch's shrinkwidth) the child's natural width
   once it can be measured, contentwidth (htmlatk.c's estimate) until
   then. */
static long ContentWidth(struct lsetview *self)
{
    struct lset *ls = Data(self);
    if (ls->shrinkwidth) {
	long nw = NaturalWidth(self->child);
	if (nw > 0) return nw;
    }
    return ls->contentwidth;
}

/* Shrinks *rr to where a leaf's content goes within the full
   rectangle its parent split gave it, per the leaf's halign and valign
   (lset.ch, added 2026-09-27 for htmlatk.c's table cells, roadmap.md
   item 10) and padding, and fills the rest of the rectangle with the leaf's own
   background (its bgcolor, set on self in makeview) so a cell's color
   reaches the full row height. With neither set, *rr is untouched: the
   child fills the whole rectangle and paints its own background, the
   original behavior. When doErase is FALSE only the geometry is
   computed. */
static void placechild(struct lsetview *self, struct rectangle *rr, boolean doErase)
{
    struct lset *ls = Data(self);
    struct rectangle full;
    long dw, dh, slack;
    if (ls == NULL || rr->width <= 0 || rr->height <= 0 || view_GetIM(self->app) == NULL)
	return;
    full = *rr;
    /* Padding first, then alignment within what's left, as CSS places
       content in a padded box. The other order took the padding out of
       the content width: The Economist's 262px icon row, centered in a
       cell padded 12px a side, lost its TikTok icon (2026-11-15). */
    {
	/* cellpadding (padding) plus the cell's own CSS padding per side */
	long bw = (ls->borderwidth > 0 && ls->bordercolor[0]) ? ls->borderwidth : 0;
	long pl = ls->padding + ls->padleft + bw, pr = ls->padding + ls->padright + bw;
	long pt = ls->padding + ls->padtop + bw, pb = ls->padding + ls->padbottom + bw;
	if (rr->width > pl + pr) { rr->left += pl; rr->width -= pl + pr; }
	if (rr->height > pt + pb) { rr->top += pt; rr->height -= pt + pb; }
    }
    if (ls->halign != lset_HALIGN_NONE) {
	long cw = ContentWidth(self);
	if (cw > 0 && cw < rr->width) {
	    if (ls->halign == lset_HALIGN_CENTER) rr->left += (rr->width - cw) / 2;
	    else if (ls->halign == lset_HALIGN_RIGHT) rr->left += rr->width - cw;
	    rr->width = cw;
	}
    }
    if (ls->valign == lset_VALIGN_MIDDLE || ls->valign == lset_VALIGN_BOTTOM) {
	view_DesiredSize(self->app, rr->width, rr->height, view_WidthSet, &dw, &dh);
	if (dh > 0 && dh < rr->height) {
	    slack = rr->height - dh;
	    rr->top += (ls->valign == lset_VALIGN_BOTTOM) ? slack : slack / 2;
	    rr->height = dh;
	}
    }
    if (doErase && (rr->width != full.width || rr->height != full.height)) {
	/* Its own color, set again here: a leaf holding this one sets
	   this view's background to its own color when it makes it
	   (makeview), and The Economist's white buttons, centered in a
	   dark leaf, erased their padding dark (2026-11-15). */
	if (ls->bgcolor[0] != '\0')
	    lsetview_SetBackgroundColor(self, ls->bgcolor, 0, 0, 0);
	lsetview_SetTransferMode(self, graphic_COPY);
	lsetview_EraseRect(self, &full);
    }
}
/* Rounded corners and a border along them (lset.ch's radius,
   borderwidth, bordercolor), drawn over the leaf's full rectangle
   after its child has drawn: a corner pixel outside the curve takes
   the color behind the leaf, one on the border the border's, each
   blended by 4x4 supersampling, since the X rounded-rectangle
   primitives aren't antialiased. Pixels are grouped by blended color
   so each color is set once per corner set. */
#define RR_SUB 4
#define RR_NCOV (RR_SUB * RR_SUB)
#define RR_MAXRADIUS 64

static void ResolveRGB(struct lsetview *self, char *name, long rgb[3])
{
    lsetview_SetForegroundColor(self, name, 0, 0, 0);
    lsetview_GetForegroundColor(self, NULL, &rgb[0], &rgb[1], &rgb[2]);
}

/* The color behind a leaf: the nearest enclosing leaf's background
   (the table cell it sits in), else white, the message's. */
static void OuterRGB(struct lsetview *self, long rgb[3])
{
    struct view *v;
    for (v = self->header.view.parent; v; v = v->parent) {
	if (class_IsTypeByName(class_GetTypeName(v), "lsetview")) {
	    struct lset *pl = (struct lset *) v->dataobject;
	    if (pl && pl->bgcolor[0]) { ResolveRGB(self, pl->bgcolor, rgb); return; }
	}
    }
    ResolveRGB(self, "white", rgb);
}

static void DrawRoundedBox(struct lsetview *self, struct rectangle *full)
{
    struct lset *ls = Data(self);
    static short key[RR_MAXRADIUS][RR_MAXRADIUS];
    static char present[RR_NCOV + 1][RR_NCOV + 1];
    long L = full->left, T = full->top, w = full->width, h = full->height;
    long r = ls->radius, bw = 0, i, j, k, no, nr, ni, sx, sy, c;
    long outer[3], fill[3], border[3], rgb[3];
    double rin2, rout2, dx, dy, d2;

    if (ls->borderwidth > 0 && ls->bordercolor[0]) bw = ls->borderwidth;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r > RR_MAXRADIUS) r = RR_MAXRADIUS;
    if (r <= 0 && bw <= 0) return;
    OuterRGB(self, outer);
    if (ls->bgcolor[0]) ResolveRGB(self, ls->bgcolor, fill);
    else for (c = 0; c < 3; ++c) fill[c] = outer[c];
    if (bw > 0) ResolveRGB(self, ls->bordercolor, border);
    lsetview_SetTransferMode(self, graphic_COPY);

    /* The straight stretches of the border. */
    if (bw > 0) {
	lsetview_SetForegroundColor(self, NULL, border[0], border[1], border[2]);
	if (w > 2 * r) {
	    lsetview_FillRectSize(self, L + r, T, w - 2 * r, bw, lsetview_BlackPattern(self));
	    lsetview_FillRectSize(self, L + r, T + h - bw, w - 2 * r, bw, lsetview_BlackPattern(self));
	}
	if (h > 2 * r) {
	    lsetview_FillRectSize(self, L, T + r, bw, h - 2 * r, lsetview_BlackPattern(self));
	    lsetview_FillRectSize(self, L + w - bw, T + r, bw, h - 2 * r, lsetview_BlackPattern(self));
	}
    }
    if (r <= 0) { lsetview_SetForegroundColor(self, "black", 0, 0, 0); return; }

    /* Classify the top-left corner's pixels, from the curve's center
       at (r, r); the other corners mirror it. */
    rout2 = (double) r * r;
    rin2 = (bw > 0 && r > bw) ? (double) (r - bw) * (r - bw) : (bw > 0 ? -1.0 : rout2);
    memset(present, 0, sizeof(present));
    for (j = 0; j < r; ++j)
	for (i = 0; i < r; ++i) {
	    no = nr = 0;
	    for (sy = 0; sy < RR_SUB; ++sy)
		for (sx = 0; sx < RR_SUB; ++sx) {
		    dx = r - (i + (sx + 0.5) / RR_SUB);
		    dy = r - (j + (sy + 0.5) / RR_SUB);
		    d2 = dx * dx + dy * dy;
		    if (d2 > rout2) ++no;
		    else if (d2 > rin2) ++nr;
		}
	    key[j][i] = (short) (no * (RR_NCOV + 1) + nr);
	    present[no][nr] = 1;
	}
    for (no = 0; no <= RR_NCOV; ++no)
	for (nr = 0; nr + no <= RR_NCOV; ++nr) {
	    if (!present[no][nr] || (no == 0 && nr == 0)) continue;
	    ni = RR_NCOV - no - nr;
	    for (c = 0; c < 3; ++c)
		rgb[c] = (outer[c] * no + border[c] * nr + fill[c] * ni) / RR_NCOV;
	    lsetview_SetForegroundColor(self, NULL, rgb[0], rgb[1], rgb[2]);
	    k = no * (RR_NCOV + 1) + nr;
	    for (j = 0; j < r; ++j)
		for (i = 0; i < r; ++i) {
		    if (key[j][i] != k) continue;
		    lsetview_FillRectSize(self, L + i, T + j, 1, 1, lsetview_BlackPattern(self));
		    lsetview_FillRectSize(self, L + w - 1 - i, T + j, 1, 1, lsetview_BlackPattern(self));
		    lsetview_FillRectSize(self, L + i, T + h - 1 - j, 1, 1, lsetview_BlackPattern(self));
		    lsetview_FillRectSize(self, L + w - 1 - i, T + h - 1 - j, 1, 1, lsetview_BlackPattern(self));
		}
	}
    lsetview_SetForegroundColor(self, "black", 0, 0, 0);
}

/* A leaf's rounded corners and border, after its child has drawn: on
   the first draw (lsetview__Update) as well as on redraws, or the
   first view of a message showed square buttons. */
static void DrawLeafDecor(struct lsetview *self)
{
    struct lset *ls = Data(self);
    struct rectangle rr;
    if (ls && (ls->radius > 0 || ls->borderwidth > 0)) {
	lsetview_GetLogicalBounds(self, &rr);
	DrawRoundedBox(self, &rr);
    }
}

int lsetview_SetMode(struct lsetview *self, int mode)
{
self->mode = mode;
}
struct lsetview * lsetview__Create(struct classheader *classID, int level, struct lset *d, struct view *parent)
{
    struct lsetview *lv;
    if(d == NULL) d = lset_New();
    lv = lsetview_New();
    lsetview_SetDataObject(lv,d);
    lsetview_LinkTree(lv,parent);
   lv->level = level;
    return(lv);
}
static int initkids(struct lsetview *self, struct lset *ls)
{
	struct lsetview *v1,*v2;
	v1 = lsetview_Create(self->level+1,(struct lset *) ls->left,(struct view *)self);
	v2 = lsetview_Create(self->level+1,(struct lset *)ls->right,(struct view *)self);
	{
	/* lpair_NOBAR and lpair_VCENTER (lpair.ch) are bits on the same
	   moveable parameter, not separate flags -- see lpair_NOBAR's
	   comment there for why (a real extra struct field rippled
	   sizeof(struct lpair) through frame.ch's embedding and every
	   descendant, and blew up live as a version-mismatch segfault). */
	int mv = TRUE | (ls->nobar ? lpair_NOBAR : 0) | (ls->vcenter ? lpair_VCENTER : 0) | (ls->autoheight ? lpair_AUTOHEIGHT : 0) | (ls->noseam ? lpair_NOSEAM : 0);
	if(ls->type == lsetview_MakeHorz)
	    lsetview_HSplit(self,v1,v2,ls->pct,mv);
	else if(ls->type == lsetview_MakeHorzFixed) {
	    /* ls->pct is a pixel bsize here, not a percentage -- see
	       lsetview_MakeHorzFixed's own comment in lsetv.ch. */
	    lsetview_HTFixed(self,v1,v2,ls->pct,mv);
	} else if(ls->type == lsetview_MakeHorzFixedRight)
	    lsetview_HFixed(self,v1,v2,ls->pct,mv);
	else if(ls->type == lsetview_MakeVertFixed)
	    lsetview_VTFixed(self,v1,v2,ls->pct,mv);
	else
	    lsetview_VSplit(self,v1,v2,ls->pct,mv);
	}
	self->mode = lsetview_IsSplit;
	lsetview_WantUpdate(self,self);
    }
static int dolink(struct lsetview *self)
{
    struct lset *ls;
    ls = Data(self);
    if(Islinked(self)){
	/* A view that was printed before it was first drawn holds the
	   views printing made for it (see PrintSub and PrintLeaf below);
	   the real ones are made here. */
	if(self->mode == lsetview_NeedLink)
	    DropPrintViews(self);
	self->mode = lsetview_UnInitialized;
	if(ls->left && ls->right)
	    initkids(self,ls);
	else if(makeview(self,ls) )
	    lsetview_WantUpdate(self,self);
    }
}

void lsetview__SetDataObject(struct lsetview *self, struct dataobject *ls)
{
    self->revision = ((struct lset *)ls)->revision;
   if(Data(self) != ls) super_SetDataObject(self,ls);
   self->mode = lsetview_NeedLink;
}

boolean lsetview__Wheel(struct lsetview *self, enum view_WheelDirection dir, long x, long y)
{
    if (self->mode == lsetview_IsSplit)
	return super_Wheel(self, dir, x, y);
    /* A leaf keeps its child in app, not in the lpair. */
    if (self->mode == lsetview_HasView && self->app != NULL)
	return view_Wheel(self->app, dir, view_EnclosedXToLocalX(self->app, x), view_EnclosedYToLocalY(self->app, y));
    return FALSE;
}

struct view * lsetview__Hit(struct lsetview *self, enum view_MouseAction action, long x, long y, long numberOfClicks)
{
long size;
int pct;
struct lsetview *v1,*v2;
struct lset *ls;
struct view *vw;
    switch(self->mode){
	case lsetview_NeedLink:
	    return (struct view *)self;	   
        case lsetview_IsSplit:
            vw = super_Hit(self,action,x,y,numberOfClicks);
	    if(DeleteMode && vw == (struct view *) self && !lsetview_IsAncestor(DeleteMode,self)){
		lsetview_DestroyView(self);
		DeleteMode = NULL;
		return (struct view *)self;
	    }
	    return vw;

        case lsetview_MakeHorz:
            size = lsetview_GetLogicalWidth(self);
            pct = 100 - (x * 100 )/ size;
            break;
        case lsetview_MakeVert:
            size = lsetview_GetLogicalHeight(self);
            pct = 100 - (y * 100 )/ size;
            break;
	case lsetview_HasView:
	    if(DeleteMode && !lsetview_IsAncestor(DeleteMode,self)){
		lsetview_DestroyView(self);
		DeleteMode = NULL;
		return (struct view *)self;
	    }
	    /* The child may sit offset within this leaf (placechild). */
	    return(view_Hit(self->app,action,view_EnclosedXToLocalX(self->app,x),view_EnclosedYToLocalY(self->app,y),numberOfClicks));
        default:
	    if(DeleteMode ){
		message_DisplayString(NULL,0,"Delete Mode Canceled");
		DeleteMode = NULL;
	    }
            if(!(self->HasFocus)) lsetview_WantInputFocus(self,self);
            return((struct view *)self);
    }
    if(action != view_LeftDown) return((struct view *)self);
    v1 = lsetview_Create(self->level+1,NULL,(struct view *)self);
    v2 = lsetview_Create(self->level+1,NULL,(struct view *)self);
    /* update dataobject */

    ls = Data(self);
    ls->left = DataObject(v1);
    ls->right =  DataObject(v2);
    ls->pct = pct;
    ls->type = self->mode;
    if(self->mode == lsetview_MakeHorz)
        lsetview_HSplit(self,v1,v2,pct,TRUE);
    else
        lsetview_VSplit(self,v1,v2,pct,TRUE);
    self->mode = lsetview_IsSplit;
/*    lsetview_WantUpdate(self,self); */
    lset_NotifyObservers(ls,0);

    return((struct view *)self);
}
static int objecttest(struct lsetview *self, char *name, char *desiredname)
{
    if(class_Load(name) == NULL){
        char foo[640];
        sprintf(foo,"Can't load %s",name);
         message_DisplayString(self, 0, foo);
        return(FALSE);
    }
    if(! class_IsTypeByName(name,desiredname)){
        char foo[640];
        sprintf(foo,"%s is not a %s",name,desiredname);
         message_DisplayString(self, 0, foo);
        return(FALSE);
    }
    return(TRUE);
}
static int lsetview_PlaceApplication(struct lsetview *self)
{
    if(self->child || self->mode == lsetview_IsSplit) return;
    Data(self)->application = TRUE;
    lsetview_PlaceView(self);
}
static int lsetview_PlaceCel(struct lsetview *self)
{
    if(self->child || self->mode == lsetview_IsSplit) return;
    Data(self)->application = CEL;
    lsetview_PlaceView(self);
}

static int lsetview_PlaceValue(struct lsetview *self)
{
    if(self->child || self->mode == lsetview_IsSplit) return;
    Data(self)->application = VALUE;
    self->promptforparameters = 1;
    lsetview_PlaceView(self);
}
static int lsetview_DestroyView(struct lsetview *self)
{
    struct lset *ls = Data(self);
/*    struct lpair *lp = (struct lpair *) self; */
/*
    lset_RemoveObserver(ls,self);
    lset_Finalize(ls);
    lset_Initialize(ls);
*/
    lset_InitializeObject(ls);
    ls->revision = self->revision;
    if(self->app){
	view_UnlinkTree(self->app); 
	view_Destroy(self->app);
    }
    self->HasFocus = 0;
    self->mode = lsetview_UnInitialized;
    self->child = NULL;
    self->app = NULL;
    self->promptforparameters = 0;
    self->pdoc = NULL;
    dolink(self);
    lsetview_WantInputFocus(self,self);
/*    if (lp->obj[0] != NULL)
        view_UnlinkTree(lp->obj[0]);
    if (lp->obj[1] != NULL)
        view_UnlinkTree(lp->obj[1]);
*/
}
static int lsetview_PlaceView(struct lsetview *self)
{
/* if(self->level == 0) return; */
/* prompt for dataobject */
/* create object and view */

    char iname[100];
    char viewname[200];
    long pf; 
    struct lset *ls = Data(self);
    boolean promptforname = im_ArgProvided(view_GetIM((&self->header.view)));
    im_ClearArg(self->header.view.imPtr);    
    if(self->child || self->mode == lsetview_IsSplit) return;
   viewname[0] = '\0';
#ifdef DEBUG
printf("in Place View %d\n",ls->application );
#endif /* DEBUG */
    if(ls->application == CEL){
	strcpy(iname,"cel");
	promptforname = FALSE;
    }
    else {
	pf = message_AskForString(self, 0, "Data object to insert here??: ", 0, iname, sizeof(iname));
	if (pf < 0) return -1;
    }
#ifdef DEBUG
printf("Still in Place View\n");
#endif /* DEBUG */
    if(strlen(iname)==0) {
	promptforname = TRUE;
    }
    else if(ls->application == VALUE){
	    sprintf(viewname,"%sV",iname);
	    if(!class_IsTypeByName(iname,"value")) 
		strcpy(iname,"value");
	    if(!class_IsTypeByName(viewname,"valueview")) 
		promptforname = TRUE ;    
	}
    else if(objecttest(self,iname,"dataobject") == FALSE) return;
    if(promptforname){
	if( message_AskForString (self, 0, "View to place here ", 0, viewname, 200) < 0)
	    return  -1;
	if(objecttest(self,viewname,"view") == FALSE) 
	    return ;
    }

    lset_InsertObject(ls, iname,viewname);
/*    if(makeview(self,ls) )  */
	lset_NotifyObservers(ls,0);
}
int lsetview_DeleteMode(struct lsetview *self)
{
  self->mode = lsetview_Initialized;
    lsetview_WantUpdate(self,self);
    message_DisplayString(self, 0, "Click on lset to delete");
    DeleteMode = self;
}
int lsetview_UnsplitParent(struct lsetview *self)
{
    struct lsetview *parent = (struct lsetview *) self->header.view.parent;
    if(self->child || self->mode == lsetview_IsSplit) return;
    if(parent && class_IsType(self,parent)){
	lsetview_Unsplit(parent,self);
    }
}

int lsetview_ReadView(struct lsetview *self)
{
/* prompt for dataobject */

    char iname[100];
    long pf;
    char realName[1024];
    FILE *thisFile;
    im_ClearArg(self->header.view.imPtr);    
    pf = message_AskForString(self, 0, "File to insert here: ", 0, iname, sizeof(iname));
    if (pf < 0) return -1;
    if(strlen(iname)==0){
	message_DisplayString(self, 0, "No file specified");
	return -1;
    }
    filetype_CanonicalizeFilename(realName, iname, sizeof(realName) - 1);

    if ((thisFile = fopen(realName, "r")) == NULL){
            message_DisplayString(self, 0,"can't open file");
	    return -1;
    }
    lsetview_ReadFile(self,thisFile,iname);
    fclose(thisFile);
}
void lsetview__ReadFile(struct lsetview *self, FILE *thisFile, char *iname)
{
    long objectID;
    char *objectName;
    struct lset *ls = Data(self);
    objectName = filetype_Lookup(thisFile, iname, &objectID, NULL); /* For now, ignore attributes. */
    if(objectName == NULL) objectName = "text";
    if(objecttest(self,objectName,"dataobject") == FALSE) return;
    lset_InsertObject(ls, objectName,NULL);
    if(ls->dobj != NULL) dataobject_Read(ls->dobj,thisFile,objectID);
    lset_NotifyObservers(ls,0);
}
int lsetview_Paste(struct lsetview *self)
{
    FILE *pasteFile;
    if(self->child || self->mode == lsetview_IsSplit) return;
    pasteFile = im_FromCutBuffer(lsetview_GetIM(self));
    lsetview_ReadFile(self,pasteFile,NULL);
    im_CloseFromCutBuffer(lsetview_GetIM(self), pasteFile);

}

/* An HTML row's top meets the top of its text line (lset.ch's
   toporigin); every other lset hangs below the baseline as before. */
void lsetview__GetOrigin(struct lsetview *self, long width, long height, long *originX, long *originY)
{
    *originX = 0;
    *originY = 0;
    if (Data(self) && Data(self)->toporigin)
        *originY = (height / 2 < lset_TOPORIGIN) ? height / 2 : lset_TOPORIGIN;
}

/* Added 2026-08-16 (html branch, lset-table-reflow task): lsetview had
   no DesiredSize override at all, so it inherited lpair's unmodified --
   lpair__DesiredSize only ever looks at self->obj[0]/self->obj[1] (the
   two split children of an INTERNAL split node); for a bare LEAF
   lsetview (self->mode != lsetview_IsSplit, obj[0]/obj[1] both NULL,
   the real content living in self->child instead), lpair's fallback
   branch just echoes back whatever height/width it was asked for
   (capped at a hardcoded 256px if the input exceeds 2048), never once
   consulting self->child's real content size. That silently broke any
   attempt to auto-size an lset leaf to its actual content (confirmed
   live: a real HTML-table-as-lset render collapsed to a wall of empty
   divider lines with real text data proven present but never
   reflected in reported height -- see revival/doc/lset-table-reflow-
   gate1/2-report.md and htmlatk.h's judgment-call log on the html
   branch for the full investigation this fixes).

   Modeled directly on celview__DesiredSize (celv.c), a sibling adew
   class that already solves exactly this problem correctly: forward
   straight to the real child view's own DesiredSize when this is a
   leaf hosting real content, and only fall back to the inherited
   split-partitioning behavior for genuine internal split nodes (or a
   not-yet-linked/empty leaf with no child at all, where there is
   nothing real to forward to). Unlike cel, lset has no desw/desh
   fixed-size-override fields, so there's no "explicit pinned size"
   case to check first -- if there's a real child, always defer to it.
   This is purely additive: internal split nodes (self->mode ==
   lsetview_IsSplit) are untouched, falling through to super_DesiredSize
   (lpair's existing, already-correct percentage-split behavior)
   exactly as before this change. */
/* Offers this wide are natural-width probes, not real space (see
   NaturalWidth's NATURAL_UNLIMITED; htmlimgv.c draws the same line). */
#define NATURAL_PROBE_MIN 100000

enum view_DSattributes lsetview__DesiredSize(struct lsetview *self, long width, long height, enum view_DSpass pass, long *dWidth, long *dHeight)
{
    enum view_DSattributes result;
    self->sizepending = FALSE; /* matches celview__DesiredSize's own reset -- a real query is happening now, so any pending WantNewSize escalation has been serviced. Without this, WantNewSize's debounce guard would latch TRUE forever after the first call and never escalate again. */
    /* CORRECTION (2026-09-25, found chasing a live click-scroll crash
       into a not-yet-rendered part of a Book Rack tableau): recursing
       into self->child before it's linked (view_GetIM NULL) can reach
       real drawing code -- same lazy-linking hazard already guarded in
       lsetscrollcontent__DesiredSize (lsetscrlc.c) and matte__DesiredSize
       (matte.c); this leaf case had the same unconditional recursion
       they were fixed for. Falls through to super_DesiredSize's safe
       default, exactly like the existing "no child at all" case below,
       and self-corrects on the next real layout pass once linked. */
    if (self->mode != lsetview_IsSplit && self->child && view_GetIM(self->child)) {
	struct lset *ls = Data(self);
	long w = width, h = height;
	/* A rounded border pads its child too, as in placechild(). */
	long bw = (ls->borderwidth > 0 && ls->bordercolor[0]) ? ls->borderwidth : 0;
	long padw = 2 * ls->padding + ls->padleft + ls->padright + 2 * bw;
	long padh = 2 * ls->padding + ls->padtop + ls->padbottom + 2 * bw;
	/* Ask the child about the space placechild() will actually give
	   it: the width less padding on each side, then no more than the
	   aligned contentwidth. */
	long cw = (ls->halign != lset_HALIGN_NONE) ? ContentWidth(self) : 0;
	if (padw > 0 && w > padw) w -= padw;
	if (cw > 0 && cw < w)
	    w = cw;
	if (padh > 0 && h > padh) h -= padh;
	result = view_DesiredSize(self->child, w, h, pass, dWidth, dHeight);
	*dWidth += padw;
	/* An aligned leaf fills the width it's offered and places its
	   child within it, so that width is what it wants. Reporting the
	   child's narrower width instead made text embedding the leaf
	   give it only that much, with nothing to align within (The
	   Economist's 166px icon block, 2026-09-28). */
	/* Except to a natural-width probe (NaturalWidth lays text out at
	   an unlimited width, NATURAL_UNLIMITED): there the leaf's width
	   is its content's plus padding.  Echoing the probe's width made
	   a shrink-to-fit box around one -- Amazon's Track package
	   button, a rounded cell holding a link button -- measure
	   millions of pixels wide and span its column (2026-11-16). */
	if (cw > 0 && *dWidth < width)
	    *dWidth = (width >= NATURAL_PROBE_MIN) ? cw + padw : width;
	*dHeight += padh;
	/* An HTML cell's height="N" (lset.ch's minheight) is a floor. */
	if (ls->minheight > *dHeight) *dHeight = ls->minheight;
	if (ls->fixedheight > 0) *dHeight = ls->fixedheight;
	return result;
    }
    result = super_DesiredSize(self, width, height, pass, dWidth, dHeight);
    if (self->mode != lsetview_IsSplit && Data(self) && Data(self)->fixedheight > 0)
	*dHeight = Data(self)->fixedheight;
    /* A split's own composed minwidth (BuildLsetChain/BuildLsetGrid,
       htmlatk.c -- bottom-up sum/max of a real HTML table's declared
       column widths) is a genuine floor lpair's own DesiredSize above
       never looks at: lpair only ever sums/maxes its two children's
       OWN independently-reported sizes, and a plain text-column child
       has no floor of its own (textview just reflows to fit whatever
       it's offered) -- so a split combining a fixed-width image column
       with a flowing text column never asked for more than it was
       casually offered, no matter how wide the table's declared column
       widths actually were. Found live 2026-09-25 (Book Rack's book-
       review card pairs, TryPairFloatedTables/htmlatk.c): row->minwidth
       verified correctly composed to 580 (htmlatktest.test dump), but
       every split beneath the row root reported nothing close to that,
       so ordinary percentage division crushed the text column to a
       sliver and the two floated cards never got their own real 290px
       columns either -- exactly the "single narrow stacked column,
       misaligned image/text" symptom reported live. Only *dWidth is
       bumped, never *dHeight -- minwidth is a horizontal-only floor by
       definition (lset.ch), and super_DesiredSize's own height result
       (from summing/maxing real child content) is already correct. */
    if (self->mode == lsetview_IsSplit) {
	long mw = Data(self)->minwidth;
	if (mw > *dWidth) *dWidth = mw;
	/* A stacked split that gives its bottom child pct percent is
	   offered the sum of its children's heights and divides it by that
	   percentage, which can leave one child less than it needs (the top
	   half of a half-and-half stack lost its bottom half). It wants
	   enough that each child gets its own height from its share, as
	   NodeHeight does on paper. A fixed split, an auto-height one and a
	   height-imposed pass are left as they are. */
	if (pass != view_HeightSet && width < NATURAL_PROBE_MIN
	    && Data(self)->type == lsetview_MakeVert && !Data(self)->autoheight
	    && Data(self)->pct > 0 && Data(self)->pct < 100
	    && self->header.lpair.obj[0] && self->header.lpair.obj[1]
	    && view_GetIM(self->header.lpair.obj[0]) && view_GetIM(self->header.lpair.obj[1])) {
	    long pct = Data(self)->pct, dw0, dw1, h0 = 0, h1 = 0, need0, need1, need;

	    view_DesiredSize(self->header.lpair.obj[0], width, height, view_WidthSet, &dw0, &h0);
	    view_DesiredSize(self->header.lpair.obj[1], width, height, view_WidthSet, &dw1, &h1);
	    if (h0 > 0 && h1 > 0 && h0 < 100000 && h1 < 100000) {
		need1 = (100 * h1 + pct - 1) / pct;
		need0 = (100 * h0 + (100 - pct) - 1) / (100 - pct);
		need = (need0 > need1 ? need0 : need1) + (Data(self)->noseam ? 0 : 1);
		if (need > *dHeight) *dHeight = need;
	    }
	}
	if (Data(self)->minheight > *dHeight) *dHeight = Data(self)->minheight;
    }
    return result;
}

void lsetview__Update(struct lsetview *self)
{
 /*   lsetview_RestoreGraphicsState(self); */
    struct lset *ls = Data(self);
    switch(self->mode){
	case lsetview_NoUpdate:
	    return ;
	case lsetview_FirstUpdate:
            cursor_SetStandard(self->cursor,Cursor_Arrow);
	case lsetview_UpdateView:
	    /* child view needs reinserted */
	    {
	    struct rectangle rr;
	    long foo1,foo2;
	    /* A cell with no child view (empty viewname, or its view
	       class failed to load) can still be told to update, e.g.
	       by WantNewSize; draw it empty, not through a NULL app. */
	    if(self->app == NULL){
		self->mode = lsetview_Initialized;
		lsetview_SetTransferMode(self,graphic_WHITE);
		lsetview_EraseVisualRect(self);
		return;
	    }
	    /* Logical bounds, as FullUpdate uses: a leaf first drawn while
	       partly clipped by the cell holding it got a child too short
	       for its one line, and LinkedIn's white buttons showed their
	       border but no label until a redraw (2026-11-15). */
	    lsetview_GetLogicalBounds(self,&rr);
	    placechild(self, &rr, TRUE);
	    view_InsertView(self->app, self, &rr);
	    view_RetractViewCursors(self->app,self->app);
	    view_DesiredSize(self->app,rr.width,rr.height,view_NoSet,&foo1,&foo2);
	    view_FullUpdate(self->app, view_FullRedraw,0,0,0,0);
	    DrawLeafDecor(self);

	    if(self->mode == lsetview_FirstUpdate && ls->application == CEL &&
	       self->HasFocus)
		view_WantInputFocus(self->app,self->app);

	    self->mode = lsetview_HasView;
	    return;
	    }
	case lsetview_HasView:
	    view_Update(self->app);
	    return;
	case lsetview_IsSplit:
            if(cursor_IsPosted(self->cursor))
                lsetview_RetractCursor(self,self->cursor);
	    {
		/* lpair_TOPFIXED (our two *Fixed types) stores its live
		   size in objsize[0], not objsize[1] -- lpair__SetUp
		   (lpair.c:504-510) sets objsize[0]=bsize/objsize[1]=0
		   for TOPFIXED, the mirror image of PERCENTAGE's
		   objsize[1]=pct/objsize[0]=0. Same live-drag-to-
		   dataobject sync as before, just watching the other
		   slot for our two fixed-pixel types. */
		int fixedIdx = (ls->type == lsetview_MakeHorzFixed || ls->type == lsetview_MakeVertFixed) ? 0 : 1;
		if(self->header.lpair.objsize[fixedIdx] > 0 && ls->pct != self->header.lpair.objsize[fixedIdx]){
		    ls->pct = self->header.lpair.objsize[fixedIdx];
		    lset_NotifyObservers(ls,0);
		}
	    }
            super_Update(self); return ;
        case lsetview_MakeVert:
            cursor_SetStandard(self->cursor,Cursor_HorizontalBars);
            break;
        case lsetview_MakeHorz:
            cursor_SetStandard(self->cursor,Cursor_VerticalBars);
            break;
        case lsetview_Initialized:
            cursor_SetStandard(self->cursor,Cursor_Arrow);
            break;
    }
    if(ls->dobj || ls->left){
	dolink(self);
	return;
    }
    if(self->HasFocus){
        lsetview_SetTransferMode(self,graphic_BLACK);
    }
    else
        lsetview_SetTransferMode(self,graphic_WHITE);
    lsetview_EraseVisualRect(self);
    lsetview_SetTransferMode(self,graphic_INVERT);
   if(!cursor_IsPosted(self->cursor)){
       struct rectangle tr;
       lsetview_GetVisualBounds(self,&tr);
       lsetview_PostCursor(self,&tr,self->cursor);
   }
}
void lsetview__FullUpdate(struct lsetview *self, enum view_UpdateType type, long left, long top, long width, long height)
{
    if(self->mode == lsetview_NeedLink)
	dolink(self);
    if(self->mode == lsetview_HasView){
	struct rectangle rr;
	long foo1,foo2;
/*	lsetview_RestoreGraphicsState(self); */
/*	lsetview_GetVisualBounds(self,&rr); */
	lsetview_GetLogicalBounds(self,&rr);
	placechild(self, &rr, type == view_FullRedraw || type == view_PartialRedraw);
	view_InsertView(self->app, self, &rr);
	view_RetractViewCursors(self->app,self->app);
	view_DesiredSize(self->app,width,height,view_NoSet,&foo1,&foo2);
	/* CORRECTION (2026-09-25, found live -- Book Rack's tableau
	   horizontal scrollbar, endzone-jump-back-to-left-margin misdraw):
	   a view_FullRedraw caller is not required to supply a real
	   rectangle -- lpair__FullUpdate (lpair.c) has an identical,
	   pre-existing workaround with the same reasoning ("there are a
	   few places (drawtxtv.c) where view_FullRedraw ... types get
	   sent with 0 by 0 rectangles"), recomputing its own real
	   rectangle instead of forwarding the caller's. This function
	   never had that guard: it forwarded left/top/width/height
	   straight to self->app (real content, e.g. a textview)
	   unconditionally. lsetscrlc.c's own place_inner()/Update() (the
	   scrollable-tableau wrapper's established "genuinely repaint
	   yourself now" idiom, matching celv.c/imagev.c/colorv.c
	   elsewhere) calls view_FullUpdate(self->inner, view_FullRedraw,
	   0,0,0,0) on every pan -- a 0x0 rectangle silently skipped the
	   actual pixel repaint of self->app's real content, leaving
	   stale pixels from the previous pan position on screen. Use the
	   real, just-computed rr for view_FullRedraw; every other type
	   (PartialRedraw et al.) keeps forwarding the caller's own
	   rectangle unchanged, since only FullRedraw callers are allowed
	   to send a meaningless one. */
	if (type == view_FullRedraw)
	    view_FullUpdate(self->app,type,rr.left,rr.top,rr.width,rr.height);
	else
	    view_FullUpdate(self->app,type,left,top,width,height);
	if (type == view_FullRedraw || type == view_PartialRedraw)
	    DrawLeafDecor(self);
    }
    else if (self->mode == lsetview_IsSplit){
        super_FullUpdate(self,type,left,top,width,height);
    }
    else {
	lsetview_Update(self);
    }
}
void lsetview__ObservedChanged(struct lsetview *self, struct observable *changed, long value)
    {
	struct lset *ls = Data(self);
	struct lpair *lp = (struct lpair *) self;
	struct view *v;
	if(value ==  observable_OBJECTDESTROYED ){
	    if(changed == (struct observable *)self->child ||
	       changed == (struct observable *) DataObject(self) ){
		self->child = NULL;self->app = NULL;
		lsetview_DestroyView(self);
		/*		self->child = NULL;self->app = NULL;
		lsetview_WantUpdate(self,self); */
	    }
	}
	else if(changed == (struct observable *) DataObject(self)){
	    if(self->revision != ls->revision){
		if(self->mode == lsetview_IsSplit){
		    if(lp->obj[0]){
			v = lp->obj[0];
			lp->obj[0] = NULL;
			view_UnlinkTree(v);
			view_Destroy(v);
		    }
		    if(lp->obj[1]){
			v = lp->obj[1];
			lp->obj[1] = NULL;
			view_UnlinkTree(v);
			view_Destroy(v);
		    }
		}
		if(self->app){
		    view_UnlinkTree(self->app);
		    view_RemoveObserver(self->app,self);
		    view_Destroy(self->app);
		}
		self->HasFocus = 0;
		self->mode = lsetview_UnInitialized;
		self->child = NULL;
		self->app = NULL;
		self->promptforparameters = 0;
		self->pdoc = NULL;
		self->level = 0;
		DeleteMode = NULL;
		cursor_SetStandard(self->cursor,Cursor_Arrow);
		dolink(self);
	    }
	    else {
		/* Same objsize[0]-vs-[1] distinction as lsetview__Update
		   above -- ls was already fetched as Data(self) at this
		   function's top. */
		int fixedIdx = (ls->type == lsetview_MakeHorzFixed || ls->type == lsetview_MakeVertFixed) ? 0 : 1;
		if(ls->pct != self->header.lpair.objsize[fixedIdx]){
		    self->header.lpair.objsize[fixedIdx] = ls->pct;
		    self->header.lpair.needsfull = 1;
		    lsetview_WantUpdate(self,self);
		}
	    }

	    super_ObservedChanged(self, changed, value);
	}
    }
boolean lsetview__Unsplit(struct lsetview *self, struct lsetview *who)
{
    struct lpair *lp ;
    struct lsetview *saved;
    struct lset *ll,*oldll;
    lp = (struct lpair *) self;
    if(lp->obj[0] == (struct view *) who)
	saved = (struct lsetview *) lp->obj[1];
    else if (lp->obj[1] == (struct view *) who)
	saved = (struct lsetview *) lp->obj[0];
    else return FALSE;
    if(!class_IsType(saved,self)) return FALSE;
    ll = Data(saved);
    oldll = Data(self);

    oldll->type = ll->type;
    oldll->pct = ll->pct;
    strcpy(oldll->dataname,ll->dataname);
    strcpy(oldll->viewname,ll->viewname);
    strcpy(oldll->refname,ll->refname);
    oldll->dobj = ll->dobj;
    oldll->left = ll->left;
    oldll->right = ll->right;
    oldll->application = ll->application;
    oldll->pdoc = ll->pdoc;
    (oldll->revision)++;
    lset_NotifyObservers(oldll,0);
   /*
    savedlp = (struct lpair *) saved;
    view_UnlinkTree(lp->obj[0]);
    view_UnlinkTree(lp->obj[1]);
    lp->obj[0] = lp->obj[1] = NULL;
    self->mode = saved->mode;
    self->level = saved->level;
    self->child = saved->child;
    self->app = seved->app;
    self->promptforparameters = saved->promptforparameters;
    if(self->mode == lsetview_IsSplit){
	v1 = savedlp->obj[0];
	v2 = savedlp->obj[1];
	savedlp->obj[0] = savedlp->obj[1] = NULL;
	if(ll->type == lsetview_MakeHorz)
	    lsetview_HSplit(self,v1,v2,lp->pct,TRUE);
	else
	    lsetview_VSplit(self,v1,v2,lp->pct,TRUE);
    }
    else if(self->child){
	view_UnlinkTree(self->child);
	view_LinkTree(self->child,self);
    }
    lsetview_Destroy(saved);
    lsetview_Destroy(who);
    lsetview_WantUpdate(self,self);
    */
   
}
void lsetview__ReceiveInputFocus(struct lsetview *self)
{
    if(self->child){
	view_WantInputFocus(self->child,self->child);
	return;
    }
    if(self->mode == lsetview_IsSplit){
	struct lpair *lp = (struct lpair *) self;
	view_WantInputFocus(lp->obj[0],lp->obj[0]);
	return;
    }
    self->HasFocus = 1;
    self->keystate->next = NULL;
    lsetview_PostKeyState(self, self->keystate); 
    lsetview_PostMenus(self,self->menulist);
    lsetview_WantUpdate(self,self);

}
void lsetview__LoseInputFocus(struct lsetview *self)
{
self->HasFocus = 0;
if(self->mode == lsetview_MakeVert || self->mode == lsetview_MakeHorz)
    self->mode = lsetview_Initialized;
lsetview_WantUpdate(self,self);
}
boolean lsetview__InitializeObject(struct classheader *classID, struct lsetview *self)
{
    self->HasFocus = 0;
    self->mode = lsetview_UnInitialized;
    self->child = NULL;
    self->app = NULL;
    self->keystate = keystate_Create(self,newKeymap);
    self->menulist = menulist_DuplicateML(newMenus,self);
    self->cursor = cursor_Create(self);
    self->promptforparameters = 0;
    self->pdoc = NULL;
    self->level = 0;
    self->sizepending = FALSE;
    DeleteMode = NULL;
    return TRUE;
}
static void lsetview_SplitVert(struct lsetview *self)
{
if(self->child || self->mode == lsetview_IsSplit) return;
self->mode = lsetview_MakeHorz;
lsetview_WantUpdate(self,self);
}
static void lsetview_SplitHorz(struct lsetview *self)
{
if(self->child || self->mode == lsetview_IsSplit) return;
self->mode = lsetview_MakeVert;
lsetview_WantUpdate(self,self);
}

void lsetview__LinkTree(struct lsetview *self, struct view *parent)
{
    super_LinkTree(self, parent);
    if(self->child) 
	view_LinkTree(self->child,self);
    if(self->mode == lsetview_NeedLink) dolink(self);
}
/* Added 2026-08-16, same session/investigation as the DesiredSize
   override above: this only ever handled the "redraw myself" half of
   a size-change notification (mode=UpdateView + a local WantUpdate),
   never the "tell my parent to re-layout around me" half. view's own
   base implementation (view__WantNewSize, view.c) climbs exactly one
   level to self->parent when self==requestor; celview__WantNewSize
   (celv.c) calls this via super_WantNewSize(self,self) in addition to
   its own local bookkeeping. lsetview never made that call at all, so
   an embedding container (e.g. a text object that reserved space for
   this lset before its real content had linked/loaded) was never told
   to re-ask once the real size became known -- confirmed live: text
   content rendered correctly at its real size once this leaf's
   DesiredSize fix landed, but the surrounding blank space reserved by
   the embedding text object never shrank to match, and its scrollbar
   (sized from the same stale reservation) didn't reflect true content
   size either. Fix: escalate via the real WantNewSize chain too, not
   just a same-level WantUpdate -- same shape as celview's fix for the
   identical problem in a sibling class. */
void lsetview__WantNewSize(struct lsetview *self, struct view *requestor)
{
	/* A split (its children are the lsetviews) or a cell with no child
	   view (empty cell) has no self->app to reinsert and redraw;
	   switching it to UpdateView clobbered a split's IsSplit mode and
	   sent Update through a NULL app (ez crash/redraw loop on launchapp's
	   Layout page, 13 empty cells). Nothing to do. */
	if (self->mode == lsetview_IsSplit || self->app == NULL)
	    return;
	self->mode = lsetview_UpdateView;
	lsetview_WantUpdate(self,self);
	/* Debounced exactly like celview__WantNewSize (celv.c) -- omitting
	   this guard on the first attempt at this fix caused a real,
	   confirmed infinite loop: escalating unconditionally on every
	   call let some downstream re-layout reaction re-trigger another
	   WantNewSize before this one had even been serviced, observed
	   live via lldb as lsetview__DesiredSize firing hundreds of times
	   a second with identical width/height across a small rotating
	   set of self pointers -- a resonant ping-pong, not real work.
	   sizepending is reset to FALSE at the top of
	   lsetview__DesiredSize (a real query happening now means
	   whatever was pending has been serviced), so at most one
	   escalation is ever in flight per leaf at a time. */
	if (!self->sizepending) {
	    super_WantNewSize(self,self);
	    self->sizepending = TRUE;
	}
}
boolean lsetview__InitializeClass(struct classheader *classID)
{
    char *cmdString;
    struct proctable_Entry *tempProc;
    newMenus = menulist_New();
    newKeymap = keymap_New();
    tempProc = proctable_DefineProc(cmdString = "lsetview-Insert-Object", lsetview_PlaceView,&lsetview_classinfo,NULL, "Set the object of a child view");
/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\033\t"); */
/*    menulist_AddToML(newMenus,"lset,Set Object~31",tempProc,NULL,0); */
    tempProc = proctable_DefineProc("lsetview-Destroy-Object", lsetview_DestroyView,&lsetview_classinfo,NULL, "Destroy the child view");
    keymap_BindToKey(newKeymap,"\033d",tempProc,0);


    tempProc = proctable_DefineProc(cmdString = "lsetview-Insert-value", lsetview_PlaceValue,&lsetview_classinfo,NULL, "Set the value of a child view");
/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\033\t"); */
/*    menulist_AddToML(newMenus,"lset,Set value~34",tempProc,NULL,0); */

    tempProc = proctable_DefineProc(cmdString = "lsetview-Insert-application", lsetview_PlaceApplication,&lsetview_classinfo,NULL, "Set the application of a child view");
    menulist_AddToML(newMenus,"lset,Set application~32",tempProc,NULL,0);
    tempProc = proctable_DefineProc(cmdString = "lsetview-Insert-Cel", lsetview_PlaceCel,&lsetview_classinfo,NULL, "Set the Cel of a child view");
    menulist_AddToML(newMenus,"lset,Set Cel~30",tempProc,NULL,0);

    tempProc = proctable_DefineProc(cmdString = "lsetview-Paste", lsetview_Paste,&lsetview_classinfo,NULL, "Fill lset with contents of cut buffer");
    menulist_AddToML(newMenus,"lset,Paste~36",tempProc,NULL,0);


/*
    tempProc = proctable_DefineProc(cmdString = "lsetview-Delete-Mode", lsetview_DeleteMode,&lsetview_classinfo,NULL, "sets delete mode");
*/
    tempProc = proctable_DefineProc(cmdString = "lsetview-Unsplit", lsetview_UnsplitParent,&lsetview_classinfo,NULL, "Unsplits parent lset");
    menulist_AddToML(newMenus,"lset,Unsplit Lset~40",tempProc,NULL,0);/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\033t"); */
    tempProc = proctable_DefineProc(cmdString = "lsetview-Read-File", lsetview_ReadView,&lsetview_classinfo,NULL, "read a file into a child view");
/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\030\t"); */
    menulist_AddToML(newMenus,"lset,Insert File~35",tempProc,NULL,0);

    tempProc = proctable_DefineProc(cmdString = "lsetview-Split-Horz", (procedure)lsetview_SplitHorz,&lsetview_classinfo,NULL, "split the lpair Horizontally");
/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\033\t"); */
    menulist_AddToML(newMenus,"lset,Split Horizontal~11",tempProc,NULL,0);
    tempProc = proctable_DefineProc(cmdString = "lsetview-Split-Vert", (procedure)lsetview_SplitVert,&lsetview_classinfo,NULL, "split the lpair Vertically");
/*    keymap_BindToKey(newKeymap,cmdString,NULL,"\033\t"); */
    menulist_AddToML(newMenus,"lset,Split Vertically~10",tempProc,NULL,0);
    return TRUE;
}
void lsetview__InitChildren(struct lsetview *self)
{
    if(self->child) 
	view_InitChildren(self->child);
    else     super_InitChildren(self);

}
boolean lsetview__CanView(struct lsetview *self, char *TypeName)
{
    return class_IsTypeByName(TypeName,"lset");
}
void lsetview__Print(struct lsetview *self, FILE *file, char *processor, char *finalFormat, boolean topLevel)
{
    struct lpair *lself = (struct lpair *) self;
    if(self->child) 
	view_Print(self->child,file, processor, finalFormat, topLevel);
    else {
	if (lself->obj[0] != NULL)
	    view_Print(lself->obj[0] ,file, processor, finalFormat, topLevel);
	if (lself->obj[1] != NULL)
	    view_Print(lself->obj[1] ,file, processor, finalFormat, topLevel);
    }
}
/* ---- printing through a printdev -----------------------------------
   An lset prints from its data: every split and leaf lays itself out as
   lpair and lsetview do on the screen (lpair_ComputeSizesFromTotal,
   lpair_ResetDimensions, placechild above), one pixel to a point, and
   each leaf prints its child view in the box it gets. The views printing
   needs, a split's two lsetviews and a leaf's child, are made when first
   wanted, headless, in the places the screen keeps them (obj[0], obj[1],
   child and app), and are dropped again by dolink if the view is later
   drawn for real. A split's minwidth is a floor on the width it lays out
   at; the whole lset is scaled down, never up, when that is wider than
   the width offered. */

#define LS_EMPTY_H 256	/* an empty cell's height, lpair's STARTHEIGHT */

static void DropPrintViews(struct lsetview *self)
{
    struct view *v;
    int i;

    for (i = 0; i < 2; i++) {
	v = self->header.lpair.obj[i];
	if (v != NULL) {
	    self->header.lpair.obj[i] = NULL;
	    view_UnlinkTree(v);
	    view_Destroy(v);
	}
    }
    if (self->app != NULL) {
	v = self->app;
	self->app = NULL;
	self->child = NULL;
	view_UnlinkTree(v);
	view_Destroy(v);
    }
}

static boolean IsSplitNode(struct lset *ls)
{
    return ls != NULL && ls->left != NULL && ls->right != NULL;
}

/* the split is side by side (lpair's vertical bar), not stacked */
static boolean SideBySide(struct lset *ls)
{
    return ls->type == lsetview_MakeHorz || ls->type == lsetview_MakeHorzFixed || ls->type == lsetview_MakeHorzFixedRight;
}

/* lpair_ComputeSizes: what the two children get of total pixels, less the
   one-pixel seam unless the split has none */
static void SplitSizes(struct lset *ls, long total, long *c0, long *c1)
{
    long t = total;

    if (total <= 0) {
	*c0 = *c1 = 0;
	return;
    }
    if (!ls->noseam)
	t -= 1;
    if (ls->type == lsetview_MakeHorzFixed || ls->type == lsetview_MakeVertFixed) {
	*c0 = ls->pct < t ? ls->pct : t;
	*c1 = t - *c0;
    }
    else if (ls->type == lsetview_MakeHorzFixedRight) {
	*c1 = ls->pct < t ? ls->pct : t;
	*c0 = t - *c1;
    }
    else {
	*c1 = (ls->pct * t) / 100;
	*c0 = t - *c1;
    }
}

/* The child lsetview of a split's side i, the screen's if it has one. */
static struct lsetview *PrintSub(struct lsetview *self, int i)
{
    struct lset *ls = Data(self);
    struct dataobject *want = (struct dataobject *) (i == 0 ? ls->left : ls->right);
    struct view *v = self->header.lpair.obj[i];

    if (v != NULL && view_GetDataObject(v) == want)
	return (struct lsetview *) v;
    v = (struct view *) lsetview_Create(self->level + 1, (struct lset *) want, (struct view *) self);
    self->header.lpair.obj[i] = v;
    return (struct lsetview *) v;
}

static boolean IsScroll(struct view *v)
{
    return class_IsTypeByName(class_GetTypeName(v), "scroll");
}

/* A leaf's child view: the screen's, or one made now. NULL for an empty cell. */
static struct view *PrintLeaf(struct lsetview *self)
{
    struct lset *ls = Data(self);
    struct view *v, *a;

    if (self->child != NULL)
	return (self->app != NULL && IsScroll(self->app)) ? self->app : self->child;
    if (ls == NULL || ls->viewname[0] == '\0')
	return NULL;
    v = AdewMakeView(ls->viewname, ls->dobj);
    if (v == NULL)
	return NULL;
    self->child = v;
    self->app = NULL;
    /* a cell that shows its child in a scroll view (its application
       layer, as makeview does) prints the scroll view */
    if (ls->application == TRUE && (a = view_GetApplicationLayer(v)) != NULL) {
	if (a != v && IsScroll(a))
	    self->app = a;
	else if (a != v)
	    view_DeleteApplicationLayer(v, a);
    }
    if (self->app == NULL)
	self->app = v;
    view_LinkTree(self->app, (struct view *) self);
    return self->app;
}

/* NaturalWidth on paper: a node's natural one-line width, or -1 when it
   can't be told. The same sums as the screen's, over the print views;
   a text gives its widest line when offered a natural-width probe
   (txtvps.c's NATURAL_PRINT_PROBE), not DesiredSize. */
#define NATURAL_PRINT_PROBE 100000
static long PrintNaturalWidth(struct view *v)
{
    long a, b, bw, dw = -1, dh = 0;

    if (v == NULL)
	return -1;
    if (class_IsTypeByName(class_GetTypeName(v), "lsetview")) {
	struct lsetview *lv = (struct lsetview *) v;
	struct lset *ls = Data(lv);

	if (ls == NULL)
	    return -1;
	if (IsSplitNode(ls)) {
	    a = PrintNaturalWidth((struct view *) PrintSub(lv, 0));
	    b = PrintNaturalWidth((struct view *) PrintSub(lv, 1));
	    switch (ls->type) {
		case lsetview_MakeHorzFixed: return (b < 0) ? -1 : ls->pct + b;
		case lsetview_MakeHorzFixedRight: return (a < 0) ? -1 : a + ls->pct;
		case lsetview_MakeHorz: return (a < 0 || b < 0) ? -1 : a + b;
		default: return (a < 0 || b < 0) ? -1 : (a > b ? a : b);
	    }
	}
	(void) PrintLeaf(lv);
	if (lv->child == NULL || (a = PrintNaturalWidth(lv->child)) < 0)
	    return -1;
	bw = (ls->borderwidth > 0 && ls->bordercolor[0]) ? ls->borderwidth : 0;
	return a + 2 * ls->padding + ls->padleft + ls->padright + 2 * bw;
    }
    if (class_IsTypeByName(class_GetTypeName(v), "textview")) {
	view_DesiredPrintSize(v, NATURAL_PRINT_PROBE, NATURAL_PRINT_PROBE, view_WidthSet, &dw, &dh);
	return (dw >= 0 && dw < NATURAL_PRINT_PROBE) ? dw : -1;
    }
    return -1;
}

/* ContentWidth on paper: a shrink-to-fit leaf's child's natural width,
   else contentwidth. */
static long PrintContentWidth(struct lsetview *self)
{
    struct lset *ls = Data(self);

    if (ls->shrinkwidth) {
	long nw;

	(void) PrintLeaf(self);
	nw = PrintNaturalWidth(self->child);
	if (nw > 0)
	    return nw;
    }
    return ls->contentwidth;
}

/* a leaf's padding on each side: cellpadding, the CSS padding and the border */
static void LeafPad(struct lset *ls, long *pl, long *pr, long *pt, long *pb)
{
    long bw = (ls->borderwidth > 0 && ls->bordercolor[0]) ? ls->borderwidth : 0;

    *pl = ls->padding + ls->padleft + bw;
    *pr = ls->padding + ls->padright + bw;
    *pt = ls->padding + ls->padtop + bw;
    *pb = ls->padding + ls->padbottom + bw;
}

/* the height a leaf wants at this width, as lsetview__DesiredSize reports it */
static long LeafHeight(struct lsetview *self, long width, long height)
{
    struct lset *ls = Data(self);
    struct view *v = PrintLeaf(self);
    long pl, pr, pt, pb, w = width, h = height, dw = 0, dh = 0, cw;

    if (v == NULL)
	return ls->fixedheight > 0 ? ls->fixedheight : LS_EMPTY_H;
    LeafPad(ls, &pl, &pr, &pt, &pb);
    if (pl + pr > 0 && w > pl + pr)
	w -= pl + pr;
    cw = (ls->halign != lset_HALIGN_NONE) ? PrintContentWidth(self) : 0;
    if (cw > 0 && cw < w)
	w = cw;
    if (pt + pb > 0 && h > pt + pb)
	h -= pt + pb;
    if (view_GetDevPrintInterface(v, "generic") == NULL)
	dh = ADEW_PH_H;
    else
	view_DesiredPrintSize(v, w, h, view_WidthSet, &dw, &dh);
    dh += pt + pb;
    if (ls->minheight > dh)
	dh = ls->minheight;
    if (ls->fixedheight > 0)
	dh = ls->fixedheight;
    return dh;
}

/* the height a node wants at this width: a side-by-side split the taller
   of its halves, a stacked one the sum */
static long NodeHeight(struct lsetview *self, long width, long height)
{
    struct lset *ls = Data(self);
    long h, d0, d1, c0, c1;

    if (ls == NULL)
	return 0;
    if (!IsSplitNode(ls))
	return LeafHeight(self, width, height);
    if (SideBySide(ls)) {
	SplitSizes(ls, width, &c0, &c1);
	d0 = NodeHeight(PrintSub(self, 0), c0, height);
	d1 = NodeHeight(PrintSub(self, 1), c1, height);
	h = d0 > d1 ? d0 : d1;
    }
    else {
	d0 = NodeHeight(PrintSub(self, 0), width, height);
	d1 = NodeHeight(PrintSub(self, 1), width, height);
	h = d0 + d1;
	/* The screen asks for the sum and then gives the bottom child pct
	   percent of it, which can leave a child less than it needs (a
	   narrow lset on the screen is usually tall enough). A percentage
	   stack here is as tall as both children need to get their
	   natural heights from the split. */
	if (!ls->autoheight && ls->type != lsetview_MakeVertFixed && ls->pct > 0 && ls->pct < 100) {
	    long need1 = (100 * d1 + ls->pct - 1) / ls->pct;
	    long need0 = (100 * d0 + (100 - ls->pct) - 1) / (100 - ls->pct);
	    long need = (need0 > need1 ? need0 : need1) + (ls->noseam ? 0 : 1);

	    if (need > h)
		h = need;
	}
    }
    if (ls->minheight > h)
	h = ls->minheight;
    return h;
}

/* the width the node lays out at when offered width: at least the
   minwidth of a split, and of the splits stacked inside it */
static long PrintNatW(struct lsetview *self, long width)
{
    struct lset *ls = Data(self);
    long n = width;

    if (IsSplitNode(ls)) {
	if (!SideBySide(ls)) {
	    long a = PrintNatW(PrintSub(self, 0), width), b = PrintNatW(PrintSub(self, 1), width);

	    n = a > b ? a : b;
	}
	if (ls->minwidth > n)
	    n = ls->minwidth;
    }
    return n;
}

static long DrawNode(struct lsetview *self, struct printdev *d, long W, long H);

/* a child node in the box (x, y, w, h) from the top left of its parent's, H tall */
static long DrawSub(struct printdev *d, struct lsetview *sub, long H, long x, long y, long w, long h)
{
    long n;

    if (w < 1 || h < 1)
	return 0;
    printdev_Save(d);
    printdev_Translate(d, (double) x, (double) (H - y - h));
    printdev_ClipRect(d, 0.0, 0.0, (double) w, (double) h);
    n = DrawNode(sub, d, w, h);
    printdev_Restore(d);
    return n;
}

/* A leaf's child, in the box (0, 0) to (W, H) less the padding, aligned */
static long PrintLeafChild(struct lsetview *self, struct printdev *d, struct view *v, long W, long H)
{
    struct lset *ls = Data(self);
    long pl, pr, pt, pb, cw;
    double left, top, w, h;
    char *what;

    LeafPad(ls, &pl, &pr, &pt, &pb);
    left = 0.0; top = 0.0; w = (double) W; h = (double) H;
    if (W > pl + pr) { left = (double) pl; w = (double) (W - pl - pr); }
    if (H > pt + pb) { top = (double) pt; h = (double) (H - pt - pb); }
    cw = (ls->halign != lset_HALIGN_NONE) ? PrintContentWidth(self) : 0;
    if (cw > 0 && (double) cw < w) {
	if (ls->halign == lset_HALIGN_CENTER)
	    left += (long) ((w - cw) / 2);
	else if (ls->halign == lset_HALIGN_RIGHT)
	    left += w - cw;
	w = (double) cw;
    }
    what = ls->dobj != NULL ? class_GetTypeName(ls->dobj) : ls->viewname;
    return AdewPrintChild(d, v, what, (double) H, left, top, w, h,
			  ls->valign == lset_VALIGN_MIDDLE ? 1 : (ls->valign == lset_VALIGN_BOTTOM ? 2 : 0));
}

/* A rectangle with corners of radius rad as a closed path, each corner
   a Bezier quarter circle; counterclockwise, or clockwise when reverse
   is set, so that one inside the other in opposite directions fills as
   a ring under the nonzero rule. A radius of 0 gives square corners. */
#define RR_KAPPA 0.5523
static void RoundRectPath(struct printdev *d, double x, double y, double w, double h, double rad, boolean reverse)
{
    double k = RR_KAPPA * rad, x1 = x + w, y1 = y + h;

    if (rad <= 0.0) {
	printdev_MoveTo(d, x, y);
	if (reverse) {
	    printdev_LineTo(d, x, y1);
	    printdev_LineTo(d, x1, y1);
	    printdev_LineTo(d, x1, y);
	}
	else {
	    printdev_LineTo(d, x1, y);
	    printdev_LineTo(d, x1, y1);
	    printdev_LineTo(d, x, y1);
	}
	printdev_ClosePath(d);
	return;
    }
    printdev_MoveTo(d, x + rad, y);
    if (reverse) {
	printdev_CurveTo(d, x + rad - k, y, x, y + rad - k, x, y + rad);
	printdev_LineTo(d, x, y1 - rad);
	printdev_CurveTo(d, x, y1 - rad + k, x + rad - k, y1, x + rad, y1);
	printdev_LineTo(d, x1 - rad, y1);
	printdev_CurveTo(d, x1 - rad + k, y1, x1, y1 - rad + k, x1, y1 - rad);
	printdev_LineTo(d, x1, y + rad);
	printdev_CurveTo(d, x1, y + rad - k, x1 - rad + k, y, x1 - rad, y);
    }
    else {
	printdev_LineTo(d, x1 - rad, y);
	printdev_CurveTo(d, x1 - rad + k, y, x1, y + rad - k, x1, y + rad);
	printdev_LineTo(d, x1, y1 - rad);
	printdev_CurveTo(d, x1, y1 - rad + k, x1 - rad + k, y1, x1 - rad, y1);
	printdev_LineTo(d, x + rad, y1);
	printdev_CurveTo(d, x + rad - k, y1, x, y1 - rad + k, x, y1 - rad);
	printdev_LineTo(d, x, y + rad);
	printdev_CurveTo(d, x, y + rad - k, x + rad - k, y, x + rad, y);
    }
    printdev_ClosePath(d);
}

/* A leaf with rounded corners or a border (lset.ch's radius,
   borderwidth, bordercolor), placed as DrawRoundedBox places them on
   the screen: the radius is clamped the same way, the leaf's
   background fills the rounded shape, the child is clipped to it (the
   screen paints over whatever falls outside the curve), and the border
   is a ring inside the leaf's edge, borderwidth wide, whose inner edge
   has radius less borderwidth (square when that is not positive),
   drawn over the child. */
static long DrawRoundLeaf(struct lsetview *self, struct printdev *d, struct view *v, long W, long H)
{
    struct lset *ls = Data(self);
    long rad = ls->radius, bw = 0, n;
    double r, g, b;

    if (ls->borderwidth > 0 && ls->bordercolor[0])
	bw = ls->borderwidth;
    if (rad > W / 2) rad = W / 2;
    if (rad > H / 2) rad = H / 2;
    if (rad > RR_MAXRADIUS) rad = RR_MAXRADIUS;
    if (rad < 0) rad = 0;
    if (ls->bgcolor[0] != '\0' && print_LookUpColor(ls->bgcolor, &r, &g, &b)) {
	printdev_Save(d);
	printdev_SetRGB(d, r, g, b);
	RoundRectPath(d, 0.0, 0.0, (double) W, (double) H, (double) rad, FALSE);
	printdev_Fill(d);
	printdev_Restore(d);
    }
    printdev_Save(d);
    if (rad > 0) {
	RoundRectPath(d, 0.0, 0.0, (double) W, (double) H, (double) rad, FALSE);
	printdev_Clip(d);
    }
    n = PrintLeafChild(self, d, v, W, H);
    printdev_Restore(d);
    if (bw > 0 && print_LookUpColor(ls->bordercolor, &r, &g, &b)) {
	printdev_Save(d);
	printdev_SetRGB(d, r, g, b);
	RoundRectPath(d, 0.0, 0.0, (double) W, (double) H, (double) rad, FALSE);
	if (W > 2 * bw && H > 2 * bw)
	    RoundRectPath(d, (double) bw, (double) bw, (double) (W - 2 * bw), (double) (H - 2 * bw),
			  (double) (rad > bw ? rad - bw : 0), TRUE);
	printdev_Fill(d);
	printdev_Restore(d);
    }
    return n;
}

/* Draws the node in its own box (0, 0) to (W, H); returns the number of
   insets that could not be printed. */
static long DrawNode(struct lsetview *self, struct printdev *d, long W, long H)
{
    struct lset *ls = Data(self);
    struct view *v;
    long n = 0, seam, c0, c1;
    double r, g, b;

    if (ls == NULL || W < 1 || H < 1)
	return 0;
    if (IsSplitNode(ls)) {
	struct lsetview *a = PrintSub(self, 0), *bb = PrintSub(self, 1);
	long x0, y0, w0, h0, x1, y1, w1, h1, dh;

	seam = ls->noseam ? 0 : 1;
	if (SideBySide(ls)) {
	    SplitSizes(ls, W, &c0, &c1);
	    x0 = 0; y0 = 0; w0 = c0; h0 = H;
	    x1 = c0 + seam; y1 = 0; w1 = c1; h1 = H;
	    if (ls->vcenter) {
		dh = NodeHeight(a, w0, H);
		if (dh > 0 && dh < H) { y0 = (H - dh) / 2; h0 = dh; }
		dh = NodeHeight(bb, w1, H);
		if (dh > 0 && dh < H) { y1 = (H - dh) / 2; h1 = dh; }
	    }
	}
	else {
	    SplitSizes(ls, H, &c0, &c1);
	    if (ls->autoheight) {
		dh = NodeHeight(a, W, H);
		if (dh > 0) {
		    if (dh > H)
			dh = H;
		    c0 = dh;
		    c1 = H - dh;
		}
	    }
	    x0 = 0; y0 = 0; w0 = W; h0 = c0;
	    x1 = 0; y1 = c0 + seam; w1 = W; h1 = c1;
	}
	/* the divider is a black line in the seam; with no seam the second
	   child's own background covers where it would be */
	if (!ls->nobar && !ls->noseam) {
	    printdev_Save(d);
	    printdev_SetRGB(d, 0.0, 0.0, 0.0);
	    if (SideBySide(ls))
		printdev_Rect(d, (double) c0, 0.0, 1.0, (double) H);
	    else
		printdev_Rect(d, 0.0, (double) (H - c0 - 1), (double) W, 1.0);
	    printdev_Fill(d);
	    printdev_Restore(d);
	}
	n += DrawSub(d, a, H, x0, y0, w0, h0);
	n += DrawSub(d, bb, H, x1, y1, w1, h1);
	return n;
    }

    /* a leaf: its background over the whole box, then the child inside the padding */
    v = PrintLeaf(self);
    if (v != NULL && (ls->radius > 0 || ls->borderwidth > 0))
	return DrawRoundLeaf(self, d, v, W, H);
    if (ls->bgcolor[0] != '\0' && print_LookUpColor(ls->bgcolor, &r, &g, &b)) {
	printdev_Save(d);
	printdev_SetRGB(d, r, g, b);
	printdev_Rect(d, 0.0, 0.0, (double) W, (double) H);
	printdev_Fill(d);
	printdev_Restore(d);
    }
    if (v == NULL)
	return 0;
    return PrintLeafChild(self, d, v, W, H);
}

void *lsetview__GetDevPrintInterface(struct lsetview *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

void lsetview__DesiredPrintSize(struct lsetview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    long nat, h;

    *dw = width;
    *dh = 0;
    if (Data(self) == NULL || width <= 0)
	return;
    nat = PrintNatW(self, width);
    /* Offered less than its minimum width it says so, as the screen's
       size does: the text that places it then moves it to a line of its
       own instead of squeezing it into the rest of this one. */
    if (nat > width)
	*dw = nat;
    h = NodeHeight(self, nat, height);
    if (nat > width)
	h = AdewCeil((double) h * (double) width / (double) nat);
    *dh = h < 1 ? 1 : h;
}

void lsetview__PrintDevRect(struct lsetview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    long nat, W = logw, H = logh, n;
    double s = 1.0;

    AdewSetSkipped((struct dataobject *) Data(self), 0);
    if (Data(self) == NULL || logw < 1 || logh < 1)
	return;
    nat = PrintNatW(self, logw);
    printdev_Save(d);
    if (nat > logw) {
	s = (double) logw / (double) nat;
	W = nat;
	H = AdewCeil((double) logh / s);
	printdev_Translate(d, 0.0, (double) logh - (double) H * s);
	printdev_Scale(d, s, s);
    }
    n = DrawNode(self, d, W, H);
    printdev_Restore(d);
    AdewSetSkipped((struct dataobject *) Data(self), n);
}

/* The printed line places an inset by its print origin (txtvps.c), so
   an HTML row's top meets the top of its line on paper as GetOrigin
   has it on the screen. */
void lsetview__GetPrintOrigin(struct lsetview *self, long width, long height, long *originX, long *originY)
{
    lsetview_GetOrigin(self, width, height, originX, originY);
}

void lsetview__PrintDevDoc(struct lsetview *self, struct printdev *d, long pagew, long pageh)
{
    AdewPrintDoc((struct view *) self, d, pagew, pageh);
}

void lsetview__FinalizeObject(struct classheader *classID, struct lsetview *self)
{
    if(self->menulist) menulist_Destroy(self->menulist);
    if(self->app){
	struct view *child = self->child;
	view_UnlinkTree(child);
	self->child = NULL;
	view_RemoveObserver(child,self);
	view_Destroy(child);
    }
}
