# Phase 4, calc (and the aptv print layer): report

## Inventory (calc.c, calcv.c, aptv)
- Outline: rounded box (10x10 corner), plus a second line (white unfocused, black
  when it has input focus).
- Display (area 17): rounded box (8x8), `expr_font` andysans12b, right-aligned at
  right edge - 5, clipped to its box. Shows Expression: the stored value
  (`%f`, trailing zeros trimmed) or, in a live view, a pending "5 + 3 ".
- 17 keys (boxes): digits 7 8 9 4 5 6 1 2 3 0 . in andysans10b, centred; operators
  = + - X / and AC in andysans16b, centred.
- Data: only `Value`. TopTitle/BottomLegend font names are set but no title or
  legend text exists and the view suppresses enclosures, border and controls, so
  none of that is on the screen or the page.
- State: highlighted (just-pressed) key = inverted fill; input-focus outline;
  pending operation/operands. Only Value is saved, so only Value can be a fixture.
- aptv primitives calc's own drawing uses: PrintRoundBox, PrintBox, SetPrintFont,
  PrintString (via PrintObject, Open/ClosePrintStream, Preserve/RestorePrintState).

## Changes
- atk/apt/apt/aptv.ch: one new method `PrintDevFit(d, logw, logh, pixw, pixh, printer)`.
  No new data fields.
- aptv.c: print stream gets `dev`, font, gray, line width (private struct). When
  `dev` is set every primitive draws through printdev, in pixels, y down:
  PrintBox/RoundBox/FilledRoundBox (mode > 0 = corner radius in dev mode),
  Line/MoveTo/LineTo, Circle, Slice (polyline), Path/PathFilled/SetPrintPath,
  SetPrintGrayLevel/LineWidth/Origin, Preserve/RestorePrintState, SetPrintFont
  (printfont_Lookup, size in px), PrintString (centred; view_ATRIGHT/ATLEFT honoured;
  vertical centre from font metrics). `PrintDevFit` scales 80 px/in to points, down only,
  clips, prints border/enclosures if laid out, then calls the printer routine. The
  troff/PostScript path is untouched.
- contrib/calc/calcv.ch/.c: GetDevPrintInterface("generic"), DesiredPrintSize (natural
  135 x 157.5 pt, no window), PrintDevRect, PrintDevDoc (one page, top left of the
  margin box). Area geometry is now one helper (`Area_Rect`) shared by screen and print;
  printing never touches the view's own Areas, so a live window is unaffected.
- Bug fixed (calcv.c): a stored value above ~1e17 overflowed `operand_1[25]` in
  SetDataObject and ObservedChanged (`%f` is >= 29 chars), aborting under fortify;
  now `snprintf` bounded. Seen first as a crash in this fixture.
- Tests: calc replaced by `fad` (see below) in skip, inset-mixed, inset-table-cells,
  inset-zip-more, gen-inset-fig-all/-table-all (regenerated), check-text.py,
  check-cover.py (label "CalcInset" -> "FadInset"), GUI skip step text.
  New text/inset-calc.ez (6 calcs: 95, -12.5, 0, 3.141593, a 22-digit value that clips,
  42 in a table cell; 2 pages) and text/calc-doc.ez (document that is only a calc, 1234.5).
  Checks: 0 skipped, page count, all 17 keys per calc, each display value, 17 key boxes and
  8 rounded-corner curves per calc, Helvetica-Bold, font sizes 10/12/16, 150x175 clip per calc,
  text inside margins. Added to run-printtexttest, GUI ALLDOCS/steps()/expected_pages().

## Drawn / not drawn
Drawn: outline, display (value, right-aligned, clipped), all 17 keys and legends.
Not printed by design: the focus outline and the pressed-key highlight (transient pointer
feedback; no fixture can produce them), and a pending expression only if the view was
never given one (a live view prints what it shows).
Not verified: the live-view pending-expression print (needs a window); fonts are mapped
Andy/andysans -> Times/Helvetica (standard 14), so widths differ slightly from the screen.

## Replacement "can't print" inset: fad
Chosen because fad (fadv) has no print methods, is a plain datastream (a short `$` frame
script), and is unlikely to be ported soon. Placeholder reads "A fad inset could not be printed".

## What tree, org, chart still need
Each needs GetDevPrintInterface/DesiredPrintSize/PrintDevRect (a few lines calling
`aptv_PrintDevFit`) plus a printer routine in pixel units, and its old PostScript Print
routine rewritten to the same primitives. Enclosure titles/legends are only printed if the
view has been laid out, and Size_Enclosures needs a drawable, so headless printing needs
the sizes computed from font metrics (printfont) instead. tree: node boxes/lines/labels;
org: boxes and connecting lines; chart: chartobj subclasses (line, bar, pie via PrintSlice,
dot, histogram, map) each have their own print code. Not ported now.

## Build
make dependInstall in atk/apt/apt, tree, suite, org, chart, bush, contrib/calc (stale
.o/.eh/.ih removed first in all but bush, which wdc rebuilt). Nothing statically linked into
runapp changed. Noticed, not fixed: Operator() does `sprintf(Expression, "%s %s ", Expression, ...)`
(overlapping source/dest), a likely fortify abort the first time an operator key is pressed.

## Tests
run-printtexttest: ALL PASSED: 0 failures (scratchpad/ptt-calc8). PNGs (100 dpi):
scratchpad/png/calc-inline-1.png, calc-inline-2.png, calc-doc-1.png.
