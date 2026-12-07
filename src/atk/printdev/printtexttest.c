/* printtexttest: standalone driver for printing text documents.
   Reads ATK datastream files (.ez, .help), prints each through the print
   package and textview's PrintDevDoc to PDF and PostScript, and writes
   the document's characters to <name>.expected for a text comparison.

   Usage:  printtexttest.test outdir file...
	   printtexttest.test -rect outdir file
           printtexttest.test -eq outdir eqfile...
   The -rect form prints the file's text into a 300 x 200 point
   rectangle on one page, through PrintDevRect, and reports
   DesiredPrintSize.

   Run it with SOURCE_DATE_EPOCH set so output is reproducible. No
   display is opened; the .do files for printdev, print, text and
   textview must be installed under $ANDREWDIR/dlib/atk. Prints PASS or
   FAIL for each check and exits 1 if any failed. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <andrewos.h>
#include <class.h>
#include <view.ih>
#include <dataobj.ih>
#include <atom.ih>
#include <print.ih>
#include <printdev.ih>
#include <text.ih>
#include <printfont.ih>
#include <envrment.ih>
#include <style.ih>
#include <viewref.ih>
#include <fnote.ih>

extern char *AndrewDir(char *str);

static int failures = 0;
static char *outdir;

static void Check(int ok, char *what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
	failures++;
}

static char *BaseName(char *path)
{
    char *p = strrchr(path, '/');
    return p ? p + 1 : path;
}

/* the file's name without its last suffix */
static void Stem(char *path, char *buf, size_t n)
{
    char *dot;

    snprintf(buf, n, "%s", BaseName(path));
    dot = strrchr(buf, '.');
    if (dot != NULL)
	*dot = '\0';
}

static struct text *ReadText(char *path)
{
    FILE *f = fopen(path, "r");
    char line[512], name[64], *p, *q;
    long id;
    struct text *t;

    if (f == NULL)
	return NULL;
    if (fgets(line, sizeof(line), f) == NULL || strncmp(line, "\\begindata{", 11) != 0) {
	fclose(f);
	return NULL;
    }
    p = line + 11;
    q = strchr(p, ',');
    if (q == NULL || (size_t) (q - p) >= sizeof(name)) {
	fclose(f);
	return NULL;
    }
    memcpy(name, p, (size_t) (q - p));
    name[q - p] = '\0';
    id = strtol(q + 1, NULL, 10);
    t = (struct text *) class_NewObject(name);
    if (t != NULL && dataobject_Read((struct dataobject *) t, f, id) != dataobject_NOREADERROR) {
	fprintf(stderr, "printtexttest: cannot read %s\n", path);
	t = NULL;
    }
    fclose(f);
    return t;
}

/* TRUE when pos lies in formatnote (PassThru) text, which the layout leaves
   out: the innermost style that sets or clears the flag decides */
static boolean InPassThru(struct text *t, long pos)
{
    struct environment *env = (struct environment *) environment_GetInnerMost(t->rootEnvironment, pos);
    struct style *sty;

    for (; env != NULL; env = (struct environment *) environment_GetParent(env)) {
	if (env->type != environment_Style || (sty = env->data.style) == NULL)
	    continue;
	if (sty->AddMiscFlags & style_PassThru)
	    return TRUE;
	if (!(sty->OutMiscFlags & style_PassThru))
	    return FALSE;
    }
    return FALSE;
}

/* the text's own characters, without the inset placeholder bytes or
   formatnote text */
static void WriteExpected(struct text *t, char *path)
{
    FILE *f = fopen(path, "w");
    long i, len = text_GetLength(t);
    int c;

    if (f == NULL)
	return;
    for (i = 0; i < len; i++) {
	c = text_GetUnsignedChar(t, i);
	if (c == 0377 || InPassThru(t, i))
	    continue;
	if (c >= 32 || c == '\n' || c == '\t')
	    fputc(c, f);
    }
    fclose(f);
}

static long Skipped(struct view *v)
{
    return view_GetPrintOption(v, atom_Intern("printinsetsskipped"));
}

