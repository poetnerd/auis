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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/fad/RCS/fadv.c,v 2.23 1994/01/30 05:52:43 rr2b Exp $";
#endif

#include <andrewos.h> /* sys/time.h sys/types.h */
#include <sys/stat.h>
#include <math.h>
#include <class.h>
#include <proctbl.ih>
#include <keymap.ih>
#include <keystate.ih>
#include <menulist.ih>
#include <graphic.ih>
#include <cursor.ih>
#include <message.ih>
#include <fontdesc.ih>
#include <environ.ih>
#include <bind.ih>
#include <view.ih>
#include <filetype.ih>
#include <im.ih>
#include <complete.ih>
#include <event.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>
#include <fadv.eh>
static int AddMenus(struct fadview *self, struct menulist *ml, struct proctable_Entry *menuProc);
static int BeginTroff(FILE *file, int yneed, struct fadview *self);
static int CurrentFrame(struct fadview *self);
static int DoAnimation(struct fadview *self);
static int EndTroff(int yneed);
static int KeyIn(struct fadview *self, long cr);
static int MySetCursor(struct fadview *self, struct fontdesc *f, int i);
static int MySetStandardCursor(struct fadview *self, short i);
static int PrintVec(struct fad *cp, struct vector *v);
static int ReadIcons(FILE *f, struct fadview *self);
static void UpdateCursor(struct fadview *self);
static int clearfad(struct fadview *self);
static int doan(struct aniinfo *anobj);
static int drawlist(struct fadview *self, struct fad *cpic);
static int fontinit(struct fad *cp);
static int getlist(struct fadview *self, struct fadpoint *ppt);
static void idraw(struct fadview *self, struct anivect *A);
static int labelfontsize(struct fadview *self);
static int labelfonttype(struct fadview *self);
static struct fontdesc * my_DefineFont(char *fname);
static int nameframe(struct fadview *self);
static int picset(struct fadview *self, int flag);
static int recalc(struct fadview *self);
static int seticon(struct fadview *self);
static int vecdraw(struct fadview *self, struct vector *v);
static int xx_DrawTo(long x, long y);
static int xx_MoveTo(long x, long y);

#define GetDelay(A) (event_MSECtoTU(20))
#define SetMode(A,B) (A->mode = (B))
#define GetMode(A) (A->mode)
#define IsMode(A,B) (A->mode & B)

#define SAMPLEFONT "/bin/samplefont" /* assume that this samplefont supports the -t mode needed by fad */
#define LINEMODE 0
#define BOXMODE 1
#define ICONMODE 2
#define GROUPMODE 4 /* Not Implemented */
#define LABELMODE 8
#define ANIMATEBUTTONMODE 16
#define WAITMODE 64

#define BOXMODEON
#define	NORESHAPE   /* Won't attempt to scale the drawing to the window */
#define MAXWIDTH 20000
#define MAXHEIGHT 20000
#define	STARTHEIGHT 256	/* initial default height */
#define FRTIME 30 	/* default minimum number of milliseconds between frames */
#define UPDATEICON -10010
#define OLD 1
#define NEW 0
#define PFUG 4
#define min(a,b) (a < b) ? a:b
#define BBUFSIZE 2048
#define ICONFLAG -10
#define ldraw(P,A) if(IsMode(A,BOXMODE))\
   {fadview_MoveTo(P,(long)A->x1,(long)A->y1);\
   fadview_DrawLineTo(P,(long)A->x2,(long)A->y1);\
   fadview_DrawLineTo(P,(long)A->x2,(long)A->y2);\
   fadview_DrawLineTo(P,(long)A->x1,(long)A->y2);\
   fadview_DrawLineTo(P,(long)A->x1,(long)A->y1);}\
   else {fadview_MoveTo(P,(long)A->x1,(long)A->y1);\
   fadview_DrawLineTo(P,(long)A->x2,(long)A->y2);} 

static void idraw(struct fadview *self, struct anivect *A);
struct aniinfo {
    struct fadview *self;
    struct anivect *anbuf,*eap;
    struct fad_frame *lf,*sf;
    int i;
};

#define fdraw(A) if (ISICONORLABEL(A->x2)) idraw(self,A); else ldraw(self,A)
#define ObjectOf(ll) ll->header.view.dataobject
#define findpic(ll) ((struct fad *)ObjectOf(ll))
#define TellUser(s) message_DisplayString(self,0,s)
#define BOXTEST(A) IsMode(A,BOXMODE)
static struct keymap *fadviewKeymap;
static struct menulist *fadviewMenulist;
static struct proctable_Entry *FadProc;
static int samplefont_failed ;



static int MySetCursor(struct fadview *self, struct fontdesc *f, int i)
{
    cursor_SetGlyph(self->cursor,f,i);
    if(!cursor_IsPosted(self->cursor)){
	struct rectangle tr;
	fadview_GetVisualBounds(self,&tr);
	fadview_PostCursor(self,&tr,self->cursor);
    }
}
static int MySetStandardCursor(struct fadview *self, short i)
{
    cursor_SetStandard(self->cursor,i);
    if(!cursor_IsPosted(self->cursor)){
	struct rectangle tr;
	fadview_GetVisualBounds(self,&tr);
	fadview_PostCursor(self,&tr,self->cursor);
    }
}
static int CurrentFrame(struct fadview *self)
{
    register int i;
    register struct fad_frame *fra;
    for(i = 1,fra = findpic(self)->bf;fra != NULL && fra != self->f ; fra = fra->f)
	i++;
    return i;
}
static struct fontdesc * my_DefineFont(char *fname)
{
    char familyname[256];
    long fontStyle;
    long  fontSize;
    fontdesc_ExplodeFontName(fname,familyname, sizeof(familyname), &fontStyle, &fontSize);
    return fontdesc_Create(familyname,  fontStyle, fontSize);
}
static void UpdateCursor(struct fadview *self)
{
    struct fad *cp;
    static struct fontdesc *i12font = NULL;
    cp = findpic(self);
    if(self->HasFocus) {
	if(IsMode(self,LABELMODE))
	    MySetCursor(self,cp->labelfont,'a');
	else if(IsMode(self,ICONMODE)){
	    if(cp->iconpointnow == NULL && fad_flipicons(cp) == 0){ MySetStandardCursor(self,Cursor_Arrow);
	    return;
	    }
	    MySetCursor(self,cp->currentfont,cp->currenticon);
	}
#ifdef ANIMATEBUTTONMODE
	else if(IsMode(self,ANIMATEBUTTONMODE)){
	    if(i12font == NULL) i12font = my_DefineFont("icon12");
	    MySetCursor(self,i12font,'L');
/*	    MySetStandardCursor(self,Cursor_Octagon); */
	}
#endif /* ANIMATEBUTTONMODE */
	else if(IsMode(self,BOXMODE))
	    MySetStandardCursor(self,Cursor_CrossHairs);
	else if(IsMode(self,WAITMODE))
	    MySetStandardCursor(self,Cursor_Wait);
	else MySetStandardCursor(self,Cursor_Arrow);
    }
    else MySetStandardCursor(self,Cursor_Arrow);
}

enum view_DSattributes fadview__DesiredSize(struct fadview *self, long width, long height, enum view_DSpass pass, long *desiredwidth, long *desiredheight)
{
    struct fad *cp;
    cp = findpic(self);
    if(pass ==  view_NoSet &&  cp!= NULL && cp->desw > 0 && cp->desh > 0){
	*desiredheight = min(height,cp->desh) ;
	*desiredwidth =  min(width,cp->desw); 
	return( view_WidthFlexible | view_HeightFlexible) ;
    }
    *desiredwidth = width;
    *desiredheight = (height > 2048) ? ((cp) ? cp->desh:STARTHEIGHT) :height;
    return(view_Fixed);
}

