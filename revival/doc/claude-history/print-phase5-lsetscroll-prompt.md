# Task: PDF printing, phase 5, session E: wide HTML tables (lsetscrollview)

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
first: it added the HTML render-then-print test mode
(`htmlatktest.test print`) and found this gap.

## The gap

The HTML renderer wraps a table with a real pixel width that does not
fit in a self-contained horizontally scrollable inset:
`lsetscrollview` / `lsetscrollcontent`
(`src/atkams/messages/lib/lsetscrlv.c`, `lsetscrlc.c`; see
`revival/doc/roadmap.md`, HTML mail section, for why it exists). It
has no print support, so `html-s02`, `html-s10` and `html-s12` print
"A lset inset could not be printed" in its place, and `s02` prints
almost nothing.

## The rule (from decisions already made)

- Print shows document state, not window state (design doc, decision
  6): no horizontal scroll position, no scrollbar. The screen shows
  the scroller's border and bar only because the table does not fit
  the window; on paper the table is scaled to fit instead.
- An inset wider than the column is scaled down whole to the column
  width, as every other wide inset is (lset, layout, figure).

So: `lsetscrollview` gets the printdev view protocol
(`GetDevPrintInterface("generic")`, `DesiredPrintSize`,
`PrintDevRect`, `PrintDevDoc` if it can be a whole document) and
prints its content lset at the table's natural (pixel) width, scaled
down to the offered width when wider, with no border or bar. A table
that fits prints at its own width, unscaled. Delegate to the content
lset's own print code (`lsetv.c`) rather than redrawing it. Never call
`DesiredSize`. Check whether `lsetscrollview` is static in runapp
(`nm -g build/bin/runapp`, relative path from the checkout root); if a
relink is needed, stop once at the end and ask wdc with the exact
command.

## Tests

- `s02`, `s10`, `s12` print with 0 skipped; their table text present;
  all ink inside the column (scaled); bytes identical on a second run.
- A new synthetic fixture in `revival/tests/html-synth/` (via its
  `make-fixtures`): one wide pixel-width table (e.g. 900 px) and one
  narrower pixel-width table that fits, so both paths are covered;
  checks for the scale (wide one scaled to the column, narrow one not).
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: DIFFERS
  only for `html-s02`, `html-s10`, `html-s12` (name each change), NEW
  for the new fixture. Do not `--bless`.
- 100 dpi PNGs of each changed or new document into `scratchpad/png/`
  (prefix `p5e-`).

## Stop at the end

Reply in under 15 lines: how it prints, scale rule, files changed,
test results, DIFFERS list, PNG paths, fixtures for screen captures in
`htmlprv`, relink needed or not, rule deviations. Write
`revival/doc/claude-history/print-phase5-lsetscroll-REPORT.md` (under
50 lines) and `print-phase5-lsetscroll-session.diff` in the checkout
root.
