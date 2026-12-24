/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */
/* $Disclaimer: 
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
 *  $ */

#ifndef NORCSID
static char rcsid[] = "$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/rofftext/RCS/rofftext.c,v 2.26 1994/05/10 17:29:58 rr2b Exp $ ";
#endif

/* rofftext
 *
 * a text object to interpret troff code
 *
 *  modified to keep track of line numbers for mmtext
 *  cch@mtgzx.att.com	1/26/90
 */

#include <class.h>
#include <ctype.h>
#include <andrewos.h> /* sys/time.h strings.h */
#include <text.ih>
#include <style.ih>
#include <stylesht.ih>
#include <envrment.ih>
#include <dataobj.ih>
#include <namespc.ih>
#include <environ.ih>
#include <attribs.h>

#include <hash.ih>
#include <glist.ih>

#include <mmtext.ih>
#include <mantext.ih>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/stat.h>

#include <rofftext.eh>
/*#include "rofftext.h"*/
#include <roffcmds.h>
#include <roffstyl.h>
#include <roffutil.h>
static int CreateDefaultCommands(struct rofftext *self);
static int DoCommand(struct rofftext *self, Trickle t, char *name, boolean br);
static long ReadFormatted(struct rofftext *self, FILE *file, long id);
static int Setmode(struct rofftext *self, int oldmode, int newmode);
static int dohmove(struct rofftext *self, Trickle t);
static int g(struct rofftext *self, Trickle t);
static int getname(struct rofftext *self, Trickle t, char *name);
static char * getregister(struct rofftext *self, Trickle t);
static int getsize(struct rofftext *self, Trickle t);
static int getsym(struct rofftext *self, Trickle t, char *str);
static int getwidth(struct rofftext *self, Trickle t);
static boolean istroff(FILE *fp);
static int munch(struct rofftext *self, Trickle t);
static int munchmove(struct rofftext *self, Trickle t);
static int setbase(struct rofftext *self, int inc);
static int setfont(struct rofftext *self, Trickle t);
static int special(struct rofftext *self, Trickle t);
static int tclose(struct rofftext *self, Trickle t);

/* forward references: get (this file, defined below), and cross-file
   functions with no declaring header (roffstyl.c, num.c, roffchrs.c,
   roffcmds.c) */
extern int get(struct rofftext *self, Trickle t);
extern int EndStyle(struct rofftext *self, int ID), BeginStyle(struct rofftext *self, char *st);
extern int EvalString();
extern int InitChars(struct rofftext *self);
extern int InsertTbl(struct rofftext *self, Trickle t);

static int SCALE[8] =
{    1, /* u, basic unit */
   432, /* i, inch */
   170, /* c, centimeter */
    72, /* P, pica */
    60, /* m, Em */
    30, /* n, En */
     6, /* p, point */
    72 /* v, vertical line space */
};

static char *FONT[5]  = {"roman","italic","bold","special","typewriter"};

/* for when debugging is turned off */

#ifdef DEBUGGING
int ROFFDEBUG = 0;
#endif /* DEBUGGING */

/* Change styles to indent for a certain number of units
 *
 */

int SetIndent(struct rofftext *self, int u)
{

    int indentcm = ((u+85)/170); /* convert units to centimeters, round to nearest */
    int i;

    DEBUG(1, (stderr,"Indenting %d cm\n",indentcm));

    for(i=0;i<INDENTLEVELS;i++,indentcm = indentcm >> 1) {
        if (indentcm & 1) {
            DEBUG(1, (stderr,"Opening indent %d\n",i));
            self->IndentStyle[i] = ChangeStyle(self,self->IndentStyle[i],self->IndentName[i]);
        }
        else {
            DEBUG(1, (stderr,"Closing indent %d\n",i));
            self->IndentStyle[i] = ChangeStyle(self,self->IndentStyle[i],NULL);
        }
    }

}

/* set a temporary indent */

int SetTempIndent(struct rofftext *self, int u)
{
    int indentcm;
    int i;
    int *style1, *style2;
    char **name;

    if (self->CurrentEnviron->indent > u) {
        DEBUG(1, (stderr,"(negative indent)\n"));
        u = self->CurrentEnviron->indent - u;
        style1 = self->MinusTempIndentStyle;
        style2 = self->TempIndentStyle;
        name = self->MinusTempIndentName;
    }
    else {
        DEBUG(1, (stderr,"(positive indent)\n"));
        u = u - self->CurrentEnviron->indent;
        style1 = self->TempIndentStyle;
        style2 = self->MinusTempIndentStyle;
        name = self->TempIndentName;
    }
    indentcm = ((u+85)/170); /* convert units to centimeters, round to nearest */
    DEBUG(1, (stderr,"Temp Indenting %d cm\n",indentcm));

    for(i=0;i<INDENTLEVELS;i++,indentcm = indentcm >> 1) {
        if (indentcm & 1) {
            DEBUG(1, (stderr,"Opening temp indent %d (%s)\n",i,name[i]));
            style1[i] = ChangeStyle(self,style1[i],name[i]);
        }
        else {
            DEBUG(1, (stderr,"Closing temp indent %d\n",i));
            style1[i] = ChangeStyle(self,style1[i],NULL);
        }
        style2[i] = ChangeStyle(self,style2[i],NULL);
    }

}
/* set and check for beginning of line */

int Is_BOL(struct rofftext *self)
{
    return self->v_BOL;
}

/* next character read will be beginning of line */

int Set_BOL(struct rofftext *self)
{
    self->v_NextBOL = TRUE;
}

/* destroy an input context structure */

int DestroyContext(IC c)
{
    free(c);
}

/* evaluate an expression */
/*
int EvalNumber(struct rofftext *self, char *str)
{
    int i;
    sscanf(str,"%d",&i);
    return i;
}
*/
/* open a trickle on a stream or string */

static Trickle topen(struct rofftext *self, char *filename, FILE *f, char *s)
{
    Trickle t = (Trickle)malloc(sizeof(struct trickle));
    struct _trickle *cur = (struct _trickle *)malloc(sizeof(struct _trickle));
    t->t = cur;

    if (filename != NULL) {
        if ((cur->u.f = fopen(filename,"r")) != NULL) {
            cur->type = trickle_File;
        }
        else {
            fprintf(stderr,"rofftext: could not open file %s\n",filename);
            cur->type = trickle_String;
            cur->u.s = cur->buf = StrDup("");
        }
        cur->filename = StrDup(filename);
        cur->LineNumber = 0;
        cur->prev = NULL;
        cur->pop = FALSE;
    }
    else if (f != NULL) {
        cur->type = trickle_File;
        cur->u.f = f;
        cur->filename = "*unknown*";
        cur->LineNumber = 0;
        cur->prev = NULL;
        cur->pop = FALSE;
    }
    else if (s != NULL) {
        cur->type = trickle_String;
        cur->u.s = cur->buf = StrDup(s);
        cur->filename = "(none)\n";
        cur->LineNumber = 0;
        cur->prev = NULL;
        cur->pop = FALSE;
    }
    else {
        cur->type = trickle_String;
        cur->u.s = cur->buf = StrDup("");
        cur->prev = NULL;
        cur->pop = FALSE;
    }
    return t;
}

static int tclose(struct rofftext *self, Trickle t)
{
}


/* Get a character from the trickle */

