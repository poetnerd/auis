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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/support/RCS/print.c,v 2.45 1993/12/07 19:32:17 gk5g Exp $";
#endif

/*#define DEBUG 1*/
#include <andrewos.h>
#include <class.h>
#include <ctype.h>
#include <util.h>

#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <view.ih>
#include <environ.ih>
#include <hash.ih>
#include <atom.ih>
#include <printdev.ih>

#include <print.eh>
static int ColorHash(char *key);
static boolean ParseHexColor(char *colbuffer, double *rval, double *gval, double *bval);
static long mystrtol16(char *p, char **pp);

extern char *XBaseDir(char *str);

static void SetPrinterType(char *printertype, size_t ptsize);

/* The following defaults are used by the print software */
#define print_INDEXTROFF 42424 /*   produce troff index */

static char *print_formatcommand,*print_printcommand,*print_previewcommand,*print_pscprintcommand;
static char *print_spoolpath,*print_spooldir,*print_printertype;

/* The following ifndefs allow these defines to be set from the site.h file 
  They should probably all be set from site.h, but the following allows for backward compatibility */

#ifdef CMU_ENV
#ifndef print_FORMATCOMMAND
#define print_FORMATCOMMAND "eqn -T$PRINTERTYPE /tmp/%s.n  | troff -T$PRINTERTYPE - |" 
#endif
#ifndef print_PRINTCOMMAND
#define print_PRINTCOMMAND " print -T dvi -O %s"  
#endif
#ifndef print_PSCPRINTCOMMAND
#define print_PSCPRINTCOMMAND " print -T native -O %s"  
#endif
#ifndef print_PREVIEWCOMMAND
#define print_PREVIEWCOMMAND " preview -o %s"  
#endif
#ifndef print_SPOOLPATH
#define print_SPOOLPATH "/afs/andrew.cmu.edu/common/printing/spool/" 
#endif
#ifndef print_SPOOLDIR
#define print_SPOOLDIR "plum" 
#endif
#ifndef print_PRINTERTYPE
#define print_PRINTERTYPE "psc" 
#endif
#else /* CMU_ENV */
#if 0 /*IBM032_ENV*/
#ifndef print_FORMATCOMMAND
#define print_FORMATCOMMAND "cat /tmp/%s.n | /usr/ibm/eqn | /usr/ibm/troff -T3812 -t |" /* overridden by the profile 'formatcommand' entry */
#endif
#ifndef print_PRINTCOMMAND
#define print_PRINTCOMMAND "/usr/ucb/lpr -n -Ppp; rm -f /tmp/%s.n; rm -f /tmp/%s.n.dvi "  /* if overridden by the profile 'printcommand' entry, the troff file (usually /tmp/%s.n) won't be automatically deleted . Overriding will also cause any print arguments passed to the print command to be  ignored. */
#endif
#ifndef print_PSCPRINTCOMMAND
#define print_PSCPRINTCOMMAND "/usr/ucb/lpr -Ppp; rm -f /tmp/%s.n; rm -f /tmp/%s.n.dvi "
#endif
#ifndef print_PREVIEWCOMMAND
#define print_PREVIEWCOMMAND " preview -o %s"  /* if overridden by the profile 'previewcommand' entry, the troff file (usually /tmp/%s.n) won't be automatically deleted  */
#endif
#ifndef print_SPOOLPATH
#define print_SPOOLPATH "/usr/spool/" /* overridden by the profile 'print.spoolpath' entry */
#endif
#ifndef print_SPOOLDIR
#define print_SPOOLDIR "pp" /* overridden by the environment variables, 'LPDEST', 'PRINTER' or the profile 'print.printer' entry */
#endif
#ifndef print_PRINTERTYPE
#define print_PRINTERTYPE "ibm3812" /* overridden by the contents of the file '.PrinterType' in the printer spool directory */
#endif
#else /* IBM032_ENV */
#ifdef EXPRES
#ifndef print_FORMATCOMMAND
#define print_FORMATCOMMAND "eqn -T$PRINTERTYPE /tmp/%s.n | troff -T$PRINTERTYPE - |" 
#endif
#ifndef print_PRINTCOMMAND
#define print_PRINTCOMMAND " lpr -n"  
#endif
#ifndef print_PSCPRINTCOMMAND
#define print_PSCPRINTCOMMAND " lpr"
#endif
#ifndef print_PREVIEWCOMMAND
#define print_PREVIEWCOMMAND " preview -o %s"  
#endif
#ifndef print_SPOOLPATH
#define print_SPOOLPATH "/usr/spool/" 
#endif
#ifndef print_SPOOLDIR
#define print_SPOOLDIR "lpr" 
#endif
#ifndef print_PRINTERTYPE
#define print_PRINTERTYPE "psc" 
#endif
#else /* EXPRES */
/* following ifndefs allow these to be set from the site.h file */
#ifndef print_FORMATCOMMAND
#define print_FORMATCOMMAND "eqn -T$PRINTERTYPE /tmp/%s.n  | troff -T$PRINTERTYPE - |" 
#endif
#ifndef print_PRINTCOMMAND
#define print_PRINTCOMMAND " lpr -n"  
#endif
#ifndef print_PSCPRINTCOMMAND
#define print_PSCPRINTCOMMAND " lpr"
#endif
#ifndef print_PREVIEWCOMMAND
#define print_PREVIEWCOMMAND " preview -o %s"  
#endif
#ifndef print_SPOOLPATH
#define print_SPOOLPATH "/usr/spool/" 
#endif
#ifndef print_SPOOLDIR
#define print_SPOOLDIR "lpr" 
#endif
#ifndef print_PRINTERTYPE
#define print_PRINTERTYPE "psc" 
#endif
#endif  /* EXPRES */
#endif /* IBM032_ENV */
#endif /* CMU_ENV */
/* The following strings are use for processing the ATK generated index */