static int fontinit(struct fad *cp)
{
    while(cp->initializedfonts < cp->topinmp){
	cp->fontpt[cp->initializedfonts]  = my_DefineFont(cp->inmp[cp->initializedfonts]);
	(cp->initializedfonts)++;
    }
    if(cp->currentfont == NULL && cp->initializedfonts > 1) cp->currentfont = cp->fontpt[cp->initializedfonts - 1] ;
}
int HaltAnimation(struct fadview *self)
{
    if(self->nextevent){
	event_Cancel(self->nextevent);
	self->nextevent = NULL;
    }
    if(self->anobj){
	self->f = self->anobj->sf ;
	if(self->anobj->i != 0){
	    /* redraw the last frame */
	    self->Redraw = TRUE;
/*	    fadview_WantUpdate(self,self); */
	}
	else 	self->Redraw = FALSE;
	fadview_FlushGraphics(self);
	free(self->anobj->anbuf);
	free(self->anobj);
	self->FrameChanged = TRUE;
	self->anobj = NULL;
	fadview_WantUpdate(self,self);
    }
}
void fadview__Update(struct fadview *self)
{
    struct vector *vc;
    struct fad *cp;
    if(self->removed) return;
    fadview_SetTransferMode(self,graphic_INVERT);
    self->needUpdate = FALSE;
    if(self->anobj) { doan(self->anobj); return ;}
    if(self->DoAnimation){ if(!DoAnimation(self)) return; }
    cp = findpic(self);
    if(cp->labelfont == NULL) cp->labelfont = my_DefineFont(cp->labelfontname);
    if(cp->topinmp != cp->initializedfonts) fontinit(cp);
    if(self->Redraw){
	clearfad(self);
	for(vc = self->f->v; vc != NULL ; vc = vc->v)
	    vecdraw(self,vc);
    }
    else{
	if(self->FocusChanged)	    
	    fadview_DrawRectSize(self,0,0, fadview_GetLogicalWidth(self) -1, fadview_GetLogicalHeight(self)-1);
	self->Redraw = TRUE;
    }	
    self->FocusChanged = FALSE;
    UpdateCursor(self);
    if(self->FrameChanged){
	if(self->mode != WAITMODE) nameframe(self);
	self->FrameChanged = FALSE;
    }
    if(self->mode == WAITMODE) 
	message_DisplayString(self,0,"PICK DESIRED ICONS AND QUIT SAMPLEFONT");

    fadview_FlushGraphics(self);
}
void fadview__FullUpdate(struct fadview *self, enum view_UpdateType type, long left, long top, long width, long height)
{
    if(type == view_MoveNoRedraw){
	UpdateCursor(self);
	return;
    } 
    if(type == view_Remove){
	self->removed = TRUE;
	return;
    }
    self->removed = FALSE;
    self->Redraw = TRUE;
    self->FrameChanged = TRUE;
    recalc(self);
    if(self->anobj) {
	/* reset the ongoing animation */
	HaltAnimation(self);
	self->DoAnimation = TRUE;
    }
    fadview_Update(self);
}
void fadview__aniframe(struct fadview *self, int framecount, int startat, int gofor, int mtm)
{
    self->framecount = framecount;
    self->startat = startat;
    self->gofor = gofor;
    self->mtm = mtm * 1000;
    self->DoAnimation = TRUE;
    fadview_WantUpdate(self,self);
}
static int dodoan(struct fadview *self);
int queup(struct fadview *self)
{
	struct fad *cp = findpic(self);
	/* frtime=0 meant "as fast as possible" when X11 round-trips provided
	 * natural pacing on period hardware; enforce a visible minimum now. */
	short frtime = cp->frtime > 0 ? cp->frtime : 30;
	self->nextevent = im_EnqueueEvent(dodoan,self,event_MSECtoTU(frtime));
}

static int dodoan(struct fadview *self)
{
    self->nextevent = NULL;
    if(self->anobj){
	if(! self->updatedue){
	    queup(self);
	    fadview_WantUpdate(self,self);
	}
	self->updatedue = TRUE;
    }
}

static int DoAnimation(struct fadview *self)
{

    struct fad *cp;
    struct fad_frame *lf,*sf;
    struct vector *vc;
    int i;
    float fc;
    struct aniinfo *anobj;
    register struct anivect *ap;
    register struct vector *vp,*nvp;
    struct anivect *anbuf,*endanbuf;

    anobj = (struct aniinfo *) malloc(sizeof(struct aniinfo));
    self->DoAnimation = FALSE;
    cp = findpic(self);
    lf = cp->bf;
    if(self->startat != 0) self->startat--;
    for(i = 0 ; i < self->startat && lf != NULL ; i++)
	lf = lf->f;
    sf = lf;
    fc = (float) self->framecount;
    if(lf == NULL || lf->f == NULL){
	if(self->startat == 0) TellUser("at Last Frame");
	else TellUser("Not that many frames");
	return FALSE;
    }
    anbuf = (struct anivect *) malloc(sizeof(struct anivect) * self->anbufsize);
    if(anbuf == NULL) {
	TellUser("Insufficient Memory To Animate");
	return FALSE;
    }
    endanbuf = anbuf + self->anbufsize -1;
    ap = anbuf;
    mloop:	for(vp = lf->v,nvp = lf->f->v;vp != NULL && nvp != NULL;
    vp = vp->v,nvp = nvp->v){
	if((nvp->p1->x == vp->p1->x) && (nvp->p1->y ==vp->p1->y ) && 
	   (nvp->p2->x ==  vp->p2->x) && (nvp->p2->y == vp->p2->y)) {
	    vp->stat = 'C';
	    continue;
	}
	if((ISICONORLABEL(nvp->p2->x) != ISICONORLABEL(vp->p2->x))){
	    /* don't animate icons or labels that turn into 
			     lines or boxes (or visa-versa) */
	     vp->stat = 'D';
	     continue;
	}
	vp->stat = 'N';
	ap->x1 = (float) vp->p1->x;
	ap->y1 = (float) vp->p1->y;
	ap->x2 = (float) vp->p2->x;
	ap->y2 = (float) vp->p2->y;
	ap->dx1 = ((float) nvp->p1->x - ap->x1) / fc;
	ap->dy1 = ((float) nvp->p1->y - ap->y1) / fc;
	ap->dx2 = ((float) nvp->p2->x - ap->x2) / fc;
	ap->dy2 = ((float) nvp->p2->y - ap->y2) / fc;
	ap->label = vp->label;
	ap->mode = vp->mode;
	if(++ap >= endanbuf){
	    /* ran out of room, reset the size we need and restart */
	    self->anbufsize += 64;
	    free(anbuf);
	    self->DoAnimation = TRUE;
	    fadview_WantUpdate(self,self);
	    return FALSE;
	}
    }
    for(;vp != NULL; vp = vp->v) vp->stat = 'C';
    lf->av = ap;

    if(lf->f->f != NULL && --self->gofor ){
	lf = lf->f;
	goto mloop;
    }
    if(self->f != sf){
	clearfad(self);
	/* graphic_SetTransferMode(self,graphic_INVERT); */
	for(vc = sf->v; vc != NULL ; vc = vc->v)
	    vecdraw(self,vc);
    }
    lf = lf->f;
    anobj->self= self;
    anobj->anbuf = anbuf;
    anobj->eap = anbuf;
    anobj->i = 0;
    anobj->sf = sf;
    anobj->lf = lf;
    self->anobj = anobj;
    doan(anobj);
    queup(self);
    return FALSE;
 /*    */
}
int doan(struct aniinfo *anobj)
{
    struct fadview *self;
    struct fad_frame *lf,*sf;
    struct vector *vc,*vc1,*ov;
    int i;
    register struct anivect *ap,*eap;


    self= anobj->self;
    eap = anobj->eap;
    lf = anobj->lf;
    sf = anobj->sf;
    i = anobj->i;
    if(i == self->framecount){
	/* advance to next frame */
	i = 0;
	anobj->i = i;
	(self->startat)++;
	for( ap = eap  ;ap != sf->av; ap++)
	    fdraw(ap);
	ov = sf->v;	
	eap = sf->av;
	anobj->eap = eap;
	sf= sf->f;
	anobj->sf = sf;
	/* 	draw any new vectors for next frame */
	for(vc = sf->v,vc1 = ov; vc != NULL && vc1 != NULL; vc = vc->v,vc1 = vc1->v) {
	    if(vc1->stat != 'C') vecdraw(self,vc);	
	    if(vc1->stat == 'D') vecdraw(self,vc1);
	}
	/* 	clear any deleted vectors */
	for(;vc1!= NULL;vc1 = vc1->v)
	    vecdraw(self,vc1);
	for(;vc!= NULL;vc = vc->v)
	    vecdraw(self,vc);
    }
    else i++;
    if(sf == lf){
	/* done */
	HaltAnimation(self);
	return TRUE;
    }
    for( ap = eap  ;ap != sf->av; ap++){
	fdraw(ap);
	ap->x1 += ap->dx1;
	ap->y1 += ap->dy1;
	if(ISICONORLABEL(ap->x2)) {
	    idraw(self,ap);
	}
	else {
	    ap->x2 += ap->dx2;
	    ap->y2 += ap->dy2;
	    ldraw(self,ap);
	}
    }
/*    fprintf(stdout,"drawing %d - %d\n",lf,i); fflush(stdout); */
    if(self->FocusChanged){
	fadview_DrawRectSize(self,0,0, fadview_GetLogicalWidth(self) -1, fadview_GetLogicalHeight(self)-1);
	self->FocusChanged = FALSE;
    }
    fadview_FlushGraphics(self);
    anobj->lf = lf;
    anobj->i = i;
    self->updatedue = FALSE;
    if (self->nextevent == NULL)
	queup(self);

}
void fadview__nextframe(struct fadview *self, struct fad *cp)
{
    struct fad_frame *lf;
    char resp[64];
    lf = self->f->f;
    if(lf == NULL){
	if(cp->readonly) return;
	if(message_AskForString(self,0,"At end.Create blank frame?[n]",0,resp,63)== -1) 
	    return;
	if(!(*resp == 'y' || *resp == 'Y')) return ;
	lf = fad_newframe(cp);
	self->f->f = lf;
    }
    self->f = lf;
    self->FrameChanged = TRUE;
    fadview_WantUpdate(self,self);
}
void fadview__lastframe(struct fadview *self, struct fad *cp)
{
    struct fad_frame *lf;
    if(self->f == cp->bf){
	TellUser("At Base Frame");
	return;
    }
    for(lf=cp->bf;lf->f != self->f; lf = lf->f) ;
    self->f  = lf;
    self->FrameChanged = TRUE;
    fadview_WantUpdate(self,self);
}

