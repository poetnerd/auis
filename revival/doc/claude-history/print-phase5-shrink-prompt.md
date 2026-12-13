# Task: PDF printing, phase 5, session F: lset shrinkwidth and toporigin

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
ranges. Read `revival/doc/claude-history/print-phase5-corners-REPORT.md`
and `print-phase5-lsetscroll-REPORT.md` first (the HTML
render-then-print mode `htmlatktest.test print`, the html-synth
fixtures, `printcheck/htmlprint.py`).

## The two options (set in memory by `htmlatk.c`, `src/atk/adew/lset.ch`)

- **shrinkwidth** (`lset.ch:215`): a shrink-to-fit leaf (e.g. an HTML
  button or an inline-block) whose content width is the child's
  natural width. The screen uses `ContentWidth()` (`lsetv.c:223`) for
  aligned leaves (`lsetv.c:263`, `780`); the print path (`LeafHeight`,
  `DrawNode`, around `lsetv.c:1384-1572`) reads the stored
  `contentwidth` instead, so shrink-to-fit cells print at the
  renderer's estimate. Make print use the same width the screen does,
  computed without a window (the child's `DesiredPrintSize` where the
  screen asks `DesiredSize`; never call `DesiredSize`).
- **toporigin** (`lset.ch:201`, `lsetv.c:715` `GetOrigin`): an inline
  lset whose top sits near the text baseline instead of hanging below
  it. Find how the print side asks an inset for its origin
  (`GetPrintOrigin` in the view protocol, txtvps.c's inline placement)
  and give lsetview the same answer the screen's `GetOrigin` gives.

Rule as always: print matches what the screen draws (compare with the
screen code; the orchestrator takes `htmlprv` captures afterwards).

## Tests

- A new synthetic fixture in `revival/tests/html-synth/` via
  `make-fixtures`: shrink-to-fit buttons/inline-blocks of different
  label lengths, left/centre/right aligned, and an inline element
  using toporigin in a line of text (find which HTML produces each by
  reading `htmlatk.c`).
- Checks in `printcheck/htmlprint.py`: each shrink cell's background
  hugs its label (width = label width plus padding, within a point or
  two) and sits where its alignment puts it; the toporigin element's
  top is at the screen's offset from the baseline; text inside cells.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: name
  every DIFFERS with a reason (some html-synth documents with buttons
  may change); NEW for the fixture. Do not `--bless`.
- 100 dpi PNGs of the new fixture and each DIFFERS document into
  `scratchpad/png/` (prefix `p5f-`).
- If anything static in runapp changes, stop at the end and ask wdc
  for the relink with the exact command from the postscript root.

## Stop at the end

Reply in under 15 lines: what each option now does in print, files
changed, test results, DIFFERS list with reasons, PNG paths, fixtures
for `htmlprv` captures, relink needed or not, rule deviations. Write
`revival/doc/claude-history/print-phase5-shrink-REPORT.md` (under 50
lines) and `print-phase5-shrink-session.diff` in the checkout root.
