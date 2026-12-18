# Task: activate `prefed`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`prefed-activation`.

## Why

`prefed`, the preferences editor (`src/atk/prefed`), has never been
built in this revival. It edits `~/preferences` through a form of
typed value views (sliders, file and colour choosers, text fields),
with help drawn from `prefs.def`, a catalogue of every program's
preferences. The roadmap's "Programs not yet built" table lists it as
the largest conversion left there: 22 files, about 270 K&R function
heads, only header-level M1 edits so far.

## What is known

- `MK_PREFS` in `src/atk/Imakefile` builds `prefed` **and** `datacat`
  (`src/atk/datacat`, one file, also K&R). Neither is built today.
- `src/doc/Imakefile`, under `MK_PREFS`, runs the installed `datacat`
  over `build/lib/prs/*.pr` to make `prefs.def` and installs it to
  `build/lib`. `prefed`'s help reads it.
- `prefed`'s Imakefile installs `bin/prefed` as a link to `runapp`;
  the application class is `prefeda`. Everything else is dynamically
  loaded `.do` files, so no `runapp` relink should be needed.
- `prefed` writes the user's real preferences file
  (`prefeda.c` builds the path). Nothing you run may touch
  `~/preferences` or `~/.preferences`.
- `ansify` (`revival/tools/ansify`) was improved on 2026-12-17 for
  directories converted for the first time; the Ness activation
  (`revival/doc/claude-history/ness-grammar-gate3-REPORT.md`) is the
  most recent worked example of this procedure. Read its "Notes on
  these instructions and tools" for traps already found.

## Work

Follow `revival/doc/activating-new-subtree.md` (read it all; it is the
procedure).

1. **Turn it on**: `#define MK_PREFS 1` in
   `src/config/darwin/system.h`, with a one-line comment like its
   neighbours'. Regenerate: `make Makefile` in `src/atk`, then
   `make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=datacat` and
   `make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=prefed` in `src/atk`,
   and `make Makefile` in `src/doc`.
2. **Convert**: `revival/tools/ansify --gate report --dir src/atk/datacat`,
   then the same for `src/atk/prefed`. Run `ansify --build-db` first
   only if `ansify` warns that a DB entry is stale. Fix what the
   compiler reports, per the activation playbook steps 2, 4 and 5:
   `(procedure)` casts, `%d` with `long`, missing includes and
   prototypes, and the LP64 bug classes in the delegation playbook
   (32-bit `int` receiving a `long` through a pointer, `-1` through
   untyped calls, writable string literals, K&R declarations of
   variadic functions). Fix a format mismatch by fixing whichever side
   is wrong, not by rote. Do the playbook's `malloc`-family grep.
   Report any DRIFT line from `ansify` and how you resolved it, from
   the callers.
3. **Build and install**: `make install` in `src/atk/datacat`, then
   `src/atk/prefed`, then `src/doc` (for `prefs.def`). Ask at the gate
   before anything wider.

## Verify

- Every C file in `datacat` and `prefed` compiles under the strict
  flags with no errors; list remaining warnings by kind.
- `build/lib/prefs.def` exists after the `src/doc` install. Show its
  size and first entries, and check that `datacat` produced it without
  errors (compare with concatenating the `.pr` files by hand: what
  does `datacat` add?).
- `build/dlib/atk` has every `.do` the `prefed` Imakefile lists, and
  `doindex` knows their classes (the playbook says how to check).
- **Headless load check** (no window): if you can find a way to load
  the `prefs` data class and read a preferences file without a
  display (a small test driver in the scratch directory, linked the
  way `revival/tests/play-tests` builds its driver, or `nessrun` if a
  short Ness script can do it), do so on a **copy** in the scratch
  directory, written from a few lines of a sample preferences file,
  and show that it reads and writes it back unchanged. If every route
  needs an X display, say so and skip it; do not work around it.
- Do not launch GUI apps (`ez`, `runapp`, `prefed`). List for wdc the
  GUI checks to do. Each must run with a scratch `HOME` holding a copy
  of a preferences file, so wdc's real preferences are never written,
  and must cover: opening `prefed`, changing a value of each view kind
  (slider, text, boolean, file, colour, font if present), the help
  pane, saving, and the saved file's diff.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/prefed/`
  (create it).
- No full build (`make World`, `make dependInstall` at the top).

## STOP

Write `revival/doc/claude-history/prefed-activation-REPORT.md` in the
playbook's report format and `prefed-activation-session.diff` in the
tree root (`fossil diff -N`; `fossil add` any file you create). Include
a **"Notes on these instructions and tools"** section: anything in this
prompt, the playbooks, `ansify` or the docs that was unclear, wrong,
missing or in your way, including any command you were not permitted
to run. Include the playbook's "Suggested runtime checks for wdc".
Then stop and say you have stopped.
