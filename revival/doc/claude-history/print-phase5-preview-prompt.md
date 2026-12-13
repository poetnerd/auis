# Task: PDF printing, phase 5, session C: sendmessage "Show as it will look"

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps; stop and report any
permission refusal without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Never print to a printer.** Use session B's safe setup exactly
(`revival/doc/claude-history/print-phase5-printall-REPORT.md` and
`revival/tests/print-tests/run-ezprinttest`): scratch HOME under 100
characters, copy commands in its `preferences`, stub `lpr`/`open`
first on PATH. Never run `messages` or `sendmessage`; never use wdc's
real HOME, `~/preferences` or `~/.ezinit`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Extend `run-ezprinttest` rather than writing a new harness.

## Goal (wdc's decision, 2026-12-12)

sendmessage's Preview (`src/atkams/messages/lib/sendaux.c`,
`PrevQVec`, `DoPreview`, around lines 450-530) offers only "Show with
formatting removed" and "Show with raw formatting information"; the
second prints the draft file literally (headers and `\begindata`
markup). Add a third choice, **"Show as it will look"**, listed first
after Cancel, that previews the draft as a received message prints:
key headers, then the formatted body (styles, insets), through the
same text822 path `messages` Print uses (`MS_PrintMessage` in
`src/ams/libs/ms/msprint.c` wraps the message in
`\begindata{text822,...}` with Printed-* lines; for a preview, decide
whether the Printed-* lines belong, and say why). Keep the two old
choices working as now. Add a `PREVIEW_*` code for it so any key
binding or proc can ask for it directly, as the others can; check
whether `messages.c`/`sendmessage` procs or menus name the codes, and
add a matching proc if the pattern exists.

Find the least code: ideally write the draft the way the "raw" choice
does and wrap it (or name it) so ezprint reads it as text822. Do not
start the message server for it (session A removed that from text822).

## Tests

- A synthetic draft fixture with styles (bold, italic) and one inset
  (e.g. a small table or eq) under `revival/tests/print-tests/text/`.
- `run-ezprinttest`: the new choice's command vector on that draft
  gives one PDF through the preview command, To/Subject printed as
  headers, the body text rendered (no `\bold{` or `\begindata` in the
  PDF text), bold and italic fonts used, the inset drawn, `-z` deletes
  only the draft; the two old choices unchanged.
- `run-printtexttest` ALL PASSED; `--compare`: no DIFFERS expected.
  Do not `--bless`.
- 100 dpi PNG of the new preview into `scratchpad/png/` (prefix `p5c-`).
- Say whether anything static in runapp changed; if so, stop at the
  end and ask wdc for the relink with the exact command.

## Stop at the end

Reply in under 15 lines: how the choice works, Printed-* decision,
files changed, test results, PNG path, relink needed or not, rule
deviations. Write
`revival/doc/claude-history/print-phase5-preview-REPORT.md` (under 50
lines) and `print-phase5-preview-session.diff` in the checkout root.
