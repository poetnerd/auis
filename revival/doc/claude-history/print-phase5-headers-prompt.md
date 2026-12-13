# Task: phase 5, session H: key headers only, by default, on paper and on screen

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps (no `messages`,
`sendmessage`, `htmlprv`); never print to a printer (use
`revival/tests/print-tests/run-ezprinttest`'s safe setup for any
ezprint run); stop and report any permission refusal without retrying
another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**The tree holds uncommitted work from session G** (Preview in
messages: `ams.h`, `msprint.c`, `cuilib.c`, `captions.*`, `capaux.c`,
`messages.c`, `msgs.help`, `msgproc.help`, `run-ezprinttest`,
`printcheck/mail.py`, `msprintdrv.c`). Leave it alone; where you edit
the same files, keep its edits.

**If you change any `.ch`:** its `_VERSION` changes, and this tree does
not track `.ih` dependencies. `grep -rl "<class>.ih" --include=*.c src`,
`touch` those sources, `make install` in each directory, and check
every installed `.do` is newer than the `.ih`.

**Cost matters.** Read by `grep -n` and line ranges.

## Goal (wdc, 2026-12-13)

Mail today carries dozens of headers. By default, show and print only
the key headers (`messages.keyheaders`, default
`From:Date:Subject:To:CC:ReSent-From:ReSent-To`, `amsutil.c:144`);
keep a documented preference to bring the rest back, on paper and on
screen separately.

1. **Print and Preview:** `printminorheaders` (`text822.c:240`)
   defaults to FALSE. Its effect: no minor headers and no header
   footnote. The Printed-For/From/Date lines written by `msprint.c` are
   minor headers and go too (wdc's decision, replacing decision 2's
   "Printed lines stay"); check they really disappear, including in
   sendmessage's "Show as it will look".
2. **Screen:** a new switch, e.g. `showminorheaders`, default FALSE,
   read once like the others (`text822.c` around line 239), which
   controls whether the screen path (`IsReallyTextObject`,
   `text822.c` around lines 420-425 and the minor-header insertion
   near 575) adds the minor headers. Key headers unchanged. Make sure
   "show all headers" style commands that set `DisplayAllHeaders`
   still show everything. Do not break sendmessage's header editing
   (`AuxHeadText`, `SendHeadsArray`).
3. **Documentation:** in `messages`' help (`src/atkams/messages/doc/`,
   where preferences are listed), document `PrintMinorHeaders`,
   `ShowMinorHeaders`, `UseFootnote` and `messages.KeyHeaders`, each
   with its default and an example line for the preferences file
   (`*.PrintMinorHeaders: yes` to get the old printed form back).
   Update `revival/doc/pdf-printing-design.md` decision 2 (section 8,
   "Phase 5") to say what changed and why.

## Tests

- `printcheck/mail.py`: with defaults, the mail fixtures print key
  headers only, no footnote, no Printed-* lines; a run with
  `PrintMinorHeaders: yes` in the scratch preferences gives today's
  footnote form (add that run to `run-printtexttest`, like its other
  preference runs).
- A headless check of the screen path if the test driver can build the
  message as the screen does (`IsReallyTextObject`); otherwise say how
  wdc should check it on screen.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: name every
  DIFFERS (expected: the mail fixtures, the draft preview, and the help
  documents whose text you change). Do not `--bless`.
- `run-ezprinttest` ALL PASSED.
- 100 dpi PNG of one mail fixture, before-and-after, into
  `scratchpad/png/` (prefix `p5h-`).
- Say whether anything static in runapp changed; if so, stop at the end
  and ask wdc for the relink with the exact command.

## Stop at the end

Reply in under 15 lines: what each default now does, the preference
names and how to restore the old forms, files changed, test results,
DIFFERS list, PNG paths, what wdc should check on screen, relink or
not, rule deviations. Write
`revival/doc/claude-history/print-phase5-headers-REPORT.md` (under 40
lines) and `print-phase5-headers-session.diff` in the checkout root.
