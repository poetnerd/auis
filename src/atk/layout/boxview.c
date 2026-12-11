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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/layout/RCS/boxview.c,v 1.9 1994/04/17 19:33:20 rr2b Exp $";
#endif

/* $ACIS$ */

 

#define viewname(v) ((v) == NULL ? "<NO VIEW>" : atom_Name(atomlist_First(view_GetName(v))))
#define classname(do) ((do) == NULL ? "<NO OBJECT>" : class_GetTypeName(do))

#ifndef _IBMR2
#endif /* _IBMR2 */

#include <class.h>
#include <assert.h>
#include <rect.h>

#include <atomlist.ih>
#include <dataobj.ih>
#include <filetype.ih>
#include <im.ih>
#include <message.ih>
#include <region.ih>
#include <txttroff.ih>
#include <view.ih>

#include <box.ih>
#include <boxview.eh>
#include "../adew/adewprt.h"

static boolean boxview_debug=0;
/* replace child view with another object */

void InitChild(struct boxview *self);			/* forward reference */

void ReplaceChild(struct boxview *self, struct view *child, char *dataname)
{
    char foo[81];

    if (boxview_debug)
	printf("ReplaceChild(%s, %s)\n", viewname(child), dataname);

    assert(child == self->child || self->child == NULL);

    if(! class_IsTypeByName(dataname, "dataobject")){
        sprintf(foo, "%s is not a dataobject", dataname);
	message_DisplayString(&getView(self), 0, foo);
        return;
    }

    if (child != NULL) {
	view_UnlinkTree(child);
	view_Destroy(child);
	self->child = NULL;
    }

    box_FillInContents(getBox(self), dataname);
    InitChild(self);
    if (self->child != NULL)
	view_WantInputFocus(self->child, self->child);
}

/* initialize child view corresponding to box contents */

void InitChild(struct boxview *self)
{
    char *subviewname;			/* name for new view */

    if (getBox(self)->contents == NULL) {
	ReplaceChild(self, self->child, "filler");
    }

    if (self->child != NULL)
	return;

    subviewname = dataobject_ViewName(getBox(self)->contents);
    self->child = (struct view *) class_NewObject(subviewname);
    if (self->child == NULL) {
	printf("unable to create child view\n");
	return;
    }
    view_SetDataObject(self->child, getBox(self)->contents);
    view_LinkTree(self->child, &getView(self));

    if (boxview_debug)
	printf("InitChild created %s\n", subviewname); 
}

boolean boxview__InitializeClass(struct classheader *classID)
{

    if (boxview_debug)
	printf("boxview_InitializeClass(%lx)\n", (long)classID);

    return TRUE;
}

/* initialize box view */

boolean boxview__InitializeObject(struct classheader *classID, struct boxview *self)
{
    if (boxview_debug)
	printf("boxview_InitializeObject(%lx)\n", (long)classID);

    self->updateNeeded = FALSE;
    self->lastUpdate = 0;
    self->child = NULL;
    /* InitChild(self); */
    return TRUE;
}

/* get width of box */

int boxview__BoxWidth(struct boxview *self)
{
    return 3;
}

/* negotiate size of view */

enum view_DSattributes boxview__DesiredSize(struct boxview *self, long width, long height, enum view_DSpass pass, long *dWidth, long *dHeight)
{
    long desiredWidth;
    long desiredHeight;
    enum view_DSattributes rc;
    int tw = boxview_BoxWidth(self);

    if (boxview_debug)
	printf("boxview_DesiredSize(, %ld, %ld, %d, .. )\n", width, height, (int)pass);

    InitChild(self);
    if (self->child == NULL) {
	desiredWidth = desiredHeight = 0;
	rc = view_WidthFlexible | view_HeightFlexible;
    }
    else 
	rc = view_DesiredSize(self->child, width - 2*tw, height - 2*tw, pass, &desiredWidth, &desiredHeight);

    *dWidth = desiredWidth + 2*tw;
    *dHeight = desiredHeight + 2*tw;

    return rc;
}

/* draw box proper */

void boxview__DrawBox(struct boxview *self)
{
    boxview_DrawRectSize(self, boxview_GetLogicalLeft(self), boxview_GetLogicalTop(self), boxview_GetLogicalWidth(self) - 1, boxview_GetLogicalHeight(self) - 1);
}

/* update image */

