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
