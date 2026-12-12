# Task: PDF printing, phase 4, image inset (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Follow `revival/doc/sonnet-playbook.md`'s hard rules: no fossil commits,
no `rm -rf`, no `rm` on a shell-variable path, one action per Bash call,
stop and report any permission refusal without retrying another way,
never send anything to a printer. Build logs go to
`/Users/wdc/src/AUIS/postscript/dependInstall.log`.

**Be frugal with tokens.** Read only what you need, with `grep` and
line ranges, not whole files. Pipe build and test output through
`tail`/`grep`. Don't write long reports.

## Goal

`imagev` (`src/atk/image/imagev.c`, `imagev.ch`) prints through
`printdev`, so an image inset in text prints instead of a placeholder
box. Design section 7.1 (`revival/doc/pdf-printing-design.md`, the
`imagev` row): 6.3.1's image already holds decoded pixels, so one
`printdev_Image` call (`src/atk/printdev/printdev.ch:43`) replaces 8.0's
700-line `ips.C`.

Model it on `rasterview`'s implementation (`src/atk/raster/rasterv.ch`
and the print methods in `rastvaux.c`; grep for `PrintDevRect`):
`GetDevPrintInterface("generic")`, `DesiredPrintSize` (no window: never
call `DesiredSize`), `GetPrintOrigin` if needed, `PrintDevRect`. Size: the
image's pixel size at 72 dpi, scaled down to fit the width offered,
never up. Colour images print in colour; flatten anything `printdev`
can't take (check what formats `image` holds and what `printdev_Image`
accepts).

`imagev.do` is dynamic (`src/atk/image/Imakefile`), but `image` itself
is linked into `runapp`. If you change only `imagev`, delete the stale
`.o`/`.eh`/`.ih` after the `.ch` edit and `make dependInstall` in
`src/atk/image`. If you'd need to change `image.ch` or anything static,
stop and ask first.

## Tests (minimal)

- One fixture, `revival/tests/print-tests/text/inset-image.ez`: a short
  paragraph with one small colour image inset (make one from an existing
  image in the tree; keep the file small). Add it to `run-printtexttest`
  and give `check-text.py` only: valid PDF/PS, 0 skipped insets, one
  image drawn inside the margins.
- Run `run-printtexttest` once at the end, output through
  `tail -3`; it must say ALL PASSED. If anything else fails, report it.
- Render one PNG of the fixture at 100 dpi into
  `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/inset-image-1.png`.
- Don't touch the GUI script.

## Stop once, at the end

Then reply in under 25 lines: what changed (files), the size rule, any
format flattening, test result, PNG path, anything wdc must run, and any
open question. Write a short `revival/doc/claude-history/print-phase4-image-REPORT.md`
(under 60 lines) with the same content. If you hit a real design
question before finishing, stop and ask it instead.