#ifndef DIVERTPLAINTROFF
#define DIVERTPLAINTROFF " 2>&1 | sort +0f -2 +2n | indexpro"
#endif
#ifndef DIVERTPRINTTROFF
#define DIVERTPRINTTROFF " 2>&1 | sort +0f -2 +2n | indexpro | troff -ms -T$PRINTERTYPE"
#endif

static char hexchars[]="0123456789abcdef";
static long mystrtol16(char *p, char **pp)
{
    long result=0;
    char *h;
    while(*p && (h=index(hexchars, isupper(*p)?tolower(*p):*p))) {
	result<<=4;
	result+=(h-hexchars);
	p++;
    }
    *pp=p;
    return result;
}

/* Bounded string helpers.  AppendStr and InsertStr return 0 on success and
   -1 if the result would not fit in size bytes (the buffer is then left
   unchanged). */
static int AppendStr(char *buf, size_t size, char *s)
{
    size_t l = strlen(buf), n = strlen(s);
    if (l + n + 1 > size) return -1;
    memcpy(buf + l, s, n + 1);
    return 0;
}

static int InsertStr(char *buf, size_t size, char *pos, char *src)
{   /* inserts src at pos, which must lie inside buf */
    size_t l = strlen(buf), n = strlen(src);
    if (l + n + 1 > size) return -1;
    memmove(pos + n, pos, strlen(pos) + 1);
    memcpy(pos, src, n);
    return 0;
}

/* Copies fmt to dst, replacing each "%s" with arg and "%%" with "%".  Any
   other '%' sequence is copied literally.  Returns -1 on overflow. */
static int ExpandFormat(char *dst, size_t size, char *fmt, char *arg)
{
    size_t n = 0, alen = strlen(arg);
    while (*fmt) {
	if (fmt[0] == '%' && fmt[1] == 's') {
	    if (n + alen + 1 > size) return -1;
	    memcpy(dst + n, arg, alen);
	    n += alen;
	    fmt += 2;
	}
	else if (fmt[0] == '%' && fmt[1] == '%') {
	    if (n + 2 > size) return -1;
	    dst[n++] = '%';
	    fmt += 2;
	}
	else {
	    if (n + 2 > size) return -1;
	    dst[n++] = *fmt++;
	}
    }
    dst[n] = '\0';
    return 0;
}

/* Keeps [A-Za-z0-9._-]; every other byte becomes '_'.  Truncates to size-1. */
static void SanitizeName(char *dst, size_t size, char *src)
{
    size_t n = 0;
    for (; *src && n + 1 < size; src++) {
	unsigned char c = (unsigned char) *src;
	dst[n++] = (isalnum(c) || c == '.' || c == '_' || c == '-') ? c : '_';
    }
    dst[n] = '\0';
}

static char * shove(char *dest, size_t size, char *search, char *src)
{   /* shove the string src into dest after the string search; NULL if
       search is absent or the result would not fit */
    int searchlen;
    searchlen = strlen(search);
    while(*dest){
	if(*dest == *search && strncmp(dest,search,searchlen) == 0){
	    /* size is that of the start of dest's buffer; recompute from dest */
	    if (InsertStr(dest, size, dest + searchlen, src) != 0) return NULL;
	    return(dest);
	}
	dest++;
	size--;
    }
    return NULL;
}

/* Runs "sh -c cmd sh arg1 arg2" (arg1/arg2 become $1/$2).  If detach is
   true the command runs in a background process group with stdio on
   /dev/null and is started through a double fork, so it is never left as
   a zombie and no other child of this process is waited for.  Otherwise
   the command runs with inherited stdio and this call waits for that one
   child and returns its failure as -1. */
static int RunShell(char *cmd, char *arg1, char *arg2, boolean detach)
{
    char *argv[8];
    int na = 0, st;
    pid_t pid, pid2;

    argv[na++] = "sh";
    argv[na++] = "-c";
    argv[na++] = cmd;
    if (arg1) {
	argv[na++] = "sh";
	argv[na++] = arg1;
	argv[na++] = (arg2) ? arg2 : "";
    }
    argv[na] = NULL;

    pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
	if (detach) {
	    pid2 = fork();
	    if (pid2 < 0) _exit(1);
	    if (pid2 > 0) _exit(0);
	    {
		int fd;
		int numfds = getdtablesize();

		close(0);
		open("/dev/null", 2);
		dup2(0, 1);
		for (fd = 3; fd < numfds; fd++)
		    close(fd);
		NEWPGRP();
#if !SY_AIX221
		setpriority(PRIO_PGRP, getpid(), 10);
#endif /* #ifndef AIX */
	    }
	}
	execv("/bin/sh", argv);
	_exit(127);
    }
    while (waitpid(pid, &st, 0) < 0) {
	if (errno != EINTR) return -1;
    }
    if (detach) return 0;
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

/* ---- Print jobs: one current job at a time, drawing through a printdev ---- */

#define JOB_MAXCLEANUPS 64

struct printjob {
    struct printdev *dev;
    long physw, physh;		/* paper size in points, landscape applied */
    double scale;
    boolean inpage;
    long pages;
    int numcleanups;
    void (*cleanupfn[JOB_MAXCLEANUPS])(void *);
    void *cleanuprock[JOB_MAXCLEANUPS];
};

static struct printjob *currentjob = NULL;

struct papersize {
    char *name;
    long width, height;
};

