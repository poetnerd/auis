/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
 * Permission to use, copy, modify, and distribute this software and its 
 * documentation for any purpose is hereby granted without fee, 
 * provided that the above copyright notice appear in all copies and that 
 * both that copyright notice, this permission notice, and the following 
 * disclaimer appear in supporting documentation, and that the names of 
 * IBM, Carnegie Mellon University, and other copyright holders, not be 
 * used in advertising or publicity pertaining to distribution of the software 
 * without specific, written prior permission.
 * 
 * IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
 * DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
 * SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
 * DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
 * ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
 * OF THIS SOFTWARE.
 *  $
*/

#ifndef NORCSID
#define NORCSID
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/supportviews/RCS/lpair.c,v 2.22 1993/12/10 20:38:13 susan Exp $";
#endif


 


#include <andrewos.h>
#include <class.h>
#include <lpair.eh>

#include <im.ih>
#include <graphic.ih>
#include <view.ih>
#include <cursor.ih>
#include <rect.h>

static void DoFullUpdate(struct lpair *self, enum view_UpdateType type, struct rectangle *redrawRectangle);


/* In theory, BARWIDTH could be nuked, but it should be optimized out anyway and it may be useful "someday." */
#define BARWIDTH 0

/* 
 * <<Wed Apr 12 14:48:48 1989>>
 * Actually there is at least one BARWIDTH use (in __Hit) that would 
 * be wrong if BARWIDTH were non-0.  Be careful if today is "someday".
 * 
 * 						-t
 */

#define GRAVITY 1

/* Forward Declarations */
static void lpair_ComputeSizesFromTotal(struct lpair *l, int totalsize);
static void lpair_ComputeSizes(struct lpair *l);
static void lpair_ResetDimensions(struct lpair *self);


/* For use in ComputeSizes below. */
#define min(a, b) ((a < b) ? a : b)
#define max(a, b) ((a < b) ? b : a)

/* Basically, the only reason this routine exists is because the FullUpdate signature does not use rectangles. This routine expects its redrawRectangle argument to be valid know matter what the type argument is. The type arg is just passed through to the children that need to be redrawn. All in all, this, Update, and FullUpdate can probably be simplified. -Z- */
static void DoFullUpdate(struct lpair *self, enum view_UpdateType type, struct rectangle *redrawRectangle)
{
	/*  All this code needs changed */
	register int	x, y;
	int	offset; /* Used to get the bar line in the right place. */
	register struct view *leftTopObject = self->obj[0];
	register struct view *rightBottomObject = self->obj[1];
	struct rectangle childRectangle;

	self->needsfull = 0;

	lpair_ComputeSizes(self);
	lpair_ResetDimensions(self);	/* reset the child lpair sizes */
	x = 0;
	y = 0;
	if (self->typex == lpair_VERTICAL)
		x += self->objcvt[0];
	else
		y += self->objcvt[0];

	offset = (self->movable) ? BARWIDTH : 0; /* If not movable, don't put extra space around bar. */
	if (!(self->movable & lpair_NOBAR)) {
		/* lpair_NOBAR only suppresses the drawn line -- offset (and
		   thus the space reserved for it in ComputeSizes, which
		   keys off plain movable truthiness) is deliberately left
		   alone, so layout geometry is identical either way. */
		lpair_SetTransferMode(self, graphic_BLACK);
		if (self->typex == lpair_VERTICAL) {
			lpair_MoveTo(self, x + offset, 0);
			lpair_DrawLineTo(self, x + offset, lpair_GetLogicalHeight(self)/*-1*/);
		} else {
			lpair_MoveTo(self, 0, y + offset);
			lpair_DrawLineTo(self, lpair_GetLogicalWidth(self)/*-1*/, y + offset);
		}
	}

	if (leftTopObject != NULL) {
		view_GetEnclosedBounds(leftTopObject, &childRectangle);
		rectangle_IntersectRect(&childRectangle, &childRectangle, redrawRectangle);
		if (!rectangle_IsEmptyRect(&childRectangle)) {
			/* lpair_RetractViewCursors(self, leftTopObject); */
			view_FullUpdate(leftTopObject, type,
			    view_EnclosedXToLocalX(leftTopObject,
			    rectangle_Left(&childRectangle)),
			    view_EnclosedYToLocalY(leftTopObject,
			    rectangle_Top(&childRectangle)),
			    rectangle_Width(&childRectangle),
			    rectangle_Height(&childRectangle));
		}
	}

	if (rightBottomObject != NULL) {
		view_GetEnclosedBounds(rightBottomObject, &childRectangle);
		rectangle_IntersectRect(&childRectangle, &childRectangle, redrawRectangle);
		if (!rectangle_IsEmptyRect(&childRectangle)) {
			/* lpair_RetractViewCursors(self, rightBottomObject); */
			view_FullUpdate(rightBottomObject, type,
			    view_EnclosedXToLocalX(rightBottomObject,
			    rectangle_Left(&childRectangle)),
			    view_EnclosedYToLocalY(rightBottomObject,
			    rectangle_Top(&childRectangle)),
			    rectangle_Width(&childRectangle),
			    rectangle_Height(&childRectangle));
		}
	}

	if (self->movable) {
		struct rectangle cursorRegion;

		if (self->typex == lpair_VERTICAL)
			rectangle_SetRectSize(&cursorRegion,
			    x - GRAVITY,
			    0,
			    2 * (BARWIDTH + GRAVITY) + 1,
			    lpair_GetLogicalHeight(self));
		else
			rectangle_SetRectSize(&cursorRegion,
			    0,
			    y - GRAVITY,
			    lpair_GetLogicalWidth(self),
			    2 * (BARWIDTH + GRAVITY) + 1);

		lpair_PostCursor(self, &cursorRegion, self->cursor);
	}
}


