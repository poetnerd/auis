# Task: activate `2rtf` and `rtf2`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`rtf-activation`.

## Why

`2rtf` (ez → RTF) and `rtf2` (RTF → ez) are MIT contributions
(`src/contrib/mit/2rtf`, `src/contrib/mit/rtf2`), gated by `RTF_ENV`
and never built in this revival. RTF exchange with Word and TextEdit
may matter to a customer, so this session builds them, finds out how
well they work against modern RTF, and leaves a regression test.

## What is known

- Both are plain command-line programs (`ProgramTarget`), not ATK
  classes: no `.ch` files, no `.do`, no window. About 4,000 lines
  built between them, K&R, untouched since import. Expect more LP64
  bugs than in the recent small activations.
- `2rtf/2RTest.c` and `2rtf/2RBackup.c` are not in the Imakefile's
  program; leave them alone unless something built needs them.
- Each installs a translation table (`lib/2rtf.trans`,
  `lib/rtf2.trans`) and a help file. `rtf2` also has style files and
  `test.ez`/`test1.ez` samples.
- macOS has `textutil` (`textutil -convert rtf|txt|html`), which reads
  and writes RTF the way TextEdit does. Use it to make realistic RTF
  input and to check that `2rtf` output is readable by a real RTF
  reader. It needs no window.
- `ansify` handles non-class directories (helper conversion only); see
  step 5.2 of the procedure.

## Procedure

`revival/doc/activating-new-subtree.md` is the procedure: read it all.
Recent worked examples: `revival/doc/claude-history/prefed-activation-REPORT.md`
and `small-activations-REPORT.md`; read their "Notes on these
instructions and tools".

## Work

1. **Switch**: `#define RTF_ENV 1` in `src/config/darwin/system.h`, with
   a one-line comment like its neighbours'. Regenerate: `make Makefile`
   in `src/contrib/mit`, then
   `make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=2rtf` and the same for
   `rtf2`, in `src/contrib/mit`. Check that nothing else under
   `contrib/mit` changes what it builds.
2. **Convert**: `revival/tools/ansify --gate report --dir src/contrib/mit/2rtf`,
   then `rtf2`. Fix what the compiler reports, per the procedure, with
   special care for the LP64 bug classes in the playbook: `int`
   holding a pointer or a `long`, `%d` with `long`, writable string
   literals, K&R declarations of variadic functions, and unprototyped
   functions returning pointers. Do the `malloc`-family grep.
3. **Build and install**: `make install` in each directory, then
   `src/helpindex` (step 5.6). Ask at the gate before anything wider.

## Verify

- Every C file compiles under the strict flags with no errors; list
  remaining warnings by kind.
- **Run them** (headless; both read and write files). Read each
  program's help and man page for usage. Run from the checkout root
  with relative `build/bin/...` paths; set `ANDREWDIR=$PWD/build` if
  they need to find their `.trans` file.
  - **ez → RTF**: convert `rtf2/test.ez`, `test1.ez`, and two or three
    real documents from `build/doc` or `build/help` that use bold,
    italic, headings, lists, indents and an embedded inset. Check each
    output with `textutil -convert txt` (does the text survive?) and
    `textutil -convert html` (do bold, italic and headings survive?).
    Report what is lost, and what happens to an embedded inset.
  - **RTF → ez**: make RTF with `textutil -convert rtf` from a small
    HTML file you write (headings, bold, italic, a list, a font size
    change, non-ASCII characters such as é and —), convert it with
    `rtf2`, and check the `.ez` is a well-formed datastream (balanced
    `\begindata`/`\enddata`, styles defined before use). Also round-trip
    ez → RTF → ez and compare.
  - Run each program under `MallocScribble=1 MallocGuardEdges=1` at
    least once, and with `perl -e 'alarm 30; exec @ARGV'` around every
    run (a hang is a finding).
- **Regression test**: add `revival/tests/rtf-tests`, a shell script in
  the style of `revival/tests/play-tests` (read it), with small
  fixtures you wrote yourself (no personal data, nothing from wdc's
  files), checking the properties above with `textutil` and `grep`.
  It must pass, and skip cleanly with a message if `textutil` is
  missing. Add a section for it to `revival/tests/README.md`.
- Do not launch GUI apps (`ez`, `runapp`). List for wdc the GUI checks:
  opening `rtf2` output in `ez`, and `2rtf` output in TextEdit and, if
  available, Word.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/rtf/` (create it).
- No full build (`make World`, `make dependInstall` at the top).

## STOP

Write `revival/doc/claude-history/rtf-activation-REPORT.md` in the
playbook's report format and `rtf-activation-session.diff` in the tree
root (`fossil diff -N`; `fossil add` any file you create). Include a
**"Notes on these instructions and tools"** section: anything in this
prompt, the playbooks, `ansify` or the docs that was unclear, wrong,
missing or in your way, including any command you were not permitted
to run. Include the playbook's "Suggested runtime checks for wdc", with
exact commands. Then stop and say you have stopped.
