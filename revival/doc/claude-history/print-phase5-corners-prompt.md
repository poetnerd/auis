# Task: PDF printing, phase 5, session D: HTML mail print mode; lset rounded corners and borders

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps (no `htmlprv`, no
`messages`); never print to a printer; stop and report any permission
refusal without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Print checks: `revival/tests/print-tests/printcheck/` (read
`core.py`'s docstring). Look at your own PNGs once.

## Background

The HTML mail renderer (`src/atkams/messages/lib/htmlatk.c`) builds
lsets and sets options that exist only in memory (`src/atk/adew/lset.ch`
around line 200: `radius`, `borderwidth`, `bordercolor`, and also
`shrinkwidth`, `toporigin`). The screen draws rounded corners and the
border line (find where in `lsetv.c`); the lset print code
(`lsetv.c` from about line 1340: `DrawNode`, the leaf background;
`AdewPrintChild` in `adewprt.h`) pads for the border width but draws
no border and square corners. wdc's decision: rounded corners and
borders print for real.

## 1. A render-then-print test mode

Because the options are never written to a file, a test must render
HTML through `htmlatk.c` into a text in memory and print that, with no
write/read round trip. Add a mode to the print test driver
(`src/atk/printdev/printtexttest.c`, e.g. `-html <out> files...`) or
to `htmlatktest`, whichever needs less linking; look at how `htmlprv.c`
calls htmlatk to build its document. No images needed. Fixtures: the
synthetic `revival/tests/html-synth/*.html` (safe; never real mail);
add a small new one exercising radius and border (several radii,
border widths and colours, a rounded cell with a background, a
border with no radius, a radius with no border, nested). Wire the mode
into `run-printtexttest`.

## 2. Corners and borders in print

In `lsetv.c`'s print path, for a leaf (and a split, if the screen
draws it there) with `radius` and/or `borderwidth`: fill the
background inside a rounded rectangle (four `CurveTo` quarter-circle
approximations, kappa 0.5523) instead of a square; stroke or fill the
border along the same rounded edge in `bordercolor` at `borderwidth`,
placed exactly as the screen places it (inside the cell, centred on
the edge, or outside: match the screen code); clip the child to the
rounded inside if the screen does. Square cells with neither option
must print byte-identically to today.

## Tests

- Checks in a printcheck module: for the new fixture, border ink in
  the border colour along each bordered cell's edges, corner curves
  present (path `c` operators) where radius > 0 and absent where 0,
  background inside the rounded shape (no background ink in the
  corner cut-outs), text inside its cell; every html-synth fixture
  prints valid output; bytes identical on a second run.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: NEW for
  the html-synth documents; DIFFERS for nothing (name any with a
  reason). Do not `--bless`.
- 100 dpi PNGs of the new fixture and three representative html-synth
  documents into `scratchpad/png/` (prefix `p5d-`).
- If anything static in runapp changes, stop at the end and ask wdc
  for the relink with the exact command from the postscript root.

## Stop at the end

Reply in under 20 lines: the test mode, how corners and borders are
drawn and where they sit relative to the screen, files changed, test
results, NEW/DIFFERS, PNG paths, the fixture list for screen captures
in `htmlprv` (which the orchestrator will take), relink needed or not,
rule deviations. Write
`revival/doc/claude-history/print-phase5-corners-REPORT.md` (under 60
lines) and `print-phase5-corners-session.diff` in the checkout root.
