/* printtexttest: standalone driver for printing text documents.
   Reads ATK datastream files (.ez, .help), prints each through the print
   package and textview's PrintDevDoc to PDF and PostScript, and writes
   the document's characters to <name>.expected for a text comparison.

   Usage:  printtexttest.test outdir file...
	   printtexttest.test -rect outdir file
           printtexttest.test -eq outdir eqfile...
           printtexttest.test -tree outdir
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
#include <tree.ih>
#include <treev.ih>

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
	if (*print_JobNotes() != '\0')	/* what ez's message line adds */
	    printf("INFO  %s.%s: why: %s\n", stem, ext[backend], print_JobNotes());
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


/* ---- tree views: a tree has no datastream, so every style is built here ----
   One PDF and one PostScript file, tree-styles.*, with one page per variant
   (the tree view's own PrintDevDoc).  The variants are listed on the log as
   "TREE page N: name" and checked by revival/tests/print-tests/check-text.py. */

struct tvariant {
    char *name;
    int vertical;
    long border;
    long connector;
    long filigree;
    long shade;
    long nw, nh;
    char *font;
    int shape;
    int state;
};

static struct tvariant tvariants[] = {
    {"default",		1, treev_Rectangle,  treev_Direct, 0, 1, 0, 0, NULL, 0, 1},
    {"v-rect-dog-shadow-25", 1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 1},
    {"v-rect-direct",	1, treev_Rectangle,  treev_Direct, 0, 1, 0, 0, NULL, 0, 1},
    {"v-round-dog",	1, treev_RoundAngle, treev_DogLeg, 0, 1, 0, 0, NULL, 0, 1},
    {"v-oval-direct",	1, treev_Oval,	     treev_Direct, 0, 1, 0, 0, NULL, 0, 1},
    {"v-circle-dog",	1, treev_Circle,     treev_DogLeg, 0, 1, 0, 0, NULL, 0, 1},
    {"v-folder-dog",	1, treev_Folder,     treev_DogLeg, 0, 1, 0, 0, NULL, 0, 1},
    {"h-rect-dog-shadow", 0, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 1, 0, 0, NULL, 0, 1},
    {"h-rect-direct",	0, treev_Rectangle,  treev_Direct, 0, 1, 0, 0, NULL, 0, 1},
    {"h-round-dog-25",	0, treev_RoundAngle, treev_DogLeg, 0, 25, 0, 0, NULL, 0, 1},
    {"h-oval-direct",	0, treev_Oval,	     treev_Direct, 0, 1, 0, 0, NULL, 0, 1},
    {"h-circle-dog",	0, treev_Circle,     treev_DogLeg, 0, 1, 0, 0, NULL, 0, 1},
    {"h-folder-dog",	0, treev_Folder,     treev_DogLeg, 0, 1, 0, 0, NULL, 0, 1},
    {"v-fixed-size",	1, treev_Rectangle,  treev_DogLeg, 0, 1, 120, 30, NULL, 0, 1},
    {"v-font-12b",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 1, 0, 0, "andysans12b", 0, 1},
    {"v-circle-shade-50", 1, treev_Circle,     treev_Direct, 0, 50, 0, 0, NULL, 0, 1},
    {"v-captions-titles", 1, treev_Rectangle,  treev_DogLeg, 0, 1, 0, 0, NULL, 1, 0},
    {"single-node",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 1, 0, 0, NULL, 2, 0},
    {"empty",		1, treev_Rectangle,  treev_DogLeg, 0, 25, 0, 0, NULL, 3, 0},
    {"v-wide",		1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 1, 0, 0, NULL, 4, 0},
    {"v-deep",		1, treev_Rectangle,  treev_DogLeg, 0, 1, 0, 0, NULL, 5, 1},
    {"h-deep",		0, treev_Rectangle,  treev_DogLeg, 0, 1, 0, 0, NULL, 5, 1},
    {"v-long-names",	1, treev_Rectangle,  treev_Direct, treev_DropShadow, 1, 0, 0, NULL, 6, 1},
    {"v-fold-30",	1, treev_Rectangle,  treev_DogLeg | treev_Fold, treev_DropShadow, 1, 0, 0, NULL, 7, 0},
    {"v-nofold-30",	1, treev_Rectangle,  treev_DogLeg | treev_NoFold, 0, 1, 0, 0, NULL, 7, 0},
    {"h-fold-30",	0, treev_RoundAngle, treev_Direct | treev_Fold, 0, 1, 0, 0, NULL, 7, 0},
    {"v-fold-two-levels", 1, treev_Circle,   treev_DogLeg, 0, 25, 0, 0, NULL, 8, 6},
    {"state-default",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 0},
    {"state-gamma-g1",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 2},
    {"state-alpha",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 3},
    {"state-root-only",	1, treev_Rectangle,  treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 4},
    {"state-explode-gamma", 1, treev_Rectangle, treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 5},
    {"state-exploded-h", 0, treev_Rectangle, treev_DogLeg, treev_DropShadow, 25, 0, 0, "andysans10", 0, 1},
    {NULL}
};

