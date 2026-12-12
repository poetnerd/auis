# Task: PDF printing, phase 4, clock (analog face)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm -rf`; no `rm` on test output or on a
shell-variable path (fresh output directory per run, e.g.
`.../scratchpad/ptt-clock1`, `-clock2`); one plain command per Bash
call; no parallel builds; file edits through the file-editing tool; stop
and report any permission refusal without retrying another way; never
print to a printer. Build log:
`/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process (grep and line ranges, output through `tail`, short
replies). **Complete in coverage:** every clock option gets a fixture
and a check.

## Goal (wdc's decision)

`clockview` (`src/contrib/time/clockv.c`, data `clock.c`/`clock.ch`)
prints its **analog face as on screen** through `printdev`: border
(circle or square, `border` width), major/minor ticks, labels (font
family/face/size from the data; map to the standard 14 fonts the way
figure/zip/aptv do), and hour, minute and second hands with their
lengths and widths (including negative lengths, the tail), showing the
time of printing. Today `clockview__Print` (troff) prints only `ctime`
text; keep that path working.

**Time:** use `SOURCE_DATE_EPOCH` when set (the golden tests set
`SOURCE_DATE_EPOCH=1700000000`) so PDFs are byte-reproducible; otherwise
the current time. Check how pdfdev already reads it and reuse that. If
the clock has a timezone/epoch offset in its data (`epoch`,
`timestamp`), honour it the way the screen does.

Factor the geometry so screen and print share it (the screen draws with
`graphic` XOR; print draws plain strokes), e.g. a function that computes
the points of `PlotPoints`/`PlotLabels` and a drawing callback, or a
small duplicated print path if factoring is riskier; say which and why.

View methods as for other insets (see `print-phase4-calc-REPORT.md`,
`print-phase4-zip-REPORT.md`): `GetDevPrintInterface("generic")`,
`DesiredPrintSize` (no window: never call `DesiredSize`), `PrintDevRect`,
and `PrintDevDoc` for a document that is only a clock (72 pt margins,
as eq). Scale down to fit, never up.

## Step 1: inventory (no edits)

From `clock.c`, `clock.ch`, `clockv.c` and the menus (`MenuSetShape`,
`MenuSetLabels`, `MenuSetTicks`, `MenuSetSeconds`): every option a clock
can have and how it draws. Put the list in the report; every item needs
a fixture.

## Builds

`clock.do`/`clockv.do` are in `src/contrib/time` (dynamic): `make
dependInstall` there. If a `.ch` gains methods or fields, make the stale
`.o`/`.eh`/`.ih` rebuild (`make clean` there) and rebuild includers. If
anything static in `runapp` would need to change, stop and ask.
`printtexttest` (`src/atk/printdev`) gains a mode only if needed.

## Tests

- Fixtures in `revival/tests/print-tests/text/`: a clock inline in a
  paragraph (`inset-clock.ez`, copy `revival/testing.ez:34-47`), a clock
  document on its own (`clock-doc.ez`), and variants covering the
  inventory (square border, no border, no seconds hand, no labels, four
  vs twelve labels, tick variants, a different font, long and negative
  hand lengths).
- Checks in `check-text.py`/`check-cover.py`: valid PDF, 0 skipped,
  label strings present, ink inside the clock's box and the margins, and
  the same PDF bytes on two runs with `SOURCE_DATE_EPOCH` set.
- Add the fixtures to `ez-print-text-gui-test`'s `ALLDOCS`, `steps()`
  (self-contained entries) and `expected_pages()`.
- Run `run-printtexttest` once (`tail -3`): ALL PASSED. Then
  `run-printtexttest --compare <fresh dir>`; report any golden that
  changes and why; do not `--bless` (wdc decides; give the command).
- One 100 dpi PNG per new fixture into `scratchpad/png/` (`clock-*.png`).

## Stop once, at the end

Reply in under 30 lines: the inventory, files changed, what is drawn and
what is not, test results, golden diffs, PNG paths, and what wdc must
run (exact commands to open each new fixture on screen, using the
scratch-HOME form, for comparison). Draft `revival.md`/
`porting-changelog.md` entries for any genuine old bug found. Write
`revival/doc/claude-history/print-phase4-clock-REPORT.md` (under 80
lines). If you hit a real design question first, stop and ask it.
