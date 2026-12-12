# PDF printing, phase 4: the value family through one print drawable

Status: done, stopped at the end; a runapp relink is needed for GUI printing (below). Nothing committed. Diff:
`print-phase4-value-session.diff` (tree root). New files needing `fossil add`: `src/atk/support/printgr.{c,ch}`,
`revival/tests/print-tests/gen-inset-value-all.py`, `printcheck/value.py`, `text/inset-value{,-cel,-lset}.ez`.
Delete `revival/tests/print-tests/gen-inset-value-all.py.bak` (left by a `sed -i`, see deviations).

## Survey and feasibility gate (passed)
Value views draw with MoveTo/DrawLineTo/DrawLine, Draw/Fill/EraseRect(Size), FillTrapezoid, Draw/SetFont/DrawText/
DrawString with alignment flags, Set/GetForegroundColor/BackgroundColor/FGColor (sbuttonv bevels), transfer modes
COPY/BLACK/INVERT/XOR/AND, White/Black/GrayPattern tiles, Set/ClearClippingRect, DisplayClass; metrics through
`fontdesc_FontSummary/StringSize/CharSummary(font, GetDrawable(self))`. No BitBlt/PixImage anywhere. thumbV's wheel is a
glyph of the icon font `values25`. pianoV and sliderV printed correctly on the first try with no per-view code.

## Design
- `printgraphic` (`src/atk/support/printgr.c`, dynamic `printgr.do`; in support, not printdev, because it needs graphic.ch and
  print, which build after printdev). Screen coordinates (pixel = point, y down) map to device (x-left, h-(y-top)); lines and
  outlines through pixel centres, 1 pt; fills exact. Colour: fg/bg, names via `print_LookUpColor`. Tiles: GrayPattern n/d is
  the fg/bg mix in sixteenths (as X); COPY paints the tile colour, BLACK/INVERT/XOR/OR the foreground, WHITE the background,
  AND only a white tile (no partial wash), DEST nothing. Clipping: region bounding box as a device clip in a Save. Ovals,
  arcs (chords), polygons, trapezoids, rounded fills. Pixel ops and regions draw nothing, are counted and reported on stderr.
  Colour/width are re-emitted only when they change.
- Metrics: `fontdesc.ch` gains `struct fontdesc_devmetrics` + `fontdesc_SetDeviceMetrics/DeviceMetrics` (functions, so .do
  files still load where they are absent). `fontdesc__FontSummary` and every xfontdesc metric method hand a graphic that
  `Handles()` claims to the table, before touching X or the X width caches. printgraphic answers from the AFM print fonts
  (family + bold/italic, point size; ascent/descent rounded up, widths rounded). Icon fonts: glyph bitmaps from the `.fdb`
  source installed to `lib/printfonts/<family><size>.fdb` (value's Imakefile now installs `values25.fdb`), drawn as rect runs.
- `valueview` (once for all): GetDevPrintInterface("generic"), DesiredPrintSize (75 x 75 as DesiredSize; a set dimension is
  kept), PrintDevRect (swap in a printgraphic, clear back/border/mask tiles, re-run LookupParameters, the screen's static
  DrawFromScratch, restore drawable/tiles/geometry, RequestFullUpdate if on screen), PrintDevDoc. GetManyParameters now
  clears `found` first (an unlinked view had garbage flags: crashed sliderV via fontdesc_Create(NULL)).
- Containers: a value cel with a parameter script prints its control (script-less ones still placeholder: the screen prompts);
  while it prints, `celview_GetManyParameters` answers from the script (headless there is no resource database).
  `AdewPrintChild` gives a valueview child its whole box, as the screen does (cel desw/desh, lset leaves).

## Views
Print: sliderV, sliderstrV, stringV, buttonV, onoffV, checkv, controlV, thumbV, thumbstrV, bargraphV, pianoV, fourwayV,
mbuttonv, GetRecV. Opt out (placeholder, counted): enterstrV (typed text is a child etextview), menterstrV and clicklistV
(their text is a separate view in an lpair beside them).

## Tests
`run-printtexttest --compare` (fresh dir): ALL PASSED, 0 failures. value.py: valid output, skipped = opted-out views (+1
script-less cel), view count and sizes, every path/rect/text of each view inside its rectangle, each label/value printed in
one place, PDF/PS byte-identical on a second run. Golden: NEW inset-value, inset-value-cel, inset-value-lset; DIFFERS
piano_isolated (15 not printed -> 0) and xmas (2 -> 1, the "Trim the tree" button; ness remains). Not blessed.
PNGs: scratchpad/png/value-*.png.

## Relink (wdc)
fontdesc.c and xfontd.c are static in runapp; until relinked, GUI printing of a value view would hit a missing
`fontdesc_SetDeviceMetrics`. libbasics.a is installed; run `(cd src/atk/apps && make dependInstall)`. Headless tests use the
.do copies and already pass.

## Old behaviour seen (not changed)
pianoV starts `tmpval` at 0, so stored notes are never shown bold and label 0 is never drawn (keys use labels 1-11).
GetRecV stores a malloc'd pointer in its value on first draw (also when printed). Buttons/onoff draw labels 2-8 times
(full redraw + embossed shadow) at one spot. lset value leaves do not apply their `pdoc` parameters (screen too). In
piano_isolated the control column lies above the page (existing lset layout; the golden had the same geometry).

## Later coverage
The print drawable fits any view that draws with graphic primitives: labelview, strtblview, lookzview, suite/aptv
buttons, sbuttonv-based panels, palettes and rulers (lprrulerv, tabrulerv); icon fonts via lib/printfonts (con12/icon12).

## Rule deviations
One `sed -i` on gen-inset-value-all.py (piano labels) left a `.bak`; some read-only checks and the fixture print runs
used `;`/`&&`/loops; `make -W file` was used to force rebuilds instead of deleting objects.
