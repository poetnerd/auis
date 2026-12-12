# Task: PDF printing, phase 4, table inset (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Follow `revival/doc/sonnet-playbook.md`'s hard rules: no fossil commits,
no `rm -rf`, no `rm` on a shell-variable path, one action per Bash call,
stop and report any permission refusal without retrying another way,
never send anything to a printer. Build logs go to
`/Users/wdc/src/AUIS/postscript/dependInstall.log`.

**Be frugal with tokens.** Read only what you need, with `grep` and
line ranges, not whole files. Pipe build and test output through
`tail`/`grep`. Don't write long reports.

## Goal

`spread` (the table view, `src/atk/table/spread.ch`, `spread.c`,
`print.c`) prints through `printdev`, so a table inset in text prints
instead of a placeholder box. Design section 7.1
(`revival/doc/pdf-printing-design.md`, the `spread (table)` row): 8.0's
`/Users/wdc/src/AUIS/andrew-8.0/atk/table/psprint.C` (502 lines,
read-only) is the model; 6.3.1 has the internals it uses (`writingFont`,
`grayPix` in `spread.c`).

Model the view methods on `imagev`'s, done last session
(`src/atk/image/imagev.c`, grep for `PrintDevRect`):
`GetDevPrintInterface("generic")`, `DesiredPrintSize` (no window: never
call `DesiredSize`; measure with `printfont` AFM widths, see
`src/atk/printdev/printfont.ch`), `GetPrintOrigin` if needed,
`PrintDevRect`. Draw cell text, numbers formatted as on screen, cell
borders/rules and grey shading as 8.0 does. Cells holding embedded insets:
if the cell's view answers "generic", print it in its cell like
`txtvps.c` does; otherwise draw a small placeholder box in the cell and
count it the way `txtvps.c` counts skipped insets (grep `printinsetsskipped`).
A table wider than the space offered: scale down to fit, never clip.

`spread.do`/`table.do` are dynamic (`src/atk/table/Imakefile`). After an
`overrides:`-only `.ch` edit, delete the stale `.o`/`.eh`/`.ih` and
`make dependInstall` in `src/atk/table`. If you'd need to change anything
statically linked (text, print, printdev, view), stop and ask first.

## Tests (minimal)

- One fixture, `revival/tests/print-tests/text/inset-table.ez`: a short
  paragraph with one small table (text cells, numbers, a formula, a
  rule); copy table data from an existing document in the tree if one
  fits. Add it to `run-printtexttest` and give `check-text.py` only:
  valid PDF/PS, 0 skipped insets, the cell strings present, the table
  inside the margins.
- Run `run-printtexttest` once at the end, output through `tail -3`; it
  must say ALL PASSED. If anything else fails, report it.
- Render one PNG of the fixture at 100 dpi into
  `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/inset-table-1.png`.
- Don't touch the GUI script.

## Stop once, at the end

Then reply in under 25 lines: files changed, what is drawn and what is
not, test result, PNG path, anything wdc must run, open questions. Write
a short `revival/doc/claude-history/print-phase4-table-REPORT.md` (under
60 lines) with the same content. If you hit a real design question
before finishing, stop and ask it instead.