static struct tree_node *Kid(struct tree *t, struct tree_node *parent, char *name)
{
    return tree_CreateChildNode(t, name, NULL, parent);
}

static struct tree *BuildTree(int shape)
{
    struct tree *t = (struct tree *) class_NewObject("tree");
    struct tree_node *r, *a, *b, *g, *g1;
    char name[32];
    int i;

    if (t == NULL || shape == 3)
	return t;
    switch (shape) {
    case 2:
	tree_CreateRootNode(t, "Only", NULL);
	break;
    case 1:
	r = tree_CreateRootNode(t, "r", NULL);
	tree_SetNodeCaption(t, r, "Company");
	a = Kid(t, r, "x1");
	tree_SetNodeCaption(t, a, "Sales");
	tree_SetNodeTitle(t, a, "Dept");
	b = Kid(t, r, "x2");
	tree_SetNodeCaption(t, b, "Engineering");
	break;
    case 4:
	r = tree_CreateRootNode(t, "Root", NULL);
	for (i = 1; i <= 9; i++) {
	    snprintf(name, sizeof(name), "Child %d", i);
	    Kid(t, r, name);
	}
	break;
    case 5:
	r = tree_CreateRootNode(t, "L0", NULL);
	a = r;
	for (i = 1; i <= 6; i++) {
	    snprintf(name, sizeof(name), "L%d", i);
	    a = Kid(t, a, name);
	    if (i == 3)
		Kid(t, tree_ParentNode(t, a), "Side");
	}
	break;
    case 7:
	r = tree_CreateRootNode(t, "Root", NULL);
	for (i = 1; i <= 30; i++) {
	    snprintf(name, sizeof(name), "Leaf %d", i);
	    Kid(t, r, name);
	}
	break;
    case 8:
	r = tree_CreateRootNode(t, "Top", NULL);
	a = Kid(t, r, "Left");
	b = Kid(t, r, "Right");
	for (i = 1; i <= 14; i++) {
	    snprintf(name, sizeof(name), "p%d", i);
	    Kid(t, a, name);
	}
	Kid(t, b, "only");
	break;
    case 6:
	r = tree_CreateRootNode(t, "The chief executive officer", NULL);
	Kid(t, r, "Short");
	Kid(t, r, "A very long node name indeed");
	break;
    default:
	r = tree_CreateRootNode(t, "Root", NULL);
	a = Kid(t, r, "Alpha");
	Kid(t, a, "A1");
	Kid(t, a, "A2");
	Kid(t, a, "A3");
	b = Kid(t, r, "Beta");
	Kid(t, b, "B1");
	g = Kid(t, r, "Gamma");
	g1 = Kid(t, g, "G1");
	Kid(t, g1, "G1a");
	Kid(t, g1, "G1b");
	break;
    }
    return t;
}

