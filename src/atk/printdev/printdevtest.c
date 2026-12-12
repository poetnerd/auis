/* printdevtest: standalone driver for the printdev classes. Draws every
   primitive through the abstract interface into a PDF (and, when a
   second path is given, a PostScript file with the same pages).

   Usage:  printdevtest.test out.pdf [out.ps]

   The text drawn in standard (non-symbolic) fonts is also written, in
   UTF-8, one string per line, to <out.pdf>.expected.txt so it can be
   compared with what Ghostscript's text extraction recovers.

   Class loading is headless: no display is opened. The printdev .do
   files must already be installed under $ANDREWDIR/dlib/atk. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <andrewos.h>
#include <class.h>
#include <printfont.ih>
#include <printdev.ih>

extern char *AndrewDir(char *str);

static FILE *expected = NULL;

/* writes one Latin-1 string to the expected-text file as UTF-8 */
static void Expect(char *s, long len)
{
    long i;

    if (expected == NULL)
	return;
    for (i = 0; i < len; i++) {
	unsigned char c = (unsigned char)s[i];

	if (c < 0x80)
	    fputc(c, expected);
	else {
	    fputc(0xC0 | (c >> 6), expected);
	    fputc(0x80 | (c & 0x3F), expected);
	}
    }
    fputc('\n', expected);
}

static void Text(struct printdev *d, char *family, long style, double size,
		 double x, double y, char *s, int expect)
{
    struct printfont *f = printfont_Lookup(family, style);

    printdev_SetFont(d, f, size);
    printdev_ShowText(d, x, y, s, (long)strlen(s));
    if (expect)
	Expect(s, (long)strlen(s));
}

static void Title(struct printdev *d, char *s)
{
    printdev_SetRGB(d, 0, 0, 0);
    Text(d, "andysans", printfont_BOLD, 14, 36, 750, s, 1);
}

static void PageLines(struct printdev *d)
{
    int i;
    double dashes[4][2];

    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 1: lines and curves");
    printdev_SetRGB(d, 0, 0, 0);
    for (i = 0; i < 6; i++) {
	printdev_SetLineWidth(d, 0.5 + i);
	printdev_MoveTo(d, 72, 700 - i * 20);
	printdev_LineTo(d, 300, 700 - i * 20);
	printdev_Stroke(d);
    }
    dashes[0][0] = 6; dashes[0][1] = 3;
    dashes[1][0] = 1; dashes[1][1] = 4;
    dashes[2][0] = 12; dashes[2][1] = 6;
    dashes[3][0] = 0; dashes[3][1] = 0;
    printdev_SetLineWidth(d, 2);
    for (i = 0; i < 4; i++) {
	printdev_SetDash(d, dashes[i][0], dashes[i][1]);
	printdev_MoveTo(d, 340, 700 - i * 20);
	printdev_LineTo(d, 540, 700 - i * 20);
	printdev_Stroke(d);
    }
    printdev_SetDash(d, 0, 0);
    printdev_SetLineWidth(d, 3);
    printdev_SetRGB(d, 0.7, 0, 0);
    printdev_MoveTo(d, 72, 500);
    printdev_CurveTo(d, 150, 620, 230, 380, 300, 500);
    printdev_Stroke(d);
    printdev_SetRGB(d, 0, 0, 0.7);
    printdev_MoveTo(d, 340, 500);
    printdev_CurveTo(d, 380, 600, 500, 600, 540, 500);
    printdev_CurveTo(d, 500, 400, 380, 400, 340, 500);
    printdev_ClosePath(d);
    printdev_Stroke(d);
    printdev_SetRGB(d, 0, 0.5, 0);
    printdev_SetLineWidth(d, 1);
    printdev_MoveTo(d, 72, 300);
    printdev_LineTo(d, 180, 380);
    printdev_LineTo(d, 288, 300);
    printdev_LineTo(d, 396, 380);
    printdev_LineTo(d, 504, 300);
    printdev_Stroke(d);
    printdev_EndPage(d);
}

