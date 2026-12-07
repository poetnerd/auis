# Task: PDF printing, table follow-ups (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`rm -rf`; no `rm` at all on test output (use a fresh directory per run,
e.g. `.../scratchpad/ptt-tfix1`, `-tfix2`); one action per Bash call; file
edits through the file-editing tool, not sed; stop and report any
permission refusal without retrying another way; never print to a
printer. Build log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`.
Scratchpad: `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Be frugal with tokens:** grep and line ranges, not whole files; build
and test output through `tail`/`grep`; short replies.

Background: `revival/doc/claude-history/print-phase4-table-REPORT.md`
(the table printing just committed, in `src/atk/table/print.c`).

## Four items

1. **A line that breaks before an inset is fully justified.**
   `src/atk/text/txtvps.c:1587-1588` keeps a line cut short by a
   placeholder unstretched (`beforeplaceholder`). Apply the same to a line
   cut short by a view word (`slurp->tmpwords[eattoword].start ==
   wordflag_View`). Fixture `inset-table.ez` shows it (its first line).
2. **Placeholders inside table cells don't reach the document's count.**
   The table bumps a "printinsetsskipped" property on its own data
   object (`print.c:658-667`); `txtvps.c` stores its own count on the
   text's data object (`txtvps.c:3584-3690`) from `slurp->skipped`.
   Make nested counts add up: e.g. the table resets its count when it
   starts printing (not per page slice, so a sliced table isn't counted
   twice) and `txtvps.c` adds each drawn child view's count to the
   document total after drawing. Pick the simplest correct design and say
   what it is. Any inset that sets the property gets counted, so this
   works for future containers too.
3. **Insets in table cells are untested.** Add to `inset-table.ez` (or a
   second fixture `inset-table-cells.ez`) one cell holding a raster or
   image (prints) and one holding an inset that can't print yet (e.g. a
   `zip`, copy one from `revival/tests/print-tests/text/skip.ez`). Check:
   the printable one lies inside its cell; the other draws its
   placeholder; the driver's document-level skipped count includes it
   (item 2).
4. **A trailing `|` on a table row reads as a stray "SYNTAX!" cell.**
   Find out whether that's the table reader's normal behaviour for its
   format (then it's a fixture error, note it and move on) or a reader
   bug (then fix it in `src/atk/table/tabio.c` if small, else report).

## Builds

- `txtvps.c` is in static `atk/text` (in `runapp`): `make dependInstall`
  in `src/atk/text`; list the `runapp` relink as a step for wdc
  (`cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`);
  don't attempt it. The headless driver loads the rebuilt text library,
  so tests run without the relink.
- `src/atk/table`: `make dependInstall` there.
- No `.ch` changes expected; if one is needed, stop and ask.

## Tests

Run `run-printtexttest` once at the end (fresh directory, output through
`tail -3`): ALL PASSED. Add only the checks named above. Render one PNG
of each table fixture at 100 dpi into `scratchpad/png/`.

## Stop once, at the end

Reply in under 25 lines: per item what you found and changed, test
result, PNG paths, what wdc must run. Append a short "Follow-ups"
section (under 30 lines) to `print-phase4-table-REPORT.md`.
