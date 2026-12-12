/* printjobtest: standalone driver for print jobs.  Prints a null inset
   and a raster inset through the print package to PDF and PostScript
   files, and checks page counts, page sizes, option handling, the
   delegating views, the "no pages" result and write-failure reporting.

   Usage:  printjobtest.test outdir [raster-file]

   Run it with SOURCE_DATE_EPOCH set so output is reproducible, and with
   HOME pointing at a directory whose preferences file contains
       PDFPrintCommand: cp %s <outdir>/via-pv.pdf
   (the wrapper script does both).  No display is opened; the .do files
   for printdev, print, null, raster, scroll and matte must be installed
   under $ANDREWDIR/dlib/atk.

   Prints PASS or FAIL for each check and exits 1 if any failed. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <glob.h>
#include <sys/resource.h>

#include <andrewos.h>
#include <class.h>
#include <view.ih>
#include <dataobj.ih>
#include <atom.ih>
#include <print.ih>
#include <printdev.ih>
#include <null.ih>
#include <nullv.ih>
#include <rastimg.ih>
#include <raster.ih>
#include <rasterv.ih>
#include <scroll.ih>
#include <matte.ih>

extern char *AndrewDir(char *str);

static int failures = 0;
static char *outdir;

static void Check(int ok, char *what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
	failures++;
}

static char *Path(char *name)
{
    static char buf[8][1200];
    static int n = 0;
    char *p = buf[n++ & 7];

    snprintf(p, 1200, "%s/%s", outdir, name);
    return p;
}

/* Sets one of the view's print options by name. */
static void SetOpt(struct view *v, char *name, long value)
{
    struct view_printoptlist *l = view_PrintOptions(v);
    int i;

    for (i = 0; i < l->numoptions; i++)
	if (strcmp(atom_Name(l->list[i].name), name) == 0) {
	    view_SetPrintOption(v, &l->list[i], value);
	    return;
	}
    fprintf(stderr, "printjobtest: no print option %s\n", name);
}

/* Runs a complete job.  Returns the page count, or -1 if the job could
   not start or its file could not be written. */
static long RunJob(struct view *v, int backend, char *path, long *pw, long *ph)
{
    struct printdev *d = print_BeginJob(v, backend, path, "print job test");
    long w, h, pages;

    if (d == NULL)
	return -1;
    print_GetPageSize(&w, &h);
    if (pw != NULL)
	*pw = w;
    if (ph != NULL)
	*ph = h;
    view_PrintDevDoc(v, d, w, h);
    pages = print_PageCount();
    if (!print_EndJob())
	return -1;
    return pages;
}

static long FileSize(char *path)
{
    FILE *f = fopen(path, "rb");
    long n;

    if (f == NULL)
	return -1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fclose(f);
    return n;
}

static char *ReadFile(char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *buf;

    if (f == NULL)
	return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char *) malloc((size_t) n + 1);
    if (buf != NULL) {
	if (fread(buf, 1, (size_t) n, f) != (size_t) n) {
	    free(buf);
	    buf = NULL;
	}
	else
	    buf[n] = '\0';
    }
    fclose(f);
    if (len != NULL)
	*len = n;
    return buf;
}

/* strstr that is not stopped by NUL bytes in binary streams. */
static char *Find(char *buf, long len, char *needle)
{
    size_t n = strlen(needle);
    long i;

    for (i = 0; i + (long) n <= len; i++)
	if (buf[i] == needle[0] && memcmp(buf + i, needle, n) == 0)
	    return buf + i;
    return NULL;
}

/* Reads the first /MediaBox of a PDF into w and h. */
static int MediaBox(char *path, long *w, long *h)
{
    long len;
    char *buf = ReadFile(path, &len), *p, *end;
    double x0, y0, x1, y1;

    if (buf == NULL)
	return 0;
    p = Find(buf, len, "/MediaBox [");
    if (p == NULL) {
	free(buf);
	return 0;
    }
    p += strlen("/MediaBox [");
    x0 = strtod(p, &end);
    y0 = strtod(end, &end);
    x1 = strtod(end, &end);
    y1 = strtod(end, &end);
    free(buf);
    *w = (long) (x1 - x0 + 0.5);
    *h = (long) (y1 - y0 + 0.5);
    return 1;
}

