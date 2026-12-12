/* printgraphic: a graphic that draws on a printdev; see printgr.ch.

   Mapping from the screen model:
   - A point (x, y) of the logical bounds goes to (x - left,
     height - (y - top)) on the device.  Lines and outlines run through
     pixel centres (+0.5), one point wide unless a wider line is set, so
     DrawRectSize(x, y, w, h) covers w + 1 by h + 1 as on X; fills cover
     exactly their rectangle or polygon.
   - Colour: the foreground and background colours (names resolved with
     print_LookUpColor; an unknown name leaves the colour unchanged).  A
     tile from GrayPattern n/d is the mix of n/d foreground with the
     background, quantized to sixteenths as on X; WhitePattern is the
     background, BlackPattern the foreground.  A tile that is not ours
     counts as the foreground.
   - Transfer modes: COPY paints the tile's colour; BLACK, INVERT, XOR
     and OR paint the foreground (over the background they stand for
     what the screen shows; a white tile paints nothing in XOR and OR);
     WHITE paints the background; AND paints the background for a white
     tile and nothing otherwise (no partial wash); DEST paints nothing.
   - Text: the current fontdesc is mapped to a print font by family and
     bold/italic, at its point size; alignment flags use that font's
     ascent and descent rounded up, as the metrics the view measured
     with (see the devmetrics table below).
   - Clipping: the bounding box of the clipping region, as a device
     clip inside a Save; cleared clipping restores. */

#include <andrewos.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <string.h>
#include <class.h>
#include <rect.h>
#include <point.h>
#include <graphic.ih>
#include <fontdesc.ih>
#include <region.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>
#include <printgr.eh>

#define NLEVELS 17	/* gray tiles in sixteenths, as on X */
static struct printgraphic *tiles[NLEVELS];

/* ---- font metrics from the print fonts ---- */

/* one glyph of an icon font: its bitmap rows (MSB first) and placement */
struct pgicon {
    int w, h;			/* box */
    int ox, oy;			/* origin: from the left edge, from the top (the baseline) */
    int sx;			/* advance */
    unsigned char *bits;	/* h rows of (w + 7) / 8 bytes; NULL: no glyph */
};

struct pgfont {
    struct pgfont *next;
    struct fontdesc *fd;
    struct printfont *pf;
    struct pgicon *icons;	/* an icon font: fontdesc_NumIcons glyphs; else NULL */
    double size;
    long asc, desc;		/* rounded up, points */
    short widths[fontdesc_NumIcons];
    short heights[fontdesc_NumIcons];
    struct FontSummary sum;
};
static struct pgfont *pgfonts = NULL;

extern char *AndrewDir(char *str);

/* "a,b" after a keyword */
static void TwoInts(char *s, int *a, int *b)
{
    char *e;

    *a = (int) strtol(s, &e, 10);
    *b = (*e == ',') ? (int) strtol(e + 1, NULL, 10) : 0;
}

/* An icon font has no print font: its glyphs are the bitmaps of its
   .fdb source, installed in lib/printfonts as <family><size>.fdb.
   Returns NULL if there is no such file. */
static struct pgicon *LoadIcons(char *family, long size)
{
    char path[1024], line[512], name[256];
    FILE *f;
    struct pgicon *icons, *cur = NULL;
    int row = -1, i, n;
    char *p;

