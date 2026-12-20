# rtf-fixes REPORT

## 1. Status

Stopped at the STOP section. Nothing committed. `rtf-fixes-session.diff`
is in the tree root (`fossil diff -N`). Both programs are rebuilt and
installed (`make install` in `src/contrib/mit/2rtf` and `rtf2`), help pages
installed. `revival/tests/rtf-tests`: 152 passed, 0 failed (was 107).

## 2. The six items

1. **Long file names.** `main.c` (both), `FileProcess` and `main`: every
   `strcpy(<buffer>, argv[...])` (the `-t`, `-e`, input and output names:
   `2rtf/main.c:114,124,136,138`, `rtf2/main.c:123,133,145,147`) copied
   into a 255-byte buffer. They now call a new `CopyName()`
   (`misc.c:163`, both) that exits with `File name too long (N characters,
   the limit is 254)`. The derived output name (`name` + `.rtf`/`.ez`,
   appended with `strcat` into the same 255-byte buffer) is checked before
   the append. Found in passing: `input_read_up_to_whitespace` and
   `input_read_up_to_one_of` (`input.c:221,241`, both) stored `n` characters
   and then the NUL, one byte past the buffer; `n-- >= 1` is now `n-- > 1`.
2. **Renaming the output.** `FileProcess`, mode `n` (`2rtf/main.c` near
   line 259, `rtf2/main.c` near 269): `sprintf(instruction, "mv %s %s~"...);
   system(instruction)`. Now `MoveFile()` (`misc.c:178`, both): `rename(2)`,
   and a copy plus `unlink` only when `errno == EXDEV`. A failed move is
   reported and exits. (The old output is kept as `name~` only when the
   program makes the output name; an explicit output name that exists is
   still refused, unchanged.)
