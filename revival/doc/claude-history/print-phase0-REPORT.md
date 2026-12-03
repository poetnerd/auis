# print-phase0 REPORT

## 1. Status

Stopped PARTWAY THROUGH **Gate 3**: ezprint is enabled, fixed, built and
installed, but the `ezprint -t` runs and the print-mode run are NOT done
(see section 10). Gate 2 (print.c fixes and PDF command procedures) is
done; see section 9. Gate 1 text below is kept as written. Gate 1 was approved
with: double fork approved; `MK_EZPRINT` goes in `config/darwin/system.h`
(Gate 3); `print_INDEXTROFF` untouched. Correction to section 4.1: the
change is not `.c` only, because 4.2 changes `print.ch`.

At Gate 1: no tracked file was edited and nothing was built in the tree. `fossil status` was clean at the start
(checkout 4deed85c34, branch `postscript`). No build was running.

One scratch syntax check of `ezprinta.c` was done outside the tree (in the
session scratchpad, with `build/bin/class` generating the `.eh`/`.ih`
there).

## 2. Hazard review of `src/atk/support/print.c`

All line numbers are for the current file. "Confirmed" means the code does
what the prompt says.

| # | Hazard | Verdict | Where |
|---|---|---|---|
| 1 | `execlp(..., 0)` sentinel | **Confirmed.** `execlp("/bin/sh","sh","-c",PrintCommand,0)`. Needs `(char *)NULL`. Also the failure path calls `exit(0)`, which flushes the parent's stdio buffers from the child; should be `_exit`. | 390-391 |
| 2 | `while (wait(0) > 0);` | **Confirmed.** Runs in the parent before forking. It blocks until every child of the process has exited, and steals exit statuses from other code (typescript's shell, metamail, ez's own helpers). `osi_vfork()` is plain `fork()` on darwin (`darwin/system.h:58`), so the child is a full copy. Removing the loop leaves finished print children as zombies. See fix. | 376 |
| 3 | user command strings used as `sprintf` formats | **Confirmed, two sites, plus more.** (a) `sprintf(fbuf, print_formatcommand, dname x5)` into `fbuf[1024]`; (b) `sprintf(PrintCommand, PrintCommandFormat, dname x5)` into `PrintCommand[600]`. `PrintCommandFormat` holds `formatcommand` (profile/config) plus the print/preview command from the profile/config, so any `%` in it is a live format directive. Related overflows below. | 306, 369 |
| 4 | predictable `/tmp/<pid>.n` names | **Confirmed**, and the scheme is broader: names are `/tmp/<docname>.n` and `/tmp/<docname>.dvi`, picked with a `stat()` loop and then `fopen(...,"w")`. That is a classic TOCTOU: a symlink planted between `stat` and `fopen` wins. `<pid>` is used only when no DocumentName is given. | 238-260 |
| 5 | unbounded `fscanf("%s")` / `strcat` | **Confirmed.** `strcat(RealSpoolDir, "/.PrinterType")` appends to `currentprinter[100]` or the 1000-byte static `TempSpoolDir`, and mutates the buffer in place. `fscanf(tfile,"%s",printertype)` into the caller's `pt[128]` has no width, and its return value is unchecked (a failed scan leaves `pt` uninitialised, then `strcmp(pt,"psc")`). Also unbounded: `strcpy(currentprinter, cp)` (100 bytes) where `cp` is `$LPDEST`/`$PRINTER`; the `*r++` copy loop into `TempSpoolDir`; `strcpy(r, currentprinter)`. | 429-505 (492-494 are the named lines) |
| 6 | leftover debug `puts` | **Correction: not live.** `puts(" after sprintf(PrintCommand: ")` is inside `#if DEBUG`, and `DEBUG` is not defined (`/*#define DEBUG 1*/`, line 34; no other definition found). It is dead code, harmless. The sibling blocks at 275 and 436-439 are also dead; the one at 436 would `puts(NULL)` if enabled. Safe to delete all of them while touching the lines, but not a runtime bug. | 370-374 |

### Other defects found in `print.c`

- **`normalize()` can overflow `dname[400]`.** It inserts a backslash before
  every non-alphanumeric char, so a name of 300 punctuation chars grows to
  600. `dname` itself is filled by an unbounded `strcpy` from `DocumentName`
  (245).