static void PageShapes(struct printdev *d)
{
    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 2: shapes and colour");
    printdev_SetLineWidth(d, 4);

    printdev_SetRGB(d, 1, 0.8, 0.2);
    printdev_Rect(d, 72, 600, 150, 100);
    printdev_Fill(d);
    printdev_SetRGB(d, 0.2, 0.2, 0.8);
    printdev_Rect(d, 252, 600, 150, 100);
    printdev_Stroke(d);
    printdev_SetRGB(d, 0.9, 0.3, 0.3);
    printdev_Rect(d, 432, 600, 100, 100);
    printdev_FillStroke(d);

    printdev_SetRGB(d, 0.3, 0.8, 0.5);
    printdev_Ellipse(d, 72, 440, 150, 100);
    printdev_Fill(d);
    printdev_SetRGB(d, 0.1, 0.1, 0.1);
    printdev_Ellipse(d, 252, 440, 150, 100);
    printdev_Stroke(d);
    printdev_SetRGB(d, 0.8, 0.4, 0.9);
    printdev_Ellipse(d, 432, 440, 100, 100);
    printdev_FillStroke(d);

    printdev_SetRGB(d, 0.5, 0.5, 0.5);
    printdev_MoveTo(d, 72, 300);
    printdev_LineTo(d, 222, 300);
    printdev_LineTo(d, 147, 400);
    printdev_ClosePath(d);
    printdev_Fill(d);
    {
	int i;

	for (i = 0; i < 8; i++) {
	    printdev_SetRGB(d, i / 7.0, 0, 1 - i / 7.0);
	    printdev_Rect(d, 72 + i * 60, 200, 56, 60);
	    printdev_Fill(d);
	    printdev_SetRGB(d, i / 7.0, i / 7.0, i / 7.0);
	    printdev_Rect(d, 72 + i * 60, 120, 56, 60);
	    printdev_Fill(d);
	}
    }
    printdev_EndPage(d);
}

static void PageState(struct printdev *d)
{
    int i;

    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 3: clipping, save/restore, transforms");
    printdev_SetLineWidth(d, 1);

    /* a clipped band of diagonal lines */
    printdev_Save(d);
    printdev_ClipRect(d, 72, 600, 200, 100);
    printdev_SetRGB(d, 0, 0, 0.6);
    for (i = 0; i < 40; i++) {
	printdev_MoveTo(d, 40 + i * 10, 580);
	printdev_LineTo(d, 140 + i * 10, 720);
	printdev_Stroke(d);
    }
    printdev_Restore(d);
    /* after Restore the clip is gone, and so is the blue */
    printdev_SetRGB(d, 0.6, 0, 0);
    printdev_Rect(d, 300, 600, 100, 100);
    printdev_Stroke(d);

    /* the same small figure drawn under different transforms */
    for (i = 0; i < 4; i++) {
	printdev_Save(d);
	printdev_Translate(d, 100 + i * 130, 450);
	printdev_Rotate(d, i * 30);
	printdev_Scale(d, 1.0 + i * 0.25, 1.0);
	printdev_SetRGB(d, 0.1 * i, 0.5, 0.2);
	printdev_Rect(d, 0, 0, 50, 30);
	printdev_Stroke(d);
	printdev_MoveTo(d, 0, 0);
	printdev_LineTo(d, 50, 30);
	printdev_Stroke(d);
	printdev_Restore(d);
    }

    /* nested clips and nested saves */
    printdev_Save(d);
    printdev_ClipRect(d, 72, 250, 300, 120);
    printdev_Save(d);
    printdev_ClipRect(d, 150, 280, 300, 120);
    printdev_SetRGB(d, 0.9, 0.5, 0);
    printdev_Ellipse(d, 60, 240, 400, 180);
    printdev_Fill(d);
    printdev_Restore(d);
    printdev_SetRGB(d, 0, 0, 0);
    printdev_SetLineWidth(d, 2);
    printdev_Rect(d, 72, 250, 300, 120);
    printdev_Stroke(d);
    printdev_Restore(d);
    printdev_SetRGB(d, 0, 0, 0);
    Text(d, "andy", 0, 12, 72, 200, "Text after the clip is restored", 1);
    printdev_EndPage(d);
}

