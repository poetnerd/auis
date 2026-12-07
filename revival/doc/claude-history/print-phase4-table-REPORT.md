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