static struct papersize papersizes[] = {
    {"letter", 612, 792},
    {"a4", 595, 842},
    {"legal", 612, 1008},
    {"a3", 842, 1190},
    {"a5", 420, 595},
    {"b4", 729, 1032},
    {"b5", 516, 729},
    {"folio", 612, 936},
    {"statement", 396, 612},
    {"executive", 540, 720},
    {"tabloid", 792, 1224},
    {"quarto", 610, 780},
    {"ledger", 1224, 792},
    {NULL, 612, 792}
};

/* Accepts a paper name ("a4") or "WxH" with an optional unit suffix:
   in (the default), cm, mm or pt.  Anything else gives Letter. */
static void ParsePaperSize(char *size, long *w, long *h)
{
    char buf[64], *p, *end;
    struct papersize *ps;
    double fw, fh, unit = 72.0;
    size_t i;

    for (i = 0; size[i] != '\0' && i < sizeof(buf) - 1; i++)
	buf[i] = isupper((unsigned char) size[i]) ? tolower((unsigned char) size[i]) : size[i];
    buf[i] = '\0';

    if (!isdigit((unsigned char) buf[0]) && buf[0] != '.') {
	for (ps = papersizes; ps->name != NULL; ps++)
	    if (strcmp(ps->name, buf) == 0)
		break;
	if (ps->name == NULL)
	    fprintf(stderr, "print: paper size '%s' is not known; using letter.\n", size);
	*w = ps->width;
	*h = ps->height;
	return;
    }
    fw = strtod(buf, &end);
    p = end;
    while (*p != '\0' && !isdigit((unsigned char) *p) && *p != '.')
	p++;
    fh = strtod(p, &end);
    if (end == p || fw <= 0.01 || fh <= 0.01) {
	fprintf(stderr, "print: paper size '%s' is not understood; using letter.\n", size);
	*w = 612;
	*h = 792;
	return;
    }
    if (strstr(end, "cm") != NULL)
	unit = 72.0 / 2.54;
    else if (strstr(end, "mm") != NULL)
	unit = 72.0 / 25.4;
    else if (strstr(end, "pt") != NULL)
	unit = 1.0;
    *w = (long) (fw * unit + 0.5);
    *h = (long) (fh * unit + 0.5);
}

/* Reasons insets were not printed in the current or last job: one entry
   per inset, its message strings shared by insets with the same reason. */
struct jobnote {
    void *who;
    char *one, *many;
};
static struct jobnote *jobnotes = NULL;
static long njobnotes = 0, maxjobnotes = 0;

void print__NoteUnprinted(struct classheader *ClassID, void *who, char *one, char *many)
{
    long i;
    struct jobnote *nn;

    if (one == NULL || many == NULL)
	return;
    for (i = 0; i < njobnotes; i++)
	if (jobnotes[i].who == who && strcmp(jobnotes[i].one, one) == 0)
	    return;
    if (njobnotes >= maxjobnotes) {
	long nc = maxjobnotes ? 2 * maxjobnotes : 8;

	nn = (struct jobnote *) realloc(jobnotes, nc * sizeof(struct jobnote));
	if (nn == NULL)
	    return;
	jobnotes = nn;
	maxjobnotes = nc;
    }
    jobnotes[njobnotes].who = who;
    jobnotes[njobnotes].one = one;
    jobnotes[njobnotes++].many = many;
}

char *print__JobNotes(struct classheader *ClassID)
{
    static char buf[1024];
    long i, j, n;
    size_t used = 0;

    buf[0] = '\0';
    for (i = 0; i < njobnotes; i++) {
	for (j = 0; j < i; j++)
	    if (strcmp(jobnotes[j].one, jobnotes[i].one) == 0)
		break;
	if (j < i)
	    continue;	/* this reason is already counted */
	for (n = 0, j = i; j < njobnotes; j++)
	    if (strcmp(jobnotes[j].one, jobnotes[i].one) == 0)
		n++;
	if (used < sizeof(buf))
	    used += snprintf(buf + used, sizeof(buf) - used, "%s%ld %s", used ? "; " : "", n,
			     n == 1 ? jobnotes[i].one : jobnotes[i].many);
    }
    return buf;
}

struct printdev *print__BeginJob(struct classheader *ClassID, struct view *v, int backend, char *filename, char *title)
{
    struct printjob *job;
    struct printdev *dev;
    char *papername;
    long pw, ph, scalepct;

    if (currentjob != NULL) {
	fprintf(stderr, "print: a print job is already in progress.\n");
	return NULL;
    }
    if (v == NULL || filename == NULL)
	return NULL;
    papername = (char *) view_GetPrintOption(v, atom_Intern("papersize"));
    ParsePaperSize(papername != NULL ? papername : "letter", &pw, &ph);
    if (view_GetPrintOption(v, atom_Intern("landscape"))) {
	long t = pw;
	pw = ph;
	ph = t;
    }
    scalepct = view_GetPrintOption(v, atom_Intern("scale"));

    dev = (struct printdev *) class_NewObject(backend == print_BACKENDPS ? "psdev" : "pdfdev");
    if (dev == NULL) {
	fprintf(stderr, "print: cannot load the %s output class.\n", backend == print_BACKENDPS ? "psdev" : "pdfdev");
	return NULL;
    }
    if (!printdev_Open(dev, filename, title != NULL ? title : "")) {
	printdev_Destroy(dev);
	return NULL;
    }
    job = (struct printjob *) calloc(1, sizeof(struct printjob));
    if (job == NULL) {
	printdev_Close(dev);
	printdev_Destroy(dev);
	return NULL;
    }
    job->dev = dev;
    job->physw = pw;
    job->physh = ph;
    job->scale = (scalepct > 1 && scalepct != 100) ? (double) scalepct / 100.0 : 1.0;
    currentjob = job;
    njobnotes = 0;
    return dev;
}