static void TreeStyles(void)
{
    char name[1300];
    int backend, k;
    char *ext[2] = {"pdf", "ps"};

    for (backend = 0; backend < 2; backend++) {
	struct printdev *d = NULL;
	long w, h;
	long pages;

	snprintf(name, sizeof(name), "%s/tree-styles.%s", outdir, ext[backend]);
	for (k = 0; tvariants[k].name != NULL; k++) {
	    struct tvariant *tv = &tvariants[k];
	    struct tree *t = BuildTree(tv->shape);
	    struct treev *v = (struct treev *) class_NewObject("treev");
	    long dw = -1, dh = -1;

	    Check(t != NULL && v != NULL, "tree and treev created");
	    if (t == NULL || v == NULL)
		return;
	    treev_SetTreeAttribute(v, treev_arrangement, (long) (tv->vertical ? treev_Vertical : treev_Horizontal));
	    treev_SetTreeAttribute(v, treev_nodeborderstyle, tv->border);
	    treev_SetTreeAttribute(v, treev_nodeconnectorstyle, tv->connector);
	    treev_SetTreeAttribute(v, treev_nodefiligree, tv->filigree);
	    treev_SetTreeAttribute(v, treev_backgroundshade, tv->shade);
	    if (tv->nw)
		treev_SetTreeAttribute(v, treev_nodewidth, tv->nw);
	    if (tv->nh)
		treev_SetTreeAttribute(v, treev_nodeheight, tv->nh);
	    if (tv->font)
		treev_SetTreeAttribute(v, treev_nodefontname, (long) tv->font);
	    treev_SetDataObject(v, (struct dataobject *) t);
	    if (tv->shape == 0 || tv->shape == 8) {
		struct tree_node *root = tree_RootNode(t);
		struct tree_node *gamma = tree_NodeOfName(t, "Gamma", root);
		struct tree_node *alpha = tree_NodeOfName(t, "Alpha", root);
		struct tree_node *g1 = tree_NodeOfName(t, "G1", root);
		struct tree_node *left = tree_NodeOfName(t, "Left", root);

		switch (tv->state) {
		case 1: treev_ExplodeNode(v, root); break;
		case 2: treev_ExposeNodeChildren(v, gamma); treev_ExposeNodeChildren(v, g1); break;
		case 3: treev_ExposeNodeChildren(v, alpha); break;
		case 4: treev_HideNodeChildren(v, root); break;
		case 5: treev_ExplodeNode(v, gamma); break;
		case 6: treev_ExposeNodeChildren(v, left); break;
		}
	    } else if (tv->state == 1)
		treev_ExplodeNode(v, tree_RootNode(t));
	    if (k == 0) {
		Check(view_GetDevPrintInterface((struct view *) v, "generic") == (void *) v, "treev answers \"generic\"");
		Check(view_GetDevPrintInterface((struct view *) v, "text") == NULL, "treev has no \"text\" interface");
		d = print_BeginJob((struct view *) v, backend, name, "tree-styles");
		Check(d != NULL, "job begun");
		if (d == NULL)
		    return;
	    }
	    print_GetPageSize(&w, &h);
	    view_DesiredPrintSize((struct view *) v, 468L, 648L, view_NoSet, &dw, &dh);
	    Check(dw > 0 && dh > 0 && dw <= 468, "DesiredPrintSize is positive and no wider than offered");
	    if (backend == 0)
		printf("TREE page %d: %s size %ld x %ld\n", k + 1, tv->name, dw, dh);
	    view_PrintDevDoc((struct view *) v, d, w, h);
	}
	pages = print_PageCount();
	Check(print_EndJob(), "job ended without a write error");
	Check(pages == k, "one page per variant");
    }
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
    if (argc >= 3 && strcmp(argv[1], "-tree") == 0) {
	outdir = argv[2];
	class_Init(AndrewDir("/dlib/atk"));
	TreeStyles();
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