    if (family == NULL || strlen(family) > 200 || strchr(family, '/') != NULL)
	return NULL;
    snprintf(name, sizeof(name), "/lib/printfonts/%s%ld.fdb", family, size);
    snprintf(path, sizeof(path), "%s", AndrewDir(name));
    if ((f = fopen(path, "r")) == NULL)
	return NULL;
    icons = (struct pgicon *) calloc(fontdesc_NumIcons, sizeof(struct pgicon));
    if (icons == NULL) {
	fclose(f);
	return NULL;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
	if (strncmp(line, "$character ", 11) == 0) {
	    n = (int) strtol(line + 11, NULL, 10);
	    cur = (n >= 0 && n < fontdesc_NumIcons) ? &icons[n] : NULL;
	    row = -1;
	}
	else if (cur == NULL)
	    continue;
	else if (strncmp(line, "$box ", 5) == 0)
	    TwoInts(line + 5, &cur->w, &cur->h);
	else if (strncmp(line, "$origin ", 8) == 0)
	    TwoInts(line + 8, &cur->ox, &cur->oy);
	else if (strncmp(line, "$spacing ", 9) == 0)
	    TwoInts(line + 9, &cur->sx, &i);
	else if (strncmp(line, "$raster", 7) == 0) {
	    if (cur->w <= 0 || cur->h <= 0 || cur->w > 1024 || cur->h > 1024) {
		cur = NULL;
		continue;
	    }
	    cur->bits = (unsigned char *) calloc(cur->h, (cur->w + 7) / 8);
	    row = 0;
	}
	else if (row >= 0 && row < cur->h && cur->bits != NULL && line[0] != '$') {
	    unsigned char *r = cur->bits + row * ((cur->w + 7) / 8);

	    for (p = line, i = 0; i < (cur->w + 7) / 8 && isxdigit((unsigned char) p[0])
		     && isxdigit((unsigned char) p[1]); p += 2, i++) {
		char hex[3];

		hex[0] = p[0]; hex[1] = p[1]; hex[2] = '\0';
		r[i] = (unsigned char) strtol(hex, NULL, 16);
	    }
	    row++;
	}
    }
    fclose(f);
    return icons;
}

static struct pgfont *PgFont(struct fontdesc *fd)
{
    struct pgfont *p;
    long style, i, maxw = 0;
    char *family;

    if (fd == NULL)
	fd = fontdesc_Create("andysans", fontdesc_Plain, 12);
    for (p = pgfonts; p != NULL; p = p->next)
	if (p->fd == fd)
	    return p;
    p = (struct pgfont *) malloc(sizeof(struct pgfont));
    if (p == NULL)
	return NULL;
    p->fd = fd;
    family = fontdesc_GetFontFamily(fd);
    style = fontdesc_GetFontStyle(fd);
    p->pf = printfont_Lookup(family != NULL ? family : "andysans",
			     style & (printfont_BOLD | printfont_ITALIC));
    p->size = (double) fontdesc_GetFontSize(fd);
    if (p->size <= 0)
	p->size = 12.0;
    if (p->pf == NULL) {
	free(p);
	return NULL;
    }
    p->icons = LoadIcons(family, fontdesc_GetFontSize(fd));
    if (p->icons != NULL) {
	p->asc = p->desc = 0;
	for (i = 0; i < fontdesc_NumIcons; i++) {
	    struct pgicon *c = &p->icons[i];

	    p->widths[i] = (short) c->sx;
	    p->heights[i] = (short) c->h;
	    if (c->oy > p->asc) p->asc = c->oy;
	    if (c->h - c->oy > p->desc) p->desc = c->h - c->oy;
	    if (p->widths[i] > maxw)
		maxw = p->widths[i];
	}
    }
    else {
	p->asc = (long) ceil(printfont_Ascent(p->pf, p->size) - 1e-6);
	p->desc = (long) ceil(printfont_Descent(p->pf, p->size) - 1e-6);
	if (p->desc < 0)
	    p->desc = 0;
	for (i = 0; i < fontdesc_NumIcons; i++) {
	    p->widths[i] = (short) floor(printfont_CharWidth(p->pf, (int) i, p->size) + 0.5);
	    p->heights[i] = (short) (p->asc + p->desc);
	    if (p->widths[i] > maxw)
		maxw = p->widths[i];
	}
    }
    p->sum.maxWidth = (short) maxw;
    p->sum.maxSpacing = (short) maxw;
    p->sum.maxHeight = (short) (p->asc + p->desc);
    p->sum.newlineHeight = (short) (p->asc + p->desc);
    p->sum.maxBelow = (short) p->desc;
    p->sum.maxLeft = 0;
    p->next = pgfonts;
    pgfonts = p;
    return p;
}

