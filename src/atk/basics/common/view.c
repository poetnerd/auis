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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/basics/common/RCS/view.c,v 2.24 1993/06/07 22:28:27 rr2b Exp $";
#endif


#include <class.h>
#include <andrewos.h>

#include <im.ih>
#include <atom.ih>
#include <atomlist.ih>
#include <dataobj.ih>
#include <fontdesc.ih>
#include <graphic.ih>
#include <describe.ih>
#include <cmap.ih>
#include <environ.ih>
#include <view.eh>
static void EnsureName(struct view *self);
static void view_SetDefaultColors(struct view *self, struct view *parent);

#define min(v1,v2) ((v1)<(v2) ? (v1) : (v2))
#define view_STARTHEIGHT 150
struct atom * A_name;
struct atom * A_atomlist;
struct atom * A_context;
static struct atom *A_printoption, *A_printer, *A_psfile, *A_papersize;
static struct atom *A_tofile, *A_landscape, *A_scale;
static struct view_printopt view_printoptels[6];
static struct view_printoptlist view_printopts = { view_printoptels, 6, NULL };

boolean view__InitializeClass(struct classheader *classID)
{
  A_name = atom_Intern("name");
  A_context = atom_Intern("context");
  A_atomlist = atom_Intern("atomlist");
  A_printoption = atom_Intern("printoption");
  A_printer = atom_Intern("printer");
  A_psfile = atom_Intern("psfile");
  A_papersize = atom_Intern("papersize");
  A_tofile = atom_Intern("tofile");
  A_landscape = atom_Intern("landscape");
  A_scale = atom_Intern("scale");

  view_printoptels[0].name = A_printer;
  view_printoptels[0].type = atom_Intern("string");
  view_printoptels[0].label = "Name of printer";
  view_printoptels[1].name = A_psfile;
  view_printoptels[1].type = atom_Intern("file");
  view_printoptels[1].label = "Name of output file";
  view_printoptels[2].name = A_tofile;
  view_printoptels[2].type = atom_Intern("boolean");
  view_printoptels[2].label = "Print to file";
  view_printoptels[3].name = A_landscape;
  view_printoptels[3].type = atom_Intern("boolean");
  view_printoptels[3].label = "Landscape mode";
  view_printoptels[4].name = A_scale;
  view_printoptels[4].type = atom_Intern("int");
  view_printoptels[4].label = "Print scale (percent)";
  view_printoptels[5].name = A_papersize;
  view_printoptels[5].type = atom_Intern("string");
  view_printoptels[5].label = "Paper size";
  return TRUE;
}

boolean view__InitializeObject(struct classheader *classID, struct view *self)
{
    self->imPtr = NULL;
    self->parent = NULL;
    self->dataobject = NULL;
    self->drawable = graphic_CreateGraphic(self);
    self->name = NULL;
    self->className = NULL;
    self->name_explicitly_set = FALSE;
    return TRUE;
}

void view__FinalizeObject(struct classheader *classID, struct view *self)
{    
    if (self->dataobject != NULL)  {
	dataobject_RemoveObserver(self->dataobject, self);
	dataobject_Destroy(self->dataobject);
	self->dataobject=NULL;
    }

    if (self->name != NULL) {
	atomlist_Destroy(self->name);
	self->name=NULL;
    }

    if(self->className!=NULL) {
	atomlist_Destroy(self->className);
	self->className=NULL;
    }

    if (self->drawable != NULL)  {
	graphic_Destroy(self->drawable);
	self->drawable=NULL;
    }
}

void view__ObservedChanged(struct view *self, struct observable *changed, long value)
{
    if (changed == (struct observable *) self->dataobject)  {
	if (value == observable_OBJECTDESTROYED)
	    self->dataobject = NULL;
	else
	    view_WantUpdate(self, self);
    }
}

void view__SetDataObject(struct view *self, struct dataobject *dataobject)
{
    struct atomlist *newname;
    struct atomlist *context;

    if(self->dataobject==dataobject)
	return;

    if (self->dataobject != NULL) {
	dataobject_RemoveObserver(self->dataobject, self);
	dataobject_Destroy(self->dataobject);
    }

    self->dataobject=dataobject;
    if (dataobject != NULL) {
	dataobject_AddObserver(dataobject, self);
	dataobject_Reference(dataobject);
    }

    if (!self->name_explicitly_set)
	if (dataobject != NULL && 
	    dataobject_Get(dataobject, A_name, &A_atomlist, (long *) &newname))
	    self->name = atomlist_Copy(newname);
	else if (self->name == NULL)
	    self->name = atomlist_StringToAtomlist(class_GetTypeName(self));

    if (self->className == NULL)
	self->className = atomlist_StringToAtomlist(class_GetTypeName(self));

    if (dataobject != NULL && 
	 dataobject_Get(dataobject, A_context, &A_atomlist, (long *) &context))
    {
	atomlist_JoinToBeginning(self->name, context);
	atomlist_JoinToBeginning(self->className, context);
    }
}