/* Counts "/Type /Page " objects in a PDF. */
static long PDFPages(char *path)
{
    long len, n = 0;
    char *buf = ReadFile(path, &len), *p;

    if (buf == NULL)
	return -1;
    for (p = buf; (p = Find(p, len - (long) (p - buf), "/Type /Page ")) != NULL; p++)
	n++;
    free(buf);
    return n;
}

static int StartsWith(char *path, char *prefix)
{
    char buf[16];
    FILE *f = fopen(path, "rb");
    size_t n = strlen(prefix);

    if (f == NULL)
	return 0;
    if (fread(buf, 1, n, f) != n) {
	fclose(f);
	return 0;
    }
    fclose(f);
    return memcmp(buf, prefix, n) == 0;
}

/* Reads a raster inset from a datastream file. */
static struct raster *LoadRaster(char *path)
{
    FILE *f = fopen(path, "r");
    char line[512], name[64], *p, *q;
    long id;
    struct raster *ras;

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
    ras = (struct raster *) class_NewObject(name);
    if (ras != NULL && dataobject_Read((struct dataobject *) ras, f, id) != dataobject_NOREADERROR) {
	fprintf(stderr, "printjobtest: cannot read %s\n", path);
	ras = NULL;
    }
    fclose(f);
    return ras;
}

static struct view *RasterView(struct raster *ras)
{
    struct view *v = (struct view *) class_NewObject("rasterview");

    if (v != NULL)
	view_SetDataObject(v, (struct dataobject *) ras);
    return v;
}

static struct view *NullView(void)
{
    struct null *n = (struct null *) class_NewObject("null");
    struct view *v = (struct view *) class_NewObject("nullview");

    null_AddDot(n, 20, 30);
    null_AddDot(n, 120, 60);
    null_AddDot(n, 200, 180);
    null_AddDot(n, 60, 240);
    null_AddDot(n, 300, 100);
    view_SetDataObject(v, (struct dataobject *) n);
    return v;
}

static int cleanupsrun = 0;

static void CountCleanup(void *rock)
{
    cleanupsrun += (int) (long) rock;
}

static void TestNull(void)
{
    struct view *v = NullView();
    long pages, w, h;

    pages = RunJob(v, print_BACKENDPDF, Path("null.pdf"), &w, &h);
    Check(pages == 1, "null inset prints 1 page to PDF");
    Check(w == 612 && h == 792, "default page is letter");
    Check(StartsWith(Path("null.pdf"), "%PDF-"), "null.pdf is a PDF");
    Check(MediaBox(Path("null.pdf"), &w, &h) && w == 612 && h == 792, "null.pdf MediaBox is 612 x 792");
    pages = RunJob(v, print_BACKENDPS, Path("null.ps"), NULL, NULL);
    Check(pages == 1, "null inset prints 1 page to PostScript");
    Check(StartsWith(Path("null.ps"), "%!PS"), "null.ps is PostScript");
    Check(view_GetDevPrintInterface(v, "generic") == (void *) v, "nullview answers \"generic\"");
    Check(view_GetDevPrintInterface(v, "text") == NULL, "nullview does not answer \"text\"");

    /* cleanups run on EndJob, in every case */
    cleanupsrun = 0;
    {
	struct printdev *d = print_BeginJob(v, print_BACKENDPDF, Path("cleanup.pdf"), "cleanup");

	Check(d != NULL, "BeginJob succeeds");
	Check(print_BeginJob(v, print_BACKENDPDF, Path("second.pdf"), "x") == NULL,
	      "a second job cannot start while one is open");
	print_RegisterCleanup(CountCleanup, (void *) 1L);
	print_RegisterCleanup(CountCleanup, (void *) 10L);
	Check(print_EndJob(), "EndJob with no pages succeeds");
	Check(cleanupsrun == 11, "both cleanups ran at EndJob");
    }
}

