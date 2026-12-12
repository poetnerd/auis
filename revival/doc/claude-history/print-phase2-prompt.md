# Task: PDF printing, phase 2 (the view print API and print jobs)

Read `revival/doc/sonnet-playbook.md` first. Its hard rules apply
(no fossil commits, gates are stop points, C style, build rules).

## Where you are

This is a **project session** on the Fossil branch `postscript`, in the
checkout `/Users/wdc/src/AUIS/postscript/`. Use absolute paths under that
directory for everything. Do not touch `/Users/wdc/src/AUIS/trunk/`. This
checkout has its own fully rebuilt `build/`. Run `fossil status` before
you start; the tree should be clean.

Build logs go to `/Users/wdc/src/AUIS/postscript/dependInstall.log`
(one fixed path, overwritten each time). Never run two builds at once;
check `ps aux | grep -E '[m]ake|[b]ison'` first.

## Background (read these)

- `revival/doc/pdf-printing-design.md`: sections 2 (what is kept from
  8.0), 3 (`printdev`), 4 (the `view` API), 6 (print jobs) and 8
  (phase 2).
- `revival/doc/postscript-printing-model.md`: section 2.1 (8.0's view
  methods and print options), 2.2 (8.0's `print` job object), 2.4 (how
  a parent hands a rectangle to a child) and 2.7 (units). The 8.0 source
  is in `/Users/wdc/src/AUIS/andrew-8.0/` (read-only).
- `revival/doc/claude-history/print-phase0-REPORT.md` and
  `print-phase1-REPORT.md`: what `print.c` and `src/atk/printdev/`
  provide now.

## Scope

1. **The `view` print API** in `src/atk/basics/common/view.ch`, per
   design section 4. The names are final; "Dev" replaces 8.0's "PS":
   - `PrintDevDoc(struct printdev *d, long pagew, long pageh)`
   - `PrintDevRect(struct printdev *d, long logw, long logh, struct rectangle *visrect)`
   - `GetDevPrintInterface(char *type)` returning `void *`
   - `DesiredPrintSize(long w, long h, enum view_DSpass pass, long *dw, long *dh)`
   - `GetPrintOrigin(long w, long h, long *x, long *y)`
   - `PrintOptions()`, `GetPrintOption(atom)`, `SetPrintOption(opt, value)`

   Defaults follow 8.0's `view.C`: no-ops, `DesiredPrintSize` built on
   `DesiredSize`, and options on the dataobject property list with the
   six base options. Add all of these now, so `view.ch` changes only
   once. The existing troff `Print` method stays untouched.

   Append new methods after existing ones, so existing dispatch
   indices do not move.

   Use forward declarations (`struct printdev;`) in `view.ch`. Do not
   make `view.ch` include headers from `src/atk/printdev/`, which is
   built later in the tree.
2. **Print jobs in `print.c`**, per design section 6. These are
   classprocedures on the `print` package:
   - `BeginJob(view, backend)`, which creates the `pdfdev` or `psdev`
     and reads the `papersize`/`landscape`/`scale` options;
   - `NewPage(n)`;
   - `EndJob(filename)`, which closes the device, runs the registered
     cleanups and reports `Close()`'s result.

   Then add a PDF mode to `print_ProcessView`. It runs
   `view_PrintDevDoc` into a temp file made with `mkstemps`, then hands
   it to phase 0's `ProcessPDF`. **If the view printed no pages, do not
   produce an empty PDF.** Tell the user the document cannot be printed
   as PDF yet. Until phase 3 that is true of every text document.
3. **Wiring.** File > Print and File > Preview in `src/atk/frame/`
   (design section 6). Propose at Gate 1 how the PDF and troff paths are
   chosen: for example, PDF when the top-level view can print through
   the new API, troff otherwise, with a preference to force either.
4. **Delegating views:** `matte` and `scroll` pass all the new methods
   through to their child, as 8.0's do (P§2.4). That matters because
   `frame_GetView()` usually returns a scroll wrapping the real view.
5. **Two real implementations**, so there is something to print:
   - `nullview` (`src/atk/createinset/null/`), from 8.0's `nullview.C`;
   - `rasterview` (`src/atk/raster/cmd/rastvaux.c`), from 8.0's
     rastvaux PostScript methods, re-expressed with `printdev_Image`.

   Each implements `PrintDevDoc` (whole document, with margins) and
   `PrintDevRect`, plus `GetDevPrintInterface("generic")`.
6. **Tests:**
   - A standalone, non-GUI test driver (a `.test` binary, like phase
     1's `printdevtest`). It loads a raster document and a null
     document, runs a full print job to PDF and PS files, and checks
     them with Ghostscript as in phase 1.
   - The deferred check from phase 1: force a write failure and show
     that `Close()`/`EndJob` report it.
   - Prepare a GUI test for wdc: File > Print and Preview from `ez` on
     a raster document, with print and preview commands that only copy
     the PDF somewhere. Do not drive the GUI yourself.

**Builds.** Changing `view.ch` regenerates every installed `.ih`/`.eh`
in the tree, and `view`, `matte`, `scroll` and `frame` are statically
linked into `runapp`. So this phase needs `make Clean; make World` in
this checkout. **Do not run it yourself.** Stop at Gate 2 and the
orchestrating session will run it.

Out of scope: `txtvps` and any text printing, insets other than null
and raster, `print_INDEXTROFF`, `bp` page numbers, and links or
outlines.

All new code is ANSI C with full prototypes and no scanf family,
matching the surrounding file's style where you edit existing K&R files.
Comments must stand alone.

## Gates

**Gate 1: design only, no edits to tracked files.**
- The exact `view.ch` additions and their defaults, and the
  `view_printopt` structures.
- The `print.ch` job API, and how `print.c` reaches the `printdev`
  classes (they are dynamically loaded from `src/atk/printdev/`).
- The PDF/troff choice for the menus, and the "no pages" handling.
- The delegation methods for `matte` and `scroll`.
- The `nullview` and `rasterview` plans, including coordinate
  conventions (P§2.7).
- The test driver's design and link line.
- A list of every file you expect to touch.
- Note any subclass anywhere in the tree that already defines a method
  with one of the new names, because typed dispatch makes that a
  conflict.

Write `revival/doc/claude-history/print-phase2-REPORT.md`, then stop.

**Gate 2: implement, then stop before the full build.**
- Implement items 1 to 5 and the test driver source.
- Compile-check what you can without installing headers tree-wide (for
  example, `classpp` on the changed `.ch` files, and compiling single
  files).
- List exactly what the full rebuild must produce.

Update the report, then stop and say you are ready for the rebuild.

**Gate 3: after the orchestrator's rebuild.**
- Check the build log for real errors.
- Build and run the test driver, and run the Ghostscript checks and the
  write-failure check.
- Render the PDF pages to PNG in the scratchpad for wdc.
- Prepare the ready-to-run GUI test script for wdc.

Update the report, write `print-phase2-session.diff` in the tree root
(including new untracked files, as in phase 1), then stop.
