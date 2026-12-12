# Task: PDF printing, coverage pass for figure and table

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`rm -rf`; no `rm` on test output (fresh directory per run, e.g.
`.../scratchpad/ptt-cov1`, `-cov2`); one action per Bash call; file edits
through the file-editing tool, not sed; stop and report any permission
refusal without retrying another way; never print to a printer. Build
log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Process stays lean (grep and line ranges, output through `tail`, short
replies). **Coverage does not:** wdc wants full functionality. Every
feature the inset has must be exercised by a fixture and checked.

Background: `revival/doc/claude-history/print-phase4-fig-REPORT.md`,
`print-phase4-table-REPORT.md` (with its Follow-ups section). The print
code: `src/atk/figure/` (`figv.c` `PrintDevRect`, each `figo*.c`
`PrintDevObject`, `figpdev.h`) and `src/atk/table/print.c`.

## Step 1: inventory (no edits)

From the sources, list every feature each inset can hold:
- **Figure:** every figobj class and its variants (open/closed polyline,
  polygon, spline open/closed, rect, rounded rect with corner sizes,
  ellipse, text with each alignment/font family/style/size, group
  nesting, inset objects), every attribute in `figattr.ch` (shade incl.
  clear, colour, line width incl. 0, rrect corner, font size/style/
  family, text position), a figure inside a figure, an inset that prints
  and one that can't inside a figure, and a figure larger than the page
  width (scaled).
- **Table:** every cell kind and number format the screen supports
  (`spread.c`/`table.ch`: text, value, formula, each format: general,
  fixed, exponential, percent, currency, date, bar charts; precision),
  justification characters, joined cells (rows and columns), rule
  styles (thick/thin/none, each edge), long text in a narrow cell,
  error cells, column widths, a table wider than the page (scaled), a
  table taller than the remaining page (how it breaks or moves), and
  insets in cells (printable and not; already partly covered).

Compare the list against the existing fixtures (`inset-fig.ez`,
`inset-table.ez`, `inset-table-cells.ez`) and write down the gaps.

**Known bug to fix first:** `dataobject_Get` compares the `struct atom
*type` it is passed, so an uninitialized `type` randomly loses the
skipped count (found and fixed in zip's `zipoimbd.c`/`ziposym.c`). Set
`type = NULL` before each Get in `src/atk/figure/figv.c` (around lines
2674 and 2725) and in `src/atk/table/print.c` (around 658-667), and grep
both directories for any other such call.

## Step 2: fill the gaps

Add fixtures (extend the existing ones or add `inset-fig-all.ez`,
`inset-table-all.ez`) that cover every gap. Prefer copying real objects
from documents in the tree (`grep -l -a 'begindata{figure'` /
`'begindata{table'` under `src/` and `build/help/`). Add only the checks
that prove each feature printed: its text/values present, its ink inside
its bounds, counts right for unprintable nested insets, scaled content
inside the margins. Fix any bug the new coverage exposes in the figure or
table print code (dynamic `.do`s: `make dependInstall` in that
directory; delete stale `.o`/`.eh`/`.ih` after any `.ch` edit). Stop and
ask before changing anything static (text, print, printdev, view).

Run `run-printtexttest` once at the end (`tail -3`): ALL PASSED. Render
one 100 dpi PNG per new or changed fixture into `scratchpad/png/`
(`cov-*.png`). wdc will compare them against the screen.

## Stop once, at the end

Reply in under 30 lines: the inventory gaps you found, what you added,
bugs found and fixed, anything not printable and why, test result, PNG
paths, anything wdc must run. Append a short "Coverage pass" section to
each of the two REPORT files.
