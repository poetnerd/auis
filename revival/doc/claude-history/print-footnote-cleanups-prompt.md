# Task: three footnote cleanups (notes and fnotes)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm -rf`; no `rm` on test output or on a
shell-variable path (fresh output directory per run); one plain command
per Bash call; no parallel builds; file edits through the file-editing
tool; stop and report any permission refusal without retrying another
way; never print to a printer. Build log:
`/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Lean in process; short replies. The note work
(`claude-history/print-phase4-note-REPORT.md`) and the justify fix
(`print-justify-flake-REPORT.md`) are uncommitted in the tree; build on
them.

## The three fixes

1. **Adjacent marks.** Two footnote marks side by side in the body
   (`inset-note-many.ez`: "together³⁴") read as one number. Separate
   adjacent marks with a raised comma ("³,⁴", the usual typesetting
   convention), for notes and fnotes alike, in the body only (the marks
   at the foot are each at the start of their own note). Only when the
   marks are truly adjacent (no characters, including spaces, between
   them). Find where `txtvps.c` makes the mark word (`case
   textview_Footnote`, ~1171, `MagicFootnoteStyle`).
2. **Count the non-text note.** A note whose child is not text prints
   "[This note is not text and cannot be printed]" but is not counted in
   the "N insets could not be printed" message. Count it (the same
   counter the placeholders use, the "printinsetsskipped" property), so
   the print message says so. Update `inset-note-nontext`'s expected
   count in `check-text.py`, `ez-print-text-gui-test` (`steps()`
   message lines, which must say "(1 inset could not be printed)"), and
   anywhere else.
3. **Bold stand-in.** In `inset-note-nontext`, the bracketed stand-in
   line comes out bold; only the title ("Table:") should be. The body
   string seems to inherit the title's style. Print it in the footnote
   body style.

## Tests

- Extend `check-text.py`: the comma between adjacent marks (and none
  between marks that have a space between them), the skipped count for
  nontext, and the stand-in in a non-bold font.
- Add an fnote pair side by side to an existing fixture (e.g. `notes.ez`
  if it doesn't change other goldens needlessly; otherwise in
  `inset-note-many.ez`).
- Rebuild `src/atk/text` (`make dependInstall`), plus annot if touched;
  txtvps is static in runapp, so wdc must relink: say so.
- `run-printtexttest --compare <fresh dir>`: ALL PASSED, and list the
  goldens that differ. Expected: testing.pdf, ezscan.pdf (earlier work),
  the NEW note and justify fixtures, and any fixture with adjacent
  marks. Explain any other. Do not `--bless`.
- PNGs (100 dpi) of `inset-note-many` and `inset-note-nontext` into
  `scratchpad/png/` (`fix-*.png`).

## Stop once, at the end

Reply in under 15 lines: what changed (file:line) for each fix, test
results, goldens that differ, PNG paths, what wdc must run. Append a
short section to `revival/doc/claude-history/print-phase4-note-REPORT.md`.