static int recalc(struct fadview *self)
{
    struct fad_frame *frr;
    struct fadpoint *pp;
    struct fad *cp;
#ifndef NORESHAPE
    float xfac,yfac;
#endif /* NORESHAPE */
    /* 	int xmove,ymove; */
    int wd,ht;  
    cp = findpic(self);
    if(cp->w  == fadview_GetLogicalWidth(self)  &&  cp->h == fadview_GetLogicalHeight(self) &&
	cp->ox == 0 && cp->oy == 0)
	return(0);
    if(cp->w == 0 || cp->h == 0) {
	picset(self,0);
	return(1);
    }
#ifdef NORESHAPE
    if(cp->ox == 0 && cp->oy == 0){
	if(cp->fad_square) picset(self,0);
	return(2);
    }
#endif /* NORESHAPE */
    wd = cp->w;
    ht = cp->h;
    if(cp->fad_square){
	ht = min(ht,wd);
	wd = ht;
    }
#ifndef NORESHAPE
    xfac = (float) wd / (float) cp->w ;
    yfac = (float)ht / (float) cp->h ;
#endif /* NORESHAPE */
    for(frr = cp->bf; frr != NULL; frr = frr->f){
	for(pp = frr->p; pp != NULL; pp = pp->p){
	    if(ISICONORLABEL(pp->x)) continue;
#ifdef NORESHAPE
	    pp->x = pp->x - cp->ox/*  + xmove */;
	    pp->y = pp->y - cp->oy /* + ymove */;
#else /* NORESHAPE */
	    pp->x = (long)((float)(pp->x - cp->ox) * xfac) /* + xmove */;
	    pp->y = (long)((float)(pp->y - cp->oy) * yfac) /* + ymove */;
#endif /* NORESHAPE */
	}
    }
    picset(self,1);
    return(2);
}
static int picset(struct fadview *self, int flag)
{
    struct fad *pc = findpic(self);
    if(flag){
	pc->ox = 0 /* self->in.rect.left */;
	pc->oy = 0 /* self->in.rect.top */; 
    }
    if(pc->fad_square){
	pc->w = min(fadview_GetLogicalWidth(self),fadview_GetLogicalHeight(self));
	pc->h = pc->w;
    }
    else {
	pc->w  = fadview_GetLogicalWidth(self);
	pc->h  = fadview_GetLogicalHeight(self);
    }
}
static int clearfad(struct fadview *self)
{
    fadview_SetTransferMode(self,graphic_WHITE);
    fadview_EraseVisualRect(self);	
    fadview_SetTransferMode(self,graphic_INVERT);
    if(self->HasFocus){
	fadview_DrawRectSize(self,0,0,fadview_GetLogicalWidth(self)-1,fadview_GetLogicalHeight(self)-1);
    }
}

void fadview__FinalizeObject(struct classheader *classID, struct fadview *self)
{
    HaltAnimation(self);
    if(self->menulist) menulist_Destroy(self->menulist);

}

boolean fadview__InitializeObject(struct classheader *classID, struct fadview *self)
{
    self->keystate = keystate_Create(self, fadviewKeymap);
    self->menulist = NULL;
    self->cursor = cursor_Create(self);
    self->DoAnimation = FALSE;
    self->HasFocus = 0;
    self->removed = FALSE;
    self->Moving = 0;
    self->anbufsize = 128;
    self->Redraw = TRUE;    
    self->FrameChanged = TRUE;
    self->animationPending = FALSE;
    self->needUpdate = FALSE;
    self->FocusChanged = FALSE;
    self->mode = LINEMODE;
    self->anobj = NULL;
    self->nextevent = NULL;
    return TRUE;
}

static int AddMenus(struct fadview *self, struct menulist *ml, struct proctable_Entry *menuProc)
{
    int readonly = 0;
    if(self && findpic(self))
	readonly = findpic(self)->readonly;
    if(!readonly) {
	menulist_AddToML(ml,"File,Read Fad~50",menuProc,(void *)'R',0);
	menulist_AddToML(ml,"Icon~5,Next icon~10",menuProc,(void *)'f',0);
	menulist_AddToML(ml,"Icon~5,Previous icon~11",menuProc,(void *)'u',0);
	menulist_AddToML(ml,"Icon~5,Pick new icons~21",menuProc,(void *)'I',0);
	menulist_AddToML(ml,"Mode~2,Line~1",menuProc,(void *)'N',0);
	menulist_AddToML(ml,"Mode~2,Icon~2",menuProc,(void *)'E',0);
	menulist_AddToML(ml,"Mode~2,Label~3",menuProc,(void *)'L',0);
#ifdef BOXMODEON
	menulist_AddToML(ml,"Mode~2,Box~4",menuProc,(void *)'b',0);
#endif /* BOXMODEON */
#ifdef ANIMATEBUTTONMODE
	menulist_AddToML(ml,"Mode~2,Action Button~5",menuProc,(void *)'B',0);
#endif /* ANIMATEBUTTONMODE */
	menulist_AddToML(ml,"Misc~7,Delete last item~10",menuProc,(void *)'d',0);
	menulist_AddToML(ml,"Misc~7,Delete current frame~11",menuProc,(void *)'D',0);
	menulist_AddToML(ml,"Misc~7,Set Label Font~30",menuProc,(void *)'F',0);
	menulist_AddToML(ml,"Misc~7,Set # animation frames~31",menuProc,(void *)'#',0);
	menulist_AddToML(ml,"Misc~7,Set frame delay~32",menuProc,(void *)'t',0);
	menulist_AddToML(ml,"Fad~1,Repeat frame~30",menuProc,(void *)'r',0);
    }
    menulist_AddToML(ml,"Fad~1,Pick frame~22",menuProc,(void *)'p',0);
    menulist_AddToML(ml,"Fad~1,Next frame~20",menuProc,(void *)'n',0);
    menulist_AddToML(ml,"Fad~1,Previous frame~21",menuProc,(void *)'l',0);
    menulist_AddToML(ml,"Fad~1,Animate~5",menuProc,(void *)'a',0);
    menulist_AddToML(ml,"Fad~1,Animate portion~6",menuProc,(void *)'A',0);
    /* 	menulist_AddToML(ml,"Fad,Copy last frame",menuProc,(long) 'c'); */
}

void fadview__showfad(struct fadview *self, int i, struct fad *cp)
{
    register struct fad_frame *fra;
    for(fra = cp->bf;fra != NULL && i > 1 ; fra = fra->f)
	i--;
    if(fra != NULL){
	self->f = fra;
	fadview_WantUpdate(self,(struct view *)self);
    }
}

