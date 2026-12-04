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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/text/RCS/bpv.c,v 1.7 1993/10/26 22:43:58 gk5g Exp $";
#endif

#include <andrewos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <class.h>
#include <view.ih>
#include <fontdesc.ih>
#include <observe.ih>
#include <message.ih>
#include <proctbl.ih>
#include <menulist.ih>
#include <bp.ih>
#include <txtvpse.h>
#include <bpv.eh>

#define ML_pagenumset (1)

static struct menulist *EmbeddedMenus;
static struct fontdesc *ClassFontDesc;

static void RepostMenus(struct bpv *self, boolean force);

static void SetPageNumProc(struct bpv *self, long val)
{
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);
    char msgbuf[256], buffer[64], buffer2[32], *end;

    if (dobj == NULL)
	return;
    if (dobj->haspagenum)
	snprintf(buffer2, sizeof(buffer2), "%ld", dobj->pagenum);
    else
	buffer2[0] = '\0';
    if (message_AskForString(self, 40, "Enter the number of the next page after this break:  ", buffer2, buffer, 30) < 0
	|| buffer[0] == '\0') {
	message_DisplayString(self, 10, "Cancelled.");
	return;
    }
    val = strtol(buffer, &end, 10);
    if (end == buffer || *end != '\0') {
	message_DisplayString(self, 10, "That is not a whole number; the page number was not changed.");
	return;
    }
    bp_SetPageNum(dobj, val);
    bp_NotifyObservers(dobj, bp_DATACHANGED);
    snprintf(msgbuf, sizeof(msgbuf), "The next page after this break will be numbered %ld.", val);
    message_DisplayString(self, 10, msgbuf);
    RepostMenus(self, FALSE);
}

static void ClearPageNumProc(struct bpv *self, long val)
{
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);

    if (dobj == NULL)
	return;
    bp_ClearPageNum(dobj);
    bp_NotifyObservers(dobj, bp_DATACHANGED);
    message_DisplayString(self, 10, "This break will no longer affect the numbering sequence.");
    RepostMenus(self, FALSE);
}

boolean bpv__InitializeClass(struct classheader *classID)
{
    struct proctable_Entry *proc;

    ClassFontDesc = fontdesc_Create("andysans", fontdesc_Bold, 12);
    EmbeddedMenus = menulist_New();
    proc = proctable_DefineProc("bpv-pagenum-set", (procedure) SetPageNumProc, &bpv_classinfo, NULL, "Set the new page number after this page break.");
    menulist_AddToML(EmbeddedMenus, "Pagebreak~5,Set Page Number~10", proc, 0, 0);
    proc = proctable_DefineProc("bpv-pagenum-clear", (procedure) ClearPageNumProc, &bpv_classinfo, NULL, "Clear the new page number after this page break.");
    menulist_AddToML(EmbeddedMenus, "Pagebreak~5,Clear Page Number~11", proc, 0, ML_pagenumset);
    return TRUE;
}

boolean bpv__InitializeObject(struct classheader *classID, struct bpv *self)
{
    self->HasInputFocus = FALSE;
    self->NowBig = FALSE;
    self->Menus = menulist_DuplicateML(EmbeddedMenus, self);
    return TRUE;
}

/* the inset is taller while it shows a page number */
static void SizeForData(struct bpv *self, struct bp *bpob)
{
    if (bpob != NULL && bpob->haspagenum && !self->NowBig) {
	self->NowBig = TRUE;
	bpv_WantNewSize(self, self);
    }
    else if (bpob != NULL && !bpob->haspagenum && self->NowBig) {
	self->NowBig = FALSE;
	bpv_WantNewSize(self, self);
    }
}

void bpv__SetDataObject(struct bpv *self, struct dataobject *dobj)
{
    super_SetDataObject(self, dobj);
    SizeForData(self, (struct bp *) dobj);
}

enum view_DSattributes bpv__DesiredSize(struct bpv *self, long width, long height, enum view_DSpass pass, long *desiredwidth, long *desiredheight)
{
    *desiredwidth = width;
    *desiredheight = self->NowBig ? 28 : 6;
    return(view_HeightFlexible | view_WidthFlexible);
}