boolean print__NewPage(struct classheader *ClassID, long pagenum)
{
    struct printjob *job = currentjob;

    if (job == NULL)
	return FALSE;
    if (job->inpage)
	printdev_EndPage(job->dev);
    printdev_BeginPage(job->dev, job->physw, job->physh);
    if (job->scale != 1.0)
	printdev_Scale(job->dev, job->scale, job->scale);
    job->inpage = TRUE;
    job->pages++;
    return TRUE;
}

boolean print__EndJob(struct classheader *ClassID)
{
    struct printjob *job = currentjob;
    boolean ok;
    int i;

    if (job == NULL)
	return FALSE;
    if (job->inpage)
	printdev_EndPage(job->dev);
    ok = printdev_Close(job->dev);
    printdev_Destroy(job->dev);
    currentjob = NULL;
    for (i = job->numcleanups - 1; i >= 0; i--)
	(*job->cleanupfn[i])(job->cleanuprock[i]);
    free(job);
    return ok;
}

void print__GetPageSize(struct classheader *ClassID, long *w, long *h)
{
    struct printjob *job = currentjob;

    if (job == NULL) {
	*w = 612;
	*h = 792;
	return;
    }
    *w = (long) ((double) job->physw / job->scale);
    *h = (long) ((double) job->physh / job->scale);
}

long print__PageCount(struct classheader *ClassID)
{
    return currentjob != NULL ? currentjob->pages : 0;
}

void print__RegisterCleanup(struct classheader *ClassID, void (*func)(void *rock), void *rock)
{
    struct printjob *job = currentjob;

    if (job == NULL || job->numcleanups >= JOB_MAXCLEANUPS) {
	/* No job to defer to: run it now so nothing leaks. */
	(*func)(rock);
	return;
    }
    job->cleanupfn[job->numcleanups] = func;
    job->cleanuprock[job->numcleanups] = rock;
    job->numcleanups++;
}

/* True if an executable named "troff" is on PATH. */
static boolean TroffOnPath(void)
{
    char *path = getenv("PATH"), *dir, *copy;
    char file[1024];
    boolean found = FALSE;

    if (path == NULL)
	return FALSE;
    copy = strdup(path);
    if (copy == NULL)
	return FALSE;
    for (dir = copy; dir != NULL && !found; ) {
	char *colon = strchr(dir, ':');

	if (colon != NULL)
	    *colon = '\0';
	snprintf(file, sizeof(file), "%s/troff", *dir != '\0' ? dir : ".");
	if (access(file, X_OK) == 0)
	    found = TRUE;
	dir = (colon != NULL) ? colon + 1 : NULL;
    }
    free(copy);
    return found;
}

/* Prints v as PDF and hands the file to the print or preview command.
   Returns 0, -1 (failure) or print_NOPAGES. */
static int ProcessViewPDF(struct view *v, int mode, int dofork, char *base, char *prarg)
{
    char tmpname[512];
    struct printdev *dev;
    long pagew, pageh, pages;
    int fd, result;
    boolean ok;

    snprintf(tmpname, sizeof(tmpname), "/tmp/%s.XXXXXX.pdf", base);
    if ((fd = mkstemps(tmpname, 4)) < 0)
	return -1;
    close(fd);
    dev = print_BeginJob(v, print_BACKENDPDF, tmpname, base);
    if (dev == NULL) {
	unlink(tmpname);
	return -1;
    }
    print_GetPageSize(&pagew, &pageh);
    view_PrintDevDoc(v, dev, pagew, pageh);
    pages = print_PageCount();
    ok = print_EndJob();
    if (!ok) {
	fprintf(stderr, "print: could not write the PDF file.\n");
	unlink(tmpname);
	return -1;
    }
    if (pages == 0) {
	unlink(tmpname);
	return print_NOPAGES;
    }
    result = print_ProcessPDF(tmpname, mode, dofork, prarg, TRUE);
    if (result != 0)
	unlink(tmpname);
    return result;
}

