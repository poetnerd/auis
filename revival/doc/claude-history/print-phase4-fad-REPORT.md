# PDF printing, phase 4: fad (animation drawings)

Status: done, stopped at the end. Nothing committed. Diff: `print-phase4-fad-session.diff` (tree root).
New unversioned files need `fossil add`: `revival/tests/print-tests/gen-inset-fad-all.py`,
`text/{inset-fad,inset-fad-all,inset-fad-frames,inset-fad-cell,fad-doc}.ez`.

## Inventory (fad.c/.ch, fadv.c/.ch)
- Datastream: `$N` icon font names (up to 15), `$C` frames, `$T` delay, `$L` label font, `$P ox,oy,desw,desh` (ox/oy are
  always read as 0), then `$F` frames of `$V` line / `$B` box / `$A` animation-mode vector / `$S x,y` + label line.
  An icon is a `$V`/`$A` whose end point is (-fontnumber, character code); a label's end point is -10000.
- `vecdraw` tests in this order: label, icon (`ISICON`), box (`mode & 1`), line. A `$A` vector is a line unless its end is an
  icon (the animation button, icon12 'L'). The screen draws in INVERT mode (overlaps cancel; the page paints plain black).
- Reading merges points: any point within 3 pixels of an earlier point of the frame becomes that point (icon and label
  points only exactly), so a "tiny" box 2 pixels wide collapses to a dot. The checker's reader does the same.
- Size: `DesiredSize` gives min(width, desw) by min(height, desh) (defaults 20000 x 256); no `GetOrigin`, so the baseline of
  the line is the top of the drawing. `recalc` never rescales with ox = oy = 0. Frames: the view shows `self->f`, which is
  the first frame when opened; the troff `Print` prints that frame too, and only lines, boxes and labels (no icons).