static void TestOptions(void)
{
    struct view *v = NullView();
    long pages, w, h, bw, bh;

    SetOpt(v, "landscape", 1);
    SetOpt(v, "papersize", (long) "a4");
    pages = RunJob(v, print_BACKENDPDF, Path("landscape-a4.pdf"), &w, &h);
    Check(pages == 1, "landscape A4 job prints 1 page");
    Check(w == 842 && h == 595, "landscape A4 logical page is 842 x 595");
    Check(MediaBox(Path("landscape-a4.pdf"), &bw, &bh) && bw == 842 && bh == 595,
	  "landscape A4 MediaBox is 842 x 595 (swapped, not rotated)");
    pages = RunJob(v, print_BACKENDPS, Path("landscape-a4.ps"), NULL, NULL);
    Check(pages == 1 && StartsWith(Path("landscape-a4.ps"), "%!PS"), "landscape A4 PostScript job works");

    SetOpt(v, "landscape", 0);
    SetOpt(v, "papersize", (long) "8.5x11");
    SetOpt(v, "scale", 50);
    pages = RunJob(v, print_BACKENDPDF, Path("scale50.pdf"), &w, &h);
    Check(w == 1224 && h == 1584, "scale 50 doubles the logical page (1224 x 1584)");
    Check(MediaBox(Path("scale50.pdf"), &bw, &bh) && bw == 612 && bh == 792,
	  "scale 50 leaves the MediaBox at paper size");
    Check(pages == 1, "scale 50 job prints 1 page");

    SetOpt(v, "papersize", (long) "21x29.7cm");
    SetOpt(v, "scale", 100);
    RunJob(v, print_BACKENDPDF, Path("cm.pdf"), &w, &h);
    Check(w == 595 && h == 842, "paper size 21x29.7cm gives 595 x 842");
}

static void TestRaster(char *rasterfile)
{
    struct raster *ras = LoadRaster(rasterfile);
    struct view *v;
    long pages, w, h, left, top, width, height, dw, dh;
    long xs0, ys0;
    long expect;
    double fw, fh;

    if (ras == NULL) {
	Check(0, "raster file loads");
	return;
    }
    v = RasterView(ras);
    Check(v != NULL, "rasterview created");
    Check(view_GetDevPrintInterface(v, "generic") == (void *) v, "rasterview answers \"generic\"");

    /* An explicit scale that fits: printed once, scale untouched. */
    xs0 = ras->xScale = 65536;
    ys0 = ras->yScale = 65536;
    pages = RunJob(v, print_BACKENDPDF, Path("raster.pdf"), &w, &h);
    Check(pages == 1, "raster prints 1 page to PDF");
    pages = RunJob(v, print_BACKENDPS, Path("raster.ps"), NULL, NULL);
    Check(pages == 1, "raster prints 1 page to PostScript");
    Check(ras->xScale == xs0 && ras->yScale == ys0, "raster scale unchanged after printing");

    rectangle_GetRectSize(&((struct rasterview *) v)->ViewSelection, &left, &top, &width, &height);

    /* Default scale, larger than the printable area: one fitted page. */
    ras->xScale = ras->yScale = raster_UNITSCALE / 2;
    xs0 = ras->xScale;
    ys0 = ras->yScale;
    SetOpt(v, "papersize", (long) "3x3");	/* 216 pt square, 144 pt printable */
    pages = RunJob(v, print_BACKENDPDF, Path("raster-default-fit.pdf"), &w, &h);
    Check(w == 216 && h == 216, "3x3 inch page is 216 x 216 points");
    Check(pages == 1, "default-scale raster larger than the page prints as 1 fitted page");
    Check(ras->xScale == xs0 && ras->yScale == ys0, "default scale unchanged after fitting");
    view_DesiredPrintSize(v, 72, 72, view_NoSet, &dw, &dh);
    fw = (double) width * (double) ras->xScale / (double) raster_UNITSCALE;
    fh = (double) height * (double) ras->yScale / (double) raster_UNITSCALE;
    Check(dw == (long) (fw + 0.5) && dh == (long) (fh + 0.5),
	  "DesiredPrintSize at default scale is the natural size when it is under 6 x 9 inches");

    /* Explicit scale, larger than the printable area: tiled. */
    SetOpt(v, "papersize", (long) "letter");
    ras->xScale = ras->yScale = raster_UNITSCALE * 3 / 2;
    xs0 = ras->xScale;
    ys0 = ras->yScale;
    fw = (double) width * (double) ras->xScale / (double) raster_UNITSCALE;
    fh = (double) height * (double) ras->yScale / (double) raster_UNITSCALE;
    expect = (long) ceil((double) (long) (fw + 0.5) / 540.0) * (long) ceil((double) (long) (fh + 0.5) / 720.0);
    pages = RunJob(v, print_BACKENDPDF, Path("raster-tiled.pdf"), &w, &h);
    printf("     tiled raster: %ld pages (expected %ld)\n", pages, expect);
    Check(expect > 1 && pages == expect, "explicit-scale raster larger than the page tiles over pages");
    Check(PDFPages(Path("raster-tiled.pdf")) == pages, "tiled PDF contains that many page objects");
    Check(ras->xScale == xs0 && ras->yScale == ys0, "explicit scale unchanged after tiling");
    view_DesiredPrintSize(v, 72, 72, view_NoSet, &dw, &dh);
    Check(dw == (long) (fw + 0.5) && dh == (long) (fh + 0.5),
	  "DesiredPrintSize at an explicit scale is the full size");
    RunJob(v, print_BACKENDPS, Path("raster-tiled.ps"), NULL, NULL);
}

