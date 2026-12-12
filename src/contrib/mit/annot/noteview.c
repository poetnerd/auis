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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/annot/RCS/noteview.c,v 1.7 1993/05/04 01:42:12 susan Exp $";
#endif


#include "class.h"
#include <string.h>
#include <fontdesc.ih>
#include "view.ih"
#include "textv.ih"
#include "note.ih"
#include "iconview.ih"
#include "noteview.eh"
#include "bind.ih"
#include "menulist.ih"
#include "keymap.ih"
#include "text.ih"
#include <txtvpse.h>
#include "proctbl.ih"
static void Close(struct noteview *v, long l);
static void closeall(struct view *v, long l);
static void insert(struct textview *tv, long l);
static void openall(struct view *v, long l);

#define ICONFONT "icon"
#define ICONSTYLE fontdesc_Plain
#define ICONPTS 12
#define ICONCHAR '4'
#define TITLEFONT "andysans"
#define TITLESTYLE fontdesc_Plain
#define TITLEPTS 12

struct menulist *noteviewMenus;
static struct keymap *noteviewKeyMap;


/****************************************************************/
/*		private functions				*/
/****************************************************************/

static void Close(struct noteview *v, long l)
{
    noteview_Close(v);
}
static void open(struct noteview *v, long l)
{
    noteview_Open(v);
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
    tv->currentViewreference = text_InsertObject(t, pos,"note", NULL);
    text_NotifyObservers(t,0);
}

static struct bind_Description noteviewBindings[]={
    {"noteview-close",NULL,0,"notes,close~2", 0,0,Close,"close the note"},
    {"noteview-closeall",NULL,0,"notes,close all~12", 0,0,closeall,"close all the notes"},
    {"noteview-openall",NULL,0,"notes,open all~11", 0,0,openall,"open all the notes"},
    NULL
};
void noteview__PostMenus(struct noteview *self, struct menulist *menulist)
{
    menulist_ClearChain(self->menus);
    menulist_ChainBeforeML(self->menus, menulist, menulist);
    super_PostMenus(self, self->menus);
}


/****************************************************************/
/*		class procedures				*/
/****************************************************************/

boolean noteview__InitializeClass(struct classheader *classID)
{
    struct classinfo *textviewtype = class_Load("textview");
    struct classinfo *viewtype = class_Load("view");

    noteviewMenus = menulist_New();
    noteviewKeyMap =  keymap_New();
    bind_BindList(noteviewBindings, noteviewKeyMap , noteviewMenus, &noteview_classinfo);
    proctable_DefineProc("noteview-insertnote",(procedure)insert,textviewtype,NULL,"Insert Note Object");
    proctable_DefineProc("noteview-openallnotes",(procedure)openall,viewtype,NULL,"open Note Views");
    proctable_DefineProc("noteview-closeallnotes",(procedure)closeall,viewtype,NULL,"close Note Views");
    return TRUE;
}


boolean noteview__InitializeObject(struct classheader *classID, struct noteview *self)
{

    self->menus = menulist_DuplicateML(noteviewMenus, self);
    noteview_SetIconFont(self,ICONFONT,ICONSTYLE,ICONPTS); 
    noteview_SetIconChar(self,ICONCHAR);
    noteview_SetTitleFont(self,TITLEFONT,TITLESTYLE,TITLEPTS);


    return TRUE;
}

/****************************************************************/
/*		instance methods				*/
/****************************************************************/

void noteview__Print(struct noteview *self, FILE *file, char *processor, char *finalformat, boolean toplevel)
{
    short doit;
    if (self->header.iconview.child == (struct view *)0)
	return;

    doit = 0;

    if (!toplevel
	 && strcmp(processor,"troff") == 0) {
	fputs("\\**\n.FS\n",file);
	doit = 1;
    }
    view_Print(self->header.iconview.bottomview,file,
		processor,finalformat,toplevel);
    if (doit)
	fputs(".FE\n",file);
}


/* The text printer's interface: the note is a footnote (or an endnote),
   titled with the note's title. A note whose child is not text gets a
   one-line stand-in for its text; a note with no child is an anchor that
   prints nothing and takes no mark, as in the troff path. The data
   returned is copied by the printer at once, but the strings it points
   to must outlive it, so they come from the note itself or are
   literals. */
void *noteview__GetDevPrintInterface(struct noteview *self, char *type)
{
    static struct textview_insetdata data;
    struct note *nt;
    struct dataobject *child;

    if (type == NULL || strcmp(type, "text") != 0)
	return NULL;
    memset(&data, 0, sizeof(data));
    nt = (struct note *) noteview_GetDataObject(self);
    child = (nt == NULL) ? NULL : note_GetChild(nt);
    if (child == NULL) {
	data.type = textview_TextTag;
	return (void *) &data;
    }
    data.type = textview_Footnote;
    data.u.Footnote.title = note_GetTitle(nt);
    if (class_IsTypeByName(class_GetTypeName(child), "text"))
	data.u.Footnote.text = child;
    else
	data.u.Footnote.body = "[This note is not text and cannot be printed]";
    return (void *) &data;
}