void lpair__Update(struct lpair *self)
{
	if (self->needsfull) {

		struct rectangle redrawRectangle;
		struct graphic *pat;

		lpair_SetTransferMode(self, graphic_COPY);
		lpair_GetLogicalBounds(self, &redrawRectangle);
		if (!(self->needsfull & 1)) {
			if (self->typex == lpair_HORIZONTAL)
				rectangle_SetTop(&redrawRectangle, self->objcvt[0] + BARWIDTH);
			else
				rectangle_SetLeft(&redrawRectangle, self->objcvt[0] + BARWIDTH);
		}
		if (!(self->needsfull & 2)) {
			if (self->typex == lpair_HORIZONTAL)
				rectangle_SetBottom(&redrawRectangle, self->objcvt[0] - BARWIDTH);
			else
				rectangle_SetRight(&redrawRectangle, self->objcvt[0] - BARWIDTH);
		}
		pat = lpair_WhitePattern(self);
		lpair_FillRect(self, &redrawRectangle, pat);
		/* I intentionally pass in view_FullRedraw here knowing that the DoFullUpdate
 * will still take the rectangle into account.
 */
		DoFullUpdate(self, view_FullRedraw, &redrawRectangle);
	}
}


void lpair__FullUpdate(struct lpair *self, enum view_UpdateType type, long left, long top, long width, long height)
{

	struct rectangle redrawRectangle;

	/* This really shouldn't be neccesary since the other redraw types should be required to fill in an appropriate recangle. However there are a few places (drawtxtv.c) where view_FullRedraw and view_Remove types get sent with 0 by 0 rectangles. */
	switch (type) {
	case view_PartialRedraw:
	case view_LastPartialRedraw:
		rectangle_SetRectSize(&redrawRectangle, left, top, width, height);
		break;
	case view_MoveNoRedraw:
		/* Need to reinsert views so they get correct coordinate system. */
		lpair_ResetDimensions(self);
		/* Intentional fall through. */
	case view_Remove:
		if (self->obj[0] != NULL)
			view_FullUpdate(self->obj[0], type, 0, 0, 0, 0);
		if (self->obj[1] != NULL)
			view_FullUpdate(self->obj[1], type, 0, 0, 0, 0);
		return;
		break;
	default:
		lpair_GetVisualBounds(self, &redrawRectangle);
		break;
	}
	DoFullUpdate(self, type, &redrawRectangle);
}


