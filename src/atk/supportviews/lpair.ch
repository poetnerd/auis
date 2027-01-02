/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
*Permission to use, copy, modify, and distribute this software and its 
*documentation for any purpose is hereby granted without fee, 
*provided that the above copyright notice appear in all copies and that 
*both that copyright notice, this permission notice, and the following 
*disclaimer appear in supporting documentation, and that the names of 
*IBM, Carnegie Mellon University, and other copyright holders, not be 
*used in advertising or publicity pertaining to distribution of the software 
*without specific, written prior permission.
*
*IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
*DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
*ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
*SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
*BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
*DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
*WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
*ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
*OF THIS SOFTWARE.
* $
*/


 

/* lpair.H
 * class header file for lpair view.
 *
 */

#define lpair_VERSION 2

#define lpair_VERTICAL			0 /* The split line runs top to bottom of the screen */
#define lpair_HORIZONTAL		1 /* The split line runs left to right on the screen */

#define lpair_NOCHANGE		(-1)	/* Used when it is wished not to change the current value of a state */

/* A second, independent bit on the existing "moveable" parameter/field
   (VSplit/HSplit/etc., and self->movable) -- NOT a new struct field.
   Added 2026-08-19 for htmlatk.c's HTML table rendering (a real browser
   never draws a resize bar between table cells). A prior version of
   this fix added a real `boolean barvisible` field to lpair's data
   section instead; that changed sizeof(struct lpair), and because
   frame.ch (used almost everywhere in the tree) embeds struct lpair
   inline via inheritance, every already-compiled .o that referenced
   frame/lpair silently disagreed on layout with freshly-recompiled
   ones -- caught live as "Incompatible version of lpair requested!"
   followed by a segfault (class.c's classpp-generated %s_VERSION is
   sizeof(struct %s) folded into a compile-time constant, compared
   between whichever .o allocated an object and whichever .o's class
   code runs against it). Packing the bit into the existing movable
   field instead touches zero bytes of layout, so it needs no wider
   rebuild than lpair.c/lsetv.c/htmlatk.c themselves. Pass
   TRUE|lpair_NOBAR as the moveable argument to still be draggable but
   suppress the drawn divider line; DoFullUpdate is the only place
   that reads this bit (offset/cursor-region code still keys off plain
   movable truthiness, unchanged from before this bit existed). */
#define lpair_NOBAR		2

/* A third bit on the same "moveable" parameter/field, same packing
   rationale as lpair_NOBAR just above (do NOT give this its own data
   field -- see that comment). Added 2026-08-20 for htmlatk.c's HTML
   table rendering: a real browser's default table-cell vertical-align
   is "middle", not "top", so any row pairing a short cell with a tall
   one (an icon beside wrapped text, a thin divider line beside a row
   of social icons) needs its shorter child centered in the shared row
   height rather than pinned to the top. lpair_ResetDimensions
   (lpair.c) is the only place that reads this bit. */
#define lpair_VCENTER		4

/* A fourth bit, same packing rationale as lpair_NOBAR/lpair_VCENTER
   above. Added 2026-08-20 for htmlatk.c's BuildLsetLeafFromFloatTable:
   a floated table's content side is often multiple real HTML rows
   (a title row, a synopsis paragraph, a Buy-button row), which used
   to get flattened into a single lset leaf by keeping only the first
   row and destroying the rest -- confirmed live against the Book Rack
   fixture, wdc reported synopsis text and Buy links vanishing outright
   for several entries. The fix stacks all of a float table's rows via
   BuildLsetChain(..., lsetview_MakeVert, ...) instead, but a stack
   built that way still needs each row sized to its OWN real content
   height, not an equal or colspan-style weighted share of the whole
   stack's height (a one-line title row and a four-line synopsis
   paragraph are not the same size). lpair_ResetDimensions (lpair.c)
   is the only place that reads this bit: for a HORIZONTAL-typex
   (stacked) pair with this bit set, it queries obj[0]'s real desired
   height for the pair's own width and gives obj[0] exactly that many
   pixels, handing the remainder to obj[1] -- exactly mirroring
   lpair_TOPFIXED's own left/top-child convention, just with the pixel
   amount resolved dynamically per resize (via view_DesiredSize)
   instead of a static value baked in ahead of time. Falls back to the
   ordinary weighted split (unchanged) when obj[0]'s query comes back
   degenerate (<=0 or >= the pair's whole height) -- same guarded-
   fallback shape as lpair_VCENTER above. */
