/* figpdev.h: shared helpers for the figobj PrintDevObject methods.
   Included (static functions) by each figo*.c that prints through a printdev.
   Callers need figattr.ih, print.ih and printdev.ih.  The device is in a
   y-down space with one unit per point; line widths are in points. */

#ifndef FIGPDEV_H
#define FIGPDEV_H

#define FigDevFade(col, shad)  (1.0 - (1.0-(shad)) * (1.0-(col)))

/* the path for self has already been built by build(); this fills (if
   fillable and the shade is not clear) then strokes it, rebuilding the path
   between the two */
static void FigDevPaint(struct printdev *d, struct figview *v, struct figattr *va, struct figattr *iva, boolean fillable, void (*build)(struct printdev *d, struct figview *v, void *rock), void *rock)
{
    long shad, lw;
    char *col;
    double rcol = 0.0, gcol = 0.0, bcol = 0.0, shadcol;

    col = figattr_GetColor(va, iva);
    print_LookUpColor(col, &rcol, &gcol, &bcol);

    shad = figattr_GetShade(va, iva);
    if (fillable && shad != figattr_ShadeClear) {
	shadcol = (double)(figattr_ShadeDenom-shad) / (double)figattr_ShadeDenom;
	build(d, v, rock);
	printdev_SetRGB(d, FigDevFade(rcol, shadcol), FigDevFade(gcol, shadcol), FigDevFade(bcol, shadcol));
	printdev_Fill(d);
    }
    lw = figattr_GetLineWidth(va, iva);
    build(d, v, rock);
    printdev_SetLineWidth(d, lw > 0 ? (double) lw : 0.5);
    printdev_SetDash(d, 0.0, 0.0);
    printdev_SetRGB(d, rcol, gcol, bcol);
    printdev_Stroke(d);
}

#endif