#define ABS(x) ((x) > 0 ? (x) : -(x))

struct view * lpair__Hit(struct lpair *self, enum view_MouseAction action, long x, long y, long numberOfClicks)
{

	register long	dim;

	if (self->typex == lpair_VERTICAL) {
		dim = x;
	} else {
		dim = y;
	}

	if (self->movable && 
	    (action == view_RightDown || action == view_LeftDown) && 
	    (ABS(dim - self->objcvt[0] - BARWIDTH) <= BARWIDTH + GRAVITY)) {
		self->lasthit = dim;
		im_SetWindowCursor(view_GetIM((struct view *) self), self->cursor);
		self->ismoving = TRUE;
		return((struct view *) self); /* Our hit, return us. */
	}

	if (self->ismoving) {
		if ((action == view_RightUp || action == view_LeftUp)) {
			if (!self->maybeZero)
				if (self->typex == lpair_VERTICAL) {
					x = max(x, BARWIDTH + GRAVITY);
					x = min(x,
					    lpair_GetLogicalWidth(self) - BARWIDTH - GRAVITY);
				} 
				else {
					y = max(y, BARWIDTH + GRAVITY);
					y = min(y,
					    lpair_GetLogicalHeight(self) - BARWIDTH - GRAVITY);
				}

			if ((abs(self->lasthit - dim) > BARWIDTH + GRAVITY)) {
				if (self->typex == lpair_VERTICAL)
					if (self->sizeform == lpair_PERCENTAGE)
						self->objsize[1] = 100 - 
						    ((100 * x) / lpair_GetLogicalWidth(self));
					else if (self->sizeform == lpair_BOTTOMFIXED)
						self->objsize[1] = lpair_GetLogicalWidth(self) - x;
					else
						self->objsize[0] = x;
				else if (self->sizeform == lpair_PERCENTAGE)
					self->objsize[1] = 100 - 
					    ((100 * y) / lpair_GetLogicalHeight(self));
				else if (self->sizeform == lpair_BOTTOMFIXED)
					self->objsize[1] = lpair_GetLogicalHeight(self) - y;
				else
					self->objsize[0] = y;
				if (self->sizeform == lpair_PERCENTAGE)
					if (self->objsize[1] > 100)
						self->objsize[1] = 100;
					else if (self->objsize[1] < 0)
						self->objsize[1] = 0;
				self->needsfull = 3;
				lpair_WantUpdate(self, self);
			}
			im_SetWindowCursor(lpair_GetIM(self), NULL);
			self->ismoving = FALSE;
		}
		return((struct view *) self);
	}
	if (self->typex == lpair_VERTICAL)
		if (x < self->objcvt[0]) {
			if (self->obj[0] != NULL)
				return view_Hit(self->obj[0], action, view_EnclosedXToLocalX(self->obj[0], x),
				    view_EnclosedYToLocalY(self->obj[0], y), numberOfClicks);
		}
		else {
			if (self->obj[1] != NULL)
				return view_Hit(self->obj[1], action, view_EnclosedXToLocalX(self->obj[1], x),
				    view_EnclosedYToLocalY(self->obj[1], y), numberOfClicks);
		}
	else if (y < self->objcvt[0]) {
		if (self->obj[0] != NULL)
			return view_Hit(self->obj[0], action, view_EnclosedXToLocalX(self->obj[0], x),
			    view_EnclosedYToLocalY(self->obj[0], y), numberOfClicks);
	} else {
		if (self->obj[1] != NULL)
			return view_Hit(self->obj[1], action, view_EnclosedXToLocalX(self->obj[1], x),
			    view_EnclosedYToLocalY(self->obj[1], y), numberOfClicks);
	}
	return NULL; /* Catches the case where one of the lpair's views is NULL. */
}

