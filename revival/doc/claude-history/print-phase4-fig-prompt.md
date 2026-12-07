# Task: PDF printing, phase 4, figure inset (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`rm -rf`; no `rm` on test output (fresh directory per run, e.g.
`.../scratchpad/ptt-fig1`, `-fig2`); one action per Bash call; file edits
through the file-editing tool, not sed; stop and report any permission
refusal without retrying another way; never print to a printer. Build
log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Be frugal with tokens:** grep and line ranges, not whole files; build
and test output through `tail`/`grep`; short replies.

## Goal

`figview` (`src/atk/figure/figv.c`) prints through `printdev`, so a
figure in text prints instead of a placeholder. Design section 7.1
(`revival/doc/pdf-printing-design.md`, the `figview` row): 8.0's
`/Users/wdc/src/AUIS/andrew-8.0/atk/figure/figview.C:2595-2967`
(read-only) is the model. 6.3.1's figobjs already write PostScript in
`PrintObject(struct figview *v, FILE *file, char *prefix)`
(`figobj.ch:99`); give them a **new** method (e.g.
`PrintDevObject(struct figview *v, struct printdev *d)`) rather than
changing `PrintObject`'s signature, and implement it for each figobj
class: `figoell`, `figogrp`, `figoins`, `figoplin`, `figorect`,
`figorrec`, `figospli`, `figotext`. Keep the troff path working.

View methods, modelled on `imagev`/`spread` (grep `PrintDevRect` in
`src/atk/image/imagev.c`, `src/atk/table/print.c`):
`GetDevPrintInterface("generic")`, `DesiredPrintSize` (no window: never
call `DesiredSize`), `PrintDevRect`. Figure coordinates to points as 8.0
does; scale down to fit the width offered, never up, never clip.
Line widths, dashes, fills/shades, arrowheads, rounded corners, splines
(as Bézier curves if `printdev` has curveto; else flatten), text in
standard-14 fonts via `printfont` (map figure fonts the way `txtvps.c`
does). Inset objects (`figoins`): print the inner view if it answers
"generic", else a placeholder, counted through the "printinsetsskipped"
property on the figure's data object, reset at the start of each
`PrintDevRect`, the way `src/atk/table/print.c` does (`txtvps.c` adds
child counts).

## Builds

All figure classes are dynamic `.do`s (`src/atk/figure/Imakefile`).
Adding a method to `figobj.ch` changes every subclass: rebuild the whole
`src/atk/figure` directory (delete its stale `.o`/`.eh`/`.ih` first, then
`make dependInstall` there). No `.ch` outside `src/atk/figure` names
figobj. If anything statically linked (text, print, printdev, view)
would need to change, stop and ask first.

## Tests (minimal)

One fixture `revival/tests/print-tests/text/inset-fig.ez`: a short
paragraph with one figure holding a rectangle, rounded rectangle,
ellipse, polyline with an arrow, spline, text and a dashed line (copy a
figure from an existing document in the tree if one fits; keep it
small). Add to `run-printtexttest` and `check-text.py`: valid PDF/PS, 0
skipped insets, the figure's text present, the figure inside the
margins. Run the suite once at the end (output through `tail -3`): ALL
PASSED. One PNG at 100 dpi: `scratchpad/png/inset-fig-1.png`.

## Stop once, at the end

Reply in under 25 lines: files changed, what is drawn and what is not,
test result, PNG path, anything wdc must run, open questions. Write a
short `revival/doc/claude-history/print-phase4-fig-REPORT.md` (under 60
lines). If you hit a real design question first, stop and ask it.
