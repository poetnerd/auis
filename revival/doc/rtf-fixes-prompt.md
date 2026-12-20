# Task: small fixes in `2rtf`/`rtf2`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`rtf-fixes`.

## Background

`2rtf` (ez → RTF) and `rtf2` (RTF → ez), `src/contrib/mit/2rtf` and
`rtf2`, are built and working. Read
`revival/doc/claude-history/rtf-activation-REPORT.md` (with its
reviewer's notes) and `rtf-styles-REPORT.md` first, and the roadmap's
`2rtf`, `rtf2` row. The regression test is `revival/tests/rtf-tests`
(107 checks). This session fixes six small items those reports left.

## Work

1. **Long file names.** A command-line file name is copied with an
   unbounded `strcpy` into a 255-byte buffer (`main.c` in both). Bound
   every such copy (argv, and any name derived from it) and fail with a
   clear message when a name is too long, instead of overflowing.
2. **Renaming the output.** The output is renamed with an unquoted
   `system("mv ...")`. Replace it with `rename(2)` (falling back to a
   copy only if `rename` fails with `EXDEV`), so names with spaces or
   shell characters work and no shell runs.
3. **Path joining.** `strcat(wd, rootfile)` joins a directory and file
   name without a `/`, and `trimroot` gives an empty name when the path
   has no `/`. Find both (in either program), fix them, and check what
   the joined path is used for.
4. **The `.trans` reader.** A comment that runs to end of file makes
   the translation-table reader loop forever. Make every reading loop
   there stop at EOF.
5. **`\b0` and `\i0` in `rtf2`.** Turning bold or italic off closes
   every open ez style, because ez styles nest and RTF's toggle. Make
   `\b0` close only the bold (and `\i0` only the italic): close the
   styles opened after it, close it, and reopen the ones that were
   still on, so the output stays balanced. Apply the same to `\ul0`
   and any other toggle that currently uses the close-everything path.
6. **Inset placeholder in `2rtf`.** An embedded object (any
   `\begindata{X,...}` whose `X` is not one `2rtf` converts: read the
   code for that list; today `text`, `note`, `fnote`, `bp`, `header`)
   comes out as its raw datastream text. Write a short placeholder
   instead, such as `[table]` or `[raster image]` (one generic form,
   `[X inset]`, with friendlier names for the common ones), in italic,
   and skip the object's data up to its matching `\enddata{X,...}`,
   including nested objects. Remove the matching `\view{...}` line too.
   Report the round-trip retention for `build/doc/atk/table.doc` and
   `build/doc/FAQ.ez` before and after: the words lost should now be
   only those inside insets.

## Verify

- Every changed C file compiles under the strict flags; both programs
  rebuilt and installed (`make install` in each).
- Extend `revival/tests/rtf-tests` with a check for each item: a file
  name of 300 characters (clean failure, no crash), output to a name
  with a space and a `$`, a relative path without `/`, a `.trans` file
  ending inside a comment (with `-t`, under the 30-second alarm),
  `{\i italic {\b bold\b0 still italic}}` keeping the italic, and a
  document with a table, an equation and a nested inset giving
  placeholders and no datastream text. All existing checks must still
  pass; report the count.
- Run each program under `MallocScribble=1 MallocGuardEdges=1` and
  `perl -e 'alarm 30; exec @ARGV'` (the test does this already).
- **Comments**: no original comment may be lost. Compare comment-line
  counts per changed file against the committed version
  (`fossil cat -r current <file>`) before you finish, and report them.
- Update the help pages (`2rtf/2rtf.help`, `rtf2/rtf2.help`, ez
  datastreams with the help template) where behaviour a user sees has
  changed: the placeholder, and file names. Keep their braces balanced
  and install them (`make install` installs them; the help index needs
  no change).
- Do not launch GUI apps. List for wdc the checks: a `2rtf` conversion
  of `build/doc/atk/table.doc` opened in TextEdit (placeholders, no
  datastream text), and a small RTF with bold inside italic through
  `rtf2` opened in `ez`.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/rtf-fixes/`
  (create it).
- Edit C files with the Edit tool, one change per call, not with
  multi-line Python or `sed` scripts.
- `2rtf` and `rtf2` refuse to overwrite an existing output file: use
  fresh names.
- No full build.

## STOP

Write `revival/doc/claude-history/rtf-fixes-REPORT.md` in the
playbook's report format and `rtf-fixes-session.diff` in the tree root
(`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section and the playbook's "Suggested runtime checks for wdc"
with exact commands. Then stop and say you have stopped.