boolean lpair__Wheel(struct lpair *self, enum view_WheelDirection dir, long x, long y)
{
	struct view *child;

	if (self->ismoving) return FALSE;
	if (self->typex == lpair_VERTICAL)
		child = self->obj[(x < self->objcvt[0]) ? 0 : 1];
	else
		child = self->obj[(y < self->objcvt[0]) ? 0 : 1];
	if (child == NULL) return FALSE;
	return view_Wheel(child, dir, view_EnclosedXToLocalX(child, x),
	    view_EnclosedYToLocalY(child, y));
}


/* This routineis special to prevent children from getting updates before a
 * FullUpdate. 
*/
void lpair__WantUpdate(struct lpair *self, struct view *requestor)
{

	/* If we are about to FullUpdate the view requesting an update, throw away the
 * request. This prevents views from getting updates before FullUpdates.
 */
	if (self->header.view.parent != NULL && 
	    !((self->needsfull & 1) && self->obj[0] != NULL && 
	    view_IsAncestor(requestor, self->obj[0]) || 
	    (self->needsfull & 2) && self->obj[1] != NULL && 
	    view_IsAncestor(requestor, self->obj[1])) && 
	    self->header.view.parent != NULL)
		view_WantUpdate(self->header.view.parent, requestor);
}


#define STARTHEIGHT 256
/* Original heuristic treated any desired height over 2048 as pathological
   (e.g. a runaway image) and refused to let it dictate a pane's height --
   sane when oversized content is always wrapped in its own scroller, as
   in lpair's traditional callers. htmlatk.c's HTML table renderer instead
   flows a whole document through nested lpair splits with no per-cell
   scroller, so ordinary message bodies routinely exceed 2048px of desired
   height. When that content happened to be split (via lpair_TOPFIXED/
   BOTTOMFIXED) against a small fixed-pixel decoration cell, the old
   threshold picked the decoration's own tiny height for the whole row,
   collapsing all real content to a few pixels regardless of window size.
   Raised far past anything a real view could plausibly want, while still
   guarding truly degenerate values via STARTHEIGHT below. 2026-08-17. */