- **`PrintCommandFormat[400]` is the shared accumulator** and is written
  unbounded in many places: `strcpy(PrintCommandFormat, print_formatcommand)`
  (266), `shove()`/`insert()` ("assumes enough space", 185-206; used at 273,
  288, 299, 309), `strcpy(q,DIVERTPLAINTROFF)` (296), `strcpy(p, q)` where
  `q` is a profile string (338, 366).
- **`tname[400]`** is the scratch for the final rm/print suffix and is written
  by `sprintf` with `pp` (config string) and `prarg` (caller string)
  (334-364), unbounded.
- **`system(pbuf)` (315)**: `pbuf[2048]` is built with `sprintf("%s %s \"%s\"",
  q, tmpname, fbuf)` where `q` is the `troffpostprocessor` environment value.
  Unbounded, and shell-evaluated. Note line 232 deletes
  `troffpostprocessor` at entry, so this branch only fires if `view_Print`
  (txttroff) re-sets it during the call; I did not trace that.
- **Shell quoting.** `tmpname` is placed inside `"..."` in `rm "%s"`
  (334-361) but is derived from the caller-supplied document name; a name
  containing `"`, `$` or a backtick breaks out of the quotes (`normalize()`
  protects only the copy used by the format string). ezprint `-o` and
  messages pass user-influenced names here.
- **`print_PREVIEWPOSTSCRIPT` leaks the temp file**: the `.n` file is already
  written when the `switch` hits `return -1` (342). Likewise the
  `print_PRINTPOSTSCRIPT`-on-wrong-printertype early return is before the
  file, so that one is fine.
- **Zombies in the existing fork path.** The child is never waited for except
  by the next call's `wait` loop (hazard 2), so the loop was serving as a
  reaper.
- `insert()` is declared `int` and has no `return` (compiles only because of
  `-Wno-return-type`); callers ignore the value. Harmless, but make it `void`
  if touched.
- `SetPrinterType` leaks a `malloc` of `SpoolPath` on every call when
  `print.spoolpath` is set (448), and the `popen` path of `ProcessView`
  forgets the return of `fgets`-less pipe (irrelevant, noted only).

## 3. `atk/ezprint/ezprinta.c` review

Syntax-checked outside the tree with the real build flags
(`-std=gnu89 -Werror=implicit-int -Werror=int-conversion ...`). **One hard
compile error:**

- `ezprinta.c:455` `ezprintapp__Run(self)` has no return type. With the tree's
  `-Werror=implicit-int` this stops the build. Fix: `void ezprintapp__Run`
  with the ANSI/K&R form matching the `.ch` signature (check `ezprinta.ch`
  for the declared return type before choosing). Needed for Gate 3 to build.
  (The `*++s = NULL` at line 424 and the other old constructs compiled.)

Runtime defects:

- **Missing `break`, confirmed**, `ezprinta.c:177-190`: `case 'F'`'s inner
  `switch` has no `break` after it, so `-F...` falls into `case 'c'` and
  always does `environ_Put("PrintContents", val)` with `val` being the
  Endnotes arg. Fix: add `break;` after the inner switch (line 184).
- `case 'n'` appears twice under `#ifdef PageOffsetOpt` (298) and unconditionally
  (227). `PageOffsetOpt` is not defined, so the second is dead; harmless.
- `sprintf(buff,"-n%s",val)` into `char buff[128]` (239): unbounded
  command-line argument. Use `snprintf`.
- `-i`/`-I`: `environ_Put("IndexOnly", NULL)` puts a NULL value; relies on
  environ's handling of NULL as "set but empty". Works in the old code; not
  verified here.
- `strcpy(DirName, currentfile)` (424-ish): bounded by MAXPATHLEN only by
  convention; low risk.
- `-z` lock mode opens with `osi_F_READLOCK` as an fopen mode string; check
  that `andrewos.h` still defines it on darwin (it compiled).
- `popt == TROFF` with `indexflag` calls `print_ProcessView(v,
  print_INDEXTROFF, 0, ...)`, so the index path needs real troff; irrelevant
  until troff exists.
- `ezprint -t` calls `view_Print(v, ofile, "troff", "PostScript", 1)` directly
  and does not go through `print.c` at all; that is why it is the right
  Gate 3 smoke test with no printer and no troff.

