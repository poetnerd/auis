# Task: PDF printing, phase 5, session A: ezprint on the PDF path, mail fixtures

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps; stop and report any
permission refusal without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Never print to a printer.** Run `ezprint` only with `HOME` set to a
fresh scratch directory whose `preferences` file sets the print and
preview commands to something harmless that copies the PDF into the
scratchpad (find the preference names in `src/atk/support/print.c`,
e.g. `PDFPrintCommand`, `PDFPreviewCommand`, `PrintMethod`). Before
the first run, show in your notes that the command resolves to your
copy command, not `lpr`. Never run `messages` or `sendmessage`. Never
use wdc's real HOME, `~/preferences` or `~/.ezinit`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Read `revival/doc/claude-history/print-phase5-mail-SURVEY.md`
and the decisions in `revival/doc/pdf-printing-design.md` section 8,
"Phase 5", first.

## 1. ezprint on the PDF path

`src/atk/ezprint/ezprinta.c` still forces troff (its private mode
constants; print.c takes the PDF path only for modes 2-5). Make
printing use `print_PRINTAUTO` and `-p` use `print_PREVIEWAUTO`, so
ezprint follows the `PrintMethod` preference exactly as ez's File >
Print does (decision 1); keep `-t`/`-troff` as the explicit troff
mode. Keep `-z` (delete the source after the PDF is written), `-o`,
`-P`/`-S` (printer name: check how print.c passes it to the PDF print
command, `LPDEST`/`PRINTER`), `-q`. `make install` in `src/atk/ezprint`
(ezprint is a link to runapp; if anything static changes, stop and ask
wdc for the relink with the exact command).

Checks (scratch HOME, harmless commands): `ezprint` and `ezprint -p`
on an `.ez` fixture each produce a valid PDF (Ghostscript reads it);
with `-z` the source copy is gone afterwards and the PDF is intact;
`-t` still takes the troff path (it may fail for lack of troff: that
is fine, report what it does).

## 2. Mail-message fixtures and a print check

A printed message reaches ezprint as what `MS_PrintMessage`
(`src/ams/libs/ms/msprint.c`) writes: the message wrapped in
`\begindata{text822,...}` with Printed-For/From/Date lines. Add three
fixtures in `revival/tests/print-tests/text/`, written as msprint
writes them: a plain message, a MIME multipart (text plus an HTML or
second text part), and one with many minor headers. Use only
synthetic content (made-up names at example.com; nothing from real
mail). Add them to `run-printtexttest` and a `printcheck/mail.py`:
valid output, key headers (From, To, Subject, Date) present once, the
body text present, minor headers where text822 puts them today (report
where: footnote or small text; decision 2 wants key headers in the
body and minor ones in a footnote, so say whether today's output
already matches), bytes identical on a second run. If `text822` needs
a fix to print at all headless, make it (`make install` in
`src/atkams/messages/lib`) and report it.

## Tests

- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: NEW for
  yours, no DIFFERS expected (name any with a reason). Do not `--bless`.
- 100 dpi PNGs of each mail fixture into `scratchpad/png/` (prefix
  `p5a-`).

## Stop at the end

Reply in under 20 lines: what changed in ezprint, how the printer
name reaches the PDF command, the -z and -p results, the mail fixtures
and what the headers look like today against decision 2, test
results, PNG paths, whether a relink is needed, rule deviations.
Write `revival/doc/claude-history/print-phase5-ezprint-REPORT.md`
(under 60 lines) and `print-phase5-ezprint-session.diff` in the
checkout root.
