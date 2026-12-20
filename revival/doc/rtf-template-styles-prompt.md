# Task: ez template styles as RTF named styles

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`rtf-template-styles`.

## Background

`2rtf` (ez → RTF) and `rtf2` (RTF → ez), `src/contrib/mit/2rtf` and
`rtf2`. Read, in order: the roadmap's `2rtf`, `rtf2` row (its "Left"
item 1 is this task), then `revival/doc/claude-history/rtf-styles-REPORT.md`
(how the three headings became Word's Title/heading 1/heading 2 with an
`{\*\atkstyle}` note, `StdStyleEntries`, `RHeadingPara`, and how `rtf2`
maps `\sN` names back), then `rtf-groups-REPORT.md` and
`rtf-fixes-REPORT.md`. The test is `revival/tests/rtf-tests` (188
checks).

ez is semantic markup; RTF's only semantic feature is its stylesheet
of named styles. Today only ez's `majorheading`, `heading` and
`subheading` become named RTF styles. The other styles of ez's default
template (`build/lib/tpls/default.tpl`): `chapter`, `section`,
`subsection`, `paragraph`, `quotation`, `example`, `display`,
`description`, `verbatim`, `caption` and the rest, are written by
their handlers in `2RFunctions.c` (`RChapter`, `RQuotation`, ...) as
direct formatting only. In Word they look right but carry no name, and
a document saved by Word (which drops the `atk` notes) comes back
through `rtf2` without them.

## Work

1. **`2rtf`: a named paragraph style for each paragraph-level template
   style.** For each of `chapter`, `section`, `subsection`,
   `paragraph`, `quotation`, `example`, `display`, `description`,
   `verbatim` and `caption` (check the handlers for the full list and
   which are paragraph-level), write a stylesheet entry under the ez
   name itself, with the formatting its handler writes today and an
   `{\*\atkstyle name}` note, and write the paragraphs that use it as
   paragraphs in that style (`\sN` plus the same direct formatting, the
   way `RHeadingPara` does for the headings). Using the ez name as the
   RTF name means a Word round trip, which drops the notes, still
   brings the name back.
   - Give `chapter`, `section`, `subsection` and `paragraph`
     `\outlinelevel` values so they appear in Word's and LibreOffice's
     navigators. Choose levels that fit with the existing headings
     (Title, heading 1, heading 2) and say why.
   - Write only the entries a document uses, or all of them; choose
     and say why (a short stylesheet is friendlier in Word's style
     list).
   - Character-level template styles (`typewriter`, `sansserif`,
     `bold`, `italic`, `underline`, ...) stay direct formatting.
2. **`rtf2`: bring them back.** A paragraph style named `chapter`,
   `quotation` and so on (case-insensitive, with or without the
   `atkstyle` note) becomes that ez style. Because the default template
   already defines these names, `rtf2` must not write a `\define` for
   them (that would override the template's definition with one
   reconstructed from RTF), as it already does for the three headings.
   Repeated direct formatting inside such a paragraph is dropped, as
   for the headings.
3. **Help pages**: update `2rtf.help` and `rtf2.help` (ez datastreams,
   help template) where they describe styles; keep braces balanced;
   install with `make install`.

## Verify

- Every changed C file compiles under the strict flags; both programs
  rebuilt and installed.
- Extend `revival/tests/rtf-tests`: a fixture using each of these
  styles; `2rtf` output has a stylesheet entry for each style used and
  the paragraphs in that style; a round trip ez → RTF → ez restores
  every style name; the same RTF with every `{\*\atk...}` group removed
  (simulating a save by Word) still restores them; `rtf2` writes no
  `\define` for template names; `textutil -convert txt` shows the text
  and no notes. All existing checks must pass; report the count.
- Round-trip retention for `build/doc/FAQ.ez`, `build/doc/atk/table.doc`
  and `build/help/ez.help`, before and after (it should not drop), and
  the number of distinct ez style names restored in each before and
  after.
- **Comments**: no original comment may be lost; compare comment-line
  counts per changed file against the committed version and report
  them.
- Do not launch GUI apps. List for wdc: the fixture through `2rtf`,
  opened in LibreOffice (Styles sidebar shows the ez names; Navigator
  shows chapter/section headings) and, if available, Word; then saved
  from LibreOffice as RTF and brought back through `rtf2` into `ez`.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/rtf-template-styles/`
  (create it).
- Edit C files with the Edit tool, one change per call.
- `2rtf` and `rtf2` refuse to overwrite an existing output file: use
  fresh names.
- No full build.

## STOP

Write `revival/doc/claude-history/rtf-template-styles-REPORT.md` in the
playbook's report format and `rtf-template-styles-session.diff` in the
tree root (`fossil diff -N`). Include a **"Notes on these instructions
and tools"** section and the playbook's "Suggested runtime checks for
wdc" with exact commands. Then stop and say you have stopped.
