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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/supportviews/RCS/matte.c,v 2.17 1994/04/15 17:33:19 rr2b Exp $";
#endif


 


#define UNSET 0
#define FUDGE 2
#define matte_ChangeWidth 1
#define matte_ChangeHeight 2

#include <class.h>
#include <bind.ih>
#include <view.ih>
#include <viewref.ih>
#include <menulist.ih>
#include <cursor.ih>
#include <graphic.ih>
#include <im.ih>
#include <keymap.ih>

#include <environ.ih>
#include <image.ih>

#include <matte.eh>
static void UpdateCursors(struct matte *self);

#define RESIZING TRUE
#define DRAWING FALSE

struct menulist *matteMenus;
static struct keymap *matteKeyMap;

static void UpdateCursors(struct matte *self)
{
    switch(self->Moving){
	case matte_ChangeWidth:
	    im_SetProcessCursor(self->widthcursor);
	    break;
	case matte_ChangeHeight:
	     im_SetProcessCursor(self->heightcursor);
	    break;
	default:
	    if(self->WasMoving){
		im_SetProcessCursor(NULL);
		self->WasMoving = FALSE;
	    }
	    else if(self->resizing){
		struct rectangle sb;	
		long width  = matte_GetLogicalWidth(self) ;
		long height = matte_GetLogicalHeight(self) ;

		if(width <= FUDGE || height <= FUDGE) break;
		sb.top = 0; sb.left = width - FUDGE + 1;
		sb.height = height - FUDGE; sb.width = FUDGE -1 ;
		matte_PostCursor(self,&sb,self->widthcursor);
		sb.top = height - FUDGE + 1; sb.left =0;
		sb.height = FUDGE - 1 ; sb.width = width - FUDGE;
		matte_PostCursor(self,&sb,self->heightcursor);
	    }
	    else if(self->WasResizing){
		matte_RetractViewCursors(self,self);
		self->WasResizing = FALSE;
	    }
	    break;
    }
}
void matte__Print(struct matte *self, FILE *file, char *processor, char *finalFormat, boolean topLevel)
{
    if(self->child) 
	view_Print(self->child,file, processor, finalFormat, topLevel);
}

/* The print methods pass straight through to the single child. */
void matte__PrintDevDoc(struct matte *self, struct printdev *d, long pagew, long pageh)
{
    if (self->child != NULL)
	view_PrintDevDoc(self->child, d, pagew, pageh);
}

void matte__PrintDevRect(struct matte *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    if (self->child != NULL)
	view_PrintDevRect(self->child, d, logw, logh, visrect);
}

void *matte__GetDevPrintInterface(struct matte *self, char *type)
{
    if (self->child != NULL)
	return view_GetDevPrintInterface(self->child, type);
    return NULL;
}

void matte__DesiredPrintSize(struct matte *self, long w, long h, enum view_DSpass pass, long *dw, long *dh)
{
    if (self->child != NULL)
	view_DesiredPrintSize(self->child, w, h, pass, dw, dh);
    else
	super_DesiredPrintSize(self, w, h, pass, dw, dh);
}

void matte__GetPrintOrigin(struct matte *self, long w, long h, long *x, long *y)
{
    if (self->child != NULL)
	view_GetPrintOrigin(self->child, w, h, x, y);
    else
	super_GetPrintOrigin(self, w, h, x, y);
}

struct view_printoptlist *matte__PrintOptions(struct matte *self)
{
    if (self->child != NULL)
	return view_PrintOptions(self->child);
    return super_PrintOptions(self);
}

long matte__GetPrintOption(struct matte *self, struct atom *opt)
{
    if (self->child != NULL)
	return view_GetPrintOption(self->child, opt);
    return super_GetPrintOption(self, opt);
}