void bpv__Update(struct bpv *self)
{
    bpv_FullUpdate(self, view_FullRedraw, 0, 0, 0, 0);
}

void bpv__FullUpdate(struct bpv *self, enum view_UpdateType type, long left, long top, long width, long height)
{
    struct rectangle enclosingRect;
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);
    int graylevel = self->HasInputFocus ? 8 : 4;

    enclosingRect.top = 0;
    enclosingRect.left = 0;
    enclosingRect.width = bpv_GetLogicalWidth(self) - 1;
    enclosingRect.height = bpv_GetLogicalHeight(self) - 1;
    bpv_SetTransferMode(self, graphic_WHITE);
    bpv_EraseRect(self, &enclosingRect);
    bpv_SetTransferMode(self, graphic_COPY);
    bpv_FillRect(self, &enclosingRect, bpv_GrayPattern(self, graylevel, 16));

    if (dobj != NULL && dobj->haspagenum) {
	long wid, hgt;
	char buf[64];

	snprintf(buf, sizeof(buf), "Next page number: %ld", dobj->pagenum);
	fontdesc_StringSize(ClassFontDesc, bpv_GetDrawable(self), buf, &wid, &hgt);
	enclosingRect.left = 30;
	enclosingRect.top = 4;
	enclosingRect.width = wid + 4;
	enclosingRect.height = 19;
	bpv_EraseRect(self, &enclosingRect);
	bpv_SetFont(self, ClassFontDesc);
	bpv_MoveTo(self, 32, 5);
	bpv_DrawString(self, buf, graphic_ATLEFT | graphic_ATTOP);
    }
}

void bpv__ObservedChanged(struct bpv *self, struct observable *obs, long status)
{
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);

    if (status == observable_OBJECTDESTROYED)
	return;
    if (status == bp_DATACHANGED && dobj != NULL) {
	boolean want = (dobj->haspagenum != 0);

	if (want != (self->NowBig != 0))
	    SizeForData(self, dobj);
	else
	    bpv_WantUpdate(self, self);
    }
}

void bpv__ReceiveInputFocus(struct bpv *self)
{
    self->HasInputFocus = TRUE;
    bpv_PostKeyState(self, NULL);
    RepostMenus(self, TRUE);
    bpv_WantUpdate(self, self);
}

void bpv__LoseInputFocus(struct bpv *self)
{
    self->HasInputFocus = FALSE;
    bpv_WantUpdate(self, self);
}

/* assumes self has the input focus */
static void RepostMenus(struct bpv *self, boolean force)
{
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);
    long menumask = 0;

    if (dobj != NULL && dobj->haspagenum)
	menumask |= ML_pagenumset;
    if (menulist_SetMask(self->Menus, menumask) || force)
	bpv_PostMenus(self, NULL);
}

void bpv__PostMenus(struct bpv *self, struct menulist *ml)
{
    menulist_UnchainML(self->Menus, (void *) self);
    if (ml)
	menulist_ChainBeforeML(self->Menus, ml, (void *) self);
    super_PostMenus(self, self->Menus);
}

struct view *bpv__Hit(struct bpv *self, enum view_MouseAction action, long x, long y, long num_clicks)
{
    if (!self->HasInputFocus)
	bpv_WantInputFocus(self, self);
    return (struct view *) self;
}

void bpv__Print(struct bpv *self, FILE *f, char *process, char *final, boolean toplevel)
{
    fputs(".OC\n.bp\n", f);
}

void *bpv__GetDevPrintInterface(struct bpv *self, char *type)
{
    static struct textview_insetdata data;
    struct bp *dobj = (struct bp *) bpv_GetDataObject(self);

    if (strcmp(type, "text") != 0)
	return NULL;
    data.type = textview_NewPage;
    data.u.NewPage.view = self;
    data.u.NewPage.haspagenum = (dobj != NULL && dobj->haspagenum);
    data.u.NewPage.pagenum = dobj != NULL ? dobj->pagenum : 0;
    return (void *) &data;
}