static int KeyIn(struct fadview *self, long cr)
{
    char frs[256],fff[256];
    int i,startas = 0,gofor = 0;
    struct fad_frame *fra;
    struct vector *vec,*nv;
    struct fadpoint *fp,*lp;
    struct fad *cp = findpic(self);
    if(self->anobj) {
	if(cr == 'a' || cr == 'p' || cr == 'P'){
	    HaltAnimation(self);
	    fadview_WantUpdate(self,self);
	}
	return;
    }
    if(self->mode == WAITMODE)  return;
    switch(cr){
	case 'L':
	    if(IsMode(self,LABELMODE)) 
		SetMode(self,LINEMODE);
	    else
		SetMode(self,LABELMODE);
	    UpdateCursor(self);
	    break;
	case 'F':
	    if(message_AskForString(self,0,"Label Font? ",cp->labelfontname,frs,256)== -1) break;
	    cp->labelfont = my_DefineFont(frs);
	    strcpy(cp->labelfontname,frs);
	    break;
	case 'n':
	    fadview_nextframe(self,cp);
	    break;
	case 'l':
	    fadview_lastframe(self,cp);
	    break;
	case 'a':
	case 'H':
	    fadview_aniframe(self,cp->Frames,0,0,cp->frtime);
	    break;
	case 'm':
	    fadview_aniframe(self,cp->Frames,0,0,0);
	    break;
	case 't':
	    sprintf(frs,"%d",cp->frtime);
	    sprintf(fff,"%d",cp->frtime);
	    if(message_AskForString(self,0," minimum number of milliseconds between frames> ",fff,frs,256) == -1) break;;
	    cp->frtime = atoi(frs);
	    if(cp->frtime > 1000) cp->frtime = 1000;
	    break;
	case 'A':
	    if(startas < 1) startas = 1;
	    sprintf(frs,"%d",startas);
	    sprintf(fff,"%d",startas);
	    if(message_AskForString(self,0,"Starting frame number ",fff,frs,256)== -1) break;
	    startas = atoi(frs);
	    sprintf(frs,"%d",gofor);
	    sprintf(fff,"%d",gofor);
	    if(message_AskForString(self,0,"number of frames ",fff,frs,256) == -1) break;
	    gofor = atoi(frs);
	    fadview_aniframe(self,cp->Frames,startas,gofor,cp->frtime);
	    break;
	case '#':
	    /* set speed */
	    sprintf(frs,"%d",cp->Frames);
	    sprintf(fff,"%d",cp->Frames);
	    if(message_AskForString(self,0,"# of animation frames> ",fff,frs,256)== -1) break;
	    if((i = atoi(frs)) > 0)
		cp->Frames = i;
	    break;
	case 'D':
	    /* delete frame */
	    if(cp->readonly) break;
	    fad_SetModified(cp);
	    fra = self->f;
	    if(self->f == cp->bf){
		if(self->f->f != NULL){
		    self->f = self->f->f;
		}
		else self->f = fad_newframe(cp);
		cp->bf = self->f;
		cp->deleated = fra;
		fad_freeframe(cp,fra);
		fadview_WantUpdate(self,(struct view *)self);
		fad_NotifyObservers(cp,CurrentFrame(self));
		break;
	    }
	    fadview_lastframe(self,cp);
	    if(self->f == NULL) break;
	    if(self->f->f != NULL)  	self->f->f  = self->f->f->f;
	    cp->deleated = fra;
	    fad_freeframe(cp,fra);
	    fad_NotifyObservers(cp,CurrentFrame(self));
	    break;
	case 'd':
	    if(cp->readonly) break;
	    fad_delvector(cp,self->f);
	    fad_SetModified(cp);
	    fad_NotifyObservers(cp,CurrentFrame(self));
	    fadview_WantUpdate(self,(struct view *)self);
	    break;
#ifdef SQUAREWORKS
	case 'T':
	    cp->fad_square = ! cp->fad_square;
	    break;
#endif /* SQUAREWORKS */
#ifdef NOEZ
	case 'S':
	    /* get file to save */

	    if(message_AskForString(self,0,"File to save",cp->fadname,frs,256) == -1 ||
	       *frs == '\0') break;
	    filetype_CanonicalizeFilename(cp->fadname, frs, sizeof(cp->fadname) - 1);
	case 's':
	    /* save file */
	    if(cp->readonly) break;
	    if(*(cp->fadname) == '\0' || (f = fopen(cp->fadname,"w")) == NULL) {
		sprintf(frs,"ERROR:Can't Write %s",cp->fadname);
		TellUser(frs);
		break;
	    }
	    fad_Write(cp,f,0L,0);
	    fclose(f);
	    break;
#endif /* NOEZ */
#ifdef BOXMODEON
	case 'b':
	    if(cp->readonly) break;
	    SetMode(self,BOXMODE);
	    UpdateCursor(self);
	    break;
#endif /* BOXMODEON */
	case 'R':
	    if(cp->readonly) break;
/*
	    if(message_AskForString(self,0,"File to read ",cp->fadname,frs,256) == -1 ||
	       *frs == '\0') break;
	    filetype_CanonicalizeFilename(cp->fadname, frs, sizeof(cp->fadname) - 1);
*/
	    if(completion_GetFilename(self,"File to read: ",NULL,frs,256,FALSE,TRUE) == -1)
		break;
	    strcpy(cp->fadname,frs);
	    fadview_fileread(self,cp->fadname);
	    break;
	case 'p':
	    for(i = 1,fra = cp->bf;fra != NULL && fra != self->f ; fra = fra->f)
		i++;
	    sprintf(frs,"%d",i);
	    sprintf(fff,"%d",i);
	    if(message_AskForString(self,0,"frame #",fff,frs,256) == -1) break;
	    if( (i = atoi(frs)) <= 0) break;
	    self->FrameChanged = TRUE;
	    fadview_showfad(self,i,cp);
	    break;
	case 'r':
	    if(cp->readonly) break;
	    fra = self->f->f;
	    if(fra == NULL){
		fra = fad_newframe(cp);
		self->f->f = fra;
	    }
	    else {
		self->f->f = fad_newframe(cp);
		self->f->f->f = fra;
	    }
	    for(vec  = self->f->v; vec != NULL; vec = vec->v){
		fp=fad_setpoint(cp,vec->p1->x,vec->p1->y,NEW,self->f->f);
		lp=fad_setpoint(cp,vec->p2->x,vec->p2->y,NEW,self->f->f);	
		nv = fad_setvector(cp,fp,lp,self->f->f);
		if(vec->label){
		    nv->label =malloc(strlen( vec->label) + 1);
		    strcpy(nv->label,vec->label);
		}
		nv->mode = vec->mode;
	    }
	    fadview_nextframe(self,cp);
	    self->Redraw = FALSE;
	    break;
	case 'I':
	    if(cp->readonly) break;
	    SetMode(self,ICONMODE);
	    if( !seticon(self)){
		if(self->mode != WAITMODE) SetMode(self,LINEMODE);
		break;
	    }
	    UpdateCursor(self);
	    break;
	case 'f': /* flip to next icon */
	    if(cp->readonly || cp->currentfont == 0) break;
	    if(fad_flipicons(cp) == 0) break;
	    self->mode = ICONMODE;
	    UpdateCursor(self);
	    break;
	case 'u': /* flip to last icon */
	    if(cp->readonly || cp->currentfont == 0) break;
	    if(fad_unflipicons(cp) == 0) break;
	    self->mode = ICONMODE;
	    UpdateCursor(self);
	    break;
	case 'E':	/* Toggle icon mode */
	    if(cp->readonly) break;
	    self->mode = ICONMODE;
	    if(cp->currentfont == 0 && !seticon(self)) {
		if(self->mode != WAITMODE) self->mode = LINEMODE;
		break;
	    }
	    UpdateCursor(self);
	    break;
	case 'P':
	    self->DoAnimation = TRUE;
	    (self->startat)++;
	    fadview_WantUpdate(self,self);
	    break;
	case 'N':
	    self->mode = LINEMODE;
	    UpdateCursor(self);
	    break;
#ifdef ANIMATEBUTTONMODE
	case 'B':   /* toggle animate mode */
	    self->mode = ANIMATEBUTTONMODE;
	    UpdateCursor(self);
	    break;
#endif /* ANIMATEBUTTONMODE */
#ifdef GROUPMODEWORKS
	case 'g':   /* toggle group mode */
	    self->mode = GROUPMODE;
	    UpdateCursor(self);
	    break;
#endif /* GROUPMODEWORKS */
	default:
	    break;
    }
    return/* ((struct view *)self) */;
}
void fadview__ReceiveInputFocus(struct fadview *self)
{
    self->HasFocus = 1;
    self->FocusChanged = TRUE;
    self->Redraw = FALSE;
    fadview_WantUpdate(self,(struct view *)self);
    self->keystate->next = NULL;
    fadview_PostKeyState(self, self->keystate);
    fadview_PostMenus(self,self->menulist);
}
void fadview__LoseInputFocus(struct fadview *self)
{
    self->HasFocus = 0;
    self->FocusChanged = TRUE;
    self->Redraw = FALSE;
    fadview_WantUpdate(self,(struct view *)self);
}

static int nameframe(struct fadview *self)
{
    char frs[32];
    sprintf(frs,"at frame #%d",CurrentFrame(self));
    TellUser(frs);
}
int QueueAnimation(struct fadview *self, enum view_MouseAction action, long mousex, long mousey)
{
    struct fadpoint *pt;
    struct vector *vc;
    struct fad *cp = findpic(self);
    if(self->anobj) return(FALSE);
    if(action == view_LeftDown){
	if((pt = fad_setpoint(cp,mousex,mousey,OLD,self->f)) != NULL){
	    for(vc = self->f->v; vc != NULL ; vc = vc->v){
		if(vc->p1 == pt && vc->mode == ANIMATEMODE){
		    self->animationPending = TRUE;
		    return TRUE;
		}
	    }
	}
    }
    else if(self->animationPending ) {
	if(action == view_LeftUp) {
	    self->animationPending = FALSE;
	    fadview_aniframe(self,cp->Frames,0,0,cp->frtime);
	}
	return TRUE;
    }
    return FALSE;
}

	   

