# rtf-styles report

## 1. Status

Stopped at the STOP section. Nothing committed. `rtf-styles-session.diff`
(`fossil diff -N`) is in the tree root. `rtf-tests`: 107 passed, 0 failed
(was 58). Both programs rebuilt and installed with `make install` in
`src/contrib/mit/2rtf` and `src/contrib/mit/rtf2`.

## 2. What was done

Baseline first: `revival/tests/rtf-tests` 58/58; round-trip word retention
(multiset of words, ez -> `2rtf` -> `rtf2`): `build/doc/FAQ.ez` 8454 of 11903
(71%), `build/doc/atk/table.doc` 40 of 529 (7%), `build/help/ez.help` 6331 of
6340 (99%).

Then, in order: `rtf2` paragraph styles and notes; `2rtf` notes, headings and
style sheet; tests; docs. Full list in section 4.

## 3. The four Work items, as they behave now

**1. `rtf2` applies named paragraph styles.**
`R2StyleSheet` now reads each entry whole (including nested groups) and keeps
its `\sN` number, its name and the formatting it carries (`\b \i \fs \f \li \ri`
and alignment). `\sN` (`#pstyle` in `rtf2.trans`, `R2PStyle`) opens the ez style
for N and closes it at `\par`, `\pard`, a new `\sN`, or the end of the group
(`ClosePStyle`, `CloseGroupStyles`, called from `ParseText` as each group
ends), closing any character styles still open inside it first, so output stays
balanced. Mapping, case-insensitive: Title -> `majorheading`; heading 1 ->
`heading`; heading 2 and deeper -> `subheading`; Normal and `\s0` -> no style;
the names `2rtf` writes come back through the `{\*\atkstyle}` note in the entry.
Any other name -> lowercase letters and digits only (digit start gets an `s`
prefix, reserved datastream words get `style` appended), made unique with a
number; the `\define` uses the same name. Mapped headings are not `\define`d
(the template has them). Entries without a number other than Normal, and
`\*`/`\cs`/`\ds`/`\ts`/additive entries (character and table styles), are ignored.
Direct `\b \i` (not `\b0`), `\fs N`, `\f N`, alignment, and `\li`/`\ri` equal to
the entry's own are left out inside a paragraph in that style
(`R2Redundant`, called from `Execute`). I added alignment and indents to the
list because Word writes them too and they would have produced a nested
`\flushleft{`/`\leftindent{`.

**2. `2rtf` writes its notes as ignorable destinations.**
`{\*\atktemplate help}`, `{\*\atkstyle name}`, `{\*\atkstylesheet ...}`
(`2RFunctions.c:578, 958, 980, 1607`, `parse.c:255`). `rtf2` reads them in
`R2Begin` (`R2AtkNote`) and still reads the old `{\v TEMPLATE:}`, `{\v STYLE:}`,
`{\v STYLESHEET:}` forms (`R2Hidden`, which now shares the same code). The
`{\v ...}` hidden text that is real hidden text (annotations, index entries) is
unchanged. `textutil -convert txt` of `2rtf` output shows none of the notes.

**3. `2rtf` names headings the way Word does.**
Every document now has `Title`, `heading 1`, `heading 2` entries (`\s240..242`,
`StdStyleEntries`) with the ez name in an `{\*\atkstyle}` note inside the entry
(`heading 1` also carries `\outlinelevel0`, `heading 2` `\outlinelevel1`). The
built-in `majorheading`, `heading`, `subheading` are now paragraphs in those
styles: `{\s241\b\ql\fi-350 Section One\par}` (direct formatting repeated, as
Word does). Other styles keep their own names, plus an `atkstyle` note. For this
to be valid RTF the style sheet has to be in the header, so `ParseMain` looks
ahead for a `\define` after the datastream header (`StartsWithDefine`): if
none, it writes the standard style sheet itself; if there are defines,
`RStyleMain` writes it with the defined styles after the standard ones. In both
cases the section/pard start (`StartBody`) comes after the style sheet (before,
the style sheet followed `\pard` and defined-style documents had it inside the
body).

**4. Tests**: section 6.

## 3a. Round-trip retention, before and after

| file | before | after |
|---|---|---|
| `build/doc/FAQ.ez` | 8454 / 11903 (71%) | 11746 / 11903 (98%) |
| `build/doc/atk/table.doc` | 40 / 529 (7%) | 499 / 529 (94%) |
| `build/help/ez.help` | 6331 / 6340 (99%) | 6331 / 6340 (99%) |

Old-form RTF (written by the old `2rtf`, kept in scratch) read by the new
`rtf2`: FAQ 98%, table.doc 94%, ez.help 99%.