#define MAXSANEHEIGHT 1000000
enum view_DSattributes lpair__DesiredSize(struct lpair *self, long width, long height, enum view_DSpass pass, long *desiredwidth, long *desiredheight)
{
	long	d0, d1, c0, c1;
	c0 = self->objcvt[0];
	c1 = self->objcvt[1];
	if (self->obj[0] && self->obj[1]) {
		if (self->typex == lpair_VERTICAL) {
			if (pass != view_HeightSet) {
				lpair_ComputeSizesFromTotal (self, width);
				view_DesiredSize(self->obj[0], self->objcvt[0], height, view_WidthSet, desiredwidth, &d0);
				view_DesiredSize(self->obj[1], self->objcvt[1], height, view_WidthSet, desiredwidth, &d1);
				*desiredwidth = width;
				self->objcvt[0] = c0;
				self->objcvt[1] = c1;
				if (d1 > MAXSANEHEIGHT) {
					if (d0 > MAXSANEHEIGHT) {
						*desiredheight = STARTHEIGHT;
						return(view_Fixed);
					}
					*desiredheight = d0;
					return(view_Fixed);
				}
				if (d0 > MAXSANEHEIGHT) {
					*desiredheight = d1;
					return(view_Fixed);
				}
				*desiredheight = max(d0, d1);
				return(view_Fixed);
			}
		} else {
			/* typex == HORIZONTAL: obj[0]/obj[1] stack top/bottom
			   (a table's rows, via lsetview_MakeVert/VTFixed).
			   pass == HeightSet is a real imposed budget -- the
			   caller is telling us we WILL be exactly this tall,
			   so split it per sizeform and ask each child, for
			   its height slice, what width it wants. Unchanged.

			   Any other pass (NoSet, or WidthSet -- "here's your
			   width, what's your real height?", exactly what
			   drawtxtv.c's embedded-view-in-a-text-line query
			   uses) must NOT reuse that split-then-query-width
			   shape: sizeform's proportional/fixed allocation is
			   a WIDTH-among-side-by-side-cells policy, not a
			   meaningful way to divide up an unconstrained
			   height among stacked rows. A stack's true height
			   is simply the SUM of each row's own natural height
			   for the (unsplit, shared) width -- previously this
			   branch instead echoed the OFFERED height straight
			   back regardless of actual content, which is what
			   made a too-tall embedded HTML table under-report
			   its height to textview's line layout (textv.c's
			   pixel-based page-forward walk then jumped straight
			   over unread content instead of stopping partway
			   through it, matching National Grid's mail footer
			   never fully reachable via <space> paging, though a
			   plain raster inset -- whose DesiredSize doesn't go
			   through lpair at all -- paged through fine).
			   2026-08-18, found investigating that bug (separate
			   from the lpair_TOPFIXED/2048 fix above). */
			if (pass == view_HeightSet) {
				lpair_ComputeSizesFromTotal (self, height);
				view_DesiredSize(self->obj[0], width, self->objcvt[0], view_HeightSet, &d0, desiredheight);
				view_DesiredSize(self->obj[1], width, self->objcvt[1], view_HeightSet, &d1, desiredheight);
				self->objcvt[0] = c0;
				self->objcvt[1] = c1;
				*desiredheight = (height > MAXSANEHEIGHT) ? STARTHEIGHT : height;
				*desiredwidth = max(d0, d1);
				return(view_Fixed);
			} else {
				long h0, h1, sum;
				view_DesiredSize(self->obj[0], width, height, view_WidthSet, &d0, &h0);
				view_DesiredSize(self->obj[1], width, height, view_WidthSet, &d1, &h1);
				sum = h0 + h1;
				*desiredwidth = max(d0, d1);
				*desiredheight = (sum > MAXSANEHEIGHT) ? STARTHEIGHT : sum;
				return(view_Fixed);
			}
		}
	}
	*desiredwidth = width;
	if (pass != view_HeightSet && !self->obj[0] && !self->obj[1]) {
		/* A true leaf lpair with no children at all -- e.g. an empty
		   lset spacer cell (lsetview__DesiredSize falls through to
		   us when self->child is NULL). drawtxtv.c's embedded-view
		   sizing query offers an effectively unconstrained height
		   (16384) as "how tall do you actually want to be"; with no
		   content, the honest answer is small, not an echo of
		   whatever headroom the caller happened to be probing with.
		   Confirmed live: this leaf was reporting back 16382 verbatim,
		   inflating a piano/arb layout's total height even after the
		   tune textview's own unbounded-height bug (textv.c) is
		   worked around. pass==view_HeightSet is left alone -- that's
		   a real imposed budget ("you WILL be exactly this tall"),
		   not a query, and must still be honored regardless of
		   content. 2026-08-31. */
		*desiredheight = STARTHEIGHT;
		return(view_Fixed);
	}
	*desiredheight = (height > MAXSANEHEIGHT) ? STARTHEIGHT : height;
	return(view_Fixed);
}


static void lpair_ComputeSizesFromTotal(struct lpair *l, int totalsize)
{
	int	i = 0;

	if (l->movable & lpair_NOSEAM)
		;	/* lpair_NOSEAM (lpair.ch): no reserved gap at all. */
	else if (l->movable)
		totalsize -= 2 * BARWIDTH + 1;		/* If movable allocate an area for move mouse hits. */
	else
		totalsize -= 1;	/* Make room for the bar in the middle. */

	switch (l->sizeform) { /* Allocate space for the 'hard' allocated view. */
	case lpair_PERCENTAGE:
		i = 1;
		l->objcvt[i] = (l->objsize[i] * totalsize) / 100;
		break;
	case lpair_BOTTOMFIXED:
		i = 1;
		l->objcvt[i] = min(totalsize, l->objsize[i]);
		break;
	case lpair_TOPFIXED:
		i = 0;
		l->objcvt[i] = min(totalsize, l->objsize[i]);
		break;
	}
	/* Give the rest to the other view. */
	l->objcvt[1-i] = totalsize - l->objcvt[i];
}