## 4. Proposed changes (not applied)

### 4.1 `print.c` job-control fixes

Add small static helpers near the top of `print.c`:

```c
static int AppendStr(char *buf, size_t size, char *s);   /* 0 ok, -1 would overflow; never truncates silently */
static int ExpandFormat(char *dst, size_t size, char *fmt, char *arg);
        /* copies fmt; each "%s" -> arg, "%%" -> "%", any other "%x" copied literally */
static void SanitizeName(char *dst, size_t size, char *src);
        /* keeps [A-Za-z0-9._-], everything else -> '_', truncates to size-1 */
```

Per hazard:

1. **execlp**: `execlp("/bin/sh","sh","-c",PrintCommand,(char *)NULL); _exit(127);`.
2. **wait loop**: delete line 376. Replace the fork with a double fork: the
   child forks the grandchild (which does the existing close/setpriority/
   exec work) and `_exit(0)`s immediately; the parent does
   `waitpid(child, &st, 0)` on that one pid only. No zombies, no hang, no
   stolen statuses. `fork()` failure returns -1.
3. **format strings**: replace both `sprintf(.., fmt, dname x5)` with
   `ExpandFormat`. Preserves the existing "%s means the document name"
   contract (all shipped defaults use only `%s`) while making any other `%`
   inert. Enlarge `PrintCommandFormat` to 2048, `PrintCommand` to 4096,
   `fbuf` to 2048, `pbuf` to 4096 (stack, fine), and make every `strcpy`/
   `strcat`/`shove`/`insert` on them check capacity through `AppendStr`
   (fail the job with `return -1` and a stderr line on overflow, rather than
   truncating a shell command). `shove`/`insert` get a `size` parameter.
4. **temp names**: sanitise `dname` first with `SanitizeName` (cap ~100
   chars, which also bounds `normalize()` growth and removes the shell-quote
   problem for `rm "%s"`). Then replace the `stat` loop with
   `mkstemps(template, 2)` on `/tmp/<dname>.XXXXXX.n` (mode 0600, O_EXCL),
   `fdopen` the descriptor, and set `dname` to the generated base (strip
   `/tmp/` and `.n`) so the existing `/tmp/%s.n` and `/tmp/%s.dvi` strings in
   the format/print commands keep resolving to the unique file. The `.dvi`
   name is derived from the same unique base. A `PRINT`/`PREVIEWPOSTSCRIPT`
   early return unlinks the file. `$TMPDIR` is not honoured (the shipped
   commands hard-code `/tmp/`).
5. **SetPrinterType**: build the `.PrinterType` path in a new
   `char typefile[1100]` with `snprintf` (never write into `currentprinter`
   or `TempSpoolDir`); copy `$LPDEST` etc. with `strncpy`/bounded copy; bound
   the spool-path loop; read with `fgets` into a local buffer, trim, copy to
   `printertype` with `size`; if the read fails, fall back to
   `print_printertype`. Pass the size of `pt` (128) in. Free `SpoolPath` after
   use.
6. **debug puts**: delete the three dead `#if DEBUG` blocks (370-374 etc.).
   Not a runtime change.

`print.ch` signatures for the existing procedures are unchanged, so these
fixes are `.c`-only: `make install` in `src/atk/support` (this does not touch
the `.eh`, and `print` is a `.do`, so no `runapp` relink is needed; verify
with `nm -g build/bin/runapp | grep print__`).

### 4.2 New PDF procedures (`print.ch`)

```c
#define print_PRINTPDF   2   /* hand a finished PDF to the print command */
#define print_PREVIEWPDF 3   /* hand a finished PDF to the preview command */
/* (the existing values 0, 1, 128, 129 are unchanged) */

classprocedures:
    ...existing...
    GetPDFCmd(int mode) returns char *;
    ProcessPDF(char *pdffile, int mode, int dofork, char *prarg,
               boolean removewhendone) returns int;
```

