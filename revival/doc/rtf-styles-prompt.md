# Task: semantic styles and hidden notes in `2rtf`/`rtf2`

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`rtf-styles`.

## Why

`2rtf` (ez → RTF) and `rtf2` (RTF → ez), `src/contrib/mit/2rtf` and
`rtf2`, are built and working since 2026-12-19; read
`revival/doc/claude-history/rtf-activation-REPORT.md` (including the
reviewer's notes) and the roadmap's `2rtf`, `rtf2` row first. They were
written in 1994 for basic interchange with Microsoft Word, whose own
format was then proprietary; RTF was the only common language.

ez is semantic markup (`heading`, `quotation`); RTF is mostly
presentational (`\b\fs48`). RTF's one semantic feature is its
stylesheet of named paragraph styles: `{\stylesheet{\s1 ... heading 1;}}`
declares a style, and `\s1` after `\pard` marks a paragraph with it.
Word writes its built-in Title and Heading 1-3 this way. This session
makes both programs use that feature, and stops `2rtf`'s private notes
from showing in readers that ignore hidden text.

**Do not** map font sizes to headings: guessing semantics from
appearance is wrong for a semantic system. RTF that carries only sizes
(as TextEdit writes) keeps today's stacked `\bigger`.

## What is known

- `rtf2`'s `R2StyleSheet` (`R2Functions.c`) reads the stylesheet and
  writes an ez `\define{name ...}` per entry, but `\s` is `#nop` in
  `rtf2.trans`, so no paragraph is ever wrapped in its style. Names
  with spaces ("heading 1") are not valid-looking ez style names.
- `2rtf` writes each ez style into an RTF stylesheet as a named style
  (`{\s%d name}`, `2RFunctions.c` near line 721) and also stores
  template, style and stylesheet information as hidden text
  (`{\v TEMPLATE: help}`, `{{\v STYLE: x}...}`, `{\v STYLESHEET...}`).
  Word and LibreOffice hide `\v` text; TextEdit shows it.
- `rtf2` reads those `\v` notes back (`R2Hidden`) to restore the
  template and styles. Round trips lose text at the nested
  `{{\v STYLE: x}...}` groups (`FAQ.ez` keeps 70%, `table.doc` 7%).
- ez's default template (`build/lib/tpls/default.tpl`) defines
  `majorheading`, `heading`, `subheading`, `chapter`, `section`,
  `subsection`, `quotation`, `example` and others.
- `revival/tests/rtf-tests` (58 checks) is the regression test.

## Work

1. **`rtf2` applies named paragraph styles.** Remember each stylesheet
   entry's number and name. On `\sN` in a paragraph, open the ez style
   for N and close it at the end of that paragraph (`\par`, `\pard`, a
   new `\sN`, or the end of the group), keeping the output balanced.
   - Map Word's standard names, case-insensitive: Title → `majorheading`,
     Heading 1 → `heading`, Heading 2 → `subheading`, Heading 3 and
     deeper → `subheading`; and the names `2rtf` writes (step 3) back
     to the ez names they came from. Map `Normal` (and `\s0`) to no
     style.
   - Any other name becomes an ez style name: lowercase, spaces and
     punctuation removed, made unique; its `\define` uses that same
     name.
   - Direct formatting inside a mapped heading that only repeats what
     the style says (Word writes `\s1\b\fs32` before heading text)
     should not add `\bold{\bigger{...}}` inside `\heading{...}`. Drop
     `\b`, `\i`, `\fs` and `\f` changes that match the stylesheet
     entry's own attributes for that paragraph; keep ones that differ.
2. **`2rtf` writes its notes as ignorable destinations.** RTF readers
   must skip any `{\*\word ...}` group they don't know. Write
   `{\*\atktemplate help}`, `{\*\atkstyle name}` and the stylesheet
   note the same way, instead of `\v` text. `rtf2` reads the new form,
   and still reads the old `\v` form (files written before this
   change). The aim is that TextEdit, Word and LibreOffice all show
   none of it, and that the round-trip losses at the nested style
   groups go away; measure them before and after.
3. **`2rtf` names headings the way Word does.** In the stylesheet it
   writes, ez `majorheading`, `heading`, `subheading` become "Title",
   "heading 1", "heading 2" (Word's built-in names, recognised by
   Word's navigation pane and by LibreOffice), with the ez name kept in
   an `{\*\atkstyle ...}` note so `rtf2` restores exactly the ez name.
   Other ez styles keep their own names.
4. **Tests** (extend `revival/tests/rtf-tests`, same style):
   - A hand-written fixture in Word's style: a stylesheet with Normal,
     Title, heading 1, heading 2 and one custom name with a space,
     paragraphs using `\sN` with the repeated direct formatting Word
     writes. Check `rtf2` gives `\majorheading{`, `\heading{`,
     `\subheading{`, the custom style defined and applied, no
     `\bold{\bigger` inside a heading, and a balanced datastream with
     `\template{default}`.
   - `textutil -convert txt` of `2rtf` output contains none of
     `TEMPLATE`, `STYLE`, `STYLESHEET`, `atkstyle`.
   - Round trip ez → RTF → ez of a fixture with headings and a
     custom-styled region keeps every word in order and restores the ez
     style names.
   - Round-trip word retention for `build/doc/FAQ.ez` or a similar
     installed document as a reported number (not a pass/fail check,
     unless it reaches 100%).
   - Update the test's header comment and `revival/tests/README.md`.

## Verify

- Every changed C file compiles under the strict flags; both programs
  rebuilt and installed (`make install` in each).
- `rtf-tests` passes; report the count.
- Run each program under `MallocScribble=1 MallocGuardEdges=1` and
  `perl -e 'alarm 30; exec @ARGV'`.
- **Comments**: no original comment may be lost. Compare comment-line
  counts per file against the committed version before you finish.
- Do not launch GUI apps. List for wdc the checks: a Word-style RTF
  (write one to the scratch directory) through `rtf2` opened in `ez`;
  `2rtf` output of `build/help/ez.help` in TextEdit (no notes visible)
  and in LibreOffice (headings in its navigator).

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/rtf-styles/`
  (create it).
- Edit C files with the Edit tool, one change per call, not with
  multi-line Python or `sed` scripts (the previous session's script
  duplicated half a file).
- No full build.

## STOP

Write `revival/doc/claude-history/rtf-styles-REPORT.md` in the
playbook's report format and `rtf-styles-session.diff` in the tree root
(`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section and the playbook's "Suggested runtime checks for wdc"
with exact commands. Then stop and say you have stopped.