void Update(struct boxview *self, enum view_UpdateType how, struct rectangle *updateRect, boolean contentsChanged)
{
    struct region *updateRegion;	/* region for this update */
    struct region *remainingRegion;	/* region to be updated */
    struct rectangle r;			/* child rectangle */
    struct region *childRegion;		/* visual region available to child */
    int tw = boxview_BoxWidth(self);

    /* make sure child is filled in*/

    InitChild(self);

    /* initialize region being updated */

    remainingRegion = boxview_GetVisualRegion(self, region_CreateEmptyRegion());
    if (updateRect != NULL) {
	updateRegion = region_CreateRectRegion(updateRect);
	region_IntersectRegion(remainingRegion, updateRegion, remainingRegion);
	region_Destroy(updateRegion);
    }
    boxview_SetClippingRegion(self, remainingRegion);
    if (contentsChanged)
	boxview_EraseVisualRect(self);

    /* redraw box */

    boxview_DrawBox(self);

    /* update child */

    rectangle_SetRectSize(&r, boxview_GetLogicalLeft(self) + tw, boxview_GetLogicalTop(self) + tw, boxview_GetLogicalWidth(self) - 2*tw, boxview_GetLogicalHeight(self) - 2*tw);
    childRegion = region_CreateRectRegion(&r);
    region_IntersectRegion(childRegion, remainingRegion, childRegion);
    region_Destroy(remainingRegion);
    boxview_SetClippingRegion(self, childRegion);

    if (!contentsChanged)
	/* do nothing */ ;
    else if (self->child == NULL) {
	boxview_FillRect(self, &r, boxview_BlackPattern(self));
    }
    else if (updateRect != NULL) {
	if (boxview_debug)
	    printf("FullUpdating %s\n", dataobject_ViewName(getBox(self)->contents));
	view_InsertView(self->child, self, &r);
	region_OffsetRegion(childRegion, -tw, -tw);
	view_SetVisualRegion(self->child, childRegion);
	view_FullUpdate(self->child, how, rectangle_Left(updateRect), rectangle_Top(updateRect), rectangle_Width(updateRect), rectangle_Height(updateRect));
    }
    else {
	if (boxview_debug)
	    printf("Redrawing %s\n", dataobject_ViewName(getBox(self)->contents));
	view_InsertView(self->child, self, &r);
	region_OffsetRegion(childRegion, -tw, -tw);
	view_SetVisualRegion(self->child, childRegion);
	view_FullUpdate(self->child, view_FullRedraw, 0, 0, rectangle_Width(&r), rectangle_Height(&r));
    }
    region_Destroy(childRegion);
}

/* full update when window changes */

void boxview__FullUpdate(struct boxview *self, enum view_UpdateType how, long left, long top, long width, long height)
{
    struct rectangle cliprect;		/* actual updated rectangle */

    if (boxview_debug)
	printf("boxview_FullUpdate(%d, %ld, %ld, %ld, %ld)\n", (int)how, left, top, width, height);

    /* define rectangle actually being updated */

    if (how == view_PartialRedraw || how == view_LastPartialRedraw)
	rectangle_SetRectSize(&cliprect, left, top, width, height);
    else {
	rectangle_SetRectSize(&cliprect, boxview_GetVisualLeft(self), boxview_GetVisualTop(self), boxview_GetVisualWidth(self), boxview_GetVisualHeight(self));
    }
    /* perform the update */

    boxview_SetTransferMode(self, graphic_COPY);
    Update(self, how, &cliprect, TRUE);
    if (how == view_FullRedraw) {
	self->updateNeeded = FALSE;
	self->lastUpdate = box_GetModified(getBox(self));
    }
}

/* partial update in response to WantUpdate request */

void boxview__Update(struct boxview *self)
{
    if (boxview_debug)
	printf("boxview_Update needed=%d\n", self->updateNeeded);

    Update(self, -1, NULL, (self->lastUpdate < box_GetModified(getBox(self))));
    self->updateNeeded = FALSE;
    self->lastUpdate = box_GetModified(getBox(self));
}

/* process mouse hit */

struct view * boxview__Hit(struct boxview *self, enum view_MouseAction action, long x, long y, long numberOfClicks)
{
    int tw = boxview_BoxWidth(self);

    if (boxview_debug)
	printf("boxview_Hit(%d, %ld, %ld, %ld)\n", (int) action, x, y, numberOfClicks);

    if (self->child == NULL)
	return &getView(self);
    else 
	return view_Hit(self->child, action, x - tw, y - tw, numberOfClicks);
}

/* update request */

void RequestUpdate(struct boxview *self)
{
    if (boxview_debug)
	printf("RequestUpdate() already=%d\n", self->updateNeeded);

    if (!self->updateNeeded) {
	self->updateNeeded = TRUE;
	boxview_WantUpdate(self, &getView(self));
    }
}

/* handle child's request for a new size */

