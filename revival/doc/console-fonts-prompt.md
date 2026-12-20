# Task: build the `con10`/`con12` fonts without console

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`console-fonts`.

## Why

The `fad` (animation) inset draws some of its icons from the `con10`
font (`ams/demo/d10`'s "Client Program" node, `atk/fad/fad.c`). The
fonts `con10` and `con12` live in `src/atk/console/fonts`, and
`src/atk/Imakefile` reaches that directory only under `MK_CONSOLE`
(or `MK_BASIC_UTILS`). Console itself stays out of scope. So the fonts
are never built: without them, `fad` draws a fallback character ("M")
where the icon should be, which looks like a drawing bug and isn't.

On 2026-08-12 they were built and installed by hand, so
`build/X11fonts/con10.pcf` and `con12.pcf` exist today. A clean
rebuild (`make Clean; make World`) loses them. The roadmap's "Bring
back" table has the row; `revival/doc/porting-assessment.md`, section
"`MK_CONSOLE` being off silently breaks `con10`/`con12`...", has the
manual recipe and the history.

## Work

1. Find how `src/atk/Imakefile` builds its subdirectories (`SUBDIRS`,
   the `CONSOLE` variable under `MK_BASIC_UTILS`/`MK_CONSOLE`), and how
   `src/atk/console/Imakefile` and `console/fonts/Imakefile` work
   (`FontRule()`, `DeclareFont`, in `src/config/andrew.rls` and
   `imake.tmpl`; how a font reaches `build/X11fonts` and its
   `fonts.dir`).
2. Make `console/fonts` build and install when console is off, with
   the smallest change, and without building any other part of console
   (`lib`, `stats`, `cmd`, `consoles`, `doc`). Choose between, for
   example, a `console/fonts` entry in `atk`'s `SUBDIRS` when
   `MK_CONSOLE` is off (check that the generated Makefiles handle a
   two-level subdirectory: `NEWTOP`, `subdirMakefiles`), or a
   `console/Imakefile` that visits only `fonts` when console is off.
   Say why you chose it. Turning on `MK_CONSOLE` is not acceptable.
3. Regenerate the Makefiles involved (`make Makefile` where needed,
   `make subdirMakefiles ...` per the activation procedure,
   `revival/doc/activating-new-subtree.md` step 1).

## Verify

- **Prove it from scratch** without a full build: move the installed
  `build/X11fonts/con10.pcf` and `con12.pcf` aside into the scratch
  directory (not delete), and remove the built `.pcf` files in
  `src/atk/console/fonts` the same way. Then run the build step a
  `make World` would run for this directory, from `src/atk` (for
  example `make install` with the right target, or the same
  `subdirs` walk restricted to it). Show that both `.pcf` files are
  rebuilt, installed into `build/X11fonts`, and listed in its
  `fonts.dir` (and `fonts.alias` if the others are), and that nothing
  else under `console` was built (list `console/lib`, `console/cmd`
  for object files before and after).
- Compare the rebuilt `.pcf` files with the ones you moved aside
  (`cmp`, or `pcf2bdf`/`fc-query` if available). They should match or
  differ only in ways you can explain.
- Check that `make -n` in `src/atk` for the normal `World`/`install`
  path visits `console/fonts` and not the rest of `console`.
- `xset fp rehash` and X font checks need a display: do not run them.
  List for wdc: rehash, then open `ams/demo/d10` (find where the AMS
  demo files are installed) or another `fad` document in `ez` and
  check the icon draws instead of "M".
- Grep the tree for other users of `con10`/`con12` (and any other
  font that lives only in an unbuilt directory) and report them.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/console-fonts/`
  (create it).
- No full build (`make World`, `make Clean`, `make dependInstall` at
  the top). If you moved the installed fonts aside and the rebuild
  fails, put them back before you stop.
- Edit files with the Edit tool, one change per call.

## STOP

Write `revival/doc/claude-history/console-fonts-REPORT.md` in the
playbook's report format and `console-fonts-session.diff` in the tree
root (`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section and the playbook's "Suggested runtime checks for wdc"
with exact commands. Then stop and say you have stopped.
