# Task: PDF printing, phase 4, containers I: lset, cel, page, ness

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
container supports gets a fixture and a check. Look at every page of
every PNG yourself.

## Goal

These views print as they appear on screen by printing their children
through `printdev`, each child in the rectangle the container gives it
on screen (the design doc, section 7.2: "child placement through
`PrintDevRect`"; "lset should place both halves side by side, which
troff never did"):

- **`lsetview`** (`src/atk/adew/lsetv.c`, a subclass of `lpair`): a
  split into two children, side by side or stacked, at the split
  position the data gives (fixed or percentage), recursively (lsets of
  lsets). **lset matters beyond ADEW:** the HTML mail renderer builds
  its tables out of nested lsets (`src/atkams/messages/lib/htmlatk.c`),
  so phase 5 (mail) depends on this; cover nesting, borders/seams (see
  the `lpair_NOSEAM` / matte `noborder` work in `porting-changelog.md`),
  background colors if lset has them, and children of every kind that
  already prints (text, raster, table, zip, ...).
- **`celview`** (`adew/celv.c`): an ADEW cell holding one child inset;
  print the child in the cell's rectangle (and any cell decoration the
  screen draws).
- **`pagev`** (`adew/pagev.c`): a stack of pages showing one at a
  time; print the page the screen shows (the current one), and say what
  troff `Print` does.
- **`nessview`** (`src/atk/ness/objects/nessv.c`, a `scroll` subclass
  showing a ness script's text): print it as the text it shows (scroll
  already delegates; find why it is counted as not printed in
  `xmas.d`).

Children are printed through the existing protocol: the child's
`GetDevPrintInterface("generic")`, `DesiredPrintSize`, `PrintDevRect`
in a rectangle you translate/clip to (see how `table/print.c` prints
cell children and counts unprintable ones, and how txtvps propagates
"printinsetsskipped"); an unprintable child gets the standard labelled
placeholder and is counted. Each container gets
`GetDevPrintInterface`, `DesiredPrintSize` (no window: never call
`DesiredSize`), `PrintDevRect`, and `PrintDevDoc` for a document that is
only that container (text-like documents whose top view is an lset:
`render_test.ez`, `piano_isolated.ez`). Scale down to fit, never up
(the project-wide rule for now).

**lpair is static** (`src/atk/supportviews`, linked into `runapp`):
implement in `lsetview` and the other `.do` classes. If printing really
needs a method on `lpair` itself, stop and ask first: a `lpair.ch`
change means rebuilding every subclass (stale `.eh`/`.ih` hazard, see
the playbook) and a relink by wdc.

Known, deferred, do not change: inline insets get the whole column
width, and a line after an inset starts with a space (`txtvps.c`;
roadmap "After all target insets print").

## Step 1: inventory (no edits)

From the sources (lsetv, lpair, celv, pagev, nessv, and how htmlatk
uses lset): every arrangement and option each container has, what its
screen code draws itself (borders, seams, backgrounds, titles), and
which real documents use each (`revival/render_test.ez`,
`revival/piano_isolated.ez`, `happybday.d`/`xmas.d` (find them),
`build/help` files). Every item needs a fixture.

## Builds

Check with `nm -g build/bin/runapp` (run from
`/Users/wdc/src/AUIS/postscript`, relative path only) which of these
are static. `make dependInstall` in each changed `.do` directory; if a
`.ch` changes, `make clean` there first and rebuild subclasses/includers
(find them; for lsetv that includes htmlatk's users if any include
lsetv.ih).

## Tests

- Fixtures in `revival/tests/print-tests/text/`: inline and whole-
  document cases for each container; lset side by side, stacked, fixed
  and percentage splits, nested three deep, with seams/borders on and
  off, with mixed children (text, raster, table, an unprintable
  `noprint`); a cel holding each printable kind; a page stack on a
  non-first page if the data records it; a ness script.
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, skipped
  counts exactly the `noprint` children, each child's ink inside its
  own rectangle (computed independently from the datastream's split
  values), text of every child present once, bytes identical on a
  second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED), then `--compare` in a fresh dir.
  Expect NEW for your fixtures and DIFFERS for documents holding these
  containers (`render_test.pdf`, `piano_isolated.pdf`, `happybday.pdf`,
  `xmas.pdf`, `README.pdf`?, others): name each and why. Do not
  `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`cont-*.png`).

## Stop once, at the end

Reply in under 30 lines: inventory, files changed, what prints and what
doesn't, test results, golden diffs, PNG paths, rule deviations, and
what wdc must run: for the screen comparison, one
`build/bin/ez <fixture>` line per document (normal HOME; he does
File > Preview in the open window, never File > Print), then the
`ez-print-text-gui-test run <fixtures>` / `check` commands for the PDF
check. Draft `revival.md`/`porting-changelog.md` entries for any
genuine old bug, marking hunks portable to trunk. Write
`revival/doc/claude-history/print-phase4-containers1-REPORT.md` (under
90 lines). If you hit a real design question first, stop and ask it.