int print__ProcessView(struct classheader *classID, struct view *v, int print, int dofork, char *DocumentName, char *prarg)
{
    /*  Mostly Gosling Code from PrintDoc in BE 1's BasicIO.c */
    char    PrintCommandFormat[2048];
    char    PrintCommand[4096];
    char    tname[2048];
    char    tmpname[512];
    char    base[128];
    char    dname[256];
    char   *p,*pp;
    char   *q;
    FILE  *outf;
    char pt[128] ;
    int fd;
    size_t n;
    if(environ_Get("troffpostprocessor"))
	environ_Delete("troffpostprocessor");
    SetPrinterType(pt, sizeof(pt));
    if(print == print_PRINTPOSTSCRIPT && strcmp(pt,"psc") != 0 && strcmp(pt,"postscript") != 0){
	return (-1);
    }
    base[0] = '\0';
    if (DocumentName != NULL && *DocumentName != '\0') {
	p = rindex(DocumentName, '/');
	p = (p == 0) ? DocumentName
	    : p + 1;
	SanitizeName(base, 101, p);
    }
    if (base[0] == '\0')
	sprintf(base, "%ld", (long) getpid());

    if (print == print_PRINTPDF || print == print_PREVIEWPDF ||
	print == print_PRINTAUTO || print == print_PREVIEWAUTO) {
	boolean preview = (print == print_PREVIEWPDF || print == print_PREVIEWAUTO);
	boolean autom = (print == print_PRINTAUTO || print == print_PREVIEWAUTO);
	char *method = autom ? environ_GetProfile("PrintMethod") : "pdf";
	int rc = print_NOPAGES;

	if (method == NULL || *method == '\0')
	    method = "auto";
	if (strcmp(method, "troff") != 0) {
	    rc = ProcessViewPDF(v, preview ? print_PREVIEWPDF : print_PRINTPDF,
				dofork, base, prarg);
	    if (rc != print_NOPAGES || !autom || strcmp(method, "auto") != 0 || !TroffOnPath())
		return rc;
	}
	/* Fall through to the troff path. */
	print = preview ? print_PREVIEWTROFF : print_PRINTTROFF;
    }

    /* Create the intermediate file securely; the unique base name derived
       from it is what the "%s" in the configured commands expands to. */
    snprintf(tmpname, sizeof(tmpname), "/tmp/%s.XXXXXX.n", base);
    if ((fd = mkstemps(tmpname, 2)) < 0) return(-1);
    if ((outf = fdopen(fd, "w")) == 0) {
	close(fd);
	unlink(tmpname);
	return(-1);
    }
    n = strlen(tmpname + 5) - 2;
    memcpy(dname, tmpname + 5, n);
    dname[n] = '\0';

    if(print == print_PRINTPOSTSCRIPT)
	view_Print(v,outf,"PostScript","PostScript",1);
    else 
	view_Print(v,outf,"troff","PostScript",1);
    fclose(outf);
    PrintCommandFormat[0] = '\0';
    if (AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), print_formatcommand) != 0)
	goto overflow;
    if((q = environ_Get("TroffArgs")) != NULL){
	if(*q != '\0' && q[strlen(q) - 1] != ' '){
	    if (snprintf(PrintCommand, sizeof(PrintCommand), "%s ", q) >= (int) sizeof(PrintCommand))
		goto overflow;
	    q = PrintCommand;
	}
	if (shove(PrintCommandFormat,sizeof(PrintCommandFormat),"troff ",q) == NULL && strstr(PrintCommandFormat, "troff ") != NULL)
	    goto overflow;
    }
    
    if(print == print_INDEXTROFF || (q = environ_Get("IndexOnly")) != NULL){
	/* Set up troff so it only produces the error output,
	 this containts the indexinformation which is them piped through
	 an external program that processes it and pipes it through 
	 another troff process whose output ends up back in the pipe
	 set up by this command */
	if(shove(PrintCommandFormat,sizeof(PrintCommandFormat),"troff ","-z ") == NULL){
	    fprintf(stderr,"Can't process index without troff\n");
	    fflush(stderr);
	}
	else {
	    q = rindex(PrintCommandFormat,'|');
	    if(q != NULL){
		if(print == print_INDEXTROFF){
		    *q = '\0';
		    if (AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), DIVERTPLAINTROFF) != 0)
			goto overflow;
		}
		else {
		    if (InsertStr(PrintCommandFormat, sizeof(PrintCommandFormat), q, DIVERTPRINTTROFF) != 0)
			goto overflow;
		}
	    }
	}
    }
    else if((q = environ_Get("troffpostprocessor")) != NULL){
	char pbuf[4096],*ppp,fbuf[2048];
	if (ExpandFormat(fbuf,sizeof(fbuf),print_formatcommand,dname) != 0)
	    goto overflow;
	for(ppp = fbuf + strlen(fbuf); ppp > fbuf; ppp--)
	      if(*ppp == '|') {*ppp = '\0'; break;}
	if(shove(fbuf,sizeof(fbuf),"troff ","-z ") == NULL){
	    fprintf(stderr,"Can't process cross references without troff\n");
	    fflush(stderr);
	}
	else {
	    if (snprintf(pbuf,sizeof(pbuf),"%s %s \"%s\"",q,tmpname,fbuf) >= (int) sizeof(pbuf))
		goto overflow;
	    system(pbuf);
	}
    }
    /* dname holds only [A-Za-z0-9._-], so it needs no shell quoting. */
    p = &PrintCommandFormat[strlen(PrintCommandFormat)];
    if(print == print_INDEXTROFF){
    }	
    else switch(print){	
	case print_PREVIEWTROFF:
	    /* Preview Command */
	    q = (char *) environ_GetProfile("previewcommand");
	    if (q == 0){
		n = snprintf(tname,sizeof(tname),"%s",print_previewcommand);
		if (n >= sizeof(tname)) goto overflow;
		q = tname;
	    }
	    if (AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), q) != 0)
		goto overflow;
	    break;
	case print_PREVIEWPOSTSCRIPT:
	    /* unimplemented */
	    unlink(tmpname);
	    return -1;
	case print_PRINTTROFF:
	case print_PRINTPOSTSCRIPT:
	default:
	    /* Print Command */
	    pp = (print == print_PRINTPOSTSCRIPT)? "pscprintcommand" : "printcommand";
	    q = (char *) environ_GetProfile(pp);
	    if (q == 0){
		pp =  (print == print_PRINTPOSTSCRIPT) ? print_pscprintcommand : print_printcommand ;
		if(prarg == NULL || *prarg == '\0'){
		    n = snprintf(tname,sizeof(tname),"%s",pp);
		}
		else {
		    if(dofork)
			n = snprintf(tname,sizeof(tname),"%s %s",pp,prarg);
		    else
			n = snprintf(tname,sizeof(tname),"%s \"%s\"",pp,prarg);
		}
		if (n >= sizeof(tname)) goto overflow;
		q = tname;
	    }
	    if (AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), q) != 0)
		goto overflow;
	    break;
    }
    (void) p;
    if (dofork && print != print_INDEXTROFF) {
	/* A forked job owns the temp file whatever the command's origin
	   (config default or profile), so it always removes it.  tmpname
	   holds only [A-Za-z0-9._/-]. */
	if (AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), "; rm -f \"") != 0 ||
	    AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), tmpname) != 0 ||
	    AppendStr(PrintCommandFormat, sizeof(PrintCommandFormat), "\"") != 0)
	    goto overflow;
    }
    if (ExpandFormat(PrintCommand, sizeof(PrintCommand), PrintCommandFormat, dname) != 0)
	goto overflow;
    if (dofork) {
	if (RunShell(PrintCommand, NULL, NULL, TRUE) != 0) {
	    unlink(tmpname);
	    return(-1);
	}
    }
    else  {
	FILE *temp,*popen();
#if SY_AIX221 || SY_AIX12 || SY_AIX31 || SY_U54
	signal(SIGCLD, SIG_DFL);
#endif
	if ((temp = popen(PrintCommand, "w")))  {
	    if (pclose(temp))  {
		fprintf(stderr, "Print request using the command:\n");
		fprintf(stderr, "\t%s\n", PrintCommand);
		fprintf(stderr, "probably did not complete due - returned the\n");
		fprintf(stderr, "following error message:\n\t");
		perror("");
		unlink(tmpname);
		return(-1);
	    }
	}
	else {
	    fprintf(stderr,"Could not execute the following print command:\n");
	    fprintf(stderr,"\t%s\n", PrintCommand);
	    unlink(tmpname);
	    return(-1);
	}
	unlink(tmpname);
    }
    return(0);
