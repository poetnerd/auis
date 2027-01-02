# Porting Changelog

Compact record of changes made porting AUIS 6.3.1 to macOS/Darwin arm64.
See `porting-assessment.md` for bug-class analysis and strategy; `roadmap.md` for current status and open work.
"Old roadmap item N" means an item of the roadmap as it stood before its
2026-12-28 rewrite, kept in `claude-history/roadmap-2026-12-28.md`.

---

## Key decisions

- **Compiler leniency, not mass modernization** — leave K&R source as-is; use `-std=gnu89 -Wno-implicit-int -Wno-implicit-function-declaration -Wno-incompatible-function-pointer-types` to suppress expected K&R noise. One mass-modernization attempt (automated tool across 916 files) was tried and reverted; it introduced silent bugs faster than it fixed real ones.
- **dlopen() dynamic loader** — replaced platform-specific a.out loaders with POSIX `dlopen`/`dlsym` (~70 lines vs ~500). `.do` files are Mach-O dylibs built with `-dynamiclib -undefined dynamic_lookup`.
- **System bison** — the vendored Andrew bison fork hangs on arm64. `overhead/bison/Imakefile` still builds it but does not install it. System `/usr/bin/bison` used instead, with `mkparser` patched to match modern bison's output format.
- **Typed dispatch for 9+ arg methods** — the class preprocessor (`overhead/class/pp/class.c`) was patched to emit fully-typed function pointer casts for methods whose argument count exceeds the 8 arm64 integer registers, fixing the LP64 variant-2 stack-spill ABI bug.
- **System libraries over vendored copies, where the vendored one falls short** — zlib (macOS), OpenSSL and libjpeg-turbo (Homebrew) are external build prerequisites, listed in `quickstart.md` and located through `config/darwin/system.mcr`. libjpeg replaced the vendored 1992 IJG v4 copy on 2026-11-14, because it couldn't decode progressive JPEGs. It's linked statically into `jpeg.do`, as the vendored archive was.
- **Run AUIS binaries from native Terminal.app** — VS Code's integrated terminal intercepts SIGSEGV exception delivery and leaves crashing processes suspended/unkillable. Use Terminal.app or iTerm2 for all `ez`/`runapp` testing.

---

## LP64 bug classes fixed

