/* Printing helpers shared by the adew containers (lsetv.c, celv.c,
   pagev.c): a container prints its children through a printdev, each in
   the box it gives them on the screen. Units are points, one screen pixel
   to a point, origin at the bottom left of the container's own box, y up.
   Boxes are described the way the screen does, from the top left down. */

#ifndef ADEWPRT_H
#define ADEWPRT_H

#include <stdio.h>
#include <string.h>
#include <class.h>
#include <atom.ih>
#include <dataobj.ih>
#include <view.ih>
#include <rect.h>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>

/* The height a container reserves for a child that cannot print: one line
   for the labelled placeholder. */
#define ADEW_PH_H 20

/* the smallest whole number not below x (x is never negative here) */
static long AdewCeil(double x)
{
    long n = (long) x;

    return (double) n < x ? n + 1 : n;
}

static long AdewGetSkipped(struct dataobject *dobj)
{
    struct atom *type = NULL;
    long n = 0;

    if (dobj == NULL || !dataobject_Get(dobj, atom_Intern("printinsetsskipped"), &type, &n))
	return 0;
    return n;
}

/* A container reports the insets it could not print (its own placeholders
   and those its children report) as the "printinsetsskipped" property of
   its data object; it starts every print call at zero. */
static void AdewSetSkipped(struct dataobject *dobj, long n)
{
    if (dobj != NULL)
	dataobject_Put(dobj, atom_Intern("printinsetsskipped"), atom_Intern("printoption"), n);
}

/* A view of the named class on a data object, created without a window;
   NULL when the class does not load or is not a view. */
static struct view *AdewMakeView(char *vname, struct dataobject *dobj)
{
    struct view *v;

    if (vname == NULL || *vname == '\0')
	return NULL;
    if (dobj != NULL && class_IsTypeByName(class_GetTypeName(dobj), "unknown")
	&& !class_IsTypeByName(vname, "unknownv"))
	vname = "unknownv";
    if (class_Load(vname) == NULL || !class_IsTypeByName(vname, "view"))
	return NULL;
    v = (struct view *) class_NewObject(vname);
    if (v != NULL && dobj != NULL)
	view_SetDataObject(v, dobj);
    return v;
}

/* The labelled dashed box that stands in for a child that cannot print;
   (x, y) is its bottom left corner. */
static void AdewPlaceholder(struct printdev *d, double x, double y, double w, double h, char *name)
{
    struct printfont *f = printfont_Lookup("andy", printfont_ITALIC);
    char msg[160];

    printdev_Save(d);
    printdev_SetRGB(d, 0.6, 0.6, 0.6);
    printdev_SetLineWidth(d, 0.75);
    printdev_SetDash(d, 3.0, 2.0);
    printdev_Rect(d, x + 0.5, y + 0.5, w - 1.0, h - 1.0);
    printdev_Stroke(d);
    printdev_SetDash(d, 0.0, 0.0);
    printdev_ClipRect(d, x, y, w, h);
    printdev_SetRGB(d, 0.35, 0.35, 0.35);
    if (f != NULL) {
	snprintf(msg, sizeof(msg), "A %.60s inset could not be printed", name);
	printdev_SetFont(d, f, 10.0);
	printdev_ShowText(d, x + 4.0, y + h / 3.0, msg, (long) strlen(msg));
    }
    printdev_Restore(d);
}

/* Prints the child view in a box whose top left corner is (left, top)
   below the top of the caller's box (which is H tall), width by height.
   The child is asked for its print size at that width and drawn at that
   size at the top of the box, or, for valign 1 (middle) and 2 (bottom), at
   the middle or bottom when it is shorter; whatever does not fit is
   clipped, as on the screen. A child that is missing a print interface
   gets the placeholder, named by what (its data object's class), and
   counts as one. Returns the number of insets the child could not print. */
static int AdewFillsBox(struct view *child);