struct view * view__GetApplicationLayer(struct view *self)
{
    return self;
}

void view__DeleteApplicationLayer(struct view *self, struct view *applicationLayer)
{
}


char * view__DescriptionObject(struct view *self, char *format, long rock)
{
#define	MaxObjName 128
    /* The default is to take the name of the view, and if it is appended by the string "view", replace "view" with format, otherwise append format. If we don't have any format, then use "describer" as the format */

    static char tmpString[MaxObjName];	    /* Name of describer object */
    char * viewName;		    /* Name of current view */
    short viewLen;		    /* Length of view name */
    short formatLen;		    /* Length of format description */
    short viewCopyAmount, formatCopyAmount; /* temps for building describer name */

    /* First see if we have a format name, if not, then we will just use
       "describer" */
    if (!format) format = "describer";
    formatLen = strlen(format);

    viewName = class_GetTypeName(self);
    viewLen = strlen(viewName);
    /* Should we use strncmp or explode the tests? Depends on when we expect to fail */
    if ( (viewLen >= 4) && (viewName[viewLen-4] == 'v') &&
	 (viewName[viewLen-3] == 'i') && (viewName[viewLen-2] == 'e') &&
	 (viewName[viewLen-1] == 'w')) {
	/* We have a cannonical "object||view" name, so replace "view"
	   by the format type */
	viewCopyAmount = min(viewLen-4,MaxObjName-1);
	 }
    else {
	viewCopyAmount = min(viewLen,MaxObjName-1);
    }

    /* Copy over view name (or as much as will fit) */
    strncpy(tmpString,viewName,viewCopyAmount);

    /* See how much of format name can fit */
    if ((viewCopyAmount + formatLen) > (MaxObjName - 1))
	    formatCopyAmount = (MaxObjName - 1) - viewCopyAmount;
    else formatCopyAmount = formatLen;

    /* Copy over format (or as  much as will fit) */
    strncpy(tmpString+viewCopyAmount,format,formatCopyAmount);

    /* Terminate the string */
    tmpString[viewCopyAmount+formatCopyAmount] = NULL;

    /* Note: we reuse the space, hope there are not multiple calls */
    return tmpString;
}

enum view_DescriberErrs view__Describe(struct view *self, char *format, FILE *file, long rock)
{
    struct describer * descObject;
    char * descObjectName;

    /* Get the name of the object to be used for format conversion */
    descObjectName = view_DescriptionObject(self,format,rock);

    /* Make sure we have the name of the description object */
    if (!descObjectName) return(view_NoDescribeString);

    /* Try to load the object */
    descObject = (struct describer *) class_NewObject(descObjectName);

    /* Make sure we got the object */
    if (!descObject) return(view_NoDescribeObject);

    /* Check to see if the class is correct */
    /* How is this done now adays? Do I have to walk up the classinfo tree myself */
    if (!class_IsTypeByName(descObjectName,"describer")) 
	return(view_WrongSubclassDescription);

    /* Everything seems to be in order, call the description procedure */
    return describer_Describe(descObject,self,format,file,rock);

}

void view__FullUpdate(struct view *self, enum view_UpdateType type, long left, long top, long width, long height)
{
}

void view__Update(struct view *self)
{
}

void view__Print(struct view *self, FILE *file, char *processor, char *finalFormat, boolean topLevel)
{
}

struct view * view__Hit(struct view *self, enum view_MouseAction action, long x, long y, long numberOfClicks)
{
    return self;
}

boolean view__Wheel(struct view *self, enum view_WheelDirection dir, long x, long y)
{
    return FALSE;
}

enum view_DSattributes view__DesiredSize(struct view *self, long width, long height, enum view_DSpass pass, long *dWidth, long *dHeight)
{
    *dWidth = width;
    *dHeight = (height > 2048) ? view_STARTHEIGHT :height;
    return view_HeightFlexible | view_WidthFlexible;
}

void view__PrintDevDoc(struct view *self, struct printdev *d, long pagew, long pageh)
{
    /* Prints nothing and never starts a page, so the print job sees
       that this view cannot print as a top-level document. */
}

