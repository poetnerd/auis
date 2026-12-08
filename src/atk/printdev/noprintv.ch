/* noprintv.ch -- view for the noprint test inset.

   This view must never gain print methods (no GetDevPrintInterface,
   DesiredPrintSize, PrintDevRect, PrintDevDoc, Print).  It exists to
   exercise the print placeholder box and the skipped-inset count. */

class noprintview [noprintv] : view
{
overrides:
	FullUpdate(enum view_UpdateType type, long left, long top,
			long width, long height);
	DesiredSize(long width, long height, enum view_DSpass pass,
			long *desiredWidth, long *desiredHeight)
			returns enum view_DSattributes;
	GetOrigin(long width, long height, long *originX, long *originY);
};
