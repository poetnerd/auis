# Task: PDF printing polish: three horizontal-placement leftovers

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps; never print to a printer;
stop and report any permission refusal without retrying another way.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Print checks: `revival/tests/print-tests/printcheck/` (read
`core.py`'s docstring). Look at your own PNGs once. If one item turns
out large, finish the others and report it instead of pushing on.

The rule for all three: print matches what the screen draws.

## 1. The placeholder for an unprintable inset sits inline

Today an inset that cannot print (the `noprint` test inset, `fad`
where it is not printable, etc.) becomes a placeholder that takes a
whole line of its own (`src/atk/text/txtvps.c`, `wordpt->placeholder`,
around lines 1222-1242, 1505-1620). On screen the inset sits inline in
its line at its own size (`noprint` draws a 120 x 40 box). Make the
placeholder an inline box like any fixed-size inset: sized from the
view's `DesiredSize`-free answer if one exists (it has no print
interface, so use a fixed placeholder size matching the screen's for
`noprint`, and a sensible default otherwise; never call `DesiredSize`),
placed by the inline rule (beside the text if it fits, else wrapped),
its text ("A ... inset could not be printed") inside the box, shrunk
or clipped to fit. Count it as skipped exactly as now. Fixtures:
`skip.ez`, `inset-mixed.ez`, `inline-layout.ez` already hold
placeholders; add one with a placeholder mid-paragraph between words.

## 2. Text in a panel scroll view keeps the screen's margin

A scroll view in a cel or lset cell now prints its bar
(`src/atk/supportviews/scroll.c`, `scroll__PrintDevRect`), but the
text beside it prints flush against the bar, where the screen leaves a
margin (see `revival/tests/print-tests/text/cont-lset-scroll.ez` and
the note list in `revival/piano_isolated.ez`). Find where the screen's
gap comes from (the textview's own left/right margins or the scroll
view's child rectangle) and print the same gap. `scroll.c` is static
in runapp: if you change it, stop once at the end and ask wdc for the
relink, giving the exact command from the postscript root (the tests
load `scroll.do` and do not need it).

## 3. Contents dot leaders on a common grid

In the printed table of contents, each entry's dotted leader starts
right after its text, so the dots of different lines do not line up
(`txtvps.c` around line 3477; fixtures `contents*.ez`). Put the dots on
a common grid measured from the line's left edge (dot pitch fixed per
font), as troff and most typesetters do, so they align vertically
across entries; keep page numbers right-aligned.

## Tests

- Checks for each item in the matching printcheck module: placeholder
  box inline (same line as its neighbours, inside the column, text
  inside the box, skipped count unchanged); scroll text starts the
  screen's margin right of the bar; leader dots of different entries
  share x positions.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: name
  every DIFFERS with a one-line reason. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` for each new fixture and each
  DIFFERS document (prefix `hp-`).

## Stop at the end

Reply in under 20 lines: what each fix does, files changed, test
results, DIFFERS list with reasons, PNG paths, fixtures for screen
captures, whether a relink is needed (exact command), rule
deviations. Write
`revival/doc/claude-history/print-polish-horizontal-REPORT.md` (under
60 lines) and `print-polish-horizontal-session.diff` in the checkout
root (`fossil diff`).
