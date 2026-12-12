# noprint test inset: report

Added a dedicated inset that can never print, so the print tests always
take the placeholder path regardless of which real insets get ported.

- New in `src/atk/printdev/`: `noprint.ch/.c` (data object), `noprintv.ch/.c`
  (view), built as dynamic `noprint.do` / `noprintv.do` (Imakefile: DOBJS,
  IHFILES, two DynamicObject lines). Class index has `noprint` and
  `noprintview`. The files carry a comment that they must never gain print
  methods; the view has none (no GetDevPrintInterface, DesiredPrintSize,
  PrintDevRect, PrintDevDoc, Print).
- Datastream: `\begindata{noprint,N}` / optional one-line label /
  `\enddata{noprint,N}`; default label "noprint test inset". Screen: light
  gray box with the label, fixed 120 x 40 desired size.
- Tests: `fad` replaced by `noprint` in skip.ez, inset-mixed.ez,
  inset-table-cells.ez, inset-zip-more.ez, the two gen-inset-*.py (and
  regenerated inset-fig-all.ez, inset-table-all.ez), check-text.py,
  check-cover.py, ez-print-text-gui-test. No fixture uses fad now.
- `run-printtexttest`: ALL PASSED, 0 failures.
- Roadmap sentence about fad updated.
