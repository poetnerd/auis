/* Null implementations of every printdev method. */

#include <andrewos.h>
#include <class.h>
#include <printfont.ih>
#include <printdev.eh>

boolean printdev__Open(struct printdev *self, char *filename, char *title)
{
    return FALSE;
}

boolean printdev__Close(struct printdev *self)
{
    return FALSE;
}

void printdev__BeginPage(struct printdev *self, long width, long height)
{
}

void printdev__EndPage(struct printdev *self)
{
}

void printdev__Save(struct printdev *self)
{
}

void printdev__Restore(struct printdev *self)
{
}

void printdev__Translate(struct printdev *self, double x, double y)
{
}

void printdev__Scale(struct printdev *self, double sx, double sy)
{
}

void printdev__Rotate(struct printdev *self, double degrees)
{
}

void printdev__ClipRect(struct printdev *self, double x, double y, double w, double h)
{
}

void printdev__SetRGB(struct printdev *self, double r, double g, double b)
{
}

void printdev__SetLineWidth(struct printdev *self, double w)
{
}

void printdev__SetDash(struct printdev *self, double on, double off)
{
}

void printdev__MoveTo(struct printdev *self, double x, double y)
{
}

void printdev__LineTo(struct printdev *self, double x, double y)
{
}

void printdev__CurveTo(struct printdev *self, double x1, double y1, double x2, double y2, double x3, double y3)
{
}

void printdev__ClosePath(struct printdev *self)
{
}

void printdev__Stroke(struct printdev *self)
{
}

void printdev__Fill(struct printdev *self)
{
}

void printdev__FillStroke(struct printdev *self)
{
}

void printdev__Rect(struct printdev *self, double x, double y, double w, double h)
{
}

void printdev__Ellipse(struct printdev *self, double x, double y, double w, double h)
{
}

void printdev__SetFont(struct printdev *self, struct printfont *f, double size)
{
}

void printdev__ShowText(struct printdev *self, double x, double y, char *bytes, long len)
{
}

void printdev__Image(struct printdev *self, double x, double y, double w, double h, long pixw, long pixh, int ncomp, unsigned char *pixels)
{
}

boolean printdev__Passthrough(struct printdev *self, char *kind, char *data, long len)
{
    return FALSE;
}

long printdev__EmbedPostScript(struct printdev *self, double x, double y, double w, double h, double *bbox, char *code, long len)
{
    return printdev_EMBEDFAILED;
}

void printdev__Clip(struct printdev *self)
{
}
