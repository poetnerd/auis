# Phase 5 session B: Print All as one job; sendmessage Preview (2026-12-12)

Status: done, stopped. No commits. Diff: `print-phase5-printall-session.diff`
(fossil diff of 3 tracked files, plus the 3 new untracked files appended).

## One job (decision 3)
- `ezprinta.c`: when the mode is print or preview and `PrintMethod` is not
  `troff`, each file is read and added to one open PDF job
  (`print_BeginJob` on the first file, `view_PrintDevDoc` per file,
  `print_EndJob` and one `print_ProcessPDF` at the end). Each document's
  first `print_NewPage` ends the previous one's last page, so every file
  starts on a new page. The job is named by `-o` (else the first file); its
  paper options come from the first file's view. A change of mode, printer
  (`-S`/`-P`) or `-a` args between files ends the job and starts another.
- Page numbers: textview numbers each document's pages itself, so each
  message is 1..n. No special handling needed.
- Errors: a missing/unlockable file is reported and skipped, as before. A
  file whose `dataobject_Read` fails (new check, PDF job path only) is
  reported and, with `-z`, renamed `PrintErr.N`; the rest still print. If the
  PDF cannot be written or the command fails, every file in the job is
  renamed. A file that added no pages goes through `print_ProcessView` alone
  afterwards, so the `auto` troff fallback still applies. `-z` deletes each
  source only after the command has run; files stay open and locked until
  then. Rename code factored into `PrintFailed()`; it now uses `.` when the
  name has no directory (it built `file/PrintErr.N` before).
- `-t` (troff) and `-i` unchanged, per file.
- `msprint.c`: already one ezprint call per queue, but in readdir order,
  which on APFS is scrambled (checked: .10, .11, .3, ...). It now collects the
  queue names and sorts them by pid and count, so messages print in the order
  they were asked for.
- Binaries: ezprinta.do (dynamic); msprint.c is in libmssrv.a, relinked into
  amsn.do and cuin (`make install` in ams/libs/ms, atkams/messages/lib,
  ams/msclients/cui). Nothing static in runapp changed: no relink. vui, nns,
  imapsync and ams/ms also link libmssrv; not rebuilt (next full build).

## Preview (decision 4)
No code change needed: `ezprint -p -z <draft>` already gets PDF preview from
session A. Tested with the vector DoPreview builds on synthetic drafts as
WriteOneFile writes them: `text/draft-raw` (version 12: X-BE2 headers, raw
datastream body) and `text/draft-unscribed` (headers + plain text, as after
ProduceUnscribedVersion). Both reach the preview command once; `-z` deletes
only the draft; the /tmp PDF handed to the viewer stays (open preview
temp-file item). Note: the "raw formatting" choice prints the datastream
markup literally (`\bold{draft}`), which is what its label and the menu
("how a message will look to non-Andrew users") describe. If decision 4's
"formatted" means rendered, that is a new feature (wrap the draft as text822
or read the body as a datastream); not done.

## Tests
- New `revival/tests/print-tests/run-ezprinttest outdir` (header documents
  it): scratch HOME (<=99 chars, enforced), copy-command preferences, stub
  lpr/open, then runs job / errors / preview and checks them with new
  `ezprint-job`, `ezprint-errors`, `ezprint-preview` runs in
  printcheck/mail.py: one PDF, command run once (PRINTER=testq), queue
  emptied, no /tmp leftover; footers restart at 1 per message; each
  message's Date heads a new page, Subject on its first page, no text of the
  previous message there; every section passes the standalone mail layout
  checks; missing + unreadable file reported, unreadable renamed PrintErr.1.
  142 checks, ALL PASSED (fresh dirs e2, e3, e4).
- `run-printtexttest --compare scratchpad/r5b`: ALL PASSED, every PDF
  matches its golden copy. Not blessed.
- PNGs: scratchpad/png/p5b-job-{1,2,3}.png, p5b-preview-raw-1.png,
  p5b-preview-unscribed-1.png.

## Deviations
Each test run leaves two preview PDFs in /tmp (the viewer's file, by design).
