# Print phase 4, containers II: layout, box, filler

Session diff: `print-phase4-containers2-session.diff` (tree root). Nothing committed.

## Inventory
- layoutview, boxview and fillerview (src/atk/layout) had only the old troff `Print`.
  None of them is static in runapp, and nothing outside src/atk/layout subclasses or
  includes them.
- The only real document that uses these views is src/atk/launchapp/text/Layout, a
  layout of two fillers (a clock and a note). build/help/layout.help has no layout
  inset. No golden PDF contains these views.

## Changes
- `boxview.ch/.c`: added GetDevPrintInterface, DesiredPrintSize (child + 6) and
  PrintDevRect. PrintDevRect draws the 1 pt outer frame, then the child in
  (3, 3, w-6, h-6), which is the rectangle the screen gives it. PrintDevDoc uses
  AdewPrintDoc. An empty box prints a temporary filler, as the screen does, and the
  box's data is not changed.
- `layoutv.ch/.c`: the same four methods. The size is the screen's natural size
  (minimum 100), scaled down to the column and never up. Components print back to
  front. A component that overlaps one behind it is first filled white, which matches
  the screen's clip subtraction. A component with no object is filled black, as on
  screen. Child rectangles follow the screen's rules (a value <=0 clamps to 0; a width
  or height <=0 runs to the edge). Each child is the view the screen links
  (FindSubview). Authoring frames and handles are not printed.
- `fillerv.ch/.c`: decision: **print what the screen shows**. An empty filler prints
  "Select an inset" and the FillerInsets list, in bodyfontfamily 12, at the screen
  positions, cut off at the box bottom. A filler that holds an inset prints through cel.
  A document that is only a filler gets one page with the whole list.
- `adewprt.h`: added AdewFillsBox and AdewPrintChildIn. Box, layout, cel and lset
  children get the whole rectangle, as on screen. Other children keep
  AdewPrintChild (desired size at the top, clipped).
- `layout.c` (**genuine old bug, portable to trunk**): readASCII could not read the
  `<l,t,w,h>` component with no object that layout__Write itself writes. It said "trash
  after coordinates", returned BADFORMAT, and ez showed "The layout inset is not
  supported". The fix is a 3-line hunk.
- Tests:
  - gen-cont-all.py writes 8 fixtures (new, need `fossil add`): cont-layout,
    cont-layout-nested, cont-layout-doc, cont-box, cont-box-kinds, cont-box-doc,
    cont-filler and cont-filler-doc.
  - check-cover.py has a "containers II" section (C2) that models Read/Demote order,
    rects, sizes, frame, fills, clip, list and skips.
  - check-text.py adds CONT2STEMS.
  - run-printtexttest gains the files, the stems and a repeat run.
  - ez-print-text-gui-test gains ALLDOCS, expected_pages and steps.

## Arrangements covered
- Layout: mixed children (text, image, table, noprint); overlap with a black empty
  component behind; the Demote quirk (a later component wholly inside an earlier one
  goes in front); a 0,0,0,0 background with a component running to the edges;
  negative left/top; 640 wide scaled down; an empty layout; a whole-document layout.
- Box: text, image, table, noprint, an empty box (shows the filler), a filler, raster,
  zip, fad, figure; a box in a box, in an lset cell, around a layout, inside a layout;
  a whole-document box.
- Filler: empty (cut at 100), empty 160x200 (whole list), holding text, an image and
  noprint; a whole-document filler.

## Results
- `run-printtexttest` (fresh dir): ALL PASSED, 0 failures.
- `--compare` (fresh dir): NEW for the 8 cont2 PDFs only. Nothing DIFFERS or is
  missing. Not blessed.
- PNGs at 100 dpi in scratchpad/png/: cont-layout-1..2, cont-layout-nested-1,
  cont-layout-doc-1, cont-box-1, cont-box-kinds-1..3, cont-box-doc-1, cont-filler-1,
  cont-filler-doc-1. Every page viewed.
- Real Layout document (printtexttest, not in the sweep): page 68 shows the clock in
  its rect and a placeholder for the note. The document's 71 pages come from a tall
  lset of value insets being sliced (containers I behaviour, out of scope).

## Not changed, or worth knowing
- Existing behaviours that the frames make visible:
  - A table in a box shows the table's own top/left margin.
  - A zip in a box is large.
  - A raster prints its black background.
- An atomic container that does not fit leaves its caption at the bottom of the
  previous page (cont-layout "partly outside", cont-box-kinds zip). This is the same
  as other insets.
- Insets inside text children are not counted in "printinsetsskipped". This is a
  known gap shared with containers I.
- The deferred txtvps issues were not touched.
- Untested: child views that print creates before any display (BoxPrintChild, and
  FindSubview on a layout never shown). Try Print in a window as well.

## Draft revival.md / porting-changelog.md entry (portable to trunk)
> **layout could not read its own empty components.** layout__Write writes a component
> with no inset as `<l,t,w,h>`, but readASCII only accepted `,` after the four numbers.
> On `>` it reported "trash after coordinates" and failed the whole read, so any layout
> with an empty component came back as an unsupported inset. Fix: accept `>` there
> (src/atk/layout/layout.c, readASCII). Hunk is portable to trunk.

## Rule deviations
None. `make clean` was run in src/atk/layout before dependInstall because .ch files
changed, as the prompt directs.

## Addendum (orchestrator, 2026-12-11)
- xwd captures: the screen did NOT hide text behind an overlapping
  layout part; it drew through. The print follows layoutv's intended
  clipping; the screen bug was Xft text clipped to the clip region's
  bounding box. Fixed on trunk (xgraphic.c, 973b7d8b03); screen and
  print now agree.
- cont-box.ez crashed ez on screen (two unnamed cels: arbiterview
  NULL refname). Fixed on trunk (arbiterv.c, 9ae1a7df91, with the
  layout.c hunk above). Both merged to the branch at 64aae64951.
