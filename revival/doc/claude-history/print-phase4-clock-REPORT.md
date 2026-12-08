# PDF printing, phase 4: clock (analog face)

Status: done, stopped at the end. Nothing committed. Diff: `print-phase4-clock-session.diff` (tree root).
New unversioned files need `fossil add`: `revival/tests/print-tests/gen-inset-clock-all.py`,
`text/{inset-clock,clock-doc,inset-clock-all,clock-long}.ez`.

## Inventory (clock.c, clock.ch, clockv.c)
Datastream (version 1), and the menus that set the same fields:
- hand lengths h/m/s, percent of the radius, -100..100 (0 = no hand; negative = a hand from the rim
  inward, the "tail"; menu: seconds none / radial 100 / floating tick -20); hand widths h/m/s (px);
- ticks: tick length (percent of radius), major count, minor count (menu: none, 1/4, 4/12, 12/60);
  minors are -1 x length, majors -2 x length, both 1 px, from the rim inward;
- border: shape (0 circle, 1 square), width (menu 0 none, 1, 2, 3; data any);
- labels: count (0, 1, 4, 12), font face (0/1/2), family, and the label strings (Arabic, Roman, English
  sets), placed at -3 x tick length, centred; font size = tick length x face size / (150, or 75 with no
  major ticks);
- default object: square, border 2, 12/60 ticks, length 5, labels 12 3 6 9, Andy plain, hands 60/80/-20,
  widths 4/2/1. `epoch` in clock.ch is the update interval (1 s), not a time zone; there is no zone or
  time offset in the data, so none is honoured. The screen shows `localtime(now)`; so does print.
Each item has a fixture and a check (below).

## Changes
- `src/contrib/time/clockv.ch`: four new overrides (GetDevPrintInterface, DesiredPrintSize, PrintDevRect,
  PrintDevDoc); no new methods, no data fields.
- `clockv.c`: the screen geometry is factored, so screen and print share it: `HandGeometry` (ticks and
  hands), `LabelGeometry`, `BorderGeometry` take the face size in pixels and give pixel positions;
  `PlotPoints`/`PlotLabels`/`Redraw` call them (same integer arithmetic, same results). Print path:
  `DevFace` draws in points from those functions (border, minor and major ticks, labels via
  printfont Lookup/StringWidth/Ascent/Descent as figure/zip/aptv do, then hour, minute, second hands).
  Not factored: the three-line hand-position formula (clock.c `UpdateTime`) is repeated in `DevFaceTime`,
  because making it a clock method would change a .ch that launchapp.c includes; the time comes from
  SOURCE_DATE_EPOCH when set (as pdfdev/headrtv do), else now, via `localtime` like the screen.
- Face size 200 px natural at 80 px/in = 180 pt square, scaled down to fit, never up, top left of its box
  (as calc). Clipped to the face box, as the window clips. troff `clockview__Print` untouched.
- Tests: `gen-inset-clock-all.py` (new, makes inset-clock-all.ez, clock-long.ez; its VARIANTS table is
  read by the checker), fixtures `inset-clock.ez` (square default; round, 12 bold sans labels, mid-line;
  one in a table cell, scaled down), `clock-doc.ez` (document that is only a clock), `inset-clock-all.ez`
  (16 variants: circle/square, border 0/1/2/3/6, labels none/1/4/12, Arabic/Roman/English, tick sets
  none/1-4/4-12/12-60/long/zero length, no seconds hand, radial and floating seconds, sans bold and
  type italic fonts, 5 pages), `clock-long.ez` (hands 150/130/-150 on a square face; hands -60/-90/-100
  on a round one). Checks in `check-cover.py` (`clock_block_check`, `clock_layout`, `clock_ink`),
  `check-text.py` (hook, `clock_repeat`, `clock_later`), `run-printtexttest` (fixtures, repeat run,
  run an hour later), `ez-print-text-gui-test` (ALLDOCS, steps, expected pages).
- Checks per clock: 0 insets skipped, page counts, square face of 180 pt (or scaled for the cell),
  every stroke counted, border box/kind/width, every tick and hand on the right ray at the right
  distance and width (independent oracle, 1.7 px tolerance), labels in order, size, font, centred where
  the screen puts them, inside the margins, text equal in PS and PDF, no ink in a ring outside a face
  (long hands are clipped), page ink inside the box (clock-doc), byte-identical on a second run, and
  the hands move when SOURCE_DATE_EPOCH moves an hour.
- `check-cover.py` `page_gray` could not parse gs's PGM header (a `#` comment line): it returned no
  pages, so `side_ink` (figure and table tests) reported nothing and passed vacuously. Fixed; the
  figure and table checks still pass with it now really measuring.

