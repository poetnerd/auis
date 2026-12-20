# rtf-template-styles report

## 1. Status

Stopped at the STOP section. Nothing committed. `rtf-template-styles-session.diff`
(`fossil diff -N`) is in the tree root. `revival/tests/rtf-tests`: **327 passed,
0 failed** (was 188). Both programs rebuilt and installed (`make install` in
`src/contrib/mit/2rtf` and `rtf2`, which also installs the help pages). No GUI
program was started.

## 2. What was done

1. Baseline: `rtf-tests` 188/188; retention FAQ 11746, table.doc 525, ez.help 6331
   words; distinct ez style names restored (script `names.sh` in scratch).
2. `2rtf`: table of the ten template paragraph styles, style sheet entries,
   one shared paragraph writer, scan for used styles, suppression of duplicate
   `\define` entries.
3. `rtf2`: the ten names map to ez styles with or without the note.
4. Tests, help pages, comment check, fuzz on truncations.

## 3. Findings and design

**Files and lines.**

- `src/contrib/mit/2rtf/2RFunctions.c`: `ParaStart` (811); `TplStyles` table
  (831-850, name, alignment, font-size bump, bold, italic, indents, fixed font,
  outline level); `TplProps` (862); `ScanTemplateStyles` (888); `TemplateName`
  (941); `StdStyleEntries` (964) now writes an entry `{\sN{\*\atkstyle name}props
  [\outlinelevelL] \sbasedon0\snext0 name;}` for each used template style;
  `RHeadingPara` (1019) now also handles a region whose text ends its own
  paragraph and records `ParaStart`; new `RTplPara` (1063); `RStyleDefine`
  (~1100) writes the entry of a template name to a scratch file; the ten
  handlers `RChapter` ... `RVerbatim` (1891-) are now one line each calling
  `RTplPara`.
- `src/contrib/mit/2rtf/2rtf.h`: `TPL_STYLE_BASE` 250 (styles are 250..259),
  prototypes, `ParaStart`.
- `src/contrib/mit/2rtf/parse.c:176`: `ScanTemplateStyles()` in `ParseMain`.
- `src/contrib/mit/2rtf/misc.c:~285-294`: `Newlines()` repeats `\sN props` after
  the `\par` of a blank line inside a style region (unless the region ends next).
- `src/contrib/mit/rtf2/R2Functions.c`: `TemplateStyleName` (971);
  `WordStyleName` (1003) maps the thirteen names; `R2StyleEntry` (1242) treats a
  note naming one of them as built in (no `\define`).
- `2rtf.help`, `rtf2.help`: a "Template styles" paragraph and a sentence on the
  names.
- `revival/tests/rtf-tests`: new section "template paragraph styles".

**Outline levels** (Title has none, as before; heading 1 = 0, heading 2 = 1):
chapter 0, section 1, subsection 2, paragraph 3. Reason: the four are ez's own
document hierarchy (chapter > section > subsection > run-in paragraph head,
shown by decreasing size and bold/italic in the template); they continue the
numbering already used for the two headings. A document normally uses one family
(headings or chapters), so sharing level 0/1 with heading 1/2 gives the right
nesting for either; a document that mixes them gets them interleaved, which I
judged better than pushing chapter below the headings (chapter is bigger than
heading in the template). Caption, quotation, description, example, display and
verbatim have no outline level (body-like regions, not headings).

**Stylesheet choice: only the styles a document uses.** The style sheet has to
precede the text, so `ScanTemplateStyles` reads the whole input first (a
case-insensitive search for `\name`, which over-matches harmlessly; if the
input cannot be re-read, all ten count as used) and rewinds. This keeps Word's
style list short (a typical document uses two or three). Cost: one extra read of
the input; input is held in memory.

**Duplicate-name fix.** ez documents that use a template style normally `\define`
it in the header. `RStyleDefine` would then write a second entry with the same
name. For the thirteen template names (ten new, three headings) the define is
read as before but its entry goes to a `tmpfile()`; the document gets exactly one
entry per name. Before this, a document with `\define{heading ...}` got an extra
unused `heading` entry; that is gone as well.

**Paragraph writing.** A template style is written as `{\s255\i\li720\ri720 text\par}`
(same direct formatting as the old handler, so appearance is unchanged and a
reader that ignores `\s` still looks right). A multi-paragraph quotation repeats
`\sN props` after each `\par` inside the group, because `rtf2` ends a paragraph
style at `\par` (as Word does for its own files); the last `\par` before the
closing brace gets no repeat.

**`rtf2` mapping of names.**
- With the `{\*\atkstyle name}` note: the note is the ez name; if it is one of the
  thirteen (`majorheading heading subheading chapter section subsection paragraph
  caption quotation description example display verbatim`) the style is built in,
  so no `\define` is written (as for the three headings before).
