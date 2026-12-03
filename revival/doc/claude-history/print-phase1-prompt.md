# Task: PDF printing, phase 1 (drawing devices and fonts)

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
check `ps aux | grep -E '[m]ake|[b]ison'` first. Ask at a gate before
any full build.

## Background (read these)

- `revival/doc/pdf-printing-design.md`, especially section 1 (why PDF),
  section 3 (`printdev`), section 5 (fonts) and section 9 (testing).
- `revival/doc/postscript-printing-model.md`, sections 2.2, 2.3, 2.6
  and 2.7: 8.0's AFM parser, encodings, PostScript output structure and
  units. The 8.0 sources are in `/Users/wdc/src/AUIS/andrew-8.0/`
  (read-only), chiefly `atk/support/printp.C` and `atk/support/print.H`.
- `revival/doc/claude-history/print-phase0-REPORT.md`: what phase 0
  added to `print.c`.

Phase 1 builds the output layer on its own: no views, no `view.ch`
changes, and no changes to `print_ProcessView`.

## Scope

1. **`printfont`:** AFM metrics loading and the family table.
   - Port the AFM parser from 8.0's `printp.C`, rewritten without the
     scanf family (banned in new code by the playbook).
   - Map Andrew families and styles to the PDF standard 14 fonts, per
     design section 5. Families with no standard-14 equivalent map to
     the nearest standard family.
   - Provide character widths for Latin-1 text under
     `/WinAnsiEncoding`, plus ascender, descender and underline metrics.
   - A missing AFM must not crash. Fall back to Courier metrics and
     report it once.
2. **`printdev`:** the abstract class from design section 3, with every
   method listed there except the later `Link`/`OutlineEntry`.
3. **`pdfdev`:** a PDF writer implementing `printdev`.
   - Page content streams compressed with system zlib.
   - Per-page resource dictionaries.
   - Images as XObjects.
   - Standard-14 fonts, not embedded, with `/WinAnsiEncoding`.
   - Correct xref and trailer, and an `/Info` dictionary with a title.
   - `CreationDate` taken from `SOURCE_DATE_EPOCH` when it is set, so
     output can be byte-identical across runs.
   - `Passthrough` returns FALSE.
4. **`psdev`:** a PostScript writer implementing `printdev`, with DSC
   comments including `%%Page`, `%%EndPage`, `%%Trailer` and `%%EOF`.
   `Passthrough("PostScript", …)` copies the data through.
5. **A standalone test program**, built with the `.test` suffix rule as
   `src/atkams/messages/lib`'s `htmlatktest.test` is. It draws every
   primitive into both devices and writes a multi-page PDF and the
   matching PostScript file to a path given on the command line. The
   primitives are: lines and curves, filled and stroked shapes, colour,
   dashes, clipping, save/restore, transforms, text in each standard
   family and face including Latin-1 accented characters, and gray and
   RGB images.

**Where the code goes:** a new directory, `src/atk/printdev/`, built as
dynamically loaded `.do` objects, unless you find a reason it should go
elsewhere. Propose the layout at Gate 1. A new directory must be added
to the relevant `SUBDIRS` and needs `make Makefiles`; work out the
narrowest way to do that.

**Fonts and licensing:** 8.0 ships 28 AFM files in
`andrew-8.0/atk/support/afm/` under mangled names. Their headers say
"Copyright (c) 1984 Adobe Systems Incorporated. All Rights Reserved".
Adobe's later "Core 14 AFM" package covers the same 14 fonts and comes
with an explicit permission to use, copy and distribute them. Find out
what is available locally (for example Homebrew's Ghostscript resources
or any AFMs already on this Mac), and report options at Gate 1.
**Do not download anything without asking.** Install AFMs under
`$ANDREWDIR/lib/afm/` with plain names, not 8.0's mangled ones.

All new code is ANSI C with full prototypes and no scanf family.
Comments must stand alone: no references to phases, gates or prompts.

Out of scope: `view.ch`, any view's printing methods, `print_ProcessView`
wiring, `txtvps`, font embedding, and links or outlines.

## Gates

**Gate 1: design and feasibility only, no edits to tracked files.**
- The proposed directory and file layout, the exact `.ch` interfaces
  for `printdev`, `pdfdev`, `psdev` and `printfont`, and how the test
  program links (base it on `htmlatktest.test`'s link line).
- Font options with their licensing, and the AFM files you propose to
  install.
- How you will check output: Ghostscript `nullpage` for validity,
  `txtwrite` for text, `png16m` renders, and byte-identical
  reproducibility.
- **Check early that you are allowed to run things.** Compile and run
  a trivial standalone C program from the scratchpad, and run `gs
  -version`. In phase 0 the permission classifier refused every attempt
  to run `ezprint`. If either of these is refused, say so and stop. Do
  not try other forms.

Write `revival/doc/claude-history/print-phase1-REPORT.md`, then stop.

**Gate 2: `printfont`, `printdev`, `pdfdev`, test program.**
- Implement items 1, 2, 3 and 5 (PDF only).
- The test PDF must pass `gs -dNOPAUSE -dBATCH -sDEVICE=nullpage` with
  exit 0 and no warnings or errors on stderr.
- `txtwrite` must recover the test text, including the accented
  characters.
- Render every page to PNG at 100 dpi, and keep the PNGs in the
  scratchpad for wdc to look at.
- Two runs with the same `SOURCE_DATE_EPOCH` must give byte-identical
  files.

Update the report, then stop.

**Gate 3: `psdev`.**
- Implement item 4, and make the test program also write PostScript.
- The PostScript must pass the same Ghostscript validity check.
- Render it at the same resolution and compare it page by page with
  the PDF renders. Report any differences beyond antialiasing noise.

Update the report, write `print-phase1-session.diff` in the tree root
(`fossil diff > print-phase1-session.diff`; include the new untracked
files, for example with `fossil add --dry-run` to list them), then stop.