struct fadview * fadview__Hit(struct fadview *self, enum view_MouseAction action, long mousex, long mousey, long numberOfClicks)
{
    static struct fadpoint ptmp;
    struct vector *cv;
    struct fad_frame *Cframe;
    struct fad *cpic = findpic(self);
    Cframe = self->f;
    if(QueueAnimation(self,action,mousex,mousey)) return self;
    if(!(self->HasFocus)){
	fadview_WantInputFocus(self,(struct view *)self);
	cpic->fp = NULL;
	return( self);
    }
    if(self->anobj) return(self);
    if(cpic->readonly) {
	if(action == view_LeftUp || action == view_RightUp)	
	    fadview_aniframe(self,cpic->Frames,0,0,cpic->frtime);
	return self;
    }
    if(self->mode == WAITMODE) return self;
    fadview_SetTransferMode(self,graphic_INVERT);
    switch (action) {
	case view_LeftDown:
	    if(cpic->fp != NULL){
		cpic->fp = NULL;
		cpic->pltnum = 0;
	    }
	    else {
		cpic->fp=fad_setpoint(cpic,mousex,mousey,NEW,Cframe);
		cpic->pltnum = 0;
		cpic->lp = NULL;
		/* graphic_SetTransferMode(self,graphic_INVERT); */
	    }
	    break;
	case view_LeftUp:
	    if(cpic->fp == NULL){
		break;
	    }
	    if(cpic->lp) drawlist(self,cpic);
	    cpic->pltnum = 0;
	    if(IsMode(self , LABELMODE)){
		char frs[256];
		int szz;
		if(message_AskForString(self,0,"Label String? ","",frs,256)== -1) break;
		if((szz = strlen(frs)) == 0 ) break;
		cpic->lp = fad_setpoint(cpic,(long)LABELFLAG,(long)LABELFLAG,NEW,Cframe);
		cv = fad_setvector(cpic,cpic->fp,cpic->lp,Cframe);
		cv->label = malloc(szz + 1);
		strcpy(cv->label,frs);
	    }
	    else if(BOXTEST(self)){
		cpic->lp = fad_setpoint(cpic,mousex,mousey,NEW,Cframe);
		cv = fad_setvector(cpic,cpic->fp,cpic->lp,Cframe);   
		cv->mode = BOXMODE;
	    }
#ifdef ANIMATEBUTTONMODE
	    else if(IsMode(self , ANIMATEBUTTONMODE)){
		cpic->lp = fad_setpoint(cpic,(long)fad_iconnum(cpic,"icon12"),(long)'L',NEW,Cframe);
		cv = fad_setvector(cpic,cpic->fp,cpic->lp,Cframe);
		cv->mode = ANIMATEMODE;
	    }
#endif /* ANIMATEBUTTONMODE */
	    else if(IsMode(self , ICONMODE)){
		cpic->lp = fad_setpoint(cpic,(long)cpic->currentfontindex,(long)(unsigned char)cpic->currenticon,NEW,Cframe);
		cv = fad_setvector(cpic,cpic->fp,cpic->lp,Cframe);
	    }
	    else {
		cpic->lp = fad_setpoint(cpic,mousex,mousey,NEW,Cframe);
		cv = fad_setvector(cpic,cpic->fp,cpic->lp,Cframe);
	    }
	    vecdraw(self,cv);
	    cpic->fp = NULL;
	    cpic->lp = NULL;
	    fad_SetModified(cpic);
	    self->Redraw = FALSE;
	    fad_NotifyObservers(cpic,CurrentFrame(self));
	    break;
	 case view_RightDown:
	     if(cpic->fp != NULL) cpic->fp = NULL;
	      else if((cpic->fp =fad_setpoint(cpic,mousex,mousey,OLD,Cframe)) == NULL){
		  MySetStandardCursor(self,Cursor_Cross );
		  cpic->pltnum = -1;
	      }
	      else {
		  getlist(self,cpic->fp);
		  cpic->lp = cpic->fp;
		  /* graphic_SetTransferMode(self,graphic_INVERT); */
	      }
	     break;
	 case  view_RightUp:
	     if(cpic->fp == NULL){
		 UpdateCursor(self);
		 break;
	     }
	     if(cpic->lp) drawlist(self,cpic);
	     else cpic->lp = &ptmp;
	     self->Redraw = FALSE;
	     if(mousex < 0) {
		 mousex = 0;
	     }
	     if(mousey < 0) {
		 mousey = 0;
	     }
	     cpic->lp->x = mousex;
	     cpic->lp->y = mousey;
	     drawlist(self,cpic);
	     cpic->pltnum = 0;
	     cpic->fp->x = mousex;
	     cpic->fp->y = mousey;
/*	     fadview_WantUpdate(self,(struct view *)self); */
	     cpic->fp = NULL;
	     cpic->lp = NULL;
	     fad_SetModified(cpic);
	     fad_NotifyObservers(cpic,CurrentFrame(self));
	     break;
	 case view_LeftMovement:
	     if(IsMode(self , ICONMODE) && !BOXTEST(self)) break;
	 case view_RightMovement:
	     if(cpic->pltnum == -1 || cpic->fp == NULL) break;
	     if(mousex < 0 || mousey < 0) break;
	     if(cpic->lp) drawlist(self,cpic);
	     else cpic->lp = &ptmp;
	     cpic->lp->x = mousex;
	     cpic->lp->y = mousey;
	     drawlist(self,cpic);
	     break;
	 default :
	     break;
    }
    return(self);
}
static int drawlist(struct fadview *self, struct fad *cpic)
{
    register int i;
    static struct vector tempvec;
    if(cpic->lp){
	tempvec.mode = self->mode;
	tempvec.p1 = cpic->fp;
	tempvec.p2 = cpic->lp;
	vecdraw(self,&tempvec);
	fadview_MoveTo(self,cpic->fp->x,cpic->fp->y);
	fadview_DrawLineTo(self,cpic->fp->x,cpic->fp->y);
    }
    for(i =cpic->pltnum; i--;){
	vecdraw(self,cpic->veclist[i]);
    }
}
static int getlist(struct fadview *self, struct fadpoint *ppt)
{
    register int i = 0;
    register struct vector *vc;
    struct fad *cpic = findpic(self);
    for(vc = self->f->v; vc != NULL ; vc = vc->v){
	if(vc->p1 == ppt || (vc->p2 == ppt))cpic->veclist[i++] = vc;
    }
    cpic->pltnum = i;
}

static int seticon(struct fadview *self)
{
    char frs[256];
    struct fad *cp = findpic(self);
    if(*(cp->cfname) == '\0') strcpy(cp->cfname,"icon12");
    if(message_AskForString(self,0,"Icon Font ",cp->cfname,frs,256) != -1) {
	strcpy(cp->cfname,frs);
	return(fadview_geticons(self,cp->cfname));
    }
}

static int ReadIcons(FILE *f, struct fadview *self)
{
    register int c;
    struct fad *cpic = findpic(self);
    while(( c = getc(f))!= EOF){
	if(c == NULL) break;
	fad_setpoint(cpic, (long)fad_iconnum(cpic,cpic->cfname), (long)(unsigned char)c, NEW,self->f);
	if (!FILE_HAS_IO(f)) break;
    }
    if(c == EOF){
	if(cpic->iconpointend == cpic->iconpoints)
	    /* No icons chosen */
	    self->mode = LINEMODE;
	else self->mode = ICONMODE;
	im_RemoveFileHandler(f);
	self->Redraw = FALSE;
	if(pclose(f) != 0){
	    samplefont_failed = 1;
	    if(fadview_geticons(self,cpic->cfname))
		self->mode = ICONMODE;
	}
	else fadview_WantUpdate(self,self);
    }
}
int fadview__geticons(struct fadview *self, char *s)
{
    char bb[512],samp[512],*cp,*andrewdir;
    FILE *ff;
    struct fad *cpic = findpic(self);
    andrewdir = environ_AndrewDir(NULL);
    sprintf(samp,"%s%s",andrewdir,SAMPLEFONT);
    if(samplefont_failed == 3){
	/* see if there is a samplefont program */
	struct stat st;
	samplefont_failed = 1;
	if((stat(samp,&st) == 0) && (st.st_mode & S_IEXEC)){
	    samplefont_failed = 0;
	}
    }
    if(!samplefont_failed){
	message_DisplayString(self,0,"PICK DESIRED ICONS AND QUIT SAMPLEFONT");
	sprintf(bb,"%s -t %s",samp,s);
	if((ff = popen(bb,"r")) != NULL){
	    self->mode = WAITMODE;
	    im_AddFileHandler (ff, ReadIcons, self, 6);
	    return(NULL);
	}
	samplefont_failed = TRUE;
    }
    message_DisplayString(self,0,"");
    if(message_AskForString(self,75,"Characters for icons ","",bb,256)== -1) return(0);
    for(cp = bb; *cp; cp++){
	fad_setpoint(cpic,(long)fad_iconnum(cpic,cpic->cfname),(long)(unsigned char)*cp,NEW,self->f);
    }
    return(fad_flipicons(cpic));
}