static double PgWidth(struct pgfont *p, char *text, long len)
{
    long i, w = 0;

    if (p->icons == NULL)
	return printfont_StringWidth(p->pf, text, len, p->size);
    for (i = 0; i < len; i++)
	w += p->widths[(unsigned char) text[i]];
    return (double) w;
}

static boolean DmHandles(struct graphic *gr)
{
    return class_IsTypeByName(class_GetTypeName(gr), "printgraphic");
}

static long DmTextSize(struct fontdesc *fd, struct graphic *gr, char *text, long len)
{
    struct pgfont *p = PgFont(fd);

    if (p == NULL || text == NULL || len <= 0)
	return 0;
    return (long) floor(PgWidth(p, text, len) + 0.5);
}

static short *DmWidthTable(struct fontdesc *fd, struct graphic *gr)
{
    struct pgfont *p = PgFont(fd);

    return p != NULL ? p->widths : NULL;
}

static short *DmHeightTable(struct fontdesc *fd, struct graphic *gr)
{
    struct pgfont *p = PgFont(fd);

    return p != NULL ? p->heights : NULL;
}

static struct FontSummary *DmSummary(struct fontdesc *fd, struct graphic *gr)
{
    static struct FontSummary none;
    struct pgfont *p = PgFont(fd);

    return p != NULL ? &p->sum : &none;
}

static void DmCharSummary(struct fontdesc *fd, struct graphic *gr, char c, struct fontdesc_charInfo *ci)
{
    struct pgfont *p = PgFont(fd);

    memset(ci, 0, sizeof(*ci));
    if (p == NULL)
	return;
    ci->width = p->widths[(unsigned char) c];
    ci->xSpacing = ci->width;
    ci->height = (short) (p->asc + p->desc);
    ci->yOriginOffset = (short) p->asc;
    if (p->icons != NULL) {
	struct pgicon *g = &p->icons[(unsigned char) c];

	ci->width = (short) g->w;
	ci->height = (short) g->h;
	ci->xOriginOffset = (short) g->ox;
	ci->yOriginOffset = (short) g->oy;
    }
}

static struct fontdesc_devmetrics devmetrics = {
    DmHandles, DmTextSize, DmWidthTable, DmHeightTable, DmSummary, DmCharSummary
};

/* ---- coordinates and colour ---- */

static double DX(struct printgraphic *self, double x)
{
    return x - (double) printgraphic_GetLogicalLeft(self);
}

static double DY(struct printgraphic *self, double y)
{
    return (double) printgraphic_GetLogicalHeight(self) - (y - (double) printgraphic_GetLogicalTop(self));
}

static double TileLevel(struct graphic *tile)
{
    if (tile == NULL)
	return 1.0;
    if (!class_IsTypeByName(class_GetTypeName(tile), "printgraphic"))
	return 1.0;
    if (((struct printgraphic *) tile)->tilelevel < 0)
	return 1.0;
    return ((struct printgraphic *) tile)->tilelevel;
}

/* Set the device colour for painting with tile in the current transfer
   mode; FALSE if nothing is to be painted. */
static boolean PaintColor(struct printgraphic *self, struct graphic *tile)
{
    struct graphic *g = (struct graphic *) self;
    double fg[3], bg[3], lev = TileLevel(tile);
    double *c = fg;
    double mix[3];
    int i;

    if (self->dev == NULL)
	return FALSE;
    fg[0] = g->foreRed / 65535.0; fg[1] = g->foreGreen / 65535.0; fg[2] = g->foreBlue / 65535.0;
    bg[0] = g->backRed / 65535.0; bg[1] = g->backGreen / 65535.0; bg[2] = g->backBlue / 65535.0;
    switch (g->transferMode) {
	case graphic_WHITE:
	    c = bg;
	    break;
	case graphic_BLACK:
	case graphic_INVERT:
	    c = fg;
	    break;
	case graphic_XOR:
	case graphic_OR:
	    if (lev <= 0.0)
		return FALSE;
	    c = fg;
	    break;
	case graphic_AND:
	    if (lev > 0.0)
		return FALSE;
	    c = bg;
	    break;
	case graphic_DEST:
	    return FALSE;
	default:	/* COPY and anything else */
	    for (i = 0; i < 3; i++)
		mix[i] = fg[i] * lev + bg[i] * (1.0 - lev);
	    c = mix;
	    break;
    }
    if (!self->devstate || c[0] != self->lastrgb[0] || c[1] != self->lastrgb[1] || c[2] != self->lastrgb[2]) {
	printdev_SetRGB(self->dev, c[0], c[1], c[2]);
	if (!self->devstate)
	    self->lastlw = -1.0;
	self->devstate = TRUE;
	for (i = 0; i < 3; i++)
	    self->lastrgb[i] = c[i];
    }
    return TRUE;
}