static void TestDelegation(void)
{
    struct view *v = NullView();
    struct scroll *sc = (struct scroll *) class_NewObject("scroll");
    struct matte *m = (struct matte *) class_NewObject("matte");
    long pages, size0, w, h;
    long dw1, dh1, dw2, dh2;

    /* The wrappers' child fields are set directly: no window is needed. */
    sc->scrollee = v;
    sc->child = v;
    m->child = v;

    pages = RunJob(v, print_BACKENDPDF, Path("deleg-bare.pdf"), NULL, NULL);
    size0 = FileSize(Path("deleg-bare.pdf"));
    Check(pages == 1, "bare null view prints 1 page");
    pages = RunJob((struct view *) sc, print_BACKENDPDF, Path("deleg-scroll.pdf"), NULL, NULL);
    Check(pages == 1, "a scroll around the null view prints 1 page");
    Check(FileSize(Path("deleg-scroll.pdf")) == size0, "scroll output has the same size as the bare view");
    pages = RunJob((struct view *) m, print_BACKENDPDF, Path("deleg-matte.pdf"), NULL, NULL);
    Check(pages == 1, "a matte around the null view prints 1 page");
    Check(FileSize(Path("deleg-matte.pdf")) == size0, "matte output has the same size as the bare view");
    Check(view_GetDevPrintInterface((struct view *) sc, "generic") == (void *) v, "scroll passes GetDevPrintInterface through");
    Check(view_GetDevPrintInterface((struct view *) m, "generic") == (void *) v, "matte passes GetDevPrintInterface through");

    view_DesiredPrintSize(v, 72, 72, view_NoSet, &dw1, &dh1);
    view_DesiredPrintSize((struct view *) sc, 72, 72, view_NoSet, &dw2, &dh2);
    Check(dw1 == dw2 && dh1 == dh2, "scroll passes DesiredPrintSize through");
    view_DesiredPrintSize((struct view *) m, 72, 72, view_NoSet, &dw2, &dh2);
    Check(dw1 == dw2 && dh1 == dh2, "matte passes DesiredPrintSize through");

    SetOpt((struct view *) sc, "papersize", (long) "a4");
    RunJob((struct view *) sc, print_BACKENDPDF, Path("deleg-a4.pdf"), &w, &h);
    Check(w == 595 && h == 842, "options set through a scroll reach the child's dataobject");
    Check(view_GetPrintOption(v, atom_Intern("papersize")) == view_GetPrintOption((struct view *) m, atom_Intern("papersize")),
	  "matte passes GetPrintOption through");
}