static void PrintOne(char *file)
{
    char stem[256], name[1300];
    struct text *t;
    struct view *v;
    int backend;
    char *ext[2] = {"pdf", "ps"};
    long pages[2] = {0, 0};
    boolean istext;

    Stem(file, stem, sizeof(stem));
    t = ReadText(file);
    Check(t != NULL, file);
    if (t == NULL)
	return;
    istext = class_IsTypeByName(class_GetTypeName(t), "text");
    v = (struct view *) class_NewObject(istext ? "textview" : dataobject_ViewName((struct dataobject *) t));
    Check(v != NULL, "view created");
    if (v == NULL)
	return;
    view_SetDataObject(v, (struct dataobject *) t);
    /* a stem ending in -endnotes asks for the notes to go at the end */
    if (strlen(stem) > 9 && strcmp(stem + strlen(stem) - 9, "-endnotes") == 0)
	dataobject_Put((struct dataobject *) t, atom_Intern("endnotes"), atom_Intern("printoption"), 1L);
    /* a stem with "contents" in it asks for the contents and the index,
       one with "numbered" for numbered headings */
    if (strstr(stem, "contents") != NULL) {
	dataobject_Put((struct dataobject *) t, atom_Intern("docontents"), atom_Intern("printoption"), 1L);
	dataobject_Put((struct dataobject *) t, atom_Intern("doindex"), atom_Intern("printoption"), 1L);
    }
    if (strstr(stem, "numbered") != NULL)
	dataobject_Put((struct dataobject *) t, atom_Intern("enumcontents"), atom_Intern("printoption"), 1L);
    snprintf(name, sizeof(name), "%s/%s.expected", outdir, stem);
    if (istext)
	WriteExpected(t, name);
    else {
	FILE *ef = fopen(name, "w");	/* no document text: an empty expectation */

	if (ef != NULL)
	    fclose(ef);
    }

    for (backend = 0; backend < 2; backend++) {
	struct printdev *d;
	long w, h;
	int ok;

	snprintf(name, sizeof(name), "%s/%s.%s", outdir, stem, ext[backend]);
	d = print_BeginJob(v, backend, name, stem);
	Check(d != NULL, "job begun");
	if (d == NULL)
	    return;
	print_GetPageSize(&w, &h);
	view_PrintDevDoc(v, d, w, h);
	pages[backend] = print_PageCount();
	ok = print_EndJob();
	Check(ok, "job ended without a write error");
	printf("INFO  %s.%s: %ld page(s), %ld inset(s) not printed\n", stem, ext[backend], pages[backend], Skipped(v));
    }
    Check(pages[0] > 0, "at least one page");
    Check(pages[0] == pages[1], "PDF and PostScript page counts agree");
}

static void PrintRect(char *file)
{
    char stem[256], name[1300];
    struct text *t = ReadText(file);
    struct view *v;
    struct printdev *d;
    struct rectangle vr;
    long w, h, dw, dh;

    Check(t != NULL, file);
    if (t == NULL)
	return;
    v = (struct view *) class_NewObject("textview");
    view_SetDataObject(v, (struct dataobject *) t);
    Stem(file, stem, sizeof(stem));
    snprintf(name, sizeof(name), "%s/%s-rect.pdf", outdir, stem);
    Check(view_GetDevPrintInterface(v, "generic") == (void *) v, "textview answers \"generic\"");
    Check(view_GetDevPrintInterface(v, "text") == NULL, "textview has no \"text\" interface");
    d = print_BeginJob(v, 0, name, stem);
    Check(d != NULL, "job begun");
    if (d == NULL)
	return;
    print_GetPageSize(&w, &h);
    print_NewPage(print_UsualPageNumbering);
    rectangle_SetRectSize(&vr, 0, 200, 300, 200);
    printdev_Save(d);
    printdev_Translate(d, 100.0, 400.0);
    printdev_ClipRect(d, 0.0, 0.0, 300.0, 200.0);
    view_PrintDevRect(v, d, 300, 200, &vr);
    printdev_Restore(d);
    Check(print_EndJob(), "job ended without a write error");
    view_DesiredPrintSize(v, 300, 72, view_NoSet, &dw, &dh);
    printf("INFO  DesiredPrintSize(300) = %ld x %ld\n", dw, dh);
    Check(dw == 300 && dh > 0, "DesiredPrintSize gives the width asked and a positive height");
}