3. **Path joining.** Only `2rtf` has it, `SetupEnvironment`
   (`2rtf/main.c:~495-510`; `rtf2`'s copy is commented out). `strcat(wd,
   rootfile)` joined with no `/` (and `getwd` failing gave a NULL `wd`).
   Now `sprintf(fullman, "%s/%s", wd, rootfile)` into a buffer sized for it,
   or `rootfile` alone when `wd` is NULL. `trimroot = &rootfile[roffset(
   rootfile, '/')]` pointed at the `/` itself when there was one, and at the
   empty string when there was none; now `rindex` + 1, or `rootfile`. What
   the joined path is used for: nothing yet. `AddValue("fullmanuscript"...)`
   and `("manuscript"...)` store them in the `Values` list, which no code
   ever reads. The fix is therefore for correctness and to stop the unbounded
   `strcat`; no output changes, so the test can only check that a name with
   no `/` converts.
4. **The `.trans` reader.** `MakeTable` (`2rtf/main.c:~355`, `rtf2/main.c:
   ~366`): the comment-skipping loop `while(ch != '\n' && ch != '\r') ch =
   (char) fgetc(ftrans);` never saw `EOF` (a `char`, 0xFF, never equals
   `'\n'`). It now reads into the `int in`, and stops on `EOF`. The other
   reads in the reader (`input_read_up_to_whitespace`,
   `input_skip_whitespace`) already stop at EOF.
5. **`\b0`, `\i0` in `rtf2`.** `Execute` (`rtf2/parse.c:~530`) closed every
   open style for any environment word with an explicit `0`. `Levels` was
   only a count, so styles could not be told apart. `misc.c` now keeps the
   names of the open styles (`OpenStyle`, `CloseTo`, `CloseStyle`, from
   `misc.c:396`); `ReplaceText` (`parse.c:583`) and `R2Size`
   (`R2Functions.c:1469`) open styles through `OpenStyle`, and `R2Size`
   closes through `CloseTo`. `CloseStyle(tmp->ez.word)` closes the styles
   above the named one, the named one, then opens the ones above again;
   nothing happens if it is not open. It covers every toggle that took the
   old path: `b`, `i`, `ul`/`ulw`/`uld`/`uldb`, `up`, `dn`, and the justification
   words. Output for `{\i italic {\b bold\b0 still italic}}`:
   `\italic{italic \bold{bold}still italic}`.
6. **Inset placeholder in `2rtf`.** `RBegin` (`2rtf/2RFunctions.c`): an
   unknown type (`function == RNOP`, which includes `table`, whose handler
   was commented out) was parsed as text, so its datastream came out.
   Now it writes `{\i [name]}` and `SkipInset()` (line 274) reads to the
   matching `\enddata`, counting nested `\begindata`/`\enddata`, and no
   `IdStack` entry is made. `InsetName()` (line 238) gives `table`,
   `equation` (eq), `raster image`, `image`, `drawing` (zip, figure),
   `animation` (fad), `chart`, `music`, `layout`, else `X inset`. The `\view`
   line was already deleted by the `view @delete` entry; checked in the output.

## 3. Round-trip retention (rtf-tests INFO lines)

| document | before | after |
| --- | --- | --- |
| `build/doc/FAQ.ez` | 11746 of 11903 (98%) | 11746 of 11903 (98%) |
| `build/doc/atk/table.doc` | 499 of 529 (94%) | 499 of 529 (94%) |
| `build/help/ez.help` | 6331 of 6340 (99%) | 6331 of 6340 (99%) |

No change, and the instruction's expectation ("lost words are only those
inside insets") does not hold for these two files: neither contains an inset
that is lost. `table.doc` holds only a `bp` (a page break, converted);
`FAQ.ez` only `bp` and `fnote`. Where the words go:

- `table.doc`, 30 words: 26 are `\fs20void`, `\fs20struct`, `\fs20long`,
  `\fs20char`, `\fs20boolean` in the 2rtf output (2rtf writes a size command
  and the text with no space; `rtf2`'s `Execute` stops at the first non-digit
  after the number and throws the rest of that word away). 3 are the
  datastream ids from the `bp` begin/view lines that the test's word list
  counts as words. 1 is "text" from the `\begindata{text` line.
- `FAQ.ez`: the `\formatnote{...}` text (the machine-type table, "SunOS",
  "Ultrix", ...) is dropped on purpose by the `formatnote @delete` entry in
  `2rtf.trans`; most of the rest are numbers and ids from the datastream
  lines. I did not trace every one of the remaining words.
- Not fixed (outside the six items): an `rtf2` fix would give the text that
  follows a numeric parameter back to the reader (about 26 of the 30
  `table.doc` words); a decision on `formatnote`. Both for wdc.

The placeholder behaviour itself was checked on documents that do have
insets: `build/help/clock.help` (1 `[clock inset]`, 6 `[table]`),
`note.help` and `psinset.help` (3 `[raster image]` each), `build/doc/atk/
fonts.doc` (1 `[table]`); none leaves `begindata`/`enddata`/`\view` in the
RTF.

## 4. Tests

`revival/tests/rtf-tests`: **152 passed, 0 failed** (107 before, 45 added,
none changed). Added checks: 300-character input, output, `-t` and `-e`
names for both programs (exit 1, message, no crash); a 252-character input
name (no room for the extension); input names with spaces, `$` and `;touch
shell-ran` for both programs, second run keeps the old output as `name~`,
and the touched file does not exist (no shell ran); a name with no `/`,
run from its own directory; a `.trans` file ending inside a comment with no
newline, both programs, under the alarm; `{\i italic {\b bold\b0 still
italic}}` giving `\italic{italic \bold{bold}still italic}`; a run of
`\b0`, `\i0`, `\ul0` toggles balanced and keeping the others on; `\b0`
with nothing open; a document with a table (holding an equation and a
raster), an equation and a type with a space in its name: three placeholders,
no datastream text, text around them kept, textutil shows them. Every run
is under `MallocScribble=1 MallocGuardEdges=1` and the 30 second alarm (the
script's existing setting). I did not run the new checks against the old
binaries (not kept), so I have not seen the hang test fail on old code.

## 5. Files touched

All compile with the strict flags (`-std=gnu89 -Werror=implicit-int
-Werror=int-conversion -Werror=incompatible-function-pointer-types
-Werror=implicit-function-declaration -Werror=format`), no new warning
(remaining ones are the known K&R function-pointer calls and the
`main.c:471` local `AddValue()` declaration, which warned before):

- `2rtf/main.c`, `2rtf/misc.c`, `2rtf/2rtf.h`, `2rtf/2RFunctions.c`,
  `2rtf/input.c`, `2rtf/2rtf.help`
- `rtf2/main.c`, `rtf2/misc.c`, `rtf2/rtf2.h`, `rtf2/parse.c`,
  `rtf2/R2Functions.c`, `rtf2/input.c`, `rtf2/rtf2.help`
- `revival/tests/rtf-tests`

Comment check (lines inside or touching a comment, `/*` count; committed
version via `fossil cat -r current`, then now). None went down.

| file | lines before / after | `/*` before / after |
| --- | --- | --- |
| 2rtf/main.c | 121 / 124 | 16 / 19 |
| 2rtf/misc.c | 106 / 111 | 6 / 8 |
| 2rtf/2RFunctions.c | 459 / 476 | 72 / 77 |
| 2rtf/2rtf.h | 75 / 75 | 19 / 19 |
| 2rtf/input.c | 29 / 29 | 13 / 13 |
| rtf2/main.c | 122 / 124 | 13 / 15 |
| rtf2/misc.c | 96 / 121 | 5 / 11 |
| rtf2/parse.c | 160 / 160 | 25 / 25 |
| rtf2/R2Functions.c | 473 / 473 | 90 / 90 |
| rtf2/rtf2.h | 66 / 66 | 19 / 19 |
| rtf2/input.c | 29 / 29 | 13 / 13 |

Two existing comments were reworded because the code they describe changed:
the `\b0` comment in `rtf2/parse.c` Execute and the `RBegin` header comment
in `2rtf/2RFunctions.c` ("process the text normally" is now "write a
placeholder").

Help pages: `2rtf.help`: the Insets paragraph now describes the placeholders;
a new File names paragraph (254-character limit, spaces fine, the old output
kept as `name~` when the program makes the name). `rtf2.help`: new "Turning
styles off" paragraph (`\b0`, `\i0`, `\ul0`) and the same File names
paragraph. Braces balanced (checked), installed to `build/help`.

## 6. Open questions / surprises

- The `\fsNNword` loss in `rtf2` (section 3) is the largest remaining
  word loss in `table.doc`.
- Nested groups: `{\i x {\b y} z}` still loses the italic on `z`, because
  `ReplaceText` closes every open style at the end of any group, not only the
  ones it opened (`\i italic {\b bold} after` gives `\italic{italic \bold{
  bold}} after`). Seen while testing; not in the six items, not changed.
- Words Word writes as `\ulnone` are unknown to `rtf2.trans`.
- The roadmap row for `2rtf`/`rtf2` still says "Embedded insets come out as
  raw datastream text"; it is now stale (I did not edit the roadmap).
- Nothing was launched that is a GUI program.

## Notes on these instructions and tools

- The prompt's expectation for the retention ("words lost should now be only
  those inside insets") is not true of the two named files; they contain no
  lost insets. A short check of what the lost words were (`comm` of the two
  word lists) was needed to say that, and finds more useful work than the
  inset change did for the number.
- Item 3 says "in either program": only `2rtf` has it; `rtf2`'s
  `SetupEnvironment` is commented out. The joined path feeds `Values`, which
  nothing reads, so the item cannot be tested by its output.
- The shell-name test needs a name with no `/` (a `;touch /abs/path` name
  is a path with missing directories); run from the temp directory.
- The playbook's one-command rule and the Edit tool worked as intended; a
  scratch `cc.pl` comment counter was handy and is in the scratchpad
  (`/private/tmp/claude-501/s/346965581784/scratchpad/rtf-fixes/cc.pl`).
  `make install` in each directory rebuilds only what changed; one
  `unistd.h` include was missing in each `misc.c` and the strict flags caught it.
- `build/bin/2rtf` and `rtf2` are not under the GUI deny pattern, so they
  could be run directly for checks.

## Suggested runtime checks for wdc

Both need a file that is not overwritten; use fresh names.

1. 2rtf placeholders, in TextEdit (from the tree root):

       ANDREWDIR=$PWD/build build/bin/2rtf build/help/clock.help /tmp/clock-help.rtf
       open -a TextEdit /tmp/clock-help.rtf

   Expect italic `[clock inset]` and `[table]` where the insets were, and no
   `\begindata`, `\enddata` or `\view` text. (`build/doc/atk/table.doc` has
   no table inset, only a page break; `clock.help` is the better file for
   placeholders. Opening `table.doc` converted the same way is still fine
   for the text.)

2. Bold inside italic through `rtf2`, in `ez`:

       printf '{\\rtf1\\ansi{\\fonttbl\\f0\\fnil Helvetica;}\\f0 {\\i italic {\\b bold\\b0 still italic}} end\\par}\n' > /tmp/toggle.rtf
       ANDREWDIR=$PWD/build build/bin/rtf2 /tmp/toggle.rtf /tmp/toggle.ez
       build/bin/ez /tmp/toggle.ez

   Expect "italic " in italic, "bold" in bold (the file has it as bold only,
   inside the italic group's text), and "still italic" in italic again.
   `/tmp/toggle.ez` should contain `\italic{italic \bold{bold}still italic}`.

3. A name with spaces (the test suite covers this; this is the by-hand
   version). Run from the tree root:

       T=$PWD; cd /tmp; cp "$T/build/help/note.help" "my note \$1.ez"; ANDREWDIR=$T/build $T/build/bin/2rtf "my note \$1.ez"

   Run the last command twice; the second leaves `my note $1.rtf~`.
