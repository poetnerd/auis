# revival-rewrite report

## 1. Status

Stopped at Gate 2 (2026-12-31). Sections 2-5 below record Gate 1.

## Gate 2

- `revival.md`: 866 lines (was 1,919); "Old bugs" 433 lines, 54 entries.
- Titles as wdc decided. Ness title: "Ness could not compile or run
  scripts on 64-bit" (changelog, 2026-12-17 "Ness built", Gate 3).
- "Array overruns in fad's reader hid its labels" is used as decided, but
  is not literally true: screen clipping hid the labels, the overruns are
  separate. Suggested: "Array overruns in fad's reader, and two hidden
  labels".
- Checked against `b28115fb2e`: zoom (both faults), GIF (double close,
  local colormap), "go to end" (`textview__Visible`, `BackSpace`),
  launcher (both), paging double count, page-up and endzone shortcuts,
  first-draw bounds, zip halo. All original; nothing moved out.
- Also changed: `roadmap.md` (four open issues, date);
  `porting-changelog.md` (entries for `regcomp` and the Xlib hang, a
  sentence each on the GIF colormap and line justification, three quoted
  `revival.md` titles); `html-mail-rendering-design.md` (two pointers to
  `revival.md`, one `image_Expand` sentence);
  `update-revival-doc-workflow.md` (new organization).
- "Forward paging" and "Book Rack" were already covered by the changelog
  and design doc apart from the items above.

## 2. What was done

- `fossil status` at start: `roadmap.md`, `revival.md`,
  `porting-changelog.md` and the HD were clean at `3e7cee02e6`.
- `cp revival/doc/revival.md
  revival/doc/claude-history/revival-2026-12-28.md`; added its line to
  `claude-history/README.md`.
- Wrote `claude-history/revival-rewrite-inventory.md` (inventory, title
  table, outline).
- Compared some entries with the imported 1994 sources
  (`fossil cat -r b28115fb2e`): `textv.c`, `lsetv.c`, `lpair.c`.

## 3. Findings

- 55 entries. 46 kept, 9 moved out or to Modernizing, 8 added from
  elsewhere in the file: 54 in the new section.
- Four open issues are not in `roadmap.md` (inventory section 3).
- Out of date in `revival.md`: the icon fonts are built without console
  since 2026-12-19; "Last updated: 2026-08-08".
- No `porting-changelog.md` entry for the `regcomp`/`regexec` fix.

## 4. Files touched

`claude-history/README.md` (one item); new:
`claude-history/revival-2026-12-28.md`,
`claude-history/revival-rewrite-inventory.md`, this report. No code.

## 5. Open questions

See inventory and the Gate 1 summary: titles; the word-size group; the
xim hang's placement; the lset bullet; the four open issues.

Not yet verified: that the Zoom, GIF, textview_Visible and launcher
faults are in the imported source (taken from the existing text and the
changelog), and the changelog homes marked "check at Gate 2".

## Notes on these instructions

- The prompt lists "word size" as a likely group inside "Old bugs",
  while `update-revival-doc-workflow.md` puts word-size bugs in "Word
  size issues". The outline follows the prompt.
- That workflow file also says "eight fixed sections", about 10-13
  stories, and "Last distilled"; the prompt's target (all genuine old
  bugs) differs. It may want updating at Gate 2.
- No command was refused.

## Gate 3 (2026-12-31)

Also done at wdc's direction: the fad title is now "Hidden labels in a
fad drawing; array overruns in its reader" (`revival.md`, inventory; the
changelog never quoted it), and the bug entries and group leads are
wrapped at 72 columns with no change of wording.

### Inventory

The inventory has a "Now at" column: 108 rows, none without a home.
Debugging narration from the moved HTML entries (the env-var trace, the
wrong first diagnoses, the remark that the renderer's comments assumed
mail never uses `rowspan`) was dropped, not moved.

### Pointers

Fixed: `porting-assessment.md`, two ("full catalog in `revival.md`", and
`revival.md`'s "Open issues"); `porting-changelog.md`, three (two
pointers to "Open issues", one to a writeup that moved out).
Left: other changelog lines that record what was done to `revival.md`'s
"Open issues" at the time. Missing before this task and left:
`claude-history/mime-display-REPORT.md` (named in the changelog and
`claude-history/README.md`), `i1`/`i2`/`i3`/`t1-REPORT.md` (README).
`95Summer.ez` and `GSC.ez` in the changelog are data files, not pointers.

### Read-through

Changed: the Bison and flex lead said the closer look "turned up three";
it turned up two, and the `yytext` fault came later. One doubled blank
line.

Time: 8,507 words, about 35-40 minutes; 4,579 of them are "Old bugs". The
rest is about 17 minutes. The ten-minute aim is not met and cannot be
with every old bug kept.

Unclear to a reader new to ATK (not changed):
- "AMS" is used without being introduced.
- "wdc" (RTF entry) is never identified.
- "the revival's mail mirror" appears before any account of the IMAP
  work.
- "IMAP", "troff", "`eqn`", "`lex`", "LP64" are not explained.
- "M1" to "M4" and `Draw_Symbol`-era census text assume the reader
  remembers the ANSI section, which follows "Old bugs".

Not checked: `revival.md` and the changelog heading of 2026-07-11 differ
on the overlapping-copy count ("fifteen call sites across nine files"
against "nine call sites"). The sentence is unchanged from the old text.