static int g(struct rofftext *self, Trickle t)
{
    register int c = 0;
    register struct _trickle *cur = t->t;

    switch (cur->type) {
        case trickle_File:
            c = getc(cur->u.f);
	    /* modified to keep track of line numbers */
            if (c == '\n') {
		if (strcmp(class_GetTypeName(self), "mmtext") == 0) {
		    struct mmtext *doc = (struct mmtext *) self;
		    mmtext_SetLinePos(doc, cur->LineNumber, self->pos);
		}
		else if (strcmp(class_GetTypeName(self), "mantext") == 0) {
		    struct mantext *doc = (struct mantext *) self;
		    mantext_SetLinePos(doc, cur->LineNumber, self->pos);
		}
                cur->LineNumber++;
	    }
            break;
        case trickle_String:
            c = *cur->u.s++;
            if (c == '\0')
                c = EOF;
            break;
        default:
            DEBUG(1, (stderr,"HELP!  Unknown trickle type in (%x)!!\n",cur));
            exit(1);
            break;
    }
    if ((c == EOF) && (cur->prev != NULL)) {
        t->t = cur->prev;
        if (cur->type == trickle_File)
            fclose(cur->u.f);
        else {
            if (cur->pop) {
                /* pop macro argument stack */
                /* pop args */
                DestroyContext(self->CurrentContext);
                self->CurrentContext = (IC)glist_Pop(self->ArgStack);
            }
            free(cur->buf);
        }
        free(cur);
        c = g(self,t);
    }
    
    DEBUG(2, (stderr, "%c", c));
    return c;
}

/* push a character on a trickle */
int ung(struct rofftext *self, char c, Trickle t)
{
    register struct _trickle *cur = t->t;
    switch (cur->type) {
        case trickle_File:
            ungetc(c,cur->u.f);
            if (c == '\n')
                cur->LineNumber--;
            break;
        case trickle_String:
            if (cur->u.s == cur->buf) {
                char *temp = (char *)malloc(strlen(cur->buf)+2);
                *temp = c;
                strcpy((temp+1),cur->u.s);
                free(cur->u.s);
                cur->u.s = temp;
		/* see if this fixes it */
		cur->buf = temp;
            }
            else
                *(--cur->u.s)=c;
            break;
    }
}

/* push a file or string on a trickle 
 * f is TRUE if we should pop the macro stack on EOF or end-of-string
 */

/* Macro packages are looked for in $ANDREWDIR/lib/tmac first.  A name
 * in the system macro directory (the directory part of TMACPREFIX, which
 * is what -m, TMACMANFILE and a .so of a system macro file give) is
 * replaced by the file of the same name in $ANDREWDIR/lib/tmac when that
 * file exists; a name without the "tmac." prefix is tried with it too.
 * Any other name, or a name with no such file, is returned unchanged.
 * buf receives the new name and must hold MacroPathSize bytes.
 */
#define MacroPathSize 1024

static char * MacroPath(char *name, char *buf)
{
    char *prefix = TMACPREFIX;
    char *slash = (char *)rindex(prefix, '/');
    char *base, *rest;
    int dirlen;

    if (name == NULL || slash == NULL)
	return name;
    dirlen = slash - prefix + 1;
    if (strncmp(name, prefix, dirlen) != 0)
	return name;
    rest = name + dirlen;
    base = environ_AndrewDir("/lib/tmac/");
    if (base == NULL || strlen(base) + strlen(rest) + 6 > MacroPathSize)
	return name;
    strcpy(buf, base);
    strcat(buf, rest);
    if (access(buf, R_OK) == 0)
	return buf;
    if (strncmp(rest, "tmac.", 5) != 0) {
	strcpy(buf, base);
	strcat(buf, "tmac.");
	strcat(buf, rest);
	if (access(buf, R_OK) == 0)
	    return buf;
    }
    return name;
}

int tpush(struct rofftext *self, Trickle t, char *filename, FILE *f, char *s, boolean push, int argc, char *argv[])
{
    struct _trickle *temp = (struct _trickle *)malloc(sizeof(struct _trickle));
    static char fn[512] = "/usr/man/";
    char macrobuf[MacroPathSize];
    DEBUG(1, (stderr,"filename: %s  t->t->filename:%s\n",filename,t->t->filename));
    if (filename != NULL) {
	filename = MacroPath(filename, macrobuf);

#if 0
	strcpy(fn, t->t->filename);
	if (s1 = rindex(fn,'/')) {
	    *s1 = '\0';
	    if (s2 = rindex(fn,'/')) {
		*(s2+1) = '\0';
		DEBUG(1, (stderr,"root name:%s\n",fn));
		strcat(fn,filename);
		DEBUG(1, (stderr,"new name:%s\n",fn));
		exit(1);
	    }
	}
#endif /* 0 */
	
        if ((temp->u.f = fopen(filename,"r")) != NULL) {
            temp->type = trickle_File;
        }
        else {
	    /*
	     * HORRIBLE HACK TO GET THIS TO WORK WITH MAN PAGES
	     */
	    strcpy(fn + sizeof("/usr/man/") - 1, filename);
	    DEBUG(1, (stderr,"fn:%s\n",fn));
	    if ((temp->u.f = fopen(fn,"r")) != NULL) {
		temp->type = trickle_File;
	    }
	    else {
		fprintf(stderr,"rofftext: could not open file %s\n",filename);
		temp->type = trickle_String;
		temp->u.s = temp->buf = StrDup("");
	    }
        }
        temp->filename = StrDup(filename);
        temp->LineNumber = 0;
    }
    else if (f != NULL) {
        temp->type = trickle_File;
        temp->u.f = f;
        temp->filename = "input file";
        temp->LineNumber = 0;
    }
    else if (s != NULL) {
        temp->type = trickle_String;
        temp->buf = temp->u.s = StrDup(s);
        if (t->t) {
            temp->filename = t->t->filename;
            temp->LineNumber = t->t->LineNumber;
        }
        else {
            temp->filename = "*unknown*";
            temp->LineNumber = 0;
        }
    }
    else {
        DEBUG(1, (stderr,"********tpush: called with null arguments\n"));
        temp->type = trickle_String;
        temp->buf = temp->u.s = "";
        temp->filename = "(NULL!)";
        temp->LineNumber = 0;
    }
    temp->prev = t->t;
    temp->pop = push;
    if (push) { /* push input context */
        int i;
        glist_Push(self->ArgStack,self->CurrentContext);
        self->CurrentContext = (IC)malloc(sizeof(struct InputContext));
        self->CurrentContext->argv = (char **)malloc(sizeof(char *)*10);
        self->CurrentContext->argc = argc;

        for(i=0;i<argc;i++) {
            self->CurrentContext->argv[i] = StrDup(argv[i]);
        }
        while(i<10)
            self->CurrentContext->argv[i++] = "";
    }

    t->t = temp;
}

/* munch to end of line */
static int munch(struct rofftext *self, Trickle t)
{
    register int c;

    while ((c = g(self,t)) != '\n' && c != EOF);
    ung(self,'\n',t);
}

/* read the next two input characters and output the corresponding special character */

static int special(struct rofftext *self, Trickle t)
{
    char temp[3],*result;
    temp[0] = g(self,t);
    temp[1] = g(self,t);
    temp[2] = '\0';
    result = hash_Lookup(self->SpecialChars,temp);
    if (result)
        tpush(self,t,NULL,NULL,result,FALSE,NULL,NULL);
    else {
        temp[0] = 'X';
        temp[1] = '\0';
        tpush(self,t,NULL,NULL,temp,FALSE,NULL,NULL);
    }
}

/* set font according to \\f request */

