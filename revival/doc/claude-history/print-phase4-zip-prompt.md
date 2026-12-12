# Task: PDF printing, phase 4, zip inset (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`rm -rf`; no `rm` on test output (fresh directory per run, e.g.
`.../scratchpad/ptt-zip1`, `-zip2`); one action per Bash call; file edits
through the file-editing tool, not sed; stop and report any permission
refusal without retrying another way; never print to a printer. Build
log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Be frugal with tokens:** grep and line ranges, not whole files; build
and test output through `tail`/`grep`; short replies.

## Goal

`zipview` (`src/contrib/zip/lib/`) prints through `printdev`, so a zip
drawing in text prints instead of a placeholder. Design section 7.1
(`revival/doc/pdf-printing-design.md:274`): rewrite `zipprint.c` onto
`printdev`; it is the closest thing to a drawing API already.

Recommended approach (confirm it holds after a quick look): the 14 zip
object classes (`zipo*.c`) already draw through `zipprint`'s primitives
(`zipprint.ch:78-96`: `Move_To`, `Draw_To`, `Draw_Line`,
`Draw_Rectangle`, `Draw_Circle`, `Draw_Ellipse`, `Draw_Arc`, `Arc_To`,
`Fill_Trapezoid`, `Draw_String`, `Set_Line_Width`, `Set_Shade`,
`Change_Font`, `Close_Path`, ...). Give `zipprint` a printdev mode (a
`struct printdev *` field; when set, each primitive calls `printdev`
instead of writing PostScript/troff text), so the object classes need no
change. Keep the troff path working.

View methods on `zipview`, modelled on the figure's (grep `PrintDevRect`
in `src/atk/figure/figv.c`): `GetDevPrintInterface("generic")`,
`DesiredPrintSize` (no window: never call `DesiredSize`), `PrintDevRect`.
Coordinates to points the way `zipprint` maps them for PostScript; scale
down to fit, never up. Fonts: map to the standard 14 via `printfont` the
way the figure code does. Arrows (`zipoarrw.c`) and symbols
(`ziposym.c`): draw them; if a symbol library can't be drawn, a small
placeholder is fine (say so). Embedded objects (`zipoimbd.c`): print the
inner view if it answers "generic", else a placeholder counted through
the "printinsetsskipped" property the way `src/atk/table/print.c` and the
figure code do.

## Builds

Zip is dynamic (`src/contrib/zip/lib/Imakefile`: `zip.do`, `zipv.do`,
...); check which `.do` holds `zipprint`. Adding a data field or method
to `zipprint.ch`/`zipv.ch`: find every includer and subclass, delete the
stale `.o`/`.eh`/`.ih`, `make dependInstall` in `src/contrib/zip/lib`
(and any other directory that includes them). If anything statically
linked (text, print, printdev, view) would need to change, stop and ask.

## Tests (minimal)

`skip.ez` and `inset-mixed.ez` use a zip inset as the "can't print"
case. Once zip prints, switch them to another inset that still can't
(e.g. an aptv-family inset such as `chart` or `org`, or `calc`; copy one
from a document in the tree), and update the matching checks in
`check-text.py`. New fixture `revival/tests/print-tests/text/inset-zip.ez`:
a short paragraph with one zip drawing holding lines, a rectangle, a
circle/ellipse, an arrow, a caption/text (copy the zip from `skip.ez` or
`revival/testing.ez` if it fits). Checks: valid PDF/PS, 0 skipped
insets, the zip's text present, inside the margins. Run the suite once at
the end (output through `tail -3`): ALL PASSED. One PNG at 100 dpi:
`scratchpad/png/inset-zip-1.png`.

## Stop once, at the end

Reply in under 25 lines: approach confirmed or changed, files changed,
what is drawn and what is not, test result, PNG path, anything wdc must
run, open questions. Write a short
`revival/doc/claude-history/print-phase4-zip-REPORT.md` (under 60
lines). If you hit a real design question first, stop and ask it.
