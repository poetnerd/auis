# Task: PDF printing, phase 5 (mail): step 1, survey and plan

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; never launch GUI
apps; stop and report any permission refusal without retrying another
way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Never print to a printer.** Mail printing ends in `lpr` or a spool
directory. Do not run `ezprint`, `messages`, `sendmessage` or anything
that reaches `lpr` with wdc's real HOME, and do not run them at all in
this step. Reading code only.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. This step writes no code.

## Phase 5 scope (revival/doc/pdf-printing-design.md, section 8)

1. messages "Print" (this message) and "Print All"/marked messages
   through `ezprint`'s PDF path;
2. sendmessage "Preview";
3. the text822 header trimming when printing;
4. the in-memory lset options the HTML mail renderer sets (radius,
   border, shrinkwidth, toporigin; see `src/atk/adew/lset.ch`,
   `src/atk/adew/lsetv.c`'s print code, and where `htmlatk.c` sets
   them), which print ignores today.

## What to find out

- **The print chain today.** `captions__PrintVisibleMessage`
  (`src/atkams/messages/lib/capaux.c`), `MARKACTION_PRINT`,
  `MS_PrintMessage` (`src/ams/libs/ms/msprint.c`: writes files into
  the home dir with a prefix, then execs `$ANDREWDIR/bin/ezprint -o
  ...`), `BSM_SetPrinter`. Which file format does the message reach
  ezprint in (the text822 datastream? plain?), and does print go through
  text822 (so headers are trimmed) or plain text?
- **ezprint** (`src/atk/ezprint/ezprinta.c`): is it built and installed
  (`build/bin/ezprint`)? Does it already reach the PDF path through
  `print_ProcessView` with the phase 0-2 print settings (the PDF print
  and preview commands and preferences), or does it still force troff
  (`-troff`, `TROFF`, `txttroff`)? What does `-preview` do?
- **sendmessage Preview** (`src/atkams/messages/lib/sendaux.c` around
  line 480: writes a temp file, execs `ezprint` with
  `PreviewCmdVector`). What the vector holds and what it would take to
  open a PDF preview instead (the `PDFPreviewCommand` preference).
- **text822 headers**: `PrintMinorHeaders`/`printminorheaders` and how
  the screen trims headers; what a printed message should show.
- **HTML lset options**: how each of the four is drawn on screen, and
  what printing each needs in `lsetv.c` (`DrawNode`, `AdewPrintChild`).
- **Tests**: how a headless test can print a stored message and an
  HTML mail without the messages GUI and without a printer (e.g. a
  text822 object read from a fixture by the print test driver
  `src/atk/printdev/printtexttest.c`, or `htmlatktest`). Existing mail
  fixtures: `revival/tests/` (scrubbed; never add unscrubbed mail).

## Stop at the end of this step

Write `revival/doc/claude-history/print-phase5-mail-SURVEY.md` (under
80 lines): what each path does today, a proposed plan split into small
sessions (each with its files, fixtures, checks and whether a runapp
relink is needed), and a short list of **decisions for wdc** (for
example: should "Print" from messages send a PDF to `lpr` as File >
Print does, which headers a printed message shows, what Preview opens).
Reply in under 20 lines with the same, ending with the decisions.