void view__PrintDevRect(struct view *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
}

void *view__GetDevPrintInterface(struct view *self, char *type)
{
    return NULL;
}

void view__DesiredPrintSize(struct view *self, long w, long h, enum view_DSpass pass, long *dw, long *dh)
{
    /* Same strategy as for on-screen sizing, pixels read as points. */
    view_DesiredSize(self, w, h, pass, dw, dh);
}

void view__GetPrintOrigin(struct view *self, long w, long h, long *x, long *y)
{
    *x = 0;
    *y = 0;
}

struct view_printoptlist *view__PrintOptions(struct view *self)
{
    return &view_printopts;
}

/* Strings returned by this method are static and may be overwritten by
   the next call. */
long view__GetPrintOption(struct view *self, struct atom *popt)
{
    char *s;
    long value = 0;
    struct dataobject *dobj = view_GetDataObject(self);
    struct atom *type = A_printoption;
    boolean got = (dobj != NULL) && dataobject_Get(dobj, popt, &type, &value);

    if (popt == A_printer) {
	s = environ_Get("LPDEST");
	if (s == NULL || *s == '\0')
	    s = environ_Get("PRINTER");
	if (s == NULL || *s == '\0')
	    s = environ_GetProfile("printer");
	if (s == NULL)
	    s = "";
	return (long) s;
    }
    if (popt == A_psfile) {
	static char *stro = NULL;
	char *name;

	if (got)
	    return value;
	name = view_WantInformation(self, "filename");
	if (stro != NULL)
	    free(stro);
	if (name != NULL) {
	    stro = (char *) malloc(strlen(name) + 8);
	    if (stro != NULL)
		sprintf(stro, "%s.ps", name);
	}
	else {
	    stro = (char *) malloc(16);
	    if (stro != NULL)
		strcpy(stro, "output.ps");
	}
	return (long) stro;
    }
    if (popt == A_tofile)
	return got ? value : environ_GetProfileSwitch("PrintToPSFile", FALSE);
    if (popt == A_landscape)
	return got ? value : !environ_GetProfileSwitch("Portrait", TRUE);
    if (popt == A_scale)
	return got ? value : environ_GetProfileInt("PrintScale", 100);
    if (popt == A_papersize) {
	if (!got)
	    value = (long) environ_GetProfile("PaperSize");
	if (value == 0)
	    value = (long) "letter";
	return value;
    }
    return got ? value : 0;
}

/* Strings sent to this method are copied into storage. */
void view__SetPrintOption(struct view *self, struct view_printopt *vopt, long newval)
{
    struct dataobject *dobj;

    if (vopt->name == A_printer) {
	char *str = (char *) newval;

	if (str == NULL || *str == '\0')
	    environ_Delete("LPDEST");
	else
	    environ_Put("LPDEST", str);
	return;
    }
    dobj = view_GetDataObject(self);
    if (dobj == NULL)
	return;
    if (strcmp(atom_Name(vopt->type), "string") == 0 || strcmp(atom_Name(vopt->type), "file") == 0) {
	long oldval;
	char *str, *src = (char *) newval;
	struct atom *type = A_printoption;

	if (src == NULL)
	    src = "";
	str = (char *) malloc(strlen(src) + 1);
	if (str == NULL)
	    return;
	strcpy(str, src);
	if (dataobject_Get(dobj, vopt->name, &type, &oldval) && oldval != 0)
	    free((char *) oldval);
	dataobject_Put(dobj, vopt->name, A_printoption, (long) str);
    }
    else
	dataobject_Put(dobj, vopt->name, A_printoption, newval);
}

void view__GetOrigin(struct view *self, long width, long height, long *originX, long *originY)
{
    *originX = 0;
    *originY = 0;
}

void view__ReceiveInputFocus(struct view *self)
{
    if(self->parent!=NULL){
	view_PostMenus(self,NULL);
	view_PostKeyState(self,NULL);
    }
}

void view__LoseInputFocus(struct view *self)
{
}

void view__WantUpdate(struct view *self, struct view *requestor)
{
    if (self->parent != NULL)
	view_WantUpdate(self->parent, requestor);
}

void view__WantInputFocus(struct view *self, struct view *requestor)
{
   if (self->parent != NULL)
	view_WantInputFocus(self->parent, requestor);
}

void view__WantNewSize(struct view *self, struct view *requestor)
{
/* This function tree climbs one level only. */
    if (self == requestor && self->parent != NULL)
        view_WantNewSize(self->parent, requestor);
}