overflow:
    fprintf(stderr, "Print command is too long; print request abandoned.\n");
    unlink(tmpname);
    return(-1);
}

static void SetPrinterType(char *printertype, size_t ptsize)
 {
    char   *RealSpoolDir = NULL;
    static char TempSpoolDir[1000];
    static char SpoolPathBuf[1000];
    char typefile[1100];
    struct stat buf;
    char *cp;
    char currentprinter[256];
    char *SpoolPath = print_spoolpath;
    char *str;

    cp = (char *) environ_Get("LPDEST");
    if (cp == NULL)
  	cp = (char *) environ_Get("PRINTER");
    if (cp == NULL)
        cp = environ_GetProfile("print.printer");
    if (cp == NULL)
        cp = environ_GetProfile("print.spooldir");
    snprintf(currentprinter, sizeof(currentprinter), "%s", (cp) ? cp : print_spooldir);
    
    str = environ_GetProfile("print.spoolpath");
    if (str)  {
	snprintf(SpoolPathBuf, sizeof(SpoolPathBuf), "%s", str);
	SpoolPath = SpoolPathBuf;
    }
    
    if (index(currentprinter, '/') != 0) {
	if (stat(currentprinter, &buf) == 0)
	    RealSpoolDir = currentprinter;
    }
    else {
    
     /* Look at SpoolPath to find the right currentprinter */
    
	char   *p;
	char   *r;
	size_t plen = strlen(currentprinter);

	r = TempSpoolDir;
	p = SpoolPath;
	while (1) {
	    if (*p == '\0' || *p == ':') {
		if (r != TempSpoolDir) {
		    if ((r - TempSpoolDir) + 1 + plen + 1 <= sizeof(TempSpoolDir)) {
			*r++ = '/';
			strcpy(r, currentprinter);
			if (stat(TempSpoolDir, &buf) == 0) {
			
			 /* Found a spool directory */
			
			    RealSpoolDir = TempSpoolDir;
			    break;
			}
		    }
		    r = TempSpoolDir;
		}
		if (*p == '\0')
		    break;
	    }
	    else
		if (r != TempSpoolDir || *p != ' ') {
		    if ((size_t)(r - TempSpoolDir) < sizeof(TempSpoolDir) - 1)
			*r++ = *p;
		}
	    p++;
	}
    }

    if (RealSpoolDir) {
	FILE *tfile;
	char line[256];
	char *t;

	snprintf(typefile, sizeof(typefile), "%s/.PrinterType", RealSpoolDir);
	if ((tfile = fopen(typefile, "r")))  {
	    t = fgets(line, sizeof(line), tfile);
	    fclose (tfile);
	    if (t != NULL) {
		while (*t == ' ' || *t == '\t') t++;
		{
		    char *e = t;
		    while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r') e++;
		    *e = '\0';
		}
		if (*t != '\0' && strlen(t) < ptsize) {
		    strcpy(printertype, t);
		    environ_Put("PRINTERTYPE", printertype);
		    return;
		}
	    }
	}
    }
    environ_Put("PRINTERTYPE", print_printertype);
    snprintf(printertype, ptsize, "%s", print_printertype);
}

static char *PDFCommandTemplate(int mode)
{
    static char cmd[1024];
    char *key = (mode == print_PREVIEWPDF) ? "PDFPreviewCommand" : "PDFPrintCommand";
    char *q = environ_GetProfile(key);

    if (q == NULL || *q == '\0')
	q = environ_GetConfiguration(key);
    if (q != NULL && *q != '\0') {
	snprintf(cmd, sizeof(cmd), "%s", q);
	return cmd;
    }
    if (mode == print_PREVIEWPDF) {
#ifdef __APPLE__
	snprintf(cmd, sizeof(cmd), "open");
#else
	snprintf(cmd, sizeof(cmd), "xdg-open");
#endif
	return cmd;
    }
    q = environ_Get("LPDEST");
    if (q == NULL || *q == '\0')
	q = environ_Get("PRINTER");
    snprintf(cmd, sizeof(cmd), "lpr");
    if (q != NULL && *q != '\0') {
	char *c;
	for (c = q; *c; c++)
	    if (!(isalnum((unsigned char) *c) || *c == '.' || *c == '_' ||
		  *c == '@' || *c == ':' || *c == '/' || *c == '-'))
		break;
	if (*c == '\0' && strlen(q) < 200)
	    snprintf(cmd, sizeof(cmd), "lpr -P %s", q);
    }
    return cmd;
}

