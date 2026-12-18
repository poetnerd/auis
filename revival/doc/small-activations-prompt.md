# Task: activate `toez` and `launchapp`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`small-activations`.

## Why

Two small programs from the roadmap's "Programs not yet built" table:

- **`toez`** (`src/atk/toez`, `MK_TOEZ`): converts troff and Scribe
  files to ez documents. 2 files (`toeza.c`, `readscrb.c`, about 1600
  lines), K&R. Uses `rofftext`, which is built.
- **`launchapp`** (`src/atk/launchapp`, installed as `bin/launch`): the
  AUIS launcher window, whose `text/` subdirectory installs the AtkTour
  documents (`build/doc/AtkTour`). 1 file (`launchapp.c`, about 500
  lines), K&R. Today it builds only under `MK_BASIC_UTILS`, which also
  turns on `console` (out of scope). The tour's Ness chapter can work
  now: Ness is built since 2026-12-17.

## Procedure

`revival/doc/activating-new-subtree.md` is the procedure: read it all,
including steps 5.6 (help index) and 5.7 (`self` types). The most
recent worked example is
`revival/doc/claude-history/prefed-activation-REPORT.md` and its
prompt `revival/doc/prefed-activation-prompt.md`; read the report's
"Notes on these instructions and tools".

## Work

1. **Switches.**
   - `toez`: `#define MK_TOEZ 1` in `src/config/darwin/system.h`, with
     a one-line comment like its neighbours'.
   - `launchapp`: add an `MK_LAUNCHAPP` switch to `src/atk/Imakefile`,
     in the `#else /* MK_BASIC_UTILS */` branch, in the same style as
     `MK_CONSOLE`/`MK_EZPRINT` there (`LAUNCHAPP = launchapp`), and add
     it to the switch list in that file's header comment. Then
     `#define MK_LAUNCHAPP 1` in `system.h`. Do not turn on
     `MK_BASIC_UTILS` or `MK_CONSOLE`.
   - Regenerate: `make Makefile` in `src/atk`, then
     `make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=toez` and the same for
     `launchapp` in `src/atk` (`launchapp` has a subdirectory: check
     that `text/` gets a Makefile too).
2. **Convert**: add `-pe` to each Imakefile's `CLASSFLAGS` if missing,
   then `revival/tools/ansify --gate report --dir src/atk/toez`, and the
   same for `src/atk/launchapp`. Fix what the compiler reports, per the
   procedure. Report any DRIFT and how you resolved it.
3. **Build and install**: `make install` in `src/atk/toez`, then
   `src/atk/launchapp` (including `text/`), then `src/helpindex` (for
   `toez.help`). Ask at the gate before anything wider.

## Verify

- Every C file compiles under the strict flags with no errors; list
  remaining warnings by kind. The `.do` files are installed and indexed;
  `build/bin/toez` and `build/bin/launch` exist; `build/doc/AtkTour`
  holds the tour files; `help toez` is in the help index (check
  `build/lib/help.index`, as the procedure says).
- **`toez`, headless.** `toez` is a converter, not a window. From the
  checkout root, run it with the relative path `build/bin/toez` (the
  project denies absolute `build/bin` paths for Claude) on a small
  troff file and a small Scribe file you write in the scratch
  directory, and show the output `.ez`. Run `build/bin/toez` with no
  arguments first to learn its usage, and read `toez.help`. If it tries
  to open a window or needs `DISPLAY`, stop and say so; do not work
  around it. Check that the output is a well-formed ez datastream
  (balanced `\begindata`/`\enddata`) and that the text and basic
  styles (bold, italic, headings) came through. Also run it on one real
  man page from `/usr/share/man` (a short one) and report what it makes
  of it.
- **`launch`** is a GUI program: do not run it. Read `launchapp.c` and
  the tour files, and list for wdc what the launcher should show and
  do, and which tour documents use Ness or other insets that may not
  be built.
- Do not launch GUI apps (`ez`, `runapp`, `launch`).

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/small-activations/`
  (create it).
- No full build (`make World`, `make dependInstall` at the top).

## STOP

Write `revival/doc/claude-history/small-activations-REPORT.md` in the
playbook's report format and `small-activations-session.diff` in the
tree root (`fossil diff -N`; `fossil add` any file you create). Include
a **"Notes on these instructions and tools"** section: anything in this
prompt, the playbooks, `ansify` or the docs that was unclear, wrong,
missing or in your way, including any command you were not permitted
to run. Include the playbook's "Suggested runtime checks for wdc", with
exact commands. Then stop and say you have stopped.
