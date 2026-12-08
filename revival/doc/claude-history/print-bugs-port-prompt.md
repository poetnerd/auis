# Task: log and port the bugs found by the PDF printing work (trunk)

Two checkouts: the `postscript` branch at `/Users/wdc/src/AUIS/postscript/`
(read-only for you) and trunk at `/Users/wdc/src/AUIS/trunk/` (where you
work). Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits;
no `fossil revert`; no `rm`; ONE plain command per Bash call, no parallel
builds; file edits through the file-editing tool; stop and report any
permission refusal without retrying another way. Build log:
`/Users/wdc/src/AUIS/trunk/dependInstall.log`. Lean in process,
complete in coverage.

## Why

The PDF printing phases (on `postscript`) found and fixed many genuine
bugs in code that also exists on trunk. Only some were ported to trunk
and logged (zip `Draw_Symbol`, `lset`, `calc`, `init.c` `ErrorMsg`,
the K&R pass). The project's rule: every genuine bug goes into
`revival/doc/revival.md`'s narrative ("Old bugs never found till now",
or "Word size issues" for LP64 ones) and, when in trunk code, into
`revival/doc/porting-changelog.md`, and the fix goes on trunk.

## Step 1: inventory (no edits)

Read every phase report on `postscript`:
`/Users/wdc/src/AUIS/postscript/revival/doc/claude-history/print-phase*-REPORT.md`
(and `print-phase4-table-REPORT.md`'s Follow-ups and Coverage pass
sections, `print-phase4-fig-REPORT.md`'s Coverage pass, the zip report's
added sections, the calc and aptv-trio reports, the noprint report).
List every bug they say was fixed. For each, decide:
- **print-only:** the bug is in code that exists only for PDF printing
  (new on the branch: `txtvps.c`, `printdev`, the new `PrintDev*`
  methods, `eqprint.c`, `zipprint`'s dev mode, aptv's dev mode). Not
  ported; not logged in revival.md unless it taught something general.
- **in trunk code:** the defective code exists on trunk (screen code,
  old troff/PostScript print paths, readers, data structures), e.g.
  chartobj's divide by zero in Print_Left_Scale and missing last tick,
  chartpie's NaN/uninitialised height, chartdot/chartlin negative
  offset, treev's NodeWidth/NodeHeight never handled, zipoimbd/ziposym
  uninitialised `type` (only if that code is on trunk), figure text
  width, table row heights, uninitialised atoms in table/figure, and any
  others the reports list.
- **already on trunk:** skip (zip Draw_Symbol, lset, calc, ErrorMsg).

Compare each "in trunk code" item against trunk's current source (the
code may differ: trunk has the K&R pass; the branch has print additions).

## Step 2: port and build

For each "in trunk code" bug, apply the equivalent fix on trunk (the
branch's fix minus any print-only parts), rebuild that directory with
`make dependInstall`, one directory at a time. If a fix would touch a
directory statically linked into `runapp` (`atk/text`, `atk/support`,
`atk/supportviews`, `atk/basics`, `atk/frame`), list the relink as a
step for wdc. If a fix is entangled with print-only code and can't be
separated cleanly, report it instead of guessing.

## Step 3: log

Draft (in your report; don't edit the docs) the `revival.md` entries
(narrative, in that file's voice: short bold title with date, plain
prose, what it did and why it went unseen) and one `porting-changelog.md`
entry listing every ported fix with file and function.

## Stop once, at the end

Reply in under 35 lines: the inventory table (bug, file, category),
what you ported and built, anything you couldn't separate, the draft doc
entries' titles, and what wdc must run. Write
`/Users/wdc/src/AUIS/trunk/print-bugs-port-session.diff` and
`revival/doc/claude-history/print-bugs-port-REPORT.md` (with the full
draft entries).
