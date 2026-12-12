# Task: PDF printing, phase 4, timeoday and writestamp

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; never `rm` and never `sed -i` (not even on files you
created); edit files only with the file-editing tool (no scripts that
rewrite files; a fixture with significant trailing whitespace may be
written by a generator script you add to the tree, as
`gen-inset-clock-all.py` does); one plain command per Bash call; no
parallel builds; build log `/Users/wdc/src/AUIS/postscript/dependInstall.log`;
fresh output directory per test run; stop and report any permission
refusal without retrying another way; never print to a printer.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process (grep and line ranges, output through `tail`, short
replies). **Complete in coverage:** every option gets a fixture and a
check. Look at every page of every PNG yourself before reporting.

## Goal

`timeodayview` (`src/contrib/time/timeodayv.c`, data `timeoday.c`) and
its subclass `writestampview` (`writestmpv.c`, data `writestmp.c`)
print through `printdev` as they look on screen: the formatted string
(`timeoday_GetTod`, the data's `format`, strftime-style) in the inset's
own font (`myfontdesc`, set from the datastream; map to the standard 14
fonts as clock/zip/figure do), sitting on the text baseline the way the
screen places it (`timeodayview__GetOrigin`, `timeodayv.c:234`; the
print equivalent is `GetPrintOrigin`), sized as the screen's
`DesiredSize` sizes it. Today `timeodayview__Print` (troff) writes the
string as text; keep that path working.

**Time:** timeoday shows the current time: use `SOURCE_DATE_EPOCH` when
set (reuse the clock's helper in `clockv.c` or pdfdev's, don't add a
third copy if one can be shared), else now. writestamp shows the time
stored in the document when it was last written: print that stored
time, not now. Check that the timeoday print path doesn't change the
data (no `SetTime`/modified flag) as a side effect of printing.

Models: `print-phase4-clock-REPORT.md` (the most recent; same
directory, same conventions: `GetDevPrintInterface("generic")`,
`DesiredPrintSize` with no window, `PrintDevRect`, `PrintDevDoc` for a
document that is only this inset), and noprint's `GetOrigin` for
baseline placement.

Known, deferred, do not change: the text layout offers an inline inset
the whole column width and a line after an inset starts with a space
(`txtvps.c`; roadmap "After all target insets print").

## Step 1: inventory (no edits)

From the four `.c`/`.ch` pairs and the menus: every format, font and
option either class can have and how the screen draws it. Every item
needs a fixture.

## Builds

All four are `.do`s in `src/contrib/time`: `make dependInstall` there.
If a `.ch` changes, make the stale `.o`/`.eh`/`.ih` rebuild (`make
clean` there) and rebuild. If anything static in `runapp` would need to
change, stop and ask.

## Tests

- Fixtures in `revival/tests/print-tests/text/`: timeoday inline in a
  paragraph (`inset-timeoday.ez`), writestamp inline
  (`inset-writestamp.ez`), each format/font variant from the inventory,
  one in a table cell, and a timeoday-only document. Model the
  datastream on `build/help/timeday.help` and `build/help/wrtstmp.help`.
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, 0 skipped,
  the expected formatted strings (computed from `SOURCE_DATE_EPOCH` with
  TZ=UTC for timeoday, from the stored time for writestamp) in the
  expected font and size, on the baseline of the surrounding text, ink
  inside the inset's box; bytes identical on a second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED) then `--compare` in fresh dirs.
  Goldens are current as of the last commit: expect NEW for your
  fixtures and DIFFERS for documents holding these insets
  (`timeday.pdf`, `wrtstmp.pdf`, `layout.pdf`, others if any): name each
  and why. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`tod-*.png`).

## Stop once, at the end

Reply in under 25 lines: inventory, files changed, what prints, test
results, golden diffs, PNG paths, rule deviations if any, and what wdc
must run (the `ez-print-text-gui-test run <fixtures>` command to compare
on screen). Draft `revival.md`/`porting-changelog.md` entries for any
genuine old bug. Write
`revival/doc/claude-history/print-phase4-timeoday-REPORT.md` (under 80
lines). If you hit a real design question first, stop and ask it.