/* called after PaintColor, so the device state is known */
static void LineSetup(struct printgraphic *self)
{
    short w = printgraphic_GetLineWidth(self);
    double lw = w > 1 ? (double) w : 1.0;

    if (lw != self->lastlw) {
	printdev_SetLineWidth(self->dev, lw);
	self->lastlw = lw;
    }
}

static void Unsupported(struct printgraphic *self, char *what)
{
    self->unsupported++;
    fprintf(stderr, "printgraphic: %s is not supported when printing\n", what);
}

/* ---- class ---- */

boolean printgraphic__InitializeClass(struct classheader *classID)
{
    fontdesc_SetDeviceMetrics(&devmetrics);
    return TRUE;
}

boolean printgraphic__InitializeObject(struct classheader *classID, struct printgraphic *self)
{
    self->dev = NULL;
    self->tilelevel = -1.0;
    self->clipped = FALSE;
    self->unsupported = 0;
    self->devstate = FALSE;
    return TRUE;
}

void printgraphic__SetDevice(struct printgraphic *self, struct printdev *d, long width, long height)
{
    struct graphic *g = (struct graphic *) self;

    self->dev = d;
    self->clipped = FALSE;
    self->devstate = FALSE;
    rectangle_SetRectSize(&g->localBounds, 0, 0, width, height);
    rectangle_SetRectSize(&g->visualBounds, 0, 0, width, height);
    point_SetPt(&g->savedOrigin, 0, 0);
    point_SetPt(&g->enclosedOrigin, 0, 0);
    point_SetPt(&g->currentPoint, 0, 0);
    g->transferMode = graphic_COPY;
    g->lineWidth = 1;
    if (g->clippingRegion != NULL) {
	region_Destroy(g->clippingRegion);
	g->clippingRegion = NULL;
    }
}

void printgraphic__Finish(struct printgraphic *self)
{
    if (self->clipped && self->dev != NULL)
	printdev_Restore(self->dev);
    self->clipped = FALSE;
    self->devstate = FALSE;
}

long printgraphic__Unsupported(struct printgraphic *self)
{
    return self->unsupported;
}

/* ---- lines and outlines ---- */

void printgraphic__DrawLineTo(struct printgraphic *self, long XEnd, long YEnd)
{
    struct graphic *g = (struct graphic *) self;
    long x0 = point_X(&g->currentPoint), y0 = point_Y(&g->currentPoint);

    point_SetPt(&g->currentPoint, XEnd, YEnd);
    if (!PaintColor(self, NULL))
	return;
    LineSetup(self);
    printdev_MoveTo(self->dev, DX(self, x0 + 0.5), DY(self, y0 + 0.5));
    printdev_LineTo(self->dev, DX(self, XEnd + 0.5), DY(self, YEnd + 0.5));
    printdev_Stroke(self->dev);
}

void printgraphic__DrawLine(struct printgraphic *self, long DeltaX, long DeltaY)
{
    struct graphic *g = (struct graphic *) self;

    printgraphic_DrawLineTo(self, point_X(&g->currentPoint) + DeltaX, point_Y(&g->currentPoint) + DeltaY);
}

void printgraphic__DrawRectSize(struct printgraphic *self, long x, long y, long width, long height)
{
    if (width < 0 || height < 0 || !PaintColor(self, NULL))
	return;
    LineSetup(self);
    printdev_Rect(self->dev, DX(self, x + 0.5), DY(self, y + 0.5 + height), (double) width, (double) height);
    printdev_Stroke(self->dev);
}