static void lpair_ComputeSizes(struct lpair *l)
{

	int	totalsize;

	/* Find out how much space the two must share. */
	if (l->typex == lpair_VERTICAL)
		totalsize = lpair_GetLogicalWidth(l);
	else
		totalsize = lpair_GetLogicalHeight(l);

	/* See if we don't have any space -- actually we should be testing to see if children can fit at all, but for, now a simple test for zero */
	if (totalsize == 0) {
		l->objcvt[0] = l->objcvt[1] = 0;
		return;
	}
	lpair_ComputeSizesFromTotal (l, totalsize);
}


static void lpair_ResetDimensions(struct lpair *self)
{

	register int	i, x, y;
	register struct view *child;
	struct rectangle enclosingRect;

	x = 0;
	y = 0;

	/* lpair_AUTOHEIGHT (see lpair.ch): a stacked pair whose two
	   children are one real HTML row (obj[0]) and the rest of a
	   multi-row stack folded beneath it (obj[1], itself an
	   AUTOHEIGHT lpair one level down -- see BuildLsetChain in
	   htmlatk.c). The ordinary weighted split above already ran (via
	   lpair_ComputeSizes, called just before this function in
	   DoFullUpdate) and put SOME split into self->objcvt[0]/[1], but
	   that split has no way to know a title row wants 20px and a
	   synopsis paragraph wants 90 -- it just divides this pair's
	   total height by relative weight. Overriding it here, right
	   before the placement loop below uses it, asks obj[0] for its
	   own real desired height at this pair's actual width and gives
	   it exactly that, handing whatever's left to obj[1] -- which
	   recursively does the same for the row after it. If obj[0]
	   claims the whole pair or more, it gets all of it and obj[1]
	   nothing, clipping at the bottom as a document would; the
	   weighted split this used to fall back to handed half of a
	   2448px National Grid message to its 1px bottom border rule
	   when the content wanted 3px more than it was given
	   (2026-11-14). Only a degenerate dh0 <= 0 (obj[0] can't size
	   itself yet) keeps the weighted split. */
	if (self->typex == lpair_HORIZONTAL && (self->movable & lpair_AUTOHEIGHT)
	    && self->obj[0] && self->obj[1]) {
		long dw, dh0, total;
		view_DesiredSize(self->obj[0], lpair_GetLogicalWidth(self), lpair_GetLogicalHeight(self), view_WidthSet, &dw, &dh0);
		total = lpair_GetLogicalHeight(self);
		if (dh0 > 0) {
			if (dh0 > total) dh0 = total;
			self->objcvt[0] = dh0;
			self->objcvt[1] = total - dh0;
		}
	}

	for (i = 0; i < 2; i++) { /* Loop over the two halves of the lpair. */
		child = (struct view *) self->obj[i];
		if (child != NULL)
			if (self->typex == lpair_VERTICAL) {
				long childY = y, childH = lpair_GetLogicalHeight(self);
				/* lpair_VCENTER (see lpair.ch): a side-by-side pair
				   whose two children were built to real HTML
				   table-cell valign="middle" semantics (htmlatk.c's
				   BuildLsetChain, added 2026-08-20) -- without this,
				   every side-by-side child is stretched to the FULL
				   row height starting at y=0, and any child shorter
				   than its sibling (an icon shorter than its
				   sibling's wrapped text, or a thin divider line
				   shorter than a row of icons) draws pinned to the
				   top of that oversized box instead of centered in
				   it, which is what every real browser does by
				   default. Recomputed here rather than once at
				   parse time because lpair_ResetDimensions already
				   reruns on every resize (DoFullUpdate calls
				   lpair_ComputeSizes+lpair_ResetDimensions fresh
				   each time), so this naturally re-centers against
				   the child's real current desired height instead
				   of a stale guess -- no separate reflow hook
				   needed. Only fires when there's real slack (the
				   child's own desired height for its assigned
				   width is strictly less than the row height);
				   a child that wants to fill the row (the common
				   case for every other lpair user -- window
				   splits, prefs panes, etc, none of which set this
				   bit) is completely unaffected. */
				if (self->movable & lpair_VCENTER) {
					long dw, dh;
					view_DesiredSize(child, self->objcvt[i], childH, view_WidthSet, &dw, &dh);
					if (dh > 0 && dh < childH) {
						childY = y + (childH - dh) / 2;
						childH = dh;
					}
				}
				rectangle_SetRectSize(&enclosingRect, x, childY, self->objcvt[i], childH);
				view_InsertView(child, self, &enclosingRect);
				x += self->objcvt[i] + ((self->movable & lpair_NOSEAM) ? 0 : 2 * BARWIDTH + 1);
			}
			else {
				rectangle_SetRectSize(&enclosingRect, x, y, lpair_GetLogicalWidth(self),  self->objcvt[i]);
				view_InsertView(child, self, &enclosingRect);
				y += self->objcvt[i] + ((self->movable & lpair_NOSEAM) ? 0 : 2 * BARWIDTH + 1);
			}
	}
}


