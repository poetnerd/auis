# Task: PDF printing, phase 5, session B: Print All as one job; sendmessage Preview

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps; stop and report any
permission refusal without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Never print to a printer.** Follow session A's safety setup exactly
(`revival/doc/claude-history/print-phase5-ezprint-REPORT.md`): a fresh
scratch HOME **under 100 characters** whose `preferences` set the PDF
print and preview commands to copy commands into the scratchpad, plus
stub `lpr` and `open` first on PATH. Show the resolved commands before
the first run. Never run `messages` or `sendmessage` (GUI); never use
wdc's real HOME, `~/preferences` or `~/.ezinit`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges. Read session A's report and the phase 5 decisions in
`revival/doc/pdf-printing-design.md` section 8 first.

## 1. Print and Print All: one job (decision 3)

`MS_PrintMessage` (`src/ams/libs/ms/msprint.c`) queues each message as
a `.MS.ToPrint.*` file and runs `ezprint -o ... -z [-S printer] files`;
today ezprint prints each file as its own job. Make one ezprint run
print all its files as **one PDF job**, each file starting on a new
page, then hand that one PDF to the print command once (`print.c` has
the job calls: `print_BeginJob`, `NewPage`, `EndJob`; see how
`ProcessViewPDF` does a single view). Keep: `-z` deletes every source
after the job is written; on failure, the existing `PrintErr.N` rename
of the failed source; the printer name (`-P`/`-S`); troff mode (`-t`)
unchanged, per file as before. A single file is just a one-file job.
Page numbers: each message numbers its own pages from 1 (say what you
chose if that is awkward). Check whether msprint.c needs any change
(e.g. one ezprint call for the whole queue, which it may already do).
Find which binaries `msprint.c` and `ezprinta.c` are linked into; if
anything static in runapp changes, stop once at the end and ask wdc
for the relink with the exact command.

Checks (headless, safe setup): ezprint on the three mail fixtures in
one call yields one PDF with all three messages, each from a new page,
the copy command run once; `-z` removes all three sources; a missing
or bad file in the middle is reported and renamed, and the others
still print.

## 2. sendmessage Preview (decision 4)

`src/atkams/messages/lib/sendaux.c` (around line 480): Preview writes
the draft to a temp file and runs `ezprint -p -z <file>`; with session
A it now opens a PDF. Keep the existing choices (formatted, and the
unformatted/"unscribed" version) and make sure both reach the PDF
preview. Do not run sendmessage: test by running the same command
vector it builds on a draft file written the way `WriteOneFile` writes
it (make a synthetic draft fixture). Confirm `-z` deletes only the
draft after the PDF is written.

## Tests

- A printcheck for the one-job run (page count, each message's
  Subject on the first page of its section, page breaks between
  messages) if the test driver can do it; otherwise a scripted check
  in `run-printtexttest` or a small new script under
  `revival/tests/print-tests/`, documented in its header.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: no
  DIFFERS expected (name any with a reason). Do not `--bless`.
- 100 dpi PNGs of the one-job PDF and a Preview PDF into
  `scratchpad/png/` (prefix `p5b-`).

## Stop at the end

Reply in under 20 lines: how one job works, page numbering, error
handling, the Preview result for both choices, files changed, test
results, PNG paths, whether a relink is needed (exact command), rule
deviations. Write
`revival/doc/claude-history/print-phase5-printall-REPORT.md` (under 60
lines) and `print-phase5-printall-session.diff` in the checkout root.
