# Phase 4, figure inset: report

## Files changed (all under /Users/wdc/src/AUIS/postscript/, nothing committed)

- `src/atk/figure/figobj.ch`, `figobj.c`: new method `PrintDevObject(struct figview *v, struct printdev *d)`, no-op default. `PrintObject` is untouched, so the troff/PostScript path still works.
- `figoell`, `figorect`, `figorrec`, `figoplin`, `figospli`, `figotext`, `figoins` (`.ch` and `.c`): each overrides `PrintDevObject`.
- `figogrp`: no override needed. It draws nothing itself, and `figure_EnumerateObjectTree` visits its children.
- `src/atk/figure/figpdev.h` (new): static helper `FigDevPaint`. It fills with the shade (fade formula as in the PostScript path), then strokes with the line width and colour. It rebuilds the path between the fill and the stroke.
- `figv.ch`, `figv.c`: `GetDevPrintInterface("generic")`, `DesiredPrintSize` (no window, never calls `DesiredSize`), `PrintDevRect`. Added macros `figview_DevX/DevY/DevW`, which return doubles. The old `ToPrintPix*` macros truncate to integers.
- Tests: `revival/tests/print-tests/text/inset-fig.ez` (new), `run-printtexttest`, `check-text.py`.

## What is drawn

- Rectangle, rounded rectangle (Bezier corners, clamped to half the width/height), ellipse.
- Polyline, open or closed.
- Spline: cubic Bezier segments through `CurveTo`.
- Text: standard-14 fonts through `printfont_Lookup(family, bold/italic)`, multi-line, left/centre/right alignment.
- Inset object: white backing and a 1 pt frame, then the inner view through `view_PrintDevRect` if it answers "generic", clipped to its box.
- Fit: size is the overall bounds times the print scale plus 12 pt, scaled down to fit the width and height offered, never up, clipped to its box.
- Skipped insets: a dashed placeholder box. The count goes in the "printinsetsskipped" property on the figure. It is reset at the start of each `PrintDevRect`, and nested figviews add their own count.

## What is not drawn

- Arrowheads and dashed lines: the 6.3.1 figure model has no such attributes. `figattr` has only shade, line width, corner, colour and font, and the old PostScript path has none either. The fixture therefore has an open polyline and no arrow or dash.
- Line join/cap: `printdev` has no setter, so the device default is used.
- Print-rect trimming to 7.5 x 9 in (done in the old path): replaced by the fit-to-offered-box scaling.

## Build and test

- Deleted `*.o *.eh *.ih` in `src/atk/figure` (the `.do` files were left), then ran `make dependInstall` there. It succeeded, with only the usual pre-existing warnings.
- Nothing statically linked changed, so no `runapp` relink is needed.
- The fixture first failed to parse (the group needs a closing `#endgroup`). I fixed the fixture, not the code.
- Suite run: ALL PASSED, 0 failures. The new checks are valid PDF/PS, 0 skipped insets, the figure text "Figure label" present and inside the margins, and the text oracle.
- PNG: `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/inset-fig-1.png`
- Test output directories: `scratchpad/ptt-fig1` to `ptt-fig3`.

## Open questions

- Should arrowhead and dash attributes be added to the figure model? That is a data-format change, so it is probably out of scope.
- Inset objects holding a figview are covered by code only. The fixture has no nested inset.

## Coverage pass

Fixture `text/inset-fig-all.ez` (generated, 8 figures, 4 pages) with `check-cover.py` (new, imported by `check-text.py`): every figobj class and every figattr attribute is drawn and checked exactly from the PDF content stream (fill colour from shade and colour, stroke colour, line width incl. 0 = 0.5 pt hairline, shape size, curve and line counts, rrect corner incl. clamp). Covered: rect, rrect (corners 0, 4, 12, clamped 100), ellipse, open/closed polyline, open/closed spline, backwards rect, shades -1..8, red/blue/green, line widths 0/1/3/8; text in andy/andysans/andytype/andysymbol, plain/bold/italic/bold-italic, 8/12/14/16/18/24 pt, left/centre/right (one anchor), multi-line, coloured; groups nested two deep with colour, shade, width and corner inherited; empty figure; printscale 0.5 with an origin offset; a figure wider than the page (scaled, text shrinks with it); a figure taller than a page (two slices adding to the natural height); inset objects: text, table, a figure inside a figure, and calcs (dashed placeholders, count 2 in the document).

Bugs found and fixed:
1. Uninitialised `type` before `dataobject_Get` (figv.c, two sites; also `table/print.c`): set to NULL.
2. Text bounds of a figure that was never displayed: `figotext` keeps its width from screen font metrics (10 pt with no window), so `FigDevNatural` cut text off at the right edge. New `figotext_PrintDevExtent` (printfont widths); `FigDevNatural` unions it with the overall bounds.
3. `DesiredPrintSize` rounded to nearest, so a figure could be offered a size up to half a point smaller than it needed and be shrunk by that (12 pt text printed at 11.99). Now rounds up.
4. A figure inset's skipped count came only from nested figviews; any child that sets "printinsetsskipped" (table, zip, figure) is now added.

Not printable: arrowheads, dashes, join and cap styles have no attribute in the 6.3.1 figure model. A calc inside a figure gets a dashed box with no label text (a table cell and the text layer do label it). Untested: an unprintable inset inside a text inset inside a figure or cell (textview's PrintDevRect sets no count property; static text code, left alone).

Test: `run-printtexttest` ALL PASSED (`scratchpad/ptt-cov7`). PNGs: `scratchpad/png/cov-fig-all-1..4.png`. wdc must relink nothing; figure is dynamic (`make dependInstall` in `src/atk/figure` done).

Follow-up: figure and zip placeholders for unprintable insets now carry the label "A <class> inset", clipped to the box (figv.c, zipoimbd.c); check-text.py oracle for inset-zip-more allows it.
