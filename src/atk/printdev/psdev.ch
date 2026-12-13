/* psdev: writes DSC 3.0 PostScript (level 2). The whole document is
   buffered and written at Close, so the header carries the exact page
   count, bounding box and font list. Text uses the standard 14 fonts
   re-encoded to WinAnsi, matching pdfdev. Passthrough("PostScript", ...)
   copies the data into the current page; EmbedPostScript wraps a
   program as an EPS (save, scale, showpage disabled, restore). If SOURCE_DATE_EPOCH is set it
   supplies the creation date so output is reproducible. */

class psdev : printdev {
overrides:
    Open(char *filename, char *title) returns boolean;
    Close() returns boolean;
    BeginPage(long width, long height);
    EndPage();
    Save();
    Restore();
    Translate(double x, double y);
    Scale(double sx, double sy);
    Rotate(double degrees);
    ClipRect(double x, double y, double w, double h);
    SetRGB(double r, double g, double b);
    SetLineWidth(double w);
    SetDash(double on, double off);
    MoveTo(double x, double y);
    LineTo(double x, double y);
    CurveTo(double x1, double y1, double x2, double y2, double x3, double y3);
    ClosePath();
    Stroke();
    Fill();
    FillStroke();
    Rect(double x, double y, double w, double h);
    Ellipse(double x, double y, double w, double h);
    SetFont(struct printfont *f, double size);
    ShowText(double x, double y, char *bytes, long len);
    Image(double x, double y, double w, double h,
	  long pixw, long pixh, int ncomp, unsigned char *pixels);
    Passthrough(char *kind, char *data, long len) returns boolean;
    EmbedPostScript(double x, double y, double w, double h, double *bbox,
		    char *code, long len) returns long;
    Clip();
classprocedures:
    InitializeObject(struct psdev *self) returns boolean;
    FinalizeObject(struct psdev *self);
data:
    struct psstate *st;
};