- Without notes (Word save): `WordStyleName` lowercases the RTF name; `Title` ->
  `majorheading`, `heading N` -> `heading`/`subheading`, and any of the ten names
  in any case -> that ez style, also not defined. Anything else is a custom style
  as before. `Chapter`, `QUOTATION` etc. are tested.
- Repeated direct formatting inside such a paragraph is dropped by the existing
  `R2Redundant` (bold, italic, size, font, alignment, `\li`, `\ri`).
- With the note, `{\*\atkstylesheet}` still replays the document's own ez
  `\define`s verbatim (original definitions, not reconstructed from RTF); that is
  by design and is why the "no `\define`" tests run on the Word-style copy for
  documents that define the styles.

## 3a. Retention and style names, before and after

Words kept by `ez -> 2rtf -> rtf2` (from `rtf-tests`, INFO lines):

| file | before | after |
|---|---|---|
| FAQ.ez | 11746 / 11903 (98%) | 11749 / 11903 (98%) |
| table.doc | 525 / 529 (99%) | 525 / 529 (99%) |
| ez.help | 6331 / 6340 (99%) | 6331 / 6340 (99%) |

No drop. Distinct ez style names (`\name{` forms other than datastream words), of
the original's names how many come back, with the 2rtf notes / with all
`{\*\atk...}` groups removed:

| file | original names | before: notes / no notes | after: notes / no notes |
|---|---|---|---|
| FAQ.ez | 20 | 14 / 12 | 17 / 16 |
| table.doc | 7 | 6 / 2 | 7 / 4 |
| ez.help | 11 | 7 / 5 | 9 / 8 |

(Raw distinct counts in the output, before/after, notes then no-notes: FAQ 16/14
-> 19/18, table.doc 9/6 -> 8/7, ez.help 10/8 -> 10/9; the table.doc raw count
falls because stray `bigger`/`flushleft` no longer appear. The ones that still
do not come back: `formatnote` (dropped on purpose), `typewriter`, `indent`,
`center`/`flush*` variants that rtf2 re-expresses, and inline names that are
direct formatting.)

## 4. Files touched

All compile under the tree's flags (`-std=gnu89 -Werror=implicit-function-declaration
-Werror=format ...`, `make install` output): errors none; warnings only the
existing `-Wdeprecated-non-prototype` ones (K&R function-pointer calls, lines 380
and 1467 of `2RFunctions.c`, `parse.c`) and `allsys.h` `-Wcomment`, none in new code.

`2RFunctions.c`, `2rtf.h`, `misc.c`, `parse.c`, `R2Functions.c`, `2rtf.help`,
`rtf2.help`, `rtf-tests`. Not touched: `2rtf.trans`, `2rtf.1` (the trans table
already routes all ten names to handlers).

**Comment check** (committed version via `fossil cat` against the working copy;
`/* */` blocks, compared as text, not just counted; `#` lines for `rtf-tests`).
Committed -> now, lost: `2RFunctions.c` 78 -> 88, 0; `2rtf.h` 19 -> 20, 0;
`misc.c` 8 -> 9, 0; `parse.c` 19 -> 19, 0; `R2Functions.c` 93 -> 95, 0;
`rtf-tests` 99 -> 114 `#` lines, 0 distinct lines lost. The check caught that I
first reworded the `WordStyleName` comment; the original is back and the new text
is a separate comment. The two `.help` files have no comments; I added text only.

## 5. Verification

- `rtf-tests`: **327 passed, 0 failed** (139 new checks). They cover, for a
  fixture using all ten styles: an entry with `\sN` and the `atkstyle` note for
  each, named by the ez name; each paragraph in its style; outline levels
  0..3 for chapter..paragraph and none for the rest; style sheet before the text;
  second paragraph of a quotation repeats the style; balanced; `textutil -convert
  txt` shows the text and none of `TEMPLATE STYLE STYLESHEET atkstyle atktemplate
  outlinelevel`; a round trip restores each of the ten names around its text, same
  words in order, styles built in, no `\define` of any of the thirteen names, no
  direct formatting inside a chapter; the same with every `{\*\atk...}` group
  removed (Word simulation); a document that defines chapter/quotation/example and
  a custom style and uses only chapter, quotation: one entry per name, none for
  example/caption/..., custom keeps its entry, round trip restores, and the
  Word-simulated copy has no `\define` for the template names while still
  defining `custom` from the RTF; Word-written RTF with `Chapter`, `QUOTATION`,
  `Section`, `Caption` and repeated direct formatting: names restored, repeats
  dropped, real inner bold kept, nothing defined, balanced.
- The old 188 checks pass unchanged.
- Extra: `2rtf` then `rtf2` on every 7th truncation of the fixture
  (`MallocScribble=1 MallocGuardEdges=1`, 20 s alarm): no crash, no hang. A
  truncation inside an unfinished `\section{Secti` makes `2rtf` exit 1 with
  "Unexpected end of input" and write `\'ff` garbage with unbalanced braces. That
  is **existing** behaviour: a binary built from the committed sources does the
  same (brace depth 2), as it does inside a heading. `rtf2` copes with it.