## Drawn / not drawn
Drawn: border (circle or square, width), ticks, labels (standard 14 fonts: Andy to Times, andysans to
Helvetica, andytype to Courier; bold/italic), three hands with widths and lengths including tails and
over-long hands (clipped). Hands print as plain black strokes, no XOR crossing inversion. Hand width 0
prints as 1 px, as X does. Not drawn: nothing else on the screen (the cursor and menus aren't ink).
Faithful old behaviours kept, not fixed: tick ends come out one pixel off at 12 and 6 (a `long` truncation
of `x1 + tiny negative`), so the 12 o'clock tick is slightly slanted on screen and paper; with a zero tick
length there are no labels either (their radius is 3 x 0).
Not verified: live on-screen comparison (wdc, below); label widths differ slightly from the screen
because Andy/andysans map to Times/Helvetica.

## Build
`make dependInstall` in src/contrib/time (clean; clock.do, clockv.do installed). No static change, no
runapp relink: the new methods are overrides of existing view slots; launchapp.c includes clockv.ih only
to call clockview_New.

## Results
- `run-printtexttest` (`ptt-clock5`): ALL PASSED: 0 failures.
- `--compare` (`ptt-clock6`): NEW clock-doc, clock-long, inset-clock, inset-clock-all. DIFFERS
  `clock.pdf` (build/help/clock.help holds a clock inset: was "A clock inset could not be printed", now
  the face) and `testing.pdf` (revival/testing.ez holds one clock: same). timeday and wrtstmp hold no
  clock, unchanged. Nothing else differs.
- PNGs (100 dpi) in scratchpad/png: clock-inset-clock-1, clock-clock-doc-1, clock-inset-clock-all-1..5,
  clock-clock-long-1 (clock-help-1..5 is the help file).

## wdc must run
Bless after review: `revival/tests/print-tests/run-printtexttest --bless <fresh dir>` (adds 4 goldens,
updates clock.pdf and testing.pdf; the previous note-phase diffs are included if not yet blessed).
Open each on screen (scratch HOME; from Terminal.app):
`mkdir -p /tmp/ck/home; cd /Users/wdc/src/AUIS/postscript; for d in inset-clock clock-doc inset-clock-all clock-long; do cp revival/tests/print-tests/text/$d.ez /tmp/ck/$d.ez; done`
then `HOME=/tmp/ck/home ANDREWDIR=$PWD/build DISPLAY=:0; build/bin/ez /tmp/ck/inset-clock-all.ez`
(one `DISPLAY=:0;` statement first, as usual), and the same for the other three. Or
`revival/tests/print-tests/ez-print-text-gui-test run inset-clock clock-doc inset-clock-all clock-long`.

## Follow-up: placement review
- Inline placement is not a clock bug. The text layer hangs an inset from the baseline unless the view
  gives a print origin (`txtvps.c:1703`, `view__GetPrintOrigin` = 0,0); calc, zip and fig print the same way
  (golden `inset-calc.pdf` shows the same gaps and hanging), only noprint sets an origin. The clock's
  DesiredPrintSize height equals what PrintDevRect draws (square, scaled to the width offered), so the line
  does grow to the clock. Kept; if baseline-sitting is wanted it is a one-line `GetPrintOrigin` returning
  y = height, and it should then be done for calc/zip/fig too.
- Variant clocks that "land on the next row" are plain word wrap: caption, space, then a 180 pt clock that no
  longer fits; the clock moves to the next line (and page) in document order.
- Table case was a real bug, not placement: `printdev` keeps the current font across Save/Restore, so a cell
  child's SetFont leaked into the cell texts after it ("beside" printed at 4 pt, then stray marks from a
  mis-set fixture). Fixed in `src/atk/table/print.c` (after the child's PrintDevRect, ~line 781: reset the
  table's font), dynamic `table.do`, no relink. It also fixes the same leak after calc (bold "beside"). The
  fixture row also lacked the trailing tab/space the table format needs; `inset-clock.ez` is now written by
  the generator so it keeps them (the editing tool strips trailing whitespace).
- New check (`clock_layout`, `check-cover.py`): no document text overlaps any clock's box (labels are the only
  text inside), plus inset-clock: the text after the mid-line clock starts below it. Run: ALL PASSED
  (`ptt-clock12`). `--compare` (`ptt-clock13`): NEW the 4 clock PDFs; DIFFERS clock, testing (clock now drawn),
  and inset-calc, inset-chart, inset-org, inset-table-all (table font fix: same text and layout, the text after
  an inset in a cell now has the table's font; checked by rendering inset-calc page 2 before and after).

## Follow-up: horizontal placement as on the screen
- `clockv.c` DesiredPrintSize now returns the whole width offered and a height of the face (180 pt, scaled
  down to the width, never up); PrintDevRect centres the square face in its box both ways. Table cell: centred
  in the cell (scaled to the cell). PrintDevDoc unchanged (top left of the margin box).
- What txtvps offers an inline inset: the FULL line width (`linewidth` = column less margins, `txtvps.c:1544`
  MeasureView), not the rest of the line. So the clock never sits beside its caption: it goes to its own
  line below (or after a short word, e.g. "line", its box starts after the word and runs to the margin, the face
  centred in that box). The screen offers the rest of the line, so "circle-thin: <clock>" is beside on screen
  and below in print. Reported, txtvps not changed.
- Checks: inset-clock-all is 6 pages (3 clocks a page); new check that every face is centred on the column
  (x = 306), except the mid-line and cell clocks of inset-clock; clock-long captions are capitals with a blank
  line above each clock, because descenders of the caption otherwise fall in the "ring" check.
  ALL PASSED (`ptt-clock16`). `--compare` (`ptt-clock17`): same set as before (4 NEW; DIFFERS clock, testing,
  inset-calc, inset-chart, inset-org, inset-table-all). PNGs regenerated at 100 dpi.

## Draft log entries
No genuine old bug in the clock itself. revival.md / porting-changelog.md (test-harness only): "check-cover.py
page_gray failed on gs's PGM comment header and returned no pages, so side_ink passed vacuously; fixed."
