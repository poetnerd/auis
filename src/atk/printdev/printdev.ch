/* printdev: the drawing device views use to put marks on paper.
   Units are points, origin bottom-left, y up. Every method of this
   base class does nothing, so it is a usable null device; pdfdev and
   psdev implement it for real.

   Paths are built with MoveTo/LineTo/CurveTo/Rect/Ellipse and painted
   with Stroke, Fill or FillStroke. Colour is one RGB value (0..1) used
   for fills, strokes and text. Text bytes are Latin-1. Images are 8-bit
   gray (ncomp 1) or RGB (ncomp 3), top row first. */

class printdev {
methods:
    /* job */
    Open(char *filename, char *title) returns boolean;
    Close() returns boolean;	/* FALSE if any write failed during the job */
    /* pages */
    BeginPage(long width, long height);
    EndPage();
    /* graphics state */
    Save();
    Restore();
    Translate(double x, double y);
    Scale(double sx, double sy);
    Rotate(double degrees);
    ClipRect(double x, double y, double w, double h);
    SetRGB(double r, double g, double b);
    SetLineWidth(double w);
    SetDash(double on, double off);	/* both 0 means solid */
    /* paths */
    MoveTo(double x, double y);
    LineTo(double x, double y);
    CurveTo(double x1, double y1, double x2, double y2, double x3, double y3);
    ClosePath();
    Stroke();
    Fill();
    FillStroke();
    Rect(double x, double y, double w, double h);
    Ellipse(double x, double y, double w, double h);
    /* text */
    SetFont(struct printfont *f, double size);
    ShowText(double x, double y, char *bytes, long len);
    /* images */
    Image(double x, double y, double w, double h,
	  long pixw, long pixh, int ncomp, unsigned char *pixels);
    /* raw backend-specific data; FALSE if this device cannot use it */
    Passthrough(char *kind, char *data, long len) returns boolean;
};