boolean lpair__InitializeObject(struct classheader *classID, struct lpair *self)
{

	self->obj[0] = NULL;
	self->obj[1] = NULL;
	self->typex = lpair_HORIZONTAL;
	self->ismoving = FALSE;
	self->movable = TRUE;
	self->lasthit = 0;
	self->cursor = cursor_Create(self);
	cursor_SetStandard(self->cursor, Cursor_HorizontalBars);
	self->needsfull = 0;
	self->maybeZero = FALSE;

	return TRUE;
}


void lpair__FinalizeObject(struct classheader *classID, struct lpair *self)
{

	if (self->obj[0] != NULL)
		view_UnlinkTree(self->obj[0]);
	if (self->obj[1] != NULL)
		view_UnlinkTree(self->obj[1]);
	cursor_Destroy(self->cursor);
}


struct lpair * lpair__Create(struct classheader *classID, struct view *l1, struct view *l2, long x)
{

	struct lpair *newl;

	newl = lpair_New();
	lpair_Init(newl, l1, l2, x);
	return newl;
}


void lpair__Init(struct lpair *newl, struct view *l1, struct view *l2, long x)
{

	if (x < 0)
		lpair_VSplit(newl, l1, l2, -x, 1);
	else
		lpair_VFixed(newl, l1, l2, x, 1);
	newl->needsfull = 3;
}


struct lpair * lpair__SetUp(struct lpair *self, struct view *l1, struct view *l2, int bsize, int porf, int vorh, boolean moveable)
{

	lpair_SetNth(self, 0, l1);
	lpair_SetNth(self, 1, l2);

	if (porf == lpair_TOPFIXED) {
		self->objsize[0] = bsize;
		self->objsize[1] = 0;
	} else {
		self->objsize[0] = 0;
		self->objsize[1] = bsize;
	}

	self->sizeform = porf;
	if (self->typex != vorh) {
		if ((self->typex = vorh) == lpair_VERTICAL)
			cursor_SetStandard(self->cursor, Cursor_VerticalBars);
		else
			cursor_SetStandard(self->cursor, Cursor_HorizontalBars);
	}
	self->movable = moveable;
	lpair_ComputeSizes(self);
	if (self->objcvt[0] == 0 || self->objcvt[1] == 0)
		self->maybeZero = TRUE;
	return self;
}


