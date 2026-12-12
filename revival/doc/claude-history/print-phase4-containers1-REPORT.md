# PDF printing, phase 4: containers I (lset, cel, page, ness)

Status: done, stopped at the end. Nothing committed. Diff: `print-phase4-containers1-session.diff` (tree root).
New files need `fossil add`: `src/atk/adew/adewprt.h`, `revival/tests/print-tests/gen-cont-all.py`,
`revival/tests/print-tests/text/cont-{lset-split,lset-nested,lset-kinds,lset-leaf,lset-doc,lset-doc-tall,cel,cel-doc,cel-doc-image,page,page-doc}.ez`.

## Inventory (from the sources)
- lset data (`lset.ch`, persisted `\V 9`): type (1 side by side %, 2 stacked %, 11 left/top fixed, 12 stacked top fixed, 13 right fixed), pct,
  nobar, noseam, vcenter, autoheight, minwidth, minheight, and per leaf bgcolor, padding, padtop/right/bottom/left, valign, halign +
  contentwidth, fixedheight, a child (dataname/viewname) or none. In memory only (htmlatk sets them, no datastream has them): radius,
  borderwidth, bordercolor, shrinkwidth, toporigin. lpair draws a 1 px black bar in a 1 px seam (nobar hides the bar, noseam removes the seam).
- celview: one child in the whole box; no border or shadow unless the user toggles `drawing` (off); `desw`/`desh` pin the size; mode 1 is
  invisible (0 x 0); application 10 (value) cels build their view by prompting.
- pagev: the screen shows `page->NowPlaying` (the datastream records it with `*`); troff `Print` prints every page with `.bp` between,
  and so now does the PDF path.
- nessview: a `scroll` over a textview of the script. Real users: happybday.d/xmas.d (cels, lsets), render_test.ez and piano_isolated.ez
  (lsets, V1 data), build/help has none.
- Why xmas.d counted the ness as not printed: ness is not built in this tree (`MK_NESS` defined nowhere, no `ness.do`/`nessv.do` in
  `build/dlib/atk`), so `nessview` cannot load and the text layer draws "A unknown inset could not be printed". With ness built,
  scroll's delegation (`scrollee` = the source textview, whose dataobject is the ness text) already answers "generic". `nessv.c`
  untouched and untestable here; no fixture (it would pin the not-built result).

## Changes (all `.do`, nothing static; `make dependInstall` in `src/atk/adew` and `src/atkams/messages/lib`, no relink)
- `adew/adewprt.h` (new, shared static helpers): `AdewMakeView`, `AdewPlaceholder` (the txtvps look), `AdewPrintChild` (child's own size at
  the top of its box, valign, clipped to the box, counts unprintable), `AdewPrintDoc` (margin box, page slices), skipped-count property.
- `lsetv.ch/.c`: `GetDevPrintInterface`, `DesiredPrintSize`, `PrintDevRect`, `PrintDevDoc`. Layout is lpair's: `SplitSizes` =
  `lpair_ComputeSizes` (seam, pct, fixed), VCENTER and AUTOHEIGHT as `lpair_ResetDimensions`, leaf padding/halign/valign as `placechild`,
  leaf height as `lsetview__DesiredSize` (minheight, fixedheight, empty cell 256). minwidth: laid out at that width, scaled down whole,
  never up. Print views are made headless from the data (a split's two lsetviews in `obj[]`, a leaf's child in `child`/`app`) or the
  screen's are used; `dolink` drops the print-made ones if the view is later linked (`DropPrintViews`).
- `celv.ch/.c`: the four methods; the child comes from `celview_makeview` (as `InitChildren` does) when not yet made; value cels,
  views that will not load or print get the placeholder; PrintDevDoc delegates to the child's (text pages itself), else one page.