static int setfont(struct rofftext *self, Trickle t)
{
    char name[3],*font;
    getname(self,t,name);
    if (isdigit(name[0])) {
        int digit = name[0]-'1';
        if ((digit >= 0) && (digit <= 3))
            font = self->Fonts[digit];
        else {
            DEBUG(1, (stderr,"********WARNING: bogus font (%s)********\n)",font));
            font = self->Fonts[0];
        }
    }
    else
        switch(name[0]) {
            case 'B': font = "bold";
                break;
            case 'I': font = "italic";
                break;
            case 'S': font = "special";
                break;
            case 'P': font = self->CurrentEnviron->prevFont;
                break;
            case 'L': font = "typewriter";
                break;
            default: font = "roman";
                break;

        }

    self->CurrentEnviron->prevFont = self->CurrentEnviron->font;
    self->CurrentEnviron->font = font;
    self->CurrentEnviron->fontStyle = ChangeStyle(self,self->CurrentEnviron->fontStyle,font);
}

/*  do sub/super scripts */
static int setbase(struct rofftext *self, int inc)
{
    if (self->basestyle != 0) EndStyle(self, self->basestyle);
    self->baseline += inc;
    DEBUG(1, (stderr, "setting baseline to %d\n", self->baseline));
    if (self->baseline > 0) self->basestyle = BeginStyle(self, "superscript");
    if (self->baseline < 0) self->basestyle = BeginStyle(self, "subscript");
    if (self->baseline == 0) self->basestyle = 0;
}

/* get the width of a string */

static int getwidth(struct rofftext *self, Trickle t)
{
    register int c,delim = get(self,t); /*read until this */
    int length = 0;
    char temp[16];

    PushEnviron(self,3);
    while(((c = get(self,t)) != delim) && (c != EOF) && (c != '\n'))
        length++;
    PopEnviron(self);
    sprintf(temp,"%d",length*self->ScaleFactor[(int)scale_m]);
    DEBUG(1, (stderr, "got width of %d\n", length*self->ScaleFactor[scale_m]));
    tpush(self,t,NULL,NULL,temp,FALSE,NULL,NULL);
}

/* get alpha characters up to white space */
static int getsym(struct rofftext *self, Trickle t, char *str)
{
    register int c;
    while ((c = g(self,t)) != '\n' && c != EOF) {
	if ((c >= 'a' && c <= 'z') ||
	    (c >= 'A' && c <= 'Z') ||
	    (c >= '0' && c <= '9') ||
	    (c == '_')) *str++ = c;
	else break;
    }
    *str = '\0';
    ung(self,c,t);

}

static int dohmove(struct rofftext *self, Trickle t)
{
    static BUF Buffer = NULL;
    register int c,delim = get(self,t);
    int result;
    int i = 0;
    char temp[500];

    if (Buffer == NULL)
        Buffer = NewBuf();

    ClearBuf(Buffer);
    DEBUG(1, (stderr,"{{dohmove->}}"));
    while(((c = get(self,t)) != delim) && (c != EOF) && (c != '\n'))
        Add2Buf(Buffer,c);
    DEBUG(1, (stderr,"{{<-dohmove}}"));
    Add2Buf(Buffer,'\0');
    /* do movement here, if you want to */
    EvalString(self, Buffer->begin, &result, scale_u, NULL, NULL);
    result = result / self->ScaleFactor[(int)scale_m];
    DEBUG(1, (stderr, "movement buffer: %d\n", result));
    while (result-- > 0) temp[i++] = ' ';
    temp[i] = '\0';
    tpush(self,t,NULL,NULL,temp,FALSE,NULL,NULL);
}

/* munch requests for movement */

static int munchmove(struct rofftext *self, Trickle t)
{
    static BUF Buffer = NULL;
    register int c,delim = get(self,t);
    int result;

    if (Buffer == NULL)
        Buffer = NewBuf();

    ClearBuf(Buffer);
    DEBUG(1, (stderr,"{{munchmove->}}"));
    while(((c = get(self,t)) != delim) && (c != EOF) && (c != '\n'))
        Add2Buf(Buffer,c);
    DEBUG(1, (stderr,"{{<-munchmove}}"));
    Add2Buf(Buffer,'\0');
    /* do movement here, if you want to */
    DEBUG(1, (stderr, "movement buffer: %s\n", Buffer->begin));
    EvalString(self, Buffer->begin, &result, scale_u, NULL, NULL);
    result = result / self->ScaleFactor[(int)scale_m];
    DEBUG(1, (stderr, "movement buffer: %d\n", result));
    return result;
}


/* returns a 1- or 2-character name, as in \nX or \n(XX */

static int getname(struct rofftext *self, Trickle t, char *name)
{
    if ((name[0] = g(self,t)) == '(') {
        name[0] = g(self,t);
        name[1] = g(self,t);
        name[2] = '\0';
    }
    else
        name[1] = '\0';
}

/* get point size change request */

static int getsize(struct rofftext *self, Trickle t)
{
    register int c,d;

    c = g(self,t);
    if ((c == '+') || (c == '-')) {
        d = (c=='-')?(-1):(1);
        d *= (g(self,t)-'0');
        return 0;
    }
    
    d = (c-'0');
    if ((d==0)||(d==6)||(d==7)||(d==8)||(d==9)) {
        return d;
    }
    else {
        c = g(self,t);
        d = 10 * d + (c-'0');
        return d;
    }

}

/* Get the contents of a register, formatted appropriately */

static char * getregister(struct rofftext *self, Trickle t)
{
    register int c;
    struct reg *r;
    int inc = 0;
    static char temp[32],*ptr,*fmtstring;


    ptr = temp;
    c = get(self,t);
    if (c == '+') {
        inc = 1;
        c = get(self,t);
    }
    if (c == '-') {
        inc = -1;
        c = get(self,t);
    }
    if (c == '(') {
        *ptr++ = get(self,t);
        *ptr++ = get(self,t);
    }
    else
        *ptr++ = c;
    *ptr = '\0';
    
    if (strcmp(temp, ".$") == 0) {
	sprintf(temp, "%d", self->CurrentContext->argc-1);
DEBUG(1, (stderr, "value of .$ is %s\n", temp));
	return temp;
    } else if (strcmp(temp, ".f") == 0)	{
	int fontnum;
	switch (self->CurrentEnviron->font[0]) {
	    case 'r':	fontnum = 1; break;
	    case 'i':	fontnum = 2; break;
	    case 'b':	fontnum	= 3; break;
	    case 's':	fontnum = 4; break;
	    case 't':   fontnum = 5; break;
	    default:	fontnum = 1; break;
	}
	sprintf(temp, "%d", fontnum);
	return temp;
    } else if (strcmp(temp, ".u") == 0)	{
	sprintf(temp, "%d", self->CurrentEnviron->fill);
	return temp;
    } else if (strcmp(temp, ".i") == 0)	{
	sprintf(temp, "%d", self->CurrentEnviron->indent);
	return temp;
    } else if (strcmp(temp, ".z") == 0)	{
	if (self->CurrentDiversion->name == NULL) 
	    strcpy(temp, "");
	else sprintf(temp, "%s", self->CurrentDiversion->name);
	DEBUG(1, (stderr, "CurrentDiversion (%s)\n", temp));
	return temp;
    } else
    r = (Reg)hash_Lookup(self->Registers,temp);
    if (r == NULL) {
        DEBUG(1, (stderr, "Register (%s) not found\n",temp));
        return "0";
    }
    DEBUG(1, (stderr,"Accessing register %s\n",temp));
    switch(r->format) {
        case reg_Single:
            fmtstring = "%d";
            break;
        case reg_Triple:
            fmtstring = "%03d";
            break;
        case reg_LCRoman:
        case reg_UCRoman:
        case reg_LCaz:
        case reg_UCaz:
            fmtstring = "%d"; /* cop out for now */
            break;
    }
    if (inc)
        r->value += (r->autoinc * inc);
    sprintf(temp,fmtstring,r->value);
    return temp;
}