struct lpair * lpair__VFixed(struct lpair *tl, struct view *l1, struct view *l2, int bsize, int moveable)
{

	lpair_SetUp(tl, l1, l2, bsize, lpair_BOTTOMFIXED, lpair_HORIZONTAL, moveable);
	return tl;
}


struct lpair * lpair__VTFixed(struct lpair *tl, struct view *l1, struct view *l2, int bsize, int moveable)
{

	lpair_SetUp(tl, l1, l2, bsize, lpair_TOPFIXED, lpair_HORIZONTAL, moveable);
	return tl;
}


struct lpair * lpair__VSplit(struct lpair *tl, struct view *l1, struct view *l2, int pct, int moveable)
{
	lpair_SetUp(tl, l1, l2, pct, lpair_PERCENTAGE, lpair_HORIZONTAL, moveable);
	return tl;
}


struct lpair * lpair__HFixed(struct lpair *tl, struct view *l1, struct view *l2, int bsize, int moveable)
{

	lpair_SetUp(tl, l1, l2, bsize, lpair_BOTTOMFIXED, lpair_VERTICAL, moveable);
	return tl;
}


struct lpair * lpair__HTFixed(struct lpair *tl, struct view *l1, struct view *l2, int bsize, int moveable)
{

	lpair_SetUp(tl, l1, l2, bsize, lpair_TOPFIXED, lpair_VERTICAL, moveable);
	return tl;
}


struct lpair * lpair__HSplit(struct lpair *tl, struct view *l1, struct view *l2, int pct, int moveable)
{
	lpair_SetUp(tl, l1, l2, pct, lpair_PERCENTAGE, lpair_VERTICAL, moveable);
	return tl;
}


void lpair__SetLPState(struct lpair *tl, int porf, int vorh, int movable)
{

	if (porf == lpair_PERCENTAGE || porf == lpair_BOTTOMFIXED || porf == lpair_TOPFIXED)
		tl->sizeform = porf;
	if (vorh == lpair_VERTICAL || vorh == lpair_HORIZONTAL)
		if (tl->typex != vorh) {
			if ((tl->typex = vorh) == lpair_VERTICAL)
				cursor_SetStandard(tl->cursor, Cursor_VerticalBars);
			else
				cursor_SetStandard(tl->cursor, Cursor_HorizontalBars);
		}
	if (movable != lpair_NOCHANGE)
		tl->movable = movable;
	tl->needsfull = 3;
	lpair_WantUpdate(tl, tl);
}


void lpair__GetLPState(struct lpair *tl, int *porf, int *vorh, int *movable)
{

	*porf = tl->sizeform;
	*vorh = tl->typex;
	*movable = tl->movable;
}


void lpair__SetMovable(struct lpair *lp, int i)
{

	lp->movable = i;
}


struct view * lpair__GetNth(struct lpair *l, int ai)
{

	return l->obj[ai];
}


void lpair__SetNth(struct lpair *self, int ai, struct view *x)
{

	if (ai >= 0 && ai <= 1 && self->obj[ai] != x) {
		int	other = 1 -ai;

		if (self->obj[other] == x) {
			lpair_SetNth(self, other, NULL);
		}

		if (self->obj[ai] != NULL)
			view_UnlinkTree(self->obj[ai]);

		if ((self->obj[ai] = x) != NULL)
			view_LinkTree(self->obj[ai], self);

		self->needsfull |= (1 << ai);
		lpair_WantUpdate(self, self);
	}
}


void lpair__LinkTree(struct lpair *self, struct view *parent)
{

	super_LinkTree(self, parent);
	if (self->obj[0] != NULL)
		view_LinkTree(self->obj[0], self);
	if (self->obj[1] != NULL)
		view_LinkTree(self->obj[1], self);
}


void lpair__InitChildren(struct lpair *self)
{
	if (self->obj[0] != NULL)
		view_InitChildren(self->obj[0]);
	if (self->obj[1] != NULL)
		view_InitChildren(self->obj[1]);
}