static void idraw(struct fadview *self, struct anivect *A)
{
    static char cc;
    struct fad *cp = findpic(self);
    fadview_MoveTo(self,(long)A->x1,(long)A->y1);
    if(A->label){
	fadview_SetFont(self,cp->labelfont);
	fadview_DrawString(self,A->label,0);
    }
    else {
	fadview_SetFont(self,cp->fontpt[-((int)(A->x2))]);
	cc = A->y2;
	fadview_DrawText(self,&cc,1,0);
    }
}	
static int vecdraw(struct fadview *self, struct vector *v)
{
    static char cc;
    register struct fad *cp = findpic(self);
    /* graphic_SetTransferMode(self,graphic_INVERT); */
    fadview_MoveTo(self,v->p1->x,v->p1->y);
    if(v->label){
	fadview_SetFont(self,cp->labelfont);
	fadview_DrawString(self,v->label,0);
    }
    else if(ISICON(v->p2->x)){
	fadview_SetFont(self,cp->fontpt[-(v->p2->x)]);
	cc = v->p2->y;
	fadview_DrawText(self,&cc,1,0);
    }
    else if(BOXTEST(v)){
	fadview_DrawLineTo(self,v->p2->x,v->p1->y);
	fadview_DrawLineTo(self,v->p2->x,v->p2->y);
	fadview_DrawLineTo(self,v->p1->x,v->p2->y);
	fadview_DrawLineTo(self,v->p1->x,v->p1->y);
    }
    else {
	fadview_DrawLineTo(self,v->p2->x,v->p2->y);
    }
}
void fadview__fileread(struct fadview *self, char *fnm)
{
    FILE *ff,*fopen();
    struct fad *cp = findpic(self);
    if((ff = fopen(fnm,"r")) != NULL) {
	fad_FinalizeObject(cp);
	fad_InitializeObject(cp);
	fad_Read(cp ,ff, 0L);
	fclose(ff);
	strcpy(cp->fadname,fnm);
    }
}
void fadview__Print(struct fadview *self, FILE *file, char *processor, char *finalFormat, boolean topLevel)
{
    struct fad *cp;
    register struct vector *vc;
    cp = findpic(self);
    BeginTroff(file, cp->desh,self);
    for(vc = self->f->v; vc != NULL ; vc = vc->v)
	PrintVec(cp,vc);
    EndTroff(cp->desh);
}

/* ---- printing through a printdev (no window needed) ----
   The current frame is drawn as vecdraw draws it on the screen, one point
   to a pixel from the top left of the box, in black on white: a line or
   box edge is a one point stroke through the pixel centres, a label is
   its string with the left end of its baseline at the vector's first
   point, in the label font mapped to the standard fonts, and an icon is
   its glyph bitmap, read from the icon font's PCF file, printed as an
   image the size the bitmap has on the screen.  The picture is scaled
   down, never up, when it reaches outside the box. */

#define PCF_METRICS 4
#define PCF_BITMAPS 8
#define PCF_ENCODINGS 32
#define PCF_COMPRESSED 0x100
#define MAXPCFFONTS 16

struct pcfglyph {
    short lsb, rsb, asc, desc;
};

struct pcffont {
    char name[64];
    int state;			/* 0 not tried, 1 loaded, 2 not available */
    unsigned char *data;
    long nglyphs;
    struct pcfglyph *g;
    unsigned char *bm;		/* the bitmap table */
    long bmfmt, bmsize, bmdata;
    unsigned char *enc;		/* the encoding table */
    long encfmt;
    long min2, max2, min1, max1, defch;
};

static struct pcffont pcffonts[MAXPCFFONTS];
static int npcffonts = 0;

static long PcfU32(unsigned char *p, boolean msb)
{
    if (msb)
	return(((long)p[0] << 24) | ((long)p[1] << 16) | ((long)p[2] << 8) | (long)p[3]);
    return(((long)p[3] << 24) | ((long)p[2] << 16) | ((long)p[1] << 8) | (long)p[0]);
}

static long PcfS16(unsigned char *p, boolean msb)
{
    long v = msb ? (((long)p[0] << 8) | (long)p[1]) : (((long)p[1] << 8) | (long)p[0]);

    if (v & 0x8000) v -= 0x10000;
    return(v);
}

static boolean PcfRead(struct pcffont *f, char *path)
{
    FILE *fp = fopen(path, "rb");
    long len, ntab, i, k, n, nbm = -1;
    unsigned char *p, *base, *q;

    if (fp == NULL) return(FALSE);
    fseek(fp, 0L, SEEK_END);
    len = ftell(fp);
    fseek(fp, 0L, SEEK_SET);
    if (len < 16 || len > 4000000L) {
	fclose(fp);
	return(FALSE);
    }
    f->data = (unsigned char *) malloc(len);
    if (f->data == NULL || (long) fread(f->data, 1, len, fp) != len) {
	fclose(fp);
	if (f->data != NULL) free(f->data);
	f->data = NULL;
	return(FALSE);
    }
    fclose(fp);
    if (memcmp(f->data, "\001fcp", 4) != 0) return(FALSE);
    ntab = PcfU32(f->data + 4, FALSE);
    if (ntab < 1 || ntab > 64 || 8 + 16 * ntab > len) return(FALSE);
    for (i = 0; i < ntab; i++) {
	long type, fmt, size, off;
	boolean msb;

	p = f->data + 8 + 16 * i;
	type = PcfU32(p, FALSE);
	fmt = PcfU32(p + 4, FALSE);
	size = PcfU32(p + 8, FALSE);
	off = PcfU32(p + 12, FALSE);
	if (off < 0 || size < 8 || off + size > len) continue;
	base = f->data + off;
	msb = (fmt & 4) != 0;
	if (type == PCF_METRICS) {
	    if (fmt & PCF_COMPRESSED) {
		n = PcfS16(base + 4, msb);
		if (n < 1 || 6 + 5 * n > size) continue;
	    }
	    else {
		n = PcfU32(base + 4, msb);
		if (n < 1 || 8 + 12 * n > size) continue;
	    }
	    f->g = (struct pcfglyph *) malloc(n * sizeof(struct pcfglyph));
	    if (f->g == NULL) return(FALSE);
	    for (k = 0; k < n; k++) {
		if (fmt & PCF_COMPRESSED) {
		    q = base + 6 + 5 * k;
		    f->g[k].lsb = q[0] - 128;
		    f->g[k].rsb = q[1] - 128;
		    f->g[k].asc = q[3] - 128;
		    f->g[k].desc = q[4] - 128;
		}
		else {
		    q = base + 8 + 12 * k;
		    f->g[k].lsb = (short) PcfS16(q, msb);
		    f->g[k].rsb = (short) PcfS16(q + 2, msb);
		    f->g[k].asc = (short) PcfS16(q + 6, msb);
		    f->g[k].desc = (short) PcfS16(q + 8, msb);
		}
	    }
	    f->nglyphs = n;
	}
	else if (type == PCF_BITMAPS) {
	    nbm = PcfU32(base + 4, msb);
	    if (nbm < 1 || 8 + 4 * nbm + 16 > size) {
		nbm = -1;
		continue;
	    }
	    f->bm = base;
	    f->bmfmt = fmt;
	    f->bmsize = size;
	    f->bmdata = 8 + 4 * nbm + 16;
	}
	else if (type == PCF_ENCODINGS) {
	    long cols, rows;

	    f->min2 = PcfS16(base + 4, msb);
	    f->max2 = PcfS16(base + 6, msb);
	    f->min1 = PcfS16(base + 8, msb);
	    f->max1 = PcfS16(base + 10, msb);
	    f->defch = PcfS16(base + 12, msb);
	    cols = f->max2 - f->min2 + 1;
	    rows = f->max1 - f->min1 + 1;
	    if (cols < 1 || rows < 1 || 14 + 2 * cols * rows > size) continue;
	    f->enc = base;
	    f->encfmt = fmt;
	}
    }
    return(f->g != NULL && f->bm != NULL && f->enc != NULL && nbm >= f->nglyphs);
}

/* The icon font a fad names, from the font directory the screen uses. */
static struct pcffont *PcfFor(char *name)
{
    struct pcffont *f;
    char *dir, path[1100], family[256];
    long style = 0, size = 0;
    int i, n;