int putregister(struct rofftext *self, char *name, int value, enum RegFmt fmt, int inc, boolean relative)
{
    struct reg *r = (Reg)hash_Lookup(self->Registers,name);
    if (r==NULL) {
        r = NewObj(struct reg);
        r->value = value;
        r->format = fmt;
        r->autoinc = inc;
        hash_Store(self->Registers,name,r);
    }
    else {
        r->value = relative?(r->value + value):value;
        r->format = fmt;
        r->autoinc = inc;
    }
}


/* storing and retrieving named strings */

char * getstring(struct rofftext *self, char *name)
{
    char *str;
    DEBUG(1, (stderr,"Name = (%s)\n",name));
    if ((str = hash_Lookup(self->Macros,name)) == NULL) {
        DEBUG(1, (stderr,"String was Null\n"));
        return "";
    }
    else {
        DEBUG(1, (stderr,"String was (%s)\n",str));
        return str;
    }
}

int putstring(struct rofftext *self, char *name, char *value)
{
    char *v = StrDup(value), *existing;

    DEBUG(1, (stderr,"Storing string (%s) (%s)\n",name,v));
    hash_Delete(self->Commands,name);
    existing = hash_Delete(self->Macros,name);
    if (existing)
        free(existing);
    hash_Store(self->Macros,name,v);
    hash_Store(self->Commands,name,DoMacro);
}

/* gets a (possibly quoted) argument.  Returns "\n" for end of line. 
 * takes an optional argument, for max number of characters allowed in argument
 * (0 for unlimited number)
 *
 */

int getarg(struct rofftext *self, Trickle t, char *buf, int n, boolean copymode)
{
    register int c;
    register int count = 0;
    boolean tmp = self->v_CopyMode;

    /* read leading whitespace */
    do {
        c = get(self,t);
    } while((c==' ')||(c=='\t'));

    if (c == '\n') /* sigh */
        *buf++ = '\n';

    if (copymode)
        self->v_CopyMode = TRUE;

    /* read argument */
    if (c == '\"') { /* quoted argument */

        c = get(self,t);
        for(;;){
            if (n && (count++ > n))
                break;
            if (c == '\n')
                break;
            else if (c == '\"')      /* yuck! */
                if ((c = get(self,t)) != '\"')
                    break;
            *buf++ = c;
            c = get(self,t);

        }

    }
    else    /* arg not quoted */
        while((c != ' ') && (c != '\t') && (c != '\n') && (n==0 || count<n)) {
            if (c != NULCHAR) *buf++ = c;
            c = get(self,t);
            ++count;
        }
    if (copymode)
        self->v_CopyMode = tmp;
    *buf = '\0';
    ung(self,c,t);   /* push back space or newline */
/* cch There is a problem here if the next thing after the arg was \\, which
    gets translated to \.  Only one \ gets put back, the other is lost. 
    Try another ung (is that legal ?) */
    if (c == '\\') ung(self, c,	t);	/* cch */
}
        
/* Put a character on the output */

int put(struct rofftext *self, unsigned char c)
{
    if (self->CurrentDiversion->SnarfOutput!=NULL)
        Add2Buf(self->CurrentDiversion->SnarfOutput,c);
    else {
        /* beginning of page trap */
        if (!self->v_TrapBlown && self->v_Trap) {
            procedure cmd;

            self->v_TrapBlown = TRUE;
            cmd = (procedure)(long)hash_Lookup(self->Commands,self->v_Trap);
            self->Nullarg[0] = self->v_Trap;
            if (cmd)
                (*cmd)(self,self->Input,0,1,self->Nullarg);
            self->Nullarg[0] = "";
        }
        if (self->HelpMode) {
            if (c == '\n')
                return;
            else {
                self->HelpMode = FALSE;
                /* put one line at the top */
                text_AddInCharacter(self->text,self->pos++,'\n');
            }
        }

        if (c != NULCHAR)
	{
	    unsigned char w = self->Berliz[(int)c];
	    if (self->Fn) {
		fnote_AddInCharacter(self->Fn, self->fnpos++, w);
	    }
	    else {
		if (w == '\n') self->out_column = 0;
		if (!self->CurrentEnviron->fill && w == '\t') {
		    do {
			text_AddInCharacter(self->text, self->pos++, ' ');
			self->out_column++;
		    } while (self->out_column % 8 != 1);
		} else {
DEBUG(4, (stderr, "output %c at pos %d\n", w, self->pos));
		    text_AddInCharacter(self->text, self->pos++, w);
		    self->out_column++;
		}

	    }
	}
    }
    /* 80 chars is completely arbitrary */
    if(self->CurrentDiversion->OutputDone++ > 0) { 
        self->CurrentDiversion->NoSpaceMode = FALSE;
    }
}


/* Do a "break" on the output
 *
 * Two in a row are ignored
 *
 */
int DoBreak(struct rofftext *self)
{
    if (self->CurrentDiversion->OutputDone) {
        /*        put(self,'\n');*/
        put(self,'\n');
        self->CurrentDiversion->OutputDone = 0;
        self->v_MultiSpace = FALSE;
        if (self->CurrentDiversion->NoSpaceMode)
            DEBUG(1, (stderr, "Break: turning off no-space-mode - "));
        self->CurrentDiversion->NoSpaceMode = FALSE;
        DEBUG(1, (stderr,"<<BREAK>>"));

        /* handle temporary indent */
        if (self->CurrentEnviron->tempIndent != self->CurrentEnviron->indent) {
            self->CurrentEnviron->tempIndent = self->CurrentEnviron->indent;
            SetTempIndent(self,self->CurrentEnviron->indent);
        }
    }
    DEBUG(1, (stderr, "Did break\n"));
}

/* Get a character, translating quoted characters */