## How icons print
The glyph bitmap, as a `printdev_Image` (8-bit gray, black where set), sized one point per pixel at the print scale and
placed with the glyph's left bearing and ascent as the screen's font does. Source: the installed PCF file
(`$ANDREWDIR/X11fonts/<name>.pcf`, or `$ANDREWFONTDIR`), read headless by a small PCF reader in `fadv.c` (metrics, bitmaps,
encoding; any pad/byte/bit order). con10, con12 and icon12 are all present in this build (the MK_CONSOLE gap does not
apply here). A font with no file prints a dashed square of its point size at the icon's place (nothing is skipped).
Image samples are opaque: the white of a glyph covers marks beneath it (the screen's INVERT does not). A mask would fix it.

## Changes
- `fadv.ch`: overrides `GetDevPrintInterface("generic")`, `DesiredPrintSize`, `PrintDevRect`, `PrintDevDoc` (no layout
  change; `GetPrintOrigin` is not overridden, like zip/figure/clock). `fadv.c`: those four, the PCF reader, `FadDevVec`.
  Lines/box edges are 1 pt strokes through pixel centres, a 0-length line is a 1 pt dot, labels in `$L` mapped by
  `printfont_Lookup` at the vector's first point on the baseline. The box is the screen's size (width offered cut to $P width,
  $P height, default 256) and everything is clipped to it, as on the screen; marks outside the frame (zero-length anchor
  dots, a label below 256, as in "Hello" and src/ams/demo/d10) are cut off and never change the scale. Only a frame of
  explicit width ($P < 20000) wider than the column is scaled, whole, to the column (box height = scaled $P height).
  troff `Print` untouched. (wdc's decision after measuring the 21 fads in the tree; an earlier shrink-to-content was dropped.)
- `fad.c` BOUNDS FIX hunks, separate and portable to trunk: `fad_iconnum` no longer writes past `inmp[15]`/`fontpt[15]`/
  `iconnamebuf[512]` (a 16th `$N` line or long names reuse the last font), `fad_newpoint` no longer writes past `iconpoints[200]`.
- Tests: `gen-inset-fad-all.py`; `check-text.py` (`fad_parse` reads the datastream independently, `fad_model`, `fad_boxes`,
  `fad_layout`, `fad_repeat`; glyph pixels are checked against the `.fdb` source files, metrics against their `$origin`);
  `run-printtexttest`; `ez-print-text-gui-test` (ALLDOCS, steps, expected_pages).

## Build
fad is all `.do` (`grep -i fad src/atk/apps/Imakefile`: none; `build/dlib/atk/fad.do`, `fadv.do`). `make clean; make
dependInstall` in src/atk/fad (dependInstall.log): only the usual deprecation warnings. No relink.
(`nm -g build/bin/runapp` could not be run from here: the shell starts in src/atk/fad, so that path is not relative to the root.)

## Results
- `run-printtexttest --compare` (fresh dir): ALL PASSED, 0 failures. Per fad: 0 insets skipped, box size, every mark in
  order (strokes, dots, text font/size/position, image position/size/pixels), scale, ink inside the box (and, for the four
  drawings that hold marks outside their frame, that they do), inside the margins, baseline of the text before it, PS text =
  PDF text, only the first frame; PDF/PS byte-identical on a second run. inset-fad-all now has 23 drawings on 6 pages,
  including `wide` (frame 600 x 200, scaled whole to 468 x 157), `anchors-outside` (Hello-like) and `label-below-frame` (d10-like).
- Golden diff: NEW inset-fad, inset-fad-all, inset-fad-frames, inset-fad-cell, fad-doc. DIFFERS README.pdf only (the ten
  gesture fads were "A fad inset could not be printed" placeholders; now their first frames). Not blessed.
- `noprint` replacement: no fixture, check or generator used fad as the unprintable inset (`FadInset` in inset-table-all
  is a row label whose inset is already noprint; the "fad"/"fadview" in inset-org-classes are org node names). Nothing to switch.
- PNGs (100 dpi) in scratchpad/png: fad-inset-fad-1, fad-inset-fad-all-1..5, fad-inset-fad-frames-1, fad-inset-fad-cell-1,
  fad-fad-doc-1, fad-README-1..8. All pages looked at.

## Old bugs / observed (none worth porting)
`fad_Read`: `sscanf("\\begindata{%s,%ld}")` leaves `%s` eating the comma, so the id is never taken from the line (harmless);
`$S` strips the last character of the label even without a trailing newline. Labels over 255 characters are NOT an overflow:
both `fgets` calls are 256-byte bounded; the label is truncated and its tail line is ignored unless it starts with `$` or `\`.
The real overflows are the `$N`/icon ones fixed above (a datastream with 15+ icon fonts or 512+ bytes of font names, or 200+
icon points; the screen's `fontpt[-x]` indexing has no bound either, the print path checks `topinmp`). No LP64 issue found.
Draft revival.md / porting-changelog.md entry (port with the `fad.c` BOUNDS FIX hunks): "fad: bounded the icon-font table
(`inmp`/`fontpt` 15 entries, `iconnamebuf` 512 bytes) and `iconpoints` (200) against oversized datastreams (heap/stack
overrun in `fad__iconnum`/`fad__newpoint`); found while writing the PDF printer for fad; no known file in the tree triggers it." Known text-layer effects as before (a line after an inset starts with a space; the table is drawn
after the text below it in inset-fad-cell).

## Rule deviations
Every Bash call was one plain command, but one build call ran in the wrong directory: after the session's working directory
changed to trunk's `src/ams/demo`, a `make dependInstall` there installed `amsdemo` into `trunk/build/etc` and ran `cui rebuild`
on `trunk/build/.MESSAGES` (touched `install.time`/`install.doc`; no source change). Rebuilt correctly with `make -C` afterwards.

## wdc must run
Review, then `run-printtexttest --bless <fresh dir>`. On screen (Terminal.app):
`revival/tests/print-tests/ez-print-text-gui-test run inset-fad inset-fad-all inset-fad-frames inset-fad-cell fad-doc`
and open `.../out/*-previewed.pdf` beside the window. Do not click inside a window's drawing: that adds to it.
