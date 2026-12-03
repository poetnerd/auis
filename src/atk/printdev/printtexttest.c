/* printtexttest: standalone driver for printing text documents.
   Reads ATK datastream files (.ez, .help), prints each through the print
   package and textview's PrintDevDoc to PDF and PostScript, and writes
   the document's characters to <name>.expected for a text comparison.

   Usage:  printtexttest.test outdir file...
	   printtexttest.test -rect outdir file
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

/* the text's own characters, without the inset placeholder bytes */
static void WriteExpected(struct text *t, char *path)
{
    FILE *f = fopen(path, "w");
    long i, len = text_GetLength(t);
    int c;

    if (f == NULL)
	return;
    for (i = 0; i < len; i++) {
	c = text_GetUnsignedChar(t, i);
	if (c == 0377)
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

    Stem(file, stem, sizeof(stem));
    t = ReadText(file);
    Check(t != NULL, file);
    if (t == NULL)
	return;
    v = (struct view *) class_NewObject("textview");
    Check(v != NULL, "textview created");
    if (v == NULL)
	return;
    view_SetDataObject(v, (struct dataobject *) t);
    snprintf(name, sizeof(name), "%s/%s.expected", outdir, stem);
    WriteExpected(t, name);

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

int main(int argc, char **argv)
{
    int i, first = 2;
    boolean rect = FALSE;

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