void matte__SetPrintOption(struct matte *self, struct view_printopt *opt, long value)
{
    if (self->child != NULL)
	view_SetPrintOption(self->child, opt, value);
    else
	super_SetPrintOption(self, opt, value);
}
/* GUARD (2026-09-25, found live via lldb-equivalent crash-log reading
   against Book Rack's deeply-nested HTML tables -- see project memory
   project_lazy_linking_invariant.md and lsetscrlc.c's own top-of-file
   note on this same ATK characteristic, first documented there
   2026-09-23). self->child is only guaranteed to have a valid
   window/graphic context (view_GetIM non-NULL) once something has
   actually linked it in (LinkTree, or InsertView's imPtr side effect);
   matte__LinkTree links self->child at ordinary matte-creation time,
   which covers the common case, but a matte several real levels deep
   inside a still-being-laid-out textview line (drawtxtv.c's
   GenerateLineItems querying an embedded view's DesiredSize to measure
   the line it's about to draw, itself invoked while a FullUpdate
   cascade is still walking down through Book Rack's nested-table
   structure) can be reached before its own LinkTree/InsertView has run.
   Recursing into such a child's DesiredSize is not inherently unsafe --
   it's only a problem when that recursion reaches real content that
   assumes a valid drawable/colormap (textview__LineRedraw's color-
   allocation calls, confirmed live: EXC_BAD_ACCESS/SIGSEGV inside
   xcolormap__AllocColor <- SetFGColor <- xgraphic__SetForegroundColor
   <- textview__LineRedraw <- textview__DesiredSize, reached from here).
   Treating an unlinked child the same as no child at all -- the
   existing, already-safe fallback below -- self-corrects on the next
   real layout pass once this child is actually linked, same reasoning
   as lsetscrollcontent__DesiredSize's own guard. */
#define matte_ChildReady(s) ((s)->child && view_GetIM((s)->child))
enum view_DSattributes matte__DesiredSize(struct matte *self, long width, long height, enum view_DSpass pass, long *dWidth, long *dHeight)
{
    enum view_DSattributes val;
    long pwidth , pheight ;
    /* noborder (matte.ch): HTML-table content wrapped in this matte
       wants zero reserved border, not the usual 2px picture-frame
       margin -- see matte.ch's own comment on the field. */
    int border = self->noborder ? 0 : 2;
    self->sizepending = FALSE;
    if(matte_ChildReady(self) && self->desw == UNSET && self->desh == UNSET) {
	val = view_DesiredSize(self->child, width -border , height -border , pass, dWidth, dHeight);
	*dWidth += border;
	*dHeight += border;
	return val;
    }
    pheight = (self->desh != UNSET) ? self->desh : height - border;
    pwidth = (self->desw != UNSET) ? self->desw : width - border;
    switch(pass){
	case view_HeightSet:
	    pheight = height -border;
	    if(self->desw != UNSET){
		*dWidth = self->desw;
		return view_Fixed;
	    }
	    break;
	case view_WidthSet:
	    pwidth = width - border;
	    if(self->desh != UNSET ){
		*dHeight = self->desh;
		return view_Fixed;
	    }
	    break;
	case view_NoSet:
	    if(self->desh != UNSET && self->desw != UNSET){
		*dHeight = self->desh;
		*dWidth = self->desw;
		return view_Fixed;
	    }
	    if(self->desh != UNSET) pass = view_HeightSet;
	    else if(self->desw != UNSET) pass = view_WidthSet;
    }
    if(matte_ChildReady(self))val = view_DesiredSize(self->child, pwidth , pheight , pass, dWidth, dHeight);
    else{
	val = view_HeightFlexible | view_WidthFlexible;
	*dHeight = height - border;
	*dWidth = width - border;
    }
    if(self->desh == UNSET) *dHeight += border;
    else  *dHeight = self->desh;
    if(self->desw == UNSET) *dWidth += border;
    else *dWidth = self->desw;
    if(*dWidth > width) *dWidth = width;
    if(*dHeight > height ) *dHeight = height;
    return val;
}

