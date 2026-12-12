# Task: PDF printing, phase 4: tree, org and chart

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm` at all on test output, build products or with
globs (fresh output directory per run; if stale `.o`/`.eh`/`.ih` must go
after a `.ch` change, use that directory's `make clean`); ONE plain
command per Bash call, never parallel builds, no chained `cd && ... &&
make`; file edits through the file-editing tool; stop and report any
permission refusal without retrying another way; never print to a
printer. Build log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process (grep and line ranges, `tail`, short replies).
**Complete in coverage:** every feature each inset has gets a fixture
and a check, and wdc compares each against the screen.

## Background

- `revival/doc/claude-history/print-phase4-calc-REPORT.md`: the aptv
  print stream now has a printdev mode (`aptv_PrintDevFit`, every
  `Print*` primitive), used by `calcv`; it lists what tree, org and
  chart still need: view methods, a pixel-unit printer routine, and
  title/legend sizes from `printfont` metrics because
  `Size_Enclosures` needs a drawable.
- Model view methods on `src/contrib/calc/calcv.c`
  (`GetDevPrintInterface("generic")`, `DesiredPrintSize` with no window,
  `PrintDevRect`, `PrintDevDoc`).
- The test placeholder inset is `noprint` (`src/atk/printdev/`), not any
  real inset.

## Scope

1. **tree** (`src/atk/apt/tree/treev.c`): the tree view's nodes,
   connecting lines, node shapes and styles (`treev.ch` lists the style
   attributes: node border/highlight/footprint styles, fonts,
   orientations), titles and legends.
2. **org** (`src/atk/org/orgv.c`): org charts (built on tree);
   `src/atk/org/example1.org`..`example3.org` and
   `src/doc/mkbrowse/classes.org` are real documents.
3. **chart** (`src/atk/chart/`): `chartv` and every chart type
   (`chartobj` subclasses: `chartcsn`, `chartdot`, `charthst`,
   `chartlin`, `chartmap`, `chartpie`, `chartstk`, `chartx1a`), with
   their labels, scales, legends and titles; `src/atk/chart/sample.cht`
   is a real document.

Each prints inline (embedded in text) and as a document of its own
(`PrintDevDoc`), scaled down to fit, never up. Keep the troff paths.

## Step 1: inventory (no edits), then stop?

No stop: write the inventory into the report and carry on. For each
inset list every visible feature from the sources (every node/shape
style and orientation for tree/org; every chart type and its elements
for chart; titles, legends, fonts, empty and degenerate cases such as an
empty tree or a chart with no data). Every item needs a fixture.

## Builds

All dynamic (`src/atk/apt/tree`, `src/atk/org`, `src/atk/chart`); check
with `build/dlib/atk/index` and `nm` as needed. If a `.ch` gains methods
or fields, rebuild every includer and subclass (`make clean` then
`make dependInstall` per directory, one command each). If anything
statically linked into `runapp` would need to change, stop and ask. If
`aptv` itself needs a change, rebuild all its subclasses (apt/tree,
apt/suite, org, chart, bush, contrib/calc) the same way.

## Tests

Fixtures in `revival/tests/print-tests/text/`, prefer real objects
copied from the documents above: `inset-tree*.ez`, `inset-org*.ez`,
`inset-chart*.ez` (inline, all features), and `tree-doc.ez`,
`org-doc.ez`, `chart-doc.ez` (on their own). Checks: valid PDF/PS, 0
skipped, the expected labels and values present, ink inside each
inset's box and the margins; per-type checks for chart (e.g. pie slices
present, bars present). Add each fixture to `run-printtexttest`, and to
`ez-print-text-gui-test`'s `ALLDOCS`, `steps()` (self-contained) and
`expected_pages()`. Run the suite once at the end (`tail -3`): ALL
PASSED. One 100 dpi PNG per fixture page into `scratchpad/png/`
(`aptv-*.png`), plus a contact sheet.

## Stop once, at the end

Reply in under 35 lines: the inventory and any item not printed (and
why), files changed, bugs found and fixed, test result, PNG paths, and
the exact commands for wdc to open each fixture on screen (plain
`build/bin/ez -d <file>` from the checkout: open and look only, no
printing). Write `revival/doc/claude-history/print-phase4-aptv-trio-REPORT.md`
(under 100 lines). If you hit a real design question first, stop and
ask it.