static void PolyPath(struct printgraphic *self, struct point *pts, short n, double off, boolean close)
{
    short i;

    printdev_MoveTo(self->dev, DX(self, point_X(&pts[0]) + off), DY(self, point_Y(&pts[0]) + off));
    for (i = 1; i < n; i++)
	printdev_LineTo(self->dev, DX(self, point_X(&pts[i]) + off), DY(self, point_Y(&pts[i]) + off));
    if (close)
	printdev_ClosePath(self->dev);
}

void printgraphic__DrawPolygon(struct printgraphic *self, struct point *PointArray, short PointCount)
{
    if (PointArray == NULL || PointCount < 2 || !PaintColor(self, NULL))
	return;
    LineSetup(self);
    PolyPath(self, PointArray, PointCount, 0.5, TRUE);
    printdev_Stroke(self->dev);
}

void printgraphic__DrawPath(struct printgraphic *self, struct point *PointArray, short PointCount)
{
    if (PointArray == NULL || PointCount < 2 || !PaintColor(self, NULL))
	return;
    LineSetup(self);
    PolyPath(self, PointArray, PointCount, 0.5, FALSE);
    printdev_Stroke(self->dev);
}

void printgraphic__DrawOvalSize(struct printgraphic *self, long x, long y, long width, long height)
{
    if (width < 0 || height < 0 || !PaintColor(self, NULL))
	return;
    LineSetup(self);
    printdev_Ellipse(self->dev, DX(self, x + 0.5), DY(self, y + 0.5 + height), (double) width, (double) height);
    printdev_Stroke(self->dev);
}

/* An arc of the ellipse in the box: start is degrees clockwise from
   12 o'clock, offset the clockwise sweep (negative: anticlockwise), as
   the screen takes them.  Drawn as short chords. */
static void ArcPath(struct printgraphic *self, double x, double y, double w, double h,
		    short start, short offset, boolean wedge)
{
    double cx = x + w / 2.0, cy = y + h / 2.0;
    double a0 = (90.0 - start) * M_PI / 180.0, sweep = -offset * M_PI / 180.0, a;
    int i, n = (int) (fabs((double) offset) / 5.0) + 1;

    if (wedge)
	printdev_MoveTo(self->dev, DX(self, cx), DY(self, cy));
    for (i = 0; i <= n; i++) {
	a = a0 + sweep * i / n;
	if (i == 0 && !wedge)
	    printdev_MoveTo(self->dev, DX(self, cx + w / 2.0 * cos(a)), DY(self, cy - h / 2.0 * sin(a)));
	else
	    printdev_LineTo(self->dev, DX(self, cx + w / 2.0 * cos(a)), DY(self, cy - h / 2.0 * sin(a)));
    }
    if (wedge)
	printdev_ClosePath(self->dev);
}

void printgraphic__DrawArcSize(struct printgraphic *self, long x, long y, long width, long height, short StartAngle, short OffsetAngle)
{
    if (width < 0 || height < 0 || !PaintColor(self, NULL))
	return;
    LineSetup(self);
    ArcPath(self, x + 0.5, y + 0.5, (double) width, (double) height, StartAngle, OffsetAngle, FALSE);
    printdev_Stroke(self->dev);
}

void printgraphic__DrawTrapezoid(struct printgraphic *self, long topX, long topY, long topWidth, long bottomX, long bottomY, long bottomWidth)
{
    struct point p[4];

    point_SetPt(&p[0], topX, topY);
    point_SetPt(&p[1], topX + topWidth, topY);
    point_SetPt(&p[2], bottomX + bottomWidth, bottomY);
    point_SetPt(&p[3], bottomX, bottomY);
    printgraphic_DrawPolygon(self, p, 4);
}

void printgraphic__DrawRgn(struct printgraphic *self, struct region *Rgn)
{
    Unsupported(self, "DrawRgn");
}

/* ---- fills ---- */

