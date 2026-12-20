# rtf-groups REPORT

## 1. Status

Stopped at the STOP section. Nothing committed. `rtf-groups-session.diff` is
in the tree root (`fossil diff -N`; no new files). Both programs rebuilt and
installed (`make install` in `src/contrib/mit/2rtf` and `rtf2`), `rtf2.help`
installed. `revival/tests/rtf-tests`: 180 passed, 0 failed (was 152).

## 2. The four items

1. **Nested groups in `rtf2`.** `ReplaceText` (`rtf2/parse.c`, the `else`
   branch near line 595) ended every environment word with `CloseBraces()`,
   which closes all open styles, so the first group to end closed the outer
   group's styles too. `R2Size` (`R2Functions.c:1456`) had the same shape
   (`CloseTo(save)` with `save` a bare count, wrong once a `\b0` inside had
   removed a style below it). Fix: `SaveStyles`/`RestoreStyles` (`misc.c`, after
   `CloseStyle`; struct `STYLESAVE` in `rtf2.h`). A group's start records the
   names of the open styles and `FontSize`; its end closes back to the
   longest common prefix and reopens the recorded ones that are missing.
   Used at three places: the `{` branch of `ParseText` (around `R2Begin()`,
   which is where `\plain` and `\b0`, run before any group text is read,
   are still inside the group), `ReplaceText`, and `R2Size`. So `\plain` in
   a nested group and `\b0` of an outer style both end with the group:
   `{\i x {\plain y} z}` gives `\italic{x }y\italic{ z}`; `{\b x {\i y \b0 z} w}`
   gives `\bold{x \italic{y }}\italic{z}\bold{ w}`. Paragraph styles:
   `CloseGroupStyles` still closes a paragraph style opened inside the group
   (it closes the character styles first), then the restore reopens the outer
   ones; `\par` inside a group likewise. Balanced in all cases tried,
   including truncated input (`{\i a {\b b {\ul c` ends balanced) and an
   extra `}` at the top. Two more fixes found on the way:
   - `Execute` (`parse.c:~600`): `Skipped` was left at 1 by a `\b0` inside a
     group, so `R2Begin` read on past the group's own end and swallowed the
     next `}` (this is why `\par` ended up inside the italic once the first
     fix was in). `Execute` now clears it after a non-naked command has read
     its group. The quoted-character path also falls off the end of `Execute`
     with no return value; it now returns `CONTINUE`.
   - At the end of the file (`ParseText`, both `tofind == EOF` exits) the
     remaining character styles are closed (`CloseBraces()`).
   Behaviour change to know: `R2Size` formerly kept a size change smaller
   than 4 half-points after its group (`FontSize` stayed at the new value);
   the size is now restored with the group, as RTF says. The first test
   fixture `{\i italic {\b bold\b0 still italic}}` still gives the old
   expected output.
2. **Glued parameters, `2rtf`.** Reviewed every write of a control word in
   `2RFunctions.c`, `parse.c`, `misc.c`, `main.c`. Words with parameters
   already end with a space, or with a `\`, `}` or `;`, or a space is written
   after the loop that follows (`RStyleApply`). The one site without it:
   `RSFontSize` (`2RFunctions.c:1516`), `sprintf(tmp->string..., "\\fs%d",
   numdel)`, a style's expansion that is written in front of the text by
   `RStyleApply`. Now `"\\fs%d "`. The text that follows keeps its own
   leading space (`\fs40  1990`, fixture in the tests). All 207 `.help`,
   `.doc`, `.ez` files under `build/help` and `build/doc` converted before and
   after: 38+ glued instances in the old output, none now, and only 3 of the
   207 outputs differ.
3. **Glued parameters, `rtf2`.** `GetInstruction` (`parse.c:~452`) read up
   to the next space, so `\fs20void` was one word and `Execute` dropped
   `void`. It now reads the letters, then an optional `-` and digits, and
   stops; it consumes only a space after that, not a tab or newline (newline
   is skipped later as before); a non-letter after the backslash is a one
   character control symbol. `\fs20void` gives the size and `void`. Needed
   follow-on: with `\u233?` the `?` used to be eaten as part of the word; now
   `R2Unicode` (`R2Functions.c:261`) skips the one stand-in character that
   follows the number (and `\'hh`), also after `\u233 ?`, which printed a
   stray `?` before.
