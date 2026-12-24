# Task: man-page macros for `rofftext` (and `toez`, `mantext`, `help`)

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`man-macros`.

## Why

`rofftext` (`src/atk/rofftext`) reads troff into ez text. It is used by
`toez` (`src/atk/toez`, a converter), by the `mantext` class (man pages
opened in ez) and by `help` when it shows a man page. On the systems of
1994 it loaded the system troff man-macro package,
`/usr/lib/tmac/tmac.an`, and AUIS layered small overrides on top
(`build/lib/tmac/helpmac.an`). macOS has no troff macros at all (no
`/usr/lib/tmac`, `/usr/share/groff` or `/usr/share/tmac`); it has
`/usr/bin/mandoc`. So man pages come out with their macros dropped:
`.TH`/`.SH` vanish and the text runs together. Most macOS man pages
are mdoc (`.Dd`, `.Nm`, `.Sh`), not man(7). See the roadmap's `toez`
row and `revival/doc/claude-history/small-activations-REPORT.md`
(section 6).

## What is known

- AUIS's own `atk/rofftext/tmac.an` (25 lines) is a stub: its `.TH`
  sources the system's `tmac.an.new`. It is not installed.
- `TMACMANFILE` and `TMACPREFIX` (`src/config/allsys.h:252,257`) point
  at `/usr/lib/tmac`. `rofftxta.c` (`-m` handling, near line 126) looks
  under `$ANDREWDIR/lib/tmac` only for `-mm`; `mantext.c:71` uses
  `TMACMANFILE`; `mmtext.c:81` uses `environ_AndrewDir`.
- `rofftext` implements its requests itself (`rofftext.c`, the
  `CMD(...)` table near line 1137, handlers in `roffcmds.c`), including
  AUIS extensions: `.Hd N text` makes an ez heading style (`Hd_cmd`,
  `roffcmds.c:734`, levels to `majorheading`/`heading`/...), `.Ce`
  centres with the `center` style, `.Bu` makes link buttons. `.ce`
  only breaks (never implemented).
- `toez` reads options only before the first non-option argument, so
  `toez -scribe in.mss -o out.d` (the example in `toez.help`) ignores
  `-o`.
- `rofftext.c` had literal-free bugs fixed on 2026-12-18; see the
  changelog.

## Work

1. **A self-contained `tmac.an`** in `src/atk/rofftext`, replacing the
   stub, installed to `$(DESTDIR)/lib/tmac/tmac.an` by the Imakefile.
   Write it fresh (no copied BSD/GNU macro text). Define the man(7)
   macros using what `rofftext` supports; read its request handlers to
   know what works:
   - `.TH` (title line: name and section, as `rofftext` can show it),
     `.SH` and `.SS` through `.Hd`, so sections become real ez
     headings;
   - `.PP`, `.LP`, `.P`, `.IP`, `.TP`, `.HP`, `.RS`, `.RE`, `.sp`;
   - `.B`, `.I`, `.SM`, `.SB` and the alternating `.BI`, `.BR`, `.IB`,
     `.IR`, `.RB`, `.RI`;
   - `.nf`/`.fi`, `.EX`/`.EE` (typewriter), `.UR`/`.UE`, `.MT`/`.ME`
     as plain text if nothing better;
   - make `helpmac.an`'s overrides still work after it (check what it
     redefines).
2. **Look under `$ANDREWDIR/lib/tmac` first** for every macro file
   (`-m an`, any `-m x`, and the man default in `mantext`), then the old
   `/usr/lib/tmac`. Use `environ_AndrewDir` or the existing `getenv`
   pattern; no new hard-coded paths.
3. **mdoc through `mandoc`.** When the input is mdoc (its first
   macro lines are `.Dd`/`.Dt`/`.Os`), have `rofftext` first convert it
   with `mandoc -T man` (pipe, or a temporary file), then read the
   man(7) result with step 1's macros. Find the right place (where
   `rofftext` opens its input; `mantext` and `toez` both go through
   it). If `mandoc` is missing or fails, fall back to today's behaviour
   with a one-line warning. Do not invoke a shell with an untrusted file
   name: use `fork`/`execv` or `posix_spawn` with an argument vector.
4. **`.ce N`**: centre the next N input lines (default 1) with the
   `center` style, ending it after them; `.ce 0` ends it.
5. **`toez` options anywhere**: accept `-o FILE` (and the other
   options) after the input file too, so `toez.help`'s example works.

## Verify

- Every changed C file compiles under the strict flags; rebuild and
  install `atk/rofftext` and `atk/toez` (`make install` in each). Check
  with `nm -g build/bin/runapp` (from the tree root, relative path)
  whether `rofftext` or `mantext` is linked into `runapp`; if so, stop
  before relinking and list it for wdc.
- New test `revival/tests/rofftext-tests` (shell, in the style of
  `revival/tests/rtf-tests`; run everything under
  `MallocScribble=1 MallocGuardEdges=1` and `perl -e 'alarm 30; exec @ARGV'`,
  as that script does). All through `toez` from the tree root
  (`build/bin/toez`, relative path; it needs no display):
  - a hand-written man(7) fixture with every macro in step 1: the
    output is a balanced datastream, `.SH`/`.SS` become ez heading
    styles, `.B`/`.I` become bold/italic, no macro name appears as
    text, and every word of the fixture's text is present in order;
  - three real macOS pages: `/usr/share/man/man1/yes.1`, `ls.1` and
    one section 3 page (all mdoc, through `mandoc`): balanced output,
    section headings as ez headings, and the words compared with
    `mandoc -T utf8` of the same page (report the fraction kept; it
    should be high);
  - `mandoc` missing (run with a `PATH` that hides it): a clean
    fallback with the warning;
  - `.ce 2` centring exactly two lines;
  - `toez in -o out` writing `out`.
  Report the count.
- **Comments**: no original comment may be lost. Compare comment-line
  counts per changed C file against the committed version
  (`fossil cat <path from checkout root>`), and report them.
- Update `toez.help` (options anywhere; man pages now convert) and, if
  `rofftext` has a help page (`rofftxt.help`), describe the macro
  search and the mdoc conversion there. Keep braces balanced; install.
- Do not launch GUI apps. List for wdc, with exact commands: a man page
  converted by `toez` opened in `ez`; `ez` opening a man page file
  directly (the `mantext` path, if ez does that by file name; find
  out); `help` on a topic that resolves to a man page, if any does
  (find out how `help` reaches man pages and say).

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/man-macros/`
  (create it).
- Edit C files with the Edit tool, one change per call.
- No full build, no `runapp` relink.

## STOP

Write `revival/doc/claude-history/man-macros-REPORT.md` in the
playbook's report format and `man-macros-session.diff` in the tree root
(`fossil diff -N`; `fossil add` new files). Include a **"Notes on these
instructions and tools"** section and the playbook's "Suggested runtime
checks for wdc" with exact commands. Then stop and say you have stopped.