void printgraphic__FillRectSize(struct printgraphic *self, long x, long y, long width, long height, struct graphic *Tile)
{
    if (width <= 0 || height <= 0 || !PaintColor(self, Tile))
	return;
    printdev_Rect(self->dev, DX(self, (double) x), DY(self, (double) (y + height)), (double) width, (double) height);
    printdev_Fill(self->dev);
}

void printgraphic__FillTrapezoid(struct printgraphic *self, long topX, long topY, long topWidth, long bottomX, long bottomY, long bottomWidth, struct graphic *Tile)
{
    struct point p[4];

    point_SetPt(&p[0], topX, topY);
    point_SetPt(&p[1], topX + topWidth, topY);
    point_SetPt(&p[2], bottomX + bottomWidth, bottomY);
    point_SetPt(&p[3], bottomX, bottomY);
    printgraphic_FillPolygon(self, p, 4, Tile);
}

void printgraphic__FillPolygon(struct printgraphic *self, struct point *PointArray, short PointCount, struct graphic *Tile)
{
    if (PointArray == NULL || PointCount < 3 || !PaintColor(self, Tile))
	return;
    PolyPath(self, PointArray, PointCount, 0.0, TRUE);
    printdev_Fill(self->dev);
}

void printgraphic__FillOvalSize(struct printgraphic *self, long x, long y, long width, long height, struct graphic *Tile)
{
    if (width <= 0 || height <= 0 || !PaintColor(self, Tile))
	return;
    printdev_Ellipse(self->dev, DX(self, (double) x), DY(self, (double) (y + height)), (double) width, (double) height);
    printdev_Fill(self->dev);
}

void printgraphic__FillArcSize(struct printgraphic *self, long x, long y, long width, long height, short StartAngle, short OffsetAngle, struct graphic *Tile)
{
    if (width <= 0 || height <= 0 || !PaintColor(self, Tile))
	return;
    ArcPath(self, (double) x, (double) y, (double) width, (double) height, StartAngle, OffsetAngle, TRUE);
    printdev_Fill(self->dev);
}

/* a rounded rectangle: four quarter-ellipse corners joined by straight sides */
void printgraphic__FillRRectSize(struct printgraphic *self, long x, long y, long width, long height, long cornerWidth, long cornerHeight, struct graphic *Tile)
{
    double rx, ry, k = 0.5523;
    double l, r, t, b;

    if (width <= 0 || height <= 0 || !PaintColor(self, Tile))
	return;
    rx = cornerWidth;
    ry = cornerHeight;
    if (rx > width / 2.0) rx = width / 2.0;
    if (ry > height / 2.0) ry = height / 2.0;
    if (rx < 0) rx = 0;
    if (ry < 0) ry = 0;
    l = DX(self, (double) x);
    r = DX(self, (double) (x + width));
    t = DY(self, (double) y);
    b = DY(self, (double) (y + height));
    printdev_MoveTo(self->dev, l + rx, b);
    printdev_LineTo(self->dev, r - rx, b);
    printdev_CurveTo(self->dev, r - rx + k * rx, b, r, b + ry - k * ry, r, b + ry);
    printdev_LineTo(self->dev, r, t - ry);
    printdev_CurveTo(self->dev, r, t - ry + k * ry, r - rx + k * rx, t, r - rx, t);
    printdev_LineTo(self->dev, l + rx, t);
    printdev_CurveTo(self->dev, l + rx - k * rx, t, l, t - ry + k * ry, l, t - ry);
    printdev_LineTo(self->dev, l, b + ry);
    printdev_CurveTo(self->dev, l, b + ry - k * ry, l + rx - k * rx, b, l + rx, b);
    printdev_ClosePath(self->dev);
    printdev_Fill(self->dev);
}

void printgraphic__FillRgn(struct printgraphic *self, struct region *Rgn, struct graphic *Tile)
{
    Unsupported(self, "FillRgn");
}

/* ---- text ---- */

/* An icon glyph with its origin at (x, y): each run of set pixels in a
   row is one filled rectangle, in the colour already set. */