4. **`\ulnone`.** `rtf2.trans` has `ulnone underline`; `Execute` treats
   `ulnone` as `\ul0` (`parse.c`, before the zero-parameter block), which
   closes the underline only. `rtf2.styles` now says "acts like ul0".

## 3. Round-trip retention (INFO lines of `rtf-tests`)

| document | before | after |
| --- | --- | --- |
| `build/doc/FAQ.ez` | 11746 of 11903 (98%) | 11746 of 11903 (98%) |
| `build/doc/atk/table.doc` | 499 of 529 (94%) | 525 of 529 (99%) |
| `build/help/ez.help` | 6331 of 6340 (99%) | 6331 of 6340 (99%) |

The 26 `\fs20void`-type words in `table.doc` came back. The 4 left in
`table.doc` are all datastream numbers the test's word list counts, none is
text: `343` (the view id of the `bp` view line), `537558784` (the `bp` id), and
`text` and `538614896` (the closing `\enddata{text,538614896}` is not at the
start of a line, so the test does not strip it; the converted file has the id
20001). `FAQ.ez` and `ez.help` did not change: their losses are the
`\formatnote` text dropped on purpose and ids (from the previous report;
I did not trace the rest).

## 4. Tests

`revival/tests/rtf-tests`: **180 passed, 0 failed** (152 before; 28 added,
none changed). Added: `{\i x {\b y} z}` keeps `z` italic; three levels;
`\plain` in a nested group; `\b0` in a nested group does not reach the outer
bold; truncated nested groups balanced; groups in groups with a size;
a group closing inside a paragraph style (stylesheet fixture, balanced and
well formed); `\fs20void`, `\b0text`, `\fs-20y`, `\i0 1990`, `\u233?x`;
`\ulnone`; `2rtf` size style: `\fs40 void`, a leading space of the text kept,
no glued word in the fixture or in the whole `table.doc` output (grep
`\\[a-z]+-?[0-9]+[a-z]`); round trip keeps the sized word. I did not run the
new checks against the old binaries (not kept), except that the `z`-italic
case and the glued words are the bugs the previous report saw by hand.

The "Permission denied" lines the suite prints at line 461 (the
`.cut.trans` redirections) were there before this session.

## 5. Files touched

Compile: all with the strict flags (`-std=gnu89 -Werror=implicit-int
-Werror=int-conversion -Werror=incompatible-function-pointer-types
-Werror=implicit-function-declaration -Werror=format`), no new warning (the
two `parse.c` warnings are the K&R `tmp->ez.fun(...)` calls, as before).

- `rtf2/parse.c`, `rtf2/misc.c`, `rtf2/rtf2.h`, `rtf2/R2Functions.c`,
  `rtf2/rtf2.trans`, `rtf2/rtf2.styles`, `rtf2/rtf2.help`
- `2rtf/2RFunctions.c`
- `revival/tests/rtf-tests`

Comment check (`/*` openers, comment-touching lines; committed version via
`fossil cat`, then now; `#` lines for the script and trans file). None went
down:

| file | lines before / after | openers before / after |
| --- | --- | --- |
| rtf2/parse.c | 160 / 170 | 25 / 30 |
| rtf2/misc.c | 121 / 136 | 11 / 13 |
| rtf2/R2Functions.c | 473 / 476 | 90 / 92 |
| rtf2/rtf2.h | 66 / 67 | 19 / 20 |
| 2rtf/2RFunctions.c | 476 / 476 | 77 / 77 |
| revival/tests/rtf-tests (`#` lines) | 88 / 94 | |
| rtf2/rtf2.trans (`#` lines) | 14 / 14 | |

No existing comment was reworded or removed.

