# Task: PDF printing, phase 4, fad (animation drawings)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`, read it, including the
relink recipe and the GUI deny-rule note): no fossil commits; no
`fossil revert`; never `rm`, never `sed -i`; edit files only with the
file-editing tool (a fixture with significant trailing whitespace may be
written by a generator script you add to the tree); ONE plain command
per Bash call (no `;`, `&&`, `|`, loops or command substitution; to trim
output, redirect to a scratchpad file and read it with the Read tool);
no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; stop and report any permission refusal without
retrying another way; never launch GUI apps; never print to a printer.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process; **complete in coverage**: every kind of fad element
gets a fixture and a check. Look at every page of every PNG yourself.

## Goal

`fadview` (`src/atk/fad/fadv.c`, data `fad.c`/`fad.ch`) prints through
`printdev` the frame the screen shows, as the screen draws it. Today
`fadview__Print` (troff, `fadv.c:1234`, `PrintVec`) writes troff `\D`
lines, boxes and labels for the current frame; that and the screen
drawing code are the specification. Inventory first: vectors (lines),
boxes (`BOXTEST`), labels (`v->label`, in `labelfontname`, e.g.
`andy12b`), icons (`ISICON`: a glyph from one of up to 15 icon fonts,
`fontpt[]`, `inmp[]`), multiple frames (which frame prints: the current
one, as on screen; say what the troff path prints), the picture's size
(`desh`, `ox`/`oy` origin), and anything else the data holds. Icons
come from AUIS icon fonts (`con10`/`con12`, `icon12`, ...), which have
no standard-14 equivalent: decide how to print them (draw the bitmap
glyph as a `printdev_Image` from the screen font if a headless path to
the bitmap exists; otherwise a labelled placeholder box the icon's
size) and stop and ask if neither is clean. Label fonts map to the
standard 14 as clock/zip/timeoday do.

Models: `claude-history/print-phase4-pushbutton-REPORT.md` and
`print-phase4-zip-REPORT.md` (a drawing with labels and placement);
view methods `GetDevPrintInterface("generic")`, `DesiredPrintSize` (no
window: never call `DesiredSize`), `GetPrintOrigin`, `PrintDevRect`,
`PrintDevDoc` for a document that is only a fad. Scale down to fit,
never up.

Known, deferred, do not change: inline insets get the whole column
width and a line after an inset starts with a space (`txtvps.c`;
roadmap "After all target insets print").

## Builds

`fad` is a `.do`: check with `nm -g build/bin/runapp` (from the
checkout root, relative path only) that nothing of fad is static; if
something is, stop and ask. `make dependInstall` in `src/atk/fad`; if a
`.ch` changes, `make clean` there first.

## Tests

- Fixtures in `revival/tests/print-tests/text/`: a fad inline in a
  paragraph (`inset-fad.ez`), a fad covering every element from the
  inventory (`inset-fad-all.ez`), a multi-frame fad, one in a table
  cell, a fad-only document. Model the datastream on the fads in
  `src/contrib/gestures/gtext/README.ez` (10 of them) and `build/help`
  files that hold fads.
- **The `noprint` replacement:** fad was the "can't print" stand-in in
  some fixtures before `noprint` existed; check `check-text.py`,
  `check-cover.py`, the generators and fixtures for any remaining use of
  fad as an unprintable inset and switch those to `noprint`.
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, 0 skipped,
  labels present in the expected font/size and position, line and box
  geometry against an independent reading of the datastream, ink inside
  the inset's box, bytes identical on a second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED), then `--compare` in a fresh dir.
  Goldens are current as of the last commit: expect NEW for your
  fixtures and DIFFERS for documents holding fads (`README.pdf` from the
  gestures README, others): name each and why. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`fad-*.png`).

## Stop once, at the end

Reply in under 25 lines: inventory, how icons print, files changed, what
prints and what doesn't, test results, golden diffs, PNG paths, rule
deviations, and what wdc must run (`ez-print-text-gui-test run
<fixtures>`, then `open .../out/*-previewed.pdf` to compare with the
screen). Draft `revival.md`/`porting-changelog.md` entries for any
genuine old bug, marking the hunks so they can be ported to trunk. Write
`revival/doc/claude-history/print-phase4-fad-REPORT.md` (under 80
lines). If you hit a real design question first, stop and ask it.
