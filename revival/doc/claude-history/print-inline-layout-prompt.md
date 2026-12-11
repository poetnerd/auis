# Task: PDF printing: inline inset layout in txtvps.c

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

**Cost matters (wdc has a usage budget).** `txtvps.c` is ~3900 lines:
find the inset paths with `grep -n` (`MeasureView`, `INSET_VIEW`,
`wordflag`, `askw`, `desheight`) and read those ranges only. For the
screen's behaviour read only the inset-placement part of
`src/atk/text/drawtxtv.c` / `textv.c`. Print checks live in
`revival/tests/print-tests/printcheck/` (read `core.py`'s docstring and
the one module you extend). Look at PNGs only for pages whose goldens
change, sampling: at most ~15 page images in all.

## The two deferred faults (roadmap "After all target insets print")

1. **Width offered.** The print layout offers an inline inset the whole
   column width (`MeasureView`), where the screen offers the rest of the
   line. So a flexible-width inset (clock, text inset, sbutton row, a
   box after a caption) drops below its caption in print instead of
   sitting beside it, or is laid out wider than the screen lays it out.
   Make print do what the screen does: offer the inset the space left on
   the current line; if its desired width does not fit there, the screen
   moves it to the next line (offering the full width): find out exactly
   what drawtxtv/textview does (does it retry with the full width on a
   new line? does it ask DesiredSize twice?) and copy that rule.
2. **Leading space.** A line that starts right after an inset begins
   with a space (the space that followed the inset). The screen does not
   show it there; print should not either. Find out exactly how the
   screen treats that space (dropped at a line start, or never emitted
   after an inset) and match it.

Do not change anything else in the layout. Scale-down-only stays.

## Tests

- A fixture `inline-layout.ez` (generator if convenient) with each case:
  a fixed-size inset that fits after a caption; one that does not fit
  and must wrap; a flexible text inset after a caption; a clock and an
  sbutton row after captions; an inset at the very start and very end
  of a line; an inset followed by a space and more text at a line
  break; two insets side by side. Checks in a new
  `printcheck/inline.py`: each inset's x/y relative to its caption
  (same baseline band when it fits, next line when it doesn't), no line
  begins with a space, text order preserved.
- `run-printtexttest` ALL PASSED, then `--compare` in a fresh dir.
  Many goldens will DIFFER: list them grouped by cause (width offered /
  leading space / both), with page counts before and after where they
  change. Look at a sample of each group. Any DIFFERS that neither fault
  explains is a bug: find it before stopping. Do not `--bless`.
- Existing checks that encoded the old behaviour (an inset below its
  caption) may need their expectations changed: change only those,
  name each one in the report and why.

## Stop at the end

Reply in under 25 lines: what the screen does (with file:line), what
you changed (file:line), the DIFFERS groups and counts, any check
expectations you changed, PNG paths of the samples, the fixture list for
screen captures (keep it short: the new fixture plus 3-4 changed ones
that show each fault), rule deviations. Write
`revival/doc/claude-history/print-inline-layout-REPORT.md` (under 70
lines). If you hit a real design question, stop and ask it.