**The losses were not at the nested style groups.** The cause was `R2Par`
(look-ahead after `\par`): a backslash followed by `\`, `{` or `}` was treated
as a command whose name is empty, which turned `\par\tab \}` into `\par\tab \ }`
and put a bare `}` in the output, ending the document at the first such place
(FAQ.ez: a code sample with `\{` and `\}`). `R2Par` now treats a backslash
before a non-letter as an escaped character. Separately, the old
`{\v STYLE:}` handler skipped the style's expansion with a loop that ate past
`{\b `, and a second loop in `R2StyleSheet` skipped past the end of the style
sheet when whitespace preceded its closing brace. All three are fixed.

Remaining losses (157 words in FAQ, 30 in table.doc, 9 in ez.help): text inside
insets (a `bp` page-break and tables, which `2rtf` writes as raw datastream
text), and a few characters at places not examined (`mmand`, `informati`).

## 4. Files touched

All compile with no errors under the tree's flags (`-std=gnu89
-Werror=implicit-function-declaration -Werror=format ...`); warnings are the
existing `-Wdeprecated-non-prototype` ones (K&R function-pointer calls) and the
`allsys.h` `-Wcomment`, nothing new in the code I added.

- `src/contrib/mit/rtf2/R2Functions.c`: new block before `R2StyleSheet`
  (~lines 770-1390): `PStyleStruct`, `ClosePStyle` (845), `CloseGroupStyles`
  (861), `R2PStyle` (878), `R2Redundant` (904), `WordStyleName`, `MakeEzName`,
  `R2ReadEntry`, `R2StyleEntry` (1038), `R2Template`, `R2StyleNote`,
  `R2SkipExpansion`, `R2OpenStyle`, `R2AtkNote` (1357); `R2StyleSheet` rewritten
  around them; `R2Begin` (352, 375-380) reads the notes and reads the rest of
  a group whose command `Execute` left out; `R2Par` escaped-character fix and
  `ClosePStyle`; `R2Pard`; `R2Hidden` shares the note code; `GetAttr` NULL
  guard on an unknown font number (it dereferenced NULL for `\fN` with no
  `\fonttbl` entry).
- `src/contrib/mit/rtf2/parse.c`: `GroupDepth` counting and group closing in
  `ParseText` (251, 320, 351, 358); `Execute` redundancy and `Skipped` (524).
- `src/contrib/mit/rtf2/rtf2.h`, `main.c`: `FUNCTION_SIZE` 26, `GroupDepth`,
  `Skipped`, prototypes. `rtf2.trans`: `s #pstyle`.
- `src/contrib/mit/2rtf/2RFunctions.c`: notes (578, 958, 980, 1607);
  `StdStyleEntries` (714), `StartBody` (736), `RHeadingPara` (753); the three
  heading handlers (1549-1572); `RStyleMain` (906); `RStyleDefine` writes the
  `atkstyle` note into its entry (800).
- `src/contrib/mit/2rtf/parse.c`: `StartsWithDefine` (107), `ParseMain` header
  (175), unknown-style note (255), `paragraph` flag no longer cleared by a line
  break (219).
- `src/contrib/mit/2rtf/2rtf.h`: style numbers, prototypes. `2rtf.help`, `2rtf.1`:
  the "keep hidden text" rule now names the notes.
- `revival/tests/rtf-tests`, `revival/tests/README.md`.

**Comment check** (committed `f9fc32df8c` vs working copy, `/* */` blocks; `#`
lines for `rtf2.trans` and `rtf-tests`): no original comment lost in any file.
Counts, committed -> now: `2RFunctions.c` 68 -> 72, `2rtf.h` 18 -> 19,
`2rtf/parse.c` 15 -> 17, `R2Functions.c` 66 -> 88, `rtf2/main.c` 13 -> 13,
`rtf2/parse.c` 23 -> 25, `rtf2.h` 17 -> 19, `rtf2.trans` 14 -> 14,
`rtf-tests` 43 -> 65. (My first pass reworded two comments in `R2Begin`; the
check caught it and the originals are back, with the new text as separate
comments.) The comment counting scripts are in scratch.

## 5. Verification

- `rtf-tests`: **107 passed, 0 failed.** It already runs both programs under
  `MallocScribble=1 MallocGuardEdges=1` and a 30 s alarm.
- Extra: `rtf2` on every 23rd truncation of the Word fixture and `2rtf` on every
  7th truncation of a styled ez file, same malloc settings and alarm: no crash,
  no hang, `rtf2` output balanced every time.
- No GUI program was started.

## 6. Tests added (`revival/tests/rtf-tests`, 49 checks)

Word-style fixture (stylesheet with Normal, `heading 1`, `heading 2`, `Title`,
`Block Quote-Note!`, a `\*\cs` character style; paragraphs with the repeated
`\b\f1\fs32`): `\majorheading{`, `\heading{`, `\subheading{`, the custom style
`blockquotenote` defined and applied, no `\bold`/`\bigger` inside a heading,
`\bold{with extra bold}` kept, `\template{default}`, balanced, styles defined
first, every word in order, a truncation inside the style sheet. Old hidden-text
form still read (3 checks). `2rtf` of a styled ez file: notes present as
`{\*\atk...}`, no `\v` notes, `Title;`/`heading 1;`/`heading 2;` in the style
sheet, style sheet before the first `\pard`, headings as `\s241`; `textutil`
text has none of `TEMPLATE STYLE STYLESHEET atkstyle atktemplate` (for the
styled file, the plain fixture, and `build/help/ez.help`); round trip keeps every
word in order and restores `\majorheading`, `\heading`, `\subheading`, both
custom styles and their defines. Retention of FAQ.ez, table.doc, ez.help printed
as `INFO` lines.

## 7. Open questions / surprises

- The `Skipped` flag: `R2Begin` assumed a command that is not NAKED consumes
  its own group, so any command `Execute` left out (`\b0`, and now a repeated
  `\b`) used to leave the group's closing `}` to end the enclosing frame early.
  That is the same family as the end-of-document truncations above.
- `2rtf` has no stylesheet entry for template styles other than the three
  headings (`section`, `chapter`, `quotation`, ... from the template); those
  still come out as direct formatting, `section` and styles written for unknown
  names with an `atkstyle` note, others without. Round trip restores names only
  where there is a note. Not in the task; easy to extend with `StdStyleEntries`.
- Word drops `{\*\atk...}` notes when it saves. Then a round trip uses Word's
  names (Title, heading 1, heading 2 -> the same three ez styles) and the other
  styles' own names, losing only exotic ez style names. Not testable here.
- A `\define` that is not the first thing after the datastream header makes
  `2rtf` write the style sheet late, as before (`StartsWithDefine` only looks
  at the header). In that fallback the standard entries are not repeated.
- The roadmap row for `2rtf`/`rtf2` still says the semantic-styles work is
  next; I did not edit `roadmap.md` (status is yours to update).

## 8. Notes on these instructions and tools

- The prompt was accurate, with one wrong assumption: "Round trips lose text at
  the nested `{{\v STYLE: x}...}` groups". They do not (the `R2Par` escape bug
  does). Measuring before and after, as asked, is what exposed it; I also ran
  the lost-words list (`comm -23`), which is a fast way to locate such a cut.
