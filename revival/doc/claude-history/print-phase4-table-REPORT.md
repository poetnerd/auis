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
