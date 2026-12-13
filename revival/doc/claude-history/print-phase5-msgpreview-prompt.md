# Task: PDF printing, phase 5, session G: Preview in messages

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps (no `messages`,
`sendmessage`, `htmlprv`); stop and report any permission refusal
without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Never print to a printer.** Use the safe setup from
`revival/tests/print-tests/run-ezprinttest` exactly (scratch HOME under
100 characters, copy commands in its `preferences`, stub `lpr`/`open`
first on PATH). Never use wdc's real HOME, `~/preferences`, `~/.ezinit`
or real mail.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Read `revival/doc/claude-history/print-phase5-printall-REPORT.md`
first (how Print and Print All reach ezprint as one job).

## Goal (wdc, 2026-12-13)

`messages` has Print for the current message
(`messages-print-current`, `src/atkams/messages/lib/messages.c` around
line 271, `captions__PrintVisibleMessage` in `capaux.c`) and for marked
messages (`PrintMarked`, `MARKACTION_PRINT`), both ending in
`MS_PrintMessage` (`src/ams/libs/ms/msprint.c`) and one `ezprint` job.
Add **Preview** beside each: the same job, run as `ezprint -p`, so the
PDF opens in the preview command (`PDFPreviewCommand`, `open` on macOS)
and nothing goes to the print command.

- Menu entries next to the two Print entries, same menu masks, named to
  match (e.g. "This Message~30,Preview~42" and the marked-messages
  one); procs `messages-preview-current` and a marked one, so keys can
  be bound. Check the captions view's own menus too, if Print appears
  there.
- Carry the preview choice down the existing path with the least
  change: a flag bit to `MS_PrintMessage` (see its `flags` and how the
  CUI/client side passes them: `cuilib.c`, the `MS_*` stubs, snap and
  nosnap builds) that makes the queue pass `-p` to ezprint. A preview
  must never fall back to printing: if the preview command fails,
  report it and stop.
- A preview job and a print job queued together must not mix: keep
  them separate (e.g. separate queue prefixes or an immediate run).
- Update `messages`' help (`src/atkams/messages/doc/`) where Print is
  described.

## Tests (headless)

- Extend `run-ezprinttest`: drive the queue code the way session B did
  (`MS_PrintMessage`'s queue files and its ezprint call) with the
  preview flag, for one message and for three marked ones: exactly one
  PDF reaches the preview command, none reaches the print command or
  the stub `lpr`; the print path is unchanged; sources deleted as for
  Print.
- `run-printtexttest` ALL PASSED; `--compare`: no DIFFERS expected. Do
  not `--bless`.
- 100 dpi PNG of a previewed three-message job into `scratchpad/png/`
  (prefix `p5g-`).
- Find every binary that links the changed code (`libmssrv.a`, `cuin`,
  `amsn.do`, messages' `.do` files, vui, nns, imapsync); rebuild and
  install the dynamic ones; if anything static in runapp changes, stop
  at the end and ask wdc for the relink with the exact command.

## Stop at the end

Reply in under 15 lines: the menu items and procs, how the flag
travels, how preview and print jobs stay apart, files changed, test
results, PNG path, what wdc should click to try it (and on which
build), relink needed or not, rule deviations. Write
`revival/doc/claude-history/print-phase5-msgpreview-REPORT.md` (under
50 lines) and `print-phase5-msgpreview-session.diff` in the checkout
root.