struct basicobject * view__WantHandler(struct view *self, char *handlerName)
{
    if (self->parent != NULL)
	return view_WantHandler(self->parent, handlerName);
    else
	return NULL;
}

char * view__WantInformation(struct view *self, char *key)
{
    if (self->parent != NULL)
	return view_WantInformation(self->parent, key);
    else
	return NULL;
}

void view__PostKeyState(struct view *self, struct keystate *keystate)
{
    if (self->parent != NULL)
	view_PostKeyState(self->parent, keystate);
}

void view__PostMenus(struct view *self, struct menulist *menulist)
{
    if (self->parent != NULL)
	view_PostMenus(self->parent, menulist);
}

void view__RetractCursor(struct view *self, struct cursor *cursor)
{
    if (self->parent != NULL)
	view_RetractCursor(self->parent, cursor);
}
void view__RetractViewCursors(struct view *self, struct view *requestor)
{
    if (self->parent != NULL)
	view_RetractViewCursors(self->parent, requestor);
}
void view__PostCursor(struct view *self, struct rectangle *rec, struct cursor *cursor)
{
    if (self->parent != NULL)
	view_PostCursor(self->parent, rec, cursor);
}

void view__PostDefaultHandler(struct view *self, char *handlerName, struct basicobject *handler)
{
    if (self->parent != NULL)
	view_PostDefaultHandler(self->parent, handlerName, handler);
}

static void view_SetDefaultColors(struct view *self, struct view *parent)
{
    char *foregroundColor, *backgroundColor;
    if (view_GetIM(self)) {
	graphic_GetDefaultColors(&foregroundColor, &backgroundColor);
	if (foregroundColor != NULL)
	    view_SetForegroundColor(self, foregroundColor, 0, 0, 0);
	if (backgroundColor != NULL)
	    view_SetBackgroundColor(self, backgroundColor, 0, 0, 0);
    }
}

void view__InsertViewRegion(struct view *self, struct view *parent, struct region *region)
{
    graphic_InsertGraphicRegion(self->drawable, parent->drawable, region);
    self->imPtr = parent->imPtr;
    self->parent = parent;
}

void view__InsertView(struct view *self, struct view *parent, struct rectangle *enclosingRectangle)
{
    graphic_InsertGraphic(self->drawable, parent->drawable, enclosingRectangle);
    self->imPtr = parent->imPtr;
    self->parent = parent;
}

void view__InsertViewSize(struct view *self, struct view *parent, long xOriginInParent, long yOriginInParent, long width, long height)
{
    graphic_InsertGraphicSize(self->drawable, parent->drawable, xOriginInParent, yOriginInParent, width, height);
    self->imPtr = parent->imPtr;
    self->parent = parent;
}

void view__InsertGraphic(self, parent, enclosingRectangle)
    struct view *self, *parent;
    struct rectangle *enclosingRectangle;
{
    view_InsertView(self,parent,enclosingRectangle);
}

char * view__GetInterface(struct view *self, char *type)
{
    return NULL;
}

void view__LinkTree(struct view *self, struct view *parent)
{

    if (parent != NULL) {
	if(self->drawable) {
	    view_InsertViewSize(self,parent, 0, 0, 0, 0);
	    if(view_GetIM(self)) {
		struct colormap **inherited = view_GetInheritedColormap(parent), **current;
		current = view_CurrentColormap(parent);
		if(inherited && current && *inherited != *current) {
		    if(!current || !*current)
			printf("Setting a NULL inherited colormap\n");
		    view_SetInheritedColormap(self, current);
		}
		else {
		   view_SetInheritedColormap(self, inherited);
		}
		view_SetDefaultColors(self, parent);
	    }
	}
    }
    else {
        self->imPtr = NULL;
	if(self->drawable) {
	    rectangle_SetRectSize(&self->drawable->localBounds, 0, 0, 0, 0);
	    view_ClearInheritedColormap(self);
	}
    }
}

void view__UnlinkTree(struct view *self)
{
    struct view *parent = self->parent;

    view_LinkTree(self, NULL);
    self->parent = NULL;
    if (parent != NULL)
        view_UnlinkNotification(parent, self);
}

void view__UnlinkNotification(struct view *self, struct view *unlinkedTree)
{

    if (self->parent != NULL)
        view_UnlinkNotification(self->parent, unlinkedTree);
}