int get(struct rofftext *self, Trickle t)
{
    register int c;
    register boolean translated = FALSE;
    char temp[4];
    self->v_BOL = self->v_NextBOL;

    c = g(self,t);
    if (self->v_ReadEscapes == FALSE) { /* don't use escapes at all */
        self->v_NextBOL = (c == '\n');
        return c;
    }

    if (c == self->EscChar) {
        c = g(self,t);

        /* conditionals get translated in raw mode, but not copy mode */
        if (!self->v_CopyMode) {
            translated = TRUE;
            switch(c) {
                case '{': /* begin conditional input */
                    self->v_InCond += 1;
                    c = get(self,t);
                    break;
                case '}': /* end conditional input */
                    self->v_InCond -= 1;
                    if (self->v_InCond<0) {
                        DEBUG(1, (stderr,"**Conditional Nesting Error**\n"));
                        self->v_InCond = 0;
                    }
                    c = get(self,t);
                    break;
                default:
                    translated = FALSE;
                    break;
            }
        }

        /* these characters not translated in copy or raw mode */
        if (!translated && !self->v_CopyMode && !self->v_RawMode) {
            translated = TRUE;
            switch(c) {
                case 'e':   /* printable escape */
                    c = ESCAPE;
                    break;
                case '0':   /* digit space */
                    put(self,' ');
                    c = get(self,t);
                    break;
                case '|':   /* narrow space */
                    c = get(self,t);
                    break;
                case '^':   /* half-narrow space */
                    c = get(self,t);
                    break;
                case '&':   /* null character */ /* must fix to stop \&.xx from interp */
                    c = NULCHAR;
                    break;
                case '!':   /* transparent line ind. */
                    /* read rest of line and plaster on output */
                    break;
                case 'z':   /* zero width character */
                    c = get(self,t);
                    break;
                case '(':   /* special character */
                    special(self,t);
                    c = get(self,t);
                    break;
                case 'f':   /* switch to font */
                    if (self->v_DiversionLevel == 0) {
                        setfont(self,t);
                        c = get(self,t);
                    }
                    else {
                        ung(self,c,t);
                        c = self->EscChar;
                    }
                    break;
                case 's': /* change point size */
                    getsize(self,t);
                    c = get(self,t);
                    break;
                case 'w': /* width of string */
                    getwidth(self,t);
                    c = get(self,t);
		    break;
		    
#ifdef TROFF_TAGS_ENV
		case '_': { /* tag reference */
		    char sym[50];
		    getsym(self, t, sym);
		    if (sym[0] != '\0') Tag_ref(self, t, sym);
		    }
#endif /* TROFF_TAGS_ENV */
		    
		case 'h': {
		    int r = munchmove(self,t);
		    char s[500];
		    int i = 0;
		    while (r-- > 0) s[i++] = ' ';
		    s[i] = '\0';
		    tpush(self, t, NULL, NULL, s, FALSE, NULL, NULL);
		    c = get(self,t);
                    break;
		    }
                case 'v':   /* vert. and horiz. movement */
		case 'l':
		case 'L':
                    munchmove(self,t);
                    c = get(self,t);
                    break;
		case 'u':   setbase(self, 1);
		    c = get(self,t);
		    break;
		case 'd':   setbase(self, -1);
		    c = get(self,t);
		    break;
                case 'r':
                    c = get(self,t);
                    break;
                case 'k':   /* mark horiz place in reg. */
                    g(self,t); /* throw away next char */
                    c = get(self,t);
                    break;
                case 'c':   /* continuation */
		    self->v_MultiSpace = TRUE;  /* pretend we've put a space */
                    c = get(self,t);
		    break;

                default:
                    translated = FALSE;
                    break;
            }
        }

        /* These characters are translated in copy and normal mode */

        if (!translated && !self->v_RawMode) {
            translated = TRUE;
            if (c != self->EscChar) { /* always translate escape */
                switch(c) {
		    case '.':	/* always translate . */
                        break;
		    case '\'':	/* escaped quote */
			self->v_BOL=FALSE;  /* don't consider it a command */
			break;
                    case '"':   /* comment */
                        munch(self,t);
                        c = get(self,t);
                        break;
                    case '*':   /* stored string */
                        getname(self,t,temp);
                        tpush(self,t,NULL,NULL,getstring(self,temp),FALSE,NULL,NULL);
                        c = get(self,t);
                        break;
                    case 'n':   /* register output */
                        tpush(self,t,NULL,NULL,getregister(self,t),FALSE,NULL,NULL);
                        c = get(self,t);
                        break;
                    case 'a':   /* non-interpreted leader (?)*/
                        c = get(self,t);
                        break;
                    case 't':   /* tab */
                        put(self,'\t');
                        c = get(self,t);
                        break;
                    case '\n': /* escaped newline */
                        c = get(self,t);
                        self->v_BOL = TRUE;
                        break;
                    case '$': /* argument */
                        temp[0] = get(self,t);
                        temp[1] = '\0';
                        tpush(self,t,NULL,NULL,self->CurrentContext->argv[atoi(temp)],FALSE,NULL,NULL);
                        c = get(self,t);
                        break;
                    default:    /* oops, it wasn't translatable */
                        translated = FALSE;
                        break;
                }
            }
        }

        /* if we couldn't translate it: */
        /* if in normal mode, just print the char */
        /* otherwise, put out the escape char + char */

        if (!translated && (self->v_RawMode || self->v_CopyMode || self->gc_mode)) {
                ung(self,c,t);
                c = self->EscChar;
        }
    }

    self->v_NextBOL = (c == '\n');
    return c;
}

#if defined(__STDC__) && !defined(__HIGHC__)

#define CMD(name,fn) hash_Store(self->Commands,#name,fn)
#define GOOFY(name,fn) hash_Store(self->Goofy,#name,fn)

#else /* defined(__STDC__) && !defined(__HIGHC__) */

#define CMD(name,fn) hash_Store(self->Commands,"name",fn)
#define GOOFY(name,fn) hash_Store(self->Goofy,"name",fn)

#endif /* defined(__STDC__) && !defined(__HIGHC__) */

/* Put the default commands in the dictionary */

static int CreateDefaultCommands(struct rofftext *self)
{
    CMD(ex,ex_cmd);
    CMD(rm,rm_cmd);
    CMD(rn,rm_cmd);
    CMD(br,br_cmd);
    CMD(nr,nr_cmd);
    CMD(af,af_cmd);
    CMD(rr,rr_cmd);
    CMD(ds,ds_cmd);
    CMD(as,as_cmd);
    CMD(so,so_cmd);
    CMD(de,de_cmd);
    CMD(am,am_cmd);
    CMD(di,di_cmd);
    CMD(da,da_cmd);
    CMD(c0,c0_cmd);
    CMD(c1,c1_cmd);
    CMD(PM,PM_cmd);
    CMD(PA,PA_cmd);
    CMD(wh,wh_cmd);
    CMD(sp,sp_cmd);
    CMD(it,it_cmd);
    CMD(ft,ft_cmd);
    CMD(in,in_cmd);
    CMD(ti,ti_cmd);
    CMD(fi,fi_cmd);
    CMD(nf,nf_cmd);
    CMD(ns,ns_cmd);
    CMD(rs,rs_cmd);
    CMD(ce,ce_cmd);
    hash_Store(self->Commands,CE_TRAP,ce_trap_cmd);
    CMD(sv,sv_cmd);
    CMD(ig,ig_cmd);
    CMD(ev,ev_cmd);
/*
    CMD(Ct, Ct_cmd);
    CMD(Et, Et_cmd);
*/
    CMD(TS, Ct_cmd);
    CMD(TE, Et_cmd);
    CMD(Hd, Hd_cmd);
    CMD(Gc, Gc_cmd);
    CMD(Ps, Ps_cmd);
    CMD(Bu, Bu_cmd);
    
#ifdef TROFF_TAGS_ENV
    CMD(TA, Tag_cmd);
#endif /* TROFF_TAGS_ENV */
    
    CMD(bp, bp_cmd);
    CMD(Fn, Fn_cmd);
    CMD(Ce, Ce_cmd);

    /* these commands do nothing but cause a line break */
    CMD(bp,br_cmd); /* ?? */
    CMD(fl,br_cmd);

    GOOFY(if,if_cmd);
    GOOFY(ie,ie_cmd);
    GOOFY(el,el_cmd);
    GOOFY(ds,ds_cmd);
    GOOFY(as,as_cmd);
    GOOFY(tl,tl_cmd);
    GOOFY(tr,tr_cmd);
/*    GOOFY(tm,tm_cmd);*/
}




/* Initialize the pre-defined registers */