struct facespec {
    char *family;
    char *label;
    long style;
};

static void PageText(struct printdev *d)
{
    static struct facespec faces[] = {
	{"andy", "Times-Roman", 0},
	{"andy", "Times-Italic", printfont_ITALIC},
	{"andy", "Times-Bold", printfont_BOLD},
	{"andy", "Times-BoldItalic", printfont_BOLD | printfont_ITALIC},
	{"andysans", "Helvetica", 0},
	{"andysans", "Helvetica-Oblique", printfont_ITALIC},
	{"andysans", "Helvetica-Bold", printfont_BOLD},
	{"andysans", "Helvetica-BoldOblique", printfont_BOLD | printfont_ITALIC},
	{"andytype", "Courier", 0},
	{"andytype", "Courier-Oblique", printfont_ITALIC},
	{"andytype", "Courier-Bold", printfont_BOLD},
	{"andytype", "Courier-BoldOblique", printfont_BOLD | printfont_ITALIC}
    };
    char line[256], acc[100];
    int i, c, n;
    double y = 715;
    struct printfont *f;

    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 4: text");
    printdev_SetRGB(d, 0, 0, 0);
    for (i = 0; i < 12; i++) {
	snprintf(line, sizeof(line), "%s: Hamburgefonstiv 0123 (paren) \\ back", faces[i].label);
	Text(d, faces[i].family, faces[i].style, 13, 54, y, line, 1);
	y -= 20;
    }
    /* Latin-1 accented characters, two rows of 32 */
    for (c = 0xC0, n = 0; n < 2; n++) {
	int k;

	for (k = 0; k < 32; k++, c++)
	    acc[k] = (char)c;
	acc[32] = '\0';
	Text(d, "andy", 0, 16, 54, y, acc, 1);
	y -= 22;
    }
    for (c = 0xA1, n = 0; n < 1; n++) {
	int k;

	for (k = 0; k < 31; k++, c++)
	    acc[k] = (char)c;
	acc[31] = '\0';
	Text(d, "andysans", 0, 14, 54, y, acc, 1);
	y -= 22;
    }
    Text(d, "andy", 0, 14, 54, y, "caf\351 na\357ve \311cole \374ber \361 \337 \370 \345", 1);
    y -= 22;
    /* text under a transform, and a measured underline */
    printdev_Save(d);
    printdev_Translate(d, 54, y - 40);
    printdev_Rotate(d, 15);
    Text(d, "andy", printfont_ITALIC, 18, 0, 0, "Rotated text", 1);
    printdev_Restore(d);
    y -= 90;
    f = printfont_Lookup("andy", 0);
    {
	char *s = "Underlined with AFM metrics";
	double w = printfont_StringWidth(f, s, (long)strlen(s), 14);
	double up = printfont_UnderlinePosition(f, 14);
	double ut = printfont_UnderlineThickness(f, 14);

	Text(d, "andy", 0, 14, 54, y, s, 1);
	printdev_SetLineWidth(d, ut);
	printdev_MoveTo(d, 54, y + up);
	printdev_LineTo(d, 54 + w, y + up);
	printdev_Stroke(d);
    }
    y -= 30;
    /* symbolic fonts: not part of the expected-text check */
    Text(d, "symbol", 0, 14, 54, y, "abgd ABGD 0123 \140\141\142", 0);
    y -= 22;
    Text(d, "zapfdingbats", 0, 14, 54, y, "abcdef 123456", 0);
    printdev_EndPage(d);
}