void matte__GetOrigin(struct matte *self, long width, long height, long *originX, long *originY)
{
    if (self->child != NULL)
        view_GetOrigin(self->child, width, height, originX, originY);
    else
        super_GetOrigin(self, width, height, originX, originY);
}

void matte__WantInputFocus(struct matte *self, struct view *requestor)
{
    if(((struct view *)self)==requestor && self->child) super_WantInputFocus(self, self->child);
    else super_WantInputFocus(self, requestor);
}

void matte__ReceiveInputFocus(struct matte *self)
{
    if(self->child) view_ReceiveInputFocus(self->child);
    matte_WantUpdate(self,self);
}

void matte__LoseInputFocus(struct matte *self)
{
    if(self->child) view_LoseInputFocus(self->child);
    matte_WantUpdate(self,self);
}

boolean matte__Wheel(struct matte *self, enum view_WheelDirection dir, long x, long y)
{
    if (self->child == NULL) return FALSE;
    return view_Wheel(self->child, dir, view_EnclosedXToLocalX(self->child, x), view_EnclosedYToLocalY(self->child, y));
}

struct view * matte__Hit(struct matte *self, enum view_MouseAction action, long mousex, long mousey, long numberOfClicks)
{
    if((self->child && !self->resizing) || self->ref == NULL)	
	return view_Hit(self->child,action,view_EnclosedXToLocalX(self->child, mousex), view_EnclosedYToLocalY(self->child, mousey),numberOfClicks);