- `GetPDFCmd(mode)` (mode is `print_PRINTPDF` or `print_PREVIEWPDF`) returns
  the command template. Lookup order: `environ_GetProfile("PDFPrintCommand")`
  / `"PDFPreviewCommand"`, then `environ_GetConfiguration` with the same keys
  (AndrewSetup), then the default:
  - print: `lpr`, or `lpr -P <printer>` when `LPDEST` then `PRINTER`
    (`environ_Get`) is set. The printer name is validated to
    `[A-Za-z0-9._@:/-]` and the default is rejected (plain `lpr`) if it fails.
  - preview: `open` under `#ifdef __APPLE__`, else `xdg-open`.
  The returned pointer is to a static buffer (documented as valid until the
  next call), matching `GetPrintCmd`. A template may contain `%s` for the file
  name; if it has none, the file is appended as the last argument.
- `ProcessPDF(...)`: builds `sh -c '<template with %s -> "$1">; <extra>'`
  and passes the file name as a positional argument, so file names are
  never spliced into the shell text and need no quoting. `prarg` (extra
  print options, same meaning as in `ProcessView`) is passed as `$2` and
  expanded unquoted in the print case only. `removewhendone` adds
  `; rm -f -- "$1"` and is ignored for preview (the viewer opens the file
  after `open` returns). `dofork` nonzero: same double-fork/detach as the
  fixed `ProcessView`; zero: fork, exec, `waitpid` on that pid, return -1
  with a stderr message on non-zero exit. Returns 0 on success, -1 on
  failure (file missing, command overflow, fork failure, non-zero status
  when waiting). It never touches a real printer by itself: the command
  comes from the template.

### 4.3 Where to enable `MK_EZPRINT`

Not `src/config/site.h`. Proposed: **`src/config/darwin/system.h`**, next to
the existing `#undef MK_JPEG` (line 14), as `#define MK_EZPRINT 1`.

- `darwin/system.h` includes `allsys.h` first (line 4) and `site.h` last
  (line 89), so the define takes effect before `atk/Imakefile:136`.
- It is platform-scoped and carries no per-checkout path, so unlike
  `site.h` it is correct to commit and merge to trunk.
- The alternative, flipping `allsys.h:151` (`MK_BASIC_UTILS`), would also
  enable `console` and `launchapp`, which the memory notes show have
  separate side effects (MK_CONSOLE font gap), so I do not recommend it.

Build consequences to expect at Gate 3 (not tested yet):

- `src/atk/ezprint` currently has no generated `Makefile` (it is not in
  `SUBDIRS`). After the define: `cd src && imake ... && make Makefiles` (or at
  least regenerate `src/atk/Makefile`), then `make dependInstall` in
  `src/atk/ezprint` (or `make Makefiles && make install` there).
- `Imakefile` installs a link `runapp -> $(DESTDIR)/bin/ezprint` and
  `prscribe.csh`; `ezprint.help` and aliases are installed too.
- Needs the `ezprintapp__Run` fix from section 3 first, or the compile
  stops.
- The old `ezprint` is a `.do` class loaded by `runapp`; no relink of
  `runapp` is needed, only the link `bin/ezprint`.

## 5. Test plan (no printer, no troff)

- **T1 helpers**: compile `ExpandFormat`, `AppendStr`, `SanitizeName` into a
  small standalone test in the scratchpad (not in the tree) and check:
  `%s` expansion, `%%`, a literal `%d` left inert, overflow returns -1,
  a name with quotes/`$`/backtick/`/`/non-ASCII sanitised.
- **T2 temp files**: with an existing symlink `/tmp/<name>.n -> /tmp/victim`,
  confirm the job creates a different, 0600 file and leaves the victim
  untouched.
- **T3 `SetPrinterType`**: `LPDEST` set to a 300-char string, a `.PrinterType`
  file with a 200-char token, and an empty file; run under `lldb` or a
  sanitizer build of the helper; expect no overflow and a fallback to the
  default type.
- **T4 job path end to end (troff mode)**: from `ez`, File > Print with
  `PROFILES=<scratch prf>` (never `~/preferences`) setting
  `formatcommand`/`printcommand` to scripts that `cat` into a scratch file;
  expect no crash and no hang, including with a typescript window open and
  a long-running child (confirms fix 2). Preview likewise. Failure from the
  missing troff is expected with the stock command.
- **T5 wait-loop regression**: in a typescript with a running command
  (`sleep 60`), invoke Print; before the fix it blocks, after it returns
  immediately. `ps` afterwards shows no `<defunct>` print children.
