# Phase 4: tree, org and chart (aptv trio): report

## Inventory (from the sources)
tree (treev.c): border styles Rectangle (+DropShadow), Circle, Oval, RoundAngle, Folder; connectors
Direct, DogLeg; arrangements Vertical, Horizontal; Fold/NoFold (wrap wide leaf groups); NodeOrder;
NodeWidth/NodeHeight; node font; BackgroundShade (org: 25, nodes cleared white); caption vs name;
node title; empty and one-node trees. Transient window state: highlight/footprint styles, exploded
nodes, the window showing one path (click a node to open its children).
org (orgv.c): treev with Vertical, Rectangle, DogLeg|Fold, DropShadow, shade 25; datastream holds
names, nesting, optional description text per node (shown in a pane under the tree).
chart: Histogram, Pie, Dot, Line, Cartesian, Stack (chartcsn/chartstk draw only scales and labels,
as on the screen); Map (chartmap) is NOT in the Imakefile, so it never loads and shows nothing;
chartx1a is an example application, not a view. Elements: left scale with ticks, bottom labels,
grid, bars/dots/line/slices with names and percents, titles and legends in all four areas (Left,
Top, Right, Bottom; spread strings; fonts), border; empty, all-zero, one-item, negative, large, many.

## Design (revised after wdc's decisions)
- aptv: new `PrintDevEnclosedSize` / `PrintDevFitBody` (headless title/legend/border layout from
  printfont metrics around a body size; enclosures saved and restored), `PrintOval`, and dev
  `PrintString` honours view_ATTOP/ATBOTTOM.
- treev/orgv: Get/DesiredPrintSize/PrintDevRect/PrintDevDoc print what the window shows: the nodes the
  exposure state has open (a fresh view: root and its children; click opens a node's children and
  closes its siblings'; Explode opens a subtree = the "expose all" way). Layout is the window's own
  Arrange_* code, including its Fold rule (a sibling group wider than the space folds into rows, mixed
  leaf/branch groups too), run in a private clone treev (own shadow tree, printfont sizes, pixels at
  80/in) into the space the page offers (width offered; page height for horizontal), scaled down only if
  still too big. The window draws no line to a fold frame, so neither does the print. A live window's
  exposure is copied from its shadow tree; a never-displayed view keeps it in a headless model
  (instance->dev_model), driven by the usual ExposeNodeChildren/HideNodeChildren/ExplodeNode/
  ImplodeNode calls. Exposure is NOT in the org datastream, so org fixtures always print the fresh
  state; collapsed, path, exploded and folded states are covered by `printtexttest.test -tree`.
- chartobj/chartv: as before (natural body 400x300 px, wider for many items, 320 square for a pie;
  chartv prints through a temporary chart view). Bars stay gray (6.3.1's own choice). chartmap untouched.

## Bugs found and fixed
- treev: NodeWidth/NodeHeight attributes were declared but never handled ("Unrecognized Attribute").
- chartobj: Print_Left_Scale divided by ScaleTick (0 for an empty/zero chart); print stopped one tick
  early (missing label, e.g. 500) unlike the screen; dotted grid lines were commented out (now light gray).
- chartdot/chartlin PrintChart ignored negative-value offsets (line left the chart); now use the same
  item points as the screen.
- chartpie: uninitialised `height` headless; SetFont/SetTransferMode on a missing window crashed
  (XSetFunction); PrintSlice args had unordered side effects; zero-sum pie gave NaN positions/percent.
- Layout_Chart factored out of chartobj FullUpdate (screen unchanged).

## Not printed / limitations
Highlight/footprint (selection), org description text, chart palette/description pane, Map chart
(not built), chartx1a. A bare tree has no datastream: tree styles and exposure states are built by
`printtexttest.test -tree` (33 pages). inset-org-classes.ez now reads: root plus its 350 children fold
into a six-column framed grid that fits the page. Noticed, not fixed: an all-zero chart draws
full-height bars on the screen too (baseline at top).

## Files
src/atk/apt/apt/aptv.ch,.c; apt/tree/treev.ch,.c; org/orgv.ch,.c; chart/chartobj.ch,.c, chartv.ch,.c,
chartpie.c, chartdot.c, chartlin.c; printdev/printtexttest.c (-tree); tests: check-text.py,
run-printtexttest, ez-print-text-gui-test. New fixtures (untracked, not added): text/org-doc.ez,
inset-org.ez, inset-org-more.ez, inset-org-classes.ez, chart-doc.ez, inset-chart.ez,
inset-chart-types.ez, inset-chart-areas.ez.
Built (clean + dependInstall): apt/apt, tree, suite, org, chart, bush, contrib/calc, atkams/messages/lib
(foldertreev subclasses orgv). Nothing statically linked into runapp changed.

## Tests
run-printtexttest: ALL PASSED: 0 failures (scratchpad/ptt-aptv5); run-printjobtest passed earlier.
Checks per fixture: valid PDF/PS, 0 skipped, labels/values, open-node boxes/whites/fold frames counted
from the parsed org source (root + children), bars/markers/slices/segments, title/legend order, fonts, no ink in margins.
PNGs: scratchpad/png/aptv-*-N.png (56) and png/aptv-contact-sheet.png.
