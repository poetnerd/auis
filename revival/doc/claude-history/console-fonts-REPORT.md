# console-fonts REPORT

## 1. Status
Stopped at STOP. Nothing committed. Diff: `console-fonts-session.diff` (tree root).

## 2. What I did
Two Imakefile edits, one each in `src/atk/Imakefile` and `src/atk/console/Imakefile`.

- `src/atk/Imakefile`: `CONSOLE = console` is now unconditional (it was set only under `MK_BASIC_UTILS` or `MK_CONSOLE`).
- `src/atk/console/Imakefile`: `SUBDIRS = lib stats cmd consoles fonts doc` and the `MkdirTarget` for `lib/consoles` now apply only under `MK_CONSOLE` or `MK_BASIC_UTILS`. Otherwise `SUBDIRS = fonts`.

Why this option rather than a `console/fonts` entry in atk's `SUBDIRS`: the generated rules (`MakeMakeSubdirs`/`subdirMakefiles`) do `cd $(MAKE_SUBDIR)` and imake with `-DTOPDIR=../$(TOP)`. A two-level entry would get the wrong TOPDIR depth (one `../` too few), and no Imakefile in the tree has a slash in `SUBDIRS`. The `console/Imakefile` route needs no new mechanism. `MK_CONSOLE` stays off.

Makefile regeneration (console had no Makefile):
- `cd src/atk && make Makefile` regenerated atk's Makefile.
- `cd src/atk && make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=console` created `console/Makefile` and `console/fonts/Makefile` (output lists only `console/fonts` under console).

## 3. From-scratch proof
Before: no `.o`, `.a` or `.do` files anywhere under `src/atk/console` (`find` gave 0). I moved `build/X11fonts/con10.pcf` and `con12.pcf`, and `src/atk/console/fonts/con10.pcf` and `con12.pcf`, into `/private/tmp/claude-501/s/346965581784/scratchpad/console-fonts/aside/`.

I ran `cd src/atk/console && make dependInstall`, which is the step a `make World` runs there. Log: `.../console-fonts/build.log`. It visited `console` and `console/fonts` only. For each font it ran fdbbdf, then bdftopcf, then `install -c -m 0444` into `build/X11fonts`.

After: still no `.o`, `.a` or `.do` under `console` (`lib`, `cmd` and the rest were not built).

Listing: `build/X11fonts/fonts.dir` lines 10-11 list `con10.pcf` and `con12.pcf`, and `fonts.alias` lines 66-67 map `console10` to `con10` and `console12` to `con12`. These entries already existed, because the earlier manual install had put them there. The install rule doesn't touch `fonts.dir` or `fonts.alias`. They come from `src/xmkfontd`, which installs a static `non-andrew.fonts.alias`, and `fonts.dir` is regenerated from whatever `.pcf` files are present. On a truly clean tree, `xmkfontd` has to run after `atk/console/fonts` for `fonts.dir` to list them. I did not check that ordering, and I did not run it. See section 5.

## cmp result
All four rebuilt `.pcf` files are byte-identical to the ones moved aside: `build/X11fonts` con10 and con12, and `src/atk/console/fonts` con10 and con12. `cmp` printed nothing for each, and I echoed "same" on success.

## make -n
`cd src/atk && make -n dependInstall` and `make -n World` both show `console` in the `for i in ...` directory list. They then show "building ... (src/atk/console)" followed by "building ... (src/atk/console/fonts)", and no other console subdirectory (`lib`, `stats`, `cmd`, `consoles`, `doc`). Plain `make -n install` in atk doesn't descend at all, so it shows nothing for console.

## Other users of con10/con12
- `src/atk/console/lib/setup.c:1951`: `SetupFont("con10")` (console itself, still off).
- `src/atk/console/lib/venusmon.c`: uses `console10font`.
- `src/ams/demo/d10` line 14: `$N con10`. This is the fad inset's "Client Program" node.
- `src/xmkfontd/non-andrew.fonts.alias:66`: alias `console10`.
- FAQ and `fontprob.help` text mention them.

Other fonts declared by `DeclareFont` but not in `build/X11fonts`: the `cou*`, `hel*` and `tim*` families, from `overhead/fonts/fonts/adobe`. I assumed they're excluded on purpose (system or Xft fonts used instead), and I didn't investigate. Every other declared font is installed.

## 4. Files touched
- `src/atk/Imakefile`: edited. Imake regenerated Makefile fine.
- `src/atk/console/Imakefile`: edited. Imake regenerated Makefile fine.
- Generated, untracked: `src/atk/console/Makefile`, `src/atk/console/fonts/Makefile` (fonts' Makefile already existed and was regenerated).
- Installed fonts are in place and rebuilt: `build/X11fonts/con10.pcf` (11880 bytes) and `con12.pcf` (8220 bytes).

## 5. Open questions
- A full `make Clean; make World` is the real proof of the xmkfontd/fonts.dir ordering. Not run (constraint).
- `console/doc` is not built when console is off (intentional).

## Notes on these instructions and tools
- The prompt's hint of an `atk` `SUBDIRS` entry for `console/fonts` doesn't work with the generated rules (TOPDIR depth). Say so in a future version of the prompt.
- The Makefile bootstrap needs `make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=console` from `src/atk`. A bare `make Makefile` inside `console` fails because there is no Makefile yet. The prompt only pointed at the activation doc.
- The one-command-per-Bash-call rule was relaxed for read-only commands and for the scratch directory. I chained several reads, and ran `make Makefile` and `make subdirMakefiles` as separate calls.
- The font build writes `/tmp/con10.bdf` and similar files (the Imake rule hardcodes `/tmp`), outside the scratchpad. They are removed by the rule itself.
- `make -n install` isn't informative for directory descent. Use `make -n dependInstall`.

## Suggested runtime checks for wdc
```
DISPLAY=:0; xset fp rehash
DISPLAY=:0; xlsfonts | grep -E '^(con10|con12|console1[02])$'
```
Then, from native Terminal.app, open the demo in ez and check that the fad icon draws instead of "M":
```
find /Users/wdc/src/AUIS/trunk/src/ams/demo -name d10
build/bin/ez src/ams/demo/d10
```
(`d10` is a fad document.) Open a copy instead if you plan to save.