boolean rofftext__InitializeObject(struct classheader *classID, struct rofftext *self)
{
#if defined(M_UNIX)
    time_t seconds;
#else
    struct timeval tv;
#endif /* defined(M_UNIX) */

    struct tm *tm;
    int i,mult;
    char temp[64];

    DEBUG(1, (stderr, "ENTER Starting\n"));
    self->Registers = hash_New();

    DEBUG(1, (stderr, "doing time\n"));
#if defined(M_UNIX) 
    seconds = time(0);
    tm = localtime(seconds);
#else
    gettimeofday(&tv,NULL);
    tm = localtime(&tv.tv_sec);
#endif /* M_UNIX */

    putregister(self,"dw",(int)tm->tm_wday+1,reg_Single,0,0);
    putregister(self,"dy",(int)tm->tm_mday,reg_Single,0,0);
    putregister(self,"mo",(int)tm->tm_mon+1,reg_Single,0,0);
    putregister(self,"yr",(int)tm->tm_year,reg_Single,0,0);
    putregister(self,"%",(int)1,reg_Single,0,0);
    putregister(self, ".h", 0, reg_Single, 0, 0);
    putregister(self, ".p", 10000, reg_Single, 0, 0);
    putregister(self, ".t", 10000, reg_Single, 0, 0);
    putregister(self, "nl", 1, reg_Single, 0, 0);
    putregister(self, ".k", 1, reg_Single, 0, 0);


    DEBUG(1, (stderr, "init stuff\n"));
    /* initialize commands and macros */
    self->Commands = hash_New();
    self->Macros = hash_New();
    self->Goofy = hash_New();
    self->ArgStack = glist_New();
    self->SpecialChars = hash_New();
    InitChars(self);    /* in roffchrs.c */
    CreateDefaultCommands(self);

    /* initialize arguments */
    DEBUG(1, (stderr, "context\n"));
    self->CurrentContext = (IC)malloc(sizeof(struct InputContext));
    self->CurrentContext->argv = (char **)malloc(sizeof(char *)*10);
    for(i=0;i<10;i++) {
        self->CurrentContext->argv[i] = "";
        self->Nullarg[i] = "";
    }

    self->CurrentContext->argc = 0;

    DEBUG(1, (stderr, "indents\n"));
    /* initialize indents */
    for (i=0,mult=1;i<INDENTLEVELS;i++,mult*=2) {
        self->IndentStyle[i]= self->TempIndentStyle[i] = self->MinusTempIndentStyle[i] = 0;
        sprintf(temp,"indent%d",mult);
        self->IndentName[i] = StrDup(temp);
        sprintf(temp,"tempindent%d",mult);
        self->TempIndentName[i] = StrDup(temp);
        sprintf(temp,"tempindentneg%d",mult);
        self->MinusTempIndentName[i] = StrDup(temp);
    }

    DEBUG(1, (stderr, "environment\n"));
    /* environment stack */
    CreateEnvirons(self);
    self->EnvironStack = glist_New();
    self->DiversionStack = glist_New();
    self->CurrentDiversion = CreateDiversion(self,NULL);

    DEBUG(1, (stderr, "xlation table\n"));
    /* translation table */
    for(i=0;i<256;i++)
        self->Berliz[i] = i;
    self->EscChar = '\\';
    self->Berliz[ESCAPE] = self->EscChar;

    self->v_InCond = 0;
    self->v_TrapBlown = FALSE;
    self->v_CopyMode = FALSE;
    self->v_TblMode = 0;
    self->v_TblTab = '\t';
    self->Tbl = NULL;
    self->baseline = 0;
    self->basestyle = 0;
    self->Fn = NULL;
    self->fnpos = 0;
    self->gc_mode = FALSE;
    self->out_column = 0;
    self->tag_count = 0;
    self->v_ReadEscapes = TRUE;
    self->v_RawMode = FALSE;
    self->v_LastIfResult = TRUE;
    self->v_BOL = TRUE;
    self->v_NextBOL = TRUE;
    self->v_MultiSpace = FALSE;
    self->RoffType = FALSE;
    self->v_Trap = NULL;
    self->v_InputLineCount = 0;
    self->v_InputLineNumber = 0;
    self->v_ErrorCount = 0;
    self->v_TempIndentTrap = 0;
    self->v_BlankLine = TRUE;
    self->v_DiversionLevel = 0;
    self->ceLines = 0;
    self->ceStyle = 0;
    self->current = '\n';
    for(i=0;i<8;i++) {
        self->ScaleFactor[i] = SCALE[i];
    }
    for(i=0;i<5;i++) {
        self->Fonts[i] = FONT[i];
    }
    self->CurrentFontSize = 10;


    DEBUG(1, (stderr, "template\n"));
    rofftext_ReadTemplate(self,"roff",FALSE);
    self->text = (struct text *)self;

    DEBUG(1, (stderr, "stacks\n"));
    self->stack = (struct stackelt *)malloc(STACKSIZE*sizeof(struct stackelt));
    self->tempstack = (struct tempelt *)malloc(STACKSIZE*sizeof(struct tempelt));
    self->stack->env = environment_GetEnclosing(self->text->rootEnvironment, 0L);
    self->stack->pos = environment_Eval(self->stack->env);
    self->stack->level = -1;
    self->tempstack->level = -1;
    self->styleID = 1;
    self->pos = 0;

    self->macrofile = NULL;
    self->inputfiles = NULL;
    self->filename = NULL;
    self->HelpMode = FALSE;
    self->BeCompletelyBogus = FALSE;
    self->EndMacros = glist_New();
    self->PrintWarnings = FALSE;
    
    rofftext_SetCopyAsText(self,TRUE);
    return TRUE;
}



/* expects a line on the input : " XX YY YY YY YY..."
 * where "XX" is a command,
 * "YY" are arguments.
 *
 */

static int DoCommand(struct rofftext *self, Trickle t, char *name, boolean br)
{
    int i=0,j;
    char temp[128];
    boolean copy = FALSE;
    procedure cmd = NULL;
    char *Arg[MAXARGS];

    DEBUG(1, (stderr,"<Getting 1st argument,"));
    getarg(self,t,temp,2,copy); 
    Arg[i++] = StrDup(temp);
    DEBUG(1, (stderr,"%s>\n",temp));

    if ((cmd = (procedure)(long)hash_Lookup(self->Goofy,temp)) == NULL) {

        /* if not special syntax command, get rest of arguments */

        if (hash_Lookup(self->Macros,temp) != NULL) {
            copy = TRUE; /* macro args read in copy mode */
        }
        /* have to look up command anyway */
        if ((cmd = (procedure)(long)hash_Lookup(self->Commands,temp)) == NULL) {
            copy = TRUE; /* unknown macros args read in copy mode */
        }

        for( getarg(self,t,temp,127,copy); (*temp != '\n') && (i < MAXARGS);     getarg(self,t,temp,127,copy)) {
            /* copy argument */
            Arg[i++] = StrDup(temp);
        }
        while(get(self,t) != '\n'); /* munch newline & extraneous args */
    }

    for(j=i;j<MAXARGS;j++)
        Arg[j]="";

    DEBUG(1, (stderr,"Argc = %d, Name = (%s) ",i,Arg[0])); /* debugging */
    for (j=1;j<i;j++)
        DEBUG(1, (stderr,"(%s) ",Arg[j]));
    DEBUG(1, (stderr,"\n"));

    if (cmd != NULL)
        (*cmd)(self,t,br,i,Arg);

    DEBUG(1, (stderr, "did cmd\n"));

    name[0] = Arg[0][0];
    name[1] = Arg[0][1];
    name[2] = '\0';

    for (j=0;j<i;j++) {
        free(Arg[j]);
    }
    DEBUG(1, (stderr, "freed\n"));
}

/* scan the input for commands, do commands, crush text  until EOF or cmd */

