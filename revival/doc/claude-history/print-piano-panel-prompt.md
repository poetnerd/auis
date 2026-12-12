# Task: PDF printing: the piano panel is laid out above the page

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
`core.py`'s docstring; extend `containers.py` or `value.py`). Look at
your own PNGs once.

## The bug

`revival/piano_isolated.ez`: on screen, a piano keyboard with a control
panel (stacked lsets of value views) below it. In print, only the
keyboard shows, plus three vertical lines; the panel is drawn above the
top of the inset's box, off the page. The old golden had the same
layout, so it predates the value family: it is in the lset print
layout, not in the value views.

## Where to look

`src/atk/adew/lsetv.c`, the print code from about line 1340 on:
`NodeHeight` (stacked height: sum, or the percentage rule),
`PrintNatW`, `DrawNode` (stacked split: `SplitSizes(ls, H, ...)`, the
`autoheight` branch, `y1 = c0 + seam`), `DrawSub` (translates to
`H - y - h`, so any `y + h > H` lands above the box), and
`lsetview__DesiredPrintSize`/`PrintDevRect` (scaling when `nat > logw`).
Likely suspects: the height the panel asks for differs from the height
`DrawNode` hands it (e.g. a fixed split `lsetview_MakeVertFixed` whose
fixed part is larger than `H`, or `SplitSizes` reading `pct` the other
way round from the screen), or the screen's own layout code
(`lsetview__DesiredSize`, `FullUpdate`'s split) treats one of these
lset types differently. Compare with the screen code; print must match
what the screen draws. Dump the tree (types, pct, sizes) with a
temporary trace if that is cheaper than reading; remove it after.

## Tests

- A small fixture `cont-lset-stack-*.ez` (or similar) that reproduces
  the fault with the smallest lset tree, plus `piano_isolated` itself.
- A check: every leaf's ink inside the inset's box and on the page; the
  panel's value text (labels) present.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: NEW for
  yours, DIFFERS only for documents with stacked lsets; name each and
  say why it changed. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (your fixture, `piano_isolated`,
  and each DIFFERS document).
- If a relink is needed (lsetv is in a dynamic .do, so probably not),
  stop once and ask wdc with the exact command from the postscript root.

## Stop at the end

Reply in under 20 lines: the cause, the fix, files changed, test
results, golden diffs, PNG paths, the fixture list for screen captures,
rule deviations. Write
`revival/doc/claude-history/print-piano-panel-REPORT.md` (under 60
lines).
