# PDF printing, phase 5, session E: wide HTML tables (lsetscrollview)

Session 2026-12-13, `postscript` checkout. Diff: `print-phase5-lsetscroll-session.diff`
in the checkout root. Nothing committed; one file `fossil add`ed (the new fixture).

## How it prints
`lsetscrollview` (src/atkams/messages/lib/lsetscrlv.{ch,c}) now has
`GetDevPrintInterface("generic")`, `DesiredPrintSize` and `PrintDevRect`. It
prints the lsetview that its `lsetscrollcontent` already holds (`content->inner`,
same lset data object) through lsetv.c's own print code, with no border, bar or
scroll position. `DesiredSize` is never called.

Scale rule: the table lays out at its own pixel width (`lset->minwidth`, one pixel
to a point, without the screen's 12px safety pad). If that is wider than the
width offered, the whole table is scaled by offered/natural (same translate+scale
as lsetview's own PrintDevRect) and reports the offered width; otherwise it prints
at its own width, unscaled. A row that widens with the window (`FillsWidth`) takes
the whole offered width when it fits. Skipped-inset counts reach textview
unchanged, since the inner lsetview writes them on the shared data object.

No `PrintDevDoc`: an lset document opens in lsetview, never lsetscrollview.
No `GetPrintOrigin` either, matching lsetview.

## Files
src/atkams/messages/lib/lsetscrlv.{ch,c}; revival/tests/html-synth/{make-fixtures,
README.md, r11-wide-pixel-tables.html (new)}; revival/tests/print-tests/printcheck/htmlprint.py.
`make install` in src/atkams/messages/lib: clean (only the usual generated-header
warnings).

## Tests
- r11 (new): a 900px three-cell table and a 300px one-cell table, each cell its own
  colour. Checks: 0 skipped (PDF and PS); no margin ink; wide table spans 72.0 to
  539.5pt; each wide cell 300px scaled, within the renderer's 1% split rounding
  (153.5/156.5/156.5, want 156); wide text 6.24pt (12 x 468/900); narrow table
  299.5pt wide at 12pt, unscaled; each cell's text inside its cell; paragraphs 12pt.
- s02, s10, s12: moved from the sweep to a layout check: 0 skipped, table text
  present (s02 down to "Gallery 370"), no ink outside the column, text right edge
  inside it. s02 is now 21 pages (was nearly blank).
- html-repeat: all 27 fixtures byte-identical on a second run.
- run-printtexttest: ALL PASSED (7673 PASS, 0 FAIL). `--compare` (fresh dir
  p5e-run2): DIFFERS html-s02, html-s10, html-s12 (the placeholder line is replaced
  by the scaled table); NEW html-r11-wide-pixel-tables. Not blessed.

## PNGs (100 dpi, scratchpad/png/)
p5e-r11-wide-pixel-tables.png, p5e-s02-large-heavy-tables-font-01..21.png,
p5e-s10-no-doctype-border0-alt-01.png, p5e-s12-colspan-tracking-pixels-01.png

## Screen captures for htmlprv
r11-wide-pixel-tables.html (main); s02, s10, s12 to match the PNGs.

## Relink
None: lsetscrollview is not in runapp (`nm -g build/bin/runapp` has no lsetscr*
symbol); it is lsetscrlv.do, installed by `make install`.

## Rule deviations
None.