boolean view__IsAncestor(struct view *self, struct view *possibleAncestor)
{
    while (self != NULL && self != possibleAncestor)
        self = self->parent;
    return self != NULL;
}

char * view__GetWindowManagerType(struct view *self)
{
    if ((self)->drawable) return graphic_GetWindowManagerType((self)->drawable);
    return "";
}

long view__GetDevice(struct view *self)
{
    if ((self)->drawable) return graphic_GetDevice((self)->drawable);
    return 0;
}

static void EnsureName(struct view *self)
{
  if (self->name == NULL)
    self->name = atomlist_StringToAtomlist(class_GetTypeName(self));
  if (self->className == NULL)
    self->className = atomlist_StringToAtomlist(class_GetTypeName(self));
}

void view__SetName(struct view *self, struct atomlist *name)
{
  self->name = atomlist_Copy(name);
  self->name_explicitly_set = TRUE;
}

struct atomlist * view__GetName(struct view *self)
{
  EnsureName(self);
  return self->name;
}

struct atomlist * view__GetClass(struct view *self)
{
  EnsureName(self);
  return self->className;
}

short view__GetParameter(struct view *self, struct atomlist *name, struct atom *type, long *data)
{
  struct atomlist * dup;
  short val;
  dup = atomlist_Copy(name);
  val = view_GetResource( self, name, dup, type, data );
  atomlist_Destroy(dup);
  return val;
}


short view__GetResource(struct view *self, struct atomlist *name, struct atomlist *class, struct atom *type, long *data)
{
  struct atoms * nameMark = atomlist_Mark( name );
  struct atoms * classMark = atomlist_Mark( class );
  short gotit = FALSE;

  EnsureName(self);

  if (self->parent != NULL)
    {
      atomlist_JoinToBeginning( name, self->name );
      atomlist_JoinToBeginning( class, self->className );
      gotit = view_GetResource(self->parent, name, class, type, data );
      atomlist_Cut( name, nameMark );
      atomlist_Cut( class, classMark );
    }
  return gotit;
}


void view__GetManyParameters(struct view *self, struct resourceList *resources, struct atomlist *name, struct atomlist *class)
{
  struct atoms * nameMark = NULL;
  struct atoms * classMark = NULL;
  struct atomlist * passname;
  struct atomlist * passclass;
  EnsureName(self);
  if (self->parent != NULL)
    {
      if (name == NULL)
	passname = self->name;
      else
	{
	  nameMark = atomlist_Mark(name);
	  atomlist_JoinToBeginning(name,self->name);
	  passname = name;
	}
      if (class == NULL)
	passclass = self->className;
      else
	{
	  classMark = atomlist_Mark(class);
	  atomlist_JoinToBeginning(class,self->className);
	  passclass = class;
	}
      view_GetManyParameters( self->parent, resources, passname, passclass );
      if (name != NULL)
	atomlist_Cut(name,nameMark);
      if (class != NULL)
	atomlist_Cut(class,classMark);
    }
}

void view__PostResource(struct view *self, struct atomlist *path, struct atom *type, void *data)
{
  struct atoms * pathMark = atomlist_Mark( path );
  EnsureName(self);
  if (self->parent != NULL)
    {
      atomlist_JoinToBeginning( path, self->name );
      view_PostResource( self->parent, path, type, (void *)data );
      atomlist_Cut( path, pathMark );
    }
}
void view__InitChildren(struct view *self)
{
    /*
      All parent views are responsible for overriding this method.
      This is a request to instantiate all one's children.
      i.e. insure that all child views 
      1. exist and
      2. are linked into the view tree.
 
      view_InitChild() should be called recursively on all children so 
	  this call filters down the view tree. 
    */
}
boolean view__CanView(struct view *self, char *TypeName)
{
    /* 
      Views should return TRUE or FALSE depending on whether they are
      capable of viewing dataobjects of the specified name.
      Currently returns TRUE by default for backward compatibility.
	  */
    return TRUE;
}

/* Stubs for selection code. */
void view__LoseSelectionOwnership(struct view *self)
{
    /* nothing needs done here */
}

long view__WriteSelection(struct view *self, FILE *out)
{
    /* if this is called on a view which doesn't override it there is an error.*/
    return -1;
}

void view__WantColormap(struct view *self, struct view *requestor, struct colormap *cmap)
{
    if(self->parent)
	view_WantColormap(self->parent, requestor, cmap);
}

void view__ReceiveColormap(struct view *self, struct colormap *cmap)
{
}

void view__LoseColormap(struct view *self, struct colormap *cmap)
{
}