#define lpair_AUTOHEIGHT	8

/* A fifth bit, same packing rationale as lpair_NOBAR/lpair_VCENTER/
   lpair_AUTOHEIGHT above. Added 2026-09-26 for htmlatk.c's HTML table
   rendering: lpair_ComputeSizesFromTotal (this file) always reserves
   1 pixel between a pair's two children -- "totalsize -= 1" fires
   unconditionally, EVEN when lpair_NOBAR is set (NOBAR only suppresses
   the drawn divider line per its own comment above, not the reserved
   space, so a stable 1px seam survives regardless of movable state --
   fine for lpair's original resizable-window-pane use). Found live
   2026-09-26 (wdc's own screenshot): a real browser never leaves any
   gap between two HTML table cells/rows that don't declare their own
   spacing, so this 1px seam showed up as a visible stray line/band
   between a colored card and its own neighboring cell. lpair_ResetDim-
   ensions (lpair.c) and lpair_ComputeSizesFromTotal (lpair.c) are the
   only places that read this bit: when set, both skip their "+1"/"-1"
   entirely, so the pair's two children touch with zero reserved gap. */
#define lpair_NOSEAM		16

/* values for lpair.sizeform */
#define lpair_PERCENTAGE		0
#define lpair_FIXED			1 /* Compatibility is the mother of hacks... */
#define lpair_BOTTOMFIXED		1
#define lpair_TOPFIXED			2

class lpair:view {
overrides:
    FullUpdate(enum view_UpdateType type, long left, long top, long width, long right);
    Update();
    Hit (enum view_MouseAction action, long x, long y, long numberOfClicks) returns struct view *;
    Wheel(enum view_WheelDirection dir, long x, long y) returns boolean;
    WantUpdate(struct view *requestor);
    LinkTree(struct view *parent);
    DesiredSize(long width, long height, enum view_DSpass pass, long *dWidth, long *dheight) returns enum view_DSattributes;
    InitChildren();

methods:
    Init(struct view *l1,struct view *l2,long x) ;
    VFixed(struct view *l1,struct view *l2,int bsize, int moveable) returns struct lpair *;
    VTFixed(struct view *l1,struct view *l2,int bsize, int moveable) returns struct lpair *;
    VSplit(struct view *l1,struct view *l2,int pct, int moveable) returns struct lpair *;
    HFixed(struct view *l1,struct view *l2,int bsize, int moveable) returns struct lpair *;
    HTFixed(struct view *l1,struct view *l2,int bsize, int moveable) returns struct lpair *;
    HSplit(struct view *l1,struct view *l2,int pct, int moveable) returns struct lpair *;
    SetMovable(int i) ;
    SetLPState(int porf, int vorh, int movable);
    /* Warning -- if you try to use setlpstate to change top vs bottom fixed, you will
	run into problems that need to be corrected by setting the appropriate objsize.
	This interface needs to be entirely rethought. */
    GetLPState(int *porf, int *vorh, int *movable) ;
    GetNth(int ai) returns struct view *;
    SetNth(int ai, struct view *x) ;
    SetUp(struct view *l1, struct view *l2, int bsize, int porf, int vorh, boolean moveable) returns struct lpair *;
macromethods:
    GetObjSize(i) (self->objsize[i])
classprocedures:
    Create(struct view *l1,struct view *l2,long x) returns struct lpair *;
    InitializeObject(struct lpair *self) returns boolean;
    FinalizeObject(struct lpair *self);

data:
    struct cursor *cursor; /* The "correct" cursor for this lpair. */
    struct view *obj[2];	/* object */
    int objsize[2];	/* obj size */
    int objcvt[2];	/* converted size */
    int typex;	/* vertical or horizontal */
    int lasthit;        /* Coordinate (perpendicular to bar) of last mouse down. */
    char sizeform;	/* form of the size specs */
    char movable; 	/* May we drag the boundary? Also carries the
			   lpair_NOBAR bit -- see its comment above. */
    char ismoving;	/* In the middle of a move */
    char needsfull;	/* Full update needed 'cause either size or children changed */
    boolean maybeZero;		/* true if one half can shrink to 0 */
};
