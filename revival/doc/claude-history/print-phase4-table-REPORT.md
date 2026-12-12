# Phase 4: table inset printing, report

Changed: `src/atk/table/spread.ch` (3 overrides), `src/atk/table/print.c`
(printdev code appended), `revival/tests/print-tests/text/inset-table.ez`
(new), `run-printtexttest`, `check-text.py`. Nothing statically linked
changed; `make dependInstall` in `src/atk/table` was enough.

Drawn: black cell rules (merged runs), text cells with `'` `"` `^`
justification, numbers formatted as on screen (percent, currency, exp,
fixed, general, dates, horizontal/vertical bars), formulas re-evaluated
first, joined cells as one block. Layout is 12 pt body font via printfont
AFM widths, one pixel = one point. A table wider than the space is scaled
down uniformly, never up. Embedded insets that answer "generic" print in
their cell inside the same scaled system and are shrunk to fit the cell;
others get a dashed placeholder box "A <type> inset".

Not drawn: ghost (dotted) edges and any shading (8.0 has none either);
the placeholder count is kept only on the table's own data object
("printinsetsskipped"), so insets inside table cells are not in the
document's skipped count (roadmap follow-up; txtvps.c untouched).
Embedded-inset printing and the placeholder path are untested (the fixture
has no inset cells).

Test: `run-printtexttest` -> ALL PASSED: 0 failures (output dir
`scratchpad/ptt-table3`). Fixture checks: valid PDF/PS, 0 skipped insets,
cell strings and formula values present, table inside the margins.
PNG: `scratchpad/png/inset-table-1.png`.

wdc must run: nothing required; spread.do was installed by dependInstall.
Open: fixture's last row omits the trailing `|`; with it the formula row
produced a stray "SYNTAX!" fourth cell (reader quirk, not investigated).

## Follow-ups

1. Line before an inset: `txtvps.c` now treats a line cut short by a view
   word (`start == wordflag_View`) like one cut short by a placeholder
   (`beforeplaceholder`), so it is not fully justified. `inset-table.ez`
   first line checked in the PNG.
2. Nested skipped counts. The table zeroes its "printinsetsskipped" at the
   start of every `PrintDevRect` call (each call draws the whole table, so
   the count is the table's total, not per slice). `txtvps.c`
   `NoteChildSkips()` reads `view_GetPrintOption(v, printinsetsskipped)`
   (matte forwards it; the child dataobject is not reachable from the
   matte) after each `DrawViewWord`, keeps the last count per distinct
   view (a view drawn in several page slices is counted once), and
   `textview__PrintDevDoc` adds the sum to its own count and stderr
   message. Any inset that sets the property is counted.
3. New fixture `text/inset-table-cells.ez`: image cell, zip cell, text
   cell. Checks in `check-text.py` (also in run-printtexttest's file and
   stem lists): zip counted (1 not printed), placeholder drawn, one image
   inside its cell. PNGs in scratchpad/png.
4. Trailing `|`: the reader's format. A black right edge is written as
   `\t| ` (bar plus a space, then newline); `ReadLeftColor` consumes
   that. A bare `|` with no following space is read as a cell whose
   formula is `|`, giving SYNTAX!. Not a reader bug; the fixtures use the
   correct form (the Sum row of `inset-table.ez` just has no right edge).
   No `tabio.c` change.

Builds: `src/atk/text` and `src/atk/table` dependInstall done. wdc must
relink runapp: `cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`.

## Coverage pass

Fixture `text/inset-table-all.ez` (generated, 9 tables, 4 pages) with `check-cover.py`. Covered and checked from the content stream (positions relative to the table's own left edge, so independent of page layout): general, fixed, exponential, percent, currency (default and 0 places), the three date formats, default and explicit precision, precision shrinking and the `*` overflow, horizontal and vertical bars (positive, negative, clamped), formulas (sum, max, min, sqrt, abs, floor, mod), error cells (SYNTAX!, ERROR!, NOVAL!, and inf and nan which the screen shows the same way); `'` `^` `"` and unprefixed justification; long text clipped to a 38 pt cell interior; joined columns, joined rows and a 2 x 2 block (text centred over the block, rules skip joined edges); black, ghost (not drawn) and missing edges on every side; column widths; an explicit row height; a table wider than the page (scaled 0.766, text shrinks, inside margins); insets in cells: text, figure, a table holding a calc, and a calc (dashed placeholders, document count 2); a 70-row table taller than a page (every row visible on exactly one of two pages).

Bugs found and fixed in `src/atk/table/print.c`:
1. Uninitialised `type` before `dataobject_Get`: NULL.
2. Explicit row heights (`\rows`, set by dragging a row border) were ignored; the screen uses them as is. `TPLayout` now does too.
3. Skipped insets inside a table nested in a cell, or a figure in a cell, were not in the document count; the cell's child dataobject property is now added to the table's.

Behaviour to know: a table taller than a page is sliced by the text layer, so a row can be cut across the page boundary (clipped, drawn whole on neither page). Exponential format prints as fixed because the screen does ("not implemented" in the menu). Date 35000 prints 29 Oct 1995, which is `table_FormatDate`'s result on screen too. `ARITH!` for NaN is dead code on this platform (screen and print show `nan` and `inf`).

Test: `run-printtexttest` ALL PASSED (`scratchpad/ptt-cov7`). PNGs: `scratchpad/png/cov-table-all-1..4.png`. Nothing static changed; `make dependInstall` in `src/atk/table` done.

Follow-up: print now keeps the screen's spread_BORDER (20 pt) above and left of cell (0,0), in the layout size and the drawing, so tables sit where they do on screen in text, figures and cells (print.c); inset-table-all nested-table column widened to fit.
