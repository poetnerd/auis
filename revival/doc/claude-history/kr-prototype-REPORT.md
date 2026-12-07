# K&R prototype pass: report

## Batch A (2026-12-07)

Built directories done (9): ams/libs/ms, ams/libs/shr, atk/apps, atk/apt/apt, atk/bush, atk/eq, atk/extensions, atk/figure, atk/help/src.
Skipped, not built on Darwin (no Makefile; the Imakefile chain never reaches them; marked `[-]` in kr-prototype-batches.md): ams/delivery/queuem, ams/delivery/trymail, ams/ms, atk/basics/wm, atk/console/lib, atk/examples/ex6-ex13 and ex16-ex19 (16 dirs). Untouched, so qmail.c:486/237 and the suite.c calls are not in this batch.

Totals: 28 files, about 74 functions (decl made a prototype, K&R definition made ANSI where it had parameters, `()` made `(void)` where it had none). Diff: /Users/wdc/src/AUIS/trunk/kr-prototype-batch-A.diff.

Method: `cc -fsyntax-only -Wstrict-prototypes` per file to find every untyped declaration (not just a grep), then per-directory edits, `make dependInstall`, compare diagnostics. The scan flags zero-argument `static T f()` definitions too; those got `(void)`.

### Findings

1. Stale generated files from the reverted first attempt. `ams/libs/ms/prsdate.c` and `atk/eq/eqparse.c` (untracked, generated from prsdate.gra and eqparse.gra) still held the first attempt's bad prototypes, so a rebuild failed with "conflicting types" (prototypes placed above `struct dtm`/`struct stable`). `fossil revert` does not touch untracked files. Fixed by deleting each generated .c/.h and regenerating from the .gra. The real sources are the .gra files, and the earlier script had only edited the generated copies. Other directories in batches B and C may have the same leftovers: check `fossil extras` for generated .c files.
2. prsdate.gra: 15 static functions retyped. The prototypes now sit after `struct dtm`/`struct stable`, in the second `%{` block (the first block comes before those types and the headers). eqparse.gra: `is_node`, `print`, `yylex` retyped.
3. ams/libs/ms/mswp.c: the `static int getWpErrno();` declaration was removed; the typed definition precedes its only use, and the prototype would have needed `wp_ErrorCode` from wp.h (included after the declaration).
4. atk/extensions/filter.c: the `commandFinished` prototype moved below `struct filterdata`, with the `POSIX_ENV` `int *`/`union wait *` split kept in both the prototype and the definition.
5. No new compiler diagnostics at any call site in any built directory. The warnings seen (incompatible-pointer-types in apt.c 387-477, compile.c 822-857, help.c 378/384/1624) all predate this batch.
6. atk/apps/statload.c is generated; its `void doStaticLoads()` is an extern, left alone. `time()`/`localtime()` externs in prsdate.gra were left alone (extern, not static).
7. ams/libs/shr/mimeparttest.c is not part of any Makefile target; edited and checked with `cc -fsyntax-only -Wall`.

### Build results

`make dependInstall` clean (no errors) in all nine directories, including the atk/apps `runapp` relink. Nothing is required of wdc beyond a spot-check of `ez` with a figure and an equation inset.

## Batch B (2026-12-07)

Built directories done (15): atk/hyplink, atk/image, atk/layout, atk/lookz, atk/raster/cmd, atk/raster/lib, atk/raster/scan, atk/rofftext, atk/syntax/sym, atk/table, atk/textaux, atk/typescript, atk/value, atkams/messages/lib, contrib/eatmail.
Skipped, not built on Darwin, marked `[-]` (11): atk/launchapp, atk/ness/objects, atk/prefed, atk/preview, contrib/alink, contrib/bdffont, contrib/gestures/gestsrc/gdev, contrib/gestures/gtext, contrib/mit/2rtf (no Makefile), contrib/atkbook/console and contrib/atkbook/flex (hand-written `/usr/andrew` Makefiles; `make` fails on a missing system.h; not in contrib/Imakefile).
None of the first attempt's three noticed sites (qmail.c:486/237, suite.c) is in this batch.

