/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
*Permission to use, copy, modify, and distribute this software and its 
*documentation for any purpose is hereby granted without fee, 
*provided that the above copyright notice appear in all copies and that 
*both that copyright notice, this permission notice, and the following 
*disclaimer appear in supporting documentation, and that the names of 
*IBM, Carnegie Mellon University, and other copyright holders, not be 
*used in advertising or publicity pertaining to distribution of the software 
*without specific, written prior permission.
*
*IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
*DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
*ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
*SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
*BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
*DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
*WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
*ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
*OF THIS SOFTWARE.
* $
*/


 

/* The following defines are to be used as the second argument to print_ProcessView 
	or the first argument to GetPrintCmd */

#define print_PRINTPOSTSCRIPT 129 /*  send postscript directly to printer */
#define print_PREVIEWPOSTSCRIPT  128 /* preview postscript */
#define print_PREVIEWPDF 3	/* hand a finished PDF file to the preview command */
#define print_PRINTPDF 2	/* hand a finished PDF file to the print command */
#define print_PRINTTROFF 1	/* send through troff and print  (default) */
#define print_PREVIEWTROFF 0	/* send through troff and preview */

struct printdev;

#define print_BACKENDPDF 0	/* BeginJob backends */
#define print_BACKENDPS 1
#define print_PRINTAUTO 4	/* ProcessView: PDF or troff as the PrintMethod preference says */
#define print_PREVIEWAUTO 5
#define print_NOPAGES (-2)	/* ProcessView result: the view printed no pages */
#define print_UsualPageNumbering (-32767)	/* NewPage: number pages by ordinal */

package print {
classprocedures:
    ProcessView(struct view *v,int print,int dofork,char *DocumentName,char *prarg) returns int;
    InitializeClass() returns boolean;
    GetPrintCmd(int print) returns char *;
    LookUpColor(char *name, double *rval, double *gval, double *bval) returns boolean;
    GetPDFCmd(int mode) returns char *;
    ProcessPDF(char *pdffile, int mode, int dofork, char *prarg, boolean removewhendone) returns int;
    BeginJob(struct view *v, int backend, char *filename, char *title) returns struct printdev *;
    NewPage(long pagenum) returns boolean;
    EndJob() returns boolean;
    GetPageSize(long *w, long *h);
    PageCount() returns long;
    RegisterCleanup(void (*func)(void *rock), void *rock);
    /* An inset that drew a placeholder can say why, for the person
       printing: who identifies the inset (counted once per job however
       often it is drawn), one and many are the message after the count,
       e.g. "PostScript inset not printed: ..." / "PostScript insets not
       printed: ...". JobNotes gives "N message" for each kind noted
       since the last BeginJob, joined by "; ", or "" if none. */
    NoteUnprinted(void *who, char *one, char *many);
    JobNotes() returns char *;
};