int Scan(struct rofftext *self, Trickle t, char *cmd)
{
    register int c;
    char temp[3],name[3],*ptr;

    DEBUG(1, (stderr, "Scan, cmd=%s\n", cmd));

    while ((c = get(self,t)) != EOF) {

	/* Handle lines beginning with \!  cch */
	if (c == '\\' && Is_BOL(self)) {
	    int x = get(self, t);
	    if (x == '!') { /* line starts with \! */
		int oldcopy = self->v_CopyMode;
		self->v_CopyMode = TRUE;
		while ((c = get(self, t)) != EOF) {
		    put(self, c);
		    if (c == '\n') break;
		}
		self->v_CopyMode = oldcopy;
		continue;
	    }
	    else ung(self, x, t);
	}

        /* in copy mode, pass everything straight through */
        /* until you reach 'cmd' or .. */

        if (self->v_CopyMode) { 
            if (Is_BOL(self) && (c == '.' || c == '\'')) {
                getarg(self,t,temp,2,0);
                if (strcmp(temp,cmd)==0) {
                    tpush(self,t,NULL,NULL,temp,FALSE,NULL,NULL);
                    DoCommand(self,t,name,(c == '.'));
                    return;
                }
                else {
                    ptr = temp;
                    put(self,c);
                    while(*ptr != '\0')
                        put(self,*ptr++);
                }
            }
            else
                put(self,c);
        }

        /* not in copy mode -- look for commands, pass non-command text through */
        /* (do space-crushing here?) */

        else {
            switch (c) {
                case '.':
                case '\'':
                    if (Is_BOL(self)) {
                        DoCommand(self,t,name,(c == '.'));
                        if ((cmd != NULL) && (strcmp(cmd,name) == 0))
                            return;
                    }
                    else
                        put(self,c);
                    break;
                case '\n':
                    if (!self->v_BlankLine)
                        self->v_InputLineCount++;

                    /* handle input trap from .it */

                    if (self->CurrentEnviron->NextInputTrap
                         && self->CurrentEnviron->InputTrapCmd
                         && (self->v_InputLineCount >= self->CurrentEnviron->NextInputTrap)) {
                        procedure cmd2 = (procedure)(long)hash_Lookup(self->Commands, self->CurrentEnviron->InputTrapCmd);
                        self->Nullarg[0] = self->CurrentEnviron->InputTrapCmd;
                        /* disarm first, so the command can arm it again */
                        self->CurrentEnviron->NextInputTrap = 0;
                        if (cmd2)
                            (*cmd2)(self,t,0,1,self->Nullarg);
                        self->Nullarg[0] = "";
                    }

                    self->v_BlankLine = TRUE;

                    /* handle no-fill mode here*/
                    if (self->CurrentEnviron->fill) {

                        if (Is_BOL(self)) {
                            DoBreak(self);
                            if (!self->CurrentDiversion->NoSpaceMode) {
                                put(self,'\n');
                                self->CurrentDiversion->OutputDone = 0;
                                self->v_MultiSpace = FALSE;
                            }
                        }
                        else {
                            if (!self->v_MultiSpace)
                                put(self,' ');
                            self->v_MultiSpace = TRUE;
                        }
                    }
                    else
                        put(self,c);
                    break;
                case ' ':
                case '\t':
                    /* handle no-fill mode here*/
                    if (self->CurrentEnviron->fill) {
                        if (!self->v_MultiSpace)
                            put(self,c);
                        self->v_MultiSpace = TRUE;
                    }
                    else
                        put(self,c);
                    break;
                default:
		    if (self->v_TblMode) {
			ung(self, c, t);
			InsertTbl(self, t);
			break;
		    }
                    self->v_BlankLine = FALSE;
                    self->v_MultiSpace = FALSE;
                    put(self,c);
                    break;
            }
        }
    }
}


/*  This is called if it is determined that the file has already
 *  been formatted.  It takes care of overstruck (bold) and underlines (italic)
 *  things that nroff likes to put in.
 */
#define M_PLAIN 1
#define M_BOLD 2
#define M_ITALIC 3
static int Setmode(struct rofftext *self, int oldmode, int newmode)
{
    char *font;
    if (oldmode == newmode) return oldmode;
    if (newmode == M_PLAIN) font = "typewriter";
    if (newmode == M_BOLD) font = "bold";
    if (newmode == M_ITALIC) font = "italic";
    self->CurrentEnviron->prevFont = self->CurrentEnviron->font;
    self->CurrentEnviron->font = font;
    self->CurrentEnviron->fontStyle = ChangeStyle(self,self->CurrentEnviron->fontStyle,font);
    return newmode;
}

static long ReadFormatted(struct rofftext *self, FILE *file, long id)
{
    int c, lastc;
    int mode = 0, newmode = M_PLAIN;
    mode = Setmode(self, mode, newmode);
    self->Input = topen(self,NULL,file,NULL);
    lastc = get(self,self->Input);
    while ((lastc != EOF) && (c = g(self,self->Input)) != EOF) {
	if (c != '\b') {
	    mode = Setmode(self, mode, newmode);
	    put(self, lastc);
	    lastc = c;
	    newmode = M_PLAIN;
	    continue;
	}
	c = g(self, self->Input);
	if (c == EOF) break;
	if (lastc == '_') {
	    newmode = M_ITALIC;
	    lastc = c;
	}
	else if (c == lastc) {
	    newmode =  M_BOLD;
	}
	else {
	    put(self, lastc);
	    newmode = M_PLAIN;
	    lastc = c;
	}
	    
    }
    put(self, lastc);
    put(self,'\n');
    CloseAllStyles(self);
    return dataobject_NOREADERROR;
}

static boolean istroff(FILE *fp)
{
    long pos;
    long textpos;
    int i;
    char line[250];
    int found = FALSE;
    if (fp == NULL) return TRUE;
    textpos = pos = ftell(fp);
    for (i = 0; i < 40; i++) {
	if (fgets(line, 250, fp) == NULL) break;
	if (strncmp(line, ". #", 3) == 0) {
	    textpos = ftell(fp);
	    continue;
	}
	if (line[0] == '.' || line[0] == '\'') {
	    found = TRUE;
	    break;
	}
    }
    if (found) fseek(fp, pos, 0);
    else fseek(fp, textpos, 0);
    return found;
}


#define PAGE_OTHER 0
#define PAGE_MAN 1
#define PAGE_MDOC 2

/* Tell a man(7) page from an mdoc(7) page by its first requests.  Blank
 * lines and comments are skipped; a page is mdoc when the first request
 * is .Dd, .Dt or .Os, and man when a .TH comes before any text.  The
 * stream is left where it was.  Streams that cannot seek are PAGE_OTHER.
 */
static int PageKind(FILE *fp)
{
    long pos;
    int i, kind = PAGE_OTHER;
    boolean first = TRUE;
    char line[250];

    if (fp == NULL) return PAGE_OTHER;
    pos = ftell(fp);
    if (pos < 0) return PAGE_OTHER;
    for (i = 0; i < 100; i++) {
	if (fgets(line, sizeof(line), fp) == NULL) break;
	if (line[0] == '\n' || line[0] == '\\' || strncmp(line, ".\\\"", 3) == 0
	     || strncmp(line, "'\\\"", 3) == 0 || strncmp(line, ". #", 3) == 0)
	    continue;
	if (line[0] != '.' && line[0] != '\'')
	    break;
	if ((strncmp(line, ".Dd", 3) == 0 || strncmp(line, ".Dt", 3) == 0
	      || strncmp(line, ".Os", 3) == 0)
	     && (line[3] == ' ' || line[3] == '\t' || line[3] == '\n')) {
	    if (first) kind = PAGE_MDOC;
	    break;
	}
	if (strncmp(line, ".TH", 3) == 0 && (line[3] == ' ' || line[3] == '\t')) {
	    kind = PAGE_MAN;
	    break;
	}
	first = FALSE;
    }
    fseek(fp, pos, 0);
    return kind;
}

/* Run mandoc -T man over the rest of fp and return a stream of its
 * output, or NULL if mandoc is not installed or fails.  The input and
 * the output go through temporary files that are removed at once, and
 * mandoc is started with an argument vector, never through a shell.
 */