    for (i = 0; i < npcffonts; i++)
	if (strcmp(pcffonts[i].name, name) == 0) return(pcffonts[i].state == 1 ? &pcffonts[i] : NULL);
    if (npcffonts >= MAXPCFFONTS || strlen(name) >= sizeof(f->name)) return(NULL);
    f = &pcffonts[npcffonts++];
    strcpy(f->name, name);
    f->state = 2;
    dir = environ_Get("ANDREWFONTDIR");
    if (dir == NULL || *dir == '\0') dir = environ_AndrewDir("/X11fonts/");
    if (dir == NULL) return(NULL);
    n = strlen(dir);
    sprintf(path, "%.900s%s%.100s.pcf", dir, (n > 0 && dir[n - 1] == '/') ? "" : "/", name);
    if (!PcfRead(f, path) && fontdesc_ExplodeFontName(name, family, sizeof(family), &style, &size)) {
	if (f->data != NULL) free(f->data);
	f->data = NULL;
	if (f->g != NULL) free(f->g);
	f->g = NULL;
	f->bm = NULL;
	f->enc = NULL;
	sprintf(path, "%.900s%s%.80s%ld.pcf", dir, (n > 0 && dir[n - 1] == '/') ? "" : "/", family, size);
	if (!PcfRead(f, path)) return(NULL);
    }
    else if (f->g == NULL || f->bm == NULL || f->enc == NULL) return(NULL);
    f->state = 1;
    return(f);
}

/* The glyph a character code selects, or -1. */
static long PcfGlyph(struct pcffont *f, int ch)
{
    boolean msb = (f->encfmt & 4) != 0;
    long c = ch & 0xFF, gi;
    int tries;

    for (tries = 0; tries < 2; tries++) {
	if (f->min1 <= 0 && f->max1 >= 0 && c >= f->min2 && c <= f->max2) {
	    gi = PcfS16(f->enc + 14 + 2 * ((0 - f->min1) * (f->max2 - f->min2 + 1) + (c - f->min2)), msb);
	    if (gi >= 0 && gi < f->nglyphs) return(gi);
	}
	c = f->defch & 0xFF;
    }
    return(-1);
}

/* The glyph as 8-bit gray, top row first, black where the bit is set;
   NULL for a glyph with no pixels. */
static unsigned char *PcfPixels(struct pcffont *f, long gi, long *w, long *h)
{
    boolean msb = (f->bmfmt & 4) != 0, msbit = (f->bmfmt & 8) != 0;
    long pad = 1L << (f->bmfmt & 3), su = 1L << ((f->bmfmt >> 4) & 3);
    long wd = f->g[gi].rsb - f->g[gi].lsb, ht = f->g[gi].asc + f->g[gi].desc;
    long rb, off, r, c, idx;
    unsigned char *src, *pix;

    if (wd <= 0 || ht <= 0 || wd > 256 || ht > 256) return(NULL);
    rb = ((wd + 8 * pad - 1) / (8 * pad)) * pad;
    off = PcfU32(f->bm + 8 + 4 * gi, msb);
    if (off < 0 || f->bmdata + off + rb * ht > f->bmsize) return(NULL);
    src = f->bm + f->bmdata + off;
    pix = (unsigned char *) malloc(wd * ht);
    if (pix == NULL) return(NULL);
    for (r = 0; r < ht; r++) {
	for (c = 0; c < wd; c++) {
	    int bit;

	    idx = r * rb + c / 8;
	    if (su > 1 && msb != msbit) {
		long unit = idx / su;

		idx = unit * su + (su - 1 - idx % su);
	    }
	    if (idx >= r * rb + rb) {
		pix[r * wd + c] = 255;
		continue;
	    }
	    bit = msbit ? (7 - c % 8) : (c % 8);
	    pix[r * wd + c] = ((src[idx] >> bit) & 1) ? 0 : 255;
	}
    }
    *w = wd;
    *h = ht;
    return(pix);
}

struct fadwalk {
    struct printdev *d;
    struct fad *cp;
    struct printfont *lpf;
    double lsize;
    double s, H;		/* scale, and the height of the box */
};

static struct printfont *FadLabelFont(struct fad *cp, double *size)
{
    char family[256];
    long style = 0, sz = 0, pfstyle = 0;

    strcpy(family, "andy");
    *size = 12.0;
    if (cp->labelfontname[0] != '\0' && fontdesc_ExplodeFontName(cp->labelfontname, family, sizeof(family), &style, &sz)) {
	if (sz > 0) *size = (double) sz;
	if (style & fontdesc_Bold) pfstyle |= printfont_BOLD;
	if (style & fontdesc_Italic) pfstyle |= printfont_ITALIC;
    }
    else strcpy(family, "andy");
    return(printfont_Lookup(family, pfstyle));
}

/* One vector, in the order vecdraw tests it: label, icon, box, line. */
static void FadDevVec(struct fadwalk *w, struct vector *v)
{
    struct fad *cp = w->cp;
    struct printdev *d = w->d;
    double s = w->s, H = w->H;
    long x1 = v->p1->x, y1 = v->p1->y, x2 = v->p2->x, y2 = v->p2->y;

    if (v->label) {
	long len = strlen(v->label);

	if (w->lpf == NULL) return;
	printdev_ShowText(d, (double) x1 * s, H - (double) y1 * s, v->label, len);
    }
    else if (ISICON(x2)) {
	long idx = -x2, gi, pw = 0, ph = 0;
	struct pcffont *f;
	unsigned char *pix;

	if (idx < 1 || idx >= cp->topinmp) return;
	f = PcfFor(cp->inmp[idx]);
	if (f == NULL) {
	    /* no font file for the icon font: a dashed box the size of its name's point size */
	    char family[256];
	    long style = 0, sz = 12;

	    if (!fontdesc_ExplodeFontName(cp->inmp[idx], family, sizeof(family), &style, &sz) || sz <= 0) sz = 12;
	    printdev_SetDash(d, 3.0, 2.0);
	    printdev_Rect(d, ((double) x1 + 0.5) * s, H - ((double) y1 + 0.5) * s, (double) (sz - 1) * s, (double) (sz - 1) * s);
	    printdev_Stroke(d);
	    printdev_SetDash(d, 0.0, 0.0);
	    return;
	}
	gi = PcfGlyph(f, (int) (y2 & 0xFF));
	if (gi < 0) return;
	pix = PcfPixels(f, gi, &pw, &ph);
	if (pix == NULL) return;
	printdev_Image(d, (double) (x1 + f->g[gi].lsb) * s, H - (double) (y1 + f->g[gi].desc) * s, (double) pw * s, (double) ph * s, pw, ph, 1, pix);
	free(pix);
    }
    else if (x2 == LABELFLAG) {
	return;			/* a label point with no label: nothing to draw */
    }
    else if (BOXTEST(v)) {
	printdev_MoveTo(d, ((double) x1 + 0.5) * s, H - ((double) y1 + 0.5) * s);
	printdev_LineTo(d, ((double) x2 + 0.5) * s, H - ((double) y1 + 0.5) * s);
	printdev_LineTo(d, ((double) x2 + 0.5) * s, H - ((double) y2 + 0.5) * s);
	printdev_LineTo(d, ((double) x1 + 0.5) * s, H - ((double) y2 + 0.5) * s);
	printdev_ClosePath(d);
	printdev_Stroke(d);
    }
    else {
	if (x1 == x2 && y1 == y2) {
	    /* a one pixel line is a point */
	    printdev_Rect(d, (double) x1 * s, H - ((double) y1 + 1.0) * s, s, s);
	    printdev_Fill(d);
	}
	else {
	    printdev_MoveTo(d, ((double) x1 + 0.5) * s, H - ((double) y1 + 0.5) * s);
	    printdev_LineTo(d, ((double) x2 + 0.5) * s, H - ((double) y2 + 0.5) * s);
	    printdev_Stroke(d);
	}
    }
}

void *fadview__GetDevPrintInterface(struct fadview *self, char *type)
{
    if (type != NULL && strcmp(type, "generic") == 0)
	return((void *) self);
    return(NULL);
}

/* The size the screen asks for: the picture's own width and height,
   cut to what is offered. */
void fadview__DesiredPrintSize(struct fadview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
    struct fad *cp = findpic(self);
    long pw = 20000, ph = STARTHEIGHT;

    if (cp != NULL) {
	if (cp->desw > 0) pw = cp->desw;
	if (cp->desh > 0) ph = cp->desh;
    }
    if (width > 0 && pw < MAXWIDTH && pw > width) {
	/* a frame of its own width wider than the column: the whole frame is scaled to the column */
	ph = (long) ceil((double) ph * (double) width / (double) pw - 1e-6);
	pw = width;
    }
    *dw = (width > 0 && width < pw) ? width : (width > 0 ? pw : (pw < 468 ? pw : 468));
    *dh = (height > 0 && height < ph) ? height : ph;
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}

