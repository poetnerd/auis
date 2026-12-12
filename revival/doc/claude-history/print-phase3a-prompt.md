# Task: PDF printing, phase 3a (text: paragraphs, styles, pages)

Read `revival/doc/sonnet-playbook.md` first. Its hard rules apply
(no fossil commits, gates are stop points, C style, build rules).

## Where you are

This is a **project session** on the Fossil branch `postscript`, in the
checkout `/Users/wdc/src/AUIS/postscript/`. Use absolute paths under that
directory for everything. Do not touch `/Users/wdc/src/AUIS/trunk/`. Run
`fossil status` before you start; the tree should be clean.

Build logs go to `/Users/wdc/src/AUIS/postscript/dependInstall.log`
(one fixed path, overwritten each time). Never run two builds at once;
check `ps aux | grep -E '[m]ake|[b]ison'` first.

**Permission refusals.** If the permission system refuses any command,
stop that line of work and report it at your next gate. Do not run the
same thing another way: not through a wrapper script, not with
different arguments, not split into steps. The orchestrating session
will hand the step to wdc. (A previous session re-ran a refused test
through a wrapper; don't.)

## Background (read these)

- `revival/doc/pdf-printing-design.md`: sections 2, 3, 4, 5, 8 (phase 3)
  and 11 (risks carried in from 8.0).
- `revival/doc/postscript-printing-model.md`, **section 4 in full**
  (how 8.0's `txtvps.C` lays out text), and 2.5–2.7 (layout plans,
  fonts, units). Section 6 lists the C++ constructs and how they map onto
  Class.
- `revival/doc/claude-history/print-phase1-REPORT.md` and
  `print-phase2-REPORT.md`: `printdev`/`printfont`, and the view print
  API and print jobs that now exist.
- 8.0's source, read-only, in `/Users/wdc/src/AUIS/andrew-8.0/atk/text/`:
  `txtvps.C` (3800 lines), `txtvps.h`, `txtvpse.h`, and the printing
  parts of `textview.H`/`textview.C`.

## Scope: steps 1–3 of design section 8, phase 3

Port 8.0's text layout engine to C as `src/atk/text/txtvps.c` (plus
headers), and give `textview` the new print methods (`PrintDevDoc`,
`PrintDevRect`, `GetDevPrintInterface("generic")`, and the textview
options if they fall naturally into this step). Keep 8.0's structure
where it is sound: the word "slurping" lexer, the style stack, the line
breaker, `LayoutText`/`PrintColumn`, and 1/10-point internal units.
Replace every PostScript emission with `printdev` calls, and every
metric lookup with `printfont`.

1. **Plain paragraphs** in one font: line breaking, left alignment,
   blank lines, tabs as 8.0 handled them.
2. **Styles:** font family, size, bold and italic through the style and
   environment APIs (all present in 6.3.1, P§8). Also left and right
   margins and indents, justification (left, right, centre, both),
   underline, overbar, strikethrough, and colour if 8.0 supports it.
3. **Pagination:** pages of the job's paper size with sensible margins,
   and page breaks from `bp` insets through the "text" interface's
   NewPage (`bpv` gets `GetDevPrintInterface("text")`).

   Page-number resets on `bp` were decided in design section 10 item 2:
   write the `Version 2` body only when a number is set. They are
   **optional in this session**. Do them only if they fall out
   naturally, and say at Gate 3 either way.

**Out of scope for 3a:** footnotes and endnotes, running headers and
footers, embedded insets other than `bp`, the table of contents and
index, and layout plans or columns beyond a single column. Inline
insets other than `bp` must not crash or corrupt layout: skip them,
reserving no space, and count them in a note.

**Risks to handle** (design section 11):
- Guard every AFM lookup (`printfont` already falls back to Courier).
- Line height: 8.0 used a fixed heuristic (ascent = size, descent =
  size/6). Propose at Gate 1 whether to keep it or use AFM ascender
  and descender.
- Every temporary object created during layout must be freed through
  `print_RegisterCleanup` or directly.

**Builds.** `atk/text` is statically linked into `runapp`, so a text
change also needs a `runapp` relink (playbook recipe). If your
`textv.ch` changes add **methods** or **classprocedures** (not just
`overrides:`), every textview subclass's installed header changes, and a
full `make Clean; make World` is needed. **Do not run a full rebuild
yourself**; stop at a gate and ask. Prefer a design that needs only
`overrides:` in `textv.ch`, with plain C helpers in `txtvps.c` for
anything else.

**Tests:**
- Extend `printjobtest` or add a sibling `.test` driver that prints
  `.ez` documents through the real print path to PDF and PS. Use
  fixtures you write under `revival/tests/print-tests/`, plus some
  `build/help/*.help` files.
- **Text oracle:** Ghostscript's `txtwrite` output must contain the
  document's words in order (compare against the text with styles
  stripped).
- Ghostscript validity checks as before.
- PNG renders in the scratchpad for wdc to inspect.
- Prepare an `ez` GUI test script for wdc, like phase 2's
  `ez-print-gui-test`, for printing a styled multi-page document.

All new code is ANSI C with full prototypes and no scanf family.
Comments must stand alone.

## Gates

**Gate 1: design only, no edits to tracked files.**
- A map of `txtvps.C`: its major functions, sizes, and which ones
  belong to steps 1–3 versus later steps.
- Every C++ construct in those parts and its C replacement.
- The exact `textv.ch` (and `bpv.ch`) changes, and whether they force a
  full rebuild.
- How emission maps to `printdev` calls.
- How styles map to `printfont`.
- Your line-height proposal.
- The test fixtures and driver plan.
- A list of every file you expect to touch.

Write `revival/doc/claude-history/print-phase3a-REPORT.md`, then stop.

**Gate 2: steps 1 and 2 (paragraphs and styles).**
- Implement them, build (`atk/text` install plus the `runapp` relink,
  or stop and ask if a full rebuild is needed), and run the driver
  with the text oracle and Ghostscript checks.
- Render PNGs of a styled fixture for wdc.

Update the report, then stop.

**Gate 3: step 3 (pagination and page breaks).**
- Implement it, test multi-page fixtures and several help files, and
  prepare the GUI test script.
- Update the report, write `print-phase3a-session.diff` in the tree
  root (including new untracked files, as before), then stop.
