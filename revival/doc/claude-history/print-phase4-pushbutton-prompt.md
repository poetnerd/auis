# Task: PDF printing, phase 4, pushbutton and link

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`, read it, including the
relink recipe and the GUI deny-rule note): no fossil commits; no
`fossil revert`; never `rm`, never `sed -i`; edit files only with the
file-editing tool (a fixture with significant trailing whitespace may be
written by a generator script you add to the tree, as
`gen-inset-clock-all.py` does); ONE plain command per Bash call (no `;`,
`&&`, `|`, no command substitution; to trim output, redirect to a
scratchpad file and read it with the Read tool); no parallel builds;
build log `/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh
output directory per test run; stop and report any permission refusal
without retrying another way; never launch GUI apps; never print to a
printer. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process; **complete in coverage**: every style and option gets a
fixture and a check. Look at every page of every PNG yourself before
reporting.

## Goal

`pushbuttonview` (`src/atk/hyplink/pshbttnv.c`, data `pshbttn.c`) and
its subclass `linkview` (`linkv.c`, data `link.c`) print through
`printdev` as they look on screen: the button in its style (every
`pushbutton_SetStyle` style the view draws: plain text, boxed, 3-D /
motif shading, ... inventory them) with its label in the button's font
and colors, sized as the screen's `DesiredSize` sizes it and placed on
the baseline as `pushbuttonview__GetOrigin` places it (print
equivalent: `GetPrintOrigin`). Colors print as colors (printdev has
`SetRGBColor`/gray; see how table/figure do it). The troff `Print` path
stays working. 8.0 had a PostScript version (`pshbttnv.C:1394-1460`, a
StitchString of the label); this view's own screen drawing is the
specification.

A link is a pushbutton that names a target. Print it as its button
only; a clickable PDF link annotation is a later feature (design doc
`pdf-printing-design.md:132`, "later: Link(rect, url)"): don't add it,
but say in the report what the link view knows (target file/position)
that a future `Link` call would use.

Models: `claude-history/print-phase4-timeoday-REPORT.md` (the most
recent: label text, baseline origin, font mapping via
`printfont_Lookup`, no window in `DesiredPrintSize`) and
`print-phase4-clock-REPORT.md`; view methods
`GetDevPrintInterface("generic")`, `DesiredPrintSize`,
`GetPrintOrigin`, `PrintDevRect`, `PrintDevDoc` for a document that is
only a button.

Known, deferred, do not change: the text layout offers an inline inset
the whole column width, and a line after an inset starts with a space
(`txtvps.c`; roadmap "After all target insets print").

## Step 1: inventory (no edits)

From the four `.c`/`.ch` pairs and their menus/attributes: every style,
font, color, label option (empty label, long label, multi-word), and
how the screen draws each (bevel widths, shadow colors, padding). Every
item needs a fixture.

## Builds

`hyplink` builds `.do`s: check with `nm -g build/bin/runapp` (from the
checkout root, relative path only) that nothing of pushbutton/link is
static; if something is, stop and ask. `make dependInstall` in
`src/atk/hyplink`; if a `.ch` changes, `make clean` there first and
rebuild includers/subclasses (find them).

## Tests

- Fixtures in `revival/tests/print-tests/text/`: a pushbutton inline in
  a paragraph (`inset-pushbutton.ez`), a link inline (`inset-link.ez`),
  every style/font/color variant (`inset-pushbutton-all.ez`, generated
  if needed), one in a table cell, a button-only document. Model the
  datastream on `build/help/linkins.help`, `build/help/pshbttn.help`
  and `build/help/mkbrowse.help` (which hold real links).
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, 0 skipped,
  each label present in the expected font/size, on the text baseline,
  ink (box, bevel) inside the inset's box, colors as specified; bytes
  identical on a second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED), then `--compare` in a fresh dir.
  Goldens are current as of the last commit: expect NEW for your
  fixtures and DIFFERS for documents holding these insets
  (`linkins.pdf`, `mkbrowse.pdf`, `pshbttn.pdf` if it holds one, others):
  name each and why. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`pb-*.png`).

## Stop once, at the end

Reply in under 25 lines: inventory, files changed, what prints and what
doesn't, test results, golden diffs, PNG paths, rule deviations, what a
future PDF `Link` would use, and what wdc must run (the
`ez-print-text-gui-test run <fixtures>` command, then opening
`.../out/*-previewed.pdf` to compare). Draft `revival.md`/
`porting-changelog.md` entries for any genuine old bug, marking the
hunks so they can be ported to trunk separately. Write
`revival/doc/claude-history/print-phase4-pushbutton-REPORT.md` (under
80 lines). If you hit a real design question first, stop and ask it.
