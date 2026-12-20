# Task: nested groups and glued parameters in `2rtf`/`rtf2`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`rtf-groups`.

## Background

`2rtf` (ez → RTF) and `rtf2` (RTF → ez), `src/contrib/mit/2rtf` and
`rtf2`. Read `revival/doc/claude-history/rtf-fixes-REPORT.md` first
(its "Left for you" section names these items), then
`rtf-styles-REPORT.md` and the roadmap's `2rtf`, `rtf2` row. The test is
`revival/tests/rtf-tests` (152 checks). The previous session added a
stack of open ez styles in `rtf2/misc.c` (`OpenStyle`, `CloseTo`,
`CloseStyle`), used by `\b0` and the other toggles.

## Work

1. **Nested groups in `rtf2`.** `{\i x {\b y} z}` loses the italic on
   `z`: `ReplaceText` (`rtf2/parse.c`) closes every open style at the
   end of any group. RTF groups save and restore character formatting,
   and Word writes nested groups constantly. At the end of a group,
   close only the styles opened inside that group (record the
   style-stack depth when a group opens, close back to it when it
   closes), so the outer group's styles stay open. Check how this
   interacts with paragraph styles (`\sN`, `ClosePStyle`,
   `CloseGroupStyles` in `R2Functions.c`), `\plain`, `\pard`, `\b0`,
   and `R2Size`'s `\bigger` levels, and keep the output balanced in
   every case, including unbalanced or truncated input.
2. **Glued parameters, writing side (`2rtf`).** `2rtf` writes a
   control word with a numeric parameter directly followed by text
   (`\fs20void`). RTF readers end the parameter at the first non-digit,
   but the safe form, and the one every RTF writer uses, puts a space
   after it (`\fs20 void`); `rtf2` and possibly others lose the word.
   Find every place `2rtf` writes a control word (with or without a
   parameter) that can be followed directly by a letter, a digit or a
   space that belongs to the text, and make it write the delimiting
   space. Remember a space after a control word is consumed by the
   reader, so text that really starts with a space needs it kept too.
3. **Glued parameters, reading side (`rtf2`).** Per the RTF spec a
   control word's parameter ends at the first character that is not a
   digit (or a leading `-`), and only a space delimiter is consumed.
   Make `rtf2` read `\fs20void` as `\fs20` followed by the text
   `void` (`Execute` / `GetInstruction` in `rtf2/parse.c`), so RTF from
   other writers that do this is read correctly too.
4. **`\ulnone`**: add it to `rtf2.trans` (and code if needed) as
   underline off, same as `\ul0`.

## Verify

- Every changed C file compiles under the strict flags; both programs
  rebuilt and installed (`make install` in each).
- Extend `revival/tests/rtf-tests`: `{\i x {\b y} z}` keeps `z` italic;
  three levels of nesting; a group closing inside a paragraph style;
  `\plain` inside a nested group; `\fs20void` read by `rtf2` keeps
  `void`; `2rtf` output has no control word glued to a following
  letter (grep the RTF for `\\[a-z]+-?[0-9]+[a-z]`); `\ulnone`. All
  existing checks must pass; report the count.
- Report round-trip retention for `build/doc/FAQ.ez`,
  `build/doc/atk/table.doc` and `build/help/ez.help` before and after,
  and for each remaining lost word in `table.doc`, say why it is lost.
- **Comments**: no original comment may be lost. Compare comment-line
  counts per changed file against the committed version
  (`fossil cat <file>`), and report them.
- Update `rtf2.help` if behaviour a user sees changed, keep its braces
  balanced, and install it.
- Do not launch GUI apps. List for wdc: a small Word-like RTF with
  nested groups through `rtf2`, opened in `ez`.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/rtf-groups/`
  (create it).
- Edit C files with the Edit tool, one change per call.
- `2rtf` and `rtf2` refuse to overwrite an existing output file: use
  fresh names.
- No full build.

## STOP

Write `revival/doc/claude-history/rtf-groups-REPORT.md` in the
playbook's report format and `rtf-groups-session.diff` in the tree
root (`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section and the playbook's "Suggested runtime checks for wdc"
with exact commands. Then stop and say you have stopped.