Totals: 37 files, about 95 functions (prototype declarations made typed, K&R definitions made ANSI, `()` made `(void)`). Diff: /Users/wdc/src/AUIS/trunk/kr-prototype-batch-B.diff.

Method as batch A: `cc -fsyntax-only -Wstrict-prototypes` per file to find untyped static declarations, a one-directory-at-a-time script (scratchpad kr.py) for the mechanical edits, a diff review, then `make dependInstall` and a comparison of warnings against a baseline `make` taken after touching the .c files.

### Findings

1. No new compiler diagnostics at any call site in any built directory (compared against baselines; the existing incompatible-pointer-types, parentheses, unsequenced and pointer-type-mismatch warnings in image/*.c are unchanged).
2. atk/image/tif.c: 17 prototypes that name `RGBvalue` had to move below `typedef byte RGBvalue;` (line 279); a first build failed with "unknown type name". Same rule as the first attempt's "prototype above typedef" bug.
3. atk/lookz/lookzv.c: `MapStringToVal`/`MapValToString` take `struct strTbl tbl[]`, but `struct strTbl` is only forward-declared at the prototype, so the prototypes use `struct strTbl *tbl` (same type after adjustment).
4. Script bugs found and fixed mid-batch, by diff review: (a) a K&R definition with an empty argument list can swallow the following K&R definition (hit amss.c `TimerInit`, which ate `amss__CUI_Initialize`; repaired by hand, final diff is two lines); (b) comments between the argument list and `{` were dropped (xwdio.c `reverse_video`, roffcmds.c `parsetbl`; comments restored). Both are guarded in the script now.
5. Callbacks that become `(void)` but are called with arguments through untyped pointers or `(procedure)` casts: rasterv.c `ToggleDebug` (proctable), table/funs.c `false/true/frand/fpi/today` (called through `double (*)()` in eval.c `funcall`), typescript `NullWinSizeProc` (signal handler) and `DontSwapMeOut` (event queue). They never used the arguments, extra arguments are harmless on arm64, and the compiler raised nothing. Not changed.
6. Compiled-out code edited and checked only for syntax: hyplink/link.c `EncodeFont` (`#ifdef PL8`) and raster/scan/scan3117.c `HomeScanner`/`SendCommand` (`SUPPORTTED_PLATFORM`, undefined on Darwin; `cc -fsyntax-only -DSUPPORTTED_PLATFORM` gives 0 errors). The scan3117.o is empty on Darwin.
7. Left alone by design: function-pointer variables (typescript tscript.c lines 210-221, fcomp.c:80), `extern void enterfun();` in table/funs.c (extern).
8. atk/rofftext/num.c and num.h are generated and untracked, dated Dec 1 (not the first attempt); no untyped static declarations in them. No generated-file leftovers in batch B.

### Build results

`make dependInstall` clean (rc 0) in all fifteen directories. None are statically linked into runapp, so no relink is needed; wdc can spot-check ez with an image inset, a layout inset, a table, and messages.

## Batch C (2026-12-07)

Built directories done (21): contrib/mit/annot, contrib/mit/util, contrib/srctext/ltext, contrib/zip/lib, contrib/zip/utility, doc/mkbrowse, overhead/class/cmd, overhead/class/lib (no change needed), overhead/eli/bglisp, overhead/eli/lib, overhead/image/tiff, overhead/mail/lib, overhead/mail/metamail/richmail, overhead/mkparser, overhead/util/lib, plus the six static ones: atk/text, atk/basics/common, atk/supportviews, atk/support, atk/basics/x, atk/frame.
Skipped, no Makefile, marked `[-]` (4): contrib/mit/rtf2, contrib/parsec, rdemo/messages, rdemo/rdemosh. atk/adew untouched.

Totals: 70 files, about 230 prototypes (declaration made typed, K&R definition made ANSI where it had parameters, `()` made `(void)`). Diff: /Users/wdc/src/AUIS/trunk/kr-prototype-batch-C.diff.

Method as batches A/B (scratchpad kr.py/kd.py, one directory at a time, baseline `make dependInstall` after touching the files, diff review, rebuild after touching, compare diagnostics). Generated files first: elil.c and parsel.c (stale, edited by the first attempt) were moved aside and regenerated from elil.flex/parsel.flex by `make elil.o`/`make parsel.o` (plain `make elil.c` uses the wrong rule and drops the `eliyy`/`mail_parseyy` renaming; elil.o had to be removed so make would rerun). The `.flex` files were edited, not the generated `.c`. eliy.c/parsey.c/g3states.h/andrdir.h are dated Dec 1, untouched.

### Findings

1. atk/basics/common/init.c: `ErrorMsg(char *msg, int a1, int a2, int a3, int a4)` was called with one or two arguments, and with pointers (`%s` arguments) passed as `int`. Real LP64 bug in .ezinit/.bxinit error reporting: a `%s` argument was truncated to 32 bits. The prototype made the calls fail to compile, so ErrorMsg is now `(char *msg, ...)` using `vsnprintf` (added `<stdarg.h>`).
2. Prototypes placed above the types they name (the known script bug), fixed: tif_getimage.c (17 prototypes moved below `typedef u_char RGBvalue;`, 4 duplicate untyped `gt*` declarations deleted, typed ones already existed at line 154), ckamsdel.c (moved below `struct AMSConfig`), xim.c (`send_drop` prototype deleted; its only use follows the definition, and `drop_t` is typedef'd at line 5503), tif_lzw.c (`LZWCheckPredictor` declaration deleted; definition precedes the single call).
3. Script bugs found by diff review: tokunpak.c (the K&R definition has `#ifdef AFS_ENV` between the argument list and the parameter declarations; the script put `#ifdef` inside the parameter list), fwdvalid.c `ResolveTilde` and cparser.c `debugnewline` and oscroll.c `draw_bar` (definition shape the script missed; done by hand).
4. Not built on Darwin, so restored to the original text (no edit): util/lib alquery.c (types are inside `#ifdef AFS30_ENV`), tokunpak.c, tokpak.c (AFS_ENV), getcpw.c, gtvpwkey.c (WHITEPAGES_ENV, no .o). Unverifiable here.
5. Dead `#else` branches left alone: overhead/class/lib/class.c (class_ErrorHandler), the non-`USE_PROTOTYPES` branches in tiff files, gifwr.c `#else` of `__STDC__`. xim.c `retrieveFromCutBuffer0` is declared untyped but never defined or used; left.
6. overhead/mail/lib/imapspike.c: ten pre-existing compile errors (`int (*untagged_hook)()` assigned void functions), identical before and after this batch; it is a test program not built by the default target. imaptest.c and smtptest.c are clean under `cc -fsyntax-only`; all three edited.
7. Handlers that became `(void)` but are installed through untyped pointers or `signal()` with arguments: eli/lib prmtives.c `AlarmHandler`/`BrokenPipeHandler` (signal), frame myKeyboardProcessor (frame_SaveExcursion). Compiler raised nothing; extra arguments are harmless on arm64. Not changed.
8. The three sites noticed in the first attempt: qmail.c:486 (`quote(tolist[i], f)`) and qmail.c:237 (`writesf(...)`) refuted: `quote` was already typed `(char *, FILE *)`, and `writesf` now has a full 6-argument prototype; no diagnostics. suite.c is not in this batch.

### Build results

`make dependInstall` rc 0 in all built directories, no new diagnostics against baselines (the added lines in the comparisons were line-number shifts in makedepend notes). The six static directories are installed but runapp is not relinked: wdc must run `cd /Users/wdc/src/AUIS/trunk/src/atk/apps && make dependInstall`, then spot-check ez (text, a zip drawing with symbols, a gif/image import, scrollbars, a .ezinit with an error to exercise ErrorMsg) and messages.
