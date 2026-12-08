# print-c-hardening REPORT

Only `src/atk/support/print.c` changed (diff: `print-c-hardening-session.diff`). Nothing committed.

## Changed
- Added `AppendStr`, `InsertStr`, `ExpandFormat`, `SanitizeName`, size-bounded `shove`, `RunShell` (double fork, `execv`, `_exit(127)`). Removed `insert`, `normalize`.
- `print__ProcessView`: name sanitised to `[A-Za-z0-9._-]` (100 chars); `mkstemps("/tmp/<name>.XXXXXX.n")`, 0600; `%s` in configured commands expands to `<name>.XXXXXX` via `ExpandFormat` (any other `%` inert); buffers enlarged (2048/4096); every overflow abandons the job and removes the temp file; the `wait(0)` loop is gone; forked jobs always append `; rm -f "<tmp>"` (even for profile commands); `print_PREVIEWPOSTSCRIPT` unlinks the temp file; empty `TroffArgs` no longer indexes `q[-1]`.
- `SetPrinterType(buf, size)`: bounded copies, separate path buffer, `fgets`+token instead of `fscanf`, empty or oversize `.PrinterType` falls back to the default, no malloc leak.
- Dead `#if DEBUG` blocks removed.

## Not ported
PDF job API, `GetPDFCmd`/`ProcessPDF`, `print.ch` changes, new preferences. The branch's `RunShell` argument form ($1/$2) is dropped since only the PDF code used it.

## Tested
Build: `make install` in `src/atk/support`, rc 0, only deprecation warnings. `print` is a `.do` (Imakefile `DynamicObject`); `nm -g build/bin/runapp` has no `print__` symbols, so no relink is needed.
No groff/troff on PATH, so the real pipeline was not run. Harness (scratchpad `h/`): the real source region spliced into a standalone program with stubbed `environ_*`/`view_Print` and a profile from env vars; the default format command is `cat /tmp/%s.n |`.
- Hostile name `we"ird%s $(touch ...) \`x\`/na me%d "q".ez`, no fork, profile print command copying to a file: output captured, no `/tmp/PWNED_x`, no `.n` left.
- Fork mode with an unrelated child (exit 7) in the process: job ran and detached, temp file removed, the unrelated child still collectable by `waitpid(-1)`.
- Default (non-profile) command with fork: temp removed. Profile command with fork: temp removed.
- 5000-char `printcommand`: message, rc -1, no temp left.
- `%d` in the format command stays literal; 5000-char `LPDEST` does not overflow.

## For wdc
1. `cd src/atk/support && make install` is already done in trunk/build; no relink.
2. Live check from Terminal.app with a scratch `PROFILES` file (`printcommand: cat >/dev/null; echo printed >> /tmp/ptest.log`, `formatcommand: cat /tmp/%s.n |`): `ez` File > Print and Preview, then `ezprint` on a file whose name has spaces and a `%`. Expect no `/tmp/*.n` left. A true troff run needs groff installed (`brew install groff`).

## Draft porting-changelog entry
print.c (troff path): bounded string building, `%s`-only format expansion, `mkstemps` temp files, double-fork `RunShell` replacing the `wait(0)` reaper loop, forked jobs always remove their temp file, bounded `SetPrinterType`. Ported from the postscript branch (phase 0) without the PDF API.

## Draft revival.md entry
Print's `wait(0)` loop blocked until every child of ez exited and swallowed other code's exit statuses; it was also the only thing reaping finished print children. The temp file names were predictable and `stat`-then-`fopen`, and user-supplied command strings were used as `sprintf` formats into 400/600-byte buffers. A profile-supplied print command never removed its temp file in forked mode.
