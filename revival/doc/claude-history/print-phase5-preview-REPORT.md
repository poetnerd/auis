# Phase 5 session C: sendmessage "Show as it will look" (2026-12-12)

Status: done, stopped. No commits. Diff: `print-phase5-preview-session.diff`
(fossil diff of 4 tracked files, plus the new fixture appended).

## How it works
- `sendaux.c`: `PrevQVec` is now Cancel / Show as it will look / Show with
  formatting removed / Show with raw formatting information. New
  `PREVIEW_FORMATTED 3` (old codes 0-2 unchanged); `DoPreview(sm, code)`
  maps the menu answer, or a direct code, to a kind. The formatted kind
  writes the draft exactly as the raw kind does (WriteOneFile, version 12:
  headers + datastream body), then the new static `WrapAsText822()` copies
  it into a second tmp file between `\begindata{text822, <time>}` and
  `\enddata{text822, <time>}` and renames that over the draft, so
  `ezprint -p -z <draft>` reads it as text822 (key headers bold at the top,
  other headers in the footnote, body formatted, insets drawn) and `-z`
  still deletes one file. No message server involved. On failure it says
  "Cannot prepare the formatted preview." and removes the draft.
- Printed-* lines: left out. They describe a print job (who printed it,
  the source file, when), not the message; for a preview, Printed-From
  would be a meaningless /tmp name, and the recipient's own print adds
  their own. Without them the preview is what the recipient sees on
  screen, and what they print minus those three footnote lines.
- No proc or menu names a PREVIEW_* code (only `sendmessage-preview` ->
  `BSSM_Preview` -> PREVIEW_ASK), so no new proc was added; C callers can
  pass PREVIEW_FORMATTED to DoPreview.
- Menu label "Preview Non-Andrew" -> "Preview" (it no longer is only
  non-Andrew), proc doc string and `sendmsg.help` entry updated to match.
- Old choices: same WriteOneFile arguments (version 0 + unscribe for
  "removed", 12 for raw; TrustDelivery still 1 only for a direct
  PREVIEW_UNSCRIBE call), same ezprint command.

## Files
- `src/atkams/messages/lib/sendaux.c` (compiles; only the usual
  class_Lookup prototype warnings). `make install` there: sendmsg.do
  (dynamic) rebuilt, installed, indexed. Not in runapp (`nm -g` shows no
  sendmessage symbols): no relink needed.
- `src/atkams/messages/doc/sendmsg.help` (installed with `make install`).
- `revival/tests/print-tests/text/draft-formatted` (new): v12 draft, To,
  Subject, empty CC, `\bold{round}`, `\italic{clear}`, inline eq inset.
- `run-ezprinttest`: preview runs now formatted/raw/unscribed; the
  formatted draft is wrapped as WrapAsText822 wraps it; a `keep` file in
  each run dir proves `-z` deletes only the draft.
- `printcheck/mail.py`: `font_spans()`, `preview_formatted()`.

## Tests
- `run-ezprinttest scratchpad/p5c2`: ALL PASSED. preview-formatted: one
  PDF via the preview command, To/Subject lines as headers before the body,
  no `\`/begindata/eqview in the text, "round" Times-Bold, "clear"
  Times-Italic, eq drawn in line (x y r italic, 10pt superscript 2s,
  Symbol + =), only the draft deleted. Raw and unscribed unchanged.
- `run-printtexttest --compare scratchpad/p5c-r1`: ALL PASSED, every PDF
  matches its golden copy. Not blessed.
- PNG: scratchpad/png/p5c-preview-formatted-1.png.

## Notes
- An empty `CC:` in the draft prints as a bare key header in the preview.
- Each run still leaves its preview PDFs in /tmp (viewer's file, by design).
