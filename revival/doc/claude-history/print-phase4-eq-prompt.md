# Task: PDF printing, phase 4, first inset: eq (equations)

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
action per Bash call, no `rm -rf`, no `rm` on a shell-variable path
(write the literal absolute path), and file edits through the
file-editing tool, not shell heredocs. The `runapp` relink is a step
for wdc
(`cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`):
list it, don't attempt it. **Never** send anything to a printer: GUI
tests use the scratch-`HOME` scripts in `revival/tests/print-tests/`.

## Background (read these)

- `revival/doc/pdf-printing-design.md`: sections 2, 4, 7.1 (the
  `eqview` row) and 8 (phase 4).
- `revival/doc/postscript-printing-model.md`: section 2.1 (the view
  print methods) and section 2.4 (how a parent hands a rectangle to a
  child).
- `revival/doc/claude-history/print-phase3c-REPORT.md`: how `txtvps.c`
  gets an inset's view, asks `GetDevPrintInterface("generic")`, sizes it
  with `DesiredPrintSize` and places it with `GetPrintOrigin`, and the
  placeholder box and skipped-inset count for insets that don't answer.
  Also `print-phase2-REPORT.md` for how `rasterview` implements the
  methods (the only image-like inset done so far).
- The `printdev` API: `src/atk/printdev/printdev.ch` (and `pdfdev.c`
  for how fonts are named and encoded; Symbol is written without
  `/WinAnsiEncoding`), `printfont.ch` for AFM string widths and
  ascent/descent.
- The ATK lazy-linking hazard: a view is not attached to an interaction
  manager until `LinkTree`/`InsertView`. Asking an unattached view for
  its size (`DesiredSize`) can crash in colour-allocation code.
  `view_DesiredPrintSize`'s default calls `DesiredSize`, so `eqview`
  must override it with something that needs no window.
- 6.3.1's eq, in `src/atk/eq/`: `eq.c`/`eq.ch` (the data: a flat list
  of formula items), `eqv.c`/`eqv.ch` (the view; `Print` is the troff
  path), `draweqv.c` (the screen layout: `eq_Format`/`eq_Draw`, sizes
  from the `sym*`/`ex12` screen fonts), `symbols.c` (the symbol table),
  `eqparse.gra` (the troff `eqn` output grammar).
- 8.0's eq, read-only, in `/Users/wdc/src/AUIS/andrew-8.0/atk/eq/`:
  `eqview.C:379-411` (`GetPSPrintInterface`, `DesiredPrintSize` and
  `PrintPSRect`, which register Times-Roman, Times-Italic and Symbol at
  12 points), and `eqparse.gra`, whose `'p'` mode (around lines 126 and
  800-920) both measures the equation and writes the PostScript. The
  grammar grew from 449 to 983 lines for this.

## Scope

Make `eqview` print through `printdev`, so that an equation embedded in
text (and an equation document opened on its own) prints in the PDF and
PostScript output instead of a placeholder box.

1. `eqview` answers `GetDevPrintInterface("generic")`, and implements
   `DesiredPrintSize` (in points, with no window), `GetPrintOrigin` (so
   the equation's baseline sits on the text's baseline) and
   `PrintDevRect`, drawing with `printdev` calls only.
2. Fonts are the standard ones: Times-Roman for numbers and operators
   named in words, Times-Italic for variables, Symbol for Greek letters
   and mathematical symbols, as in 8.0. Size follows the surrounding
   text if that's available through the print options or the rectangle,
   otherwise 12 points; propose which at Gate 1.
3. Superscripts, subscripts, fractions (with the bar), roots (with the
   radical sign and vinculum), big operators (sum, integral, product)
   with limits, brackets that grow with their contents, and the
   `above`/`over`/`pile`-style constructs the 6.3.1 data model actually
   has. List at Gate 1 which constructs `eq` supports and how each is
   drawn; anything you propose not to draw yet must fall back to
   something readable, never a crash or a silent gap.
4. Top-level printing of an `eq` document (File > Print on a file that
   is only an equation): `PrintDevDoc`, one page, the equation at the
   top left margin.

**The main design choice, for Gate 1:** where the layout comes from.
- (a) Port 8.0's grammar `'p'` mode.
- (b) Reuse 6.3.1's screen layout (`draweqv.c`), with AFM metrics in
  place of screen-font metrics, and emit `printdev` calls where it
  draws.
- (c) Something else.

Read both before choosing. Say which, why, how much code each means,
and how you'd keep the screen and print layouts from drifting apart.

**Out of scope:** every other inset (image, table, fig, zip and the
rest keep their placeholders), the troff `Print` path (leave it
working), editing behaviour, and the `printopts` dialog.

**Builds.**
- `eq`/`eqv` are dynamic `.do` files (`src/atk/eq/`), not linked into
  `runapp`; check this with `nm` before relying on it.
- If `eqv.ch` gains `overrides:` only, delete the stale `.o` files
  before `make dependInstall` in `src/atk/eq`. If any `.ch` gains
  methods, classprocedures or data fields, find every includer and
  subclass and say at Gate 1 whether a full `make Clean; make World` is
  needed. **Do not run one yourself.**
- If you change `eqparse.gra`, check how it's built (bison) and that the
  generated file is rebuilt.

**Tests:**
- Extend `run-printtexttest`, `check-text.py` and the fixtures in
  `revival/tests/print-tests/text/`:
  - `skip.ez` stops being a skip case for eq. Keep a skip case with
    some inset that still can't print (say which), so the placeholder
    path stays tested.
  - New fixtures: an equation inline in a paragraph; one covering every
    construct from scope item 3; one with an equation near the page
    bottom; an equation document on its own.
  - Checks: Ghostscript validity for PDF and PS; the skipped-inset count
    is 0 for eq fixtures; the equation sits within its line and its
    baseline matches the text's; the expected glyphs appear (the text
    oracle has to learn what text comes from an eq inset);
    `SOURCE_DATE_EPOCH` reproducibility.
- Include `build/help/eq.help` (already in the runner) and make sure it
  still passes.
- Keep every earlier check green.
- PNG renders at 100 dpi for wdc of each new fixture, plus a crop of
  the equations at 300 dpi, compared side by side with an `xwd` capture
  of the same equation on screen only if wdc offers one (do not drive
  the GUI yourself).
- Update `ez-print-text-gui-test` (keep `-d`, the scratch `HOME`, and
  the earlier fixes), and its expected messages for `skip.ez`.

All new code is ANSI C with full prototypes and no scanf family,
matching the surrounding file's style where you edit existing K&R
files. Comments must stand alone.

## Gates

**Gate 1: design only, no edits to tracked files.**
- The layout source choice (a/b/c) with its reasoning.
- The constructs `eq` supports and how each is drawn.
- Fonts, sizes, and how Symbol glyphs are chosen.
- The headless-safety argument for `DesiredPrintSize` (no window, no
  graphic). A scratchpad probe is welcome.
- Every `.ch` change and its rebuild consequences.
- Fixtures and checks.
- A list of every file you expect to touch.

Write `revival/doc/claude-history/print-phase4-eq-REPORT.md`, then stop.

**Gate 2: inline equations.**
- Implement scope items 1-3, build, and test.
- Render PNGs for wdc.
- List anything wdc must run (relink, GUI script).

Update the report, then stop.

**Gate 3: top-level eq documents, GUI script, wrap-up.**
- Implement scope item 4 and test it.
- Update the GUI script.
- Update the report, write `print-phase4-eq-session.diff` in the tree
  root (including new untracked files, excluding `__pycache__`), then
  stop.
