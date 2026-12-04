# Task: PDF printing, phase 3c (embedded insets, contents and index)

Read `revival/doc/sonnet-playbook.md` first. Its hard rules apply
(no fossil commits, gates are stop points, C style, build rules).

## Where you are

This is a **project session** on the Fossil branch `postscript`, in the
checkout `/Users/wdc/src/AUIS/postscript/`. Use absolute paths under that
directory for everything. Do not touch `/Users/wdc/src/AUIS/trunk/`. Run
`fossil status` before you start; the tree should be clean apart from
untracked build products and `revival/tests/print-tests/__pycache__/`.

Build logs go to `/Users/wdc/src/AUIS/postscript/dependInstall.log`
(one fixed path, overwritten each time). Never run two builds at once;
check `ps aux | grep -E '[m]ake|[b]ison'` first.

**Permission refusals.** If the permission system refuses any command,
stop that line of work and report it at your next gate. Do not run the
same thing another way: not through a wrapper script, not with
different arguments, not split into steps. Keep commands simple: one
action per Bash call, no `rm -rf`, and file edits through the
file-editing tool, not shell heredocs. In phase 3b a compound command
containing `rm -rf` was refused as a whole. The `runapp` relink is a
step for wdc
(`cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`):
list it, don't attempt it.

## Background (read these)

- `revival/doc/pdf-printing-design.md`: sections 2, 4, 7 and 8 (phase 3,
  steps 6 and 7), and section 11.
- `revival/doc/postscript-printing-model.md`: section 2.4 (how a parent
  hands a rectangle to a child), section 2.1 (`DesiredPrintSize`,
  `GetPrintOrigin`), section 4.9 (8.0's table of contents and index),
  and section 7's rows for `content`/`tindex`.
- `revival/doc/claude-history/print-phase3a-REPORT.md` and
  `print-phase3b-REPORT.md`: what `txtvps.c` does now (placeholder boxes
  and the skipped-inset count; footnotes; headers and footers;
  `$chapter`/`$section` left empty for this step), the stale-`.o` build
  lesson, and the test tooling in `revival/tests/print-tests/`.
- The ATK lazy-linking hazard: a view is not attached to an interaction
  manager until `LinkTree`/`InsertView`. Asking an unattached view for
  its size (`DesiredSize`) can crash in colour-allocation code.
  `view_DesiredPrintSize`'s default calls `DesiredSize`.
- 8.0's source, read-only, in `/Users/wdc/src/AUIS/andrew-8.0/atk/text/`:
  in `txtvps.C`, how inset words get a view (around `1074-1081` and
  `1165-1200`), how they are sized (`1172-1182`), placed and clipped
  (`1551-1559`, `1680-1685`, `2988-3007`), and the contents and index
  code (around `3570-3640`, plus `content.C`/`tindex.C`).

## Scope: steps 6 and 7 of design section 8, phase 3

6. **Embedded insets.**
   - For each inset in the text, get or create its view the way 8.0
     does (inside a `matte`).
   - **Only if** `GetDevPrintInterface("generic")` returns non-NULL:
     size it with `DesiredPrintSize(72, 72, view_NoSet, …)`, place it
     on its line using `GetPrintOrigin` for the baseline, clip it to
     the line width (do not scale it, as 8.0 does), and draw it with
     `PrintDevRect` inside `Save`/`Translate`/`ClipRect`/`Restore`.
   - Insets that do not answer "generic" keep phase 3a's placeholder
     box and count. **Never** call `DesiredSize` or `DesiredPrintSize`
     on a view that hasn't answered "generic". Propose at Gate 1
     whether views also need `LinkTree` to anything, and how you know
     it's safe.
   - Insets that answer "generic" today: `rasterview`, `textview`
     (embedded text), and `nullview` (test-only).
   - An inset taller than the remaining page moves to the next page,
     per 8.0. Propose what happens when an inset is taller than a whole
     page.
   - Free every created view through `print_RegisterCleanup` or
     directly.
7. **Table of contents and index**, per 8.0 (P§4.9), as far as 6.3.1's
   `content`/`tindex` allow:
   - The contents come from the document's heading styles, numbered if
     the `enumcontents`/`AutoEnumerate` options say so. They are
     printed before the body, using 8.0's `contenttab.tpl` or an
     equivalent, with page numbers.
   - The index is built from the index entries (`tindex`, the `index`
     and `invisibleindex` styles), sorted, and printed after the body
     with page numbers.
   - Options: the per-document `docontents`/`doindex` or the
     `PrintContents`/`PrintIndex` preferences (the names the troff path
     already reads). No menu yet.
   - Fill in the header/footer variables `$chapter` and `$section` from
     the current heading.
   - Note 8.0's approach of laying out twice to get page numbers right,
     and propose yours at Gate 1.

**Out of scope:** each inset's own printing beyond what already exists
(image, table, fig, eq, zip and the rest are phase 4 and keep their
placeholders), layout plans and columns, and the `printopts` dialog.

**Builds.**
- `atk/text` is statically linked into `runapp`. After `overrides:`
  changes, delete the stale `.o` files before `make install`.
- If any `.ch` gains methods, classprocedures or data fields, find
  every includer and subclass, and say at Gate 1 whether a full
  `make Clean; make World` is needed. **Do not run one yourself.**
- `content`/`tindex` live in `atk/text`; `contentv` in `atk/textaux`.
  Check where each one is linked.

**Tests:**
- Extend `run-printtexttest` and its fixtures:
  - a document with an inline raster (use `build/lib/rasters/cube.raster`
    data);
  - a document with an embedded text inset;
  - a raster too tall for the remaining page;
  - a mixed document in which some insets print and some are
    placeholders;
  - a contents and index fixture with numbered headings and index
    entries spread across pages.
- Text oracle, Ghostscript and position checks as before:
  - the inset sits inside its line, clipped;
  - the page break before a tall inset;
  - contents entries match their headings' real page numbers;
  - the index is sorted, with correct page numbers;
  - `$chapter`/`$section` are expanded in a header.
- Include help files with insets, such as `raster.help`.
- Keep every earlier check green.
- PNG renders for wdc.
- Update the `ez` GUI script, keeping `-d` and the earlier fixes.

All new code is ANSI C with full prototypes and no scanf family,
matching the surrounding file's style where you edit existing K&R
files. Comments must stand alone.

## Gates

**Gate 1: design only, no edits to tracked files.**
- How inset views are obtained and freed, and the full safety argument
  for headless printing: a scratchpad probe of `matte` +
  `rasterview`/`textview` with no display is welcome.
- Sizing, placement and clipping.
- The tall-inset rule.
- The contents and index design, including the page-number method.
- `$chapter`/`$section`.
- Every `.ch` change and its rebuild consequences.
- Fixtures and checks.
- A list of every file you expect to touch.

Write `revival/doc/claude-history/print-phase3c-REPORT.md`, then stop.

**Gate 2: step 6 (embedded insets).**
- Implement it, build it, and test it.
- Render PNGs for wdc.
- List the `runapp` relink as a step for wdc.

Update the report, then stop.

**Gate 3: step 7 (contents and index).**
- Implement it and test it.
- Update the GUI script.
- Update the report, write `print-phase3c-session.diff` in the tree
  root (including new untracked files, excluding `__pycache__`), then
  stop.
