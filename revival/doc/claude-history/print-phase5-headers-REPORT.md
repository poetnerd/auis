# Phase 5 session H: key headers only (REPORT)

Status: done, nothing committed. `print-phase5-headers-session.diff` in the checkout root is
`fossil diff` of the whole tree, so it also holds session G's uncommitted Preview work.

## Defaults now
- Print and Preview: `PrintMinorHeaders` default FALSE (was TRUE): key headers only, no minor
  headers, no footnote. Printed-For/From/Date are parsed as minor headers, so they go too; no
  change to `msprint.c` was needed. sendmessage "Show as it will look" goes the same path.
- Screen: new `ShowMinorHeaders`, default FALSE, read once in `text822__InitializeClass`;
  `ReadMessage` uses it as `printminors` when `IsReallyTextObject`. Key headers unchanged.
  `DisplayAllHeaders` goes through the "big" branch and still shows everything. The `AuxHeadText`
  (sendmessage header editing) branch is untouched.
- Restore: `*.PrintMinorHeaders: yes` (printed footnote form; `*.UseFootnote: no` for small type
  above the body), `*.ShowMinorHeaders: yes` (screen), `messages.KeyHeaders: ...` (key list).

## Files changed (this session)
- `src/atkams/messages/lib/text822.c` (built: `make install` there, log in dependInstall.log)
- `src/atkams/messages/doc/msgs.help` (new paragraph in "Preferences and Options")
- `revival/doc/pdf-printing-design.md` (section 8, decision 2)
- `revival/tests/print-tests/printcheck/mail.py`, `run-printtexttest` (new `mail-minors` run,
  with `*.PrintMinorHeaders: yes` in a scratch HOME; defaults checked in `mail_layout`; the
  formatted draft preview checks no minor/Printed lines)

## Tests
- `run-printtexttest --compare` (scratchpad `p5h-run1`): ALL PASSED, 0 failures.
  DIFFERS: mail-plain, mail-mime, mail-headers, msgs (the help text changed). Not blessed.
- `run-ezprinttest`: ALL PASSED (job, errors, preview, msgpreview all on the new defaults).
- Screen path: no headless driver builds a message with `IsReallyTextObject` TRUE
  (`htmlatktest` does not link text822), so not checked headless.
- PNGs (100 dpi): `scratchpad/png/p5h-mail-plain-before.png` (golden) and `...-after.png`.

## wdc on screen
Open a message in messages: only From/Date/Subject/To/CC headers show at the top. With
`*.ShowMinorHeaders: yes` in the preferences file, the small-type minor headers return. The
Show All Headers command shows everything either way. Open a sendmessage window and check the
header edit area is unchanged.

## Relink
Nothing static in runapp changed (text822 is `text822.do`, installed). No relink. No `.ch` changed.