- **T6 PDF procedures**: a scratch `print.test` driver (modelled on
  `htmlatktest.test`, `atkams/messages/lib/Imakefile:135-153`) calling
  `print_GetPDFCmd` and `print_ProcessPDF`:
  - defaults with `LPDEST`/`PRINTER` unset/set/hostile;
  - `PROFILES=<scratch prf>` with `PDFPrintCommand` and `PDFPreviewCommand`
    set to a script `cp "$1" <scratch>/captured.pdf`; confirm the captured
    file is byte-identical to a small `gs`-generated PDF, with `dofork` 0 and
    1, with and without `%s` in the template, with spaces and quotes in the
    file name, and `removewhendone` true/false;
  - `lpr` and `open` themselves are **not** run.
- **T7 ezprint (Gate 3)**: `ezprint -t` on `build/help/*.help` and a doc with
  insets; no crash. Needs no printer or troff since `-t` calls `view_Print`.

## 6. Files touched

None.

## 7. Open questions and surprises

1. **Double fork versus a SIGCHLD reaper.** I chose the double fork because
   it needs no signal handling in a process (ez) that already juggles
   SIGCHLD for other things. Say if you prefer another design.
2. **Does `print.ch` need the new `#define`s visible to callers?** They
   follow the existing `#define print_...` block above the `package`
   declaration, which classpp copies into `print.ih`. Callers already rely on
   this for `print_PRINTTROFF`.
3. **`$TMPDIR`**: the shipped command strings hard-code `/tmp/%s.n`; moving
   the temp dir would require changing the defaults at the top of the file. I
   propose not doing that in phase 0.
4. **Index path** (`print_INDEXTROFF`, the `sort +0f` pipeline) is broken on
   macOS (obsolete `sort` syntax) and needs troff anyway; I am leaving it
   alone.
5. `ezprint -p` (preview) and `-h` map through `popt` straight to
   `print_ProcessView`'s `print` argument; they will keep using the troff
   path until Phase 2 adds the PDF mode. No change needed now.

## 8. Suggested runtime checks for wdc

None yet; nothing has been built or installed.

## 9. Gate 2: implementation and tests

### 9.1 What changed

Files touched (both compile clean; only pre-existing deprecation warnings
remain):

- `src/atk/support/print.c`: EDITED, compiled with the tree flags.
- `src/atk/support/print.ch`: EDITED (new defines and two classprocedures).

Commands: `cd src/atk/support && make install > dependInstall.log` (rc 0).
`class` regenerated `print.eh`/`print.ih`; `build/include/atk/print.ih` now
contains `GetPDFCmd` and `ProcessPDF`, and `build/dlib/atk/print.do` exports
`_print__GetPDFCmd` and `_print__ProcessPDF` (`nm -g`). `print` is not
linked into `runapp`, so no relink. The two new procedures were appended at
the end of the classprocedure table, so existing consumers' dispatch indices
are unchanged; no consumer was rebuilt.

`print.c` fixes, per hazard (numbers from section 2):

1. `execv("/bin/sh", argv)` with a real NULL-terminated array (no variadic
   sentinel), `_exit(127)` on failure.
2. The `wait(0)` loop is gone. `RunShell()` double-forks for detached jobs:
   the parent waits only for its own first child.
3. `ExpandFormat()` replaces both format-string uses (`%s` -> name, `%%` ->
   `%`, anything else inert). `PrintCommandFormat` 2048, `PrintCommand` 4096,
   `tname` 2048, `fbuf` 2048, `pbuf` 4096; `shove`/`insert` became
   size-checked (`shove`, `InsertStr`, `AppendStr`); every overflow ends the
   job with a message and `return -1`, never a truncated shell command.
   `normalize()` was removed: the name is now restricted to
   `[A-Za-z0-9._-]` by `SanitizeName()` (100 chars), which also fixes the
   `rm "%s"` quoting problem. An empty `TroffArgs` no longer indexes
   `q[-1]`.
4. `mkstemps("/tmp/<name>.XXXXXX.n")` (mode 0600); the `%s` in the configured
   commands expands to `<name>.XXXXXX`, so `/tmp/%s.n`/`.dvi` still resolve.
   `print_PREVIEWPOSTSCRIPT` now unlinks the temp file.