- `pagev.ch/.c` (wdc's decision: every page prints, as troff Print did): inline the pages are stacked in order, each at its own
  desired size (`DesiredPrintSize` = widest width, sum of heights; a page that cannot print is a 20 pt placeholder, counted per page);
  as a document each page is a sheet of its own (its PrintDevDoc, else the page at the top left of the margin box / placeholder sheet).
  Views come via `CheckRightSwitchee` (no focus request), the screen's current view is left as it was.
- Tests: `gen-cont-all.py` (fixtures), `check-cover.py` section "containers" (own parser, own lpair model, own PDF walker), `check-text.py`
  (CONTSTEMS, hook, `cont-repeat`), `run-printtexttest`, `ez-print-text-gui-test` (ALLDOCS, steps, expected pages).

## What prints, what does not
Prints: every split type and option above, three-deep nesting, children text/image/raster/table/zip/figure/fad/cel/page/lset, bar and seam,
backgrounds, padding, alignment, minwidth scale, documents that are only an lset (sliced over pages), cel or page. Counts: a `noprint`
child is 1 (also through cel, page, lset); a text child's own unprintable insets are NOT counted (txtvps counts only in PrintDevDoc; same
gap as table cells; follow-up in `textview__PrintDevRect`, a static change).
Not printed: radius/border/bordercolor/shrinkwidth/toporigin (in memory only; phase 5 mail needs them, nothing reaches them from a
datastream so no fixture), ness (not built).
Page fixtures: `cont-page` has stacks of 3, 2, 2, 3 and 3 pages (current page second, first, last, second, last; images, a table, a cel,
placeholders: 3 counted); `cont-page-doc` has 5 pages (current second): 5 sheets, one placeholder sheet, one image sheet, 1 counted.
Checks: every page's words once and in order, box height = sum of page heights, one placeholder per unprintable page.
As on the screen (not bugs): a stacked pct split divides the lset's own height, so a cell can be cut (v25, vft in `cont-lset-split`); an empty
cell is 256 pt; an lset always takes the whole column; rasters are cut at a cell edge, not scaled (existing raster behaviour).

## Tests
- `run-printtexttest scratchpad/c3`: ALL PASSED, 0 failures (about 700 container checks: node boxes, content boxes, bars, fills, every word
  once and in order, first baseline incl. valign, cut lines, placeholders, skipped counts, minwidth scale, page counts, PS = PDF text,
  `cont-repeat` byte-identical second run). `--compare` in fresh `c4`: NEW the 11 `cont-*`; DIFFERS `render_test.pdf` (1 page/1 skipped ->
  8 pages/0: the HTML-mail lsets now print), `piano_isolated.pdf` (1 skipped -> 15 `value` placeholders, a window layout with pct splits),
  `happybday.pdf` (2 skipped -> 0: cels print, the ness-in-a-cel prints the unknown-class message text), `xmas.pdf` (4 -> 2: the bell
  cel prints, the invisible Untrim cel prints nothing, the unbuilt ness and the value button are the 2). Not blessed.
- PNGs (100 dpi) in `scratchpad/png/`: `cont-lset-split-1..2`, `-nested-1`, `-kinds-1..2`, `-leaf-1..2`, `-lset-doc-1`, `-lset-doc-tall-1..2`,
  `cont-cel-1..3`, `-cel-doc-1`, `-cel-doc-image-1`, `-page-1`, `-page-doc-1`, plus `cont-{happybday,xmas,piano_isolated,render_test}-N`.
  Every page of the fixtures looked at.

After the page change: `run-printtexttest` ALL PASSED (`c6`); `--compare` (`c7`) NEW the 11 `cont-*`, DIFFERS the same four
(`happybday`, `piano_isolated`, `render_test`, `xmas`); `cont-page-1`, `cont-page-doc-1..5` PNGs regenerated and looked at.
wdc ran `render_test.ez` printed before display and scrolled: no crash (the `DropPrintViews` path).

Screen comparison fixes (wdc's capture of cont-lset-split): (1) a text child taller than its box was laid out at its full height, so a
line sat with its baseline on the box edge and its body through the bar; `AdewPrintChild` now lays a textview out in the box's height, so
only the lines that fit whole are drawn, as the screen does (cel 200 x 60 now draws 4 lines, not 5 clipped). (2) Screen rule: a stacked pct
lset asks for h0 + h1 (children's natural heights at the width), then the bottom child gets pct% of (total - 1 seam); on a narrow screen
lset that is enough, at the full column it cut v25's bottom line. Print now reports max(h0 + h1, the height at which both children get
their natural height from the split: ceil(100*d1/pct), ceil(100*d0/(100-pct)), plus the seam); not for autoheight, fixed or pct 0/100.
Checks added: lines inside the box with descenders, kept lines = floor((box+1)/14) when cut, words a prefix when cut. Same four DIFFERS.

## Rule deviations
Early read-only calls used `cd ... && ...`; `check-cover.py` got its first container block by one `cat >> file <<EOF`, not the editor
(later edits used Edit). `make dependInstall` in `messages/lib` logged to
`dependInstall-messageslib.log` (tree root) so the adew log stayed. One failed adew build printed to the terminal before logging.
No `rm`, `sed -i`, commit, revert, GUI or printer.

## Untested (needs wdc)
`DropPrintViews` (print before the lset was ever drawn, then scroll to it) and cel/page children made by a print before display need a window.
Old-bug entries for revival.md/porting-changelog.md: none found.
