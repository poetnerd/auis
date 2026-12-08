# Task: harden trunk's `print.c` (the troff print path)

Work in `/Users/wdc/src/AUIS/trunk/`. The `postscript` branch at
`/Users/wdc/src/AUIS/postscript/` is read-only reference. Hard rules
(`revival/doc/sonnet-playbook.md`): no fossil commits; no `fossil
revert`; no `rm`; ONE plain command per Bash call, no parallel builds;
file edits through the file-editing tool; stop and report any permission
refusal without retrying another way; **never send anything to a
printer** (tests use a scratch `HOME` whose preferences set
`PrintCommand`/`PreviewCommand` to commands that only copy files). Build
log: `/Users/wdc/src/AUIS/trunk/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Lean in process, complete in coverage.

## Why

Phase 0 of the PDF work rewrote the job-control parts of
`src/atk/support/print.c` on the branch: see
`/Users/wdc/src/AUIS/postscript/revival/doc/claude-history/print-phase0-REPORT.md`
and the hazards list at the end of section 6 of
`/Users/wdc/src/AUIS/postscript/revival/doc/pdf-printing-design.md`.
Trunk still prints through the old code. The `execlp` sentinel,
`_exit(127)` and `rgb.txt` paths are already ported (trunk `1600f4b9d6`);
the rest was interleaved with the branch's new PDF job API and wasn't.

## Scope

Port to trunk, **without** the PDF job API, PDF commands or new
preferences (`PDFPrintCommand`, `PrintMethod`, ...):
- format-string safety (user-controlled names never used as a format);
- bounded string building (the branch's `AppendStr`/`InsertStr`/
  `ExpandFormat`/`SanitizeName`/bounded `shove`, or equivalents);
- temp files via `mkstemps` instead of predictable names (TOCTOU);
- the `wait(0)` loop replaced by the branch's `RunShell` double fork, so
  no zombies and no reaping of unrelated children;
- a forked job always removes its temp file, even with a
  profile-supplied command;
- `SetPrinterType` and anything else the phase 0 report lists as fixed
  in the troff path.

Compare with the branch's `print.c`, keep trunk's behaviour otherwise
identical (same troff pipeline, same preferences, same messages).
`atk/support` holds `print.do` (dynamic); check whether anything in
`libsupport.a` that `runapp` links changes, and if so list the relink as
a step for wdc.

## Tests

The troff path needs `troff`/`groff` on PATH to run fully; check
(`which groff troff`). Either way, test what can be tested headlessly:
build cleanly; a small driver or `ezprint`-style run under a scratch
`HOME` whose `PrintCommand` copies the troff output into the scratchpad,
confirming a job runs, its temp file is removed, no zombie is left, and a
document name containing `%s`/quotes/spaces is handled. If a full test
needs groff and it isn't installed, say so and describe what wdc could
run.

## Stop once, at the end

Reply in under 25 lines: what changed (functions), what was tested and
how, anything not ported and why, and what wdc must run. Draft a
`porting-changelog.md` entry and (if any fix is a genuine old bug worth a
story) a `revival.md` entry in the report. Write
`/Users/wdc/src/AUIS/trunk/print-c-hardening-session.diff` and
`revival/doc/claude-history/print-c-hardening-REPORT.md`.
