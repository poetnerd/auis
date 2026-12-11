# Task: PDF printing, phase 4, containers II: layout, box (and filler)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`, read it, including the
relink recipe and the GUI deny-rule note): no fossil commits; no
`fossil revert`; never `rm`, never `sed -i`; edit files only with the
file-editing tool (fixtures with significant trailing whitespace may be
written by a generator script you add to the tree); ONE plain command
per Bash call (no `;`, `&&`, `|`, loops or command substitution; to trim
output, redirect to a scratchpad file and read it with the Read tool);
always `cd` into the postscript checkout in absolute paths (an earlier
session built in trunk by mistake); no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; stop and report any permission refusal without
retrying another way; never launch GUI apps; never print to a printer.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process; **complete in coverage**: every arrangement each
view supports gets a fixture and a check. Look at every page of every
PNG yourself.

## Goal

These views (all in `src/atk/layout/`) print as they appear on screen,
printing their children through `printdev`, each child in the rectangle
the view gives it on screen (design doc section 7.2: "layoutview,
boxview: child placement through `PrintDevRect`"):

- **`layoutview`** (`layoutv.c`, data `layout.c`): a free-form
  arrangement of child insets at recorded positions and sizes. Print
  each child in its recorded rectangle; find what the screen does with
  overlapping children (drawing order), children outside the view's
  bounds, and any decoration it draws in its normal (non-authoring)
  mode. Print what the user sees, not the authoring handles.
- **`boxview`** (`boxview.c`, data `box.c`): a box drawn around one
  child. Print the frame as the screen draws it and the child inside.
- **`fillerview`** (`fillerv.c`): find what it shows (a placeholder
  that offers a list of insets?) and print what the screen shows, or
  decide with evidence that it is screen-only and print the standard
  placeholder. Say which.

Children are printed through the existing protocol: the child's
`GetDevPrintInterface("generic")`, `DesiredPrintSize`, `PrintDevRect`
in a rectangle you translate/clip to. Follow the containers I pattern
(`src/atk/adew/lsetv.c`, `celv.c`, and the shared helpers in
`src/atk/adew/adewprt.h`; reuse them, moving them somewhere common only
if a `layout` build can't reach them; say what you did) and
`table/print.c` for counting unprintable children; an unprintable
child gets the standard labelled placeholder and is counted, and
"printinsetsskipped" propagates as txtvps does. Each view gets
`GetDevPrintInterface`, `DesiredPrintSize` (no window: never call
`DesiredSize`), `PrintDevRect`, and `PrintDevDoc` for a document that
is only that view. Scale down to fit, never up (the project-wide rule
for now).

Known, deferred, do not change: inline insets get the whole column
width, and a line after an inset starts with a space (`txtvps.c`;
roadmap "After all target insets print").

## Step 1: inventory (no edits)

From the sources (layout, layoutv, box, boxview, filler, fillerv, their
`.doc`/`.help` files): every option and arrangement, what the screen
code draws itself, and which real documents use them (search
`build/help`, `build/lib/examples`, `revival/`, `src/` for
`\begindata{layout` and `\begindata{box`). Every item needs a fixture.

## Builds

Check with `nm -g build/bin/runapp` (run from
`/Users/wdc/src/AUIS/postscript`, relative path only) whether any of
these classes are static (expected: none). `make dependInstall` in
`src/atk/layout`; if a `.ch` changes, `make clean` there first and
rebuild subclasses/includers (find them).

## Tests

- Fixtures in `revival/tests/print-tests/text/`, named `cont-layout-*`,
  `cont-box-*`, `cont-filler-*`: inline and whole-document cases;
  layout with several children of mixed kinds (text, raster, table, an
  unprintable `noprint`), overlapping children, a child partly outside
  the bounds, nested (layout in a box, box in a layout, box in an lset
  cell); box around each printable kind.
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, skipped
  counts exactly the `noprint` children, each child's ink inside its
  own rectangle (computed independently from the datastream values),
  text of every child present once, bytes identical on a second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED), then `--compare` in a fresh dir.
  Expect NEW for your fixtures and DIFFERS only for documents holding
  these views: name each and why. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`cont-layout-*.png` etc.).

## Screen comparison

Do not launch ez. The orchestrator captures the screen renders itself
(520 px wide window) after you stop, and compares them with your PNGs.
To make that quick, keep each fixture to one screenful (under about
1250 px tall on screen) where you can.

## Stop once, at the end

Reply in under 30 lines: inventory, files changed, what prints and what
doesn't, test results, golden diffs, PNG paths, the fixture list for
the screen captures, rule deviations, and the
`ez-print-text-gui-test run <fixtures>` / `check` commands for the PDF
check. Draft `revival.md`/`porting-changelog.md` entries for any
genuine old bug, marking hunks portable to trunk. Write
`revival/doc/claude-history/print-phase4-containers2-REPORT.md` (under
90 lines). If you hit a real design question first, stop and ask it.
