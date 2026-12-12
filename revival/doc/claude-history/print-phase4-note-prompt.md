# Task: PDF printing, phase 4, note (annotation) as a footnote

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm -rf`; no `rm` on test output or on a
shell-variable path (fresh output directory per run, e.g.
`.../scratchpad/ptt-note1`, `-note2`); one plain command per Bash call;
no parallel builds; file edits through the file-editing tool; stop and
report any permission refusal without retrying another way; never print
to a printer. Build log: `/Users/wdc/src/AUIS/postscript/dependInstall.log`.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process (grep and line ranges, output through `tail`, short
replies). **Complete in coverage:** every feature of a note gets a
fixture and a check.

## Goal (wdc's decision)

`note`/`noteview` (`src/contrib/mit/annot/`; note is a subclass of
`icon`, noteview of `iconview`) prints as a **footnote**, as its troff
path does (`noteview__Print`: `\**` + `.FS` ... `.FE`) and as `fnote`
already does on the PDF path. The note's title and its text go in the
page's footnotes (or endnotes, if the document asks for endnotes, as for
fnote), with a numbered mark in the body.

The fnote machinery: `fnotev__GetDevPrintInterface("text")`
(`src/atk/text/fnotev.c:470-`) returns `textview_Footnote` with
`u.Footnote` an `fnotev *`; `src/atk/text/txtvps.c` handles it
(`case textview_Footnote` ~1171, `AddFootnote` ~1786, the open-note
handling ~2000-2050, which is fnote-specific). Generalize this so a
noteview can be a footnote too, without breaking fnote: e.g. let the
footnote interface carry the note's text object (and a title) rather
than requiring an `fnotev`. Choose the smallest clean change and say
why. The title: print it at the start of the footnote (bold or as the
troff path suggests; check `iconview`'s title font) followed by the
text. A note whose child is not text (any dataobject can be a child):
print what the text layout already does with an embedded inset, or a
placeholder; say which. A note with no child: troff prints nothing;
decide whether it gets a mark and say so.

Open versus closed must not matter (both print as a footnote); check
whether an open noteview puts its child in the text stream in a way the
layout would see twice, as open fnotes do.

## Builds

`txtvps.c` is in text, which is **static in runapp**: if you change it,
or any `.ch` in `atk/text`, wdc must relink (`cd src/atk/apps && make
dependInstall`). Build the dynamic `.do`s yourself (`atk/text`,
`contrib/mit/annot`). If a `.ch` changes, find its includers, make the
stale `.o`/`.eh`/`.ih` rebuild (`make clean` in that directory, or
touch), and rebuild them. The headless driver (`printtexttest`) links
what it links; check whether it needs a rebuild in `src/atk/printdev`.

## Tests

- Fixtures in `revival/tests/print-tests/text/`: a note in a paragraph
  (`inset-note.ez`), several notes plus an fnote on one page (numbering
  shared and in order), a note with a long multi-line text, a note with
  no title, a note whose text has styles, a note inside a table cell or
  nested text if the layout supports footnotes there (if not, say what
  happens), and the endnotes case. Copy the note from
  `revival/testing.ez:49-58` as the datastream model.
- Checks in `check-text.py` (and `check-cover.py` if relevant): valid
  PDF, 0 skipped, title and text present in the footnote area, marks in
  order. Make sure existing fnote fixtures still pass.
- Add the fixtures to `ez-print-text-gui-test`'s `ALLDOCS`, `steps()`
  (self-contained entries) and `expected_pages()`.
- Run `run-printtexttest` once (`tail -3`): ALL PASSED. Then
  `run-printtexttest --compare <fresh dir>`. Golden PDFs that change only
  because of this work: say which and why; do not `--bless` (wdc decides).
  Add new goldens for the new fixtures only after wdc approves (say the
  command).
- One 100 dpi PNG per new fixture into `scratchpad/png/` (`note-*.png`).

## Stop once, at the end

Reply in under 30 lines: the design of the footnote generalization,
files changed, what prints, test results, golden diffs, PNG paths, and
what wdc must run (relink if any, and the exact commands to open each new
fixture on screen and preview it, using the scratch-HOME form). Draft
`revival.md`/`porting-changelog.md` entries for any genuine old bug
found. Write `revival/doc/claude-history/print-phase4-note-REPORT.md`
(under 80 lines). If you hit a real design question first, stop and ask
it.