## 6. Open questions / surprises

- The unbalanced output for input truncated inside a style command (above) is
  pre-existing and not fixed here; the fix would be to stop `ParseText` at EOF
  instead of writing `0xFF`.
- A style `\define`d by the document but with different formatting from the
  template is still written by its handler with the template's formatting
  (`2rtf` never used the document's own definition for these names). Unchanged.
- Word's own built-in style named `Caption` is the same name as the ez style, so
  a Word document with a `Caption` style now comes back as `\caption`. Intended.
- Word may re-use a custom style named `chapter` etc. with its own metrics; not
  testable here (see section 8).
- The roadmap row for `2rtf`/`rtf2` still lists this work under "Left" item 1; I
  did not edit `roadmap.md`.

## 7. Notes on these instructions and tools

- The prompt was accurate and complete. Two decisions it left open were
  noticeable: "only used entries, or all" forces a pre-scan because the style
  sheet precedes the body; and ez documents that `\define` template styles in
  their header make a duplicate entry unless the define is suppressed. The prompt
  does not mention the second one; I found it only by writing the test fixture
  with defines as ez really saves them.
- "`rtf2` must not write a `\define` for them" is true for conversions from
  RTF; with the `atkstylesheet` note the document's own defines are replayed
  verbatim. I read the requirement as the first and tested the Word-simulated copy
  for it.
- The playbook's one-command-per-change rule was followed for edits and builds;
  read-only pipelines were useful (retention and comment counts). A Python heredoc
  that rewrites a test file is a change, but the Edit tool cannot append a 190-line
  block cheaply; I used one `python3` heredoc for `rtf-tests` (two times) and say
  so here.
- `fossil cat <path>` must be run with a path relative to the checkout root (from
  a subdirectory it doubles the prefix); useful for the comment check and for
  building the committed `2rtf` to compare behaviour.
- `2rtf` exits 1 for truncated input but 0 otherwise, and prints the usage text
  only when the output file exists; I used fresh names.
- No command was denied.

## 8. Suggested runtime checks for wdc

From `/Users/wdc/src/AUIS/trunk`, in Terminal.app. Scratch files live in
`/private/tmp/claude-501/s/346965581784/scratchpad/rtf-template-styles/`
(`tpl.ez` uses all ten styles; copy it if the directory is cleared). All write
to `/tmp` only; no saves against real documents.

1. Make the RTF:
   `build/bin/2rtf /private/tmp/claude-501/s/346965581784/scratchpad/rtf-template-styles/tpl.ez /tmp/tpl-styles.rtf`
2. LibreOffice: `open -a LibreOffice /tmp/tpl-styles.rtf`. In the Styles sidebar
   (F11, paragraph styles, "All styles") expect `chapter`, `section`,
   `subsection`, `paragraph`, `caption`, `quotation`, `description`, `example`,
   `display`, `verbatim` plus Title/heading 1/heading 2. Navigator (F5): under
   Headings, "Chapter Heading One" (level 1), "Section Heading One" (2),
   "Subsection Heading One" (3), "Paragraph Heading One" (4). Click a quotation
   line: the style box should read `quotation` (both quotation paragraphs).
3. Word, if available: `open -a "Microsoft Word" /tmp/tpl-styles.rtf`; the
   navigation pane should list the same four headings; the Styles pane shows
   the ten names.
4. Save from LibreOffice as RTF (File > Save As, type "Rich Text (.rtf)") to
   `/tmp/tpl-lo.rtf`, then:
   `build/bin/rtf2 /tmp/tpl-lo.rtf /tmp/tpl-lo.ez` and
   `DISPLAY=:0; build/bin/ez /tmp/tpl-lo.ez`.
   Expect each paragraph back in its style (Style menu, or the same look as
   `build/bin/rtf2 /tmp/tpl-styles.rtf /tmp/tpl-direct.ez` opened in ez). If
   LibreOffice drops the `{\*\atk...}` notes, the names should still come back
   (this is the case the work is for); check that no `\define{chapter` exists:
   `grep -a 'define{chapter' /tmp/tpl-lo.ez` prints nothing.
5. Round trip of the unchanged RTF, for comparison:
   `build/bin/rtf2 /tmp/tpl-styles.rtf /tmp/tpl-back.ez` then `DISPLAY=:0; build/bin/ez /tmp/tpl-back.ez`
   (ez's own `chapter` look, the quotation in italic, indented, two quotation
   regions).
6. Optional, real document: `build/bin/2rtf build/doc/atk/table.doc /tmp/table-styles.rtf`
   and open it in LibreOffice; "chapter" and "section" entries and Navigator
   headings.