/* families the table does not know fall back by what the name suggests */
static void CheckFamilyFallback(void)
{
    static struct { char *family; char *want; } t[] = {
	{"andy", "Times-Roman"}, {"AndyType", "Courier"}, {"Zapfino", "Times-Roman"},
	{"Lucida Sans", "Helvetica"}, {"ARIAL", "Helvetica"}, {"Monospace", "Courier"},
	{"FixedSys", "Courier"}, {"Letter Gothic Typewriter", "Courier"},
	{"Wingdings", "Times-Roman"}, {"", "Times-Roman"}, {NULL, NULL}
    };
    int i;
    char what[200];

    for (i = 0; t[i].family != NULL; i++) {
	struct printfont *f = printfont_Lookup(t[i].family, 0);

	snprintf(what, sizeof(what), "family \"%s\" gives %s", t[i].family, t[i].want);
	Check(f != NULL && strcmp(f->basefont, t[i].want) == 0, what);
    }
}


/* ---- notes that are open on screen survive a print unchanged ---- */

#define MAXNOTES 16
static struct fnote *notelist[MAXNOTES];
static int numnotes;

static boolean CollectNote(void *rock, struct text *t, long pos, struct environment *env)
{
    if (env->type == environment_View && env->data.viewref != NULL && env->data.viewref->dataObject != NULL
	&& class_IsTypeByName(class_GetTypeName(env->data.viewref->dataObject), "fnote") && numnotes < MAXNOTES)
	notelist[numnotes++] = (struct fnote *) env->data.viewref->dataObject;
    return FALSE;
}

static long WriteSnapshot(struct text *t, char *path, long id)
{
    FILE *f = fopen(path, "w");

    if (f == NULL)
	return -1;
    text_Write(t, f, id, 0);
    fclose(f);
    return 0;
}

static int SameFile(char *a, char *b)
{
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    int ca, cb, same = (fa != NULL && fb != NULL);

    while (same) {
	ca = getc(fa);
	cb = getc(fb);
	if (ca != cb)
	    same = 0;
	if (ca == EOF)
	    break;
    }
    if (fa)
	fclose(fa);
    if (fb)
	fclose(fb);
    return same;
}

/* The first note is opened, the second left closed; the document is
   printed; afterwards the first must still be open, the second closed,
   the text byte-for-byte what it was and its modified state unchanged. */
static void OpenClose(char *file)
{
    char stem[256], name[1300], before[1300], after[1300];
    struct text *t = ReadText(file);
    struct view *v;
    struct printdev *d;
    long w, h, mod0, mod1, len0, len1;

    Check(t != NULL, file);
    if (t == NULL)
	return;
    Stem(file, stem, sizeof(stem));
    v = (struct view *) class_NewObject("textview");
    view_SetDataObject(v, (struct dataobject *) t);
    numnotes = 0;
    text_EnumerateEnvironments(t, 0, text_GetLength(t), (procedure) CollectNote, NULL);
    Check(numnotes == 2, "two notes found");
    if (numnotes != 2)
	return;
    Check(!fnote_IsOpen(notelist[0]) && !fnote_IsOpen(notelist[1]), "both notes start closed");
    fnote_Open(notelist[0], t);
    Check(fnote_IsOpen(notelist[0]) && !fnote_IsOpen(notelist[1]), "first note opened, second closed");
    text_SetModified(t);
    text_RestoreModified(t, 0L);
    mod0 = text_GetModified(t);
    len0 = text_GetLength(t);
    snprintf(before, sizeof(before), "%s/%s-before.ez", outdir, stem);
    snprintf(after, sizeof(after), "%s/%s-after.ez", outdir, stem);
    WriteSnapshot(t, before, 1001L);

    snprintf(name, sizeof(name), "%s/%s.pdf", outdir, stem);
    d = print_BeginJob(v, 0, name, stem);
    Check(d != NULL, "job begun");
    if (d == NULL)
	return;
    print_GetPageSize(&w, &h);
    view_PrintDevDoc(v, d, w, h);
    Check(print_EndJob(), "job ended without a write error");

    mod1 = text_GetModified(t);
    len1 = text_GetLength(t);
    WriteSnapshot(t, after, 1002L);
    Check(fnote_IsOpen(notelist[0]), "the first note is open again after printing");
    Check(!fnote_IsOpen(notelist[1]), "the second note is still closed after printing");
    Check(len0 == len1, "the text has the same length after printing");
    Check(SameFile(before, after), "the text written after printing is byte-identical to before");
    Check(mod0 == mod1, "the modified state is unchanged by printing");
}