The codebase was written for ILP32 (32-bit int, long, pointer). Six distinct bug classes have emerged on arm64 LP64 so far; the first five have been identified and swept, the sixth is confirmed but not yet tree-wide audited. See `porting-assessment.md` §12–§19 for full analysis (the table below predates that section numbering; §19 covers variant #6).

| Variant | Root cause | Scope |
|---|---|---|
| #1 Pointer truncation | Undeclared pointer-returning fn → implicit `int` return → 32-bit truncation | 23 sites fixed with local `extern` decls |
| #2 Stack spill | >8 args through `void(*)()` → arm64 drops 9th+ arg | classpp: typed casts for argcount ≥ 8 |
| #3 Zero-extension | `int -1` const through untyped dispatch, `long` receiver sees `0xFFFFFFFF` | `(-1L)` in observe.ch, value.ch, class.h |
| #4 scanf %d | `%d` writes 32 bits into `long*`; upper 32 bits garbage | Full tree audit; 11 real bugs fixed |
| #5 Dispatch int/long | Negative `int` arg through untyped dispatch to `long` param, sign bit lost | lpair, panel, dialog, dialogv, table, fad, srctext, eq, metax; full sweep committed |
| #6 `.ch`/wrapper vs. real-impl width drift | Class wrapper forwards a `.ch`-typed pointer to an independently-declared bare K&R function whose real out-param width disagrees; invisible, no compiler warning either direction | 5 confirmed instances so far (`MS_GetConfigurationParameters` 07-18, `MS_ParseDate` + `MS_GetDirInfo`/`MS_GetNewMessageCount`/`MS_GetSubscriptionEntry`/`MS_NameChangedMapFile` 07-24), all in `ams/libs/ms`; not yet tree-wide audited — see porting-assessment.md §19 |

---

## Chronological log

### 2026-06-24 — Darwin platform bootstrap

- Created `config/darwin/system.h` (BSD/POSIX, derived from i386_Linux)
- Created `config/darwin/system.mcr` (XQuartz at `/opt/X11`, Homebrew at `/opt/homebrew/bin`, `LEXLIB = -ll`)
- Created `config/site.h` (empty placeholder), `config/site.mcr` (`#undef AMS_ENV`, `#undef ANDREW_MALLOC_ENV`)
- `overhead/class/pp/class.c`: replaced manual `malloc`/`realloc` decls with `#include <stdlib.h>`
- Fixed `platform.tmpl`: imake defines `__DARWIN__` not `__MACH__` — platform detection was silently never matching
- Set `DEFAULT_ANDREWDIR_ENV` to `andrew-6.4/build/` for in-tree bootstrap
- Class preprocessor compiles, runs, and correctly processes `bp.ch` through the full class hierarchy

### 2026-06-25 — Base class chain, full tree, dynamic loader

- `overhead/class/lib/class.h`: replaced `#ifdef _IBMR2` block with clean `#include <stdlib.h>` + `#include <errno.h>`
- `atk/basics/common/dataobj.c`: added missing `#include <andrewos.h>`
- Base class hierarchy compiles: `traced.c` → `observe.c` → `dataobj.c` → `bp.c`
- Darwin `system.h` fixes: `NEWPGRP()` takes no args (POSIX), `FILE_HAS_IO` uses `_r` not `_cnt`
- `make dependInstall` runs end-to-end; 62 `.do` files built
- Created `overhead/class/machdep/darwin/`: `doload.c` (dlopen/dlsym), `doload.h`, `makedo.csh`, `classproc.c`
- `class/lib/Imakefile`: exclude `entry.o`/`globals.o` on Darwin (not needed with dlopen)
- Added `CLASS_CTRAMPOLINE_ENV` to `darwin/system.h` (C-based lazy class loading, no x86 asm trampolines)
- Class preprocessor: enabled `usePrototypes = TRUE`; added `GenerateForwardDecls()` to auto-emit `struct X;` forward declarations

**Mass modernization (attempted and reverted)**
- Ran `revival/tools/modernize` across all 916 `.c` files → silently damaged 16+ files; error count jumped to >2000
- Reverted all `.c` files to trunk
- Policy going forward: fix surgically; do not run mass modernizer

### 2026-06-29 — Surgical fixes, static methods, bison

- Added `-std=gnu89 -Wno-return-type` to `config/darwin/system.mcr`
- `overhead/util/lib/` fixes for zero-error overhead: `fdplumb6.c` (`dirfd()` replaces `d->dd_fd`), `times.c` (Darwin tz macros conflict), `usignal.c` (const `sys_siglist`), `profile.c` (missing `extern char *AndrewDir()`)
- Created `revival/tools/fix-static-methods`: strips `static` from class method definitions so `dlsym` can find them; 21 files
- `overhead/util/hdrs/util.h`: fixed implicit-int extern declarations
- `sys_errlist`/`sys_nerr`: removed stale K&R extern decls across 10 files; replaced with `strerror(errno)`
- `extern char *malloc()`/`realloc()`: removed stale K&R decls from 8+ files that conflicted with `<stdlib.h>`
- Vendored bison disabled: `overhead/bison/Imakefile` wraps `InstallProgram` in `#ifndef sys_darwin`
- `config/andrew.rls` `Parser()` macro: added `-o classname.tab.c` so modern bison produces the expected filename (`.gra` extension was causing silent mismatch)
- Note: `atk/ness/objects/ness.gra` uses Andrew bison's multi-character-string-token extension; not yet handled

### 2026-06-30 — Compile phase complete: 278 .do files, zero errors

- Created `revival/tools/fix-missing-static-decl`: adds `static` to K&R forward declarations missing it; handles block-scope exclusion, `#ifdef` depth, trailing comments
  - Three names skipped (collide with stdlib): `abs` (deleted; libc version identical), `fmax`/`fmin` → `funs_Max`/`funs_Min`, `getline` → `lset_GetLine`
- Found and fixed `fix-static-methods` bug: Pattern A regex silently dropped K&R parameter lists in 16 files; repaired via trunk diff comparison
- **Lesson**: `make -k` exit 0 does not mean zero errors. Compile-verify each individual file a tool touches before committing.
- `mkparser` patched for modern bison output (3 incompatibilities): `YYFLAG` → `YYPACT_NINF`, `reduceActions` end-marker, Allman-style brace on separate line
- `eqparse.gra`: hand-fixed `union ptr x(), value;` split into two statements; removed duplicate static decl
- Remaining errors cleared: `figio.c`, `fad.c` (missing K&R param type decls); `xcursor.c`, `unknown.c`, `srctext.c` (missing `#include <util.h>`); `mkcon.c`, `helpdb.c` (`close()` on FILE*/DIR* → `fclose()`/`closedir()`); `xgraphic.c` (NULL assigned to XID → 0); `org.c`, `suiteta.c`, `srctextv.c` (long/pointer attribute casts); `cel.c` (`getline` rename); `spread.c`, `table.c`, `tabio.c`, `box.c` (malloc extern decls); `chart.c` (`<values.h>` guarded out); `profile.c` (BSD a.out profiling guarded out); `atk/basics/lib/Imakefile` (added `LOCALINCLUDES`); `basics/x/Imakefile` (`-DXLIB_ILLEGAL_ACCESS`)
- `make dependInstall` (no `-k`): **278 `.do` files, 602 headers, exit 0**

### 2026-06-30 — Runtime: ez launches

- VS Code terminal masks SIGSEGV as unkillable hang — always run from native Terminal.app
- LP64 #1: `AndrewDir()` called without prototype → implicit `int` return → pointer truncated on arm64; fixed 23 sites with local `extern char *FunctionName()` declarations
  - Key files: `andrwdir.c`, `andydir.c`, `xbasedir.c`, `localdir.c`, `environ.c`, `genstatl.c`, `runapp.c`, `setprof.c`, `whichdo.c`, `fdplumb4.c`
- `ez` now launches past `class_Init` and draws a real window

### 2026-06-30 — Class preprocessor ABI fix (LP64 #2)

- Root cause confirmed: arm64 never emits `str` for the last stack-spilled argument when calling through `void(*)()` with >8 args; `sbuttonv__DrawBorder` (10 args) received stale stack content
- `usePrototypes` split into `usePrototypesImport` (dispatch macro casts, default TRUE) and `usePrototypesExport` (forward decls, default FALSE for K&R compatibility)
- Typed casts emitted only for methods with `argcount >= 8` (9+ total args); below that threshold, all args fit in registers, no stack store needed
- Additional fixes in same pass: `InitializeObject` prototype (2 params), `FinalizeObject` delegated to classproc loop, `classhdr` alias added to `class.h`, unnamed `.ch` parameters fixed (`event.ch`, `sbutton.ch`)
- Call sites: `(long)(void *)ptr` casts added in `metax.c`, `helpaux.c`, `txtvcsty.c`, `compchar.c` for `AskForStringCompleted` cookie params

### 2026-07-01 — LP64 #3: observer destroy zero-extension; UAF crash

- `observable_OBJECTDESTROYED = -1` passed as `int` through untyped dispatch; arm64 zero-extends to `0xFFFFFFFF`; `bufferlist__ObservedChanged` comparison never matched; freed buffer stayed in list; checkpoint timer UAF crash ~30s after file close
- Fixes: `observe.ch` → `(-1L)`, `value.ch` → `(-1L)`, `class.h class_VERSIONNOTKNOWN` → `(-1L)`
- `ez` now runs stably; checkpoint timer fires repeatedly without crashing

### 2026-07-01–07-02 — Xft anti-aliased rendering + symbol fonts

- `config/darwin/system.mcr`: added `HAVE_XFT`, `XFTLIB`, `XFTINCDIR`, `STD_DEFINES`, `XBINDIR = bin` (fixes bdftopcf/mkfontdir paths)
- `xfontd.c`: added `XftFont *xft` field to `struct fcache`; open Xft for iso8859/iso10646 fonts; exclude `adobe-fontspecific` (Symbol encoding, not Unicode)
- `xgraphic.c`: Xft rendering path in `DrawChars`; per-character clip to advance-width cell (prevents right-side bearing bleed on incremental erase); `graphic_INVERT` excluded from Xft gate (XOR erase must use X11 GC path)
- Xft menu rendering attempted and reverted; menus work acceptably on X core path
- Symbol fonts: `overhead/fonts/fonts/adobe/Imakefile` — `symba8..22` DeclareFont outside `ISO80_FONTS_ENV` guard; `xmkfontd/Imakefile` uses `INSTLIBFLAGS` (0664) not `INSTINCFLAGS` (0444)
- `xset fp+ build/X11fonts && xset fp rehash` required after each build (cannot automate — X server live state)

### 2026-07-01 — LP64 #4 (first instance): raster %d/%ld

- `raster__Read`/`rasterio__ReadImage`: `long width, height` read with `%d` → upper 32 bits garbage; caused range-check false positive, skipped `\enddata` scan, consumed remaining document as literal text, hung on "go to end"
- Fixed 7 `fscanf` calls across `raster.c` and `rasterio.c`: `%d`→`%ld`, `%x`→`%lx`

### 2026-07-02 — LP64 #4 full audit + LP64 #5 sweep

**scanf audit (141 hits; 11 real bugs):**
- `layout.c:235` — `long left,top,width,height` with `%d` → `%ld`
- `label.c:106` — `long style,size` with `%d` → `%ld`
- `raster/lib/xbm.c:175` — `long value` with `%d` → `%ld`
- `annot/icon.c:228`, `annot/ps.c:206` — `long haschild` with `%d` → `%ld`
- `nesst.c:131` — `long id` with `%d` → `%ld`
- `dialog.c:202,217` — `long textid` reading `\begindata` IDs with `%d` → `%ld`
- `be1be2.c:373,382` — `long TabCount,TabLoc` with `%d` → `%ld`
- `ness.c:598` — `long syntaxlevel` with `%d` → `%ld`
- `ex11–13,16/hello.c`, `ex17–19/hello.c` — `long hw->x,hw->y,dobjObjId` with `%d` → `%ld`

**LP64 #5 dispatch int/long fixes:**
- `lpair.c lpair__Init`: `long x` → `int x` (value never needs 64-bit range; sign extension then correct)
- `panel.c`: `(long)16384` and `(long)-16384` casts at `style_SetNewLeftMargin`/`SetNewIndentation` call sites
- `xim.c DoTransientGeometry`: `int *left,top,width,height` → `long *`; `DoCreateTransientWindow` locals same; `ReConfigurePopups`: intermediate `int` for XGetGeometry, copy to `long` before config call
- `dialogv.c dialogv__DesiredSize`: `int oldheight` → `long`
- `table/update.c updateValue`: `int x,y,rightshim` → `long`
- `fad.c fad__Read/Write`: `int p1x..p2y` → `long`; `%d`→`%ld` in fscanf/fprintf; `(long)LABELFLAG` casts
- `fadv.c`: `(long)` casts at 5 `fad_setpoint` call sites using LABELFLAG/fad_iconnum/char codes

**fad animation fixes:**
- XOR ghost: `graphic_INVERT` added to XFT bypass (`graphic_INVERT ≠ graphic_XOR`; Xft alpha-blends instead of XOR-canceling)
- `$T 0` timing: `queup()` applies 30ms floor for zero-delay frames (modern hardware runs <1ms/frame, draining animation invisibly)

### 2026-07-03 — Clean-clone bootstrap fix; LP64 audit round 2

- `overhead/class/machdep/darwin/doload.c`, `classproc.c`, and generated Makefiles were not in fossil; added. Fresh clones now build. Note: first-time clone needs `make World`, not `make dependInstall`.

**LP64 variant-5 audit round 2 — style attribute reads, eq marks, figure sentinel:**
- `style.c style__ReadAttr`: `int operand` → `long operand`; all 11 style dispatch calls in the `.ez` attribute reader (`SetNewLeftMargin`, `SetNewRightMargin`, `SetNewIndentation`, top/bottom margins, interline/interparagraph spacing, above/below, font size, font script, tab) now correctly sign-extend negative operands from `atoi`. Verified by `otool` disassembly: unfixed binary emits `mov x2, x0` (zero-extends), fixed emits `sxtw x2, w0` (sign-extends) after each `bl atoi`.
- `figure.ch figure_NULLREF`: `-1` → `-1L`; sentinel used in parent-pointer comparison through untyped dispatch (LP64 #3 pattern, same as `observable_OBJECTDESTROYED`)
- `eq.c eq__Insert`: `mark_UpdateMarks(..., -1)` → `(long)-1`; delete-size sentinel zero-extended to `4294967295` without the cast, corrupting all marks in the equation editor on each character delete
- `tscript.c`, `srctext.c`, `metax.c`: `(long)` casts on negative literals at `style_SetNewLeftMargin`/`style_SetNewIndentation` call sites (missed in round 1 sweep)
- `readscrb.c`: `(long)-2` at `style_SetFontScript` call (file not in active build; pre-emptive)

### 2026-07-04 — fnotev rendering fix

- `fnotev.c DesiredSize/DoUpdate`: box height from fontdesc newlineHeight; marker glyph centered (BETWEENTOPANDBOTTOM|BETWEENLEFTANDRIGHT) — old ATTOP|ATLEFT pushed baseline past box bottom on scalable fonts

### 2026-07-04 — helpa: Shrink Programs List fix

- `help.c ToggleProgramListSize` (shrink branch): fallback directory lookup used `SETUP_PANELSDIR` → `DEFAULT_PANELSDIR` (`/help`), but `help.programs` actually lives under the lib dir. Since `HelpPanelsDir` is never configured, the small-list file was never found, silently falling through to the extension-enumeration fallback over `/help` — producing a big list that looked just like "expand," so "Shrink Programs List" appeared to do nothing.
- Fixed to match the working init-time chain in `helpaux.c` (`InitializeObject`): `SETUP_PANELSDIR` → `SETUP_LIBDIR` → `DEFAULT_LIBDIR` (`/lib`).

### 2026-07-04 — helpa: list-panel scroll position (LP64 #3 pattern, call-site variant)

- `textv.c textview__InitializeObject`: `self->frameDot = text_CreateMark(dataObject, -1, 0)` — `text_CreateMark` dispatches through the untyped `(struct mark *(*)())` macro; the bare `int` literal `-1` isn't sign-extended to the `long pos` field on LP64, so `frameDot->pos` held garbage (`4294967295`, `8589934591`, etc. observed in lldb) instead of the sentinel `-1`.
- `DoUpdate`'s `mark_GetPos(self->frameDot) != -1` check (`textv.c:1231`) then spuriously fired on every first redraw, computing a scroll position from garbage input that landed near the end of the document — this is what made `helpa`'s Programs list open scrolled to the bottom instead of the top.
- Same root mechanism as LP64 #3 (`observable_OBJECTDESTROYED`), but the `-1` is a bare call-site literal rather than a named `#define`d sentinel, so it didn't show up in a grep for the earlier fix's constant names.
- Fix: `text_CreateMark(dataObject, (long)-1, 0)`.

### 2026-07-04 — LP64 #3 call-site audit: content enumerate, figure zoom, raster negative

Following the `frameDot` fix above, swept for sibling "bare `-1` literal through untyped class-dispatch macro" call sites (grep pattern and full writeup in `claude-history/roadmap-old.md`; methodology also in `revival/doc/runtime-debugging-guide.md`). Narrowed ~925 raw hits to 22 candidates; confirmed 6 real bugs (receiver actually sign-checks the corrupted value) and fixed all with `(long)-1` casts:

- `content.c`/`contentv.c` (`content__Enumerate`/`content__Denumerate`): `opos`/`pos < 0` is the "enumerate everything" sentinel; corrupted value read as huge positive, silently skipping that path. 3 call sites (`content.c:649`, `contentv.c:134,186`).
- `figv.c` (`ChangeZoomProc`): `rock<0`/`rock>0` decides zoom out vs. zoom in; "Zoom Out" (menu item + `Esc-z` keybinding) passed `-1` through `menulist_AddToML`/`keymap_BindToKey`. Corrupted, Zoom Out would zoom in instead. 2 call sites (`figv.c:129-130`).
- `rasterv.c` (`ModifyCommand`): `rock == -1` selects "invert selection" ("Negative" menu item + `Esc-n` keybinding). Corrupted, Negative would silently do nothing (falls through all the `==` branches). 2 call sites (`rasterv.c:1634-1635`).

Several other candidates from the same grep sweep were confirmed harmless despite passing through the same untyped mechanism (e.g. `view_FullUpdate(...,-1,-1)` width/height args in `figv.c`/`rastvaux*.c` are ignored entirely by the receiving `FullUpdate` overrides, which recompute geometry from the view instead) — not fixed, no observable bug. A few lower-priority candidates (`rectangle_InsetRect` unprototyped-arg risk in `figv.c`'s clip-region code, `environ_GetProfileInt`/`cwp_Search` in the deprioritized messages/AMS subsystem, `tlex_RecentPosition` in the not-yet-working `ness` extension) were left untriaged — see `claude-history/roadmap-old.md`'s "Variant 3 follow-up audit" section.

**Also found, not fixed:** a live Xlib `_XLockDisplay` self-deadlock (single-thread re-entrancy triggered by `MappingNotify`/`XRefreshKeyboardMapping`), discovered incidentally while testing the figure-inset fix above. This supersedes the old "checkpoint timer UAF" theory for the `^V` scroll-hang heisenbug — see `roadmap.md`'s Heisenbugs section.

### 2026-07-04 — figure inset "messy screen": not LP64, a version-skew + error-swallowing bug

`95Summer.ez`'s figure inset (line 674) rendered as raw literal text ("`arrowpos:0 arrow:5 linestyle:0 } $ 0 117 -55287130 451 55288120 $endatt`" visible on screen) instead of a figure, and nothing after it in the document rendered either. Not an LP64 bug — confirmed via `fossil finfo` that `figattr.c`/`figattr.ch` are unmodified since initial import.

- **Root cause 1 — `figattr.c figattr__Read`**: the file's figure objects carry attributes (`arrowsize`, `arrowpos`, `arrow`, `linestyle`) that this 6.3.1 tree's `figattr_NumAttributes`/`attribute_names[]` (only 8 entries: Shade, Color, LineWidth, RRectCorner, FontSize, FontStyle, FontFamily, TextPos) never implemented — a genuine 30-year-old gap (note the unfilled `/* ##new */` placeholder in the read/write switches). The file was authored by a later/extended figure editor. `figattr__Read` returned `dataobject_BADFORMAT` on the first unrecognized attribute name.
- **Root cause 2 — `smpltext.c simpletext__HandleBegindata`**: called `dataobject_Read(newobject, file, objectid)` without checking the return value. When the figure's Read failed partway through, the file position was left mid-object-body (right after the last successfully-read line); the code pressed on regardless, registering the half-read object and resuming plain-text parsing from that misaligned position — which is exactly what dumped the rest of the figure's raw datastream (and desynced everything after it) onto the screen as literal text. Confirmed the same bug exists verbatim in the untested C++ line (`andrew-8.0/atk/text/simpletext.C:938`, `(newobject)->Read(file,objectid);` — same missing check), so no reference fix to port from there.
- **Investigated `/Users/wdc/src/AUIS/patches/official/` before writing new code**: found CMU's own `patch.633` — "Patch to V6 figure to make it accept figures created with later versions, including C++ versions 7.2 and higher" — which is the officially-sanctioned fix for root cause 1. Applied verbatim: commented out the `BADFORMAT` return in the unknown-attribute-name check, added `case figattr_NumAttributes: /* unknown attribute -- ignore */`. No official patch addresses root cause 2 (the `simpletext` error-swallowing); none exists in the C++ line either, so this hardening is new.
- **`smpltext.c` fix**: on a non-`NOREADERROR` return from `dataobject_Read`, destroy the partially-read object, create a fresh `unknown` object (the same fallback class already used when `class_NewObject(objectname)` can't find the type at all), and re-invoke `dataobject_Read` on it. `unknown__Read`'s `RealRead` scans forward honoring nested `\begindata`/`\enddata` depth until it finds the *real* `\enddata{objectname,id}`, so the parser resynchronizes and the rest of the document renders — instead of every failed/version-skewed inset silently corrupting everything after it. Verified the added dispatch calls (`dataobject_Destroy`, `class_NewObject`, the retry `dataobject_Read`) don't reintroduce the LP64 int/-1-through-untyped-dispatch pattern: no new int literals cross a dispatch boundary, `objectid` is the same pre-existing `long` variable passed through unchanged, and `dataobject_Read`'s macro (`dataobj.ih:202-203`) already casts to `long (*)()` so capturing its return in `long readret` is correctly typed.
- Rebuilt and installed `figattr.do` and `smpltext.do`. Verified in `ez`: `95Summer.ez`'s figure now renders correctly instead of raw text.

### 2026-07-04 — Patches directory audit; malloc.ci arena-size fix

Audited `patches/official/` and `patches/contrib/` in full (every file every patch touches diffed against current source) after finding `patch.633` already fixed the `95Summer.ez` figure bug above — full findings in `claude-history/roadmap-old.md`'s "Historical patches audit" section. Two outcomes:

- Applied `contrib/malloc.ci.auis6.3.diff`: `overhead/malloc/malloc.ci` `addarena` computed `x = (A.arenaend - A.arenastart)>>3` where both are `struct freehdr *` — pointer subtraction is in units of `sizeof(struct freehdr)`, not bytes, undercounting the arena-growth heuristic ~20-24x. Fixed with `(char *)` casts. No runtime effect on this build: `ANDREW_MALLOC_ENV` is `#undef`'d in `config/site.h`, no `malloc.o`/`libmalloc.a` exists anywhere in `build/` — we run on system malloc, this file is dead code here. Fixed for source correctness anyway (originally submitted by the current user in 1995). Confirmed `malloc.c`/`pmalloc.c` (which `#include` this file) don't currently compile for an unrelated pre-existing reason (`AbortFullMessage` static/non-static conflict) — out of scope, not touched.
- Everything else already fixed upstream in our 6.3.1 baseline (`figospli.c` spline guard, `unknown.c`'s 3 hunks, `hash.c` use-after-free, `tabs.c` bounds check — all from `patch.631`) or genuinely inapplicable (AMS/`eatmail` patches, `symlink.patch` targeting a `LIBDL_ENV` code path Darwin never defines, and the SGI/NetBSD/Solaris/HP-UX platform ports).

### 2026-07-04 — Figure inset second bug: LP64 `$origin` scanf corruption ("lala land" rendering)

After the `figattr`/`smpltext` parser fixes above, `95Summer.ez`'s figure stopped dumping raw text but rendered as an empty bordered box — correctly sized, nothing drawn inside. A long, methodical elimination process (documented here so it isn't repeated):

- Added temporary `fprintf` instrumentation across the suspected rendering chain (`figv.c`'s `FullUpdate`/`Update`/`InitializeClass`/`UpdateCache`/`RedrawGroup`, `matte.c`'s `matte__Create`, `text.c`'s `"view"` keyword handler, `drawtxtv.c`'s `GenerateLineItems`/`LineRedraw`, `textv.c`'s `InitChildren`/`CreateMatte`) — all showed **zero output**, even after a full clean `make World` rebuild ruled out stale build artifacts.
- Root cause of the false negative: `text__HandleKeyWord`/`matte__Create` are **statically linked into `runapp`** (confirmed via `nm -g runapp`), unlike `figview` which is a genuine dynamic `.do`. Rebuilding/reinstalling `text.do`/`matte.do` had zero effect on the running binary — needed the full incremental-relink recipe (rebuild `.o` → rebuild the owning `.a` via its own `make libfoo.a`, never `ar clq` an existing archive directly → copy to `build/lib/atk/` → `ranlib` → `make runapp` in `src/atk/apps/` → `install -m 755`) documented in memory `feedback_incremental_rebuild`.
- Even after relinking, `matte__Create`'s own `fprintf` never printed despite `lldb` proving the function *does* execute (see below) — an unresolved observability mystery (this build has no `-g`, so `-O`'d code and a debug-info-less `fprintf` apparently don't mix reliably here). Lesson: when program-side logging goes silent but you don't trust "it's not called," switch to `lldb` breakpoints/register reads instead of adding more prints.
- Used `lldb` directly on the running process (`breakpoint set --name matte__Create`, matched hits to specific viewrefs by reading `vr->dataObject` at raw offset `0x38` via `register read`/`memory read`, since no debug info means no named-field `expr` access) and confirmed: `matte__Create` and `figview__FullUpdate` **do** get called correctly for the figure's viewref. The mechanism was never broken.
- Dumped raw memory of the live `figview` instance (`memory read -s8 -fx -c50 $x0`) and found `originx`/`panx` (identified by their position relative to the known-good anchor `scale == figview_NormScale == 8`) holding `0x0000000100000000` — 4,294,967,296 — instead of `0`.
- Root cause: `figure__Read` parses `$origin 0 0` via `sscanf(buf, "$origin %d %d", &val1, &val2)` into `long val1, val2` — the exact `%d`-into-`long` pattern from LP64 bug class #4, flagged early in this investigation and set aside since it wasn't the cause of the *first* bug. `%d` writes only the low 32 bits; a stray `1` in stack garbage landed in the upper 32 bits. `figview__SetDataObject` then does `self->panx = self->originx`, so the corrupted origin propagates straight into the pan offset, translating the entire figure's rendering ~4 billion pixels off-screen. Content was being drawn correctly — just nowhere near any visible clip region.
- Fixed both `figure__Read`'s and the sibling `figure__ReadPartial`'s `$origin` parsing to `%ld %ld`. Swept the rest of the figure package's `sscanf` calls (`figio.c`, `figogrp.c`, `figobj.c`, `figorect.c`, `figoplin.c`, `figotext.c`, `figv.c`) — every other one already correctly used `%ld`; these two `$origin` lines were the only stragglers.
- Removed all temporary `fprintf` instrumentation (`grep -rl DEBUGFIG src/` clean) before final rebuild; verified `strings build/bin/runapp | grep -c DEBUGFIG` is `0`.
- Rebuilt `figure.do` and reinstalled; relinked `runapp` after reverting the (already-removed) debug prints in the statically-linked files. Verified in `ez`: `95Summer.ez`'s figure now renders completely and correctly — boxes, ellipses, connecting lines, all visible.

### 2026-07-05 — AMS_ENV/CONTRIB_ENV newly-activated subtrees: compile fixes and scope decisions

`site.h` turned on `AMS_ENV`/`CONTRIB_ENV`, exposing `ams/`, `atkams/`, `overhead/mail/`, `overhead/eli/`, and several `contrib/` directories to the build for the first time — fresh compile errors never seen before since these trees weren't previously built. Fixed subtree by subtree, verified incrementally (`make install` per directory, not full `dependInstall`), not yet committed pending user's own test build.

**New bug class: static K&R forward-declaration missing `static`** — ~90 instances across 25+ files (`text822.c`, `ams.c`, `stubs.c`, `sendmsg.c`, `parseadd.c`, `qmail.c`, `stats.c`, `vmail.c`, `cuilib.c`, most of `ams/libs/ms/*.c`, `prsdate.gra`, `ltextv.c`, `ptext.c`, `eatmail.c`, others). A `static` function used earlier in the file than its definition, with no prior forward declaration, is implicitly declared with external linkage at first use; the later `static` definition then conflicts (real ISO C rule, not a new compiler behavior — old K&R compilers just didn't enforce it). Fixed by adding `static RetType Name();` forward declarations near the top of each file, matching the existing convention already used elsewhere in these files (e.g. `text822.c`'s pre-existing `static char *fgetsdecoding(), *UnquoteString();`).
- One look-alike that is **not** this pattern: `contrib/time/writestmp.c writestamp__UpdateTime` — a class method, correctly declared non-static (exported, in the vtable) in the auto-generated `.eh`; the `.c` definition was wrongly marked `static`. Fixed by removing `static` from the definition, not by adding a forward decl (the opposite fix). Swept the rest of today's static/non-static hits against their `.eh`/`.ch` for the same class-method mistake — none found.

**Missing prototypes for pointer-returning functions (LP64 #1 pattern)** — `ap_Shorten`, `AndrewDir`, `convlongto64`, `StripWhiteEnds` called without a declaration in scope in several `ams/libs/ms/*.c` and `ams/libs/cui/cuilib.c` files; added local `extern char *Name();` declarations. `overhead/util/hdrs/fdplumb.h`'s fd-leak-tracking macros (`#define opendir dbg_opendir`, `fopen`→`dbg_fopen`, `popen`→`dbg_popen`, `topen`→`dbg_topen`) redirected calls to `dbg_*` wrapper functions with no prototypes anywhere in the tree — fixed once in the shared header (`extern DIR *dbg_opendir(); extern FILE *dbg_fopen(); ...`), clearing ~10 "DIR\*/FILE\* from int" errors across `ams/libs/ms` and `overhead/mail/lib` in one fix.

**`sys_errlist`/`sys_nerr` redeclared with the wrong (non-const) type** — `andmchs.c`, `cui.c` (msclients), `hdlnew.c`, `prims2.c` each had `extern char *sys_errlist[]; extern int sys_nerr;`, conflicting with modern libc's `extern const char *const sys_errlist[]`. Removed the stale redeclarations (already visible via `<stdio.h>`); `andmchs.c`'s `unix_sys_errlist` assignment needed a `(char **)` cast to discard constness for that back-compat global.

**`errno` used as a variable/parameter name** — `ams__vdown`/`amsn__vdown` in `ams.c`/`amsn.c` declared `int errno` as a K&R parameter name, which macro-expands via `<sys/errno.h>`'s `#define errno (*__error())` into invalid declarator syntax. Renamed the parameter to `errnum` in both. (The same token also appears as a plain `extern int errno;` top-level declaration in a few files — harmless there, since it macro-expands into a redundant but compatible re-declaration of `__error()`.)

**Stale BSD `sprintf`-returns-`char*` assumption** — `stubs.c` had `strcat(ErrorText, sprintf(NumDum, "%d", errcause))`, relying on pre-ANSI 4.2BSD `sprintf` returning a pointer to the buffer instead of an int. Split into two statements at both call sites.

**Genuine pre-existing bug, not LP64-related** — `ams/libs/ms/rmvdir.c`: `strcat(NewPref, ':')` passed a `char` literal where a string was intended; should be `":"`. Fixed.

**Class interface signature stale relative to its own implementation** — `ams.ch`/`amsn.ch`/`amss.ch` declared `CUI_RewriteHeaderLineInternal`'s `format`/`strip`/`trust` params as by-value `int`, but the real implementation (`ams/libs/cui/cuilib.c`) and every caller (including `sendmsg.c`'s `ValidateHeader`) always passed `int *`. Fixed the three `.ch` files to declare `int *format, *strip, *trust`, matching reality, rather than changing working call sites to match a wrong interface.

**Non-mechanical fixes:**
- `atk/syntax/parse/Imakefile` hardcoded `$(BASEDIR)/bin/bison` (the vendored, disabled fork) for its `testparse` test program's `foo.tab.c` rule, instead of using the already-established system-bison approach (see 2026-06-29 entry above). Changed to plain `bison`.
- `config/darwin/system.mcr` was missing `RESOLVER_LIB`. macOS renames resolver symbols (`res_init`/`res_send`/`res_mkquery`/etc.) to `res_9_*` in `<resolv.h>` unconditionally (not gated by `BIND_8_COMPAT`) and ships them in `libresolv`, not `libc`; anything statically linking `overhead/mail/lib/rsearch.c`/`valhost.c`'s DNS host-validation (reachable from `ams/libs/ms/mswp.c`'s `ValidateMailHostName`) needs it. Added `RESOLVER_LIB = -lresolv`.
- `overhead/mail/lib/rsearch.c`/`valhost.c`: old BIND4-style resolver type names (`HEADER`, `PACKETSZ`, `MAXDNAME`, `QUERY`, `NOERROR`, `NXDOMAIN`, `C_IN`) aren't defined by `<arpa/nameser.h>` on Apple platforms unless `BIND_8_COMPAT` (or `BIND_4_COMPAT`) is defined before the include (`#ifndef __APPLE__` guards the automatic define). Added `#define BIND_8_COMPAT` before the include in both files.
- `overhead/mail/metamail/metamail/uue.c`: a local `getline(buf, size, fp)` helper (K&R signature: `char *, int, FILE *`) collided with POSIX.1-2008's `ssize_t getline(char **, size_t *, FILE *)`, now declared by `<stdio.h>`. Renamed to `uue_getline`.
- `overhead/mail/cmd/decodeid.c`: `main(argc, argv)` declared `argv` as `unsigned char **`, which modern clang rejects (`main`'s second parameter must be `char **`). Changed to `char **`; the two call sites already cast to `(char *)`.
- `overhead/eli/lib/elil.flex` (symlinked from `elil.l`), `overhead/eli/lib/prims2.c`: same stale `extern char *realloc()` / `sys_errlist` patterns as above.

**Deferred, conditionalized out of the build (not mechanically fixable):** `contrib/tm`, `ams/msclients/vui`, `ams/msclients/cui` — curses-style terminal mail clients on the pre-POSIX BSD `sgtty` API (`TIOCGETP`, `struct sgttyb`, `CBREAK`/`RAW`/`CRMOD`), removed from the kernel decades ago; a clean compile wouldn't produce working terminal I/O without a real `termios` port. `messages` (the GUI `ez` client) is the primary destination, so these are low priority. Gated behind `MK_TM`/`MK_CUI`/`MK_VUI` in `contrib/Imakefile`/`ams/msclients/Imakefile` (all previously unconditional or near-unconditional). Full rationale in `porting-assessment.md` §7a.

**Variant 3 sweep (bare `-1` through untyped class dispatch), AMS subsystem** — grep sweep of today's touched trees found 6 call sites: `environ_GetProfileInt("*.width"/"*.height", -1)` window-size defaults in `messwind.c`, `msgsa.c` (×2), `folders.c`, `sendmsg.c` (dispatched through `environ.ih`'s `(long (*)())` cast to a `long defaultValue` parameter); and `ams/delivery/trymail/trymail.c`'s `cwp_Search(..., -1, ...)` (flagged by name in `claude-history/new-tree-porting-prompt.md`, in the currently-inactive `AMS_DELIVERY_ENV`/`WHITEPAGES_ENV` code path). All fixed with `(long)-1` casts. In practice the `GetProfileInt` sites likely weren't causing visible bugs — the corrupted value gets truncated back to a 32-bit `int` by the next dispatch hop (`ams_InstallInNewWindow`'s `int w, h`), which happens to recover the correct `-1` bit pattern by coincidence — but fixed anyway per the doc's prescribed remedy rather than relying on that coincidence.

**Follow-up: two link-time errors found by the user's first full `make dependInstall` (no `-k`) since these fixes** — both in `ams/msclients/nns`, the one `msclients` subdir left in the build (`cui`/`vui` deferred, see above):
- `overhead/util/lib/getla.c`'s `getla()` read system load average via `/dev/kmem` + `nlist("/vmunix", ...)` — 1980s BSD kernel-introspection technique; Apple's libc ships the `<nlist.h>` header for source compatibility but no `_nlist` symbol at all, so anything calling it fails at link time, not compile time. Added an `__APPLE__` branch using the portable `getloadavg(3)` (`<stdlib.h>`), following the file's existing precedent of a platform-specific stub (`#ifdef NeXT` already returned a dummy `0.0`). `getla_ShutDown()` (closes the `/dev/kmem` fd) is a no-op on the new path since `getloadavg()` is stateless.
- `ams/msclients/nns/Imakefile`'s `ProgramTarget` link line didn't reference `${RESOLVER_LIB}` (see the `RESOLVER_LIB` fix above) — `nns` is the one other `libmail.a` consumer besides `messages` that reaches `valhost.c`/`rsearch.o`'s `res_9_*` symbols. Added `${RESOLVER_LIB}` to its link libs.

Both errors were pre-existing bugs the day's other fixes exposed by getting far enough to reach the link step — not regressions introduced by anything above. Verified each fix by rebuilding its directory in isolation (`overhead/util/lib`, then `ams/msclients/nns`); full-tree `dependInstall` re-run pending.

**Follow-up: runtime segfault in `messages`, LP64 #1 pattern recurring in never-before-built code** — user ran `messages` after the above fixes and hit `EXC_BAD_ACCESS` in `_platform_strlen`, called from `amsn.do`'s `CkAMSCellConfig` via `CheckAMSConfiguration`/`amsn__InitializeClass`. Root cause: `overhead/mail/lib/mailconf.c`'s `CkAMSCellConfig` calls `AndrewDir(NULL)`/`LocalDir(NULL)` with no prototype in scope — the same missing-prototype pointer-truncation bug already fixed at 23 other sites on 2026-06-30, but `overhead/mail` was never built/audited before `AMS_ENV` was turned on this session, so this instance was never caught. Fixed with local `extern char *AndrewDir(); extern char *LocalDir();` declarations. Swept all trees touched this session for the same bare (non-`environ_`-wrapped) call pattern and fixed 5 more active files: `ams/libs/ms/init.c` (both), `ams/libs/ms/hdlnew.c`, `atkams/messages/lib/stubs.c` (`LocalDir` only), `overhead/mail/metamail/metamail/metamail.c`, `overhead/mail/metamail/metamail/mailto.c`, `overhead/eli/lib/prims1.c`. Calls through the `environ_AndrewDir(...)` macro (`sendaux.c`, `ams.c`, `contrib/srctext/html/html.c`) were already safe — that macro dispatches through the class vtable with an explicit `(char *)` cast, the correct pattern, not the bug. All 6 fixed files rebuilt clean (`make install` per directory); `messages` retest pending.

**`messages` runs (2026-07-05)** — "mail (Private BB; 0 new of 0)" confirmed in the folder panel on the primary host. All 14 fix commits plus a docs commit checked into fossil.

**Follow-up: `messages` segfaults on second host (`spoon`), same fossil checkout — two more LP64 bugs found via lldb** — user rebuilt the identical tip revision on `spoon` and got an immediate real `SIGSEGV` (confirmed via plain `lldb ./messages` / `run -d` / `bt` in a remote-login shell; the earlier "process is gone" symptom was specific to however it was launched before, not a codesigning issue). Backtrace: `amsn.do CUI_GetHeaders` (in `ams/libs/cui/cuilib.c`) → `amsn__CUI_GetHeaders` → `captions.do captions_InsertCaptions`/`captions__InsertUpdatesInDocument` → `folders.do folders__ReadMail`/`folders__UpdateMsgs` → `msgsa.do messagesapp__Start`. Crash instruction (`ldurb w8, [x22, #-0x15]`) decoded to `AMS_GET_ATTRIBUTE`/`AMS_ID` arithmetic on a wild `s` pointer inside `CUI_GetHeaders`'s header-scanning loop, address `0x16fe00014` (stack-range, consistent with `s` having walked far past its buffer). Two distinct `long`/`int` mismatches in `CUI_GetHeaders`'s signature, both invisible at compile time since none of the crossings have a real prototype in scope:

- **`startbyte` (by value)**: `long` in `cuilib.c`'s `CUI_GetHeaders` (and in the dormant, already-correct `ams/libs/snap/cuisnap.c`), but `int` in `ams.ch`/`amsn.ch`/`amss.ch`, their `.c` implementations, and the real driving variable — `atkams/messages/lib/capaux.c`'s `totalbytes`, accumulated across `InsertUpdatesInDocument`'s header-read loop. Register-garbage-dependent, hence host-specific: fine here, crashed on `spoon`.
- **`nbytes`/`status` (by pointer, worse)**: same `long` vs `int` split, but as pointee types (`long *` vs `int *`). `ms/libs/ms/headers.c`'s `MS_HeadersSince` — the function that actually fills these in for the local-mailbox path — declared `int *numbytes, *bytesleft`; `cuilib.c`'s `CUI_GetHeaders` and everyone above it read them back as `long *`. `cuisnap.c`'s dormant SNAP variant already had `long *` throughout, confirming `headers.c` was the file that never got updated, not the other way around.

Fixed end to end: `ms/libs/ms/headers.c` (`MS_HeadersSince` signature + one `%d`→`%ld` debug format), `ams.ch`/`amsn.ch`/`amss.ch`, `ams.c`/`amsn.c`/`amss.c`, `atkams/messages/lib/capaux.c` (`totalbytes`/`numbytes`/`status` → `long`), `foldaux.c` (`numbytes`/`bytesleft` → `long`), and — for forward-compatibility since `MS_HeadersSince`'s signature changed — the dormant SNAP-server side `ams/ms/ms.c` (`SNAP_ENV` currently off). All rebuilt clean (`make install`, zero errors, warnings only). `messages` retest on `spoon` pending.

**Deferred, conditionalized out of the build: `contrib/bdffont`** — its parser splits bison's output across a generated `bdfparse.tab.c` and a hand-maintained `bdfparse.act` (grammar action bodies) that doesn't exist anywhere in the tree — no fossil history, no generating rule. `overhead/mkparser` is a working tool but for a different, merged-output scheme; doesn't apply. Reconstructing `bdfparse.act` means hand-writing parser actions from the grammar with nothing to verify against — not a mechanical fix. (Same broken convention also exists in `atk/ness/type`, `atk/ness/objects`, and `atk/syntax/parse`'s `testparse`, but none of those are currently reachable — `atk/ness` needs `MK_NESS`/`MK_AUTHORING`, undefined; `testparse` isn't part of `make install`.) Along the way, fixed `contrib/bdffont/Imakefile`'s bison invocation itself (`bison -d -r -n` — modern bison's `-r`/`--report` requires an argument and was swallowing the following `-n`, a separate flag error unrelated to which bison binary runs) to `bison -d -v`; this let the build reach the real blocker. Gated `bdffont` behind `MK_BDFFONT` in `contrib/Imakefile` (was unconditional). Full rationale in `porting-assessment.md` §7b.

### 2026-07-07 — cui builds: sgtty was a red herring, real bug was a missing link flag

User enabled `MK_CUI` in `config/site.h` and ran a full build; `cui.c`,
`cuifns.c`, `unixmach.c`, and `morprntf.c` all compiled clean (only the usual
K&R deprecation warnings) — the failure was at the final `cuin` link step,
with the exact same undefined symbols as `nns`'s 2026-07-05 fix:
`_res_9_dn_expand`, `_res_9_dn_skipname`, `_res_9_init`, `_res_9_mkquery`,
`_res_9_send`, all referenced from `libmail.a` (`valhost.o`, `rsearch.o`),
pulled in transitively through `libcui.a`/`libcuin.a`.

Before applying that fix, checked whether `cui`'s BSD-`sgtty` reference
(the reason it was deferred/conditionalized in the first place, see
`porting-assessment.md` §7a) was actually the blocker. It wasn't: the only
sgtty code anywhere in `ams/msclients/cui/*.c` is a `#ifdef POSIX_ENV`/
`#else` fallback in `cui.c`'s `GetBodyFromCUID()` (under the rarely-built
`METAMAIL_ENV`), and `POSIX_ENV` is unconditionally defined by
`config/darwin/system.h:79-80` — so the `termios` branch is the one that's
always compiled on this platform; the sgtty `#else` was already dead code.
`cui` also doesn't use curses at all (unlike `vui`), so the "curses-style
sgtty client" description in `porting-assessment.md` §7a was never accurate
for `cui` specifically — it was written generically for the `tm`/`vui`/`cui`
group without checking each one.

Real fix: `ams/msclients/cui/Imakefile`'s `ProgramTarget` lines for `cuin`/
`cuis` never got `${RESOLVER_LIB}` appended, unlike `nns` — presumably missed
on 2026-07-05 because `cui` was still gated off (`MK_CUI` undefined) and
untested at the time. Added `${RESOLVER_LIB}` to both lines, regenerated the
Makefile (`make Makefile`), relinked (`make cuin`), installed (`make
install`). Zero errors; `build/bin/cuin` is a real arm64 Mach-O, `build/bin/cui`
symlinked to it as before.

Applied the identical one-line fix to `ams/msclients/vui/Imakefile`'s
`vuis`/`vuin` lines for consistency (same gap, same cause). `vui` does not
yet build far enough to benefit from it, though — it fails at compile time in
`andpnlm.c` on undeclared `CM`/`SO` termcap globals, a real and separate
curses-port issue, deferred per `porting-assessment.md` §7a. `contrib/tm`
untouched.

Net effect: `cui` is no longer deferred. It builds, links, and installs.
Cleared the way for the "cui + gendemo" roadmap item — `gendemo` needed a
working `cui` to populate the `amsdemo` demo folder, not a `termios` port.

Updated `porting-assessment.md` §7a to drop `cui` from the sgtty-deferred
list and record the real story.

### 2026-07-07 — gendemo: cwd bug, then a new bug class (modern-flex init-flag polarity)

`gendemo` (`build/etc/gendemo`, a csh script) appeared to run — processed
all 23 demo posts, "Reconstructed folder" message printed — but `messages`
showed the folder empty. Two independent bugs, found in sequence:

**Bug 1 — `gendemo` reads its post data relative to cwd, not `$ANDREWDIR`.**
The script's `while (! -e d$i.heads) break` loop looks for `d1.heads`,
`d1`, ... `d23.heads`, `d23` in the current directory. Those files live only
in `src/ams/demo/` and are never installed anywhere (`Imakefile` only
installs the script itself and `amsdemo`, not the `d*` data files). Running
`gendemo` from anywhere else silently breaks out of the loop on the first
iteration, creates the folder via `cui ... create`, and produces zero posts.
Fix (for this session): `cd src/ams/demo` before invoking `gendemo`.
`ANDREWDIR` is only used to locate the `cui` binary and `etc/arpadate`, not
the post data — the "wizard mode gendemo" doc paragraph in the Imakefile
implies but doesn't state the cwd requirement.

**Bug 2 — `cui`'s final `recon` step segfaulted.** With cwd fixed, `gendemo`
copied all 23 posts, then crashed during the `recon` step's caption-building
pass. `lldb` backtrace: `mail_parseyylex` (`overhead/mail/lib/parsel.c`) →
`locallexer` → `parser_Parse` → `ParseAddressList` → `FindPrettiestFromString`
→ `FindPrettiestName` → `BuildCaption` → `MS_ReconstructDirectory`. Crash
instruction: `strb w8, [x21]` writing through a NULL `mail_parseyy_c_buf_p`.

Root cause: **`parsel.c` has no fossil history** — it's regenerated at build
time from `parsel.flex` (`FlexOrLexFileRule`/`LexWithReplacement(parsel,
mail_parseyy)`) — and modern flex (2.6.x, what's on this Mac) inverted the
meaning of its internal `mail_parseyy_init` flag relative to the flex this
code was written against in 1994. Old flex: nonzero meant "please
reinitialize on next call." Modern flex: nonzero means "already initialized,
skip buffer setup." `parseadd.c`'s `ParseAddressList` calls `pareset_lexer()`
before every parse (`overhead/mail/lib/parsel.flex:220`), which did
`yy_init = 1;` — under modern flex this poisons the flag *before the first
lex call ever happens in the process*, so `mail_parseyylex()` skips creating
its scan buffer entirely, leaving the static `mail_parseyy_c_buf_p` at NULL.
First address parse in the process, first line of the function, NULL write.

Fix: `pareset_lexer()` → `yyrestart(yyin)` (renamed by the build's sed step
to `mail_parseyyrestart(mail_parseyyin)`). `yyrestart` is flex's actual
public API for "reinitialize the scanner for new input" and has been stable
across every flex version since the code was written — the bug was bypassing
that stable API to poke a private, version-dependent internal flag. Rebuilt
`libmail.a`, relinked `cuin`/`cui`. `recon` completes cleanly and repeatably
now ("Reconstructed folder ~/.MESSAGES/amsdemo with twenty-three entries").

**Same bug, second instance: `overhead/eli/lib/elil.flex`.** ELI ("Embedded
Lisp Interpreter," the basis for FLAMES, AMS's mail-filtering language) has
an identical hand-written `reset_lexer()` (called from `eliy.gra` before
every parse) doing the same `yy_init = 1;` poke, generated via the same
`FlexOrLexFileRule`/`LexWithReplacement(elil, eliyy)` machinery — also
untracked in fossil, also regenerated by modern flex. Same fix:
`eliyyrestart(eliyyin)`. `libeli.a` is linked into `cui`, `amsn.do`
(messages), `nns`, and `overhead/eli/bglisp` (ELI's own test REPL) — rebuilt
`libeli.a` and relinked all four. (`vui` still doesn't compile for the
unrelated pre-existing curses/termcap reason noted above; `ams/ms` has no
generated Makefile yet, not part of the current build.)

**Verification:** static — confirmed the sed-based prefix rename produces
correct code (`mail_parseyyrestart(mail_parseyyin)`,
`eliyyrestart(eliyyin)`) and both compile clean. Dynamic — `cui`'s `recon`
verified crash-free across multiple repeated runs. `bglisp` (which would
exercise the ELI lexer directly) hangs uninterruptibly at startup in this
sandbox even with `/dev/null` on stdin — a separate, pre-existing issue
unrelated to this fix; not chased further.

**Legacy-platform safety, checked explicitly:** `FlexOrLexFileRule` picks
between the `.flex` source (used when `FLEX_ENV` is defined — unconditional
on Darwin, `system.h:75-76`) and a parallel `.lex` source (for sites without
flex). The `.lex` siblings (`parsel.lex`, `elil.lex` — genuine 1994 fossil
history, not generated) were checked: their `pareset_lexer()`/`reset_lexer()`
are no-ops (`{ return 0; }` / `{}`) — plain AT&T lex has no persistent
scan-buffer state to reset in the first place, so the bug (and the fix)
simply doesn't apply there. The two code paths are selected at Imake time
and can't interact, so this fix carries no risk to any non-flex legacy build.

**Wider sweep, whole tree:** searched all of `andrew-6.4` (not just `src/`)
for `.flex`/`.lex`/`.ll` files and cross-checked against every Imakefile
referencing flex/lex build rules. Exactly four flex-based lexers exist,
total, and all four are now accounted for:

| Lexer | Subsystem | Status |
|---|---|---|
| `overhead/mail/lib/parsel.flex` | mail address parsing | fixed |
| `overhead/eli/lib/elil.flex` | ELI/FLAMES filter language | fixed |
| `doc/mkbrowse/browserpp.flex` | doc browser generator | already correct (`yyrestart(yyin)`) |
| `overhead/class/pp/classpp.flex` | Class preprocessor | no reset-lexer pattern — lexes once per invocation, not exposed |

This bug class is closed out; see `porting-assessment.md` §13 for the
generalized writeup.

**New bug found, not yet fixed:** while re-verifying `recon` repeatedly, hit
an intermittent (not every run) crash in a completely different, unrelated
lexer/parser: `parsedate` → `parser_Parse` → `memmove` heap overrun, building
the date field (`BuildDateField` → `MS_ReconstructDirectory`). This is
bison-generated (`ams/libs/ms/prsdate.c` from `prsdate.gra`, also untracked
in fossil) — a different generator, different subsystem, different failure
shape (data/size-dependent, not a fixed polarity flag) from the flex bug
above. Not investigated further this session; flagged in `claude-history/roadmap-old.md`'s
gendemo section as the next thing to chase.

### 2026-07-09 — M1 rollout begins: classpp `-pi`/`-pe` split, typed-dispatch pilots

`class.c` split `-p` into `-pi` (typed casts on the import/consumer side)
and `-pe` (typed exports) — verified byte-identical default output before
turning either on. This established the M1 rollout protocol used for the
rest of the tree: set `CLASSFLAGS = -pi` for one directory, force header
regeneration, `make Clean; make dependInstall`, fix consumer fallout,
runtime spot-check, commit. Ordered by external-consumer count (fewest
first), not directory nesting — pilots on zero-consumer leaves, core
directories last.

- **Pilot A — `atk/eq`.** Caught a macro-parameter-capture bug in classpp
  itself (positional macro args collided with type tokens under `-pi`),
  fixed structurally in the preprocessor. Also caught a ~35-year-old
  typo: `eq.ch`'s `DoScript` declared a stray `*` on a parameter the
  implementation and every caller treat as by-value.
- **Pilot B — `atk/figure`.** `MoveHandle` was typeless in the `.ch`,
  typed to match the implementation. Established the rock-idiom fix used
  throughout the rest of M1: interface params that carry an opaque
  pointer through a `long` ("rock" parameters) get retyped to `void *`.
  Found a six-file `Build(action, v)` vs. the runtime's `(v, action)`
  argument-order transposition, wrong since 1994, fixed at the
  interface. Logged a new pre-existing figure menu-focus bug (not
  fixed).
- **`atk/raster/lib`.** Zero fallout — all seven codec `.ch`s were
  already accurate. First before/after regression protocol: a
  `convertraster` battery run byte-identical to a saved pre-rollout
  baseline.
- **`atk/frame` through `atk/basics/common` (rollout points 5-9).** The
  rock-idiom retype recurred across `supportviews`, `text`, `support`,
  and `basics/common` — 16 rocks retyped `long`→`void *` across 10
  `.ch` files, ~100 call-site edits in ~50 consumer files. Two
  standalone bugs surfaced along the way: `LinkTree` was missing a
  parent-pointer declaration (`entrstrv`/`entrintv` silently passed
  garbage); `chartv`'s `CaptureString` took the address of the wrong
  variable (`*X` where `&X` was meant). `atk/support`'s `list.ch
  Enumerate` rock turned out to be genuinely dual-use — two callers
  (`dired.c`, `buttonv.c`) pass real `long` integers, ~40 others pass
  pointers — resolved by retyping to `void *` with an explicit cast at
  the two integer call sites, the first rock that wasn't cleanly one
  type or the other. `htmlview.c`'s `message_DisplayString` call had
  its arguments transposed (messages had never displayed); `clockv.c`
  was missing a prototype for a pointer-returning function, the classic
  LP64 truncation pattern.

Full batch-by-batch detail: `porting-assessment.md` §14.

### 2026-07-10 — M1 rollout point 10 (11 batches, whole tree) and point 11: default flip, M1 complete

Point 10 carried the same typed-dispatch rollout through the remaining
`atk` subtrees, `atkams`/`messages`, and `contrib`, delegated batch by
batch (one session + one gate + one runtime check per batch). Recurring
bug shape: a `.ch`'s `InitializeObject`/`FinalizeObject` typed against a
*neighboring* class's self param instead of its own — hit repeatedly
across `rofftext`, `srctext`, `utils`, and `help/src`. Standalone bugs of
note:

- `lexan.c`'s `ParseNumber` passed a `long *` where `TransEscape` takes
  `int *` — a live LP64 bug, fixed with an `int` temporary.
- `noteview`/`stroffetv` defined `ICONSTYLE`/`TITLESTYLE` as the string
  literal `"fontdesc_Plain"` instead of the symbol — a ~35-year
  copy/paste bug truncating a pointer into every note/troff inset's
  font-style `int`. Fixed to the bare symbol plus the missing
  `<fontdesc.ih>` include.
- `ams`/`amsn`/`amss.ch` used `proc`, a file-private typedef unknown
  outside its own file; classpp silently cast it to `int` under
  `gnu89`, truncating function pointers on LP64. Renamed `proc` →
  `procedure`, including in `orgv.ch` (which inherits it — classpp
  reads the *installed* parent `.ch`, so the fix needed a `make
  install` in `atk/org` too).
- `htmlview` surfaced a new pre-existing crash during this point's
  runtime check — see the overlapping-`strcpy` entry below.

**Point 11 (M1 complete):** classpp's typed-dispatch import casts
(`-pi` behavior) became the default; all 50 per-directory `CLASSFLAGS =
-pi` overrides deleted. Every live class in the default build now goes
through typed function-pointer casts — LP64 variant #2 (stack-spill) is
closed tree-wide.

Full batch-by-batch detail: `porting-assessment.md` §14.

### 2026-07-11 — Overlapping-`strcpy` crashes: fifteen call sites, plus a Y2K caption bug

`htmlview`'s crash from the point-10 runtime check and `bush`'s
already-logged `InitTree` crash turned out to share one root cause:
`strcpy` called with overlapping source and destination ranges (self-
referential buffer touch-ups), undefined behavior 1994-era libc
tolerated but Apple's fortified `strcpy` on arm64 does not. Found and
fixed fifteen sites in eight files — `bush`, `org`, `htmlview`, `strtbl`, `label`,
`readtlx`, `calcv`, `commands` — each replaced with `memmove`. (`org`'s
crash had been mis-attributed in an earlier log entry; corrected here.)

Separately: `bldcapt.c`/`shrkdate.c` printed `tm_year` (years since
1900) straight through `%02d` instead of applying `%02d` to `tm_year %
100` in the message caption date — harmless before 2000, wrong (e.g.
"7-Jul-126") once `tm_year` exceeds 99. Fixed both call sites. While re-verifying with
`gendemo`, also staggered its synthetic posts' `Date:` headers and made
`recon.c`'s `MsgListEntry_CompareTimes` break `AMS_DATE` ties using
`AMS_ID`, for deterministic ordering once caption dates could collide at
second granularity.

### 2026-07-11 — `mkparser`/`cparser.c`: fixed-width bison table assumption

Root-caused via `amsdemo`'s caption dates rendering out of order.
`mkparser` (an awk post-processor that adapts bison's generated tables
to Andrew's shared parser engine, used by all five AUIS grammars)
assumed every bison table was a 16-bit `short`. Modern bison narrows
some tables to a single byte per grammar when the value range allows
it; `mkparser`'s generated struct initializer didn't account for the
narrower width, corrupting lookups into the narrowed tables. Fixed
generically in the shared engine rather than per grammar. All five
grammars using `mkparser` (`prsdate`, `eliy`, `eqparse`, `num`,
`parsey`) needed regenerating, since their Makefiles depend on each
grammar's own `.gra` source, not on the `mkparser` tool — `make` had no
reason to know they were stale. See `porting-assessment.md` §15.

### 2026-07-11–07-12 — zip inset enabled, typed for M1 dispatch, solid-black render fixed

`MK_ZIP` enabled in `config/site.h`, bringing `contrib/zip` into the
build for the first time. `contrib/zip/lib`'s ~21 `.ch` files were still
100% untyped 1990s K&R style — the directory had been inert, so the M1
rollout had never reached it. Typing them against the real
implementations took ~479 compile errors to zero, plus six real bugs:
missing K&R parameter declarations in three files, a pointer laundered
through a `long` rock in `zipedit.c`, a transposed-argument bug in
`zipve00.c`'s `DrawString` call, and 13 files' `Build_Object` stub
`peer` params retyped from `long`/`int` to `zip_type_figure`.

Separately, a general core-ATK bug surfaced while gating this work:
`xgraphic.c`'s Xft (anti-aliased text) drawing path never applied the
pane's GC clip to its `XftDraw`, so zoomed-in text in any Xft-rendered,
clip-relying view could bleed outside its own bounds. Fixed with a new
`xgraphic_GetClipBoundingRect` helper mirroring the existing clip
computation; required relinking `libbasics.a`/`runapp` (statically
linked).

zip then rendered as a solid black rectangle at default optimization
(correct at `-O0`). Root cause, found the next day: a classpp
typed-dispatch signedness mismatch — `zip.ch` declared
`Superior_Image_Line_Width` as returning `char` where the implementation
returns `unsigned char`. One-line `.ch` fix plus classpp regeneration; a
tree-wide scan of all 566 `.ch` files found no other instance of the
same mismatch. Same session also fixed a `symtab_add` LP64 NULL check
and a `Line_Dash` uninitialized-output bug. See `porting-assessment.md`
§16.

### 2026-07-12 — calc inset "missing leading characters": rootless XQuartz Xft recomposite lag

Follow-on to the same session's ghost-text fix (see `claude-history/calc-text-rendering-investigation.md`, open bug #1, and its `Outcome` section). After the
AA-erase-by-overdraw fix, a new symptom appeared: typing a multi-character
expression showed only a trailing suffix of the correct string (e.g. typing
`123` displayed `1`, `2`, `23` instead of `1`, `12`, `123`), though the
final `=` result and any single-character string always drew correctly.
Key diagnostic clue from the user: switching window focus away and back
always corrected the display immediately.

Root-caused via a live `XGetImage` framebuffer readback added directly
inside `xgraphic_DrawChars`'s Xft path (`src/atk/basics/x/xgraphic.c`):
after each glyph draw, `XSync` then read back the actual server-side pixel
at the glyph's position. The readback consistently showed the *correct*
painted pixel even at the exact moments the user visually saw the
character missing on screen. That's conclusive: the X server's drawable
genuinely has the right content — the bug is downstream, in getting that
content onto the visible native window surface. Root cause: rootless
XQuartz does not reliably recomposite the native window surface for
Xft/Render-extension draws on their own; a focus change (or anything else
that forces a full recomposite) is what was making the correct pixels
visible.

This also explains a second, broader symptom the user found independently
while root-causing this: typing text on the line above a calc inset (an
ordinary core-X/Xft mixed redraw, forcing a multi-line relayout near the
inset) could leave text invisible until unrelated nearby redraw activity
(typing more text) incrementally "revealed" it. Same root cause, not
calc-specific — calc's display is just unusually exposed to it because
nothing else nearby generates incidental redraw traffic to mask the lag.

**Fix:** in `xgraphic_DrawChars`'s Xft per-glyph-width-table loop, after
`XftDrawDestroy`, issue a self-`XCopyArea` (source and destination both the
drawn region of the target window, through the *core* X11 path) to force
the compositor to recognize the region as dirty and recomposite it. Core-X
draws were already confirmed to repaint reliably (calc's buttons/borders
render fine), so kicking Xft-drawn regions through that same path is a
targeted, low-risk workaround — no change to *what* gets drawn, only an
extra no-op-content copy to trigger recomposite. Scoped to the
widths-table loop (the path calc and all normal text drawing use); the
`widths == NULL` string-extents fallback was not touched (rare path, not
observed to hit this symptom in testing).

Confirmed fixed by the user for both the calc digit-display symptom and
the text-near-inset symptom. Diagnostic scaffolding (the XGetImage
readback and two prior-session `XGDEBUG`-gated logging blocks in the same
function) was removed after confirmation; only the `XCopyArea` kick and
its explanatory comment remain.

### 2026-07-17 — Milestone 1: SMTP send, real mail sent end-to-end

Kickoff of the AMS-over-IMAP/SMTP project (plan of record:
`ams-IMAP-project.md`; architecture decision: the local `.MS_MsgDir`
store stays the cache, a sync agent mirrors IMAP, AMDS delivery stays
excluded). `tlscon`/`netrc`/`smtpsub` modules added to `overhead/mail/lib`;
`dropoff()` now routes through `smtp_dropoff()` when the `smtphost`
preference is set, falling back to the legacy sendmail pipe otherwise.
Implementation delegated to a Sonnet session against
`claude-history/smtp-send-prompt.md` (three stages, two review gates).
End-to-end acceptance (`revival/tools/smtp-send-test`): a scripted `cui`
composes and submits over TLS to Fastmail, real send confirmed, captured
as a durable regression suite (`revival/tests/smtp-protocol-tests`).

The acceptance push exercised code paths nothing had reached before and
found three latent bugs, all pre-existing:

- **`cui` NULL address-validation crashes** — 7 call sites segfaulted at
  the `CC:` prompt on certain inputs; guarded.
- **`fdplumb.h`'s `open`→`dbg_open` rename macro, applied before the
  system's `fcntl.h` was parsed, corrupted `open`'s variadic signature**
  (see `revival.md`, "Old bugs never found till now" — the debug-tracing
  macro entry). Fixed by parsing `fcntl.h` before performing the rename,
  in the shared header, so the ordering hazard can't recur regardless of
  which file includes it first. Also normalized include order across
  `ams/libs/ms`.
- **Client-side destination-host DNS validation** rejected real-world
  mail hosts; now defaults off whenever `smtphost` is configured, with a
  `validatedesthosts` preference to force it back on.

### 2026-07-17 — Milestone 2: IMAP spike; decision to hand-roll the client

A spike driver (`overhead/mail/lib/imapspike.c`) ran a full
CAPABILITY/LOGIN/LIST/EXAMINE/SEARCH/FETCH sequence, read-only, against
live Fastmail, including a real 9.6KB body literal. Decision made and
recorded (`ams-IMAP-project.md` §8): **hand-roll** the IMAP client rather
than adopt an existing library. Key transport finding: `tlscon`'s fixed
4KB line buffer, plus no resync primitive, wedges the connection on large
single-line responses — hit via `UID SEARCH ALL` against a 3,939-message
mailbox. Fixing that (a growable buffer, plus a reconnect design) became
milestone 3's first task; sync will target Fastmail's `ESEARCH`/
`CONDSTORE` extensions instead of naive `SEARCH ALL`. `tlscon_ReadBytes`
added (additive; both SMTP regression suites re-passed).

### 2026-07-18 — Milestone 3a: tlscon hardened, imap_prot lands

`tlscon_ReadLineAlloc` replaces the fixed-buffer line reader with a
growable one (drain-before-refill) — the spike's `UID SEARCH ALL` wedge
case now survives. `imap_prot.[ch]` landed alongside it: the tree's first
born-ANSI module (a full-prototype header from the start, `scanf` banned
in favor of `strtoul`/`strcasecmp`), ESEARCH-aware, with streaming body
fetch and a reconnect-with-UIDVALIDITY-check contract.
`revival/tests/imap-protocol-tests` passes 9/9 live against Fastmail;
both SMTP suites still green.

### 2026-07-18 — Milestone 3b: imapsync, a one-way IMAP mirror

`ams/msclients/imapsync/` mirrors a live IMAP mailbox one-way into a
local `mspath` root (`~/.IMAP/fastmail/.MESSAGES/...`) through the
store's own code, via one additive MS entry point
(`MS_AppendFileToFolderWithId`, caller-supplied id/date). Mirrored
message ids are deterministic, `f(UIDVALIDITY,UID)`, encoded in
base32hex rather than mixed-case base64 — plain base64 encoding collided
as filenames on APFS's case-insensitive filesystem (two live pairs hit
during testing, e.g. `...GvA`/`...Gva`; see `revival.md`, "Message ids
assume case-sensitive filenames"). The native
store's own `ams_genid()` ids are mixed-case base64 too, so they carry
the same, much rarer, collision risk on this platform — not fixed, left
as a documented hazard, revisit if a native-store collision is ever
observed. Flags map through `MS_AlterSnapshot`; CONDSTORE/HIGHESTMODSEQ
drives incremental refresh skip; `-full-check` handles expunge marking;
empty body fetches (a live Fastmail expunge-during-FETCH race) get
skip-and-retry. `revival/tests/imap-sync-tests`, 6 live cases including a
scripted `cui` browse; a real-mailbox browse in `messages` confirmed by
hand.

The close-out regression run surfaced two more pre-existing bugs, both
fixed same day:

- **`WritePureFile` (`ams/libs/ms/rawdb.c`) unlinked its target on *open*
  failure.** Under `O_CREAT|O_EXCL`, an `EEXIST` collision therefore
  deleted an *existing* message's body file instead of the (nonexistent)
  partial write the cleanup was written for — a 35-year data-loss bug
  (see `revival.md`, "A name collision deleted an
  existing message"). Also freed the in-memory `Msg` on the other
  duplicate-append exit paths that had been leaking it.
- **RFC 3501's `UID n:*` range always includes the highest existing
  UID**, so an idempotent re-run could re-present the top
  already-mirrored message as a new candidate. `imapsync` now filters
  candidates at or below its watermark and pre-checks the deterministic
  `+<id>` body file before appending, robust even when the store's
  Message-ID-based duplicate check can't catch a re-append.

### 2026-07-19 — First real-send bugs: from-address, formatted-send default, RCPT TO

Sending real mail from `messages` for the first time surfaced three
bugs, all pre-existing and all fixed same day:

- **From-address showed as `wdc@Mac-mini.lan`.** `MS_SubmitMessage`
  (`ams/libs/ms/submsg.c`) deletes any user-supplied From and stamps
  `Me@MyMailDomain`; `MyMailDomain` resolves to the AndrewSetup key
  `ThisDomain` (`overhead/util/lib/svcconf.c`), falling back to the
  hostname when no AndrewSetup exists at all — hence the `.lan` address
  and Fastmail's `551 5.7.1 Not authorised` on external relay. Fixed
  with no code change: the AndrewSetup search path ends at
  `${ANDREWDIR}/etc/AndrewSetup`, so a `build/etc/AndrewSetup` containing
  `ThisDomain: fastmail.com` corrects every AMS client at once. Verified
  live: `cui` send now arrives as `William Cattey <wdc@fastmail.com>`.
- **Formatted send was the default even for plain text.** Root cause:
  `MS_GetConfigurationParameters`'s out-parameters are declared `long`
  in the class layer but `int` in the real implementation — the LP64
  variant #6 `.ch`/wrapper width-drift pattern (`porting-assessment.md`
  §19) — leaving garbage in the caller's `long` globals and forcing
  every send down the raw-ATK path regardless of content. Plain bodies
  now auto-strip; formatted bodies offer a choice via the
  `mailsendingformat` preference.
- **`RCPT TO` was built from a display-form address.** `dropoff()`
  callers pass full RFC 822 addresses; the kept-blind-copy fallback
  (`submsg.c`) appends `MyPrettyAddress` (`William Cattey
  <wdc@fastmail.com>`) verbatim to the envelope vector when direct
  insertion of the blind copy fails, and `smtpsub.c` then wrapped that
  in a second bracket pair — `RCPT TO:<William Cattey
  <wdc@fastmail.com>>`. Fastmail accepts at RCPT time but fails the
  whole transaction after DATA with `501 5.1.3 Bad recipient address
  syntax`, so every recipient reads as bad — caught by the user reading
  an `AMS_SMTP_TRACE=1` transcript. Fixed with `smtp_addrspec()` in
  `smtpsub.c`, reducing each `tolist` entry to a bare addr-spec
  (`ParseAddressList`, strip comments and display phrase, unparse
  unfolded) at the protocol boundary, healing all callers. Verified with
  `smtptest.test` and a display-form recipient: 501 before, queued
  after. Left open: why the blind copy's *direct* insertion fails in
  this setup at all — with the envelope fixed, keep-blind now mails a
  copy instead of failing the whole send, but the direct-file path
  should work and doesn't yet.

### 2026-07-19 — fdplumb Gate 1: preferences load failures, not fdplumb

Investigated the `<critical:fdplumb>` "File descriptor replaced!" message
and an accompanying transient preferences blackout, both observed during
IMAP testing. Closed by a Fable session's static analysis
(`claude-history/fdplumb-REPORT.md`): preferences load through raw libc
`fopen`, not the `dbg_fopen` wrapper `fdplumb.h` redirects to, so
fdplumb itself is exonerated for the blackout. Fixed anyway, on general
robustness grounds: `profile.c` now retries transient load failures and
logs `errno` instead of failing silently, and two `dbg_dup2`/`setprof.c`
crash paths are fixed. Remaining: runtime monitoring of the new errno
log to catch a real recurrence, low priority, not yet done.

### 2026-07-19 — messages crashes on exit: LP64 pointer truncation in FindInDirCache

`EXC_BAD_ACCESS` in `MS_SetAssociatedTime` (`amsn.do`), reached from
`captions__MakeCachedUpdates` ← `ams__CommitState` during the quit
keystroke. Root-caused same day: `FindInDirCache` (`msdir.c:680`,
returns `struct MS_Directory *`) is declared in no header;
`setasct.c:48` calls it undeclared, so its pointer return truncates to
32 bits and the later cast re-extends it — the standard LP64 variant #1
pointer-truncation signature (`porting-assessment.md` §12), long-latent
(1991), not a regression. The cache-miss sentinel
`(struct MS_Directory *) -1` happens to survive truncation intact, so
nothing crashes until the directory is actually in the cache — i.e.,
until a folder has actually been visited — which is why the trigger was
specifically "click into the mirrored INBOX's captions." Fixed with a
one-line `extern struct MS_Directory *FindInDirCache();` in `setasct.c`,
its sole external caller.

### 2026-07-21 — MIME body display in messages

New `mimepart` module (`ams/libs/hdrs/mimepart.h` +
`ams/libs/shr/mimepart.c`), wired into `text822.c`:
multipart/alternative prefers `text/plain`, html-only mail gets an
interim tag-strip shim, multipart/mixed lists non-text parts as
`[attachment: ...]` lines, and UTF-8 `text/plain` finally renders
instead of falling through to a dead metamail button. Three gates, all
closed (`claude-history/mime-display-REPORT.md`); a 9-case synthetic
fixture suite (`revival/tests/mime-display-tests`) covers the parser.
By-hand acceptance against a real mailbox (Gate 3) found and fixed two
more pre-existing, unrelated bugs blocking this from working at all:

- **`GetHeader`'s header/body-boundary check was CRLF-blind** — it
  scanned only for a bare `\n` line, so a genuine CRLF-terminated body
  (real IMAP mail; local mail had always arrived already normalized to
  bare LF) was swallowed whole into the "minor headers" display. This
  is what produced the wall-of-headers/tiny-font/undecoded-`=20`/
  stray-bold symptoms seen first. Fixed to recognize CRLF as well as LF
  at both the boundary check and the quoted-printable soft-line-break
  decoder one call downstream.
- **`text822.do`'s Imakefile link line silently omitted
  `libmsshr.a`.** `-undefined dynamic_lookup` lets a missing library
  pass at build time; the first real call to a `mimepart_*` symbol
  crashed at runtime instead. Fixed and verified with `nm -m`.

One follow-on left open: a `multipart/mixed` attachment renders as a
bare `?` instead of the expected `[attachment: ...]` line — not yet
root-caused.

### 2026-07-22 — Subscribe/Unsubscribe crash: stale directory-cache pointer

`atkams/messages/lib/folders.c`: clicking a folder's "What do you want
to do with 'X'?" menu, then choosing Subscribe or Unsubscribe, walked
freed memory and crashed. The function held the folder's name strings as
raw pointers straight out of the directory cache across the (non-modal)
dialog wait; if anything freed that cache entry in the meantime — the
IMAP mirror's refresh traffic makes this the normal case rather than a
rare one — the pointers went stale in place (see `revival.md`, "Subscribe crashed
on freed folder names"). A sibling path in the same function, reached by "see
the messages," already duplicated its strings first; the fix extends the
same heap-copy discipline to subscribe/unsubscribe and "alter
subscription status." Subscribing alone did not yet fix default folder
visibility (mirrored INBOX still hidden on restart) — tracked separately,
resolved the next day, below.

### 2026-07-23 — Folder visibility resolved: a site-config flag, not subscriptions

Root cause was `AMS_OnlyMail`, a site-config global defaulting to `1`
without `RUN_AMDS_ENV`, which restricted the default "Expose New" view to
`$HOME/.MESSAGES` regardless of subscription status — not the
subscription-defaults theory the investigation started from. That
earlier theory (imapsync auto-subscribing mirrored folders at creation
time) was tested live and falsified before this was found; see
`claude-history/folder-visibility-REPORT.md`'s "Correction" section.
Fixed via `AMS_OnlyMail: No` in `build/etc/AndrewSetup`; a new tool,
`revival/tools/write-andrewsetup`, regenerates that file after `make
Clean` so the setting survives a clean rebuild. Mirrored folders now
need that setting plus Ask/Show-All subscription (plain Subscribe is not
enough) to appear by default; documented in `quickstart.md` and
`mail-quickstart.md`.

### 2026-07-23 — Milestone 4: IMAP writeback, three gates

Local edits to a mirrored mailbox now replay back to the real IMAP
server, closing out AMS-over-IMAP as feature-complete (capture,
suppression, flags/purge/append replay, crash-safe resume), confined in
testing to a dedicated `Revival/WritebackTest` mailbox.

- **Gate 1** (`fb4876a`): per-folder change-journal capture at the four
  MS mutation points, plus suppression so a local write triggered by the
  sync agent's own mirroring doesn't re-journal itself.
- **Gate 2** (`83dc58c`, report `6879cdf`): `imap_prot` write entry
  points, flags/purge replay, replay-then-mirror server-wins ordering.
  **One real incident happened here and was fully resolved same day**: a
  Gate 1 test suite that was safe when written became unsafe once Gate
  2's replay went live, and it permanently deleted one real, roughly
  2009-vintage message from the live account. Not recoverable; the user
  chose not to pursue further recovery. The suite was retargeted to the
  dedicated `Revival/WritebackTest` sandbox and its suppression-semantics
  assertions fixed.
- **Gate 3** (`df2a94c`, report `164f736`): append-record replay, the
  final gate, plus CRLF-normalizing APPEND bodies for server
  compatibility.

Also found and recorded this milestone, mechanically distinct from the
LP64 family: a K&R-style empty-parens `extern` declaration of a new
variadic function (`MSJournal_Record`) crashes on arm64 — the ABI
passes variadic arguments on the stack and fixed arguments in registers,
so an under-declared call site emits the wrong calling convention
regardless of word width (`porting-assessment.md` §18). Fixed with a
full `...`-prototyped extern at the call site.

Remaining: a `messages`-GUI hand test (two-line instruction in the Gate
3 report) is the user's to run, not automated.

### 2026-07-23 — `-fwritable-strings`: the real fix for writable-string-literal crashes

Closes out the `strlit-sweep` task queued after the atomlist Set-Options
crash (a literal string mutated in place, faulting on Apple's read-only
`.rodata`). The suspected root cause — scattered in-place literal
mutation needing a file-by-file sweep — wasn't it:
`config/darwin/system.mcr` had simply never set `-fwritable-strings`,
and Apple clang, unlike real gcc since 4.0, still implements that flag.
One-line fix, full rebuild, verified live
(`porting-assessment.md` issue #1). A `-Wwrite-strings` scan afterward
quantified the scope for the record: 26,628 literal→`char*` sites
tree-wide, almost all inert boilerplate or never-mutated static tables;
a full source cleanup was considered and rejected as disproportionate
given the flag fix. The three call sites already confirmed
reachable-by-literal (`help`'s default topic, `~/.cuirc`, `fdbbdf`'s
hexout pad) got belt-and-suspenders fixes anyway, copying to writable
local buffers before mutation.


### 2026-07-24 — M2 point 0: `-Wincompatible-pointer-types` census, three fixes, and the Group A rollout (with a live correction)

**Backfill complete as of 2026-08-09.** The 07-09–08-07 entries above
(the M1 rollout tail, AMS-over-IMAP through milestone 4,
folder-visibility, mime-display, fdplumb, `-fwritable-strings`, M2
completion, all of M3, and all of M4 including the strict-prototypes
side quest and the final global-strictness flip) were backfilled from
`fossil sql` commit timestamps, `claude-history/roadmap-old.md`, `porting-assessment.md`,
this project's own memory notes, and `claude-history/*-REPORT.md`. This
log now has continuous coverage from the 2026-06-24 bootstrap through
M4's completion.

**Census** (`revival/doc/claude-history/m2-census-REPORT.md`): classified
all 483 `-Wincompatible-pointer-types` warnings from a fresh full build.
67 `int*/long*` instances collapsed into 13 shared root shapes; 18
`char** → char*` instances collapsed into one root cause. A stretch-goal
sweep for LP64 variant #6 (see the table above) found `MS_ParseDate` live
and reachable with uninitialized locals.

**Three same-day fixes**, verified by full rebuild plus a live smoke test,
committed separately (`0a6cf595ef`, `f4a9d6909b`, `c496c2a9ea`):
- `fontdesc_StringBoundingBox`'s `.ch` signature widened to `long *`,
  matching its `StringSize`/`TextSize` siblings (`fontdesc.ch`,
  `fontdesc.c`); one caller (`atk/figure/figotext.c`) that genuinely used
  `int` locals matching the *old* signature was widened to match, to
  avoid turning a correct call into a new bug.
- `MS_ParseDate` (LP64 variant #6, instance 2) — see porting-assessment.md
  §19 for the full writeup.
- `CUI_DisambiguateDir`/`CUI_RewriteHeaderLine`/`CUI_RewriteHeaderLineInternal`
  — root cause was in `ams.ch` itself: three methods typed `char *` when
  their real `ams/libs/cui/cuilib.c` implementations take `char **`.
  Every one of the 18 callers was already correct; clang's own "remove &"
  fix-it suggestion would have broken all of them. Fixed by widening the
  three `.ch` signatures, not touching any caller.

**Group A rollout**: the remaining 45 `int*/long*` instances (9 shapes,
20 files) — caller declares `int`, callee's typed dispatch wants `long *`
— fixed by widening each caller's local to `long`, after manually
checking every secondary use of each variable (comparisons, array
indexing, struct-field assignments, format strings) for width
assumptions. Found and fixed 4 pre-existing `%d`-vs-the-new-`long`
format-string mismatches along the way (`capaux.c` ×2, `folders.c` ×2,
`foldaux.c`, `bushv.c`).

**Live correction, same session:** wdc caught a garbled live message
("Zero of your two subscriptions have changed, (-<huge number>) have
nothing new") after the Group A rollout, from `folders.c`'s
`MS_NameChangedMapFile` call. Root-caused to LP64 variant #6 (see table
above and porting-assessment.md §19, instances 3–4): four `ams/libs/ms`
functions (`MS_GetDirInfo`, `MS_GetNewMessageCount`,
`MS_GetSubscriptionEntry`, `MS_NameChangedMapFile`) have real `int *`
out-params despite `.ch` saying `long *` — invisible to the compiler,
and previously harmless only because the affected callers still declared
`int` (an accidental width match masking the `.ch` bug). `fossil blame`
traces both the `.ch` spec and the real implementations to the initial
2026-06-24 import (`b28115fb2e`) — original 1990s source, dormant on
ILP32 (`int`==`long`==32 bits there) for ~35 years, not something any
prior porting pass introduced. This session's own Group A rollout
(above, same entry) is what widened the callers and made it live.
Widening those
callers to `long` (correctly fixing the *visible* warning) removed the
accidental masking and exposed the *invisible* one: a 4-byte store into
now-8-byte, uninitialized stack slots. Corrected by narrowing `.ch` and
the three class wrappers back to `int *` (matching the real
implementations and every non-class-dispatch caller in the tree) and
reverting the three affected callers (`capaux.c`, `folders.c`,
`foldaux.c`) back to `int`, rather than fixing the real implementations
— unlike `MS_ParseDate`, here every other caller already agreed on
`int`, so the `.ch` spec was the one that had drifted. After the
correction, all other 7 Group A shapes were re-verified directly against
their real implementations (not just `.ch`) as a precaution; no further
instances of variant #6 were found among them. Full rebuild clean both
before and after the correction; wdc confirmed live via Inbox that the
message reads correctly post-fix.

As of this entry: not yet committed (pending final smoke-test
confirmation); the corrected state is described above, not the
intermediate broken one.

### 2026-07-25 — M2 buckets 4b-4h: implicit-declaration rollout continues, malloc/realloc/free blind spot found

Continuing the `-Wincompatible-pointer-types`/implicit-declaration
sweep begun 07-24: `overhead/mail/metamail/metamail` (338 instances, 7
files — far past the stale estimate of 70), `atk/text` (156, 50
census-visible + 106 more from a directory-wide blind-spot sweep, see
below), `atk/rofftext` (104), `atk/table` (186), `overhead/mail/lib`
(124, the widest-fan-out directory examined yet — `libmail.a`, ~25
consumer directories), `atkams/messages/lib` (336, the `messages` app's
actual backend, required a tree-wide gate), `contrib/zip/lib` (256, the
tree's highest-defect-density directory, also tree-wide-gated). Each
directory got its own delegated session, subtree-local gate first, then
(for the two directories with cross-tree reach) a full tree-wide
`make Clean && make dependInstall` — same 4 pre-existing baseline
errors every M2 gate has documented, zero new ones anywhere.

**Methodology finding, `atk/text`:** `malloc`/`realloc`/`free` are
clang builtins, so an undeclared call to one of them produces no
warning at all — invisible to the `-Wincompatible-pointer-types` census
that drives the rest of M2. A directory-wide grep sweep for the three
names, added as a mandatory step for every remaining M2 directory,
found 106 more call sites in `atk/text` alone; every bucket-4 directory
after this one reports two counts (census-visible vs. real total)
because of it. `atk/table`'s sweep also caught a second-order gap: a
naive substring grep on `realloc` false-positived on `table.c`'s own
`myrealloc()` wrapper — the sweep pattern was tightened to be
word-boundary-anchored.

**Real bugs found during runtime verification, not part of the
declaration fixes themselves:**
- `metamail`'s non-functionality (previously known only as "launches,
  displays nothing") was root-caused: a plain `text/plain` body run
  directly through metamail crashes with a Bus error before any
  display happens. Under `lldb`, the actual first-hit signal is
  `SIGTTOU` (terminal job-control), stopped inside
  `ExecuteMailcapEntry`'s `ioctl()` call (`metamail.c`) — 1980s/90s BSD
  job-control code that doesn't survive contact with modern macOS
  process-group/terminal semantics. Root cause identified, not fixed —
  metamail was already a known non-functional side quest; this gives
  whoever picks it up a starting point instead of the mailcap-execution
  code in general.
- `contrib/zip/lib`'s directory logged two new, confirmed-pre-existing
  findings for dedicated follow-up: zip/calc insets fail to load when
  embedded in a mixed-content document (later root-caused and fixed
  2026-07-26, an LP64 `%d`/`%ld` id-truncation bug — see
  `porting-assessment.md` #21), and `ez` horizontal text-block drag
  locks at position 0 after the first drag.

`atkams/messages/lib` and `contrib/zip/lib` each also surfaced a
concrete LP64 mixed-width finding (functions that are `long`-returning
at their real definition while sibling functions in the same family
default to `int`) — logged for the tree-wide variant-#6 audit, not
independently fixed this session.

### 2026-07-25 — M2 point 5: `ams/libs/ms` (1569 instances) closes M2 tree-wide

`ams/libs/ms` — 114 `.c` files, ~38% of the original tree-wide census,
by far the largest single directory in the sweep — was done as its own
dedicated session. 1567 census-visible instances (against a stale
estimate of 892) plus 2 more from the malloc-blind-spot sweep, real
total 1569 across 102 files. Both the subtree-local and full tree-wide
gates were required and clean; the tree-wide gate doubles as **M2's own
completion gate**.

Confirmed the rollout's own "a handful of functions dominate" working
assumption: the top 10 functions account for 45.6% of all 1569
instances. The single largest contributor was the `fdplumb.h`
partial-wrapper-family gap (300 instances on its own). Two more
concrete LP64 mixed-width findings (`conv64tolong`, `KRHash`, both
`unsigned long`).

**M2 complete tree-wide:** 3888 implicit-declaration/incompatible-
pointer-type instances fixed across 29 directories, in total across
07-24 and 07-25. M2's working prompts, per-directory reports, and
rollout runbook (29 files) were retired into
`claude-history/m2/`, with cross-references repointed.

### 2026-07-25 — M3 begins: `ansify` DRIFT false-positive on classpp's own `InitializeObject`/`FinalizeObject` convention

M3's first concrete step — a tree-wide `ansify --dry-run` census before
any conversion batch ran — found 56 DRIFT findings (`.ch` argument
count disagreeing with the real implementation's) across 1,486 files.
42 of the 56 name exactly `InitializeClass`, `InitializeObject`, or
`FinalizeObject`, and turned out to share one tool-side false positive,
not 42 separate bugs: classpp special-cases these three classprocs.
`InitializeObject`/`FinalizeObject` always get a hardcoded 2-argument
prototype (`classID` and `self`) regardless of what the `.ch` declares
(`class.c:1122`); `InitializeClass` is dispatched through a fully
untyped cast with no compiler-enforced argument count at all. `ansify`'s
DRIFT check assumed the universal one-implicit-parameter convention
that holds for every other class method, so it misfires in either
direction depending on how the `.ch` happens to be written (an extra
expected argument if the `.ch` restates the implicit param by name; one
too few if it uses empty parens). Verified end-to-end (`.ch`, `.c`, and
the `class.c` codegen source all cross-checked) against two instances
(`foldertreev`, `atkams/messages/lib/fldtreev.c`; `suite`,
`atk/apt/suite/suite.c`); the remaining ~39 share the identical
message shape and are almost certainly the same mechanism. See
`porting-assessment.md` #20. Same day, M3's directory batch plan
(`overhead/util/lib`, 58 files) started separately as O1.

### 2026-07-26 — mail filters called libc's `regcomp` and `regexec`

`overhead/eli/lib/prmtives.c`: three ELI/FLAMES primitives called
`regcomp(pat)` and `regexec(rptr, ref)`. No such functions exist in the
tree; the bundled engine (`librxp.a`, linked by every consumer of
`libeli.a`) provides `reg_comp` and `reg_exec`. Undeclared, the calls
bound to libSystem's POSIX `regcomp`/`regexec`, which take a `regex_t *`
first. All three sites now call `reg_comp`/`reg_exec` (`72397d237a`).
Original 1994 code; found during M3 batch O3
(`claude-history/m3/m3-o3-mail-eli-bison-REPORT.md`).

### 2026-07-30 — M3 Waves 1-2: `ansify` K&R→ANSI conversion resumes; classpp `FinalizeObject` `-pe` self-inconsistency

M3 converts every K&R function *definition* tree-wide to real ANSI
argument types (M1 only retyped class-dispatch call sites; M3 retypes
the definitions themselves, using the `ansify` driver built for the
abandoned June attempt, see `porting-assessment.md` §14). Batch B1
(`atk/basics/common`, 41 classes/45 files) opened the `-pe`/`.eh`
rollout (typed *exports*, the counterpart to M1's typed imports) at
scale for the first time; found a stray `*cmap` dereference bug in
`im.c` along the way. Batch B2 (`atk/value`+`support`+`supportviews`+
`adew`+`basics/x`, 81 classes/93 files) surfaced a real classpp
codegen bug: `FinalizeObject`'s exported `-pe` prototype follows the
*ordinary* classproc emission path (whatever the `.ch` declares), but
the internally generated call site inside `__Finalize` is unconditionally
hardcoded to pass 2 arguments (`classID`, `self`) regardless — so an
empty-parens `FinalizeObject()` `.ch` declaration became self-inconsistent
with its own generated `.eh` the moment `-pe` turned on. Fixed in
classpp itself, verified as zero retroactive effect on the 7 directories
already using `-pe` (byte-identical `.eh` regeneration). The same batch
also found 6 separate ~35-year-old copy/paste typos — a wrong sibling
class name substituted for the true enclosing class in a restated
`InitializeObject`/`FinalizeObject` parameter type — invisible until
`-pe` actually type-checked them.

Also this window: `ansify` had a silent parser gap on "brace-glued"
K&R parameter declarations (a function's opening `{` on the same line
as its last parameter's type, with no whitespace separating them) —
first found and fixed as a silent-skip bug, then found to have a second
half, a corruption-on-reject defect discovered while fixing the first;
both fixed, plus a retrospective re-check across the 7 `-pe` directories
already converted (20 files needed re-conversion once the gap was
closed). Batch B3 (13 leaf directories, 61 files, closes Wave 2) hit
the gap's third variant — brace-glued to a *local variable* declaration
inside a function body, not a parameter — plus its own crop of drift
bugs: an `InitializeClass`/`FinalizeObject` restated-parameter classpp
bug, a missing parameter in `tree.ch`, a `SetHitHandler` `.ch`/`.c`
mismatch, a struct-tag scope trap, and 4 more rock-idiom instances.
Full per-batch detail: `claude-history/m3/m3-b1-basics-common-REPORT.md`,
`m3-b2-value-support-REPORT.md`, `m3-b3-leaf-dirs-REPORT.md`.

### 2026-07-30–07-31 — M3 Wave 3: `atk/text` (30 files/21 classes)

Closes Wave 3. Found a `textv.ch` `ViewMove` parameter typed to the
wrong type, a `textv.c` `HandleSelection` call passing a stray extra
argument, and 3 stranded forward declarations left over from earlier
rollouts. Full detail: `claude-history/m3/m3-t1-atk-text-REPORT.md`.

### 2026-07-31 — M3 Wave 4: 10 inset-adjacent directories, then eq/figure/chart/table/rofftext/raster-cmd

I1 (`atk/image`, `srctext`, `raster/lib`, `layout`, `hyplink`, `org`,
`bush`, `raster/scan`, `fad`, `raster/convert`, 70 files) hit four
`ansify` tool bugs along the way — a case-insensitive filename
collision in the signature database (`sliderv`/`sliderV`, refused
rather than silently overwritten), `fix-missing-static-decl` inserting
a duplicate empty-parens declaration for an already-fully-prototyped
function, a bracket-placement bug in array-parameter formatting
(classpp's `-D` output emits `T [ ]` with a space `ansify` didn't
expect), and a two-line return-type declaration being duplicated when
`ansify`'s `TYPEONLY` handling met a trailing comment. Real bugs: a
`cmapv.ch` self-type mismatch, a stray argument in `pbm.c`, and two
covariant `SetDataObject` override mismatches (`asmtextv.ch`,
`srctextv.ch`). Runtime-confirmed clean, including a fixed `bush`
leaf-node rendering regression caught during verification.

I2 (`eq`, `figure`, `chart`, `table`, `rofftext`, `raster/cmd`) closed
out the wave. Separately, `atk/chart` needed an M2-era `COMPILERFLAGS`
guard added (it had never gotten one) — closing it surfaced 10
cross-file implicit-declaration gaps and one dual-use-attribute cast.
Full detail: `claude-history/m3/m3-i1-insets-batch1-REPORT.md`, `m3-i2-insets-batch2-REPORT.md`.

### 2026-07-31 — M3 Wave 5: 9 app/leaf directories (A1)

`ansify` gained a fifth tool fix here: a signature-database collision
between two same-named classes, one live and one in a dead subtree,
where the dead one was silently winning — refused rather than silently
overwritten, same defensive pattern as the I1 filename collision. Real
bug: a live LP64 pointer-truncation crash in `cvEng()`
(`ams/libs/shr/utils.c`, returns `char *`) — called from `cuifns.c`'s
`GetDirInfo`/`dirinfo` command with no declaration anywhere in
`ams/msclients/cui` (this directory had never gotten the M2-era
`COMPILERFLAGS` guard either), so it silently implicit-declared as
`int cvEng()`, truncating the real pointer on arm64. Only call site
tree-wide reaching `cvEng`; every other implicitly-declared function in
the directory turned out to genuinely return `int`/`void`/`boolean`
(checked systematically, all ~140). Fixed with an explicit
`extern char *cvEng();`, matching the declaration style
`ams/libs/cui/cuilib.c` already used for the same function.
Runtime-confirmed clean after the fix. Full detail:
`claude-history/m3/m3-a1-apps-REPORT.md`.

### 2026-08-01 — M3 Wave 6: `ams/libs/ms` (113 files) and `messages/lib`; `FreeMessageContents` — a real ~30-year-old arg-count bug

AMS1 converted `ams/libs/ms` (Wave 6's largest directory) and closed a
COMPILERFLAGS gap in `ams/msclients/cui` left over from Wave 5. Giving
`FreeMessageContents` its real 2-argument prototype
(`struct MS_Message *Msg, Boolean FreeSnapshot`) surfaced a genuine bug
invisible under K&R's unspecified-argument-count declarations:
`unscrib.c`'s `UnformatMessage` called it with only one argument — the
only call site tree-wide missing the second. Examining the function
body: `FreeSnapshot` controls only whether `Msg->Snapshot` is freed;
`UnformatMessage` reformats a message in place and reuses the `Msg`
struct afterward, so freeing the snapshot here looks semantically
wrong, but the pre-existing call's real second-argument value was
whatever garbage happened to be in that register — genuinely undefined
behavior, not a reliable default. Fixed conservatively as
`FreeMessageContents(Msg, FALSE)` (don't free the snapshot — a stale
snapshot is a smaller failure mode than a use-after-free) and flagged
for a human ruling rather than presented as unambiguous; wdc confirmed
the choice the same day.

AMS2 converted `messages/lib` plus 3 more AMS libraries, closing Wave
6. Full detail: `claude-history/m3/m3-ams1-REPORT.md`,
`m3-ams2-REPORT.md`.

### 2026-08-01 — M3 Wave 7 closes M3 tree-wide: `contrib/zip/lib` and 11 more contrib directories

C1 converted `contrib/zip/lib`; C2 converted the remaining 11 contrib
directories, closing both Wave 7 and M3 itself. C2 resolved the
`contrib/zip/utility/ltapp.c` `Set_Debug` blocker logged back on
07-11 (an untyped-`.ch`-vs-`boolean`-argument mismatch in
`contrib/zip/lib`, which had blocked a full top-to-bottom gate ever
since) and found a new bug: `EnvStart`/`EnvEnd` argument handling.

**M3 complete (2026-08-01):** every K&R function definition tree-wide
now carries real ANSI argument types — 15 sessions, all 91 active
directories. M3's prompts, per-directory reports, rollout runbook, and
batch map (38 files) were retired into `claude-history/m3/`, with
cross-references repointed.

### 2026-08-01–08-02 — M4 begins: Phase 0 pre-flip audit, `strict-prototypes` dropped from the global flip, Batch 0

M4 is the final ANSI-conversion milestone: flip the compiler's
strictness flags (`implicit-int`, `implicit-function-declaration`,
`int-conversion`, `incompatible-function-pointer-types`, `format`) to
`-Werror` by default, directory by directory, after M1-M3 already
retyped the dispatch layer and the definitions underneath it. Phase 0
audited the known risks M3 had flagged for follow-up — all closed
except one new finding that changed the plan: `-Wstrict-prototypes`
doesn't only flag leftover K&R-style function *definitions* (a small,
already-known residual list); it also flags every plain empty-parens
`extern int foo();` **declaration** — a C89-legal "unspecified
arguments" idiom this codebase uses extensively and deliberately (M2
and M3 both picked it on purpose in places, e.g. AMS1's own
`moreprintf`/`errprintf2` fix). A declaration-shaped grep found ~6,024
such declarations tree-wide, ~1,055 inside installed headers alone;
compiling a real file (`atk/value/entrtext.c`) with
`-Werror=strict-prototypes` failed immediately from `class.h`'s own
`extern int class_EnterInfo();` — a foundational header included
nearly everywhere. There's no compiler-flag granularity separating
"leftover K&R definition" from "deliberate unspecified-args
declaration"; clang raises the identical diagnostic for both. Dropped
`strict-prototypes` from the global flip (the other four flags all
checked clean the same way, on three files across three risk tiers).

Batch map: a real Phase 1 census (not a pre-built guess, unlike M2/M3)
found 1,778 errors across 83 of 91 directories once the full flag set
was actually applied — the "might land close to clean" hope from the
original plan was disproved; 24 batches across 7 waves were mapped
from it. Execution mechanism: per-batch `COMPILERFLAGS` overrides
(mirroring M2's approach) via a new `STRICT_COMPILERFLAGS` macro in
`system.mcr`, global flip deferred to a final cleanup step — keeps the
tree buildable and pausable throughout. Batch 0 (2026-08-02) verified
the mechanism itself: reapplied a classpp fix (`stdlib.h`,
`PushFile`/`PopFile` externs, `pathopen`'s return type), fixed
`-Werror=format` findings including an LP64 id-truncation bug, and
added `STRICT_COMPILERFLAGS` to `system.mcr`.

### 2026-08-02 — M4 Wave 1: `overhead/mail` (richmail, eli, metamail), bison/index/util/misc

O1 (`overhead/mail/metamail/richmail`) fixed an implicit-int cleanup
plus a live `sprintf` format-string bug. O2 (`eli/lib`+`bglisp`,
`mail/lib`+`cmd`+`testing`, `metamail`) fixed two more format-string
injection bugs and a `UnixError` `%d`-format bug. O3 (bison, index,
util, misc leaf directories, closes Wave 1) found `overhead/bison/
files.c`'s `AndrewDir()` — a pointer-returning function invoked via
the `XPFILE`/`XPFILE1` macros with no declaration anywhere in
scope — the same LP64 pointer-truncation class fixed repeatedly
elsewhere in the tree, a separate call site from the one already fixed
earlier in the project. Fixed with `extern char *AndrewDir();`. Also:
`overhead/index`'s on-disk hash-bucket (`H%d`) and version (`V%d.%d`)
filenames were built/parsed with `%d`/`sscanf %d` against `long`
fields, fixed to `%ld`; `tif_print.c` had 11 `%u`-vs-`u_long`
mismatches in its debug-only `TIFFPrintDirectory` path;
`overhead/addalias/addalias.c`'s `qsLineCompare` was rewritten to a
real `(const void *, const void *)` qsort comparator instead of a bare
cast. `overhead/bison` confirmed first-party-maintained (the Andrew
Consortium's own fork, not vendored upstream) — fixed like any other
directory, its bootstrap-generated `lex.c`/`gram.c` needed no changes.

### 2026-08-02 — M4 Wave 2: `atk/apt/tree`, then 9 more directories, then 9 more — closes Wave 2

B1 (`atk/apt/tree`) removed a dead duplicate K&R declaration block and
fixed 42 implicit-int instances, 7 LP64 `%ld` format fixes, and 3
vtable dispatch casts. B2 (`adew`, `apps`, `apt/suite`,
`basics/{common,x,lib}`, `syntax/{tlex,parse,sym}`, `utils`) fixed 5
real LP64/signal-handler bugs. B3 (`value`, `apt/apt`, `textaux`,
`supportviews`, `support`, `lookz`, `textobjects`, `extensions`,
`frame`, closes Wave 2) fixed 11 real LP64/signal-handler/writable-
string bugs. None individually escalated to a human ruling; full
per-directory detail in the M4 batch/wave working files
(`claude-history/m4-batches.md`, `claude-history/m4-rollout-runbook.md`).

### 2026-08-03 — M4 Wave 3: `atk/text` closes Wave 3

`atk/text` alone under `STRICT_COMPILERFLAGS` (the tree-wide flip to
`-Werror` on implicit-int, incompatible pointer/function-pointer types,
and format strings, batched directory by directory — M4's whole
purpose, after M1-M3 already retyped the dispatch layer and the K&R
definitions underneath it). Real error count (102) ran 79% over the
pre-flag census (57), almost entirely because the census predated the
`-Werror=format` ruling: 45 of the 102 were format errors, concentrated
in `txttroff.c`'s ~2000-line troff-stream writer. Two standalone bugs:
`content.c`'s `erestingstyle()` forward declaration was a ~30-year-old
typo that never matched the real function `interestingstyle`, silently
unused; `be1be2a.c` (the standalone BE1→BE2 CLI converter) had two
broken diagnostics, one printing a filename via `%d`, one missing its
`progName` argument entirely.

### 2026-08-06 — M4 Wave 4: `raster/cmd`, `table`, `figure`+`chart`, 12 leaf directories — closes Wave 4, largest datastream-bug haul so far

I1 (`atk/raster/cmd`) found the wave's highest-impact bug:
`raster__WriteShare` silently dropped the `height` field from its
shared-memory datastream write (7 `%ld` conversions for 8 arguments),
corrupting the next line's parse for every reader — the exact class
the `-Werror=format` ruling exists to catch, since AUIS uses `printf`
as a real serialization path, not just display. I2 (`atk/table`) was
mostly debug-trace-only, plus one signal-handler dead-branch bug in
`eval.c` (same root cause as earlier waves' `im.c`/`framecmd.c`
findings — a `SIGFPE` handler compiled under a guard macro that's
never actually defined). I3 (`atk/figure` + `atk/chart`, flagged as a
risk batch for its history) earned that flag: 11 genuine on-disk
datastream bugs, the largest single-batch haul of the milestone.
Highest-impact: `figobj__WriteBody` — the **base class** inherited by
nearly every figure object type (rect, text, polyline, ...) — truncated
the `x`/`y` position fields on every save. Also: `figure__Write`'s
`$origin` field was still `%d %d` on the *write* side though the
*read* side had already been fixed in an earlier milestone (see
`porting-assessment.md`'s figure-inset history) — a reminder to
re-check both directions of a read/write pair even on findings already
marked fixed. `atk/chart`'s `Parse_Item_Field` read a chart item's
value into an **uninitialized `long`** via `sscanf %d` — real memory
corruption on read, not just truncation. I4 (12 small/leaf directories,
closes Wave 4) found 4 more: `atk/raster/lib/rasterio.c`'s shared
raster-datastream reader read the `long options` field with `%u`;
`atk/hyplink/link.c` wrote `pos`/`len` with `%d`; `atk/raster/convert/
convrast.c`'s own crop-option CLI parser read four `long` locals with
`%d`. **Wave 4 checkpoint**: wdc ran a full `make Clean; make World`
plus a broad smoke pass — no regressions from this wave's own fixes,
but found and logged two new pre-existing bugs: `contentv` (Table of
Contents) shows nothing for documents using enumerated/auto-numbered
heading styles, and `convertraster`'s crop option (this wave's own fix
target) now parses correctly but produces a blank cropped image.

### 2026-08-06 — M4 Wave 5: 8 app/tool directories closes Wave 5

`ams/msclients/imapsync`, `ams/msclients/cui`, `atk/typescript`,
`atk/help/src`, `doc/mkbrowse`, `atk/help/maint`, `atk/ez`,
`ams/msclients/nns`. A shift from Wave 4's datastream-corruption
pattern to UI/diagnostic-text bugs, since this batch is mostly
CLI/UI-facing code, not file-format code: `cui.c`'s epoch
delete-confirmation prompt dropped the seconds field from its message;
`mkindex.c` had two diagnostics' `code`/`lineNo` fields swapped
relative to their own labels; `helpa.c`'s duplicate-index error path
dropped the actual offending switch name from its error text; `cui.c`'s
`SubscriptionChangeHook` was declared as a bare 0-argument stub despite
every real call site passing 4 arguments (tolerated only by K&R's
no-arity-check convention). Also the third, fourth, and fifth
recurrence of the "no header declares this" pattern first found in
Batch 0: several files (`imap_sync.c`, `tscript.c`, `eza.c`,
`mkbrowse/browser.c`) called functions with zero declaration anywhere
in scope, invisible until this wave's stricter flags.

### 2026-08-06 — M4 Wave 6: `ams/libs/ms`, `messages/lib`, `ams/libs/{cui,nosnap,shr}` closes Wave 6

AMS1 (`ams/libs/ms` alone, the tree's worst prior history of silent
width-mismatch bugs) found: `epoch.c`'s local `extern int
DescribeTimeInterval()` disagreed with the real function's `char *`
return (LP64 pointer-truncation pattern #1, live in the
single-old-message deletion path); `subs.c`'s empty-subscription-name
recovery branch had a duplicated `fprintf` argument, misaligning every
later conversion in the message (a pointer printed via `%d`, an `int`
dereferenced as `%s`); and `init.c`'s `DieYouHeathenSwine` signal
handler was typed to return `int` against POSIX `signal()`'s real
`void(*)(int)` contract. AMS2 (`atkams/messages/lib`, `messages`' own
GUI backend, tree-wide gate required) found `stubs.c`'s `SnarfFile`
diagnostic dropped its filename argument entirely from a 2-conversion
format string. AMS3 (`ams/libs/{cui,nosnap,shr}`, closes Wave 6) found
`cuilib.c`'s `CUI_SetPrinter` catch-all failure path had zero `%`
conversions despite `printername` being passed as an argument — the
printer name was silently missing from the user-visible error. Wave 6
checkpoint (`make Clean; make World` plus a smoke pass) ran clean.

### 2026-08-06–08-07 — M4 Wave 7 closes M4's directory rollout: `contrib/zip/lib`, `contrib/zip/utility`, 9 small contrib directories

C1 (`contrib/zip/lib` alone, the tree's known highest-defect-density
directory, tree-wide gate required) found `zipds02.c`'s figure-mode
attribute writer built three one-character flag strings
(horizontal/vertical/halo) but only ever printed two — the missing
`halo` conversion confirmed live against the reader side, which
explicitly parses a third character. Fixing it exposed a **second,
previously dormant bug** the same day, found by wdc's own testing:
the three flag buffers were `static char foo[2]="?"` sentinel scratch,
only ever overwritten when their flag was on and never reset when off
— since `halo` had never actually been printed before the first fix,
its stale `"?"` was invisible; the moment it started printing, every
figure with halo off got a literal `?` appended to its Mode line,
corrupting the datastream for every inset after it (confirmed live via
`revival/testing.ez`). Fixed by dropping `static` and initializing to
`""` — 1988 K&R never allowed automatic-variable initializers, so
`static` was likely there only to make the `="?"` initializer legal in
the first place, not for intentional persistence; C89 allows a plain
local initializer directly, giving the fresh-every-call behavior the
code seems to have always wanted.

C2 (`contrib/zip/utility`: `lt`/`ltapp`/`ltv`, `sched`/`schedapp`/
`schedv`) found `sched.c`'s "Unable to Open" diagnostic printed the
`struct zip_stream *` pointer itself instead of the actual filename
field — every failed-open message for the `sched` class has shown a
garbage/unrelated value since the file was written. This batch also
resolved the `ltapp.c` `Set_Debug` blocker first logged back on
07-11 (an untyped-`.ch`-vs-`boolean` mismatch that had blocked a full
top-to-bottom gate ever since). C3 (9 small contrib directories, closes
Wave 7 and all 18 sessions/7 waves of M4's directory-by-directory
rollout) found one more LP64 memory-corruption bug:
`contrib/mit/annot/psview.c`'s PostScript bounding-box parser read four
`long` fields with `sscanf %d`, corrupting both the on-screen inset
size and a `translate` command written back into the document.

### 2026-08-07 — Strict-prototypes side quest: tree-wide census, pilot, mechanical retype, and triage

Found while diagnosing a zip figure-drag X-axis-lock bug (a stale
untyped `Set_Constraints` forward declaration, fixed the same day, not
itself part of the M4 wave sequence): a static helper's
forward declaration can remain old-style/argument-less
(`static int Foo();`) even after its real definition is fully
ANSI-typed, if an earlier conversion pass retyped the definition but
never reconciled a separate forward declaration above it in the same
file — legal ANSI C, invisible to every M1-M4 diagnostic, since
`-Werror=int-conversion`/`incompatible-function-pointer-types` only
fire when a real prototype is in scope to compare a call against, and
an argument-less declaration isn't one.

A diagnostic-only tree-wide `-Wstrict-prototypes` sizing pass (not
`-Werror`, nothing committed to any Imakefile) found 6,715 hits
anchored in real project `.c` files across all 91 directories, tracking
M4's own worst-defect-density directories closely (`ams/libs/ms` 913,
`atkams/messages/lib` 529, `contrib/zip/lib` 368, `atk/text` 359). A
pilot on `contrib/calc` established that a hit means only "no real
prototype in scope," not "definitely broken" — of 10 census hits there,
6 were real local declarations (retyped, zero actual bugs found once
rebuilt against `-Wincompatible-pointer-types`) and 4 were classpp-
generated-header noise or deliberate generic dispatch, not fixable or
not bugs.

A tree-wide mechanical pass (77 remaining directories, ~4,600 stale
forward declarations retyped across 508 files, nothing else changed,
fixing zero bugs by design — just making every real signature mismatch
visible to the compiler) found a handful of confirmed real bugs, then
fixed them as a separate triage step: `ams/msclients/cui/cui.c`'s
`MS_GetPartialFile`/`MS_GetPartialBody` passed `&bytesunfetched`
(`long`) for an `int *remaining` out-param at 6 call sites (an LP64
truncation bug, plus a 7th sibling bug found only once the rebuild
after the first fix exposed it — `MS_ProcessNewMessages`'s
`FirstError`); `ams/libs/ms/reply.c`'s `PrintFwdHeaders` was defined
with `int fp` where every real caller passes a `FILE *`; 9 more
confirmed argument-count/type mismatches (missing or extra arguments,
mostly copy-paste drift) across `bldcapt.c`, `mswp.c`/`submsg.c`,
`zipdi00.c`, `txtvcmsc.c`, `table.c`, `rastvauy.c`, `nns.c`, `fdbbdf.c`;
`atk/image/ps.c`'s `epsPreview` turned out to be genuinely dead code
(its only call site was permanently `if (FALSE)`-gated with arguments
that didn't even match the real signature) — deleted rather than
fixed; `contrib/zip/lib/zipve02.c`'s `Create_Shade_Palette` had its
`containing_pane` parameter typed `int` where all 8 sibling
palette-creation functions declare it `zip_type_pane`. All fixed and
verified: every touched directory rebuilt clean individually, then a
full tree-wide `make dependInstall`; wdc functionally verified the two
highest-value fixes live (browsing the real IMAP INBOX, which exercises
`MS_GetPartialFile`/`PrintFwdHeaders`/`BuildDateField`; the zip shade
palette rendering correctly on save/reload).

### 2026-08-07 — M4 complete: `STRICT_COMPILERFLAGS` becomes the tree-wide default

With the directory-by-directory rollout and the strict-prototypes side
quest both done, `system.mcr`'s default `COMPILERFLAGS` was flipped to
`STRICT_COMPILERFLAGS` and the 83 now-redundant per-directory Imakefile
overrides removed. One last bug surfaced by the flip itself, in a
directory that had never been individually strict-flagged before:
`overhead/class/lib/mapping.c`'s `DumpMappingInfo` had a `%08x`/
`unsigned long` format mismatch, caught by its first-ever strict
compile. **M4 complete** — every one of the 91 active directories now
builds under full compiler strictness (implicit-int, incompatible
pointer/function-pointer types, and format strings all `-Werror`;
`strict-prototypes` deliberately excluded from the global flip — see
the 2026-08-01 M4-begins entry above for why). This closes the ANSI C conversion
plan begun with M1 on 2026-07-08: four milestones, dispatch-layer
typing through full compiler strictness, dozens of decades-old bugs
found and fixed along the way. Full per-wave/per-batch detail:
`claude-history/m4-batches.md`, `claude-history/m4-rollout-runbook.md`;
strict-prototypes detail: `claude-history/strict-prototypes-census.md`,
`claude-history/strict-prototypes-retype-REPORT.md`.

### 2026-08-08 — convertraster: full functional test pass, three bugs found and fixed

Standalone app, not previously exercised. Tested every switch and format
documented in `convras.help` (raster/RF/MacPaint/PostScript/Xwd/Xbitmap
conversion, `-n`/`-u`/`-l`/`-r`, `-c` crop, `-p` PS scale, stdin/stdout,
default-type inference) against `dragon.raster`, verifying output by
decoding the raster format directly (script, not eyeballing) and
comparing pixel data byte-for-byte across round trips. Three real bugs
found, all in code nobody had run on this port before now; two are new
LP64 variants distinct from the six already catalogued above.

- **RF read: garbage width/height, runaway allocation (worst — total
  failure, not just a bad image).** `struct RasterHeader` in
  `atk/raster/lib/rastfile.h` declared `Magic`/`width`/`height` as
  `long`, but the on-disk format is a fixed 14-byte header (three 4-byte
  fields + a 2-byte depth) and `oldrf.c` reads/writes it with a hardcoded
  `14`. On LP64, `long` is 8 bytes, so the struct is 32 bytes and every
  field lands at the wrong offset; `fread(&hdr, 14, ...)` only fills part
  of the `Magic`/`width` fields and never touches `height` at all, which
  is left as uninitialized stack garbage. Reading any RF file back
  (`intype=RF`/`ras`) fed that garbage straight into
  `pixelimage_Resize()`, which tried to allocate a raster of essentially
  random size — observed consuming multiple GB of RSS before being
  killed. This is the same bug *class* as LP64 variant #1/#4 (32-bit
  on-disk format vs. 64-bit `long`), not a variant already in the table.
  Fixed by giving `RasterHeader` explicit `int32_t` fields (`<stdint.h>`),
  matching the byte layout the `htonl`/`SWAL` conversions already assume.
- **RF read: first 4 and last ~3 bytes of every row corrupted.**
  `oldRF__ReadRow`'s color-inversion step hand-rolled a "process 4 bytes
  at a time" loop using `unsigned long *`, with alignment arithmetic
  (`& ~3`, `-4`) hardcoded for a 4-byte word. On LP64 each `*lx = ~*lx`
  touches 8 bytes, so the loop's per-row byte accounting is wrong in two
  ways at once: it never reaches the row's first 4 bytes (left
  un-inverted, wrong polarity) and its last 8-byte chunk overruns the
  row by 2–3 bytes into whatever memory follows (the next row, or past
  the buffer entirely on the image's last row). Confirmed empirically by
  decoding a round-tripped image and diffing it byte-for-byte against the
  original: every row differed at exactly byte columns 0–3 and 38–40 (of
  41), matching the predicted miss/overrun exactly. A second, independent
  defect rode along in the same function: a "preserve the pre-existing
  bits beyond the real image width" step read `savebyte` *before*
  `fread()`, meaning on a freshly-allocated (never-before-written)
  buffer it preserved malloc leftovers instead of anything meaningful —
  redundant besides, since the writer side already zero-pads that tail
  via `pixelimage_GetRow`'s own white-fill. Fixed by replacing the whole
  aligned-word dance with a plain byte-at-a-time complement loop over
  exactly the bytes read, and deleting the `savebyte` fix-up entirely.
  Verified with a scripted byte-for-byte diff: raster → RF → raster is
  now bit-identical to the source, and PostScript/MacPaint/Xwd/Xbitmap
  round trips (which don't go through this function) were already clean
  and remain so.
- **Crop past the image edge silently reads out of bounds.**
  `-c'(x,y,w,h)'` was never checked against the source image's actual
  width/height before `ProcessPix()` looped `pixelimage_GetRow()` over
  it; `pixelimage.c`'s own `GetRow`/`GetColumn` do no bounds checking of
  their own (by design — see the "NOT initialized" contract on
  `pixelimage_Create`). `-c'(0,0,9999,9999)` against the 321×294 test
  image produced an 18MB output raster instead of an error, reading far
  past the end of the allocated bitmap. Fixed with an explicit bounds
  check in `ProcessPix()` (`convrast.c`) that fails cleanly — matching
  the tool's existing error-handling style — for a negative origin/size
  or a crop rectangle extending past the image's right or bottom edge.

Every other documented switch/format combination worked correctly,
including three items the help file itself lists under "Bugs" that were
re-confirmed rather than newly discovered: `outtype`/`intype` really are
not inferred from file extension (an omitted `outtype` against a
`outfile=x.mp` fails rather than guessing), Sun raster really is
unsupported (`intype=sunraster` → "unknown type"; a same-named class
exists elsewhere in the tree but this program never references it), and
the "pixelimage not found" report couldn't be reproduced with `ANDREWDIR`
and the `.do` search path set up correctly — most likely an
environment/install-path issue on whatever system originally reported
it, not something reachable from here.

Fixed and rebuilt (`oldrf.do` relinked in place, `convertraster` static
binary relinked); full regression pass after all three fixes — identity
round-trip, RF/MacPaint/Xwd/Xbitmap round trips, 4×90° rotation
identity, PostScript scale factor, and a valid crop — all still pass.
Committed (`fb799285e2`).

### 2026-08-08 — image inset: JPEG/TIFF import, four more bugs, root cause found and fixed live

Follow-on same-day session, picking up the `image` inset's long-open
"JPEG/GIF import renders solid black, TIFF renders solid white"
bug (`claude-history/roadmap-old.md`, found 2026-07-26, never root-caused). Same
diagnostic method as the `convertraster` entry above: an independent
standalone test harness (`class_Init` + `class_NewObject("jpeg"/"tif")`
+ `image_Load`, bypassing X11 entirely) to isolate decode correctness
from display correctness, using real test files (`revival/tests/
netmap.jpg`, `netmap.tiff`) rather than the tiny synthetic ones the
2026-07-26 investigation had on hand.

**JPEG decode: already correct.** The harness showed `jpeg.c`'s decoder
producing a correct `ITRUE` image — right dimensions, real varying
pixel data — on the first try. Whatever caused the original "solid
black" report, it wasn't the JPEG decoder itself.

**TIFF import: totally broken, four bugs, all the same LP64 struct/
stride family as `porting-assessment.md` §22 (`convertraster`'s
`RasterHeader`), just in the vendored `libtiff` this time:**
- `TIFFHeader` (`tiff.h`) declared its `tiff_diroff` field `unsigned
  long`; on-disk it's a 4-byte TIFF LONG. Doubled the struct to 16
  bytes against an 8-byte real header, misreading the initial
  directory offset from the wrong file bytes. `TIFFOpen` failed
  outright — "Can not read TIFF directory count" — for every TIFF
  tried, including a minimal uncompressed one.
- `TIFFDirEntry` had the identical problem (`tdir_count`/`tdir_offset`
  both `unsigned long` against a 12-byte real entry), corrupting every
  directory-entry read once the header was fixed.
- `TIFFSwabArrayOfLong` (`tif_swab.c`) correctly swaps 4 bytes per
  element but advances its pointer by `sizeof(unsigned long)` (8 on
  LP64) between elements — every call with n>1 swaps the right bytes
  once, then corrupts whatever memory follows. One call site
  (`&dp->tdir_count, 2`) was swapping half of every directory entry's
  count/offset pair and stomping the *next* entry's tag/type with
  garbage — the source of a wall of "unknown field"/"wrong data type"
  warnings once the two struct fixes above let the file open at all.
- `TIFFFetchLongArray` read disk-packed 4-byte LONGs directly into the
  caller's native `u_long v[]` (8 bytes/slot on LP64) — used for
  `StripOffsets`/`StripByteCounts`, so every strip's file offset came
  out as two real values jammed into one 64-bit slot. This is what
  actually blocked pixel data: `TIFFReadEncodedStrip` failed
  ("Read error at scanline -1") even after the file opened cleanly.
  Fixed the same way the pre-existing short→long expansion case in
  `TIFFFetchStripThing` already did it: stage into a real `uint32_t`
  buffer, then widen each element into the destination.

All four fixed, `libtiff.a`/`tif.do` rebuilt; confirmed via the harness
that TIFF now decodes identically to JPEG — real varying pixel data,
survives `image_Duplicate`/`image_Compress` intact.

**The actual "solid color" bug: `xgraphic.c`, nothing to do with LP64
at all.** With both decoders proven correct, a live test (embedding
each file as a real `image`/`imagev` inset datastream, `xwd`-capturing
the actual `ez` window — `ImageMagick` has no xwd decoder, converted
by hand from the raw XWD format instead) still showed a solid color
fill, confirming the bug was purely in on-screen rendering. Root cause
in `imageToXImage` (`atk/basics/x/xgraphic.c`)'s TrueColor/DirectColor
color-allocation loop: it calls `xcolormap_AllocColor(...)` and stores
the live result in `xc`, but fills the `redvalue[]`/`greenvalue[]`/
`bluevalue[]` lookup tables (used to translate every decoded pixel to
its on-screen value) by reading `xcolor.pixel` — a *different*, merely
flag-initialized local variable whose `.pixel` field is never written
anywhere in this function. Every one of the 256 entries in all three
tables ends up holding the same uninitialized stack garbage, so every
real pixel — regardless of its actual decoded color — looks up to the
same output value: a solid fill, whichever color that garbage decoded
to (matching the historically-inconsistent reports of black, white,
and, live in this session, blue). Fixed by reading `xcolor_Pixel(xc)`
instead, the same accessor already used correctly a few lines away
in the PseudoColor branch of the same function. Not LP64-related —
a plain pre-existing variable mix-up, apparently never exercised
until this was the first time anyone tried displaying a real photo
through this port.

`xgraphic.o` rebuilt, `libbasics.a` and static `runapp` relinked
(wdc installed the new binary; a live `ez` window from before the
relink still showed the old broken behavior, confirming `.do`/binary
files cache for a process's lifetime as documented elsewhere in this
project). Confirmed live, both formats, fresh `ez` process: JPEG and
TIFF versions of `netmap` both render the actual photographed page
content, correctly.

### 2026-08-09 — `cui` gains MIME body display; a matching `metamail` bug found and fixed

**Symptom:** `cuin`, reading a real IMAP-mirrored INBOX, could not
`type` the very first message in it — `metamail: Could not find end of
mail headers`, no body shown, for any message whose top-level
Content-Type wasn't exactly `text/plain; charset=us-ascii` (i.e. most
real mail: multipart, HTML-only, or any other charset). `cui` had never
been given MIME awareness in the earlier `messages`/`text822.c` MIME
work (see `claude-history/mime-display-REPORT.md`) — only relinked
against the new `libmsshr.a` so it wouldn't go stale, never wired to
call `mimepart_*` itself.

**Fix:** `GetBodyFromCUID()` (`src/ams/msclients/cui/cui.c`) now tries
a new `DisplayMimeBody()` path before falling back to `metamail`/the
raw unscribed-body dump: fetches the message via the existing
`CUI_GetBodyToLocalFile()`, parses it with the shared `mimepart.c`
(same module `text822.c` uses), and picks a displayable part —
`multipart/alternative` resolves via `mimepart_SelectAlternative()`,
other multipart types (mixed, signed, ...) scan top-level children in
wire order for the first `text/plain`/`text/html` one. `text/html`
goes through `mimepart_HtmlToText()`; unlike `messages`' ATK Text
widget (Latin-1 glyphs only), `cui` writes to a real, UTF-8-capable
terminal, so UTF-8 bytes pass through unconverted rather than folding
to Latin-1/`?`. Every other top-level part in a `multipart/mixed` (or
similar) gets one `[attachment: <filename> (<type>, <n> bytes)]` line
instead of being rendered or silently dropped. Declines (falls through
to the untouched old behavior) for anything with no text part at all —
`x-be2`/`application/andrew-inset` native-format mail, or a bare
image/attachment message — so those paths are exactly as they were
before this change.

Verified live against wdc's real mirrored INBOX (3949 messages):
message 1 (`multipart/alternative`, the one that started this) now
renders its `text/plain` body correctly; a `multipart/mixed` message
with a trailing footer part shows `[attachment: unnamed (text/plain,
135 bytes)]`; a `multipart/signed` (PGP-signed mailing-list mail, common
in this mailbox) correctly shows the signed `text/plain` body plus
`[attachment: signature.asc (application/pgp-signature, 499 bytes)]`;
a bare `text/html` message strips to readable text. `revival/tests/
mime-display-tests` (9/9, unaffected — `mimepart.c` itself wasn't
touched) re-run clean.

**The `metamail` bug this surfaced along the way:** with the mimepart
path now covering essentially all real mail, `metamail` is only ever
reached for genuinely non-text content with no text part at all — but
it would have hit the exact same CRLF-blindness bug already fixed in
`text822.c`'s `GetHeader()` months earlier (see the 2026-07-21 entry
above), independently, since `metamail.c`'s `Read822Prefix()` has its
own from-scratch header/body boundary scan that also only recognized a
bare `'\n'`. On any CRLF-terminated message with no text alternative,
it would read straight to EOF and exit with "Could not find end of
mail headers" instead of falling back gracefully. Fixed the same way:
a bare `'\r'` no longer resets the "just saw a newline" state, so
`"\r\n\r\n"` is recognized exactly like `"\n\n"`. See the narrative
writeup in `revival.md`'s "Old bugs never found till now" for the
fuller story of both parsers making the same assumption independently.
Confirmed directly (not just via `cui`): `metamail -m cui` against a
synthetic CRLF-terminated `text/plain` message now finds the boundary
and prints the body instead of exiting -1.

Files touched: `src/ams/msclients/cui/cui.c` (new `DisplayMimeBody()`
and five small static helpers, ahead of `GetBodyFromCUID()`; one new
`#include <mimepart.h>`), `src/overhead/mail/metamail/metamail/
metamail.c` (one-line fix in `Read822Prefix()`, `+8` comment). Both
compile-verified against their `fossil cat` originals (deduplicated
warning-message diff, not raw counts): `cui.c` gains only more
instances of the pre-existing `-Wdeprecated-non-prototype` class (the
new `moreprintf()` call sites), no new warning class; `metamail.c`
gains none. `cuin`/`cui` relinked (no `libmsshr.a` rebuild needed —
`mimepart.c` itself wasn't touched), `metamail` rebuilt, both
installed.

### 2026-08-10 — `messages`: double-spaced headers, a third CRLF-blindness site

**Symptom:** wdc reported message headers displaying "double spaced"
in `messages` (unlike `cui`, which was unaffected). Suspected the same
CRLF line-ending issue already fixed twice elsewhere in this project
(the `text822.c` `GetHeader()` blank-line fix and the `metamail.c`
`Read822Prefix()` fix, both logged above).

**Root cause:** a third, distinct spot in the same function. `GetHeader()`
reads each header's physical line(s) via `fgets()` — already fixed to
recognize a `"\r\n"` blank line as end-of-headers — but never stripped
the `\r` itself from the line content it returns. On CRLF-terminated
mail (any real IMAP-fetched message), every `LineBuf` handed back to
`ReadMessage()`'s header loop still ends `"...\r\n"`, and that literal
`\r` byte then gets inserted as-is into the ATK `text` object right
along with the rest of the line (`text822_AlwaysInsertCharacters`,
`fnote_AlwaysInsertCharacters` — every insertion call site in the
header loop uses `linelen = strlen(LineBuf)` directly). A `\r` isn't a
line separator ATK's text widget understands; it renders as its own
character, producing the double-spaced look. Not visible in `cui`
because `cui`'s own header-printing loop (`PrintMimeHeaders`,
2026-08-09 entry above) reads lines via a plain `fgets()` loop of its
own and only cares about locating the blank-line terminator — it never
specifically strips the `\r` either, but a raw `\r` in a terminal just
returns the cursor to the start of the line rather than rendering a
visible glyph, so the symptom never showed up there the same way.

**Fix:** `GetHeader()` now strips a trailing `\r` off *every* physical
line right after each `fgets()` call, not just once at the end — a
folded header (very common in real mail: `Received:`,
`DKIM-Signature:`, `Authentication-Results:`, `X-Microsoft-Antispam-*`
all routinely wrap across several physical lines) is assembled into one
logical `LineBuf` across multiple `fgets()` calls, so a fix that only
handled a trailing `\r` at the very end would still have left one
embedded mid-buffer per wrapped line. Compile-verified against the
`fossil cat` original: *zero* warning-set delta, not even additional
counts of an existing class. `text822.do` rebuilt and installed.
wdc confirmed live: header block is single-spaced now.

Three independent sites in this codebase have now made the same wrong
assumption about line endings (`text822.c` `GetHeader`'s blank-line
check, `metamail.c` `Read822Prefix`'s blank-line check, and this one —
the same function's failure to strip `\r` from line *content* once
found). See `revival.md`'s "Old bugs never found till now" for the
narrative writeup of the first two; this third one is the same root
cause (CRLF wire format meeting LF-only-authored 1990s parsing code)
recurring a level deeper in code this project had already touched
once.

### 2026-08-12 — `src/atk/adew/Arb` restored: a build had overwritten the tracked arbiter document with its own generated launcher

**Root cause:** `src/atk/adew/Imakefile` builds a launcher script via
`genarb` and writes it to a file named `arb` in the same directory as
`Arb`, the tracked `.ez` arbiter document (an ATK datastream, not
source — `Overview.doc` documents it as the file Adew's Arbcon
mechanism depends on). On a case-insensitive filesystem, `arb` and
`Arb` are the same directory entry. An early build run on the
`andrew-6.4` checkout (commit `dc4206084d`, whose message describes an
unrelated class-preprocessor change) overwrote the datastream with the
generated script; the change rode into that commit unnoticed, since a
build byproduct silently replacing a binary-ish data file produces no
compiler warning and no obvious diff. `trunk` was unaffected — it had
never rebuilt `adew/`, so its copy from the original import was
untouched.

The loss was independently reported from outside the project: Adew's
original author emailed asking whether an archived copy of `Arb`
still existed, having hit the identical collision in his own history
and feared it unrecoverable.

**Fix:** restored `src/atk/adew/Arb` on both `trunk` and `andrew-6.4`
from the original-import artifact (content verified byte-for-byte
against a working copy before overwriting the tracked file).
`Imakefile` now builds the generated launcher under a name
(`arb-launcher`) that cannot collide with tracked source, and installs
it as `arb` only at install time, into `$(DESTDIR)/bin` — nothing
tracked shares that name there. See `revival.md`'s "Old bugs never
found till now" for the narrative writeup, and `roadmap.md`'s "Open
issues" for the prior (inaccurate — it called this transient and
self-healing) entry.

### 2026-08-12 — `andrew-6.4` merged back into `trunk`: trunk is canon

Every entry above this point happened on the `andrew-6.4` branch — the
tree all revival work has lived in since the June 25 reorg. That branch
is now merged into `trunk`, in two commits: `9e6cd5ec` (the merge
itself: all of `revival/doc/`, the ANSI/LP64 work, the restored
`adew/Arb` above, and a resolved conflict on `README.md`, which had
independently picked up two different purposes on the two branches —
trunk's copy framed itself as a read-only mirror pointing readers at
`andrew-6.4`; the merged-in copy was the real project overview written
from inside that branch. Kept the latter, since trunk now holds what it
was pointing at) and `5d87cc06` (a follow-up cleanup pass removing
`quickstart.md`/`mail-quickstart.md`'s `andrew-6.4`-specific clone
instructions and path examples, now stale since a plain clone lands on
`trunk` directly).

`trunk` is the canonical checkout from here on; `andrew-6.4` remains in
Fossil but is retired from day-to-day use. The practical effect: this
is a stable baseline future project-scoped work can branch from,
instead of everything continuing to accumulate on one open-ended
branch the way `andrew-6.4` did for nearly two months. No such branches
exist yet — `html` (rendering) and `imap` (deeper AMS-over-IMAP work
past the M1–4 milestones already merged) are candidates under
discussion, not decided.

### 2026-08-19–08-20 — `messages`/`html` branch: a cross-`.do` call crashes, then a decades-old macro silently swallows the fix

**Symptom:** implementing a per-sender trusted-images feature required
`messages.c` to read a `From:` address `text822.c`'s `ReadMessage()`
already extracted internally. A hand-written `extern char
*text822_LastFromAddress(void)` declared in `messages.c` and defined in
`text822.c` compiled and linked with no warning, then crashed the
running `messages` process the first time the code path actually ran:
`EXC_BAD_ACCESS` (code=1, address=0x0), lldb backtrace showing the fault
one call inside `BSM_AllowImagesFromSender`.

**Root cause, part 1:** `makedo.csh` links every ATK `.do` plugin with
`cc -dynamiclib -flat_namespace -undefined dynamic_lookup` (already
documented as a hazard for missing *libraries*, see the 2026-07-17 AMS/
IMAP entries above and `revival/doc/`'s cross-references) — the same
flag also defers *any* unresolved symbol reference to load time and
never fails the build over it. `messages.do` had already bound
`_text822_LastFromAddress` to nothing by the time it was `dlopen`'d,
because `text822.do` — the plugin that actually defines the symbol —
had not necessarily been loaded yet. `nm -g build/dlib/atk/text822.do`
confirmed the symbol genuinely existed there (`T
_text822_LastFromAddress`); the problem was purely load-order/timing,
not a missing definition.

**First fix attempt, and root cause part 2:** replacing the hand-written
`extern` with a real ATK classprocedure (`text822.ch`'s
`LastFromAddress() returns char *;`, the mechanism every legitimate
cross-file call in this app already uses, which forces `class_Lookup`
to load the target `.do` on first use) compiled cleanly and then simply
didn't work — the generated `text822_LastFromAddress()` dispatch macro
never expanded in `messages.c`, falling through to an implicit
(undeclared) function call, caught only because this tree's build flags
include `-Werror=implicit-function-declaration`. Traced with `cc -E -dM`
on a truncated copy of `messages.c` (preprocessing just its first 65
lines and dumping the resulting macro table): `dontDefineRoutinesFor_text822`
was already `#define`d. `messages.c` itself is the definer —
lines 64-66 wrap its own `#include <text822.ih>` in `#define
dontDefineRoutinesFor_text822` / `#undef` (and does the identical thing
for `tree` a few lines below), a bracket that suppresses `text822.ih`'s
entire classprocedure-macro block specifically in that one file. The
reason is not recorded in any comment and predates this project;
`messages.c` had simply never needed to *call* a text822 classprocedure
before (only its struct layout, which the suppression doesn't affect),
so nothing had ever collided with it.

**Fix:** routed the value through `amsutil` instead — two new
classprocedures, `amsutil_SetLastHtmlSender()`/`amsutil_GetLastHtmlSender()`
(`amsutil.ch`/`amsutil.c`, a plain `static char[400]` file-scope buffer
behind them). `amsutil.ih` is included unsuppressed in both files, and
`messages.c` already calls other `amsutil_*` classprocedures
successfully elsewhere (`amsutil_cvEng`, `amsutil_GetOptBit`), so this
is a proven-safe relay rather than a new mechanism. `text822.c`'s
`ReadMessage()` pushes the captured address in at both its capture site
and its per-message reset; `messages.c` pulls it back out.
Rebuilt clean; `nm -u build/dlib/atk/messages.do` shows zero undefined
imports for any of this afterward (confirms it now resolves via
`class_Lookup`'s runtime name-string lookup, not link-time/load-time
symbol binding), and the crash was confirmed gone live. See
`revival/doc/html-mail-rendering-design.md` for the
feature this was building (per-sender trusted images, deliberately kept
independent of the existing tracking-pixel-blocking preference).

### 2026-08-21 — Xft "migration" was never doing real fontconfig resolution; fixed, plus two rollout bugs

Full analysis and fix in `porting-assessment.md` §9, "Update 2026-08-21"
(the bug itself was found and scoped the day before, in "Update
2026-08-20" of the same section). Summary: `xfontdesc_GetXftFont`
(`xfontd.c`) never independently resolved a font by family/size through
fontconfig — it only antialiased whichever bitmap font the legacy
X-core-font matcher happened to land on, so arbitrary CSS font sizes
(added the same day for HTML-mail rendering) got the nearest bitmap PCF
stretched to fit instead of a genuinely scalable outline.

- `xfontd.c`: `xfontdesc_LoadXFont` now calls `XftFontOpenName` with a
  fontconfig pattern built from the same `xfamily`/`weight`/`slant`/
  `desiredSize` inputs, independent of the X-core-font cascade below it.
  Gated on whether the literal, alias-driven font name attempt already
  failed — succeeding there means AUIS's own `fonts.alias` has a
  deliberate private-encoding mapping (icon/symbol/cursor fonts:
  `andysymbol`, `xshape`, `icon`, `msgs`), which must never go through
  fontconfig (confirmed live that fontconfig substitutes *some* real
  Latin font for literally any string, silently turning icon glyph codes
  into literal letters — first rollout bug, fixed by switching from a
  family-name guess to this alias-success signal). Second rollout bug: a
  leftover safety check re-verified the *final* core-font match's XLFD
  registry before accepting the fontconfig font, which rejected
  perfectly good fonts for any family with no real core-protocol match
  (e.g. `arial`) once its fallback cascade bottomed out on the wrong
  encoding — removed, since the alias-success gate already established
  intent.
- `xfontd.c`: `xfontdesc_WidthTable` now sources per-character advance
  widths from the resolved Xft font's real metrics (`XftTextExtents8`)
  instead of the core font's when one is in play — the two disagreeing
  produced visibly uneven, gappy spacing on ordinary text.
  `HeightTable`/`StringSize`/`TextSize`/`CharSummary` deliberately left
  on core metrics (scope note in the doc).
- `xgraphic.c`: `xgraphic_DrawChars`'s vertical alignment math now reads
  ascent/descent from the resolved Xft font instead of the core "dummy"
  `XFontStruct` when one exists — reinstates the 2026-07-12
  calc-investigation experiment (`claude-history/
  calc-text-rendering-investigation.md`) that was shelved as a no-op at
  the time, now load-bearing since the visual font can genuinely diverge
  from the core font.

Verified live against the Book Rack fixture: Andy symbol glyphs, default
Andrew text, and HTML-mail inset text (Arial/Georgia) all render
correctly; a console flood of `X error 2-BadValue ... operation 45:0`
seen mid-rollout was gone after both bug fixes above.

### 2026-08-21 — `arb`/piano demo inset: a 1988 `short` overflows on a legitimately-computed size; one bug fixed, a second, deeper one found and left open

Unrelated to the Xft rollout above, reported live: `amsdemo`'s "Mail for
your Ears" message — an `arbiter`/`arbiterview`-wrapped interactive piano
keyboard, one of ATK's original arb-object demos — rendered as nothing at
all: the surrounding text flowed straight through with zero reserved
space, no error, no visible box.

Traced (temporary `fopen`-based tracing in `lsetv.c`, `pianov.c`,
`drawtxtv.c`, `lpair.c`, removed before commit) to `struct viewitem` in
`txtvinfo.h`: `vi_width`/`vi_height` are a 1988-original `short width,
height`. This piano's nested `lset`/`lpair` tree — four keyboard octaves,
several control buttons, and a `textview` displaying the tune as 68 lines
of raw note data (`1,16,659.241394 E`, etc.) — has a genuine, recursively-
summed desired height of ~33,000px once that `textview` is squeezed into
a narrow column. 32991 overflows a signed 16-bit `short` (max 32767),
wrapping to -32545; that negative height is what actually got reserved in
the text line, collapsing every leaf view's real draw call
(`pianoV__DrawFromScratch`) to `width=0, height=0`. Confirmed live via the
overflow arithmetic matching exactly. Fixed by widening both fields to
`long`, matching every other size computation in this call chain, which
has been `long` throughout since long before this branch existed — see
the comment at the field for the full chain of reasoning and why
`MAXSANEHEIGHT` (`lpair.c`, raised 2048→1,000,000 on 2026-08-18 for an
unrelated, legitimate bug) is *not* the right place to re-clamp this: that
threshold used to accidentally protect against this exact overflow as a
side effect, silently mis-sizing the piano for its entire ~35-year life by
picking the wrong sibling's height in `lpair__DesiredSize`'s side-by-side
`MAXSANEHEIGHT` guard rather than the tune display's real (enormous) one
— the tune was apparently never actually fully visible, on any machine,
ever. Re-lowering that threshold would silently reintroduce the bug it
was raised to fix (Book Rack's legitimately-tall HTML table content, up
to ~6887px, needs to pass through uncapped too).

The overflow fix is real and committed. A second, deeper, *not* fixed
issue remains open: even with the overflow gone, the tune `textview`'s
reported desired height is itself wildly width-sensitive — a 5px change
in the offered column width (428→433) flips the keyboard's actual drawn
height between a reasonable 202px and the same pathological ~16,000px,
with no width-dependent change visible at the top-level query (`desh`
stayed a constant 32991 throughout — the variance is entirely in how that
one committed total gets redistributed through `lpair_ComputeSizes`'s
percentage split, not in what's queried). Root cause not yet isolated;
current best evidence points at a first-paint-vs-resize timing gap in
`lpair_ComputeSizes` (`lpair_GetLogicalHeight`, not the `DesiredSize`
result, drives the real pixel split, and only gets updated to the bad
33,000px total sometime after first paint, not immediately) — resolved
in the 2026-09-02 entry below; there is a self-contained
repro fixture (`revival/piano_isolated.ez`, the same arb/piano tree lifted
out of the full demo message with the surrounding text stripped, so it's
the very first and only thing laid out).

### 2026-08-21 — Xft rollout follow-up: X BadValue root-caused, a second live-metrics gap (vertical line spacing) found and fixed

Two more issues found live after the fixes in the entry above were
already committed. Full analysis in `porting-assessment.md` §9, "Update
2026-08-21 (cont.)".

- **`X error 2-BadValue ... operation 45:0` root-caused and fixed.**
  Instrumented every `XLoadQueryFont` call site in `xfontd.c`'s legacy
  X-naming-convention cascade to log the exact XLFD pattern; reproduced
  live. Fires specifically on `-*-courier-medium-r-*-*-0-<size>-96-96-
  p-*-*-*` -- the "scalable font at actual DPI" `pixel_size=0` attempt
  -- for the `courier` family, which apparently has no genuine scalable
  resource under XQuartz's core-font path (only bitmap PCFs), unlike
  `times`/`helvetica` where the identical pattern shape succeeds. Fixed
  by skipping this whole 7-step guessing cascade once fontconfig has
  already resolved a font above it -- drawing no longer depends on this
  cascade succeeding, only a few lower-traffic metrics methods still
  read its result as an approximation. The two `GetClosestFont` searches
  below it were deliberately left running (real `XListFonts` enumeration,
  not this cascade's synthetic patterns) to keep giving those methods a
  reasonably-matched fallback font. A separate hypothesis that this same
  `BadValue` was the cause of the piano inset disappearing (see the
  entry above) was tested and ruled out live -- unrelated bugs that
  happened to be on the same test message.
- **`GetFontSummary` (`xfontd.c`) was a second, previously-missed live
  consumer of core-only metrics.** Not `HeightTable` (confirmed dead
  code, correctly left alone) but a *different* method: `newlineHeight`/
  `maxHeight`, which `textv.c`/`drawtxtv.c`/`fnotev.c` actually use to
  space line N+1 below line N, still came exclusively from the legacy
  core font. Symptom: a large CSS emphasis run's ascender visibly
  collided with the line above it -- the reserved line height came from
  a small core-font fallback, the drawn glyph from the much larger
  genuinely-scalable Xft font. Fixed by overriding `newlineHeight`/
  `maxHeight`/`maxWidth`/`maxSpacing`/`maxBelow` from the resolved Xft
  font's own metrics when one exists (Xft's `height` field turned out to
  be a better `newlineHeight` source than the old `ascent+descent` sum).
  `maxLeft` and the character-validity loop left on core metrics, no
  clean Xft equivalent and no reported symptom there. Verified live.

### 2026-08-21 (follow-up) — `arb`/piano demo: the "first-paint-vs-resize timing gap" theory disproved, two independent leaf-level bugs found instead, both still open

Resumed the arb/piano investigation from earlier the same day (the
`short`-overflow fix, already committed, is unaffected by any of this).
Set up fresh temporary tracing — `lpair_ComputeSizes`/
`ComputeSizesFromTotal` (`lpair.c`), `celview_DesiredSize`/
`celview_WantNewSize` (`celv.c`), and the `AllocateLineItem`→
`InsertView` commit point (`drawtxtv.c`) — all writing to one shared
`/tmp` log with a call counter, all removed before this commit.

Disproved the earlier theory (logged in `revival.md` after the first
session) that a first-paint-vs-resize timing gap in when
`lpair_ComputeSizes` picks up the real committed geometry was the bug.
It isn't: `vi_height=32991` is committed via `InsertView` on the very
first `textview_FullLineRedraw` pass, before any resize. The apparent
"first paint looks fine" from the earlier session was a full re-test
artifact (almost certainly a stale `ez` window being reused instead of
re-reading the edited file — the same trap hit twice more this session
before being recognized: always confirm via `ps` that no other `ez`
process is running before treating a result as clean).

Traced the real chain instead: the split that gives the piano itself
100% of its parent's height (`objsize=[0,100]`, the "Objects/Views"-
wheel-row-vs-piano split) is a correct, faithful percentage division —
not a bug. The actual defects are two independent leaves inflating the
total that split divides:

1. **The tune `textview`** (`REF< score`, 68 lines of raw note data)
   has a real, honestly-computed ~33,000px wrapped-content height in a
   narrow column, and `textview__DesiredSize` (`textv.c`) has no upper
   bound on it, unlike the base `view__DesiredSize` fallback's 2048
   cap. Confirmed fixable at the data level: giving the wrapping `cel`
   an explicit `desh` (e.g. 150) does correctly short-circuit
   `celview__DesiredSize`'s `view_WidthSet` case, traced live down to
   the exact `*dHeight = self->desh; return view_Fixed;` line actually
   executing. `celview__WantNewSize`'s existing reset-on-resize logic
   (which unconditionally clears a cel's explicit `desw`/`desh` back to
   `UNSET` whenever anything wants a new size — apparently meant to
   release a user's manual cel-drag-resize) was suspected of wiping this
   fix on relayout; traced and ruled out — it never actually fires for
   this cel in this scenario. Not committed as a real fix: a hardcoded
   `desh` in the datastream is fragile in principle (exactly the kind of
   value `WantNewSize` exists to clear under other circumstances) and,
   more importantly, doesn't address why the underlying computation is
   unbounded in the first place. `textview__DesiredSize` is also what
   Book Rack's real pagination depends on for genuinely long documents,
   so a blanket cap there risks reintroducing that bug's shape for a
   different reason -- needs a fix scoped to *this* call site's "advisory,
   OK to cap" nature, not `textview__DesiredSize` in general.

2. **Two empty spacer `lset` leaves** (blank filler cells near the
   "rest" button and the "speed"/"duration" controls — `OBJ<`/`VIEW<`
   left blank in the datastream) independently inflate the total even
   with the tune textview capped. A leaf `lset` with `self->child ==
   NULL` falls through `lsetview__DesiredSize` into
   `lpair__DesiredSize`'s final catch-all (`self->obj[0] &&
   self->obj[1]` is false for a non-split leaf), which just echoes back
   whatever height it was offered, clamped only to `MAXSANEHEIGHT`
   (1,000,000, raised from 2048 on 2026-08-18 for an unrelated,
   legitimate fix — see above). Traced live: exactly `16384 − 2`,
   matching `AllocateLineItem`'s unconstrained offer verbatim, for a
   leaf with *zero content*. This is the same "echo the offered size
   instead of computing a real one" pattern already fixed once in
   `lpair__DesiredSize`'s `HORIZONTAL`/stacked `pass != view_HeightSet`
   branch on 2026-08-18 — this is a second, distinct instance of it, in
   the childless-leaf catch-all rather than a real split branch.

Neither fixed at the time; see the 2026-08-31 and 2026-09-02 entries
below. All temporary tracing reverted;
`fossil status`/`fossil diff` confirmed clean before this commit.
`revival/piano_isolated.ez` (added the same day, unaffected) remains
the standalone repro — a fresh, guaranteed-not-reusing-a-stale-window
`ez revival/piano_isolated.ez` is now sufficient on its own, no resize
needed.

### 2026-08-31–09-01 — `arb`/piano demo: empty-spacer leaf fixed and committed; a real `ANDREWDIR` build bug found along the way; overall sizing still open, root-caused to a deeper architectural mismatch

Resumed the arb/piano investigation again. Set up fresh temporary
tracing (`lpair_DesiredSize`/`ComputeSizes` in `lpair.c`,
`AllocateLineItem`/`InsertView` in `drawtxtv.c`, `lsetview_DesiredSize`/
`lsetview_Update` in `lsetv.c`, `celview_DesiredSize` in `celv.c` — all
writing to one shared `/tmp` log, all removed before the commit below).

**Fixed and committed:** the second of the two leaf-level bugs logged
2026-08-21 (`revival.md`/above) — a childless `lset` spacer leaf
(`lpair.c`'s final `DesiredSize` catch-all) now clamps to `STARTHEIGHT`
instead of echoing back whatever height it was offered. Piano now draws
correctly (not blank, not a 16,000px blowup) on first launch, no resize
needed.

**A real, separate, unrelated build bug found and fixed (locally):**
early testing this session gave confusing, contradictory results —
data-file `desh` edits that should have changed rendering had no effect
at all. Root cause: `andrdir.h` (generated from `site.h`'s
`DEFAULT_ANDREWDIR_ENV`, the ultimate fallback `AndrewDir()` uses when no
`ANDREWDIR` env var or `AndrewSetup` file overrides it) was stale,
pointing at a *different* checkout's `build/` tree. Its Makefile rule
(`src/overhead/util/hdrs/Imakefile`) depends only on `system.h`, not on
`site.h`, so `make` never regenerates it after a `site.h`-only change.
This meant every dynamically-loaded class (`lsetview`, `celview`,
everything under `adew`) was silently loading `.do` files from the wrong
checkout, while statically-linked code (`lpair`, `text`) correctly
reflected this checkout's own source — a hybrid that invalidated a good
portion of this session's early live-testing before `lsof` on the
running process's loaded `.do` files exposed it. Fixed for this checkout
via `rm -f andrdir.h; make andrdir.h` (regenerate) plus `touch
andrwdir.c; make dependInstall` (recompile) in
`src/overhead/util/hdrs`/`lib` — nothing to commit (the fix lives
entirely in a regenerated build artifact, not source), and the
underlying Makefile dependency gap is undocumented and will recur after
any future `site.h` change without a full `make Clean; make World`.
Logged in `revival.md`'s Open Issues as a real, if narrow, gotcha.

**Overall piano sizing: root-caused further, not fixed.** With both leaf
bugs fixed, the piano renders correctly but noticeably larger than
trunk's own rendering. Traced this to an architectural mismatch, not a
simple bug: the 1988 data's percentage splits were tuned for the *old*
engine, where a stacked split queried the way `drawtxtv.c` queries
embedded views used to short-circuit to one flat `STARTHEIGHT`
placeholder for an entire subtree, regardless of content. The
2026-08-18 fix (needed elsewhere, for real HTML-table content) made
stacked splits genuinely sum their children's real heights instead —
correct, but it means old data tuned around the flat-placeholder
shortcut no longer reproduces original proportions once real per-leaf
sizes actually get summed.

Two live-tested tuning approaches were explicitly rejected:
lowering `valueview__DesiredSize`'s shared `75×75` fallback got the
piano very close to trunk visually, but broke `GSC.ez`'s cookie-order
sliders (confirmed live, side-by-side against trunk) — that default is
shared by every value-type widget in AUIS and must not change. Giving
`pianoV` its own larger, keyboard-shaped `DesiredSize` override made the
total *worse* (331px → 577px, traced live) rather than better, since a
more honest larger number for one leaf still feeds the same SUM that
inflates everything else. Both reverted; `fossil diff` confirmed clean
before the commit above.

A third approach — bounding the whole widget via an explicit `desh` on
the wrapping arbiter (the same pattern already proven to work for the
tune `textview`) — was tried and had *zero* measurable effect, leading
to a new, real, not-yet-fixed finding: `lsetview` has two distinct
fields, `child` and `app` (`lsetv.ch`: `struct view *child, *app;`).
`lsetview__DesiredSize`'s forwarding check
(`self->mode != lsetview_IsSplit && self->child`) forwards the query to
`self->child`, but the actually-displayed content for a leaf wrapping an
application-layer object (this arbiter) is inserted via `self->app`
(`lsetview__Update`'s `FirstUpdate`/`UpdateView` case), which
`view_GetApplicationLayer()` can set to a different object than
`self->child`. A live refname trace on `celview__DesiredSize` confirmed
it: every other named leaf in the tree (`Read`, `score`, `kb-0`..`kb-3`,
etc.) shows up in the trace; the arbiter's own refname (`ab1`) never
does — its `DesiredSize` query never reaches `celview__DesiredSize` at
all, so the `desh` set on its data is never read. Next session: decide
whether the forwarding check should use `self->app` instead of (or
alongside) `self->child`, and understand why the two differ for this
leaf type specifically. Fixing this would likely also eliminate a
separate, confirmed-bounded (not runaway) one-time "settle" resize on
first interaction, since a `desh`-bounded `celview__DesiredSize` returns
without querying children at all.

`revival/piano_isolated.ez` reverted to its last-committed form (no
`desh` edits kept — none were conclusively adopted); all temporary
tracing across `lpair.c`/`drawtxtv.c`/`lsetv.c`/`celv.c` removed and
confirmed via `fossil diff` before the empty-spacer fix was committed
alone.

### 2026-09-02–09-03 — `arb`/piano demo: overall sizing and the settle-transition RESOLVED — the earlier `child`/`app` theory was a dead end, real cause was a single misidentified trailer field

Picked the investigation back up from the 2026-08-31–09-01 entry's "next
session" pointer. Re-added live tracing (`MAKEVIEW` in `lsetv.c`'s
`makeview()`, `SETDATAOBJECT` and `CELVIEWDS` in `celv.c`'s
`SetDataObject`/`DesiredSize` — again all temporary, removed before the
commit below) and re-verified the previous session's leading theory
against the actual code first, rather than trusting the carried-over
conclusion.

**The `child`/`app` theory didn't hold up.** `arbiterview` never
overrides `GetApplicationLayer`, so it inherits `view__GetApplicationLayer`
(`view.c`: `return self`) — meaning `lsetview::makeview()`'s
`self->app = view_GetApplicationLayer(self->child)` always resolves to
`self->app == self->child` for an arbiter leaf specifically. The
`child`/`app` split is real in the `lsetview` struct, but it wasn't the
mechanism blocking this bug.

**What was actually happening: two different objects with two different
trailer formats sit within a few lines of each other in the datastream,
and the earlier `desh` edits landed on the wrong one.** The *lset slot*
that wraps the arbiter (`lset,539486216`, refname `ab1`) has its own
7-field trailer (`type pct nobar vcenter autoheight application did lid
rid`-family fields, no `desh` at all). The *arbiter's own `cel`
dataobject* (`cel,539486472`) has a completely separate 6-field trailer
(`application did script desw desh mode`, written by `cel__Write`)
sitting on the line immediately after the arbiter's nested content
closes. Both trailers are plain space-separated numbers with no field
labels, a few lines apart, and easy to conflate by eye. All of the
previous session's `desh=150`/`desh=280` edits on "the outer arbiter,
id 539486472" were applied to the *lset slot's* trailer line (`0 0 0
539486472 0 0 0`, at the very end, right before that slot's own
`\enddata{lset,539486216}`) — a field position with no `desh` semantics
whatsoever — which fully explains the "zero measurable effect no matter
what value was tried" result reported at the time.

The earlier session's supporting trace evidence ("`celview__DesiredSize`
never fires for refname `ab1`") was real but was answering a different
question than it appeared to: `ab1` is the *lset slot's* refname field
(`struct lset`'s own `char refname[64]`), not the arbiter dataobject's
refname. The arbiter's own `cel.refname` field (a completely separate
field, inherited by `arbiterview` from `cel`/`celview`) holds `ab2` in
this data. `celview__DesiredSize` was firing the whole time — the trace
was just filtering on a string (`ab1`) that was never going to appear
there.

**The fix:** `revival/piano_isolated.ez` line 819, changing
`1 539486728 0 0 0 0` (the arbiter's own trailer — `application=1
did=539486728 script=0 desw=0 desh=0 mode=0`) to `1 539486728 0 0 150
0`, setting `desh=150`. Verified via trace before touching the render at
all: `SETDATAOBJECT refname=ab2 ... desh=150` followed by repeated
`CELVIEWDS refname=ab2 ... desh=150` confirmed the value now reaches
`celview__DesiredSize` and its existing (and always-correct)
`self->desh != UNSET` short-circuit. Live-confirmed by the user: both
the oversized rendering and the one-time settle-transition are gone,
`GSC.ez` (untouched by a purely data-local, single-file edit) still
renders correctly, and the piano now looks slightly *better* than
trunk's legacy rendering, purely from this branch's independently
improved font selection. Committed alone (`fossil commit`, 2026-09-03)
after confirming `lsetv.c`/`celv.c` were back to byte-identical
(`fossil diff` empty) with tracing removed and `src/atk/adew` rebuilt
clean. `revival.md`'s "Old bugs never found till now" narrative extended
to the full resolution; the corresponding "Open issues" bullet removed
(only the separately-real, still-unfixed `andrdir.h`/`site.h` Makefile
dependency gap remains logged there).

**Follow-up, same day:** the fix above only touched
`revival/piano_isolated.ez`, a copy of the arb/piano tree lifted out of
the actual amsdemo message for isolated testing — it did not fix
anyone else's use of the same piano data. Found and fixed the real
source: `src/ams/demo/d7` (the "Mail for your Ears" amsdemo message,
`Subject:` confirmed via its companion `d7.heads`) carries the
byte-for-byte same arb tree, including the same unset `desh` on the
same trailer line. Applied the identical one-line edit there. Verified
on a scratch copy (`ez` against a copy in `/tmp`, not the tracked file
directly, to avoid any risk of `ez`'s own autosave touching the source
before the fix was confirmed) before committing `src/ams/demo/d7`
itself. No other tracked file in the source tree carries this arb data
(checked via `grep` for the object's datastream IDs).

### 2026-09-11 — `andrdir.h` Makefile dependency gap fixed

Closed the one still-open item from the 2026-08-31–09-01 entry.
`GENHDR_CMD` (the recipe that bakes `DEFAULT_ANDREWDIR_ENV` into
`andrdir.h`) actually depends on `site.h` transitively via `andyenv.h`,
`allsys.h`, `allsys.mcr`, `site.rls`, `site.mcr`, and the per-platform
`$(SYSTEM_H_FILE)` — but `andrdir.h`'s rule
(`src/overhead/util/hdrs/Imakefile`) only listed `system.h` as a
prerequisite. Fixed by depending on `Makefile` itself instead of
enumerating each upstream input: `Makefile`'s own self-rebuild rule
(`MakefileTarget()`, `andrew.rls`) already depends on all of them, so
this one edge transitively covers the known bug and any future one in
the same family, at the cost of occasionally rebuilding `andrdir.h` on
a config change that doesn't actually touch `DEFAULT_ANDREWDIR_ENV` —
cheap and harmless. Verified live: touching `Imakefile` and running
plain `make` in `src/overhead/util/hdrs` correctly triggered GNU Make's
"remake the Makefiles first" behavior (confirmed `/usr/bin/make` here
is genuine GNU Make 3.81), regenerating `Makefile` and then rebuilding
`andrdir.h` with the correct path in the same invocation, with no
manual `rm -f andrdir.h` workaround needed. `make dependInstall`
confirmed clean afterward. `revival.md`'s "Old bugs never found till
now" section updated to log this as resolved.

### 2026-09-12 — Forward-paging bug (item r.) logged properly; wrong repro vehicle discovered (twice) while re-confirming it

Before resuming the forward-paging investigation (item r., found
2026-08-20/21, not fixed), realized it had never been logged in
`revival.md`/`porting-assessment.md` — only in
`html-mail-rendering-design.md`. Added it to both (`porting-assessment.md`
item r., `revival.md`'s Open issues), and refreshed `roadmap.md`'s stale
2026-08-17 date.

Re-confirming the repro then surfaced two dead ends, both now logged
(`porting-assessment.md` item s., `revival.md`'s Open issues):

1. `build/bin/ez revival/tests/bookrack.html` (opening the raw fixture
   directly) segfaults reliably — but appeared not to reproduce under
   `lldb`. Root cause: `lldb` disables ASLR by default; re-enabling it
   (`settings set target.disable-aslr false`) reproduces the crash
   immediately with a full backtrace (`EXC_BAD_ACCESS` in
   `mfm_alloc`←`stylesheet__Add`←`stylesheet__Read`←`text__ReadTemplate`
   ←`html__InitializeObject`, `html.do` = `src/contrib/srctext/html/
   html.c`). More importantly, this crash is in `ez`'s own pre-existing,
   extension-selected document-template class, entirely unrelated to
   `atkams/messages/lib/htmlatk.c` — opening a raw `.html` file directly
   with `ez` was never a valid way to exercise the mail renderer.
   `revival/tests/bookrack.html` is input to `htmlatktest.test`, not
   something to hand to `ez`.
2. The seemingly obvious fix — `htmlatktest.test writeds <fixture>
   <outfile>` then `ez <outfile>`, avoiding the `srctext/html` class by
   opening a real `.ez` datastream — doesn't crash, but `ez` shows a
   blank buffer. Initially reported as "confirmed working" based only
   on the process staying alive (no crash) — wdc caught this
   immediately, correctly pointing out that surviving isn't the same as
   rendering anything. Investigated properly: `htmlatktest.test dump`
   on the same fixture proves the renderer itself is fine (rich, real
   text runs, links, italics). The `.ez` file `writeds` produces instead
   has every leaf `text` object completely empty and the `lset`
   scaffolding drastically truncated versus the real ~87-split/165-leaf
   structure `dump` shows — a real, separate, not-yet-root-caused bug
   in the `writeds`/`text_Write` serialization path. Not investigated
   further this session.

Net result: the only confirmed-working repro for the forward-paging bug
remains live in `messages` against the real message, exactly as
originally tested 2026-08-20/21 — not `ez` on the raw fixture, and not
`ez` on a `writeds` output.

### 2026-09-12 (follow-up) — `writeds` was never broken; found and fixed a `grep`-wrapper tooling trap, and `writeds` is now the standing repro for bug r.

Revisited item 2 above (`writeds`/`text_Write` "silently drops almost
all content") before starting to fix it. Re-ran the exact same
`dump`-vs-file-content comparison and got the opposite answer: the
`.ez` file `writeds` produces has balanced `begindata`/`enddata` pairs
(191 `text`, 313 `lset`) and real fixture text throughout ("Shahrnush
Parsipur", "George Martin", "Shelf Awareness"). The difference: this
shell's `grep` is shadowed by a wrapper function (invokes a `ugrep`-
based tool via `exec -a ugrep ...`) that silently under-counts or
mis-errors on some patterns instead of failing loudly — that's what
produced the false "everything is empty" result both times (this
session's re-check, and the original finding in item 2). `command
grep` bypasses the wrapper and gives correct counts. Lesson for any
future investigation in this repo: if a `grep`-based finding looks
suspiciously total (0 matches, or *everything* broken), re-check with
`command grep` before trusting it.

Cross-checked independently of `grep` entirely: `htmlatktest.test
roundtrip` on the `writeds` output reproduces the identical
190-leaf/120-non-empty content split that `dump` shows against the
original fixture — the write and read paths are both sound. wdc then
opened the `writeds` output directly in `ez`: text rendered correctly
(images didn't, as expected — `writeds` wires no image resolver), and
**the forward/backward paging asymmetry reproduced on this fully
offline file**: `^V` forward reaches an apparent end in 4 screenfuls;
`<ESC>V` backward from there takes 10 screenfuls to reach the true top,
surfacing text forward paging never showed — matching the original
live-`messages` measurement (4 forward / 9 back) to within one
screenful.

`writeds` is now the standing repro for bug r.: fast, fully offline, no
live `messages`/mbox setup needed. Live `messages` against the real
message remains a valid fallback but is no longer required. Docs
corrected: `porting-assessment.md`'s item r. writeup, `revival.md`'s
Open issues entry for this bug.

### 2026-09-13 — Forward-paging bug (item r.) RESOLVED: root-caused and fixed via a live `lldb` session against the offline `writeds` repro

wdc switched permission modes to let this session drive `lldb` directly
(a prior attempt was flatly denied by the auto-mode command classifier,
consistent with the "Auto Mode Permissions" pattern already noted
elsewhere — Edit mode denied it too, since it turned out Edit mode
grants no Bash execution at all; a later retry with absolute paths
swapped for relative ones worked, so the denials were keyed to the
literal command string, not the tool itself).

**Setup snag, fixed:** the first `lldb`/`process launch` attempt
against `build/bin/ez` "exited status 0" instantly with no breakpoints
hit — `ez` daemonizes (double-forks) by default, so `lldb` was only
ever watching the short-lived parent. `ez -d <file>` (the same `-d`
that suppresses forking for `helpa`/`eza` per existing project notes)
fixed it; `application__ParseArgs` (`atk/basics/common/app.c:131-134`)
confirms a bare `-d` sets `self->fork = FALSE`.

**Method:** broke on `textview__LineRedraw` to capture the live buffer's
`textview*` the moment the window's initial paint begins (this is the
one real interactive textview — nested `lset`-leaf cells get their own
`textview`s only in the recursive `AllocateLineItem`/`view_DesiredSize`
calls this same breakpoint also catches, never through `LineRedraw`
itself); disassembled `textview__MoveForward` (no DWARF in this build)
to find `self->pixelsComingOffTop` at struct offset `+0x190` (triple-
confirmed against three separate store/load sites in the disassembly);
then called `textview_NextScreenCmd`/`PrevScreenCmd` directly via
`expr`, reading that offset after each call — exactly what a real
`^V`/`<ESC>V` keypress does, with no X11 input automation needed. A
first attempt calling the inner `textview__MoveForward`/`MoveBack`
primitives directly (skipping the command wrapper) gave misleading
results — skipping `textview_SetTopOffTop` meant `pixelsReadyToBeOffTop`
never got promoted from `pixelsComingOffTop`, so `BackSpace`'s fast path
(guarded on that field) never saw the prior forward scroll at all.

**Finding:** 20 successive real 367px page-forward requests against the
`writeds` output produced `pixelsComingOffTop` = 0 → 367 → 1101 → 2569 →
5505 → 6616(capped) → 6616 × 15 more — each value exactly
`2×previous + 367`, reaching the cap in 5 requests. 25 successive 367px
page-*backward* requests from that capped position decremented
linearly, 6616 → 6249 → 5882 → … → 0, taking 19. The doubling: 
`textview__MoveForward`'s "last line" cap branch computes
`newOffTop = self->pixelsComingOffTop + (units - i)`, but `(units - i)`
alone is already correct — `i` is seeded to `-self->pixelsComingOffTop`
for exactly that reason, and the multi-line case always resets
`self->pixelsComingOffTop` to 0 before reaching this branch, masking the
bug. This renderer's whole-message-as-one-giant-embedded-view shape
means the very first (and only) line is also the last, so the branch
runs on the loop's first iteration, before any reset — double-counting
the already-scrolled amount on every repeated forward page.

**Fix:** `textv.c`, drop the erroneous re-add:
`newOffTop = units - i;`. Rebuilt `libtext.a` (`make textv.o` +
`make dependInstall` in `src/atk/text`), relinked `runapp`
(`make install` in `src/atk/apps` — `text` is statically linked, and
`ez` is a plain `InstallLink` symlink to `runapp`, confirmed via its
Imakefile, so relinking one fixes both). Re-ran the identical `lldb`
sequence post-fix: forward now advances linearly too — 367 → 734 → 1101
→ … → 6606 → 6616(capped), 18 requests to cap, matching backward's 19.
The asymmetry is gone.

Docs updated: `revival.md` (bullet moved from Open issues into "Old bugs
never found till now," resolved), `porting-assessment.md` item r.
(resolution + superseded trace kept in a collapsed `<details>` block).

### 2026-09-15–09-16 — Link clicks wired up (old roadmap item 1): table-cell links, then image-wrapped links, three real bugs found live along the way

Design doc's Links section had `htmlatk_LinkAt`/`htmlatk_LaunchURL`
built and tested but no `Hit()`-override wiring at all — clicking a
link in a real rendered message did nothing. Landed in two scoped
phases (table-cell text links + cut-buffer copy; then image-wrapped
links), each one exposing the next problem only once the previous fix
was tested live against the real National Grid fixture rather than
just the offline `htmlatktest.test` tool. Full mechanism for all of
this is in `porting-assessment.md` item t.; this entry is the dated
summary.

**2026-09-15:**
- `t822view__Hit` (`text822v.c`) + shared `htmlatk_HandleLinkHit()`
  (`htmlatk.c`): left-click launches, right-click copies to the X cut
  buffer. Tested live: no links in National Grid were reachable at
  all — every one sits inside a `<table>` cell, and cells render via
  plain `textview`, not `t822view`.
- New `htmllinkview` class (`htmllinkv.ch`/`.c`) used as
  `BuildLsetCell`'s cell viewname instead of the auto-derived one.
  Tested live: left-click worked, right-click didn't —
  `GetDotLength()`/`GetDotPosition()` aren't reliable after a right
  click (`textview__Hit`'s `RightDown` extends the existing selection
  toward the click point rather than placing a fresh zero-length
  point the way `LeftDown` does). Fixed by using
  `textview_Locate(self,x,y,&vptr)` — the raw click coordinates — for
  both buttons instead.
- Found + fixed live: cell `text` objects default to editable
  (`text_SetReadOnly` was never called on them, unlike the top-level
  message body), which silently defeated `htmlatk_HandleLinkHit`'s
  read-only gate for every cell link regardless of click handling
  being otherwise correct.
- Found + fixed live: the right-click "Copied: `<url>`" echo was
  itself invisible for a long URL — the message line is a single
  fixed-height line that word-wraps rather than clips, so the URL's
  own start scrolled out of view. Kludged: dropped the space after
  the colon so more of the URL survives before the wrap point (a real
  fix would mean touching `frame.c`'s shared, cross-application
  message-line sizing — out of scope for this feature).

**2026-09-16:**
- Removed a `vptr != NULL` rejection in `htmlatk_HandleLinkHit`,
  added Pass 1 on a wrong assumption about `textview__Hit`'s
  click-delegation semantics. Structurally correct (confirmed via
  `htmlatktest.test dump`/`writeds` that an image's href style wraps
  its view-reference slot the same way it wraps real characters) but
  tested live: still nothing.
- Root-caused with a live `lldb` session attached to the running
  `messages` process — breakpoints on `htmlatk_HandleLinkHit`,
  `t822view__Hit`, `htmllinkview__Hit`, and `xim__Hit` (the true
  top-level mouse-event entry point). Traced one full click: the Down
  event's entire delegation chain fires exactly as expected and
  correctly resolves the embedded image view (confirmed by hand-
  chasing its `classheader`/`classinfo`/`name` pointer chain in
  `lldb` to the literal string `"imagev"`) — then nothing. Not
  another hit anywhere, including `xim__Hit` itself, for the click's
  Up half.
- Root cause: core ATK's `imagev__Hit` (`src/atk/image/imagev.c`,
  untouched by this project) requests input focus for itself
  unconditionally on first click; some consequence of that swallows
  the matching `ButtonRelease` before it ever redispatches. Real,
  pre-existing core-ATK behavior, reproducible for any embedded
  `imagev` in flowing text, independent of this renderer — out of
  scope to fix at the core-class root.
- Worked around: `htmlatk_HandleLinkHit` now acts on
  `LeftDown`/`RightDown` when the click resolved to an embedded child
  view (that's the only event such a click will ever generate),
  `LeftUp`/`RightUp` otherwise (plain text, unaffected).

Confirmed live against all five of National Grid's plain-text links
and all nine of its image-wrapped links, both mouse buttons.

Docs updated: `roadmap.md` (item 1 removed, moved into the project's
status narrative; new item added for a still-open cursor-hover
affordance request), design doc (Links section's status note,
"Known issues and planned work" #2), `porting-assessment.md` (new
item t., full mechanism for all three sub-bugs plus the `lldb`
trace).

### 2026-09-16 — Link-hover cursor (old roadmap item 6, requested right after item 1 above): table-cell links now post a distinctive cursor, gated to avoid over-applying to non-link cells

`htmllinkview` (`htmllinkv.ch`/`.c`) gained a `struct cursor *`,
following the same idiom `imagev.c`/`pshbttnv.c` already use: post it
over the view's own bounds (`im_PostCursor`/`RetractCursor`,
`im.c`/`xim.c`, no core-ATK change needed) from `FullUpdate`, retract
on removal. First version applied unconditionally to every table
cell, link or not — reported live ("large chunks of rendered html"
got the cursor) and fixed same day with a new `htmlatk_TextHasLink()`
(`htmlatk.c`), gating the post on whether the cell has a link
anywhere in it at all. Confirmed live: image links and whole-
paragraph text links behave correctly; a mixed-content paragraph
(link is only part of the text) still shows the cursor over the whole
cell — real, scoped, deliberately deferred imprecision, not a bug in
what shipped. `DrawBar()` (`src/atk/text/drawtxtv.c` ~line 922)
already computes the exact per-run rectangle that would fix this
precisely (it's what draws the underline), but hooking it means
editing core text-rendering code and handling multi-line-wrapped
links (one `struct cursor` per line-segment) — bigger scope than this
change, logged in `roadmap.md` item 5 (renumbered from 6 once item 1
below closed) rather than done now.

### 2026-09-17 — `cid:` embedded-image resolution implemented (old roadmap item 1): Content-ID parsing added to `mimepart.c`, plus scoping the right sibling-part search space in `text822.c`'s hand-rolled (non-tree) MIME handling

`mimepart.c` never parsed Content-ID at all before this; `struct
mimepart` gained a `contentid` field and `mimepart_FindByContentID()`
for lookup. The real work was in `text822.c`: `RenderHtmlPart()` had
no MIME-tree reference at all (just already-extracted HTML bytes),
and the file's own hand-rolled multipart boundary scan produces
independent per-part arrays (`AltParts[]`/`MixedParts[]`), not one
linked tree — three call sites needed three different answers for
what sibling-part scope (if any) actually has the embedded images,
reasoned from real MIME structure: a bare `multipart/alternative` and
a non-multipart top-level body have no siblings at all (empty scope);
the real case — `multipart/related`-shaped mail, walked by this
file's generic "mixed" path since it only special-cases alternative/
digest — has the embedded images sitting in `MixedParts[]` right
alongside the (possibly nested-alternative) text part. New
`ResolveImage()` dispatcher tries `cid:` first, always (no opt-in —
no network involved, unlike the existing `http(s)://` path it falls
back to only when remote loading is on). Full mechanism in
`porting-assessment.md` item u.

Verified in two stages: a standalone harness against both a hand-
built fixture and a new tracked one (`revival/tests/cid-image-test.
eml`, `multipart/related` with a hand-built 4×4 PNG), then live
against a *real* inbox message rather than injecting a synthetic one
— found via `grep -rlia '^Content-ID:' ~/.IMAP | xargs grep -lia
'src="cid:'` against the local IMAP mirror (`$HOME/.IMAP`, distinct
from `$HOME/.MESSAGES`), which turned up 14 real candidates. A
Microsoft Teams notification's circular sender-avatar image (`cid:`-
referenced, `border-radius:50%`, VML fallback specifying `fill
color="red"`) rendered correctly instead of a placeholder.

Docs updated: `roadmap.md` (item 1 removed, folded into the project's
status narrative; remaining items renumbered), design doc (`cid:`
mentions in the Images section and "Known issues and planned work"
#3), `porting-assessment.md` (new item u.).

### 2026-09-13 to 2026-09-28 — HTML mail: scrolling, tableaux, table layout

Condensed from the retired "Open items" list of `roadmap.md` (full text
in `claude-history/roadmap-2026-12-28.md`). Design: `html-scroll-plan.md`
and `html-mail-rendering-design.md`.

- **2026-09-16, link clicks.** `htmlatk_HandleLinkHit` (`htmlatk.c`),
  shared by `t822view` and the new `htmllinkview` class
  (`htmllinkv.ch`/`.c`): left-click launches the URL, right-click
  copies it to the X cut buffer; `<a href><img></a>` works too. Core
  `imagev` requests input focus on click, which swallows the matching
  button-release, so that path acts on mouse-down. Hover cursor
  (`Cursor_Gunsight`, via `im_PostCursor`/`RetractCursor`) for
  table-cell links only; the whole cell gets it.
- **2026-09-17, `cid:` images.** `mimepart.c` parses `Content-ID` and
  offers `mimepart_FindByContentID()`; `text822.c`'s `ResolveImage()`
  tries `cid:` first (no opt-in, the bytes are in the message), then
  `http(s)://` only when remote loading is on. Fixture:
  `revival/tests/cid-image-test.eml`.
- **2026-09-22, pixel-width tables scroll.** A `<table width=N>`
  (pixels) keeps its width and is wrapped in `lsetscrollview` /
  `lsetscrollcontent` (`lsetscrlv.c`, `lsetscrlc.c`); `100%` or unset
  still reflows. `lset.minwidth` carries the bottom-up natural width.
  `scroll.ch` gained `SetDrawBorder`/`GetDrawBorder` and a
  `drawborderoverridden` flag so `InitPrefs` cannot clobber a
  per-instance override. Fixed on the way: bookrack's crash paging
  forward (`DesiredSize` recursing into an unlinked nested table),
  a two-frame chrome flicker, and National Grid's large blank space
  (`CellMinwidth` folded the icon-only `fixedpx` hint into the
  tableau-floor signal; now excluded).
- **2026-09-25, elevator drag.** `textv.c` `getinfo()`/`position()`
  treated scrollbar position as proportional to character count, which
  fails when one "character" (an embedded table) is thousands of
  pixels tall; also true of a big raster in plain `.ez`. Oversized
  `containsView` lines now get a proportional weight in the position
  encoding (`html-scroll-plan.md`, Step 3). Five bugs found live: a
  `dictionary_*` string-literal key that never matched; a flat weight
  addition leaving an unreachable dead zone; an `int`/`long`
  truncation in `scroll.c` `set_frame()`; an out-of-bounds
  `self->lines[-1]` in `textv.c` `DoUpdate`; and `setframe()`'s
  `off` revalidation never running when a drag decoded exactly to the
  end (the endzone mis-landing).
- **2026-09-25, bookrack tableau bugs.** (a) First-click crash:
  `textview__LinkTree`/`FinalizeObject` dispatched on the elevator
  weight blob stored under a sentinel key; skipped. (b) Nested tables
  each wrapped themselves, giving two scrollbars; a `nested` flag now
  limits it to the outermost row. (c) `matte.c` `DesiredSize` recursed
  into an unlinked child (`view_GetIM` NULL), reaching colour
  allocation; guarded. (d) Horizontal scrollbar did not respond and
  endzone-left drew stale content: `lsetview__FullUpdate` forwarded a
  0x0 `view_FullRedraw` rectangle (as `lpair.c` already guarded), and
  `lsetscrollcontent` never cleared before repainting a pan. (e) The
  `messages` captions scrollbar collapsed after one scroll-back:
  `textv.ch`'s `EncodePosition`/`DecodePosition` macromethods kept the
  old literal 7 after `FINESCROLL` went to 14; now one shared
  `textview_FINESCROLL`. classpp inlines an inherited macromethod from
  the ancestor's installed `.ch`, which only `make install` in the
  ancestor's directory refreshes. (f) `lsetview__DesiredSize` leaf
  case had the (c) hazard; guarded (`lsetv.c`). (g) `observable`'s
  `nObservers`/`maxObservers` were `short` since 1988; `xcolormap`
  (one per display connection, colours never released) overflowed it
  after 32767 distinct colours, which one photo can reach. Widened to
  `int`, with `malloc`/`realloc` checks in `AddObserver`
  (`observe.c`); full `make Clean; make World`. Releasing a message's
  colours is still undone. (h) `DecodeWeight` rescaled click offsets
  with drag-only interpolation, zeroing them, so a click inside a tall
  view landed at its top; offsets at or below the line's `realOffMax`
  now skip the rescale (`textv.c`).
- **2026-09-25, cell backgrounds.** `<td bgcolor>` and
  `background-color` paint: cascaded td, tr, table; stored in
  `lset.ch`'s `bgcolor` (`\V6`); `lsetv.c` `makeview()` sets it after
  `view_LinkTree` (earlier crashed in `xgraphic_ApproximateColor`, the
  lazy-linking hazard; see the design doc, "Context across the build
  paths"). The "missing content" in the Book Rack newsletter was white
  text on an unpainted background. Later: `lpair_NOSEAM` and a matte
  `noborder` option removed the 1px seam and 2px border; `lset` gained
  `noseam` (`\V7`).
- **2026-09-27, three table-layout bugs** (`9e9ff1ce73`,
  `5d9b7447e7`, bookrack): `rowspan` ignored when counting columns
  (now `ComputeTableGrid`); empty width-less cells took an equal share
  (now 1px); fixed cells at a row's right end got 0px (new
  `lsetview_MakeHorzFixedRight`). Also (`99fd1423e0`):
  `lsetscrollview` and `lsetscrollcontent` disagreed on the safety pad
  (8 against 12), clipping 4px; now one constant,
  `lsetscrollcontent_MINWIDTH_SAFETY_PAD`.
- **2026-09-28, bookrack against Thunderbird** (`a232e8403c`,
  `ee0de0a0af`, `36b73f69ce`): cells get the full row height and place
  content by `valign`; `height=` is a minimum and `cellpadding` insets
  every cell; cell text left-justified (a `text` with no global style
  defaults to fully justified); `<div>` breaks lines, not paragraphs;
  edge `rowspan` cells become side columns; consecutive floated tables
  form one run; centered pixel-width tables; a paragraph opening with
  a floated image becomes a row. New `lset` fields `valign`,
  `minheight`, `halign`, `contentwidth`, `padding` (`\V 8`).

### 2026-10-25 — HTML mail: The Economist "Insider"

Preheader `?` rows (zero-width and narrow-space characters,
`max-height:0`); flattened wrapper tables and `<div>`s pass background
and `max-width` down (coloured bands, centered 600px column); text and
link colours checked for contrast against the painted background;
zero-margin paragraphs get no blank line; empty spacer cells take
their column's width; `!important` stripped. Gmail's U+202F maps to a
plain space. A first try at the stripe between row views put each view
on its baseline, which broke `<space>` paging; reverted, and a 1pt row
line shrinks the stripe instead.

### 2026-11-14 — JPEG codec moved to the system libjpeg-turbo; new build prerequisite

**Integration change: building now requires Homebrew's `jpeg-turbo`**
(`brew install jpeg-turbo`, added to `quickstart.md`'s Prerequisites).

The vendored libjpeg in `src/overhead/image/jpeg` was IJG version 4
(`JVERSION "4 10-Dec-92"`). Its `read_file_header` accepts only SOF0,
SOF1 and SOF9 frames, so it can't decode progressive JPEGs (SOF2), which
arrived in IJG v6 (1995). Image CDNs serve progressive JPEGs routinely.
The Economist newsletter's circular editor photo was one: a 1080×1080
progressive file showed nothing, while the baseline photo beside it
rendered.

- `config/darwin/system.mcr`: `JPEGBASEDIR = /opt/homebrew/opt/jpeg-turbo`,
  with `JPEGINCLUDES` and `JPEGLIB` (the static `libjpeg.a`) under it.
  The include path is the keg's own directory, not `/opt/homebrew/include`,
  so `atk/basics/common`'s other sources don't pick up Homebrew's zlib or
  X11 headers.
- `config/darwin/system.h`: `#undef MK_JPEG`, using the switch
  `allsys.mcr` always offered for a site-installed JPEG library. The
  vendored directory is no longer built; its source stays in the tree.
- `atk/basics/common/jpeg.c`: the 1992 callback interface (method
  tables, `jpeg_decompress`/`jpeg_compress`) is replaced by the libjpeg
  6+ API, 565 lines down to 309. The class interface and image types are
  unchanged. Also:
  - a custom `error_exit` longjmps back to the caller, since libjpeg's
    default calls `exit()`;
  - CMYK and YCCK JPEGs, which v4 also couldn't read, are converted
    to RGB, honoring Adobe's inverted storage;
  - `LoadJFIF` closes only a file it opened itself. Before, it also
    closed the caller's file, and every caller then closed it again;
  - `jpeg__Ident` accepts any `FF D8 FF` start rather than only JFIF.
    It has no callers, since Import makes the user pick the type.
- `atk/image/imgtest.c`: an optional output file, written through the
  class's own `WriteNative`, so decode and encode can be checked
  against another decoder.

Verified with `imgtest`, comparing our decode and re-encode against
ImageMagick's decode: progressive 34 dB PSNR, baseline 45, greyscale
40, CMYK 38 (an inverted control scores 3.6). wdc confirmed it live:
the Economist photo renders and other mail images are unchanged; a
JPEG imported into an `image` inset survives an `.ez` save and reopen;
and a TIFF exported as JPEG opens correctly in Preview.

On Linux the same library is the distribution's `libjpeg-turbo`
package (`libjpeg-dev` on Debian/Ubuntu, which installs libjpeg-turbo;
`libjpeg-turbo-devel` on Fedora). Its headers and API are identical, so only a platform
`system.mcr` needs `JPEGINCLUDES`/`JPEGLIB`.

### 2026-11-14 — Xlib display-lock hang

Every open ATK window could freeze at once, idle, in
`_XLockDisplay` under `XRefreshKeyboardMapping` (first seen and logged
above as not fixed). On a modifier `MappingNotify`, libX11 takes the
display lock and recomputes keys rebound with `XRebindKeysym`, which
`xim.c` does for Caps Lock and Num Lock variants; that recomputation
fetches the modifier map and takes the lock again. libX11 1.8 enables
thread locking by default, which made the lock real. `xim.c` now skips
the call for modifier changes when XKB is active (`bb191f6ea9`). An
`xmodmap` command that clears and restores the Lock modifier reproduced
the hang every time on the old code.

### 2026-11-14 to 2026-11-16 — HTML mail: Economist, LinkedIn, Kohl's, Amazon

- **Fonts and CSS.** `font-family` lists go through whole, escaped
  (`xfontd.c` passed fontconfig an unescaped name, where the `-` in
  `ui-serif` starts a point size). Numeric `font-weight` 600 or more,
  and `bolder`, are bold. The parser reads simple top-level `<style>`
  rules (`a`, `.x`, `a.x`) into inline styles (tag, then class, then
  `style=`) and drops `.class{display:none}` elements; `@media`,
  descendant selectors, ids and Outlook-only comments are ignored.
  `rgba(...,0)` is no colour, partial alpha blends onto white. Custom
  properties `var(--x)` use their fallback (they left Amazon's cells
  black through "couldn't parse color name"); other CSS functions give
  no colour; a one-colour gradient paints that colour
  (`solid_gradient_color`). Direction controls (U+202A-202E,
  U+2066-2069, U+061C) are dropped; soft hyphens are dropped;
  `<sup>`/`<sub>` are supported.
- **Borders, padding, rules.** Table and cell `border-top`/`-bottom`
  draw as rules (`StackRule`), left and right as 1px columns
  (`StackSideRule`); `border` shorthand and longhands are read; CSS
  `padding` honoured per side (`lset` `\V 9`, `fixedheight`); `<hr>`
  is a 2px gray rule with 8px margins; table CSS padding goes inside
  the borders (`TablePadRow`, none with `border-collapse: collapse`);
  CSS `height` is a minimum and a blank row with a pixel height is a
  spacer (`RowSpacerHeight`); a `<div>` margin of 8px or more gives a
  blank line (`DivMarginsBlank`, 2026-11-30).
- **Links styled as buttons** become a small `lset` box
  (`RenderLinkButton`); width estimated at first, then measured by
  `lsetview` from `LineRedraw` for boxes flagged `shrinkwidth`.
  `border-radius` rounds cells, buttons, images (`RoundImageCorners`)
  and tables (`RoundTable`, `JoinTableRows`), antialiased by 4x4
  supersampling; corners paint after content. `lsetview__Update`
  uses logical bounds so a first draw is not clipped. A 1px white
  box around inline images on dark bands: `matte` drops its border
  for an image marked `image_SetNoBorder`.
- **Layout fixes.** 1-2px white seam between row views: `lset`
  `toporigin` (half the view's height, up to 8px). National Grid
  squished: an `AUTOHEIGHT` stacked pair with overflowing content fell
  back to 50/50; now it gets the whole pair (`lpair.c`);
  `LSETSCROLLVIEW_BAR_HEIGHT` was 20, not 24. Rows weighted by
  `CellDeclaredPixelWidth` when all proportional cells declare pixel
  widths; cell text views keep no 2px side margin (`htmllinkview`
  sets `EBX` 0); fixed cells include `cellpadding`; flattened wrapper
  cells keep side padding. Images sit on the baseline
  (`SettleViewLines`, a 1pt font on each line of views alone).
  A style-hidden cell (`display:none`) is not built (`NodeIsCell`).
  Percentage-width images become an `htmlimage` (`htmlimg.ch`).
  `<body>` background reaches the tables; top-level
  `<table width=N align=center>` centers; the family open where a
  cell sits is its outermost style.
- **Context review (2026-11-14, steps 1-3 done 2026-11-14/15).**
  Shortcut build paths each rebuilt the surrounding context by hand
  and lost borders, background or font. Now an inherited-context
  record (`SetNextRenderContext`/`InheritsIntoCell`; with no doctype
  only colour and family cross into a table; `<tr>` styles apply
  between table and cell; `<th>` bold and centered), one helper for
  both sole-table splices (`SpliceSoleTable`), and floated tables
  draw their own borders. Audit: design doc, "Context across the build
  paths".
- **Images.** Transparent PNGs blend onto the colour painted behind
  the image (`png_SetAlphaBackground`, default white). `jpeg.c` uses
  libjpeg-turbo, static, for progressive JPEGs (see the 2026-11-14
  entry above). `gif__Load` closes only a file it opened (the double
  `fclose` was a real double free for mislabeled JPEGs tried as GIF;
  `jpeg.c` had it too). The GIF decoder copied the global colormap a
  second time on reading a local one, so such GIFs drew in the wrong
  colours (original 1994 code). JPEG Exif orientation (tag 0x0112) is
  applied.
  `imgtest` refuses a class that is not an `image` subclass.
  `httpimg.c` percent-encodes URLs (`-g` keeps `[ ]`/`{ }`); and
  refuses loopback, private, link-local, CGNAT, multicast and
  reserved addresses (IPv4 and IPv6) after resolving, pins curl to the
  checked address, follows redirects itself, refuses `user:pass@`.
  Remaining security items: design doc, Images. 2026-11-30: size cap
  raised from 4MB to 16MB (`HTTPIMG_MAX_BYTES`), which was why
  Kohl's 6MB animated hero did not load.
- **RFC 2047 subjects.** `mimepart_DecodeHeader` (tested by
  `mimeparttest header`) for the displayed header lines; `bldcapt.c`
  decodes the subject before its 30-character cut; `prettyn.c`
  `FindPrettiestFromString` decodes the sender name. `imapsync
  -recaption -folders <list>` rebuilds stored captions containing
  `=?` or ending `@???`, or whose sender starts with `@` (local only,
  no login, journal suppressed).
- **Address lexer (original 1994 bugs).** `parsel.flex` (and
  `parsel.lex`) had no rule for CR, so a From header folded with CRLF
  gave `name@???`; CR is now whitespace. Affects every address parse of
  IMAP mail (`cui`, `imapsync`, `nns`, `eatmail`, `amsn.do`). A
  trailing comment in `addr (Name)` overran the flex buffer
  (`yytext` is a pointer there); `parsel.flex` declares `%array`, and
  `prettyn.c`'s `if (*RealFrom = '(')` is now `==`.
- **Forwarding explored and set aside** (2026-11-15, wdc's call). See
  the roadmap's HTML entry and `patches/forwarding-mime-wip.patch`.

### 2026-11-15 — HTML mail: quote indent, paging

`<blockquote>` carries `htmlatk-quote`, a quarter inch of relative left
margin (`style_LeftMargin`); the bar is `style_QuoteBar` (2026-11-30
entry below). A second double count in `MoveForward`, in the branch
for a tall line that is not the last, made `<space>` skip whole blocks
on every press after the first inside a tall table row; fixed with
`pixelsComingOffTop = units - i`, as in the last-line branch (1994
code).

### 2026-11-16: `txtvinfo.h` installed

`src/atk/text/Imakefile` now installs `txtvinfo.h` (textview's
line-layout result, `struct formattinginfo`) into `include/atk`,
alongside `txtstvec.h`, which it includes. `src/atk/adew/lsetv.c`
reads it to measure a shrink-to-fit box's content with
`textview_LineRedraw`. A tree built before this needs `make Makefile`
and `make install` in `src/atk/text`, or a full `make World`, for adew
to compile.

### 2026-11-15: `htmlimg.do` and `htmlimgv.do`

`src/atkams/messages/lib` builds two new dynamic classes: `htmlimage`
(`htmlimg.ch`), an `image` carrying a percentage width, and its view
`htmlimgview` (`htmlimgv.ch`), which scales it to the width layout
gives it. `htmlatk.c` creates them by name with `class_NewObject`, so
they are found through the `dlib/atk` index, not linked in. A tree
built before this needs `make Makefile` and `make install` in
`src/atkams/messages/lib`, or a full `make World`.

### 2026-11-16: `gif_SetAlphaBackground`

`gif.ch` gains a classprocedure, `SetAlphaBackground(long rgb)`,
mirroring `png`'s: a GIF's transparent color is drawn in that color
(default white). `htmlatk.c` calls it, so `gif.ih` must be
reinstalled before `src/atkams/messages/lib` builds: `make install`
in `src/atk/basics/common`, or a full `make World`.

### 2026-11-30: `style_QuoteBar`

`style.ch` gains a style flag, `style_QuoteBar` (bit 17), with the
usual `AddQuoteBar`/`RemoveQuoteBar`/... macros; `style.c` reads and
writes it as `QuoteBar` (datastreams and templates), and `lookz`
lists it as "Quote Bar". `drawtxtv.c` draws a bar beside each line
carrying it, one per enclosing style that adds it, at the left margin
in effect where that style begins (recomputed at draw time through
`text_ApplyEnvironment`; `text_statevector` is unchanged). No method
or struct changes, so existing objects stay compatible, but
`style.ih` must be reinstalled before `src/atkams/messages/lib`
builds (`htmlatk.c` sets the flag): `make install` in
`src/atk/support`, then rebuild `src/atk/text` and relink `runapp`,
or a full `make World`.

### 2026-11-30: `crlffilter.h` returns a seekable stream

`src/atk/support/crlffilter.h` (trunk, 2026-08-17) normalized CRLF
through a `funopen()` stream with no seek function, which made
`image__Read`'s `fseek` back over its data fail: every `.ez` with an
image inset failed to load. `crlffilter_fopen` now returns the file
itself when it holds no CRLF, else an anonymous `tmpfile()` with the
normalized text; both are ordinary seekable, descriptor-backed
streams. Rebuild `src/atk/support` and relink `runapp`.

### 2026-11-30 — HTML mail: closing out the open list

Checked against Thunderbird by wdc: the National Grid header cosmetics
and bookrack's remaining differences (title size, `border-bottom`
rules, floated-image wrap) were fixed by the layout work above.
`html-render-tests` cases 1-4 and 9 lock in coloured cells, spacer
rows, `<div>` margins and quote bars. Closed at wdc's call: the
Economist quote mark (32x24 from `width="32"`; Thunderbird follows
inline style, 28x20); the last 4px of LinkedIn's logo offset (36px
against Thunderbird's 32); the stylesheet not being parsed beyond the
rules above. `htmlview` stays a separate HTML editor (the mail
renderer is one-way and display-only).

### 2026-12-01 — `html` merged into `trunk`, branch closed

The HTML-mail-rendering project, developed on the `html` branch since
2026-08-13, is merged into `trunk` in `925ac8161d`, after `trunk`'s one
newer check-in (the CRLF filter, `c3d1216d8c`) was merged into `html`
first (`336aa11760`) and tested there. Coming with it, besides the
renderer itself (`htmlpart.c`, `htmltext.c`, `htmlatk.c`, `httpimg.c`,
`htmlprv`):

- the image work: PNG import (`png.c`), GIF transparency and local
  colormaps, JPEG through Homebrew's libjpeg-turbo (a new build
  prerequisite, in `quickstart.md`), Exif orientation;
- core ATK changes: `style_QuoteBar`, `lset`/`lsetview` work (rounded
  corners, seam and border opt-outs, natural-width probing), `txtvinfo.h`
  installed, the Xlib display-lock deadlock fix in `xim.c`;
- the fix to the CRLF filter itself (it broke every image inset; see
  the 2026-11-30 entry above);
- the test suites `html-parse-tests`, `html-totext-tests`,
  `html-render-tests` and the synthetic fixtures in
  `revival/tests/html-synth/`.

The merged tree built clean from `make Clean; make World` in trunk and
passed the offline suites and a GUI regression pass. Only the
per-checkout build paths differ between the two trees:
`src/config/site.h`'s `DEFAULT_ANDREWDIR_ENV` and the generated
`BASEDIR` in `src/overhead/class/machdep`'s Makefiles. The `html`
branch is closed; `trunk` is again the one canonical tree.

### 2026-12-01 — `<space>` at the end of an HTML message

Space showed more, or went to the next message, only if the last page
had scrolled past the end; a page landing exactly at the bottom took
one more blank press. `textview_Visible(len)` fails on an HTML body
(it ends in a newline whose line is laid out only if there is room;
and a body that is one tall table stops with its bottom below the
border margin). `captions_ShowMore` now measures how far the line
holding the last non-newline character extends below the window
(`BodyPixelsBelow`): 0 goes on, less scrolls exactly that far, more
pages as before. Messages only; `ez` keeps ATK's paging.

### 2026-12-03 — `hlptext` installed

`src/atk/srctext/Imakefile` built `hlptext.do` but omitted it from
`DOBJS`, so it was never installed or indexed (true of the original
6.3 and 6.3.1 releases as well). Found when `ezprint -t` segfaulted
on `hlptext.help`, `rawtext.help` and `srctext.help` on the
`postscript` branch: `ezprint` reads the class name from the file's
`\begindata` header, and did not check `class_NewObject`'s result. The
Imakefile fix is on trunk and the `postscript` branch; the `ezprint`
fallback to `text` is on the `postscript` branch, where `ezprint` is
first built. See `revival.md`, "Old bugs never found till now".

### 2026-12-03 — `getaddr()` and `ErrorsToConsole`

`overhead/util/lib/getaddr.c` walked `SIOCGIFCONF`'s buffer with a
fixed `struct ifreq` stride. On macOS the records are variable-length,
so it returned bytes from the middle of a record: 16.2.0.0. `xim.c`
used it to aim `ez`'s stderr at a UDP console server whenever
`DISPLAY` had no host part (`:0`), so error messages went to that
address; `genid.c`, `dropoff.c`, `btw.c`, `locname.c`, `image.c` and
`cuilib.c` also got the bad value. `getaddr()` is rewritten with
`getifaddrs()` (first IPv4 interface that is up and not loopback), and
`ErrorsToConsole` now defaults to off (`xim.c`, `xprefs.pr`,
`prefs.help`). See `revival.md`, "Old bugs never found till now".


### 2026-12-03 — PDF printing phases 0-2 (`postscript` branch): job control, `printdev`, the view API

The plan is `pdf-printing-design.md`; each phase ran as a gated session
with a report in `claude-history/print-phase<n>-REPORT.md`.
- Phase 0, groundwork (`927897a3e1`, `0b7ce68656`): `print.c`'s job
  control was fixed: a bare `0` `execlp` sentinel, a `wait()` loop that
  reaped every child of the process, user command strings used as
  `sprintf` formats into fixed buffers, and guessable `/tmp` names opened
  after a `stat()` race (now `mkstemps`, with cleanup).
  `ezprint` built on darwin for the first time (`MK_EZPRINT`), and
  `hlptext.do` was installed (missing from `DOBJS` since 6.3).
- Phase 1 (`83828e58f5`): new `atk/printdev/`, with `printfont` (AFM
  metrics, the Adobe Core 14 set shipped unmodified), the abstract
  `printdev`, and `pdfdev` and `psdev`. `printdevtest` draws every
  primitive, and Ghostscript accepts both outputs.
- Phase 2 (`8fa8ef37cc`, `eb6692d785`): eight print methods were added
  at the end of `view.ch`, so no existing dispatch slot moved. Defaults
  are in `view.c`. matte and scroll delegate. The print job has paper
  size, landscape, scale, the `PrintMethod` preference and a
  zero-pages check. File > Print and Preview report the real result.
  rasterview is the first inset that prints.

### 2026-12-03 to 2026-12-04 — PDF printing phase 3: text

- `txtvps.c` (`20a78e5bbf`, `f153a74a07`, `6b45018b94`) is 8.0's
  3,800-line `txtvps.C` ported to C on `printdev`. It covers
  paragraphs, styles and colour, pagination, `bp` breaks, footnotes
  and endnotes, headers and footers, embedded insets through
  `PrintDevRect` with tall insets sliced over pages, and contents and
  index.
- Inset views can be created with no X display, so printing runs
  headless (`printtexttest`) and shares the screen's view cache.
- `bp` writes its 8.0 page-number body only when a page number is set,
  so re-saved documents do not change. `headrtv` honours
  `SOURCE_DATE_EPOCH`, so test output is reproducible. Formatnote
  (PassThru) text is hidden, as troff does.
- A full line could come out unjustified: the line breaker asked whether
  the next word was an inset before reading it, testing whatever `malloc`
  had left in the buffer. The code came from 8.0. `MallocScribble` made
  it repeatable.

### 2026-12-07 to 2026-12-12 — PDF printing phase 4: insets

- One session per inset or family, each with its own fixture and
  report (`claude-history/print-phase4-*-REPORT.md`):
  - eq, image, table, fig and zip on 12-07;
  - calc and the aptv family (tree, org, chart) on 12-07 and 12-08;
  - note, clock, timeoday and writestamp, pushbutton and link on 12-08
    and 12-09;
  - fad on 12-10;
  - the lset, cel and page containers, then layout, box and filler,
    sbutton and compress, stroffet and psview, on 12-11;
  - the value family on 12-12.
- The value family prints through `printgraphic`, a print drawable that
  runs each view's own screen drawing code, so those views needed no
  separate print routine. Font metrics come without an X connection.
- `noprint` (`056164b698`) is a test inset that never prints, so the
  placeholder path is always tested. It took over that role from fad,
  which had taken it from calc, as each gained print support.
- Golden PDFs, with `--compare` and `--bless` in `run-printtexttest`
  (`1458d12e41`), from 12-08. There were 155 at the merge.
- Inline insets lay out as the screen does (`5213da0e58`). The
  per-inset print choices are `pdf-printing-design.md` section 7.5.
- The bugs found along the way in existing inset code were fixed on
  trunk as well (the 2026-12-08 to 2026-12-11 entries). They included
  overflows in calc, timeoday and fad, and errors in tree and chart.

### 2026-12-07 — zip symbols crashed `ez`

`contrib/zip/lib/ziposym.c` declared `Draw_Symbol` untyped (`static int
Draw_Symbol();`). It takes 11 arguments, so the last three go on the
stack, and arm64 packs unprototyped stack arguments by their natural
size: a caller passing `1, 1, false` as `int`s and a callee reading
`long x_factor, y_factor` disagreed about where `print` was. On screen
`print` read as true, the print branch ran, and `Print` was NULL: any
zip drawing with a symbol segfaulted `ez` when it was displayed.
`Draw_Symbol` now has a full ANSI prototype and definition. Variant #2
(stack spill) in plain C rather than through class dispatch. Found by
the PDF printing work's zip coverage fixture; see `revival.md`, "Word
size issues".

### 2026-12-07 — K&R prototype pass (the strict-prototypes census's KR_ONLY remainder)

The August 2026 retype pass left untyped `static T f();` forward
declarations alone when the real definition was itself K&R (its KR_ONLY
category). `ziposym.c`'s `Draw_Symbol` was one, and crashed `ez`
(entry above). A pass in three batches (`claude-history/kr-prototype-*`)
converted every such definition in a built directory to ANSI and gave it
a matching prototype: about 400 functions in about 135 files across 45
directories, each directory rebuilt with no new diagnostics; code
compiled out on Darwin (AFS, white pages) left untouched. One real bug
found: `atk/basics/common/init.c`'s `ErrorMsg(char *, int, int, int,
int)` received pointers for `%s`, truncated to 32 bits; now variadic
with `vsnprintf`. Generated `prsdate.c`, `eqparse.c`, `elil.c` and
`parsel.c` were regenerated from their `.gra`/`.flex` sources, which
carry the prototypes. (A first attempt, one script over 196 files
without per-directory builds, broke the build and was reverted.)

### 2026-12-07 — `lset` crash on the Layout tour page

`atk/adew/lsetv.c`: `lsetview__WantNewSize` set "update view" mode on
splits and empty cells, which have no child view, and `Update` then
called `view_InsertView` through NULL; `ez` crashed opening
`src/atk/launchapp/text/Layout` (13 empty cells, 48 splits).
`WantNewSize` now returns at once for a split or a cell with no child;
`Update` also guards a NULL child. See `revival.md`, "Old bugs never
found till now".

### 2026-12-08 — `calc` buffer overflow and overlapping `sprintf`

`contrib/calc/calcv.c`: the view keeps its operand in a 25-byte
`operand_1` and its display text in a 50-byte `expression`. A stored or
computed value above about 1e17, formatted with `%f`, overflowed
`operand_1` (in `SetDataObject`, `ObservedChanged` and after an
operation in `Operator`); all three now use a bounded `snprintf`. And
`Operator()` appended the operator with `sprintf(Expression, "%s %s ",
Expression, ...)`, reading its own destination; it now appends at
`strlen(Expression)`. Found by the PDF printing work's calc fixtures on
the `postscript` branch.

### 2026-12-08 — Bugs found by the PDF printing work, ported to trunk

Fixed on the `postscript` branch while making insets print, and ported
here (see `claude-history/print-bugs-port-REPORT.md`):
- `atk/apt/tree/treev.c`: `treev__SetTreeAttribute` and
  `treev__TreeAttribute` handle `treev_nodewidth` and `treev_nodeheight`.
- `atk/chart/chartobj.c`: `Print_Left_Scale` guards a zero `ScaleTick`,
  initialises `value`, and prints the last tick; `Draw_Left_Scale`
  initialises `value`.
- `atk/chart/chartpie.c`: `Show_Pie_Chart` initialises `height`, orders
  the `start_degree` arithmetic, guards a zero sum; `Compute_Pie_Points`
  guards a zero sum.
- `atk/ezprint/ezprinta.c`: `break` after `-F`; `snprintf` for `-n`;
  `int ezprintapp__Run`. (The NULL check on an unloadable class is
  described in the 2026-12-03 `hlptext` entry.)
- `atk/support/print.c`: `print__ProcessView` passes `(char *) NULL` to
  `execlp` and calls `_exit(127)`; `print__LookUpColor` searches the
  usual `rgb.txt` locations.
- `atk/createinset/null/`: `%ld` for `long` coordinates, prototypes,
  `ComputeArea` guards a NULL interaction manager.

Not ported: the `chartdot`/`chartlin` negative-value offsets (the
branch's fix depends on its headless chart layout; trunk's troff print
path lacks it) and the branch's wider `print.c` hardening, which is
interleaved with the PDF job code and is being redone for trunk
separately.

### 2026-12-08 — `eq` troff conversion, and `print.c` hardening

- `atk/eq/eqparse.gra`: `e_scr` accepts two superscripts on one item
  (`e_thing Y_SUP e_group Y_SUP e_group`; "above" and "sup" both lex as
  `Y_SUP`), so `y above {-} sup {2}` converts; `eqparse_ErrorGuts`'s
  hot-spot search stops at the end of the formula (it walked off the
  array on any syntax error); `eq__Parse` had `if (!parser_Parse(...));`
  with a stray semicolon and printed the unset result after a failed
  parse; it now prints only on success. Found printing
  `revival/testing.ez` through troff. The grammar's two shift/reduce
  conflicts predate the change.
- `atk/support/print.c`: the job-control fixes from the `postscript`
  branch's phase 0, without the PDF job code: `SanitizeName`,
  `AppendStr`/`InsertStr`/`ExpandFormat` and a bounded `shove` replace
  the `sprintf`-into-fixed-buffer code (user commands are no longer
  formats); temporary files from `mkstemps` (mode 0600); `RunShell`'s
  double fork replaces the `wait(0)` loop; a forked job always removes
  its temporary file; `print_PREVIEWPOSTSCRIPT` removes its file;
  `SetPrinterType` uses bounded copies and line parsing and no longer
  leaks. See `claude-history/print-c-hardening-REPORT.md`.

### 2026-12-08 — note insets with a non-text child or no child

- `contrib/mit/annot/note.c`: `note__SetChild` calls `text_SetReadOnly`
  only when the child is text (a table child crashed on reading).
- `contrib/mit/annot/iconview.c`: `iconview__FullUpdate`'s
  `view_MoveNoRedraw`/`view_Remove` case checks for a NULL child (a note
  with no child crashed on its first redraw).

### 2026-12-08 — string widths under Xft; timeoday formatter

- `atk/basics/x/xfontd.c`: `xfontdesc__StringSize` and
  `xfontdesc__TextSize` sum `xfontdesc_WidthTable` advances (the widths
  `xgraphic_DrawChars` draws with) when the font has an Xft face; core
  `XTextWidth` otherwise. `xfontdesc__CharSummary`'s `xSpacing` likewise.
- `atk/basics/x/xgraphic.c`: `xgraphic_DrawChars`'s `graphic_ATRIGHT` /
  `graphic_BETWEENLEFTANDRIGHT` offset sums the same widths (plus
  `spaceShim` on spaces), core `XTextWidth` without Xft. Fixes text
  clipped at its right end in every inset that sized itself with
  `StringSize` (timeoday, writestamp, table cells, ...). Revises the
  2026-08 scope note (`porting-assessment.md`). Static in `runapp`:
  `make install` in `atk/basics/lib`, then relink.
- `contrib/time/timeoday.c`: `tod` sized `(strlen(format)+1) *
  maxdigraphlen + 16` (the old `strlen/2` bound overflowed on `%r`);
  a lone trailing `%` stops both format loops instead of reading past
  the NUL. Found by the `postscript` branch's timeoday print work.

### 2026-12-08 — pushbutton screen bugs; Xft self-copy

- `atk/hyplink/pshbttnv.c`: `ButtonStyle()` maps any style outside the
  six known ones to `pushbutton_PLAIN`; used in `FullUpdate`,
  `HighlightButton`, `UnhighlightButton`, `DesiredSize` (which gave
  height 0 for an unknown style) and `GetOrigin`. `CacheSettings` passes
  white (65535) as the fallback RGB for a named background, so an
  unparseable name gives black on white instead of black on black.
- `atk/basics/x/xgraphic.c`: the compositor "kick" `XCopyArea` after
  Xft text in `xgraphic_DrawChars` saves the GC's function, plane mask
  and graphics-exposures, forces `GXcopy`/`AllPlanes`/no exposures,
  copies, and restores them (it copied with whatever function the
  transfer mode had set; cured a white patch behind Motif button
  labels). Static in `runapp`: `make install` in `atk/basics/lib`, then
  relink.

### 2026-12-09 — fad array bounds

- `atk/fad/fad.c`: `fad__iconnum` stops adding icon fonts at the
  15-entry `inmp[]`/`fontpt[]` limit or when `iconnamebuf[512]` would
  overflow (reuses the last font); `fad__newpoint` stops adding to
  `iconpoints[200]` when full. Found by the `postscript` branch's fad
  print work; no datastream in the tree reaches either limit.

### 2026-12-11 — arbiterview unnamed cels, layout empty components

- `atk/adew/arbiterv.c`: `arbiterview__registername` and both
  name-lookup loops skip a cel whose refname is NULL (an unnamed cel,
  such as a filler, is still listed); two in one document segfaulted.
- `atk/layout/layout.c`: `readASCII` accepts `>` straight after a
  component's four coordinates, the form `layout__Write` writes for a
  component with no object; it returned BADFORMAT. Both found by the
  `postscript` branch's layout/box/filler print fixtures.

### 2026-12-11 — Xft text clipped to the real clip region

- `atk/basics/x/xgraphic.c`: `xgraphic_GetClipBoundingRect` becomes
  `xgraphic_GetClipXRegion`, which returns the GC's effective clip
  (visual region, client clip, update region) as an X `Region`, not its
  bounding box. Each Xft glyph is clipped to its advance cell
  intersected with that region (`xgraphic_SetXftCellClip`), and erasing
  and the no-width-table fallback are clipped the same way. Text behind
  an overlapping layout component no longer draws through the one in
  front. Captures of calc, lset and justified-text fixtures were
  pixel-identical before and after, apart from a scrollbar mark. Static
  in `runapp`: `make install` in `atk/basics/lib`, then relink.

### 2026-12-11 — sbutton one-letter labels, plain style, short rows, colours

- `atk/supportviews/sbuttonv.c`: `DesiredSize` and `GetOrigin` fetch
  the font summary for a one-letter label too (it was read
  uninitialised by every style), `GetOrigin` sets `*originY` on every
  path and tolerates an sbutton with no buttons (NULL prefs); the
  short last row's leftover pixels are the row width modulo its button
  count (was the whole box width modulo the button width); `InitFGBG`
  passes white as the fallback for a background colour name the window
  system cannot parse (was black), as `pshbttnv.c` does.
- `atk/supportviews/sbutton.c`: `WritePrefs` writes the style when it
  is 0 (`sbutton_PLAIN`); only -1 means unset. Found by the
  `postscript` branch's sbutton print fixtures. Static in `runapp`:
  `make install` in `atk/supportviews`, then relink.

### 2026-12-11 — ps inset title reader holds fgetc() in an int

- `contrib/mit/annot/ps.c`: `check_for_title` kept `fgetc()`'s result
  in a `char`; on this signed-char platform a 0xFF byte in a title read
  as EOF and ended the read as premature (on an unsigned-char platform,
  EOF would never match and the loop would not end). Now `int`. Found
  by the `postscript` branch's psview print work.

### 2026-12-11 — PDF and PostScript printing merged from `postscript`

- Merge `c69a306418`: phases 0-4 of `pdf-printing-design.md`. New
  `atk/printdev/` (`printdev`, `pdfdev`, `psdev`, `printfont`,
  `printgraphic`, `pdfimp`; AFM metrics), the `view` print protocol
  (`GetDevPrintInterface`, `DesiredPrintSize`, `PrintDevRect`,
  `PrintDevDoc`) in `view.ch` and overrides across the inset classes,
  `txtvps.c` (8.0's text layout, ported to C), `print.c` PDF/PS jobs
  and Preview, `MK_EZPRINT` on darwin. The troff path is kept, frozen.
  Each phase's bugs and decisions are in `claude-history/print-*-REPORT.md`.
- Checked with a clean `make Clean; make World` on trunk and the print
  suite (155 goldens, all matching).

### 2026-12-11 — createinset built; null inset installed

- `config/darwin/system.h`: `MK_CREATEINSET`; `atk/createinset/Imakefile`:
  `SUBDIRS = cmd null`, so the build installs the `null` example inset
  (`null.do`, `nullv.do`, `nulla.do`) that the PDF print tests use.
- `atk/createinset/cmd/createinset.c`: ANSI prototypes and return
  types, `<sys/stat.h>` for `mkdir`, `getcwd` for `getwd`; user name
  copied with `strdup` (was `malloc(strlen)`, one byte short); inset
  name written with `fputs` (was the `fprintf` format); `%ld` for the
  uid; `tm_year + 1900` in the log line; `MAXPATHLEN` path buffers with
  `snprintf` (were 50 and 100 bytes). Tested by creating an inset.

### 2026-12-12 — gethome() kept a cut, unterminated HOME

- `overhead/util/lib/gethome.c`: the cached `$HOME` was `char home[100]`
  filled by `strncpy` with no terminator; a HOME of 100+ characters
  came back truncated and unterminated on every call after the first,
  and preferences read through it were lost (a print test job reached
  `lpr`). Now `MAXPATHLEN + 1`, copied only when it fits; otherwise
  read from the environment each call. Tested with a 151-character
  HOME. Found by the `postscript` branch's phase 5 (mail printing).

### 2026-12-13 to 2026-12-14 — PDF printing phase 5: mail (`postscript` branch)

- Sessions A to J (`claude-history/print-phase5-*-REPORT.md`), with
  their decisions in `pdf-printing-design.md` section 8:
  - `ezprint` prints PDF;
  - Print All is one job;
  - messages Preview and sendmessage's formatted Preview;
  - key headers only, by default;
  - HTML mail's rounded corners, borders, wide and shrink-to-fit tables
    print as on screen (`printdev_Clip`).
- 2026-12-13 (wdc): troff stays for good, so phase 6 is out of scope.
  The remaining small differences are accepted (design doc decisions 1
  and 7).
- 2026-12-14 (`eb5fd8078c`): a wide lset with a minimum width wraps in
  print.

### 2026-12-13 — Mail printing merged from `postscript` (phase 5)

- Merge `2e2e65dc14`. `ezprint` prints and previews PDF (follows
  `PrintMethod`) and prints all its files as one job; `msprint.c` sorts
  its queue and has a separate preview queue (`AMS_PRINT_PREVIEW`,
  `AMS_PRINT_HOLD`, `AMS_PRINT_ALLHEADERS` in `ams.h`); `messages`
  gains Preview, Preview All and Show All Headers; sendmessage Preview
  gains "Show as it will look"; text822 names its temp files without
  starting the message server and shows/prints key headers only by
  default (`ams.HideMinorHeaders`, `ams.PrintMinorHeaders`,
  `ams.UseFootnote`, on the options screen). HTML mail print: lset
  rounded corners and borders (`printdev_Clip`), `lsetscrollview`,
  shrink-to-fit cells, print origin. Text layout: no blank line after a
  full-width inset; an inset taller than a page starts where it is.
  Decisions and reports: `pdf-printing-design.md` section 8 and
  `claude-history/print-phase5-*`.
- Checked with a clean `make Clean; make World` on trunk, the print
  suite (192 goldens, all matching) and `run-ezprinttest`.

### 2026-12-17 — `play` built (`atk/music`, `MK_MUSIC`), silent

- Step 1 of `play-sound-design.md`. `config/darwin/system.h`:
  `MK_MUSIC`. `atk/music/Imakefile`: `-pe` in `CLASSFLAGS`; the class
  test program links `libutil`, `liberrors` and the window library.
- `play.c`: ANSI heads (`ansify`); `closeSpeaker` given a return type;
  file-local helpers and tables made `static` (`pcontrol.c` defines its
  own global `setbl`); `(procedure)` casts on the proctable entries;
  the `play-tone` help said 1/128 s, the code uses milliseconds;
  `InitializeClass` returns TRUE on every platform (was FALSE except on
  the RT and RS/6000), so the class loads and stays silent.
- `playtest.c`: `fscanf` read `%d` into `long` (now `%ld`); the
  `-E/-J/-M/-P` options wrote into a string literal (now a buffer); a
  `FILE *` printed with `%d`; `class_Init(".")` found no classes, so
  `text_New` crashed (now `AndrewDir("/dlib/atk")`, prototyped); a NULL
  file name passed to `%s` when run without an argument.
- Checked with a clean local build, twice, and the test program in its
  three modes (built-in tune, note file, `-t` tone file).

### 2026-12-17 — `play` makes sound again (CoreAudio)

- Step 2 of `play-sound-design.md`. `play.c` renders notes into a
  44.1 kHz buffer and hands each `Notes`/`Tone`/`Chord` call to a
  backend in one piece, so the caller never waits. The RT `/dev/speaker`
  and RS/6000 HFT code is gone.
- Voices: `piano` (default, two-oscillator FM after the DX7 electric
  piano) and `organ` (sine plus 2nd-4th harmonics). Volume is 3 dB a
  step; global volume defaults to 9, note volume to 6. GW-BASIC
  articulation codes `MN`/`ML`/`MS` now work (6.3.1 skipped them, and
  skipped past the string's end on a final `M`). `C-` in octave 0 no
  longer becomes a rest.
- `play.ch`: new `Voice`, `Chord`, `Stop`, `Wait`; proctable gains
  `play-voice` and `play-stop`.
- New backend seam `playback.h`, with `playback_ca.c` (AudioQueue) on
  darwin and `playback_none.c` (silent) elsewhere; `play.do` links
  `-framework AudioToolbox` (checked with `otool -L`).
- `playtest`: `-p`/`-o` voice, `-c` chords, and waits for the sound.
- Checked by rendering to files through a test backend (pitch, length,
  level, no clipping, ends at zero), by driving the CoreAudio backend
  with silence (queueing, restart after idle, Stop, Wait), and by ear.
  The first sound after the audio hardware has been idle can start up
  to about 0.7 s late while the device wakes.

### 2026-12-17 — controllers built (`MK_CONTROLLERS`)

- Step 3 of `play-sound-design.md`. `config/darwin/system.h`:
  `MK_CONTROLLERS`; `atk/controllers/Imakefile`: `-pe` in `CLASSFLAGS`.
  `helpcon`, `calccon` and `pcontrol` build and load.
- All three: ANSI heads (`ansify`, plus the two root-class
  `InitializeObject`s by hand); empty forward declarations replaced by
  full prototypes; missing return types; `(procedure)` casts on value
  callbacks, click observers and proctable entries.
- `helpcon.c`: `GetHelpOn` passed an `int` to `filetype_Lookup`, which
  stores a `long` (8 bytes into a 4-byte local, on every help lookup);
  `strcmp` on a NULL object name for a file with no datastream header;
  `%d` for `long` positions; a K&R `alphasort` declaration hid the
  system prototype.
- `pcontrol.c`: `%d` for `long` volume and note length in score lines;
  `InitializeClass` returned FALSE except on the RT, so the piano
  document could not load its controller. It now loads; its RT speaker
  code stays until step 4.
- Checked with a clean local build, twice, and by loading each class.

### 2026-12-17 — the piano plays again (`pcontrol` through `play`)

- Step 4 of `play-sound-design.md`. `pcontrol.c`: the RT `/dev/speaker`
  code and its own frequency table are gone. A key press sounds every
  key down as one chord through `play_Strike`, ringing over earlier
  notes; Replay hands the whole score to `play_Sequence`. Score lines
  keep the 1988 RT units, so saved songs still replay.
- `pcontrol.c` bugs: `openspk()` also gated recording, so on any
  machine without `/dev/speaker` a key press recorded nothing; Replay
  copied score lines into a 256-byte buffer with no bound and skipped
  a final line with no newline; missing controls (`speed`, `volume`,
  `mode`) were dereferenced as NULL values.
- `play`: new `Strike`, `Sequence` and `NoteFreq`; backend seam gains
  `playback_Overlay`, a pool of eight AudioQueues on CoreAudio.
- `atk/Imakefile`: `music` builds before `controllers`, since
  `pcontrol.c` includes `play.ih`.
- Checked by rendering the piano document's saved score and a chord
  through a file backend (frame counts, pitches, tuning), by driving
  the overlay pool with silence (overlap, cut-off, 10–25 ms per key
  press, Stop), with clean builds of both directories twice, and by
  ear in the piano document.

### 2026-12-17 — piano message in `amsdemo` crashed `messages`

- `atk/adew/arbiterv.c`: `GetNamedObject` walked its data object's
  child chain as an arbiter's even when the data object is a plain
  `cel`. The AMS demo's piano message (`ams/demo/d7`) stores its
  arbiter as `\begindata{cel,...}`, and `lset` makes child objects
  from the `\begindata` name, so clicking Go read past the `cel` and
  crashed (EXC_BAD_ACCESS at 0x58, found with lldb). The walk now runs
  only when the data object is an `arbiter`. `SetIgnoreUpdates` no
  longer dereferences a NULL arbiterview when none is found.
- Checked in `messages` (Go, Replay and keys in the demo message) and in
  `ez` with `piano.txt`.

### 2026-12-17 — `play-tests` suite; sound project complete

- Step 5 of `play-sound-design.md`. New `revival/tests/play-tests` (40
  cases, no sound): lengths, pitch, level, tuning tables, a piano score
  through `Sequence`, `Strike`, and the CoreAudio backend driven with
  silence. New test helpers in `src/atk/music`, not built by the
  Imakefile: `playback_file.c` (samples to files) and `playbacktest.c`
  (backend timing harness). `playtest` gains `-n` (codes on the command
  line), `-s` (a `pcontrol` score), `-k` (struck chords) and `-f` (the
  tuning table).

### 2026-12-17 — `ansify` improvements for activating new subtrees

- `revival/tools/ansify`: `--gate report` keeps a conversion and lists
  the compile errors it adds over the original (for a directory being
  activated, whose original does not compile under the strict flags
  either); a broken Makefile now fails loudly rather than reading as a
  clean compile. Helpers with no return type get one (`void` for a
  static helper whose returns carry no value, else `int`), including
  zero-parameter `f()` definitions; empty forward declarations become
  the definition's prototype; `InitializeObject`/`FinalizeObject`/
  `InitializeClass` take their prototype from the generated `.eh`
  (porting-assessment §20: fixes the root-class skip and the DRIFT
  false positive). Each target directory's `.eh`/`.ih` are generated
  first; a missing `-pe` or stale DB entry is reported.
- Checked by re-converting this session's pre-conversion `controllers`
  and `music` sources from fossil and diffing against the hand
  conversions: the only differences left are the casts, `%ld` formats
  and behaviour changes a person made. Strict-gate spot checks on
  `bush.c`, `eqparse.c` and `ezscan.c` copies compile. A tree-wide
  `--dry-run` census: DRIFT 20 → 1.

### 2026-12-17 — Ness grammar investigated; `ansify` messages for unbuilt directories

- Gate 1 of `ness-grammar-prompt.md`, run by a delegated Sonnet
  instance from the playbook alone (`claude-history/ness-grammar-REPORT.md`).
  Ness's blocker is not its grammar: system bison 2.3 accepts
  `ness.gra` (`parse.gra` needs two duplicate `%type` names removed).
  What is missing is the Andrew fork's `-n` output, tables in `.tab.c`
  and actions in a separate `.act`, which Ness's parse engine includes.
  Roadmap, activation playbook and porting-assessment §7b corrected
  (`bdffont`'s missing `bdfparse.act` was that same `-n` output).
- `revival/tools/ansify`: a target directory with no Makefile is now
  reported as not built yet, naming the switch that gates it (found by
  walking up the Imakefiles) and pointing at the activation playbook,
  instead of being skipped in silence; a K&R declaration it cannot
  parse is quoted in the skip message; the summary counts skipped
  definitions and unbuilt directories; a pointer star glued to the type
  (`struct varnode* v`) now parses. Tree-wide census and the
  `controllers` regression unchanged apart from those messages.
- `sonnet-playbook.md`: debug sessions skip the project-checkout steps;
  investigations write no `session.diff`; scratch-directory work may
  chain commands; report item 6 is for rollout batches only.

### 2026-12-17 — `bison-split`; parse engine fixed (Ness Gate 2)

- New `overhead/mkparser/bison-split` (installed to `build/bin`): runs
  system bison and splits its output the way the Andrew fork's `-n`
  did, tables in `X.tab.c` (narrowed tables widened, no `YYSTYPE`) and
  action bodies in `X.act`; `-d` writes a header, `-i` numbers tokens
  by internal symbol number (the fork's `-r`, which `ness/type` needs).
- `atk/syntax/tlex/readtabc.c`: `gentlex` reads bison 2.3 output.
  `atk/syntax/parse/parse.c`, `parsedesc.h`, `parse.ch`: the three
  engine fixes `cparser.c` got on 2026-07-11 (porting-assessment §15).
- Imakefiles of `syntax/parse`, `syntax/tlex`, `ness/objects`,
  `ness/type` use `bison-split` (`ness` not built yet); `parse.gra`'s
  two duplicate `%type` names removed; `testparse` builds (it never
  had) and runs. Done by a delegated instance:
  `claude-history/ness-grammar-gate2-REPORT.md`.

### 2026-12-17 — Ness built (`MK_NESS`), Gate 3

- `config/darwin/system.h`: `MK_NESS`. `ness/objects` and `ness/type`
  ANSI-converted with `ansify --gate report`, then the compiler's
  fallout fixed (delegated: `claude-history/ness-grammar-gate3-REPORT.md`).
- Bugs: the call opcode stored the callnode's address in 32 bits (every
  Ness call would crash); `ness_access` `unsigned long` compared with -1
  (no script could compile); comment-only prototypes in `.hn`/`.h`
  headers (a run-time error crashed); a pointer printed with `%d` (menu
  and key events never matched); `rexf.c` called `RunError` with an
  argument missing; wrong `self` types in two `FinalizeObject`s;
  `nessv.c` used `ness` members through base-class parameters; the
  `err.c` signal handler's type; an unparenthesized macro argument; a
  dozen `%d`-with-`long` formats. `type__GetDeclaration` lost an unused
  parameter `type.ch` never declared (the one DRIFT).
- `call.c`: real (double) arguments were rejected ("unknown arg type";
  the 32-bit two-word code was `#ifdef notdef`). They are now collected
  apart and passed through a prototype of eight longs then eight
  doubles, so they reach floating-point registers. Checked headless:
  `play_tone(440.0, 500)` from a script renders 25,578 frames at 440 Hz.
- `objects/Imakefile` links `libparse.a`, a new `libtlex.a` and
  `libsym.a` (it named a nonexistent `libsyntax.a`); `lexan.o` added to
  `libparse.a`. `nessfunc.doc`: `play_tone` units and `play_volume`
  levels corrected.
- Checked: `happybday.d`, `xmas.d` and `calc.d` (events) run in `ez`.
  `calc.d`'s warning text draws wrongly (roadmap Open issues).

### 2026-12-17 — `prefed` and `datacat` built (`MK_PREFS`)

- `config/darwin/system.h`: `MK_PREFS`, which builds `atk/prefed` and
  `atk/datacat`; `src/doc` now makes `lib/prefs.def` with `datacat`.
  Both directories gained `-pe` and were ANSI-converted with `ansify
  --gate report`, then the compiler's fallout fixed (delegated:
  `claude-history/prefed-activation-REPORT.md`).
- Fixes, none of which had ever compiled: `prefval` `CopyValue`'s
  `strcccct` and `SetChoices`'s nonexistent `struct prefvalue`;
  `prefs` `enum pref_SortType`; two `datacat` `fprintf` formats; pointer
  rocks passed as `long`. The `.ch` files of seven classes gave
  `InitializeObject`/`FinalizeObject` a neighbouring class's `self`
  type, copied in by the 2026-06-24 header edits; the `.c` bodies were
  always right.
- Checked: a headless driver read and wrote back a preferences file;
  wdc edited yes/no, slider and text values in `prefed` against a
  scratch copy and saved.

### 2026-12-18 — `toez` and `launch` built; Ness frame limit

- `config/darwin/system.h`: `MK_TOEZ` and a new `MK_LAUNCHAPP`
  (`atk/Imakefile`), so `launch` and the AtkTour build without
  `MK_BASIC_UTILS` and console. `toez` and `launchapp` gained `-pe` and
  were ANSI-converted with `ansify --gate report` (delegated:
  `claude-history/small-activations-REPORT.md`).
- Bugs: `launchapp` freed its button count (an integer) on destroy, and
  a failed `execvp` left the forked child running as a second launcher
  (`_exit(1)` added); `readscrb.c` passed a `long` line number through
  an unprototyped callback as `int`; `rofftext.c` `free()`d a string
  literal when a macro file was missing (three sites), which crashed
  `toez -m`.
- Ness: a function's frame offsets are one byte, and were counted in
  bytes. On LP64 a string variable is 48 bytes, so a function could
  hold only five ("More than 10 arguments and locals"), and the
  AtkTour Dict script would not compile. Offsets now count 8-byte units
  (`interp.h` `STACKREFUNIT`; `gen.c`, `interp.c`, `dump.c`), raising
  the limit to 2040 bytes. Checked headless with an 8-variable function
  and the `play` script; wdc ran the Dict chapter.

### 2026-12-19 — `2rtf` and `rtf2` built (`RTF_ENV`)

- `config/darwin/system.h`: `RTF_ENV`. `contrib/mit/2rtf` and `rtf2`
  ANSI-converted with `ansify --gate report` and fixed by hand
  (delegated: `claude-history/rtf-activation-REPORT.md`).
- Bugs: about 28 overlapping `strcpy`/`sprintf` copies (an immediate
  abort on `test.ez`); a struct pointer through an `int`
  (`RSIpSpacing`); 17 `%d` with `long`; `sscanf("%c")` into a `char`
  passed by value (`R2Index`); `tmp=="dn"`, so `\dn` never worked;
  variables defined in the headers; an unbounded instruction buffer;
  signed-byte EOF confusion in `input.c`; every parse loop spinning
  forever at EOF on truncated input.
- `2rtf` writes `\ansi\ansicpg1252` with `\'xx` escapes (was `\mac`
  with raw bytes) and drops unmatched braces. `rtf2` reads TextEdit RTF
  (font and colour tables, `\*` destinations, `\u`, `\'xx`), drops
  unknown commands, always writes `\template{default}` (without it ez
  drew every style plain), and reports each unknown command once.
- `ansify`: comments inside K&R declaration blocks are kept (moved
  above the header); the conversion had dropped about 590 comment
  lines here, restored from the original.
- New test: `revival/tests/rtf-tests` (58 checks, `textutil` as the
  independent RTF reader and writer).

### 2026-12-19 — `2rtf`/`rtf2`: named styles and ignorable notes

- `rtf2` applies RTF named paragraph styles (`\stylesheet`, `\sN`):
  Title → `majorheading`, heading 1 → `heading`, heading 2+ →
  `subheading`, other names → sanitized ez styles, defined; direct
  formatting that repeats the style is dropped. Size-only RTF keeps
  stacked `\bigger`.
- `2rtf` writes ez's headings as Word's Title/heading 1/heading 2 (with
  outline levels), its notes as ignorable destinations
  (`{\*\atktemplate}`, `{\*\atkstyle}`, `{\*\atkstylesheet}`)
  instead of `\v` text; `rtf2` reads both forms.
- `rtf2` round-trip text loss fixed (three bugs: `\par` before `\}`
  left a bare brace; the `\v STYLE` reader skipped past `{\b`; the
  stylesheet reader overran on whitespace before its brace). `FAQ.ez`
  71% → 98%, `table.doc` 7% → 94% (delegated:
  `claude-history/rtf-styles-REPORT.md`).
- Help pages `2rtf.help` and `rtf2.help` describe the new behaviour.
  `rtf-tests` 107 checks.

### 2026-12-19 — `con10`/`con12` fonts built without console

- `atk/Imakefile` always visits `console`; `console/Imakefile` lists
  only `fonts` unless `MK_CONSOLE` or `MK_BASIC_UTILS` is set. A clean
  build now installs the two icon fonts the `fad` inset uses (they had
  been installed by hand since 2026-08-12, and a `make Clean` lost
  them). Rebuilt from scratch, byte-identical; `xmkfontd` runs after
  `atk` and regenerates `fonts.dir`. wdc checked `ams/demo/d10`: the
  icon draws. Delegated: `claude-history/console-fonts-REPORT.md`.

### 2026-12-19 — `2rtf`/`rtf2`: small fixes

- File names bounded (`CopyName`, a clear error at 255 characters; an
  off-by-one NUL in `input.c`); the output backup uses `rename(2)`
  instead of `system("mv ...")`; `2rtf`'s path join gets its `/` and
  `trimroot` its name; the `.trans` comment loop stops at EOF.
- `rtf2`: `\b0`, `\i0`, `\ul0` and the other toggles close only their
  own style and reopen the rest (a stack of open styles in `misc.c`).
- `2rtf`: embedded insets become italic placeholders and their data is
  skipped, nested objects included.
- `rtf-tests` 152 checks. Delegated:
  `claude-history/rtf-fixes-REPORT.md`.

### 2026-12-19 — `rtf2` groups; glued parameters

- `rtf2`: a group saves the open styles and size at its `{` and
  restores them at its `}` (`SaveStyles`/`RestoreStyles`, `misc.c`), so
  `{\i x {\b y} z}` keeps `z` italic; it used to close every style at
  the end of any group. A stale `Skipped` flag after `\b0` in a group
  swallowed the next `}`; fixed. `GetInstruction` ends a parameter at
  the first non-digit and consumes only a space (`\fs20void` keeps
  `void`); `\u` skips its stand-in character; `\ulnone` is underline
  off.
- `2rtf`: a style's `\fs` is written with its delimiting space (was
  glued to the text in 38+ places across the installed docs).
- A file ending right after `{` no longer makes `rtf2` exit with
  status 1 (`R2Begin`); it is handled like any other truncation.
- `table.doc` round trip 94% → 99%. `rtf-tests` 183 checks; the
  `.trans`-ending-in-a-comment check had silently tested nothing (the
  copied table was read-only), fixed. Delegated:
  `claude-history/rtf-groups-REPORT.md`.

### 2026-12-19 — `2rtf`/`rtf2`: `GetInstruction` takes the caller's buffer

- `GetInstruction` allocated 255 bytes per control word and every caller
  copied the result and dropped the pointer (a leak per word, in both
  programs); `2rtf`'s also appended without a length limit, so a command
  word over 254 characters overflowed. It now fills the caller's buffer
  (`GetInstruction(buf, sizeof buf)`, 9 call sites), bounded.
- `2rtf`: at end of file inside a command, `GetInstruction` closed the
  files and fell off the end of the function; it now exits (status 1,
  as before in practice).
- `rtf-tests` 188 checks.

### 2026-12-19 — `2rtf`/`rtf2`: template styles as named RTF styles; `.trans` help

- `2rtf` writes ez's paragraph-level template styles (`chapter`,
  `section`, `subsection`, `paragraph`, `quotation`, `example`,
  `display`, `description`, `verbatim`, `caption`) as named RTF
  paragraph styles under their ez names, only those a document uses;
  `chapter`..`paragraph` get outline levels 0-3. A document's own
  `\define` of a template name no longer adds a duplicate entry.
  `rtf2` maps those names back, with or without the `atk` notes, and
  writes no `\define` for them. Style names restored after a Word-style
  save (notes removed): `FAQ.ez` 12 → 16 of 20. `rtf-tests` 327
  checks. Delegated: `claude-history/rtf-template-styles-REPORT.md`.
- New help pages `2rtf.trans` and `rtf2.trans` (the translation-table
  formats; referenced since 1994, never written), installed as `help/2rtf.trans`
  and `help/rtf2.trans`: `help` reads a dotted topic as name plus
  extension, so `2rtf.trans.help` was indexed but never found.

### 2026-12-20 — `rtf2`: no troff formatnotes for page margins

- `R2Margl`/`R2Margr` wrote RTF page margins as `\formatnote{.po ...}`
  and `\formatnote{.ll ...}`, troff commands for 1994's troff printing.
  ez no longer prints through troff (PostScript/PDF printing hides
  `formatnote`), so they only showed on screen, in nearly every
  LibreOffice or Word document (both always write margins). Dropped.
  Tab stops were already ignored (disabled in the 1994 code).
  `rtf2.help` no longer lists margins and tab stops as supported and
  says why. `rtf-tests` 330 checks.

### 2026-12-20 — wrong `self` types in `.ch` files tidied

- 44 `.ch` files gave `InitializeObject`/`FinalizeObject` a placeholder
  (`struct thisobject *`) or another class's struct (`buttview` across
  the ATK book examples, `ezprintapp`, `im`, `orga`, `typetext`, the
  typo `bdffong`). Each now names its own class. Cosmetic: `classpp`
  emits these prototypes from the class name, every `.c` already
  declared the right type, and the generated headers did not change.
  Built directories recompiled cleanly. Delegated:
  `claude-history/self-types-REPORT.md`.

### 2026-12-20 — `auishelp`

- New `src/atk/help/src/auishelp`, installed to `bin/auishelp`
  (`InstallShScript`): runs the `help` beside it, or
  `$ANDREWDIR/bin/help`, so the AUIS help viewer can be started by a
  name bash's builtin `help` does not shadow. CMU's 6.3/7.5 binary
  releases shipped the same one-liner.

### 2026-12-23 — man pages through `rofftext` (`toez`, `mantext`, `help`)

- New self-contained man(7) macro package `atk/rofftext/tmac.an`
  (replacing a stub that sourced the system's), installed to
  `lib/tmac`. `MacroPath()` (`rofftext.c`) looks for every macro file
  under `$ANDREWDIR/lib/tmac` first. mdoc input is converted with
  `mandoc -T man` (fork/exec, no shell; falls back with a warning). 23
  troff special characters added (they printed as "X"). `.ce N`
  implemented. `toez` accepts options after the input file. Word
  retention against `mandoc -T utf8`: `yes.1` 97%, `ls.1` 99.9%,
  `qsort.3` 99.6%. Delegated: `claude-history/man-macros-REPORT.md`.
- `.TP`/`.IP`: tag, tab and text in one hanging paragraph (the tag had
  been put on a line of its own).
- `help` crashed (`Could not find the class methods for rofftext`):
  `rofftext.ch` gained fields, changing the class version that
  `help.do` compiled in; rebuilt. See `activating-new-subtree.md`
  step 5.8.
- New test `revival/tests/rofftext-tests` (58 checks).

### 2026-12-23 — `textview`: scrolling a partly visible text inset

- A text view scrolls by copying its own pixels and redrawing the
  strip that comes into view. The copy was clipped only to the view's
  own rectangle, so in an inset partly scrolled out of its parent it
  copied whatever lay under the hidden part: menu-bar fragments or
  blank strips. In `ness/demos/calc.d` this made the warning's Scan,
  Author and Empower buttons look like thin bars and unreachable. Now
  `DoUpdate` (`textv.c`) copies only when the view is entirely
  visible and otherwise redraws it.


### 2026-12-24 — `fdbbdf`: 7 fonts refused by XQuartz (`BadAlloc` on OpenFont)

- Starting `ez` printed `X error 11-BadAlloc ... operation 45:0`
  (`X_OpenFont`). 12 font names failed to open: `symbol12`/`16`/`22`
  (`andysymbol*`), `msgs10`/`14` (`messages*`), `mailft12`, `zipicn20`.
  In each of those 7 files one or more empty glyphs (zero width or
  height, so no bitmap rows) came last, so their bitmap offset equalled
  the size of the bitmap data. XQuartz 2.8.7 rejects such a font and
  reports it as BadAlloc. `fdbbdf` had written glyphs this way since
  1992, and the icons drew under 2.8.5 and 2.8.6; they broke when 2.8.7
  (its `libXfont2` dated 2026-12-07) was installed here on 2026-12-17,
  with the font files unchanged since the 12-13 rebuild. Not confirmed
  by running an older XQuartz. The visible symptom: `messages` showed
  letters (`B`, `C`, `f`) in place of its folder and caption icons,
  which use the `msgs` font family. Found in the binary-distribution
  GUI smoke test; the build tree had the same fonts.
- `fdbbdf` (`overhead/fonts/cmd/fdbbdf.c`) now writes empty glyphs
  before the others: the counting pass records which glyphs are empty,
  and the conversion runs twice. Encodings and glyph data are unchanged
  (checked by comparing sorted BDF output, old and new, for 8 fonts).
  Reading from stdin keeps the old single pass.
- Rebuilt all 47 fonts and installed them in `build/X11fonts` (18
  changed, 29 identical). Opening every name in `fonts.dir` and
  `fonts.alias` against XQuartz: 117 of 119 open, no X errors. The 2
  that don't, `andy120` (alias to `times120`) and `heb8x13B`, are
  aliases to fonts that don't exist, as before the fix. `heb6x13`/`8x13`
  open only because XQuartz's own fonts come earlier in the font path:
  their AUIS aliases name `-yossi-` fonts that don't exist either.

### 2026-12-24 — AtkTour: the `dict.n` button opened an empty document

- The tour's `Menu` document links to `$(ANDREWDIR)/doc/AtkTour/dict.n`,
  but no such file exists in any codeline (trunk, 6.3.1, 8.0, or CMU's
  6.3 binary package), so `ez` opened a new, empty document of that
  name. The Dict program lives inline in the `Dict` chapter, as a Ness
  inset whose text begins `-- dict.n`.
- New `atk/launchapp/text/dict.n`: that inset's text as a text document,
  the same form as `ness/demos/happybday.n` beside `happybday.d` (the
  `\origin` stamp dropped, `\textdsversion{12}` added). Installed by the
  tour's Imakefile. `ez2ascii` reads it cleanly; the program text and
  styles are unchanged.

### 2026-12-24 — piano tempo

- The piano (`pcontrol.c` `scoreMs`) converted score lengths from
  1/128 s, the unit of `play.c`'s RT speaker code, so the AMS demo's
  Part 7 piano played eight notes a second. The RT driver's real unit
  is not documented anywhere that survives; 1/32 s, which the piano's
  note values suggest, was too slow. The unit is now 1/80 s, chosen by
  ear (about 200 ms for the demo's notes). Saved scores are unchanged;
  `playtest`'s score mode matches.
- A comparison trap found on the way: `play_Tone` queues each note
  with its release tail (80 ms for the piano voice), so tones played
  one after another are spaced by their length plus the tail, while
  `play_Sequence` spaces notes by their length alone.


### 2026-12-24 — `launch`: buttons only for installed programs

- The launcher's button table is fixed, so it offered `console`, which
  is not built: pressing it said "Starting Console. Window should
  appear soon." and nothing appeared. In the binary package the same
  would happen for `typescript`, which the package leaves out.
- `launchapp.c`: each button names the program it starts, and a button
  is shown only if that program is executable in `$ANDREWDIR/bin`
  (`access(..., X_OK)`). The index into the table, not the position on
  screen, stays the button's rock, so the running-program tracking is
  unchanged.
- The typescript button is removed from the table: typescript is out of
  scope and crashes on launch, and a build tree does install it.

### 2026-12-24 — `ams/demo`: the build makes the demo folder again

- `src/ams/demo/Imakefile` had the `gendemo` step under `#if 0`, citing
  a `cui recon` hang that `porting-assessment.md` records as fixed for
  checkouts after 2026-07-11. Re-enabled: `make install` there now
  writes the 23-message AMS demo into `$DESTDIR/.MESSAGES/demo`.
- Checked by hand on a scratch folder, then by the install: both runs
  finish on their own ("Reconstructed folder ... with twenty-three
  entries"), and nothing under the real `~/.MESSAGES` changes, although
  AMS takes its home from the account database (see the roadmap's
  binary distribution gaps).

### 2026-12-27 — ATK version 9.0

- `atk/atkvers/atkvers.num`: 6.3.1 → 9.0. Every application's start-up
  line now says "ATK 9.0". Only `application__GetATKVersion`
  (`atk/basics/common/app.c`) reads the file.
- `atkvers.doc` rewritten for the new numbering: the ATK version (9 =
  the revived C line; second number 0 = not yet stable), the release
  identifier (`2026.12.0`), and application versions. The first number
  no longer follows MIT's X tape release. Design:
  `binary-dist-design.md` section 6; the start-up line itself changes in
  a later step.

### 2026-12-27 — build stamp: the source of the last full build

- New directory `src/buildstamp`, last in the top-level `SUBDIRS`, so
  its install step runs at the end of `make World` or a top-level
  `make dependInstall` and in no other rebuild. Its `mkbuildstamp`
  writes `$DESTDIR/lib/buildstamp`: the check-in's time and short id
  from fossil, or from git in a clone of the mirror, with `+` for
  uncommitted changes, or `unknown source`. Example:
  `2026-12-28 04:01 UTC 81c89bf2a9+`. Applications will show it on their
  start-up line (a later step). A rule in the top-level Imakefile could
  not do this: the template appends the folder recursion after the
  Imakefile's own rules.
- `fossil info` exits 0 outside a checkout, so the script looks for its
  `checkout:` line. Tested: fossil checkout (clean and with changes),
  a scratch git repository (clean and with changes), and a directory
  under neither.
- `revival/dist/runtime.manifest` includes `lib/buildstamp`.

### 2026-12-28 — start-up line names the AUIS release

- `application__PrintVersionNumber` (`atk/basics/common/app.c`) now
  prints `Starting ez (Version 7.0, AUIS <release>, ATK 9.0); please
  wait...`. `<release>` is the first line of `$ANDREWDIR/lib/release.num`
  in a binary release (for example `2026.12.0`), otherwise `development`
  and the first line of `lib/buildstamp` (the source of the last full
  build), otherwise `development, unknown source`.
- Static helpers in `app.c` only (`ReadLibLine`, `AUISRelease`), not a
  new class procedure in `app.ch`: a `.ch` change would change the
  class version and need every subclass rebuilt.
- `runapp` links `atk/basics` statically: installed through
  `atk/basics/common` and `atk/basics/lib` (`libbasics.a`), then `runapp`
  relinked with `(cd src/atk/apps && make dependInstall)`. Seen working
  in `ez` (wdc).

### 2026-12-31 — Meta key (Option as Alt) inserted `ê`

- `atk/basics/x/xim.c`: a key pressed with Alt (Mod1) queues
  `IM_METAESC` (-22) through `enQuserKey`, declared `void (*)()` in
  `im.ch` and pointing at `userKey(struct im *, long)`. The `int` -22
  reached it as 0xFFFFFFEA on arm64, never equalled `IM_METAESC`, and
  was inserted as Latin-1 `ê` before the character. Now passed as
  `(long)IM_METAESC`. Option-f moves forward a word (wdc).
- Meta needs XQuartz's "Option keys send Alt_L and Alt_R" (Settings →
  Input); documented in `INSTALL` and `quickstart.md`. Arrow keys were
  already bound (`xim.c` keysym table, `txtvcmds.c`); the roadmap item
  saying otherwise was stale.
- `runapp` relinked (`atk/basics/lib`, then `atk/apps`,
  `make dependInstall`).
- Font path: on the first XQuartz start after an update, an AUIS
  program that starts XQuartz can lose its fonts to XQuartz's
  `10-fontdir.sh` reset; documented (quit and restart), not fixed
  (`binary-dist-design.md` step 8).

### 2027-01-01 — scroll bars scroll live while dragging, by default

- `atk/supportviews/scroll.c`, `oscroll.c`: `ThumbScroll` now defaults
  to yes, so dragging the elevator with the left button scrolls the
  text as it moves; the right button still thumbs without updating.
  The code has always been there, off by default since 1991.
  `oscroll.help` updated to match; `scroll.help` and `scroll.pr`
  already said yes. `runapp` relinked. Seen working in `ez` (wdc).

### 2027-01-01 — scroll wheel and trackpad scrolling

- A new `view` method, `Wheel(direction, x, y)`, returns TRUE if the
  view or one inside it used the step; `view__Wheel` ignores it, so no
  `Hit` method changed. The first plan, new `view_MouseAction` values
  through `Hit`, was dropped after an audit of 122 `Hit` methods found
  31 that would take a wheel step as a click or release
  (`claude-history/wheel-hit-audit-REPORT.md`).
- `xim.c` turns buttons 4-7 into wheel events before the menu bar and
  the left/right button state, so a step no longer ends a drag; the
  drag-and-drop loop ignores them too. `im.c` delivers them to the view
  under the pointer, outside the mouse-focus and click-count logic.
- `Wheel` overrides pass the step to the child under the point:
  `frame`, `matte`, `lpair`, `lsetview`, `textview` (embedded insets),
  `celview`, `help`, `sendmessage`, `lsetscrollcontent`. `ssliderv`
  takes the step and ignores it.
- `scroll__Wheel` asks its child first, then scrolls by the elevator
  drag's own smallest move (one line in text, 12 pixels inside a tall
  line); at its end it returns FALSE so the outer view scrolls.
- `im.ch`: `g_enQuserKey`, `g_enQuserMouse`, `g_enQuserMenu` typed; the
  `(long)` cast from the Meta fix is gone.
- Full `make Clean; make World`. Tested by hand (wdc): text, tall tables,
  help, captions, compose, sliders, short documents. Problems it exposed
  are in `roadmap.md`, Open issues, "Scrolling". Design:
  `scroll-wheel-design.md`; report: `claude-history/scroll-wheel-REPORT.md`.

### 2027-01-01 — annotation contents stayed behind when the text scrolled

- `contrib/mit/annot/iconview.c` (base class of the note inset,
  `noteview`): on `view_MoveNoRedraw` it now re-inserts its child at
  `cx, cy, cw, ch` before passing the update on, as `lpair` does. It
  used to pass it on without re-inserting, so the child kept its old
  origin: after the enclosing text scrolled, the note's scroll bar and
  text drew where the note had been, a click in its text put the caret
  there, and stale carets stayed until a full redraw. Found with a
  temporary trace in `textv.c`/`drawtxtv.c`, which showed the text
  view placing the note correctly. Tested in `revival/testing.ez`
  (wdc).

### 2027-01-01 — tables scrolled into view came up blank

- `atk/text/textv.c` `CopyLineInfo`: after the scroll pixel copy, a line
  holding an inset is marked modified, so the update loop redraws it
  (the inset gets `view_FullRedraw`) instead of keeping the copied
  pixels with only a `view_MoveNoRedraw`. HTML mail tables scrolled in
  from outside the window stayed blank, with the elevator drag as well
  as the wheel. A temporary trace in `textv.c`, `drawtxtv.c` and
  `lsetv.c` showed each table drawn correctly one step earlier and then
  only moved; a temporary switch that redrew inset lines instead made
  them draw every time, with no added flicker (wdc). Traces removed.
  Tested: a long copy of `r11-wide-pixel-tables.html` in `htmlprv`,
  `revival/testing.ez` (wdc).

### 2027-01-01 — wheel bursts folded into one step

- `atk/basics/x/xim.c`: a wheel press takes in the presses and releases
  for the same button and window already waiting at the head of the X
  queue (up to 32), and queues one event carrying the count in its
  button-state argument. `im.c` holds the count in a plain global,
  `im_WheelSteps`, while `view_Wheel` runs (no `.ch` change, so no full
  rebuild); `scroll.c` moves 12 pixels per step in one `set_frame` and
  one redraw. HTML mail flickers less while scrolling, but still does
  (wdc); the design for removing it is `double-buffer-design.md`.