static long AdewPrintChild(struct printdev *d, struct view *child, char *what, double H, double left, double top, double width, double height, int valign)
{
    long dw = 0, dh = 0, skipped;
    struct rectangle vis;
    double ty = top;

    if (width < 1.0 || height < 1.0)
	return 0;
    if (child == NULL || view_GetDevPrintInterface(child, "generic") == NULL) {
	double ph = height < ADEW_PH_H ? height : ADEW_PH_H;

	AdewPlaceholder(d, left, H - top - ph, width, ph, what != NULL ? what : "unknown");
	return 1;
    }
    view_DesiredPrintSize(child, (long) width, (long) height, view_WidthSet, &dw, &dh);
    /* A value control (slider, button, ...) takes whatever box its parent
       gives it on the screen, in both dimensions. */
    if (class_IsTypeByName(class_GetTypeName(child), "valueview")) {
	dw = (long) width;
	dh = (long) height;
    }
    if (dw < 1 || dh < 1)
	return 0;
    if (valign != 0 && (double) dh < height)
	ty += (valign == 2) ? (double) (long) (height - dh) : (double) (long) ((height - dh) / 2.0);
    /* A text taller than its box shows only the lines that fit whole, as
       the screen's text view does; it is laid out in the box's height. */
    if ((double) dh > height && class_IsTypeByName(class_GetTypeName(child), "textview"))
	dh = (long) height;
    /* A container (AdewFillsBox) gets the whole box, as on the screen, and
       divides it among its parts; one aligned to the middle or bottom keeps
       its own height unless that is more than the box. Drawn at its own
       height, an lset in a cel of fixed height showed only its top (the
       piano's keyboard over its panel), and a cel in an lset cell left the
       rest of the cell empty. */
    if (AdewFillsBox(child) && ((double) dh > height || valign == 0))
	dh = (long) height;
    if (AdewFillsBox(child) && valign == 0)
	dw = (long) width;
    vis.left = 0;
    vis.top = dh;
    vis.width = dw;
    vis.height = dh;
    printdev_Save(d);
    printdev_ClipRect(d, left, H - top - height, width, height);
    printdev_Translate(d, left, H - ty - dh);
    printdev_ClipRect(d, 0.0, 0.0, (double) dw, (double) dh);
    view_PrintDevRect(child, d, dw, dh, &vis);
    printdev_Restore(d);
    skipped = AdewGetSkipped(view_GetDataObject(child));
    return skipped > 0 ? skipped : 0;
}

/* A container view (a box, layout, cel or lset, or the scroll view a cel or
   lset cell shows its child in) draws itself to the edges of
   whatever box it is given on the screen, its frame or its own children
   with it, where other views draw at their own size. */
static int AdewFillsBox(struct view *child)
{
    char *n;

    if (child == NULL)
	return 0;
    n = class_GetTypeName(child);
    return class_IsTypeByName(n, "boxview") || class_IsTypeByName(n, "layoutview")
	|| class_IsTypeByName(n, "celview") || class_IsTypeByName(n, "lsetview")
	|| class_IsTypeByName(n, "scroll");
}

/* As AdewPrintChild, for a parent that gives the child a box of its own
   choosing, as a layout gives each component its recorded rectangle: a
   container child gets the whole box (AdewFillsBox); any other child its
   print size at the box's width, at the top left, clipped to the box. */
static long AdewPrintChildIn(struct printdev *d, struct view *child, char *what, double H, double left, double top, double width, double height)
{
    struct rectangle vis;
    long dw = (long) width, dh = (long) height, skipped;

    if (!AdewFillsBox(child) || view_GetDevPrintInterface(child, "generic") == NULL)
	return AdewPrintChild(d, child, what, H, left, top, width, height, 0);
    if (dw < 1 || dh < 1)
	return 0;
    vis.left = 0;
    vis.top = dh;
    vis.width = dw;
    vis.height = dh;
    printdev_Save(d);
    printdev_ClipRect(d, left, H - top - height, width, height);
    printdev_Translate(d, left, H - top - dh);
    view_PrintDevRect(child, d, dw, dh, &vis);
    printdev_Restore(d);
    skipped = AdewGetSkipped(view_GetDataObject(child));
    return skipped > 0 ? skipped : 0;
}

/* A document that is only a container: the container's size at the width of
   the margin box, sliced over as many pages as it is tall. The margin is
   72 points unless the page is small. */
static void AdewPrintDoc(struct view *self, struct printdev *d, long pagew, long pageh)
{
    long marginw = (pagew >= 288) ? 72 : 0;
    long marginh = (pageh >= 288) ? 72 : 0;
    long areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
    long w = 0, h = 0, pages, k;
    struct rectangle vis;

    if (areaw <= 0 || areah <= 0)
	return;
    view_DesiredPrintSize(self, areaw, areah, view_NoSet, &w, &h);
    if (w < 1)
	w = areaw;
    if (h < 1)
	h = 1;
    pages = (h + areah - 1) / areah;
    for (k = 0; k < pages; k++) {
	if (!print_NewPage(print_UsualPageNumbering))
	    return;
	vis.left = 0;
	vis.top = h;
	vis.width = w;
	vis.height = h;
	printdev_Save(d);
	printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
	printdev_Translate(d, (double) marginw, (double) marginh + (double) areah - (double) h + (double) (k * areah));
	view_PrintDevRect(self, d, w, h, &vis);
	printdev_Restore(d);
    }
    if (AdewGetSkipped(view_GetDataObject(self)) > 0) {
	long n = AdewGetSkipped(view_GetDataObject(self));

	fprintf(stderr, "print: %ld inset%s could not be printed\n", n, n == 1 ? "" : "s");
    }
}

#endif /* ADEWPRT_H */