void boxview__WantNewSize(struct boxview *self, struct view *requestor)
{
    if (boxview_debug)
	printf("boxview_WantNewSize(%s)\n", viewname(requestor));

    if (self->child == requestor && getView(self).parent != NULL) {
	view_WantNewSize(getView(self).parent, self);
    }
}

/* unlink a view for a component */

void boxview__UnlinkNotification(struct boxview *self, struct view *unlinkedview)
{
    if (boxview_debug)
	printf("boxview_UnlinkNotification %s\n", viewname(unlinkedview));

    if (unlinkedview == self->child)
	self->child = NULL;

    super_UnlinkNotification(self, unlinkedview);
}

/* tear down a boxview */

void boxview__FinalizeObject(struct classheader *classID, struct boxview *self)
{
    if (boxview_debug)
	printf("boxview_FinalizeObject\n");

}

/* build tree of views */

void boxview__LinkTree(struct boxview *self, struct view *parent)
{

    if (boxview_debug)
	printf("boxview_LinkTree to %s\n", viewname(parent));

    if (self->child != NULL)
      view_LinkTree(self->child, self);

    super_LinkTree(self, parent);
}

/* notification that observed object changed */

void boxview__ObservedChanged(struct boxview *self, struct observable *changed, long status)
{
    if (boxview_debug)
	printf("boxview_ObservedChanged(%ld)\n", status);

    if (changed	!= &getBox(self)->header.observable)	/* if it is not my dataobject */
	super_ObservedChanged(self, changed, status);

    else { /* my dataobject has changed */

	if (status != observable_OBJECTDESTROYED)
	    RequestUpdate(self);
    }
}

/* toggle boxview_debug */

void boxview__ToggleDebug(struct boxview *self)
{

/*
    the rather peculiar if statement below is designed to work properly
    in either the case that box and boxview are loaded separately or
    loaded together (ie two or one copies of 'debug')
*/
    if (boxview_debug) {
	box_ToggleDebug(getBox(self));
	boxview_debug = 0;
    } else {
	box_ToggleDebug(getBox(self));
	boxview_debug = 1;
    }
}

/* past object into selected component */

void boxview__Paste(struct boxview *self)
{
    FILE *pasteFile;
    long objectID;
    char *objectName;

    if (boxview_debug)
	printf("boxview_Paste()\n");

    pasteFile = im_FromCutBuffer(boxview_GetIM(self));
    objectName = filetype_Lookup(pasteFile, NULL, &objectID, NULL); /* For now, ignore attributes. */
    if(objectName == NULL)
	objectName = "text";
    ReplaceChild(self, self->child, objectName);
    if (getBox(self)->contents != NULL)
	dataobject_Read(getBox(self)->contents, pasteFile, objectID);
    im_CloseFromCutBuffer(boxview_GetIM(self), pasteFile);

}

/* print as part of larger document */

void boxview__Print(struct boxview *self, FILE *f, char *processor, char *finalFormat, boolean toplevel)
{
    int tw = boxview_BoxWidth(self);

    if (boxview_debug)
	printf("boxview_Print(%lx, %lx, %s, %s, %d)\n", (long)self, (long)f, processor, finalFormat, toplevel);

    /* set up  top-level stuff */

    if (class_Load("texttroff") == NULL)
	printf("Can't load texttroff - document initializtion missing.\n");
    if (toplevel && class_IsLoaded("texttroff"))
	texttroff_BeginDoc(f);

    InitChild(self);

    fprintf(f, ".sp -\\n(VSu\n");	/* move up one line */
    fprintf(f, "\\D'l %ldp 0'", boxview_GetLogicalWidth(self));  /* draw box */
    fprintf(f, "\\D'l 0 %ldp'", boxview_GetLogicalHeight(self));
    fprintf(f, "\\D'l %ldp 0'", -boxview_GetLogicalWidth(self));
    fprintf(f, "\\D'l 0 %ldp'", -boxview_GetLogicalHeight(self));
    fprintf(f, "\n");			/* I think this moves back down a line */

    fprintf(f, ".sp %dp\n", tw);	/* vertical down to enclosed object */
    fprintf(f, ".in +%dp\n", tw);	/* indent for box */
    fprintf(f, ".ll -%dp\n", 2 * tw);

    if (self->child) {
	view_InsertViewSize(self->child, self, boxview_GetLogicalLeft(self) + tw, boxview_GetLogicalTop(self) + tw, boxview_GetLogicalWidth(self) - 2*tw, boxview_GetLogicalHeight(self) - 2*tw);
	view_Print(self->child, f, processor, finalFormat, FALSE);
    }

    fprintf(f, ".in -%dp\n", tw);	/* remove box indentation */
    fprintf(f, ".ll +%dp\n", 2 * tw);

    if (toplevel && class_IsLoaded("texttroff"))
	texttroff_EndDoc(f);
}