char * print__GetPDFCmd(struct classheader *ClassID, int mode)
{
    return PDFCommandTemplate(mode);
}

int print__ProcessPDF(struct classheader *ClassID, char *pdffile, int mode, int dofork, char *prarg, boolean removewhendone)
{
    char cmd[2048];
    char *t, *c;
    size_t n = 0;
    boolean hasfile = FALSE;

    if (mode != print_PRINTPDF && mode != print_PREVIEWPDF) return -1;
    if (pdffile == NULL || *pdffile == '\0' || access(pdffile, R_OK) != 0) {
	fprintf(stderr, "print: cannot read PDF file %s\n", pdffile ? pdffile : "(null)");
	return -1;
    }
    if (prarg != NULL && (*prarg == '\0' || mode != print_PRINTPDF))
	prarg = NULL;

    /* Build the shell text.  The file is $1 and extra print options are $2,
       so neither is ever spliced into the command text. */
    t = PDFCommandTemplate(mode);
    for (c = t; *c; c++) {
	if (c[0] == '%' && c[1] == 's') {
	    if (n + 5 >= sizeof(cmd)) return -1;
	    memcpy(cmd + n, "\"$1\"", 4);
	    n += 4;
	    c++;
	    hasfile = TRUE;
	}
	else if (c[0] == '%' && c[1] == '%') {
	    if (n + 2 >= sizeof(cmd)) return -1;
	    cmd[n++] = '%';
	    c++;
	}
	else {
	    if (n + 2 >= sizeof(cmd)) return -1;
	    cmd[n++] = *c;
	}
    }
    cmd[n] = '\0';
    if (!hasfile) {
	if (AppendStr(cmd, sizeof(cmd), prarg ? " $2 \"$1\"" : " \"$1\"") != 0) return -1;
    }
    if (removewhendone && mode == print_PRINTPDF) {
	if (AppendStr(cmd, sizeof(cmd), "; s=$?; rm -f -- \"$1\"; exit $s") != 0) return -1;
    }
    return RunShell(cmd, pdffile, prarg, (boolean) (dofork != 0));
}

char * print__GetPrintCmd(struct classheader *ClassID, int print)
{
    char *q;
    switch(print){
	case print_PREVIEWTROFF:
	    if((q = (char *) environ_GetProfile("previewcommand")) != NULL)
		return q;
	    return print_previewcommand;
	case print_PREVIEWPOSTSCRIPT:
	    /* unimplemented */
	    return NULL;
	case print_PRINTPOSTSCRIPT:
	    if((q = (char *) environ_GetProfile("pscprintcommand")) != NULL) return q;
	    return print_pscprintcommand;
	case print_PRINTTROFF:
	default:
	    if((q = (char *) environ_GetProfile("printcommand")) != NULL) return q;
	    return print_printcommand;
    }
}

boolean print__InitializeClass(struct classheader *ClassID)
{
    char *foo;
    if((foo =environ_GetConfiguration("printcommand")) == NULL)
	print_printcommand = print_PRINTCOMMAND;
    else{
	print_printcommand = malloc(strlen(foo) + 1);
	strcpy(print_printcommand,foo);
    }
    if((foo =environ_GetConfiguration("previewcommand")) == NULL)
	print_previewcommand = print_PREVIEWCOMMAND;
    else{
	print_previewcommand = malloc(strlen(foo) + 1);
	strcpy(print_previewcommand,foo);
    }
    if(((foo = (char *) environ_GetProfile("formatcommand")) != NULL) ||
	((foo =environ_GetConfiguration("formatcommand")) != NULL)){
	print_formatcommand = malloc(strlen(foo) + 1);
	strcpy(print_formatcommand,foo);
    }
    else print_formatcommand = print_FORMATCOMMAND;
    if((foo =environ_GetConfiguration("pscprintcommand")) == NULL)
	print_pscprintcommand = print_PSCPRINTCOMMAND;
    else{
	print_pscprintcommand = malloc(strlen(foo) + 1);
	strcpy(print_pscprintcommand,foo);
    }
    if((foo =environ_GetConfiguration("spoolpath")) == NULL)
	print_spoolpath = print_SPOOLPATH;
    else{
	print_spoolpath = malloc(strlen(foo) + 1);
	strcpy(print_spoolpath,foo);
    }
    if((foo =environ_GetConfiguration("printer")) == NULL &&
       (foo =environ_GetConfiguration("spooldir")) == NULL)
	print_spooldir = print_SPOOLDIR;
    else{
	print_spooldir = malloc(strlen(foo) + 1);
	strcpy(print_spooldir,foo);
    }
    if((foo =environ_GetConfiguration("printertype")) == NULL)
	print_printertype = print_PRINTERTYPE;
    else{
	print_printertype = malloc(strlen(foo) + 1);
	strcpy(print_printertype,foo);
    }
    return TRUE;
}

static int SavedKey;

static int ColorHash(char *key)
{
    return SavedKey;
}