    switch(action){
	case view_LeftDown:
	case view_RightDown:
	    {
	    long width = matte_GetLogicalRight(self);
	    long height = matte_GetLogicalBottom(self);
	    if(width - FUDGE < mousex) self->Moving = matte_ChangeWidth;
	    else if(height - FUDGE < mousey) self->Moving = matte_ChangeHeight;
	    else if(self->child) 
		return view_Hit(self->child,action,view_EnclosedXToLocalX(self->child, mousex), view_EnclosedYToLocalY(self->child, mousey),numberOfClicks);
	    else return FALSE;
	    UpdateCursors(self);
	    return (struct view *) self;
	    }
	case view_RightUp:
	case view_LeftUp:
	    if(self->Moving){
		int move = self->Moving;
		self->Moving = 0;
		self->WasMoving = 1;
		UpdateCursors(self);
		if(move == matte_ChangeWidth && mousex > 0) {
			self->ref->desw = mousex + 1;
			viewref_NotifyObservers(self->ref,0);
		}
		else if(move == matte_ChangeHeight && mousey > 0) {
			self->ref->desh = mousey + 1;
			viewref_NotifyObservers(self->ref,0);
		}
		return (struct view *) self;
	    }
    }
    if(self->Moving) return (struct view *) self;
    return NULL;
}
int UpdateDrawing(struct matte *self)
{
    if(self->OldMode != self->drawing){
	struct rectangle enclosingRect;
	matte_SetTransferMode(self,graphic_INVERT);
	enclosingRect.top = 0; enclosingRect.left = 0;
	enclosingRect.width  = matte_GetLogicalWidth(self) -1 ;
	enclosingRect.height = matte_GetLogicalHeight(self) -1 ;
	matte_DrawRect(self,&enclosingRect);
	self->OldMode = self->drawing;
    }
}
void matte__Update(struct matte *self)
{
    if(self->ref && self->desw != self->ref->desw || self->desh != self->ref->desh){
	self->desw = self->ref->desw ;
	self->desh = self->ref->desh ;
	if(!self->sizepending) {
	    super_WantNewSize(self,self); 
	    self->sizepending = TRUE;
	}
	return; /* Might as well, since our parent will be redrawing us again */
    }
    if(self->child) view_Update(self->child);
    UpdateCursors(self);
    UpdateDrawing(self);
}
void matte__FullUpdate(struct matte *self, enum view_UpdateType type, long left, long top, long width, long height)
{
    struct rectangle enclosingRect;
    if(type == view_FullRedraw && self->ref && (self->desw != self->ref->desw || self->desh != self->ref->desh)){
	self->desw = self->ref->desw ;
	self->desh = self->ref->desh ;
	if(!self->sizepending) {
	    super_WantNewSize(self,self); 
	    self->sizepending = TRUE;
	}
	return; /* Might as well, since our parent will be redrawing us again */
    }
    enclosingRect.top = 0; enclosingRect.left = 0;
    enclosingRect.width  = matte_GetLogicalWidth(self) -1 ;
    enclosingRect.height = matte_GetLogicalHeight(self) -1 ;
    if(type != view_Remove && !self->noborder){
	UpdateCursors(self);
	if(type != view_MoveNoRedraw){
	    matte_SetTransferMode(self,graphic_WHITE);
	    matte_DrawRect(self,&enclosingRect);
	    matte_SetTransferMode(self,graphic_INVERT);
	    if(self->drawing){
		matte_DrawRect(self,&enclosingRect);
	    }
	    self->OldMode = self->drawing;
	}
    } else if(type != view_Remove) {
	UpdateCursors(self);
    }
    /* noborder (matte.ch): give the child the whole rect -- no 1px
       frame margin reserved, matching DesiredSize's border=0. */
    if(!self->noborder) {
	enclosingRect.top++; enclosingRect.left++;
	enclosingRect.width--  ;
	enclosingRect.height-- ;
    } else {
	enclosingRect.width++;
	enclosingRect.height++;
    }

    if(self->child) {
	view_InsertView(self->child, self, &enclosingRect);
	matte_RetractViewCursors(self,self->child);
	view_FullUpdate(self->child,type,left,top,width,height);
    }
}
int matte_PromptForViewName(struct matte *self)
{   /* MISSING FUNCTION */
return NULL;
}
struct matte * matte__Create(struct classheader *classID, struct viewref *vr, struct view *parent)
{
    struct matte *self;
    char *viewT=vr->viewType;
    self = matte_New();
    self->ref = vr;
    self->desh = self->ref->desh;
    self->desw = self->ref->desw;
    /* Also no border around an image marked borderless (image.ch's
       noBorder, set by htmlatk.c on inline HTML-mail images): the
       matte's 1px frame showed as a white box around The Economist's
       icons and quote mark on its dark bands (2026-11-14). */
    self->noborder = (vr->dataObject != NULL) &&
	(class_IsTypeByName(class_GetTypeName(vr->dataObject), "lset")
	 || (class_IsTypeByName(class_GetTypeName(vr->dataObject), "image")
	     && image_GetNoBorder((struct image *) vr->dataObject)));
    matte_LinkTree(self,parent);