static void DrawIcon(struct printgraphic *self, struct pgicon *c, long x, long y)
{
    int row, col, start, bpr = (c->w + 7) / 8, runs = 0;
    long left = x - c->ox, top = y - c->oy;

    for (row = 0; row < c->h; row++) {
	unsigned char *r = c->bits + row * bpr;

	for (col = 0; col < c->w; ) {
	    if (!(r[col >> 3] & (0x80 >> (col & 7)))) {
		col++;
		continue;
	    }
	    for (start = col; col < c->w && (r[col >> 3] & (0x80 >> (col & 7))); col++)
		;
	    printdev_Rect(self->dev, DX(self, (double) (left + start)), DY(self, (double) (top + row + 1)),
			  (double) (col - start), 1.0);
	    runs++;
	}
    }
    if (runs > 0)
	printdev_Fill(self->dev);
}

void printgraphic__DrawText(struct printgraphic *self, char *Text, long TextLength, short Operation)
{
    struct graphic *g = (struct graphic *) self;
    struct pgfont *p;
    double x = point_X(&g->currentPoint), y = point_Y(&g->currentPoint);

    if (Text == NULL || TextLength <= 0)
	return;
    p = PgFont(g->currentFont);
    if (p == NULL || !PaintColor(self, NULL))
	return;
    /* the screen's alignment rules, with this font's ascent and descent */
    if (Operation & (graphic_ATTOP | graphic_BETWEENTOPANDBOTTOM | graphic_ATBOTTOM))
	y += p->asc;
    if (Operation & graphic_BETWEENTOPANDBASELINE)
	y += p->asc >> 1;
    if (Operation & graphic_ATBOTTOM)
	y -= p->asc + p->desc;
    if (Operation & graphic_BETWEENTOPANDBOTTOM)
	y -= (p->asc + p->desc) >> 1;
    if (Operation & graphic_ATRIGHT)
	x -= PgWidth(p, Text, TextLength);
    else if (Operation & graphic_BETWEENLEFTANDRIGHT)
	x -= PgWidth(p, Text, TextLength) / 2.0;
    if (p->icons != NULL) {
	long i;

	for (i = 0; i < TextLength; i++) {
	    struct pgicon *c = &p->icons[(unsigned char) Text[i]];

	    if (c->bits != NULL)
		DrawIcon(self, c, (long) floor(x + 0.5), (long) y);
	    x += c->sx;
	}
	return;
    }
    printdev_SetFont(self->dev, p->pf, p->size);
    printdev_ShowText(self->dev, DX(self, x), DY(self, y), Text, TextLength);
}

void printgraphic__DrawString(struct printgraphic *self, char *Text, short Operation)
{
    if (Text != NULL)
	printgraphic_DrawText(self, Text, (long) strlen(Text), Operation);
}

/* ---- pixel operations: not on paper ---- */

void printgraphic__BitBlt(struct printgraphic *self, struct rectangle *SrcRect, struct graphic *DestGraphic, struct point *DstOrigin, struct rectangle *ClipRectList)
{
    Unsupported(self, "BitBlt");
}

void printgraphic__BitBltSize(struct printgraphic *self, long srcX, long srcY, long dstX, long dstY, long Width, long Height, struct graphic *DstGraphic, long clipX, long clipY, long clipWidth, long clipHeight)
{
    Unsupported(self, "BitBltSize");
}

void printgraphic__SetBitAtLoc(struct printgraphic *self, long XPos, long YPos, boolean NewValue)
{
    Unsupported(self, "SetBitAtLoc");
}

void printgraphic__WritePixImage(struct printgraphic *self, long DestX, long DestY, struct pixelimage *SrcPixels, long SrcX, long SrcY, long width, long height)
{
    Unsupported(self, "WritePixImage");
}

void printgraphic__ReadPixImage(struct printgraphic *self, long SrcX, long SrcY, struct pixelimage *DestPixels, long DestX, long DestY, long width, long height)
{
    Unsupported(self, "ReadPixImage");
}

void printgraphic__WriteImage(struct printgraphic *self, long DestX, long DestY, struct image *image, long SrcX, long SrcY, long width, long height)
{
    Unsupported(self, "WriteImage");
}

