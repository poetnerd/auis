# Task: PDF printing, phase 4, calc (and the aptv print layer)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm -rf`; no `rm` on test output or on a
shell-variable path (fresh output directory per run, e.g.
`.../scratchpad/ptt-calc1`, `-calc2`); one action per Bash call; file
edits through the file-editing tool, not sed or scripts across files;
stop and report any permission refusal without retrying another way;
never print to a printer. Build log:
`/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process (grep and line ranges, output through `tail`, short
replies). **Complete in coverage:** every feature calc has must be
exercised by a fixture and checked, and compared against the screen by
wdc.

## Goal

`calcv` (`src/contrib/calc/`) prints through `printdev`. calc is a
subclass of `aptv` (`src/atk/apt/apt/aptv.ch`), whose print stream
(`OpenPrintStream`, `PrintBox`, `PrintRoundBox`, `PrintFilledRoundBox`,
`PrintLine`, `PrintCircle`, `PrintSlice`, `PrintMoveTo`, ...,
`aptv.ch:159-` ) is shared by the aptv family (tree, org, chart, calc).
Design section 7.1 (`revival/doc/pdf-printing-design.md:275`): rewrite
the aptv print stream onto `printdev` once, so all four follow.

Approach, modelled on zip (`src/contrib/zip/lib/zipvr00.c` dev mode,
`zipv.c` view methods; see
`revival/doc/claude-history/print-phase4-zip-REPORT.md`): give the aptv
print stream a printdev mode (when a `struct printdev *` is set, each
`Print*` primitive draws through printdev instead of writing PostScript
text), keep the troff path working, and give `calcv` the view methods
`GetDevPrintInterface("generic")`, `DesiredPrintSize` (no window: never
call `DesiredSize`) and `PrintDevRect`, plus `PrintDevDoc` for a
document that is only a calculator. Text through `printfont` and the
standard 14 fonts (map calc's font names, e.g. `AndySans22b`, `Andy20i`,
the way the figure and zip code do). Scale down to fit, never up.

Only calc is in scope for printing now, but build the aptv layer so
tree, org and chart can use it next without rework. Don't port their
views yet; say what each would still need.

## Step 1: inventory (no edits)

From `calc.c`, `calcv.c`, `calc.ch`, `calcv.ch` and aptv: list everything
a calc can show (display/value, buttons/keypad, title and legend text and
their fonts, borders, shading, any state like a pending operation or an
error) and every aptv primitive calc's drawing uses. Write the list in
the report; every item needs a fixture.

## Builds

`calc.do`/`calcv.do` are in `src/contrib/calc`. Check where aptv is
linked (`src/atk/apt/apt/Imakefile`, `nm` on `build/dlib/atk/*.do` and
`libapt` if any). If aptv is only in dynamic `.do`s, rebuild those
directories. If a `.ch` gains methods or data fields, find every
includer and subclass (tree, org, chart, suite, calc and others under
`src/atk/apt`, `src/atk/org`, `src/atk/chart`, `src/contrib/calc`),
delete stale `.o`/`.eh`/`.ih`, and rebuild them all. If anything
statically linked into `runapp` would need to change, stop and ask.

## Tests

- calc is now the "can't print" inset in `skip.ez`, `inset-mixed.ez`,
  `inset-table-cells.ez`, `inset-zip-more.ez`, `inset-fig-all.ez` /
  `gen-inset-fig-all.py`, `inset-table-all.ez` / `gen-inset-table-all.py`.
  Replace it there with an inset that won't print for a long while
  (`fad` is a reasonable choice; say what you picked and why), update the
  generators and regenerate, and update the matching checks in
  `check-text.py` and `check-cover.py`. Update the `skip` step text in
  `ez-print-text-gui-test`'s `steps()` to name the new inset.
- New fixtures covering every item of the inventory: a calc inline in a
  paragraph (`inset-calc.ez`), and a calc document on its own
  (`calc-doc.ez`), plus whatever variants the inventory needs (fonts,
  values, states). Checks: valid PDF/PS, 0 skipped, the expected text and
  value strings present, ink inside the calc's box and the margins.
- Add the new fixtures to `ez-print-text-gui-test`'s `ALLDOCS`, `steps()`
  (self-contained entries) and `expected_pages()`.
- Run `run-printtexttest` once at the end (`tail -3`): ALL PASSED. One
  100 dpi PNG per new fixture into `scratchpad/png/` (`calc-*.png`).

## Stop once, at the end

Reply in under 30 lines: the inventory, files changed, what is drawn and
what is not, the replacement "can't print" inset, what tree/org/chart
still need, test result, PNG paths, and anything wdc must run (with the
exact commands to open each new fixture on screen for comparison).
Write `revival/doc/claude-history/print-phase4-calc-REPORT.md` (under 80
lines). If you hit a real design question first, stop and ask it.
