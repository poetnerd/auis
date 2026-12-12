# Task: a `noprint` test inset (lean session)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm` at all on test output or with globs (fresh
output directory per run); ONE plain command per Bash call, never
parallel builds, no `cd && rm && make` chains; file edits through the
file-editing tool; stop and report any permission refusal without
retrying another way; never print to a printer. Build log:
`/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Lean in process, complete in coverage.

## Why

The print tests need an inset that cannot print, to exercise the
placeholder box and the skipped-inset count (in text, table cells,
figures, zip drawings). They have borrowed real insets (eq, zip, calc,
now `fad`), each of which stops qualifying once it is ported. wdc asked
for a dedicated test inset that will never implement printing.

## What

A minimal inset `noprint` / `noprintview` that:
- reads and writes a trivial datastream (`\begindata{noprint,N}` ...
  `\enddata{noprint,N}`, with an optional one-line label inside), so a
  fixture can hold one;
- draws on screen as a light box with its label (default "noprint test
  inset"), so wdc can see where it sits;
- does **not** implement `GetDevPrintInterface`, `DesiredPrintSize`,
  `PrintDevRect` or `PrintDevDoc` (the `view` defaults return NULL /
  fall back), and has no troff `Print` either, so it always takes the
  placeholder path; a comment at the top of each file says it must
  never gain print methods;
- answers `DesiredSize` with a fixed modest size (e.g. 120 x 40 px).

Model it on the inset template `src/atk/createinset/null/` (`null.ch`,
`null.c`, `nullv.ch`, `nullv.c`), dropping the print methods nullview
has. Put it in `src/atk/printdev/` (the print test infrastructure),
built and installed as dynamic `.do`s like `printdev.do` there
(`src/atk/printdev/Imakefile`: add to `DOBJS`/`IHFILES`, a
`DynamicObject` line each, `InstallClassFiles`), so `ez` loads it on
screen too. Run `make Makefile` there after the Imakefile change, then
`make dependInstall`. Check the class index has it
(`build/dlib/atk/index`).

## Tests

- Replace `fad` (the current placeholder inset) with `noprint` in
  `skip.ez`, `inset-mixed.ez`, `inset-table-cells.ez`,
  `inset-zip-more.ez`, and in `gen-inset-fig-all.py` and
  `gen-inset-table-all.py` (regenerate `inset-fig-all.ez` and
  `inset-table-all.ez`); update `check-text.py` and `check-cover.py`
  (the placeholder text will read "A noprint inset could not be printed"
  in text, "A noprint inset" in cells/figures/zip); update the `skip`
  entry in `ez-print-text-gui-test`'s `steps()`.
- Keep one `fad` case somewhere only if a test specifically needs fad;
  otherwise no fixture should depend on fad any more.
- Run `run-printtexttest` once (`tail -3`): ALL PASSED.

## Stop once, at the end

Reply in under 20 lines: files added and changed, the datastream form,
test result, and the exact command for wdc to open `skip.ez` on screen to
see the inset (open and look only). Append a short note to the roadmap
entry's "fad is now the test placeholder" sentence (in
`revival/doc/roadmap.md`) saying `noprint` replaces it; write a short
`revival/doc/claude-history/print-noprint-inset-REPORT.md`.
