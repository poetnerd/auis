/* noprintv.c -- view for the noprint test inset.
   It must never gain print methods; see noprintv.ch.  It draws a
   light box with the label so the inset is visible on screen. */

#include <andrewos.h>
#include <string.h>
#include <graphic.ih>
#include <view.ih>
#include <fontdesc.ih>
#include <rect.h>
#include <noprint.ih>
#include <noprintv.eh>

#define NOPRINT_W 120
#define NOPRINT_H 40

void noprintview__FullUpdate(struct noprintview *self, enum view_UpdateType type,
	long left, long top, long width, long height)
{
    struct rectangle r;
    struct noprint *dobj = (struct noprint *) self->header.view.dataobject;
    struct fontdesc *fd;

    if (type == view_Remove || noprintview_GetLogicalWidth(self) == 0
	    || noprintview_GetLogicalHeight(self) == 0)
	return;
    noprintview_SetTransferMode(self, graphic_COPY);
    noprintview_GetLogicalBounds(self, &r);
    noprintview_FillRect(self, &r, noprintview_GrayPattern(self, 1, 8));
    noprintview_DrawRectSize(self, r.left, r.top, r.width - 1, r.height - 1);
    fd = fontdesc_Create("andy", 0, 10);
    if (fd != NULL) noprintview_SetFont(self, fd);
    noprintview_MoveTo(self, r.left + r.width / 2, r.top + r.height / 2);
    noprintview_DrawString(self, dobj->label,
	    graphic_BETWEENLEFTANDRIGHT | graphic_BETWEENTOPANDBASELINE);
}

enum view_DSattributes noprintview__DesiredSize(struct noprintview *self,
	long width, long height, enum view_DSpass pass,
	long *desiredWidth, long *desiredHeight)
{
    *desiredWidth = NOPRINT_W;
    *desiredHeight = NOPRINT_H;
    return view_Fixed;
}

/* Sit on the text line like a word, with a small descent below the
   baseline, rather than hanging from it (the view default). */
void noprintview__GetOrigin(struct noprintview *self, long width, long height,
	long *originX, long *originY)
{
    *originX = 0;
    *originY = (height > 8) ? height - 8 : height;
}
