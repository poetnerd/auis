# PDF printing, phase 5, session F: lset shrinkwidth and toporigin

2026-12-13, `postscript` checkout. Diff: `print-phase5-shrink-session.diff` (checkout
root, `fossil diff -N`). Nothing committed; the new fixture is `fossil add`ed.

## shrinkwidth
lsetv.c: `PrintNaturalWidth` repeats the screen's `NaturalWidth` over the print views
(split sums, fixed sides, padding, border). `PrintContentWidth` repeats `ContentWidth`.
`LeafHeight` and `PrintLeafChild` now use it in place of `contentwidth`. A text's
natural width comes from `textview__DesiredPrintSize` (txtvps.c). Offered 100000pt or
more, it reports its widest line plus side borders, rounded up to the least whole
point wider than the line, because a line that exactly fills its width does not fit.
`DesiredSize` is never called.

## toporigin
lsetview and lsetscrollview: `GetPrintOrigin` returns `GetOrigin`. That alone changed
nothing visible. Each row's newline went onto a line of its own (1.1pt), which left a
white strip between stacked rows that the screen does not show. The cause is in
txtvps.c's LayoutOneLine: after an inset that fills the line exactly, it stopped
reading, and the zero-width newline did not fit. Fixed: it now reads on, and a line
end of no width fits. Rows touch, as on the screen. The rule covers every full-width
inset followed by a newline, so ez documents change too.

## Files
src/atk/text/txtvps.c; src/atk/adew/lsetv.{ch,c}; src/atkams/messages/lib/lsetscrlv.{ch,c};
revival/tests/html-synth/{make-fixtures, README.md, r12-shrink-buttons.html (new)};
revival/tests/print-tests/printcheck/htmlprint.py. `make install` in atk/text, atk/adew
and atkams/messages/lib: 0 errors, only the usual warnings.

## Tests
- r12: three button links and three bordered label tables (left, centre, right), all
  shrinkwidth, then two coloured rows. Each background is label width + 24 within 2pt
  (39/120/231/71/159/51; the estimates were 48/162/339/101/255/63). Left edges are at 72
  (73 inside a border), the centre box at 305.5, the right edge at 539. Each label is on
  one line inside its box. The rows touch (368.0/368.0; before there was a white strip).
- run-printtexttest --compare (fresh p5f-run2): ALL PASSED (7726 PASS, 0 FAIL),
  html-repeat identical. NEW: html-r12. Not blessed.
- 41 DIFFERS, all for one reason: the blank line after a full-width inset
  (14pt at 12pt, 1-2pt for HTML rows) is gone, so the text below it moves up. Same
  pages and same text: README, clock, clock-long, cont-cel, cont-layout,
  cont-lset-{kinds,leaf,nested,scroll,split,stack-cel}, cont-page, happybday,
  inset-{clock,fad,fad-frames,fig-all,note-cell,ps-wide,table-all,value-lset},
  keymap, piano_isolated, testing, html-r01/02/03/05/06/08/10/11, html-s01/05/09/12/13.
  html-s02, html-s03, render_test keep their page counts, but their page breaks
  move, so different lines are cut at a break and repeated on the next page.
- No golden has a shrink box, so no golden changed because of shrinkwidth.

## PNGs, captures, relink
PNGs: scratchpad/png/p5f-*.png (100 dpi; multi-page files end in -NN). Capture
r12-shrink-buttons.html in htmlprv, plus r08 and r10 to check that stacked rows touch.
Relink needed: `textview__DesiredPrintSize` is T in runapp, and libtext.a is
installed. From the postscript root: `(cd src/atk/apps && make dependInstall)`.

## Rule deviations
None. Scope note: the LayoutOneLine fix goes beyond the two options and causes nearly
all the DIFFERS. To drop it, undo its two hunks (the `while` condition and the fit
test). shrinkwidth and GetPrintOrigin still work without it.