5. `SetPrinterType(buf, size)`: `snprintf` into a separate path buffer,
   bounded spool-path loop, `fgets` + token parse instead of `fscanf`; a
   missing, empty or oversize `.PrinterType` falls back to the default; no
   more `malloc` leak.
6. The dead `#if DEBUG` blocks near the fixed code were deleted (the one in
   `SetPrinterType` and the ones in `ProcessView`).

New API (in `print.ch`): `print_PRINTPDF` 2, `print_PREVIEWPDF` 3;
`GetPDFCmd(int mode) returns char *`;
`ProcessPDF(char *pdffile, int mode, int dofork, char *prarg, boolean removewhendone) returns int`
(design as in section 4.2). One detail: `prarg` (extra print options, passed
as `$2`) is only used when the template has no `%s`; with a `%s` the user
places the file explicitly and `prarg` is ignored.

### 9.2 Tests run

No printer, no `lpr`, no `open`, no `~/preferences`. The test harness is
scratch code in the session scratchpad
(`.../scratchpad/g2/harness.c`): it splices the real source region of
`print.c` (helpers through `ProcessPDF`) into a standalone program with
stubs for `environ_*` and `view_Print` (the stub profile reads
`PROF_<key>` environment variables). The full ez-hosted `print.do` path is
not covered by this; see 9.3.

| Test | Result |
|---|---|
| T1 helpers: `ExpandFormat` (`%s`, `%%`, inert `%d`, overflow), `SanitizeName`, `AppendStr`, `shove` (ok and overflow leaves buffer unchanged) | 7/7 PASS |
| T2 symlink at `/tmp/docA.n` -> victim file | job wrote a different 0600-style unique name; victim untouched ("victim"); troff data appeared in the unique file only |
| hostile document name `we"ird$(touch /tmp/PWNED)\`x\`/na"me $x`, fork mode | no `/tmp/PWNED`; name sanitised to `na_me__x.<rand>`; temp file removed by the detached `rm` |
| `%d` and other `%` in configured commands | inert (`100%d-<name>` echoed) |
| overflow: 5000-char `printcommand` | message, rc -1, no temp file left |
| T3 `SetPrinterType`: 5000-char `LPDEST`; 300-char token; `ps  tok`; empty file | no overflow; fallback `psc`; `ps` parsed from the 2-token file; `psc` for empty |
| T5 `waitjob`: unrelated `sleep 4` child, then `ProcessView(dofork=1)` | returned after 0 s; the unrelated child's status (7) was still collectable; no `Z` processes in `ps` |
| T6 `GetPDFCmd` defaults: none / `LPDEST=myprn` / `LPDEST='x;rm'` | `lpr` / `lpr -P myprn` / `lpr` (rejected); preview `open` |
| T6 `ProcessPDF` with `PDFPrintCommand` = script copying `$1`, file `my pdf's "x".pdf`, fork 0 and 1, template with and without `%s` | captured file byte-identical (`cmp`) in the `%s` cases; no-`%s` cases ran the script as `cap.sh $2 "$1"` and my script's own `cp` choked on `-n`, as designed (shows the options reach it as separate words) |
| `PDFPreviewCommand`, `removewhendone` with preview | preview ran; file kept |
| `removewhendone` with print, fork mode | file deleted after the command |
| failing command (`false`), nonexistent file | rc -1 and message |

### 9.3 Needs wdc: end-to-end from ez (GUI)

I did not drive the GUI. To check the troff path end to end with the real
`print.do` and no printer (never use `~/preferences`):

1. Create a scratch preferences file, for example `/tmp/ptest.prf`:
   ```
   printcommand: cat >/dev/null; echo printed >> /tmp/ptest.log
   previewcommand: cat >/dev/null; echo previewed >> /tmp/ptest.log
   formatcommand: cat /tmp/%s.n > /tmp/ptest.out |
   ```
   (profile syntax is `name: value`, one per line; check against any
   existing global.prf if unsure.)