static void PageImages(struct printdev *d)
{
    unsigned char gray[16 * 16], rgb[32 * 32 * 3];
    int x, y;

    for (y = 0; y < 16; y++)
	for (x = 0; x < 16; x++)
	    gray[y * 16 + x] = (unsigned char)(x * 16 + y);
    for (y = 0; y < 32; y++)
	for (x = 0; x < 32; x++) {
	    unsigned char *p = rgb + (y * 32 + x) * 3;

	    p[0] = (unsigned char)(x * 8);
	    p[1] = (unsigned char)(y * 8);
	    p[2] = (unsigned char)(((x / 4 + y / 4) & 1) ? 255 : 0);
	}
    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 5: images (gray ramp is dark at the left)");
    printdev_Image(d, 72, 560, 128, 128, 16, 16, 1, gray);
    printdev_Image(d, 240, 560, 64, 64, 16, 16, 1, gray);
    printdev_Image(d, 72, 350, 160, 160, 32, 32, 3, rgb);
    printdev_Image(d, 260, 350, 80, 40, 32, 32, 3, rgb);
    printdev_Save(d);
    printdev_Translate(d, 400, 300);
    printdev_Rotate(d, 20);
    printdev_Image(d, 0, 0, 100, 100, 32, 32, 3, rgb);
    printdev_Restore(d);
    printdev_SetRGB(d, 0, 0, 0);
    printdev_SetLineWidth(d, 1);
    printdev_Rect(d, 72, 560, 128, 128);
    printdev_Stroke(d);
    printdev_EndPage(d);
}

static void PageLandscape(struct printdev *d)
{
    printdev_BeginPage(d, 792, 612);
    Title(d, "Page 6: landscape page size");
    printdev_SetRGB(d, 0.2, 0.4, 0.8);
    printdev_SetLineWidth(d, 6);
    printdev_Rect(d, 20, 20, 752, 572);
    printdev_Stroke(d);
    printdev_SetRGB(d, 0, 0, 0);
    Text(d, "andy", 0, 24, 72, 300, "The page is 792 by 612 points.", 1);
    printdev_EndPage(d);
}

/* Raw PostScript: psdev draws the blue box, pdfdev declines. */
static void PagePassthrough(struct printdev *d, char *classname)
{
    static char ps[] = "0 0.4 1 setrgbcolor 100 300 200 100 rectfill";
    boolean ok, other;

    printdev_BeginPage(d, 612, 792);
    Title(d, "Page 7: raw PostScript passthrough (blue box on PostScript only)");
    ok = printdev_Passthrough(d, "PostScript", ps, (long)strlen(ps));
    other = printdev_Passthrough(d, "troff", ps, (long)strlen(ps));
    printdev_EndPage(d);
    fprintf(stderr, "printdevtest: %s Passthrough(PostScript)=%d Passthrough(troff)=%d\n",
	    classname, ok ? 1 : 0, other ? 1 : 0);
}

static int Draw(char *classname, char *path, char *title)
{
    struct printdev *d = (struct printdev *)class_NewObject(classname);

    if (d == NULL) {
	fprintf(stderr, "printdevtest: cannot create %s\n", classname);
	return 1;
    }
    if (!printdev_Open(d, path, title)) {
	fprintf(stderr, "printdevtest: cannot open %s\n", path);
	return 1;
    }
    PageLines(d);
    PageShapes(d);
    PageState(d);
    PageText(d);
    PageImages(d);
    PageLandscape(d);
    PagePassthrough(d, classname);
    if (!printdev_Close(d)) {
	fprintf(stderr, "printdevtest: write error on %s\n", path);
	return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    char exppath[1100];
    int rc;

    if (argc < 2 || argc > 3) {
	fprintf(stderr, "usage: %s out.pdf [out.ps]\n", argv[0]);
	return 2;
    }
    class_Init(AndrewDir("/dlib/atk"));
    snprintf(exppath, sizeof(exppath), "%s.expected.txt", argv[1]);
    expected = fopen(exppath, "w");
    rc = Draw("pdfdev", argv[1], "printdev test");
    if (rc == 0 && argc == 3) {
	if (expected != NULL) {
	    fclose(expected);
	    expected = NULL;
	}
	rc = Draw("psdev", argv[2], "printdev test");
    }
    if (expected != NULL)
	fclose(expected);
    return rc;
}