/* helper function for print__LookUpColor(). rval, gval, bval must be nonNULL, and have undefined values if FALSE is returned. The contents of colbuffer get hacked up. */
static boolean ParseHexColor(char *colbuffer, double *rval, double *gval, double *bval)
{
    int ix, jx;
    long val;
    char *cx;
    double divval;

    ix = strlen(colbuffer);
    switch (ix) {
	case 3:
	    divval = 15.0;
	    break;
	case 6:
	    divval = 255.0;
	    break;
	case 9:
	    divval = 4095.0;
	    break;
	case 12:
	    divval = 65535.0;
	    break;
	default:
	    return FALSE;
    }

    /* the following is kind of icky, but saves space and time. */
    jx = ix/3;

    colbuffer[jx*3] = '\0';
    val = mystrtol16(colbuffer+jx*2, &cx);
    if (cx!=colbuffer+jx*3) return FALSE;
    *bval = (double)val / divval;

    colbuffer[jx*2] = '\0';
    val = mystrtol16(colbuffer+jx*1, &cx);
    if (cx!=colbuffer+jx*2) return FALSE;
    *gval = (double)val / divval;

    colbuffer[jx*1] = '\0';
    val = mystrtol16(colbuffer+jx*0, &cx);
    if (cx!=colbuffer+jx*1) return FALSE;
    *rval = (double)val / divval;

    return TRUE;
}

/* this takes the color colname and figures out its color components (red, green, blue.) The color name matching is not case-sensitive.
If the color is found, the procedure will return TRUE; the three values are returned in *rval, *gval, *bval. Each will be a real number from 0 (black) to 1 (full intensity). 
If the color is not found, the procedure will return FALSE, and *rval, *gval, *bval will each be set to 0 (pure black.) 
Any or all of rval, gval, bval may be NULL if you don't care about that component. */
boolean print__LookUpColor(struct classheader *ClassID, char *colname, double *rval, double *gval, double *bval)
{
#define NUMBASICCOLORS (2)
    struct basic_colors_t {
	char *name;
	double r, g, b;
    };
    struct hash_colors_t {
	boolean found;
	double r, g, b;
    };

    /* basic_colors are a bunch of colors so common that we can assume their values. */
    static struct basic_colors_t basic_colors[NUMBASICCOLORS] = {
	{"black",   0.0, 0.0, 0.0},
	{"white",   1.0, 1.0, 1.0}
    };

    static struct hash *htbl = NULL;

    int ix;
    int key;
    char lowercolor[128];
    char colbuffer[128];
    char *cx, *dx;
    struct hash_colors_t *colv;
    int rtmp, gtmp, btmp;
    FILE *fc;

    if (!colname || colname[0]=='\0') {
	if (rval) *rval = 0.0;
	if (gval) *gval = 0.0;
	if (bval) *bval = 0.0;
	return FALSE;
    }

    for (ix=0; ix<NUMBASICCOLORS; ix++) {
	if (FoldedEQ(colname, basic_colors[ix].name)) {
	    if (rval) *rval = basic_colors[ix].r;
	    if (gval) *gval = basic_colors[ix].g;
	    if (bval) *bval = basic_colors[ix].b;
	    return TRUE;
	}
    }

    if (!htbl) {
	htbl = hash_New();
	hash_SetHash(htbl, ColorHash);
    }

    /* generate hash key and lowercase version of name */
    key = 0;
    for (cx = colname, dx = lowercolor; 
	  *cx && dx - lowercolor < sizeof(lowercolor)-1; 
	  cx++) {
	*dx = (isupper(*cx)) ? tolower(*cx) : *cx;
	key += *dx++;
    }
    *dx = '\0';

    SavedKey = key % hash_BUCKETS;

    colv = (struct hash_colors_t *)hash_Lookup(htbl, lowercolor);
    if (colv == NULL) {
	/* find color in rgb.txt */
	colv = (struct hash_colors_t *)malloc(sizeof(struct hash_colors_t));
	colv->found = TRUE;

	if (lowercolor[0]=='#') {
	    strcpy(colbuffer, lowercolor+1);
	    ix = ParseHexColor(colbuffer, &colv->r, &colv->g, &colv->b);
	    if (!ix) {
		colv->r = 0.0;
		colv->g = 0.0;
		colv->b = 0.0;		
		colv->found = FALSE;
	    }
	    hash_Store(htbl, lowercolor, colv);
	}
	else {
	    {
		/* the X distribution's colour file; where it lives varies */
		static char *rgbpaths[] = {
		    "/opt/X11/share/X11/rgb.txt",
		    "/usr/share/X11/rgb.txt",
		    "/usr/X11R6/lib/X11/rgb.txt",
		    NULL
		};
		int pi;

		fc = fopen(XBaseDir("/lib/X11/rgb.txt"), "r");
		for (pi = 0; fc == NULL && rgbpaths[pi] != NULL; pi++)
		    fc = fopen(rgbpaths[pi], "r");
	    }
	    if (fc) while (fscanf(fc, " %d %d %d %[^\n]\n", 
				  &rtmp, &gtmp, &btmp, colbuffer) == 4) {
		if (FoldedEQ(colbuffer,  colname))
		    break;
	    }
	    if (fc == NULL || feof(fc)) {
		/* default:  black */
		rtmp = 0, gtmp = 0, btmp = 0; 
		colv->found = FALSE;
	    }  
	    if (fc) fclose(fc);

	    /* save color in hash table */
	    colv->r = (double)rtmp / 255.0;
	    colv->g = (double)gtmp / 255.0;
	    colv->b = (double)btmp / 255.0;		
	    hash_Store(htbl, lowercolor, colv);
	}
    }

    /* extract color numbers from *colv */
    if (rval) *rval = colv->r;
    if (gval) *gval = colv->g;
    if (bval) *bval = colv->b;
    return colv->found;
}