static int CountTempPDFs(char *pattern)
{
    glob_t g;
    int n = 0;

    if (glob(pattern, 0, NULL, &g) == 0) {
	n = (int) g.gl_pathc;
	globfree(&g);
    }
    return n;
}

static void TestProcessView(void)
{
    struct view *plain = (struct view *) class_NewObject("view");
    struct view *nv = NullView();
    int before, rc;

    before = CountTempPDFs("/tmp/printjobtest-nopages.*.pdf");
    rc = print_ProcessView(plain, print_PRINTPDF, 0, "printjobtest-nopages", "");
    Check(rc == print_NOPAGES, "a view that prints no pages gives print_NOPAGES");
    Check(CountTempPDFs("/tmp/printjobtest-nopages.*.pdf") == before, "no empty PDF is left behind");
    rc = print_ProcessView(plain, print_PRINTAUTO, 0, "printjobtest-nopages", "");
    Check(rc == print_NOPAGES || rc == 0, "auto mode on a view with no pages gives NOPAGES (or falls back to troff when installed)");

    unlink(Path("via-pv.pdf"));
    before = CountTempPDFs("/tmp/printjobtest-pv.*.pdf");
    rc = print_ProcessView(nv, print_PRINTPDF, 0, "printjobtest-pv", "");
    if (FileSize(Path("via-pv.pdf")) < 0) {
	printf("SKIP  ProcessView success path (no PDFPrintCommand copy command in preferences)\n");
    }
    else {
	Check(rc == 0, "ProcessView print mode returns 0");
	Check(StartsWith(Path("via-pv.pdf"), "%PDF-") && PDFPages(Path("via-pv.pdf")) == 1,
	      "the print command received a 1-page PDF");
	Check(CountTempPDFs("/tmp/printjobtest-pv.*.pdf") == before, "print mode removes its temporary PDF");
    }
}

/* Must run last: the file size limit applies to the whole process. */
static void TestWriteFailure(char *rasterfile)
{
    struct raster *ras = LoadRaster(rasterfile);
    struct view *v = (ras != NULL) ? RasterView(ras) : NullView();
    struct rlimit r;
    int backend;
    char *names[2];

    names[0] = Path("failpdf.out");
    names[1] = Path("failps.out");
    signal(SIGXFSZ, SIG_IGN);
    r.rlim_cur = r.rlim_max = 1024;
    if (setrlimit(RLIMIT_FSIZE, &r) != 0) {
	printf("SKIP  write failure (setrlimit failed)\n");
	return;
    }
    for (backend = 0; backend < 2; backend++) {
	struct printdev *d = print_BeginJob(v, backend, names[backend], "write failure");
	long w, h;
	boolean ok;

	cleanupsrun = 0;
	Check(d != NULL, backend == 0 ? "write-failure job opens (PDF)" : "write-failure job opens (PostScript)");
	if (d == NULL)
	    continue;
	print_RegisterCleanup(CountCleanup, (void *) 1L);
	print_GetPageSize(&w, &h);
	view_PrintDevDoc(v, d, w, h);
	ok = print_EndJob();
	Check(!ok, backend == 0 ? "EndJob reports a failed write (PDF)" : "EndJob reports a failed write (PostScript)");
	Check(cleanupsrun == 1, "cleanup still ran after a failed write");
    }
}

int main(int argc, char **argv)
{
    char *rasterfile;
    char defraster[1100];

    if (argc < 2 || argc > 3) {
	fprintf(stderr, "usage: %s outdir [raster-file]\n", argv[0]);
	return 2;
    }
    outdir = argv[1];
    class_Init(AndrewDir("/dlib/atk"));
    if (argc == 3)
	rasterfile = argv[2];
    else {
	snprintf(defraster, sizeof(defraster), "%s", AndrewDir("/lib/rasters/cube.raster"));
	rasterfile = defraster;
    }

    TestNull();
    TestOptions();
    TestRaster(rasterfile);
    TestDelegation();
    TestProcessView();
    TestWriteFailure(rasterfile);

    printf("%s: %d failure%s\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