    if(vr->dataObject && class_IsTypeByName(class_GetTypeName(vr->dataObject), "unknown")) {
	if(viewT==NULL || !class_IsTypeByName(viewT, "unknownv")) {
	    viewT="unknownv";
	}
    }
    if(viewT == NULL || !class_IsTypeByName(viewT,"view")){
	if(!matte_PromptForViewName(self)) {
	    matte_Destroy(self);
	    return(NULL);
	}
    }
    if((self->child = (struct view *)class_NewObject(viewT)) == NULL){
	matte_Destroy(self);
	return(NULL);
    }
    if(vr->dataObject)
	view_SetDataObject(self->child ,vr->dataObject);
    view_LinkTree(self->child,(struct view *)self);
    viewref_AddObserver(vr,self);
    view_AddObserver(self->child,self);
    return(self);
}
void matte__SetDataObject(struct matte *self, struct dataobject *dd)
{
    if(self->child){
	view_SetDataObject(self->child,dd);
    }
}
boolean matte__InitializeObject(struct classheader *classID, struct matte *self)
{
    self->widthcursor = cursor_Create(self);
    self->heightcursor = cursor_Create(self);
    cursor_SetStandard(self->heightcursor,Cursor_HorizontalBars);
    cursor_SetStandard(self->widthcursor,Cursor_VerticalBars);
    self->Moving = 0; 
    self->WasMoving = 0;
    self->resizing = environ_GetProfileSwitch("ResizeInset", RESIZING);
    self->WasResizing = 0;
    self->ref = NULL;
    self->child = NULL;
    self->desw = self->desh = UNSET;
    self->menus = menulist_DuplicateML(matteMenus, self);
    self->drawing = environ_GetProfileSwitch("DrawInsetBorder", DRAWING);
    self->sizepending = TRUE;
    self->noborder = FALSE;
    return TRUE;
}
void matte__SetResizing(struct matte *self, long key)
{
    if(self->resizing == 0){
	self->resizing = 1;
    }
    else {
	self->resizing = 0;
	self->WasResizing = 1;
    }
    matte_WantUpdate(self,self);
}
void matte__SetDrawing(self,key)
struct matte *self;
long key;
{
    self->drawing = !self->drawing;
    matte_WantUpdate(self,self);
}
void matte__PostMenus(struct matte *self, struct menulist *menulist)
{
    menulist_ClearChain(self->menus);
    menulist_ChainBeforeML(self->menus, menulist, menulist);
    super_PostMenus(self, self->menus);
}
void matte__WantNewSize(struct matte *self, struct view *requestor)
{

    if(self->ref && (self->ref->desw != UNSET ||  self->ref->desh != UNSET)){
	self->ref->desw = self->ref->desh = UNSET;
      self->desw = self->desh = UNSET;
	viewref_NotifyObservers(self->ref,0);
    }
      if(!self->sizepending) {
	super_WantNewSize(self,self);
	  self->sizepending = TRUE;
      }
}

static struct bind_Description matteBindings[]={
    {"matte-allow-resizing",NULL,0,NULL,0,0,matte__SetResizing,"Allow view to resize" },
    {"matte-allow-drawing",NULL,0,NULL,0,0,matte__SetDrawing,"Draw the view's border" },
    NULL
};

boolean matte__InitializeClass(struct classheader *classID)
{
    matteMenus = menulist_New();
    matteKeyMap =  keymap_New();
    bind_BindList(matteBindings, matteKeyMap , matteMenus, &matte_classinfo);
    return TRUE;
}
void matte__ObservedChanged(struct matte *self, struct observable *changed, long value)
{
    if(changed == (struct observable *)self->ref ) 
    {
	if (value == observable_OBJECTDESTROYED){
	    self->ref = NULL;
 /* assumes the parent is also observing the viewref and will destroy the matte */
/*	    matte_Destroy(self); */
	}
	else if (self->ref && self->desw != self->ref->desw || self->desh != self->ref->desh) 
	    matte_WantUpdate(self,self);
	}
    if(changed == (struct observable *)self->child && value ==  observable_OBJECTDESTROYED){
	self->child = NULL;
	if(self->ref) {
	    struct viewref *vv = self->ref;
	    self->ref = NULL;
	    viewref_RemoveObserver(vv,self);
	    viewref_Destroy(vv);
	}
	else matte_Destroy(self);
    }
}
void matte__LinkTree(struct matte *self, struct view *parent)
{

    super_LinkTree(self, parent);
    if (self->child != NULL)
        view_LinkTree(self->child, self);
}
void matte__InitChildren(struct matte *self)
{
    if (self->child != NULL)
        view_InitChildren(self->child);
}
void matte__FinalizeObject(struct classheader *classID, struct matte *self)
{
    if(self->child){
	struct view *child = self->child;
	self->child = NULL;
	view_RemoveObserver(child,self);
	view_Destroy(child);
    }
    if(self->ref){
	viewref_RemoveObserver(self->ref,self);
    }
    cursor_Destroy(self->widthcursor);
    cursor_Destroy(self->heightcursor);
    menulist_Destroy(self->menus);
}