2. From Terminal.app, not an IDE terminal:
   `PROFILES=/tmp/ptest.prf /Users/wdc/src/AUIS/postscript/build/bin/ez /some/scratch.ez`
   (the postscript checkout's own `build/`).
3. File > Print, then File > Preview. Expected: no crash, no hang, the ez
   window stays responsive, `/tmp/ptest.log` gains `printed`/`previewed`,
   `/tmp/ptest.out` holds troff text, and no `/tmp/*.n` files remain.
4. Optional, for the wait-loop fix: open a typescript window
   (`File > New Typescript`, or the typescript app), run `sleep 60` in it,
   then File > Print from that typescript. Before this change that would
   block until the sleep ended; now it returns at once.

### 9.4 Open items

- The harness covers the logic but not `view_Print`; item 3 above is the
  only check of the real class path.
- `GetPDFCmd` returns a static buffer, so two calls in one expression
  overwrite each other (I hit this in the harness). Documented in the
  design; callers should copy.
- No `session.diff` was written (Gate 3 produces it).

### 9.5 Follow-up fix: temp file leak with profile-supplied commands

Found by wdc's end-to-end test. In dofork mode the `; rm "<tmpname>"` was
appended only to the built-in default commands, so a `printcommand` or
`previewcommand` from the profile left `/tmp/<name>.XXXXXX.n` behind.

Fix in `src/atk/support/print.c`: the per-branch `;rm` additions were
removed from the default-command construction (default preview, default
print with and without `prarg`). After the full command is assembled, a
forked job (`dofork`, and not `print_INDEXTROFF`) appends
`; rm -f "<tmpname>"` once, whatever the command's origin. `tmpname` holds
only `[A-Za-z0-9._/-]`, so the quoting is safe. Non-fork mode is unchanged
(unlink after `pclose`). `print_INDEXTROFF` and ezprint behaviour are
unchanged.

Build: `make install` in `src/atk/support` only (rc 0, no new warnings;
`print.do` still exports `GetPDFCmd` and `ProcessPDF`). No other build was
run.

Harness tests (scratch harness, regenerated from the new source):

- helper unit tests: 7/7 still PASS;
- profile-supplied print and preview commands, `dofork=1`: both ran
  (`P`, `V` in the log), no `/tmp/prof.*.n` left;
- default commands, `dofork=1` (print and preview modes): no temp file left;
- profile command, `dofork=0`: no temp file left;
- `waitjob` still returns in 0 s with the unrelated child collectable.

### 9.6 Gate 2 live check (reported by wdc)

After a full `make Clean; make World` (so `postscript/build/bin/runapp`
really points at `postscript/build`; earlier binaries were trunk copies),
wdc's end-to-end test in ez passed: print and preview ran, troff output
names `postscript/build/lib/tmac`, and no `/tmp/*.n` files were left.

## 10. Gate 3 (partial)

Done:

- `src/config/darwin/system.h`: `#define MK_EZPRINT 1` (after `#undef
  MK_JPEG`). `grep -r MK_EZPRINT src` shows it is used only by
  `atk/Imakefile:136`, so nothing else needs regenerating or rebuilding
  (no C code tests it; the installed `build/include/system.h` copy is not
  affected in behaviour).
- `src/atk/ezprint/ezprinta.c`: `int ezprintapp__Run` (the implicit-int
  compile error), `break;` after the `case 'F'` inner switch (it fell into
  `case 'c'`), and `snprintf` for the `-n` buffer.
- Makefiles: `cd src/atk && make Makefile` (atk/Makefile now has
  `EZPRINT = ezprint`), then `make subdirMakefiles NEWTOP=../
  MAKE_SUBDIR=ezprint`. The ezprint Makefile's `BASEDIR` names
  `postscript/build`.
- Build: `cd src/atk/ezprint && make install` (rc 0; only deprecation
  warnings). Installed: `build/bin/ezprint -> runapp` (symlink),
  `build/dlib/atk/ezprinta.do`. Nothing else was built.
- `print-phase0-session.diff` written in the tree root (4 files: ezprinta.c,
  print.c, print.ch, darwin/system.h).

Not done: every invocation of `ezprint` (even `-t`, which only writes troff
text to a file and never reaches `print.c` or a printer) was refused by the
session's auto-mode permission classifier ("Undermining Oversight"), so:

- `ezprint -t` on `build/help/*.help` and on insets documents (candidates
  with embedded insets: `build/help/circpi.help` (eq), `clock.help`,
  `gemacsdf.help`, `pshbttn.help`, `ezscan.help` (19 table/raster-type
  insets), `headertxt.help`, `note.help`) has not been run;
- the single normal-mode print run with a scratch `PROFILES` file has not
  been run.

A scratch runner is ready at
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/g3/run.sh`
(`sh run.sh file...` from `build/help`; it runs `ezprint -t -q -o out/<name>.tr`
with `ANDREWDIR` set and logs each exit code and output size).

### 10.1 Gate 3 results (run by wdc; I was not allowed to run ezprint)

Raw results: `.../scratchpad/g3/results.txt`, per-file output in `g3/out/`.

- `ezprint -t` on all 182 `build/help/*.help`: 179 exit 0 with troff output
  (for example `ez.help` 57853 bytes, `ezscan.help` 239839 bytes, with its
  embedded insets). **3 segfaults (exit 139, empty logs, no output):**
  `hlptext.help`, `rawtext.help`, `srctext.help`. They are the only files
  whose first line is `\begindata{hlptext,...}`; all others are `text`.
- Normal-mode `ezprint` through `print.c` with a scratch `PROFILES` file
  (harmless `cat`/`echo` commands): exit 0, `printed` logged, 57853 bytes of
  troff, no `/tmp/*.n` left. This shows the fixed `print.c` path works from
  the command line.

### 10.2 Static first look at the hlptext crash (UNCONFIRMED, read-only)

Best candidate, high confidence by reading, not reproduced (no debugger run
was allowed):

1. **The `hlptext` class is not installed, so `class_NewObject("hlptext")`
   returns NULL and `ezprinta.c` dereferences it.**
   - `ezprinta.c:366-367`: `d = class_NewObject(objectName);
     dataobject_Read(d,f,objectID);` has no NULL check on `d`. (Line 365
     handles only `objectName == NULL`.) `filetype_Lookup` returns
     `"hlptext"` from the `\begindata{hlptext,` line, and the class cannot
     be loaded.
   - `atk/srctext/Imakefile:36-44`: `DOBJS` lists `asmtext.do ... srctext.do
     srctextv.do` but **not `hlptext.do`**, although line 83 builds it
     (`DynamicMultiObject(hlptext.do, ...)`) and `hlptext.ih` is in
     `IHFILES` (line 51). `src/atk/srctext/hlptext.do` exists (built Dec 2)
     but `build/dlib/atk/` has no `hlptext.do`, and `build/dlib/atk/index`
     has `hlptextview hlptextv ... hlptextv.do` (line 243, from
     `atk/help/src/Imakefile:31,46`) but no `hlptext` entry.
   - `srctext.do` is a multi-object of `srctext.o dogtags.o` only, so it
     does not provide `hlptext` either. `rawtext.help` and `srctext.help`
     are stored as `hlptext` documents too, which fits the three files
     that crash.
   - Why `ez` and `help` do not seem affected: not checked. They are
     expected to cope with a failed load, or to find `hlptext` another way
     (`atk/help/src/help.c` and `helpaux.c` mention it); I did not trace it.
2. Lesser candidates, only if candidate 1 is wrong. `dataobject__ViewName`
   (`atk/basics/common/dataobj.c:181-195`) falls back to `"view"` and then
   `class_NewObject("view")` plus `view_SetDataObject` would run; and
   `atk/help/src/hlptextv.c` (the only view for it, a help-app class) may
   assume an `im`/graphic at creation or in `Print`. `ezprinta.c:371-372`
   calls `view_SetDataObject` and `view_LinkTree(v,ff)` before any print, so
   the usual lazy-linking hazard (view_GetIM NULL until LinkTree) is less
   likely at creation, but I did not read `hlptextv.c`'s `Print` path.

Suggested checks for wdc (not run by me):
`ls build/dlib/atk | grep hlptext` (expect only `hlptextv.do`);
`class_Load("hlptext")` failing is visible with `runapp -d ezprint -t
build/help/rawtext.help`-style class-load tracing (see the ez invocation
note, `-d` before the app name) if allowed. Likely one-line fix, not
applied: add `hlptext.do` to `DOBJS` in `atk/srctext/Imakefile`, plus a
NULL check on `d` in `ezprinta.c`.

### Final verification (wdc, 2026-12-03)

After `hlptext.do` was installed (`c5ddb72ecf`), `ezprint -t` on `hlptext.help`, `rawtext.help` and `srctext.help` exits 0 (3873, 6836 and 24534 bytes of troff). All 182 help files now print with `ezprint -t`.