/* Writes a document, reads what was written and writes that again, so
   the checker can compare the two (object ids differ from read to read
   and are normalised there). */
static void RoundTrip(char *file)
{
    char stem[256], w1[1300], w2[1300];
    struct text *t = ReadText(file), *t2;

    Check(t != NULL, file);
    if (t == NULL)
	return;
    Stem(file, stem, sizeof(stem));
    snprintf(w1, sizeof(w1), "%s/%s-w1.ez", outdir, stem);
    snprintf(w2, sizeof(w2), "%s/%s-w2.ez", outdir, stem);
    Check(WriteSnapshot(t, w1, 1L) == 0, "document written");
    t2 = ReadText(w1);
    Check(t2 != NULL, "what was written reads back");
    if (t2 != NULL)
	Check(WriteSnapshot(t2, w2, 2L) == 0, "the second document written");
}

/* Size and print origin of a top-level equation file, asked of the view
   with no window and no interaction manager anywhere in the process. */
static void EqHeadless(char *file)
{
    struct text *t = ReadText(file);
    struct view *v;
    long w = -1, h = -1, ox = -1, oy = -1;
    char stem[256];

    Stem(file, stem, sizeof(stem));
    Check(t != NULL, file);
    if (t == NULL)
	return;
    Check(class_IsTypeByName(class_GetTypeName(t), "eq"), "the file is an equation");
    v = (struct view *) class_NewObject("eqview");
    Check(v != NULL, "eqview created");
    if (v == NULL)
	return;
    view_SetDataObject(v, (struct dataobject *) t);
    Check(view_GetDevPrintInterface(v, "generic") == (void *) v, "eqview answers the generic print interface");
    Check(view_GetDevPrintInterface(v, "text") == NULL, "eqview has no text interface");
    view_DesiredPrintSize(v, 72L, 72L, view_NoSet, &w, &h);
    view_GetPrintOrigin(v, w, h, &ox, &oy);
    Check(w > 0 && h > 0, "the equation has a size");
    Check(oy > 0 && oy < h && ox == 0, "the baseline lies inside the box");
    printf("EQ  %s: size %ld x %ld origin %ld %ld\n", stem, w, h, ox, oy);
}

int main(int argc, char **argv)
{
    int i, first = 2;
    boolean rect = FALSE;

    if (argc >= 4 && strcmp(argv[1], "-roundtrip") == 0) {
	int k;

	outdir = argv[2];
	class_Init(AndrewDir("/dlib/atk"));
	for (k = 3; k < argc; k++)
	    RoundTrip(argv[k]);
	printf("%s: %d failure%s\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
	return failures ? 1 : 0;
    }
    if (argc >= 4 && strcmp(argv[1], "-openclose") == 0) {
	outdir = argv[2];
	class_Init(AndrewDir("/dlib/atk"));
	OpenClose(argv[3]);
	printf("%s: %d failure%s\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
	return failures ? 1 : 0;
    }
    if (argc >= 3 && strcmp(argv[1], "-eq") == 0) {
	int k;

	outdir = argv[2];
	class_Init(AndrewDir("/dlib/atk"));
	for (k = 3; k < argc; k++)
	    EqHeadless(argv[k]);
	printf("%s: %d failure%s\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
	return failures ? 1 : 0;
    }
    if (argc >= 2 && strcmp(argv[1], "-rect") == 0) {
	rect = TRUE;
	first = 3;
    }
    if (argc < first + 1 || (rect && argc != 4)) {
	fprintf(stderr, "usage: %s [-rect] outdir file...\n", argv[0]);
	return 2;
    }
    outdir = argv[first - 1];
    class_Init(AndrewDir("/dlib/atk"));
    if (!rect)
	CheckFamilyFallback();
    for (i = first; i < argc; i++) {
	if (rect)
	    PrintRect(argv[i]);
	else
	    PrintOne(argv[i]);
    }
    printf("%s: %d failure%s\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
