# PDF printing, phase 5, session D: HTML mail print mode; rounded corners and borders

Session 2026-12-13, `postscript` checkout. Diff: `print-phase5-corners-session.diff`
in the checkout root. Nothing committed; two files `fossil add`ed.

## Test mode
`htmlatktest.test print <outdir> <fixture>...` (src/atkams/messages/lib/htmlatktest.c),
chosen over printtexttest because it already links htmlatk.o and libmsshr. It
renders each fixture with htmlatk_Render into an in-memory text on the "default"
template (as htmlprv does), and prints it through textview's PrintDevDoc to
`html-<stem>.pdf/.ps` (plus an empty `.expected`). No write/read round trip.
`run-printtexttest` runs it on every `revival/tests/html-synth/*.html`, and again
into `repeat/`.

## Corners and borders (src/atk/adew/lsetv.c)
New `DrawRoundLeaf`, used for a leaf with a child and `radius` or `borderwidth`
set. It follows the screen's `DrawRoundedBox`: the radius is clamped to half the
smaller side and to 64. The background fills the rounded outer shape. The child
is clipped to that shape, because the screen paints over anything outside the
curve. The border is a ring inside the leaf's edge, `borderwidth` wide, drawn over
the child as one nonzero fill: an outer rounded path and a reversed inner one
inset by bw with radius r-bw (square when that is not positive). Each corner is a
CurveTo with kappa 0.5523. The child placement code moved into `PrintLeafChild`,
unchanged. Leaves with neither option take the old path, and all golden PDFs
still match byte for byte. Clipping needed a new printdev method, `Clip()`
(pdfdev `W n`, psdev `clip newpath`), added last in printdev.ch so existing method
indices do not change. pdfdev/psdev rebuilt.

## Files
src/atk/adew/lsetv.c; src/atk/printdev/{printdev,pdfdev,psdev}.{ch,c};
src/atkams/messages/lib/htmlatktest.c; revival/tests/html-synth/{make-fixtures,
README.md, r10-rounded-borders.html (new)}; revival/tests/print-tests/{run-printtexttest,
printcheck/__init__.py, printcheck/htmlprint.py (new)}.

## Tests
- printcheck/htmlprint.py: on r10, for each of 8 boxes: border ink on all four
  edges at the right width; the corners are cut out (no border or background
  ink there) where radius > 0 and square where it is 0; a ring of 8 curves per
  rounded border and no curves on the square one; each rounded background is
  one 4-curve shape inside its border; 7 of 7 rounded clips; each box's text is
  inside it; the nested box sits inside the outer one; the PS has curveto and
  clip. Every html-synth fixture: valid PDF/PS. html-repeat: all 26 fixtures
  byte-identical on a second run.
- run-printtexttest: ALL PASSED (7603 PASS lines, 0 FAIL). `--compare`: NEW for
  the 26 html-* PDFs, DIFFERS none, MISSING none. Not blessed.
- html-render-tests: 9/9 pass.

## PNGs (100 dpi)
scratchpad/png/p5d-r10-rounded-borders.png, p5d-r08-background-colors.png,
p5d-s09-digest-font-colspan.png, p5d-s13-mixed-cid-remote-colspan.png

## Screen captures for htmlprv
r10-rounded-borders.html (main); r08-background-colors.html,
s09-digest-font-colspan.html, s13-mixed-cid-remote-colspan.html (to match the PNGs).

## Relink
None needed: adew and printdev are dynamic (.do); runapp is unchanged.

## Findings, not fixed
- s02, s10, s12 each print "A lset inset could not be printed". htmlatk.c wraps
  wide rows (minwidth > 0) in `lsetscrollview`, which has no print interface, so
  s02 (370 listing tables) prints almost nothing. This is the next gap for
  HTML printing.
- The print path aligns a leaf with `contentwidth`, not `ContentWidth()`, so
  shrink-to-fit buttons (`shrinkwidth`) print at htmlatk's estimated width.

## Rule deviations
None. `fossil add` was used for the two new files so that the diff includes them.