- The `2rtf` hard-coded heading handlers wrote no style name at all
  (`{\fs32\qc ...}`), so the round trip could not restore `majorheading`
  before; "write them as `Title`..." needed paragraph styles, and the style
  sheet before the body. The prompt's Work item 3 reads as only a renaming.
- `2rtf` refuses to overwrite an existing output file and prints only the
  usage text; I lost a few minutes reading stale output from an earlier run.
  Use fresh output names (`mktemp -d`).
- The Bash tool refused one command (Python heredoc with a long nested heredoc)
  as too complex for bash 3.2; I used the Edit tool instead, as the prompt
  asked. Script files in the scratchpad (`fuzz.sh`, `comments.sh`) ran fine.
- `fossil cat <file> -r <version>` gives the committed version for the comment
  check; worth a line in the playbook.
- No command was denied.

## 9. Suggested runtime checks for wdc

Run from a native Terminal.app, from `/Users/wdc/src/AUIS/trunk`; the scratch
files below are in `/private/tmp/claude-501/s/346965581784/scratchpad/rtf-styles/`
(copy them if that directory is cleared). Do not use real documents with
`ez` saves; these are all read-only or write to `/tmp`.

1. Word-style RTF through `rtf2` into `ez`:
   `build/bin/rtf2 /private/tmp/claude-501/s/346965581784/scratchpad/rtf-styles/word.rtf /tmp/word.ez`
   then `DISPLAY=:0; build/bin/ez /tmp/word.ez` (a Terminal.app command; I
   cannot launch it). Expect: "Word Style Title" as a centred major heading,
   "First Heading" bold, "Second Heading" a subheading, the "Custom styled
   paragraph" in italic and indented, the Style menu listing `blockquotenote`.
2. `2rtf` output of the ez help file in TextEdit:
   `build/bin/2rtf build/help/ez.help /tmp/ez-help.rtf` then
   `open -a TextEdit /tmp/ez-help.rtf`. Expect no "TEMPLATE", "STYLE",
   "STYLESHEET" or "atkstyle" text anywhere (before, TextEdit showed them).
3. The same file in LibreOffice: `open -a LibreOffice /tmp/ez-help.rtf`; open
   the Navigator (F5). `ez.help` has no template headings of its own; for
   headings in the navigator use the styled fixture:
   `build/bin/2rtf /private/tmp/claude-501/s/346965581784/scratchpad/rtf-styles/run.BqMm/styled.ez /tmp/styled.rtf`
   then open `/tmp/styled.rtf` in LibreOffice: "Styled Title" (Title),
   "Part One" (Heading 1), "Part Two" (Heading 2) should appear in the
   Navigator under Headings (Title may not, since it has no outline level).
4. Round trip in `ez`: `build/bin/rtf2 /tmp/styled.rtf /tmp/styled-back.ez` then
   open `/tmp/styled-back.ez`: headings and the two custom styles
   (`custom` italic, `boxnote` bold) as in the original `styled.ez`.
5. Optional, Word (if available): open `/tmp/styled.rtf`; the navigation pane
   should list "Part One" and "Part Two"; save it from Word as RTF, run it
   through `rtf2`, and see that the headings come back as `\heading` and
   `\subheading` (Word's own names).