Help pages: `rtf2.help` gets two paragraphs, "Groups" (nested groups restore
the formatting, `\plain` ends with its group, an open group at end of file is
closed) and "Parameters" (a number ends at the first non-digit, `\fs20void`),
and "`\ulnone` is the same as `\ul0`" in "Turning styles off". Braces are
written `\{` `\}`; the file is balanced (checked) and installed to
`build/help`. `2rtf.help` unchanged (nothing a user sees, apart from the
better round trip).

## 6. Open questions / surprises

- `GetInstruction` allocates a 255-byte buffer on every call and the callers
  copy it and never free it (both programs, existing): a leak per control
  word. Not changed.
- `R2Begin` still exits with status 1 on a `{` at the very end of the file
  (`R2Functions.c:341`); the output is rebalanced by `RebalanceFile`.
- Tab after a control word is no longer swallowed as a delimiter (RTF says
  only a space is); Word does not write one.
- The tool harness turns a four-digit `\uNNNN` in a command line or a
  parameter into the character; the new tests use `\u233`.

## Notes on these instructions and tools

- The prompt names `ReplaceText` as the culprit; true, but `R2Size`'s
  `CloseTo(save)` and, more important, `R2Begin` being called with the
  `\plain` already run (so a snapshot taken in `ReplaceText` is too late)
  meant the snapshot belongs at the `{`. A one-line "close to the saved
  depth" would have passed the first example and failed `\plain`.
- The prompt's grep for glued words only finds words with a parameter. A
  word without one (`\par` then text) cannot be told from a longer word by a
  grep; I checked the writers by reading them instead (list in item 2).
- The second fix (`Skipped` stale) was a real latent bug that the old
  close-everything behaviour hid; any change to group handling should rerun
  the `\b0` test first.
- The playbook's one-command rule, Edit tool and `make install` per
  directory worked as intended. Edit failed twice on tab/space mixes in
  `parse.c` (the file mixes both); `od -c` on the three lines showed it.
- `build/bin/2rtf` and `rtf2` are not under the GUI deny pattern and ran
  directly. The previous scratch `cc.pl` comment counter was reused.

## Suggested runtime checks for wdc

Fresh output names each time. From the tree root:

1. Word-like RTF with nested groups, through `rtf2`, opened in `ez`:

       cat > /tmp/nested.rtf <<'EOF'
       {\rtf1\ansi\deff0{\fonttbl{\f0\froman Times New Roman;}}
       \pard\plain {\i italic {\b bold {\ul underline} bold} italic} plain\par
       \pard\plain {\b outer bold {\i bold italic \b0 italic only} bold again}\par
       \pard\plain {\i keep {\plain plain} italic again}\par
       \pard\plain size \fs40big\fs20 small, \fs20void kept, \ul under\ulnone  not\par
       }
       EOF
       ANDREWDIR=$PWD/build build/bin/rtf2 /tmp/nested.rtf /tmp/nested.ez
       build/bin/ez /tmp/nested.ez

   Expect: line 1 italic, "bold" bold italic, "underline" underlined, the
   rest of the line italic, " plain" roman. Line 2: "italic only" italic and
   not bold, "bold again" bold. Line 3: "plain" roman, the rest italic.
   Line 4: the word "void" is present, "under" underlined, "not" not.

2. `2rtf` with a sized style (no GUI):

       ANDREWDIR=$PWD/build build/bin/2rtf build/doc/atk/table.doc /tmp/table-doc.rtf
       grep -a -c -E '\\[a-z]+-?[0-9]+[a-z]' /tmp/table-doc.rtf

   Expect `0`; then `open -a TextEdit /tmp/table-doc.rtf` shows the 10-point
   code words ("void", "struct", "long") in the program listings.

## Reviewer's notes (2026-12-19)

- The two "Permission denied" lines in the suite were not old noise: the
  `.trans`-ending-in-a-comment check copied the read-only installed table,
  so its append failed and the check tested nothing. Fixed (`chmod u+w`).
- `R2Begin` at end of file after `{` now warns and returns instead of
  `exit(1)`; the caller's end-of-file path closes the styles. Three checks
  added: 183 in all.