void printgraphic__ReadImage(struct printgraphic *self, long SrcX, long SrcY, struct image *DestImage, long DestX, long DestY, long width, long height)
{
    Unsupported(self, "ReadImage");
}

/* ---- clipping ---- */

static void ApplyClip(struct printgraphic *self)
{
    struct graphic *g = (struct graphic *) self;
    struct rectangle r;

    if (self->dev == NULL)
	return;
    if (self->clipped) {
	printdev_Restore(self->dev);
	self->clipped = FALSE;
	self->devstate = FALSE;	/* the restore brought back older colour and width */
    }
    if (g->clippingRegion == NULL)
	return;
    region_GetBoundingBox(g->clippingRegion, &r);
    printdev_Save(self->dev);
    self->clipped = TRUE;
    if (r.width < 0) r.width = 0;
    if (r.height < 0) r.height = 0;
    printdev_ClipRect(self->dev, DX(self, (double) r.left), DY(self, (double) (r.top + r.height)),
		      (double) r.width, (double) r.height);
}

void printgraphic__SetClippingRegion(struct printgraphic *self, struct region *region)
{
    super_SetClippingRegion(self, region);
    ApplyClip(self);
}

void printgraphic__SetClippingRect(struct printgraphic *self, struct rectangle *AdditionalRect)
{
    super_SetClippingRect(self, AdditionalRect);
    ApplyClip(self);
}

void printgraphic__ClearClippingRect(struct printgraphic *self)
{
    super_ClearClippingRect(self);
    ApplyClip(self);
}

/* ---- tiles ---- */

struct graphic *printgraphic__GrayPattern(struct printgraphic *self, short IntensityNum, short IntensityDenom)
{
    int n = IntensityNum;

    if (IntensityDenom != 16)
	n = (IntensityDenom > 0) ? (IntensityNum * 16) / IntensityDenom : 16;
    if (n < 0) n = 0;
    if (n > 16) n = 16;
    if (tiles[n] == NULL) {
	tiles[n] = printgraphic_New();
	if (tiles[n] == NULL)
	    return NULL;
	tiles[n]->tilelevel = n / 16.0;
    }
    return (struct graphic *) tiles[n];
}

struct graphic *printgraphic__WhitePattern(struct printgraphic *self)
{
    return printgraphic_GrayPattern(self, 0, 16);
}

struct graphic *printgraphic__BlackPattern(struct printgraphic *self)
{
    return printgraphic_GrayPattern(self, 16, 16);
}

/* ---- colour ---- */

static void ResolveColor(char *name, long *r, long *g, long *b)
{
    double dr, dg, db;

    if (name != NULL && print_LookUpColor(name, &dr, &dg, &db)) {
	*r = (long) (dr * 65535.0 + 0.5);
	*g = (long) (dg * 65535.0 + 0.5);
	*b = (long) (db * 65535.0 + 0.5);
    }
}

void printgraphic__SetForegroundColor(struct printgraphic *self, char *colorName, long red, long green, long blue)
{
    struct graphic *g = (struct graphic *) self;

    if (colorName != NULL) {
	red = g->foreRed; green = g->foreGreen; blue = g->foreBlue;
	ResolveColor(colorName, &red, &green, &blue);
    }
    super_SetForegroundColor(self, colorName, red, green, blue);
}

void printgraphic__SetBackgroundColor(struct printgraphic *self, char *colorName, long red, long green, long blue)
{
    struct graphic *g = (struct graphic *) self;

    if (colorName != NULL) {
	red = g->backRed; green = g->backGreen; blue = g->backBlue;
	ResolveColor(colorName, &red, &green, &blue);
    }
    super_SetBackgroundColor(self, colorName, red, green, blue);
}

void printgraphic__ClearColors(struct printgraphic *self)
{
}

long printgraphic__GetHorizontalResolution(struct printgraphic *self)
{
    return 72L;
}

long printgraphic__GetVerticalResolution(struct printgraphic *self)
{
    return 72L;
}

long printgraphic__DisplayClass(struct printgraphic *self)
{
    return graphic_Color | graphic_TrueColor;
}