/* ---- printing through a printdev -----------------------------------
   The box prints as the screen draws it: a one point black frame on the
   outermost ring of its rectangle, and the child in the rectangle inside
   the frame's width (BoxWidth). The child view is the screen's, or one
   made now the way InitChild makes it, kept for the screen to use. An
   empty box shows a filler on the screen (InitChild puts one in the box);
   printing draws a filler made for the occasion and leaves the box as it
   is. A child that cannot print gets the labelled placeholder and is
   counted in the box's "printinsetsskipped". */

static struct view *BoxPrintChild(struct boxview *self)
{
    struct box *b = getBox(self);
    struct view *v;

    if (self->child != NULL)
	return self->child;
    if (b == NULL || b->contents == NULL)
	return NULL;
    v = AdewMakeView(dataobject_ViewName(b->contents), b->contents);
    if (v == NULL)
	return NULL;
    view_LinkTree(v, &getView(self));
    self->child = v;
    return v;
}

/* the filler an empty box shows, made headless; *fp gets its data object */
static struct view *BoxFiller(struct boxview *self, struct dataobject **fp)
{
    struct dataobject *f;
    struct view *v;

    *fp = NULL;
    if (class_Load("filler") == NULL || (f = (struct dataobject *) class_NewObject("filler")) == NULL)
	return NULL;
    v = AdewMakeView("fillerview", f);
    if (v == NULL) {
	dataobject_Destroy(f);
	return NULL;
    }
    *fp = f;
    return v;
}

static void BoxDropFiller(struct view *v, struct dataobject *f)
{
    if (v != NULL)
	view_Destroy(v);
    if (f != NULL)
	dataobject_Destroy(f);
}

void *boxview__GetDevPrintInterface(struct boxview *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return (void *) self;
    return NULL;
}

/* as boxview__DesiredSize: the child's size inside the frame, plus the frame */
void boxview__DesiredPrintSize(struct boxview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    int tw = boxview_BoxWidth(self);
    struct box *b = getBox(self);
    struct dataobject *f = NULL;
    struct view *child;
    long cw = 0, ch = 0;

    *dw = 0;
    *dh = 0;
    if (b == NULL)
	return;
    child = (b->contents == NULL) ? BoxFiller(self, &f) : BoxPrintChild(self);
    if (child != NULL && view_GetDevPrintInterface(child, "generic") != NULL)
	view_DesiredPrintSize(child, width - 2 * tw, height - 2 * tw, pass, &cw, &ch);
    else {
	cw = width - 2 * tw;
	ch = ADEW_PH_H;
    }
    if (f != NULL)
	BoxDropFiller(child, f);
    *dw = cw + 2 * tw;
    *dh = ch + 2 * tw;
    if (*dw > width)
	*dw = width;
    if (*dw < 2 * tw)
	*dw = 2 * tw;
}

void boxview__PrintDevRect(struct boxview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    int tw = boxview_BoxWidth(self);
    struct box *b = getBox(self);
    struct dataobject *f = NULL;
    struct view *child;
    double W = (double) logw, H = (double) logh;
    long n = 0;

    if (b == NULL)
	return;
    AdewSetSkipped((struct dataobject *) b, 0);
    if (logw < 1 || logh < 1)
	return;
    printdev_Save(d);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_Rect(d, 0.0, H - 1.0, W, 1.0);
    printdev_Fill(d);
    printdev_Rect(d, 0.0, 0.0, W, 1.0);
    printdev_Fill(d);
    printdev_Rect(d, 0.0, 0.0, 1.0, H);
    printdev_Fill(d);
    printdev_Rect(d, W - 1.0, 0.0, 1.0, H);
    printdev_Fill(d);
    printdev_Restore(d);
    if (b->contents == NULL) {
	child = BoxFiller(self, &f);
	if (child != NULL)
	    n = AdewPrintChildIn(d, child, "filler", H, (double) tw, (double) tw, W - 2 * tw, H - 2 * tw);
	BoxDropFiller(child, f);
    }
    else {
	child = BoxPrintChild(self);
	n = AdewPrintChildIn(d, child, class_GetTypeName(b->contents), H, (double) tw, (double) tw, W - 2 * tw, H - 2 * tw);
    }
    AdewSetSkipped((struct dataobject *) b, n);
}

/* A document that is only a box: the box at the width of the margin box. */
void boxview__PrintDevDoc(struct boxview *self, struct printdev *d, long pagew, long pageh)
{
    AdewPrintDoc((struct view *) self, d, pagew, pageh);
}