void fadview__PrintDevRect(struct fadview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
    struct fad *cp = findpic(self);
    struct fadwalk w;
    struct vector *vc;
    double s = 1.0;

    if (cp == NULL || self->f == NULL || logw <= 0 || logh <= 0) return;
    /* The frame is the picture's own size, cut to the box: it is drawn at
       full size and clipped to the box, as on the screen, unless the box was
       made narrower than a frame of explicit width, which is scaled whole. */
    if (cp->desw > 0 && cp->desw < MAXWIDTH && (double) logw < (double) cp->desw)
	s = (double) logw / (double) cp->desw;
    w.cp = cp;
    w.lpf = FadLabelFont(cp, &w.lsize);
    w.H = (double) logh;
    w.d = d;
    w.s = s;
    printdev_Save(d);
    printdev_ClipRect(d, 0.0, 0.0, (double) logw, (double) logh);
    printdev_SetRGB(d, 0.0, 0.0, 0.0);
    printdev_SetLineWidth(d, s);
    if (w.lpf != NULL) printdev_SetFont(d, w.lpf, w.lsize * s);
    for (vc = self->f->v; vc != NULL; vc = vc->v)
	FadDevVec(&w, vc);
    printdev_Restore(d);
}

/* A document that is only this picture: one page, the picture at the top
   left of the margin box. */
void fadview__PrintDevDoc(struct fadview *self, struct printdev *d, long pagew, long pageh)
{
    long marginw = (pagew >= 288) ? 72 : 0;
    long marginh = (pageh >= 288) ? 72 : 0;
    long areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
    long w, h;

    if (areaw <= 0 || areah <= 0) return;
    fadview_DesiredPrintSize(self, areaw, areah, view_NoSet, &w, &h);
    if (!print_NewPage(print_UsualPageNumbering)) return;
    printdev_Save(d);
    printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
    printdev_Translate(d, (double) marginw, (double) marginh + (double) areah - (double) h);
    fadview_PrintDevRect(self, d, w, h, NULL);
    printdev_Restore(d);
}

static int labelfonttype(struct fadview *self)
{
    struct fad *cp;
    char *c;
    cp = findpic(self);
    c = cp->labelfontname;
    if(c == NULL || *c ==  '\0' || *c == '.') return('R');
    while(*c != '.' && *c != '\0') c++;
    c--;
    switch(*c){
	case 'i' : return('I');
	case 'b': return('B');
	default:
	    return('R');
    }
}
static int labelfontsize(struct fadview *self)
{
    struct fad *cp;
    char *c;
    cp = findpic(self);
    c = cp->labelfontname;
    if(c == NULL || *c ==  '\0' || *c == '.') return(10);
    while(*c != '.' && *c != '\0' ){
	if(*c >= '0' && *c <= '9') return(atoi(c));
	c++;
    }
    return(10);
}

/* 
  * Printing stuff.	
  */

#define ScreenXRes 80			/* screen units per inch */
#define ScreenYRes 80
/* typedef float FLOAT; */
static float fxmul, fymul;		/* fractional screen units to device units */
static float /* xmul,*/ ymul;		/* screen units to device units */
static int npoints = 0;			/* points since last reposition */
static float curx, cury;			/* current position in device units */
static long xorg=0, yorg=0;		/* offsets in fractional screen units */

#define FINISHLINE fprintf(printout,"\n.sp -1\n"), npoints=0;
#define STARTLINE  fprintf(printout,"\\h'%0.4fi'\\v'%0.4fi'",curx,cury);

static FILE *printout = NULL;
static int PrintVec(struct fad *cp, struct vector *v)
{
    if(v->label) {
	xx_MoveTo((v->p1->x - cp->ox )<<16,(v->p1->y - cp->oy) <<16);
	STARTLINE
	  fprintf(printout,"\\\n%s",v->label);
	FINISHLINE
    }
    else if(BOXTEST(v)){
	xx_MoveTo((v->p1->x - cp->ox )<<16,(v->p1->y - cp->oy) <<16);
	xx_DrawTo((v->p2->x- cp->ox )<<16,(v->p1->y- cp->oy)<<16);
	xx_DrawTo((v->p2->x- cp->ox )<<16,(v->p2->y- cp->oy)<<16);
	xx_DrawTo((v->p1->x- cp->ox )<<16,(v->p2->y- cp->oy)<<16);
	xx_DrawTo((v->p1->x- cp->ox )<<16,(v->p1->y- cp->oy)<<16);
    }
    else if(!ISICONORLABEL(v->p2->x)){
	xx_MoveTo((v->p1->x- cp->ox )<<16,(v->p1->y- cp->oy)<<16);
	xx_DrawTo((v->p2->x- cp->ox )<<16,(v->p2->y- cp->oy)<<16);
    }
}


static int xx_MoveTo(long x, long y)
{
    x -= xorg, y -= yorg;
    if (npoints) FINISHLINE;
    curx = x*fxmul;  cury = y*fymul;
}


static int xx_DrawTo(long x, long y)
{
    x -= xorg, y -= yorg;
    if (npoints==0) STARTLINE;
    fprintf(printout,"\\\n\\D'l %0.4fi %0.4fi'",
	     (x*fxmul)-curx, (y*fymul)-cury);
    if (++npoints>=10) FINISHLINE;
    curx = x*fxmul,  cury = y*fymul;
}
static int BeginTroff(FILE *file, int yneed, struct fadview *self)
{

    printout = file;
    /* dimensions */
    /*    xmul = (FLOAT) 1/ScreenXRes;  */
    ymul = (float) 1/ScreenYRes;
    fxmul = 1/(ScreenXRes*65536.0);
    fymul = 1/(ScreenYRes*65536.0);
    /* save old state */
    fprintf(printout,"\n.nr @f \\n(.f\n");		/* font */
    fprintf(printout,".nr @i \\n(.i\n");		/* indent */
    fprintf(printout,".nr @j \\n(.j\n");		/* justification mode */
    fprintf(printout,".nr @l \\n(.l\n");		/* line length */
    fprintf(printout,".nr @s \\n(.s\n");		/* point size */
    fprintf(printout,".nr @u \\n(.u\n");		/* 0=nofill, 1=fill */
    /* establish new state */
    fprintf(printout,".br\n.sp -1\n");
    fprintf(printout,".cs CW 22\n.fi\n.ad b\n");
    fprintf(printout,".ft %c\n",labelfonttype(self));
    fprintf(printout,".ps %d\n",labelfontsize(self));


    /* need */
    fprintf(printout,".ne %.4fi\n",yneed*ymul);

}

void fadview__ObservedChanged(struct fadview *self, struct observable *changed, long value)
{
    struct fad *cpic = findpic(self);
    if (value == observable_OBJECTDESTROYED)
	fadview_Destroy(self);
    else {
	if(value == fad_NEWFAD){
	    fadview_showfad(self,1,cpic);
	    if(self->header.view.parent)
		view_WantNewSize(self->header.view.parent,self); /* Yes, it really has to be called this way */
	}
	else if(self->f == cpic->deleated || value == CurrentFrame(self))
	    fadview_showfad(self,value,cpic);
    }
}
void fadview__SetDataObject(struct fadview *self, struct dataobject *dataObject)
{
    if (!class_IsTypeByName(class_GetTypeName(dataObject), "fad"))  {
	fprintf(stderr, "Incompatible dataobject associated with fadview\n");
	return;
    }

    super_SetDataObject(self, dataObject);
    self->f = ((struct fad *)dataObject)->f;
    AddMenus(self,fadviewMenulist,FadProc);
    self->menulist = menulist_DuplicateML(fadviewMenulist, self);
    }

static int EndTroff(int yneed)
{
    if (npoints) FINISHLINE;
    fprintf(printout,".sp %0.4fi\n",((yneed << 16 ) * fymul));

    /* restore old state */
    fprintf(printout,".ft \\n(@f\n");
    fprintf(printout,".in \\n(@iu\n");
    fprintf(printout,".ad \\n(@j\n");
    fprintf(printout,".ll \\n(@lu\n");
    fprintf(printout,".ps \\n(@s\n");
    fprintf(printout,".ie \\n(@u .fi\n.el .nf\n");
    fprintf(printout,".sp 1\n");

    fflush(printout);

    xorg = 0,  yorg = 0;
}
void fadview__WantUpdate(struct fadview *self, struct view *requestor)
{
    if (self->needUpdate && (struct view *)self == requestor) return;
    super_WantUpdate(self, requestor);
    if((struct view *)self == requestor) self->needUpdate = TRUE;
}

boolean fadview__InitializeClass(struct classheader *classID)
{
    char *c,buf[2];

    fadviewMenulist = menulist_New();
    fadviewKeymap = keymap_New();

    FadProc = proctable_DefineProc("fadview-keys", KeyIn,&fadview_classinfo,NULL,"get keyed commands"); 
    for(c = "cnlramIfuEdDsRbBNqP",buf[1] = '\0'; *c; c++){
	*buf = *c;
	keymap_BindToKey(fadviewKeymap, buf, FadProc, *c);
    }
    samplefont_failed = 3;
    return TRUE;
}