static FILE * ConvertMdoc(FILE *fp)
{
    char inname[1100], outname[1100];
    char buf[8192];
    char *tmpdir = getenv("TMPDIR");
    char *argv[4];
    int infd, outfd, status = -1;
    size_t n;
    pid_t pid, r;
    FILE *result = NULL;
    long startpos = ftell(fp);
    struct stat st;

    if (tmpdir == NULL || *tmpdir == '\0' || strlen(tmpdir) > 1000)
	tmpdir = "/tmp";
    sprintf(inname, "%s/rofftext.XXXXXX", tmpdir);
    sprintf(outname, "%s/rofftext.XXXXXX", tmpdir);
    infd = mkstemp(inname);
    if (infd < 0) return NULL;
    outfd = mkstemp(outname);
    if (outfd < 0) {
	close(infd);
	unlink(inname);
	return NULL;
    }
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
	if (write(infd, buf, n) != (ssize_t)n) {
	    n = 0;
	    status = -2;
	    break;
	}
    }
    if (status == -1 && lseek(infd, 0L, SEEK_SET) == 0) {
	fflush(stdout);
	fflush(stderr);
	argv[0] = "mandoc";
	argv[1] = "-T";
	argv[2] = "man";
	argv[3] = NULL;
	pid = fork();
	if (pid == 0) {
	    int nullfd = open("/dev/null", O_WRONLY);
	    dup2(infd, 0);
	    dup2(outfd, 1);
	    if (nullfd >= 0) dup2(nullfd, 2);
	    execvp(argv[0], argv);
	    _exit(127);
	}
	if (pid > 0) {
	    while ((r = waitpid(pid, &status, 0)) < 0 && errno == EINTR)
		;
	    if (r < 0) status = -2;
	}
	else
	    status = -2;
    }
    if (status == 0 && fstat(outfd, &st) == 0 && st.st_size > 0
	 && lseek(outfd, 0L, SEEK_SET) == 0) {
	result = fdopen(outfd, "r");
	if (result != NULL)
	    outfd = -1;
    }
    close(infd);
    if (outfd >= 0) close(outfd);
    unlink(inname);
    unlink(outname);
    if (result == NULL && startpos >= 0)
	fseek(fp, startpos, 0);	/* give the page back unread */
    return result;
}

long rofftext__Read(struct rofftext *self, FILE *file, long id)
{
    procedure cmd;
    char **begin,**ptr;
    FILE *converted = NULL;
    int kind;

    if (file == NULL) {
        if ((self->filename != NULL) && (strcmp(self->filename,"-")==0))
            file = stdin;
        else
            fprintf(stderr,"rofftext: could not open input file\n");
    }

    if (! istroff(file)) return ReadFormatted(self, file, id);

    /* A man or mdoc page needs the man macros if nothing else was asked
       for (the help system names its own macro files); an mdoc page is
       first turned into man(7) by mandoc. */
    kind = PageKind(file);
    if (kind == PAGE_MDOC) {
	converted = ConvertMdoc(file);
	if (converted != NULL)
	    file = converted;
	else
	    fprintf(stderr, "rofftext: mandoc is missing or failed; reading the mdoc page without converting it\n");
    }
    if (kind != PAGE_OTHER && self->macrofile == NULL
	 && (self->inputfiles == NULL || *self->inputfiles == NULL))
	self->macrofile = TMACMANFILE;

    self->Input = topen(self,NULL,file,NULL);



    /* push input files in reverse order, so they will be read in sequence */

    if (self->inputfiles && *self->inputfiles) {
        for(begin = ptr = self->inputfiles;(*ptr != NULL);ptr++);
        for(ptr--;(ptr >= begin);ptr--) {
            if (strcmp(*ptr,"-")==0)
                tpush(self,self->Input,NULL,stdin,NULL,FALSE,NULL,NULL);
            else
                tpush(self,self->Input,*ptr,NULL,NULL,FALSE,NULL,NULL);
        }
    }

    if (self->macrofile) {
        tpush(self,self->Input,self->macrofile,NULL,NULL,FALSE,NULL,NULL);
    }

    /* scan until end of file */
    Scan(self,self->Input,NULL);

    if (glist_Size(self->EndMacros)>0) {
        struct trap *t;
        while(t = (struct trap *)glist_Pop(self->EndMacros)) {
            cmd = (procedure)(long)hash_Lookup(self->Commands,t->macro);
            self->Nullarg[0] = t->macro;
            if (cmd)
                (*cmd)(self,self->Input,0,1,self->Nullarg);
        }
    }
    Set_BOL(self);
    /* scan some more to process end macros */

    Scan(self,self->Input,NULL);

    put(self,'\n');
    CloseAllStyles(self);
    
#ifdef TROFF_TAGS_ENV
    Tag_fixup(self);
#endif /* TROFF_TAGS_ENV */
    
    if (converted != NULL)
	fclose(converted);
    return dataobject_NOREADERROR;
}

char * rofftext__ViewName(struct rofftext *self)
{
    return "textview";
}


boolean rofftext__InitializeClass(struct classheader *classID)
{
#ifdef DEBUGGING
    char *debval = (char *)getenv("ROFFDEBUG");
    if (debval != NULL)
	ROFFDEBUG = atoi(debval);
#endif /* DEBUGGING */
    return TRUE;
}

void rofftext__FinalizeObject(struct classheader *classID, struct rofftext *self)
{}




void rofftext__SetAttributes(struct rofftext *self, struct attributes *atts)
{
    super_SetAttributes(self,atts);


    while(atts!=NULL){
        DEBUG(1, (stderr,"Found attribute (%s)\n",atts->key));
        if (strncmp(atts->key,"filename",8) == 0) {
            self->filename = StrDup(atts->value.string);
        }
        else if(strncmp(atts->key,"rofftext-",9)==0){
            char    *key=atts->key+9;

            if (strcmp(key,"macrofile")==0) {
                self->macrofile = StrDup(atts->value.string);
            }
            else if (strcmp(key,"help-mode")==0) {
                self->HelpMode = atoi(atts->value.string);
            }
            else if (strcmp(key,"print-warnings")==0) {
                self->PrintWarnings = atoi(atts->value.string);
            }
            else if (strcmp(key,"be-bogus") == 0) {
                self->BeCompletelyBogus = atoi(atts->value.string);
            }
        }
        atts=atts->next;
    }
}


/***********************************************************************************/

/* nicked from text.c */

#define DATASTREAMVERSIONNUMBER 12

long rofftext__Write(struct rofftext *self, FILE *file, long writeID, int level)
{

    if (self->text->header.dataobject.writeID != writeID)  {
	self->text->header.dataobject.writeID = writeID;
        fprintf(file, "\\begindata{%s, %ld}\n", "text",
                 dataobject_UniqueID(&self->text->header.dataobject));
        fprintf(file, "\\textdsversion{%d}\n", DATASTREAMVERSIONNUMBER);

	if (self->text->styleSheet->templateName)
	    fprintf(file, "\\template{%s}\n", self->text->styleSheet->templateName);
	stylesheet_Write(self->text->styleSheet, file);
	rofftext_WriteSubString(self, 0, self->header.simpletext.length, file, TRUE);
        fprintf(file, "\\enddata{%s,%ld}\n", "text", self->text->header.dataobject.id);

	fflush(file);
    }
    return self->header.dataobject.id;
}



long rofftext__ReadRoffIntoText(struct classheader *classID, struct text *t, FILE *fp, long pos, char **resources)
{
    long cc;
    struct rofftext *r = rofftext_New();

    rofftext_SetInputFiles(r,resources);
    rofftext_SetInitialPos(r,pos);
    rofftext_SetText(r,t);
    cc = rofftext_Read(r,fp,0l);
    rofftext_Destroy(r);
    return cc;
}

void rofftext__SetText(struct rofftext *self, struct text *t)
{
    text_ReadTemplate(t,"roff",FALSE);
    self->stack->env = environment_GetEnclosing(t->rootEnvironment, 0L);
    self->stack->pos = environment_Eval(self->stack->env);
    self->text = t;
}

