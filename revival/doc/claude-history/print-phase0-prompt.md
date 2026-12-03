# Task: PDF printing, phase 0 (groundwork)

Read `revival/doc/sonnet-playbook.md` first. Its hard rules apply
(no fossil commits, gates are stop points, C style, build rules).

## Where you are

This is a **project session** on the Fossil branch `postscript`, in the
checkout `/Users/wdc/src/AUIS/postscript/`. Use absolute paths under that
directory for everything. Do not touch `/Users/wdc/src/AUIS/trunk/`.
This checkout has its own `build/` (`src/config/site.h` points
`DEFAULT_ANDREWDIR_ENV` at `postscript/build`). Run `fossil status`
before you start; the tree should be clean.

Build logs go to `/Users/wdc/src/AUIS/postscript/dependInstall.log`
(one fixed path, overwritten each time). Never run two builds at once;
check `ps aux | grep -E '[m]ake|[b]ison'` first.

## Background (read these)

- `revival/doc/pdf-printing-design.md`: the overall plan. Phase 0 is
  in section 8, and the print-job design is in section 6.
- `revival/doc/troff-printing-model.md`: how printing works today.
  Sections 1, 6 (the LP64/portability hazard list) and 7 matter most.

Phase 0 prepares `src/atk/support/print.c` and the build for the PDF
work that follows. It does **not** write any PDF and does not touch
`view.ch`.

## Scope

1. **Fix the job-control hazards in `src/atk/support/print.c`**:
   - `execlp(..., 0)`: the sentinel must be `(char *)NULL`;
   - `while (wait(0) > 0);` before forking, which reaps every child
     and probably hangs printing from typescript;
   - user-configurable command strings used as `sprintf` formats into
     fixed buffers (`print.c:306`, `369`);
   - predictable `/tmp/<pid>.n` names: use `mkstemp`;
   - the unbounded `fscanf("%s")` and `strcat` into fixed buffers
     (around `print.c:492-494`);
   - the leftover debug `puts(" after sprintf(PrintCommand: ")`
     (`print.c:371`).

   Verify each against the current source before changing it. Keep the
   existing troff behaviour working, because the troff path stays in the
   tree. Do not restructure `print.c` beyond what these fixes need.
2. **Add PDF output commands** to the `print` package, as described in
   design section 6. These are classprocedures for later phases to call,
   not yet wired to any menu:
   - a lookup for the print and preview commands. Preferences are
     `PDFPrintCommand` and `PDFPreviewCommand`. Defaults: `lpr` (with
     `-P <printer>` when `LPDEST`/`PRINTER` is set) for print; `open`
     on macOS and `xdg-open` elsewhere for preview.
   - a procedure that hands an existing PDF file to the print or
     preview command, with fork/no-fork behaviour matching
     `print_ProcessView`.

   Treat `print.ch` as a `.ch` change: `make install` in
   `src/atk/support`, per the playbook.
3. **Build `ezprint`.** It is not built today (`MK_BASIC_UTILS` is
   commented out in `src/config/allsys.h:151`, and `MK_EZPRINT` is
   unset; see `src/atk/Imakefile:121-139`). messages printing execs it.
   Do **not** enable it in `src/config/site.h`: that file is reverted
   when this branch merges back into trunk. Propose the right place at
   Gate 1.

Out of scope: any PDF generation, `printdev`, `view.ch` changes, menu
wiring, fixing troff output, and installing groff.

**Never send anything to a real printer.** Opening a file in Preview is
also a GUI action: ask at a gate before doing it.

## Gates

**Gate 1: analysis only, no edits.**
- Confirm or correct each hazard above, with file:line.
- Note any others you find in `print.c` or `atk/ezprint/ezprinta.c`.
  For example, troff-printing-model.md flags a missing `break` at
  `ezprinta.c:178-197`.
- Propose the exact change for each fix, the new classprocedure
  signatures, where `MK_EZPRINT` should be enabled, and how you will
  test each item without a printer.

Write `revival/doc/claude-history/print-phase0-REPORT.md`, then stop.

**Gate 2: `print.c` fixes plus PDF command procedures.**
- Implement items 1 and 2.
- Compile-verify, install, and run the tests you proposed. A useful
  check that the job path still works end to end: set the preview
  command to something harmless (for example a shell script that copies
  its argument somewhere) and drive `print_ProcessView`'s troff path
  from `ez`. Troff itself is absent, so the format step is expected to
  fail; what matters is that there is no crash and no hang.

Update the report, then stop.

**Gate 3: `ezprint`.**
- Enable and build it, and install it into `postscript/build/bin`.
- Run `ezprint -t` (troff to stdout) on several documents, such as
  `build/help/*.help` files and a document with embedded insets.
  Confirm there is no crash.
- Note any LP64 or other bugs found, but fix only crashes that block
  the run. Stop and report anything larger.

Update the report, write `print-phase0-session.diff` in the tree root
(`fossil diff > print-phase0-session.diff`), then stop.
