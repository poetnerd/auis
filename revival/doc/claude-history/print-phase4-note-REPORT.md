# PDF printing, phase 4: note (annotation) as a footnote

Status: done, stopped at the end. Nothing committed. Diff: `print-phase4-note-session.diff` (tree root).

## Design
`textview_insetdata.u.Footnote` was an `fnotev *`, and `AddFootnote` took its
data object. It is now `struct textview_footnote { struct dataobject *text; char *title; char *body; }`
(`txtvpse.h`). fnotev supplies `text` (its own data object) and no title, so its
output is unchanged. noteview supplies the note's child as `text`, the note's
title, and, for a non-text child, a fixed `body` string. Why this and not a
subclass or a second interface type: the printer already knows how to lay a text
object out at the foot of the page or at the end; the only things a note adds are
a title and a stand-in body, and those are data. `textref`/`texttag` zero the struct.

`AddFootnote`/`SimpleLayoutText` (`txtvps.c`) push three lexers, read in this order:
the mark, the title ("title: " in bold, a new style), the body (the child text, or
the stand-in string). The mark would inherit the title's bold (lexer styles stack
as they are pushed), so titled notes use a copy of the mark style with bold
removed. Untitled notes and fnotes use the old style. Numbering, layout across
pages, the endnotes option and the "Notes" heading are the existing fnote code.

## What prints
- Note with text: raised mark in the body; at the foot (or the end with endnotes)
  "mark, bold title: , text" with the text's styles. Numbering is shared with fnotes.
- No title: the text starts right after the mark.
- Non-text child (a table in the fixture): "Table: [This note is not text and cannot be printed]".
  A real placeholder for the inset was rejected: a footnote needs text, and
  laying an inset out in a footnote is not supported for fnotes either.
- No child: mark-less anchor (`textview_TextTag`), prints nothing, as troff does.
  A note with a title and empty text does get a mark and a titled empty note.
- Open versus closed: does not matter. An open note's child shows in its own
  window and is never in the text stream (unlike an open fnote, whose
  characters are in the text, so fnotes need CloseNotes). The print path builds
  its own noteview, so a screen note's open state does not reach it, and open state is
  not in the datastream, so no open fixture is possible.
- Where there is no room (a text inset, a table cell, a note inside a note): same as
  fnote. A note in a table cell gets the table's usual placeholder box ("A note inset
  could not be printed", counted as 1 not printed); in other nested text it prints
  nothing and has no mark.

## Old bug found and fixed
`note__SetChild` (`contrib/mit/annot/note.c`) called `text_SetReadOnly` on any
child. Reading a note whose child is not text dispatched a text method slot on a
non-text object (a table's `SetName(NULL)`): segfault inside `table__FindName` while
the document was read (calc child: crash in `apt__SetAreaTitleFontName`). Now guarded
with `class_IsTypeByName(..., "text")`. Draft entries below.

## Files
src/atk/text: txtvpse.h, txtvps.c, fnotev.c, textrefv.c, texttagv.c (all compile).
src/contrib/mit/annot: noteview.ch/.c (new GetDevPrintInterface), note.c (guard). Compile, `make install` done.
Rebuilt `.do`s: text, annot, and `headrtv.o` in contrib/mit/util (includes txtvpse.h).
Tests: check-text.py (`note_layout`, `NOTESPEC`), run-printtexttest, ez-print-text-gui-test.
Fixtures (new, `revival/tests/print-tests/text/`): inset-note, -many, -long, -split, -notitle,
-styled, -cell, -nontext, -empty, -endnotes.

## Results
- `run-printtexttest` (fresh dir `ptt-note10`): ALL PASSED, 0 failures.
- `--compare` (`ptt-note11`): only `testing.pdf` DIFFERS: revival/testing.ez holds a
  note, which was "A note inset could not be printed" and is now footnote 2, "wdc: Hello".
  The 10 new PDFs are NEW. No other golden changed.
- Checks per fixture: valid PDF and PS, marks in the body and at the foot in order, text
  and titles present once each in order, body text equals the document less the marks,
  title bold and marks/text not, sizes, page counts, not-printed counts, PS words equal PDF.

## wdc must run
Relink: txtvps.c is in static `atk/text`, so for ez to print notes:
`cd src/atk/apps && make dependInstall`.
Bless after review: `revival/tests/print-tests/run-printtexttest --bless <fresh dir>`
(this adds the 10 goldens and updates testing.pdf).

## Draft log entries
revival.md: "note insets with a non-text child crashed on load: `note__SetChild` sent
`text_SetReadOnly` to any child; a table child took the call in the slot of `table_SetName`
(NULL name) and died in `strcmp`. Latent since 1991, found while printing notes."
porting-changelog.md: "annot/note.c: SetChild only touches text children."

## Footnote cleanups (three fixes)

- Adjacent marks: `txtvps.c` (`case textview_Footnote`, ~1173) puts a "," before the number when this mark's inset character follows the previous mark's with no character between (new `marktext`/`markend` in `txtvps.h` slurp). Notes and fnotes alike; body only.
- Non-text note counted: same place, `slurp->skipped++` when the inset has a body string and no text object, so "1 inset could not be printed" is reported.
- Bold stand-in: `AddFootnote` passes a new non-bold `footnotetext` style for the body string (`SimpleLayoutText` gained a `bodystyle` argument; all callers updated).
- Tests: `check-text.py` (comma positions, nontext count 1, stand-in not bold/12 pt), `ez-print-text-gui-test` (nontext and inset-note-many steps), fnote pair (notes 5, 6) added to `inset-note-many.ez`.
- `run-printtexttest --compare` ALL PASSED. DIFFERS: testing.pdf, ezscan.pdf. NEW: the inset-note-* set and justify-double. No `--bless`.
- wdc must relink runapp (txtvps is static): see playbook relink recipe for `atk/text`.
