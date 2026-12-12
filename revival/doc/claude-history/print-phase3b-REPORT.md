# print-phase3b REPORT

## 1. Status

**Gate 3 complete** (all of 3b: steps 4 and 5). Sections 2 to 13 are the Gate 1
design, kept as written; sections 14 to 18 are Gate 2 (footnotes and endnotes)
and 19 to 25 are Gate 3. Where a later section differs, it wins. At Gate 1 no
tracked file was edited; the only thing built was a throwaway probe in the
session scratchpad (section 3, item 1).

## 2. What I read

`sonnet-playbook.md`, `print-phase3b-prompt.md`, `pdf-printing-design.md`
(whole), `postscript-printing-model.md` (2.5, 4.6-4.8, 7, 9),
`print-phase3a-REPORT.md` (whole), 8.0's `txtvps.C` (footnote, header, page
number and page loop parts: 885-925, 1040-1175, 1795-1860, 1900-2530,
2689-2900, 2955-3075, 3205-3300, 3596-3720), `txtvps.h`, `fnotev.C`
(`GetPSPrintInterface`), `headrtv.C` (`PrintLine`, `GetExpandedString`),
`bp.C/.H`, `bpv.C`. In our tree: `txtvps.c` (3a port), `txtvps.h`, `txtvpse.h`,
`bp.ch/.c`, `bpv.ch/.c`, `fnotev.ch/.c`, `fnote.ch/.c`, `texttagv.c`,
`textrefv.c`, `header.ch/.c`, `headrtv.ch/.c`, `headertxt.help`, `view.c`
(`GetPrintOption`), `print.c` (`NewPage`), `txttroff.c` (endnotes switch), the
test driver, `check-text.py`, `run-printtexttest`, `skip.ez`,
`ez-print-text-gui-test`.

## 3. Findings that shape the design

1. **Views for the text interface can be created headless.** Probe
   (`class_NewObject` in a scratchpad program linked like `printtexttest`):
   `bpv`, `fnotev`, `headrtv`, `texttagv`, `header`, `fnote` all returned
   non-NULL with no X display. So 8.0's approach (create the inset's view with
   `matte_Create`, cache it in the parent textview's dictionary, ask it for
   `GetDevPrintInterface("text")`) works for these classes. Whether
   `matte_Create` itself is fine headless is the first thing to check at
   Gate 2; the fallback is `class_NewObject(viewType)` +
   `view_SetDataObject`, kept in a private list instead of the parent's
   dictionary.
2. **`bp.ih`/`bpv.ih` have no includers.** grep over `src/` (`.c`, `.ch`,
   `.h`, Imakefiles): the only users of `bp.ih`/`bp.eh` are `bp.c`; of
   `bpv.eh` only `bpv.c`. Every other file (`txtvcmsc.c`, `txttroff.c`,
   `readscrb.c`, `roffcmds.c`) refers to them by class-name string. No class
   inherits from either. `bp`, `bpv`, `fnotev`, `texttagv`, `textrefv`,
   `headrtv` are dynamic (`nm -g build/bin/runapp` shows none of their
   symbols); only `textview` (txtvps) is static.
3. **8.0 header behaviour is documented in `headertxt.help`** and I keep it:
   a header takes effect on the page after the one holding the object, a
   footer on the same page; an empty component inherits the previous one;
   `$blank` clears it; `$$` is a dollar sign.
4. **`$shortyear` is wrong in both trees**: it prints `tm_year` (125 for
   2025); the help says "last two digits". The port prints `tm_year % 100`.
5. **6.3.1's `headrtv.c` has more keywords than 8.0's** (`$Fdate`, `$Fday`,
   `$Fmonth`, French names). The port keeps all of 6.3.1's.
6. **`fnote.help` footnotes will stop being placeholders**, so two 3a checks
   must change: `skip.ez` (uses an `fnote` as its "unprintable inset") and the
   text oracle for `fnote.help` (bodies and reference marks now print).

## 4. What I will port, and the C++ constructs

| 8.0 piece | Lines | What it becomes |
|---|---|---|
| `MagicFootnoteStyle` | 885-925 | static `style_New()` with `style_SetName`, `SetFontScript(style_PreviousScriptMovement, -6, style_Points)`, `SetFontSize`; adds the NULL check on `tmpsty->env` that 8.0 lacks (3a defect 5) |
| `SlurpWord` Footnote/Header cases | 1121-1158 | the mark: a pushed char-array lexer holding the footnote number in the "footnotebody" style (superscript, 4 pt smaller). Header: a `wordflag_Spec` word, `breakable = 1`. Marks are suppressed when the text is not top level (no footnote space exists), a small improvement on 8.0, which prints a number with no note |
| `LayoutOneLine` Footnote branch | 1801-1838 | `LayoutOneLine` gets a `stat` parameter (NULL when not top level). Creates a `textview` on the `fnote`, calls `fnote_CloseAll`, lays the body out at column width with a "footnotetag" number prepended |
| `textps_simple_layout_state`, `SimpleLayoutText{Init,,Final}` | 1900-2060 | `static` functions on a plain struct holding a second slurper and the pending-footnote `textps_layout`. `new/delete` become `malloc/free`; the `static class style *fstyle` becomes a function-static `struct style *` |
| `LayoutText` footnote logic | 2098-2500 | about 150 lines: `footlines/footheight/footlimnum`, the overflow check, the 3-inch / 1-inch grace rules, end-of-column copy after a `lineflag_Footnote` line, the leftover loop after the text. Ported whole; `useendnotes` from section 6 |
| `DeleteLinesFromFootThing`, `DeleteWordsFromFootThing`, `AddSpecialLineToLayout`, `CopyLinesToLayout` | 2716-2886 | `static` functions, as written (they are C already). `lineflag_Footnote = -1` goes into `txtvps.h`, with `textps_FootnoteGap` (18 pt) |
| `PrintColumn` footnote rule, `NewPage` and `Header` cases | 2964-3054 | the 72 pt x 1 pt rule is `DrawRule` (rect fill), at the bottom of the gap line. `PrintColumn` gets a small `struct pagestate` (next page number, header and footer strings) instead of 8.0's `blonk`; it is NULL for `PrintDevRect` |
| `textps_header`, `insert_header_line`, `rebuild_header` | 3212-3264 | **not ported.** 8.0 builds a scratch `text` and `textview` with a centre tab and a right tab for each page. I draw the three strings directly: `printfont_StringWidth` for centring and right alignment, `ShowText`, and a clip to the margin band. Fewer moving parts, no temporary views; same visible result for plain strings (the help says formatting in headers does not print correctly anyway). `RCH_ENV` hack not ported (3a decision) |
| `PrintPSText` header/footer loop | 3496-3690 | the page loop in `textview__PrintDevDoc`: header drawn before the page's columns, footer after, both from the strings in force |
| `headrtv::PrintLine`, `GetExpandedString` | `headrtv.C` 333-468 | new expander in `headrtv.c` (section 6) |
| `bp::Read/Write/SetPageNum/ClearPageNum` | `bp.C` 33-95 | C, section 8. 8.0's `sscanf` is replaced by `strtol` (scanf family banned) |
| `bpv` menus and drawing | `bpv.C` 45-185 | C, section 8 |

C++ constructs met: `new`/`delete` of the layout structs (malloc/free); virtual
`headrtv::GetExpandedString` (becomes a callback, see 5); `class style *` and
`static` locals; `message::AskForString`, `proctable::DefineProc`,
`menulist::AddToML` (typed class macros); constructors on `textps_layout`
(3a already has `Layout_New/Free`). No templates, exceptions or references.

8.0 defects I will not copy:
- footnote number mark printed even where the note is dropped (above);
- `GetExpandedString` and `PrintLine` use a file-static `printline_haspage`
  and a file-static `strbuf` (not re-entrant): the new expander uses locals;
- `PrintLine`'s troff-only backslash doubling (`\\\\\\\\`): not applicable;
- `ShortYear`, above;
- `$chapter`/`$section` expand to troff string registers (`\*(H0`), which print
  as literal text in PostScript. They will expand to nothing until step 7
  (content levels) can supply the text. **Question 6.**

## 5. The Header callback

`txtvpse.h` (installed, used by `bpv.c`, `txtvps.c`, `headrtv.c`):

```c
#define textview_PAGENUMCHAR '\001'   /* stands for the page number in header strings */

struct textview_getheader {
    int isfooter;                   /* 0: running header, 1: running footer */
    char *(*func)(void *rock, int pos, int *haspage);
                                    /* pos 0 left, 1 centre, 2 right. Returns a malloc'd,
                                       expanded string (page number as PAGENUMCHAR), or NULL
                                       if the component is empty. Caller frees. */
    void *rock;
};
```

`struct textview_insetdata`'s union gets `struct textview_getheader Header;`
(the 3a enum already has `textview_Header`). `headrtv__GetDevPrintInterface`
fills a function-static struct: `isfooter` from `header->where`, `func` =
file-static `headrtv_Expand`, `rock` = the headrtv. `txtvps.c` copies the struct
by value when it makes the word, so the static reuse is harmless (3a does the
same for `bpv`). No `headrtv *` appears in `atk/text`, no `.ch` method is added
to `headrtv`, so **`headrtv.ih` does not change**; only an `overrides:` line.

`NewPage` also changes shape, to avoid `atk/text` reading `bp`'s fields:

```c
struct { struct bpv *view; int haspagenum; long pagenum; } NewPage;
```

`bpv__GetDevPrintInterface` fills it from its `bp` at query time. `txtvps.c`
then never includes `bp.ih`, which keeps the `bp.ih` includer list at two
files (`bp.c`, `bpv.c`).

The expander (`headrtv.c`, new, ANSI): walks the string; `$$` gives `$`;
`$keyword` is matched against the table `24hourtime blank date Edate Fdate day
Fday month Fmonth page shortyear time timeofday year` with 6.3.1's
longest-match order (loop backwards); `$page` emits PAGENUMCHAR and sets
`*haspage`; `$chapter`/`$section` and the `headervars` names emit nothing;
newlines are dropped; everything else, including backslashes, is copied as is.
Each keyword is a `snprintf` into a local buffer; no `scanf`. The existing
troff `PrintLine` and `Print` stay untouched (frozen path). Time source:
`SOURCE_DATE_EPOCH` if set, else `time(0)`, so tests can be byte-reproducible
(the PDF writer already does the same).

## 6. Footnotes and endnotes

**Where footnotes go.** Unchanged from 8.0. The one-column plan from 3a already
carries `textview_coltag_FootNotes`. Each footnote is laid out as soon as its
reference is slurped, at the column width. `LayoutText` keeps the running
footnote height; when a line would collide with the pending footnotes it either
moves the line to the next column (breakable 3) or, for the first line of a
column, cuts the footnotes (grace 3 in for the first line, 1 in otherwise;
at least one footnote line stays). At the end of a column the notes that fit
are copied in after a gap line whose height pushes them to the bottom, drawn
with a 72 pt x 1 pt rule above them; the rest stays pending and is **re-laid out
at the next column's width** (`SimpleLayoutText(stat, NULL, w)`) and continues
at the bottom of the next page. As in 8.0 there is no "continued" marker.
After the last text line, remaining notes get extra columns (a new page each),
without a rule.

**Endnotes.** `useendnotes` makes `footsthispage` FALSE for every column, so
nothing is reserved and notes just accumulate; the leftover loop then lays
them out on new pages after the text, from the top of the page, in order, with
no rule or heading, wrapped as in the body at the column width. They start on a
page of their own (as 8.0). Selecting it: the data-object print option
`endnotes` (set with `dataobject_Put`, as the driver will), else the profile
switch `Endnotes` (the same name the troff path reads). **Question 5.**

**Ownership.** The temporary `textview`s created per footnote body live until
the end of `LayoutText` (freed in `SimpleLayoutTextFinal`) rather than through
`print_RegisterCleanup`; footnote lines hold no pointers into them until step 6
(inline insets), which will need to revisit this.

**Placeholders.** `fnote` insets no longer get a placeholder box and are not
counted in `printinsetsskipped`.

## 7. `texttagv` and `textrefv` (proposal)

Both inherit `fnotev`, so once `fnotev` answers `"text"` they would print as
footnotes (the 8.0 bug). In 6.3.1's troff path they print nothing visible
(`.iy "TEXTTAG ..."` index entry, and a comment line). Proposal: they print
nothing, reserve no space, and get no placeholder and no count. To do that
without a name test in `txtvps.c`, each overrides `GetDevPrintInterface` (own
`.ch` override line, `.ih` unchanged) and answers `"text"` with the 8.0 enum
values `textview_TextTag` / `textview_TextRef` that 3a left out of
`txtvpse.h`; `SlurpWord` consumes them as a zero-length word with no breakable
effect. This reads "explicit null interface" as "explicit, not inherited", with
a harmless marker rather than NULL. If you want a literal NULL, they get the
dashed placeholder box instead. **Question 4.**

## 8. `bp` page numbers and the UI

`bp.ch` (this changes `bp.ih`, no includers beyond `bp.c`/`bpv.c`):

```
overrides: ViewName, Read, Write
methods:   SetPageNum(long newval); ClearPageNum();
classprocedures: InitializeObject(struct bp *self) returns boolean;
data:      boolean haspagenum; long pagenum;
#define bp_DATACHANGED 1
```

- **Write:** if `!haspagenum` it calls `super_Write`, which is the exact
  existing code path, so such a `bp` is written byte-for-byte as now. With a
  number it writes `\begindata{bp,ID}`, `Version 2`, `y <num>`,
  `\enddata{bp,ID}` (8.0's body, 2 lines).
- **Read:** peek one character; `V` means 8.0 body (read the `Version 2`
  line, then `y|n number` with `strtol`, then the enddata line, with the same
  id/name check 8.0 does); anything else `ungetc` and `super_Read`, so every
  old document reads exactly as before.
- **Compatibility** (design section 10 item 2) holds: an older reader
  skips the body through `dataobject__Read`.

`bpv.ch` (changes `bpv.ih`; no other includers): adds overrides
`SetDataObject`, `Update`, `ObservedChanged`, `Hit`, `ReceiveInputFocus`,
`LoseInputFocus`, `PostMenus`; `classprocedures InitializeClass`,
`InitializeObject`; data `boolean HasInputFocus, NowBig; struct menulist
*Menus`. UI, from 8.0 `bpv.C`: when the `bpv` has focus (click on it), the
menu card **Pagebreak** shows **Set Page Number** (asks "Enter the number of
the next page after this break:" with the current value as default) and **Clear
Page Number** (enabled only when a number is set). With a number set the
inset grows from 8 to 28 px and shows "Next page number: N". This is the
equivalent of 8.0's items, ported as-is. The proctable names are
`bpv-pagenum-set` and `bpv-pagenum-clear`, as in 8.0.

Effect on output: the reset takes effect on the page after the break
(`pagestate->nextpagenum` is set when `PrintColumn` draws the break word; the
page loop reads it at the next page start). `print_NewPage` is given the real
number instead of `print_UsualPageNumbering` (ignored by `print.c` today, so
no behaviour change).

## 9. Headers and footers in the page loop

State per job (`struct pagestate`): `strings[2][3]` (header and footer, each
left/centre/right, malloc'd), `nextpagenum`. Start: header strings empty;
footer = centre "- PAGENUMCHAR -" (the 3a default). Rules:
- A header word in a column replaces, **per component**, the strings whose
  expansion is non-empty (`$blank` expands to an empty non-NULL string, so it
  clears). Applies from the next page (the header is drawn before the page's
  columns).
- A footer word does the same, applies to the same page (drawn after the
  columns). **The first footer the document supplies first discards the
  default footer entirely**, then replaces components; so "- N -" stays only
  until a document footer appears (prompt requirement).
- Drawing: Times 10 pt (the 3a footer), clip to the margin band, left string
  at the left margin, centre string centred on the page, right string ending at
  the right margin. Header baseline 36 pt below the top edge, footer baseline
  36 pt above the bottom edge (so header and footer mirror each other and the
  3a default footer stays exactly where it is). 8.0 used 12 pt in a 36 pt band
  starting 72 pt from the top (baseline 48 pt from the top) and 60 pt from the
  bottom. **Question 1.**
- No headers on page 1 unless a header object sat on an earlier page (there
  is none): follows from "next page", no special case needed.
- `DrawDefaultFooter` stays as the code for the default; the page loop calls
  one `DrawHeaderFooter` instead.
- `PrintDevRect` and `DesiredPrintSize` pass a NULL `pagestate` and ignore
  `bp`, footnote and header words, as in 8.0.

## 10. `.ch` changes and rebuild consequences

| File | Change | `.ih` changes? |
|---|---|---|
| `atk/text/bp.ch` | data, two methods, `Read`, `Write`, `InitializeObject` | yes; includers: `bp.c`, `bpv.c` only |
| `atk/text/bpv.ch` | data, overrides, class procedures | yes; includer: `bpv.c` only |
| `atk/text/fnotev.ch` | `GetDevPrintInterface` override | no |
| `atk/text/texttagv.ch`, `textrefv.ch` | `GetDevPrintInterface` override | no |
| `contrib/mit/util/headrtv.ch` | `GetDevPrintInterface` override | no |
| `atk/text/txtvpse.h` | new `textview_getheader`, `NewPage` struct, TextTag/TextRef | n/a (plain header); includers: `bpv.c`, `txtvps.c`, new `headrtv.c` include |
| `textv.ch`, `view.ch`, `print.ch` | **not touched** | |

**No full `make Clean; make World` is needed.** I will check at Gate 2 by the
3a method (copy the `.ch`, run `class -s -pe`, diff) for the three
override-only files. Steps (all mine except the relink):
1. `cd src/atk/text && rm -f bp.o bpv.o fnotev.o texttagv.o textrefv.o txtvps.o
   && make depend && make install` (the stale-`.o` lesson; the installed
   `txtvpse.h` is not in the generated dependencies, so the explicit `rm`).
2. `cd src/contrib/mit/util && rm -f headrtv.o && make install`.
3. `cd src/atk/printdev && make printtexttest.test`.
4. **For wdc:** relink `runapp` (textview is static):
   `cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`
   (as in phase 3a), only needed for `ez` File > Print; the headless tests use
   the `.do` files.

## 11. Tests

**Fixtures** (new, `revival/tests/print-tests/text/`):

| File | Exercises |
|---|---|
| `notes.ez` | about 5 pages; reference words with unique tokens (`ref1`..), footnote bodies of unique tokens (`n1w1 n1w2 ...`); notes on pages 1, 2, 3; one body of about 70 lines (longer than a page) referenced mid-page; a footnote containing a second paragraph |
| `notes-endnotes.ez` | the same document; the driver sets the `endnotes` option for stems ending in `-endnotes` |
| `hdrftr.ez` | 4 pages by `bp`: a header object on page 1 (left `Header $page`, centre `Report`, right `$date`), a footer object on page 2 (left `$year`, centre `Page $page of text`, right `$date`), a second header on page 3 with only the centre set (inherit test), a `$$` and a `$blank` |
| `pagenum.ez` | breaks with `Version 2 / y 10`, then one with `y 1`, then a plain one; also a `bp` with `n`-less body |
| `skip.ez` | **changed** to use an `eq` inset (as the 3a design said), since footnotes now print |
| `fnote.help` | stays in the list (4 pages, 3 notes) |

**Driver** (`printtexttest.c`): `endnotes` option from the stem suffix;
`SOURCE_DATE_EPOCH` already set by the runner, and the runner also sets
`TZ=UTC`; new subcommand `-roundtrip outdir file...`: read, `text_Write` to a
file, read that file, write again, and report; also writes `<stem>.notes` (the
footnote body words in order) for the oracle.

**Checks** (`check-text.py`, `run-printtexttest` updated):
1. All 3a checks stay (text oracle, gs validity, PDF/PS equality, margins,
   byte-identical rerun).
2. Oracle for notes stems: PDF spans smaller than 10 pt (marks, tags) are
   dropped; footnote body words are removed as a multiset using `<stem>.notes`;
   what is left must equal the expected main text. (Plain `squeeze` fails
   here because a continued body is not contiguous.)
3. **Footnote position:** every non-footer text baseline is at most 720 pt from
   the top (above the 72 pt bottom margin); each note's tokens are on the same
   page as its `refN` word; on each such page a 72 x 1 rule at x = 72 exists
   in the content stream and the notes are below it; the long note's tokens
   run in order across at least 2 pages, with at least one body line above the
   notes on the page holding the reference.
4. **Endnote mode:** no note token on a page that also has main text; the last
   pages hold the notes, in order; every note token is present exactly once.
5. **Headers and footers** (txtwrite y is measured from the top, as in 3a):
   header text at y = 36 pages 2-4 and absent on page 1; the header's `$page`
   equals each page's number; right header equals `Nov 14, 2023` for
   `SOURCE_DATE_EPOCH=1700000000`, TZ UTC, written as the expander formats it
   (checked against Python's `strftime`); footer text at y = 756; page 1
   footer is the default "- 1 -", pages 2-4 show the document footer and **not**
   "- N -"; inherit: page 3 header has the new centre and the old left/right.
6. **Page numbers** (`pagenum.ez`): footers read 1, 2, then 10, 11, then 1,
   2 after the second reset; a reset takes effect on the page after the break.
7. **Round trip:** (a) `pagenum.ez` read, written: the output contains
   `Version 2\ny 10\n` for the numbered break; read again and written again
   gives output byte-identical to the first write. (b) the unnumbered `bp`s
   are written as `\begindata{bp,ID}\n\enddata{bp,ID}\n` exactly, and a
   `pages.ez` write taken **now, before the change** (golden file, generated
   with the installed 3a build ahead of the install) is byte-identical to the
   new build's write. (c) An old-format `bp` (empty body) still reads.
8. PNG renders (`gs -sDEVICE=png16m -r100`): `notes-1..3`, `notes-endnotes-last`,
   `hdrftr-1..4`, `pagenum-3`, `fnote-1` for wdc.

**GUI script** `ez-print-text-gui-test`: `DOCS="styles pages skip notes
hdrftr pagenum"`; keeps `ez -d`, the scratch `HOME` and the preference
redirects; expected message lines updated (`skip.ez` now has an `eq`; the
others "Print request submitted."); new steps for `bp`: open `pagenum.ez`,
click the page break, use the Pagebreak menu to Set Page Number then Print and
check the footer; `check` mode prints the footer text of each PDF page.

## 12. Files I expect to touch

Tracked, edited:

| File | Change |
|---|---|
| `src/atk/text/txtvps.c`, `txtvps.h` | footnotes, endnotes, headers and footers, page numbers (about +650 lines) |
| `src/atk/text/txtvpse.h` | `textview_getheader`, `NewPage` struct, TextTag/TextRef |
| `src/atk/text/bp.ch`, `bp.c` | page number data, Read/Write |
| `src/atk/text/bpv.ch`, `bpv.c` | menus, focus, drawing, page-number interface |
| `src/atk/text/fnotev.ch`, `fnotev.c` | `GetDevPrintInterface` |
| `src/atk/text/texttagv.ch/.c`, `textrefv.ch/.c` | `GetDevPrintInterface` |
| `src/contrib/mit/util/headrtv.ch`, `headrtv.c` | `GetDevPrintInterface`, expander, callback |
| `src/atk/printdev/printtexttest.c` | endnotes option, `-roundtrip`, `.notes` file |
| `revival/tests/print-tests/run-printtexttest`, `check-text.py`, `ez-print-text-gui-test` | new fixtures and checks |
| `revival/tests/print-tests/text/skip.ez` | an `eq` instead of a footnote |

New: `revival/tests/print-tests/text/{notes,notes-endnotes,hdrftr,pagenum}.ez`,
a golden `pages.written` file; this report; `print-phase3b-session.diff` at
Gate 3.

Possibly: `src/atk/text/Imakefile` only if a new object is split out (I do not
plan to). `headertxt.help` correction for `$shortyear` is not planned.

## 13. Questions for wdc

1. **Header/footer geometry:** 10 pt Times, baselines 36 pt from the top and
   bottom edges (matches the 3a footer), drawn directly. Or 8.0's 12 pt, 0.5 in
   band (baseline 48 pt from the top)?
2. **"Applies from the page where the object appears"**: I follow 8.0 and
   `headertxt.help`: a header from the next page, a footer on the same page.
   OK, or should both apply on the same page?
3. **Inheritance:** components inherit when empty, `$blank` clears (as the help
   says); the first footer a document supplies discards the default "- N -"
   entirely. OK?
4. **`texttagv`/`textrefv`:** invisible, no space, no placeholder (my proposal),
   or literal NULL interface with the dashed placeholder?
5. **Endnotes:** selected by data-object option `endnotes` or profile switch
   `Endnotes`; notes start on a new page, no heading and no rule. Want a
   "Notes" heading? Any other way to set it (a menu)?
6. **`$chapter`/`$section`** print nothing until step 7; **`$shortyear`**
   fixed to two digits; header dates honour `SOURCE_DATE_EPOCH`. OK?
7. **`swapheaders`** (even/odd swap) is not in the scope list; 8.0 has it.
   Skip for 3b?
8. **bpv troff `Print`** (`.bp N`): leave frozen, as the design says?
9. Page numbers are plain integers (no roman numerals), any `long`.

## 14. wdc's answers to the Gate 1 questions

All nine approved as proposed, with these additions:
- **Title page rule (for Gate 3, recorded now).** The header/footer object is
  meant to be placed at the start of page 2 so the title page prints clean.
  So: if the document contains **any** footer-type header object anywhere, the
  default "- N -" is suppressed for the **entire document**, not only from the
  first footer on. This replaces the Gate 1 wording ("the first footer
  discards the default") in section 9. Gate 3 gets a fixture: title page, a
  `bp`, then header and footer objects at the top of page 2; checks: page 1 has
  no header, footer or page number; page 2 has the footer (and the header from
  the page after the object, per the 8.0 rule). Implementation consequence:
  the footer decision needs a pre-scan of the layout for footer words before
  the first page is drawn.
- **Endnotes get a "Notes" heading** (bold, larger than the body). My choice:
  14 pt Times-Bold, flush left, followed by 6 pt of space.
- `texttagv`/`textrefv` are invisible markers; `swapheaders` skipped; bpv's
  troff `Print` left frozen; integer page numbers only.

## 15. What was built (Gate 2: footnotes, endnotes, anchors)

Tracked files edited:

| File | Change |
|---|---|
| `src/atk/text/txtvpse.h` | `textview_TextTag`, `textview_TextRef` added to the enum |
| `src/atk/text/txtvps.h` | `textps_FootnoteGap`, `lineflag_Footnote`, `footnotenumber` and `notesok` fields, `textps_simple_layout_state` |
| `src/atk/text/txtvps.c` | about +520 lines: `InsetTextInterface` (replaces `InsetIsPageBreak`), `MagicFootnoteStyle`, footnote mark and anchor handling in `SlurpWord`, `AddFootnote`, `SimpleLayoutText`, `DeleteLinesFromFootThing`, `DeleteWordsFromFootThing`, `AddSpecialLineToLayout`, `CopyLinesToLayout`, `UseEndnotes`, `NotesHeadingStyle`, the footnote logic in `LayoutText` (now with a `toplevel` argument), the rule in `PrintColumn`, `fnote_CloseAll` on the top-level text |
| `src/atk/text/fnotev.ch`, `.c` | `GetDevPrintInterface("text")` answers `textview_Footnote` |
| `src/atk/text/texttagv.ch`, `.c`; `textrefv.ch`, `.c` | `GetDevPrintInterface("text")` answers `textview_TextTag` / `textview_TextRef` |
| `src/atk/printdev/printtexttest.c` | a stem ending in `-endnotes` sets the `endnotes` print option |
| `revival/tests/print-tests/check-text.py`, `run-printtexttest`, `text/skip.ez` | new checks and fixtures; `skip.ez` now uses an `eq` inset |

New: `revival/tests/print-tests/text/notes.ez`, `notes-endnotes.ez` (the same
document), `anchors.ez`.

Compile status: `txtvps.c`, `fnotev.c`, `texttagv.c`, `textrefv.c`,
`printtexttest.c` compile with the tree's flags (`-Werror` set); the only
warnings are the tree-wide pre-existing "without a prototype" ones and two
`-Wunused-value` notes on an existing line in `PrintDevDoc`.
No `.ih` changed (override-only `.ch` edits), so no includer needed
recompiling. `bp.ch`, `bpv.ch`, `headrtv` are untouched (Gate 3).

Build commands used (no full rebuild):

```
cd src/atk/text && rm -f txtvps.o bpv.o fnotev.o texttagv.o textrefv.o textv.o && make install
cd src/atk/printdev && make printtexttest.test
```

Differences from the Gate 1 plan:
- Views are created through `matte_Create` only for the viewTypes `fnotev`,
  `texttagv` and `textrefv`, as `drawtxtv.c` does (cached in the textview's
  dictionary, `viewref_AddObserver`). `bpv` is still recognised without a
  view (Gate 3 revisits it, because page numbers need its data). Headless
  `matte_Create` works (the fixtures print).
- A footnote inside a non-top-level text (`PrintDevRect`, `DesiredPrintSize`)
  is invisible and has no mark, as proposed.
- The fixtures need the real footnote datastream, which differs from
  `skip.ez`'s old guess: the `fnote` is itself the text (no nested `text`
  object) and is wrapped in a `\footnote{...}` style. 3a's `skip.ez` had
  never been printed as real notes.
- `fnote_CloseAll` is called on the top-level text before layout, as the
  troff path does. It closes footnotes that are open in the editor, so
  printing from `ez` can change what is shown on screen.

## 16. Gate 2 results

`revival/tests/print-tests/run-printtexttest <outdir>` (`SOURCE_DATE_EPOCH`
set, `TZ=UTC`): driver ALL PASSED, checker ALL PASSED, 357 PASS lines, 0 FAIL.
`run-printjobtest` still passes.

| Check | Result |
|---|---|
| all 3a checks | pass (`skip` now expects an `eq` placeholder, count 1) |
| `notes`: lowest baseline of any text or note | 718 pt from the top, within the 720 pt bottom limit |
| each of 5 notes prints its words once, in order | pass (one note is 800 words, 70 lines, longer than a page) |
| notes 1, 2, 3, 5 start on the page of their reference | pass |
| the long note starts on its reference's page and continues on a later page | pass; the page keeps body text above it |
| separator rules | pass (thin rule count) |
| `notes-endnotes`: every note after the last text page, one "Notes" heading, 14 pt | pass |
| endnote mode: all text and notes inside the margins (lowest 716 pt) | pass |
| `anchors`: no placeholder, no count, no space, surrounding text intact | pass |
| `fnote.help` (3 notes) | notes print; text oracle is in-order subsequence with 112 extra chars (marks and bodies) |
| `figure.help` | now has real footnotes, same lenient oracle; its "1 inset not printed" is gone |
| PDF equals PostScript text, `gs` nullpage clean, on every document | pass |

PNG renders for wdc, in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png-g2/`:
`notes-1.png` .. `notes-6.png` (notes at the foot, with the long one
continuing), `notes-endnotes-1.png` .. `-6.png` (heading on page 5),
`fnote-1.png` .. `fnote-4.png`. I looked at `notes-1` and `notes-endnotes-5`.
Output PDFs and PostScript: `.../scratchpad/g2r/`.

## 17. Steps for wdc

1. Relink `runapp` (textview is static), as in phase 3a:
   `cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`.
   Needed only for `ez` File > Print; nothing in the headless tests needs it.
2. Optional: look at the PNGs.

## 18. Notes for Gate 3 and surprises

- **Footnote text is 12 pt**, the same as the body (8.0 does the same); only
  the reference marks and the number tags are raised and smaller.
- The footnote count in the margins: footnote numbers run over the whole
  document and are not reset per page.
- txtwrite glues words in short lines; the checks therefore use regexes on
  squeezed text and span boxes, never word splits.
- The notes lines are copied, not shared, so a footnote body holds no pointer
  into its temporary textview; step 6 (insets inside notes) will have to
  revisit that.
- **Gate 3 needs `NewPage` data and `bpv` creation**: page numbers depend on
  the bp's data object, which `bpv` without a view cannot give. Plan:
  create `bpv` through the same `matte_Create` path.

## 19. Gate 2 amendment: printing leaves open footnotes open

wdc's condition: `fnote_CloseAll` must not leave the on-screen document
altered. Done, and it was not hard: `fnote_open` and `fnote_close` already save
and restore the modified flags.
- `CloseNotes` (in `txtvps.c`) walks the text's environments with
  `text_EnumerateEnvironments`, records every `fnote` that `fnote_IsOpen`
  reports open, notes the text's modified state, then calls `fnote_CloseAll`.
  It is called for the top-level text when `LayoutText` starts and for each
  note body that has notes inside it (`AddFootnote`).
- `ReopenNotes` runs at the end of `LayoutText` (the layout holds copies, so the
  text is not needed afterwards; this is the only exit path, so there is no
  early return to cover): `fnote_Open` for each recorded note, last first, then
  `text_RestoreModified` for each text.
- `fnote_CloseAll` moved from `PrintDevDoc` into `LayoutText`.
- **Test** (`printtexttest.test -openclose`, fixture `notes-open.ez`, wired into
  `run-printtexttest` and `check-text.py`): one note opened by `fnote_Open`, one
  left closed; the text is written to a file, printed, written again. First
  note open again, second closed, same length, **the two files byte-identical**,
  modified state unchanged, the PDF holds both bodies once and the open note's
  text is not printed inline. All PASS.

## 20. wdc's rules applied (Gate 3)

- Title page: if the document has **any** footer object, the default "- N -"
  is not drawn on any page (a pre-scan of the laid-out lines for footer words).
  `title.ez`: a title page, a break, then a header and a footer object at the
  top of page 2. Page 1 has no header, footer or page number; page 2 has the
  footer "Page 2" and no header (a header starts on the page after its
  object); pages 3 and 4 have both.
- Components inherit when empty; `$blank` clears. This replaces the Gate 1
  wording that the first footer discards the default.

## 21. What was built (Gate 3)

| File | Change |
|---|---|
| `src/atk/text/txtvpse.h` | `textview_PAGENUMCHAR`, `struct textview_getheader`, `NewPage` struct (`view`, `haspagenum`, `pagenum`), `Header` member |
| `src/atk/text/txtvps.c`, `txtvps.h` | `textps_pagestate`, `HandleSpecWord`, `DrawHeaderFooter` (replaces `DrawDefaultFooter`), footer pre-scan, page loop driven by the page-number state, `bpv` and `headrtv` views created through `matte_Create`, header words, `CloseNotes`/`ReopenNotes` |
| `src/atk/text/bp.ch`, `bp.c` | `haspagenum`, `pagenum`, `SetPageNum`, `ClearPageNum`, `InitializeObject`, `Read`, `Write` |
| `src/atk/text/bpv.ch`, `bpv.c` | Pagebreak menu card (Set Page Number, Clear Page Number), focus, `Hit`, drawing "Next page number: N", height 6 or 28, `GetDevPrintInterface` fills the page-number data |
| `src/contrib/mit/util/headrtv.ch`, `headrtv.c` | `GetDevPrintInterface`, a new buffer-based `$` expander, callback `headrtv_Expand`, `SOURCE_DATE_EPOCH` |
| `src/atk/printdev/printtexttest.c` | `-openclose`, `-roundtrip` |
| `revival/tests/print-tests/` | `check-text.py`, `run-printtexttest`, `ez-print-text-gui-test`, `normalize-ez`, `golden/pages.written`, fixtures `notes-open.ez`, `pagenum.ez`, `hdrftr.ez`, `title.ez` |

Compile status: all of these compile with the tree's `-Werror` flags (only the
tree-wide "without a prototype" warnings and the `bp.eh`/`bpv.eh` "struct
traced" pointer notes). `bp.ih` and `bpv.ih` changed; their only includers are
`bp.c` and `bpv.c`. No full rebuild.

Build commands used:

```
cd src/atk/text && rm -f txtvps.o bpv.o bp.o fnotev.o texttagv.o textrefv.o textv.o && make install
cd src/contrib/mit/util && rm -f headrtv.o && make install
cd src/atk/printdev && make printtexttest.test
```

Differences from the Gate 1 plan:
- `bpv` and `headrtv` views are created with `matte_Create`, as `fnotev` is; the
  old no-view `bpv` path remains only as a fallback.
- Header and footer words in a non-top-level text are invisible.
- `bpv`'s troff `Print` and `swapheaders` are untouched, as decided.
- A header word's strings are expanded when the page's columns are printed, so
  the `headrtv` view must be alive then; it is cached in the textview's
  dictionary, which lives through the job.

## 22. Gate 3 results

`run-printtexttest <outdir>` (`SOURCE_DATE_EPOCH=1700000000`, `TZ=UTC`): driver
ALL PASSED (five runs), checker ALL PASSED, 442 PASS, 0 FAIL.
`run-printjobtest` still passes.

| Check | Result |
|---|---|
| all 3a and Gate 2 checks | pass |
| `pagenum.ez`: footers follow the resets | "- 1 -", "- 2 -", "- 10 -", "- 1 -", "- 2 -" |
| `hdrftr.ez` page 1 | no header, no footer, no page number |
| `hdrftr.ez` pages 2 and 3 | header "Header N / Report / November 14, 2023", footer "2023 / Page N of text / November 14, 2023" |
| `hdrftr.ez` page 4 | header centre replaced ("Section B"), left and right inherited; footer "Cost $5", centre inherited, right cleared by `$blank` |
| `$$`, `$page`, `$date`, `$year` | pass |
| header and footer size and position | 10 pt; left part at 72 pt, right part ends at 540 pt |
| `title.ez` | as section 20 |
| round trip | `pagenum.ez` and `pages.ez` written, read, written: same document (ids normalised); the two numbered breaks keep `Version 2` and the numbers 10 and 1; the two unnumbered breaks are written with no body |
| unnumbered breaks written as before | the `pages.ez` write equals a golden file taken with the 3a build before the change |
| old-format breaks read | `pages.ez` (empty-body `bp`) reads and prints, 4 pages |
| `-openclose` | section 19 |

PNG renders for wdc, in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png-g3/`:
`hdrftr-1..4.png`, `title-1..4.png`, `pagenum-1..5.png`, `fnote-1..4.png`. I
looked at `hdrftr-2`. Earlier renders are in `.../png-g2/`. PDFs are in
`.../scratchpad/g3r/`.

## 23. GUI results and the runapp relink (wdc)

- wdc did the `runapp` relink (`make dependInstall` in `src/atk/apps`).
- wdc ran `ez-print-text-gui-test`: all 14 PDFs arrived, with page counts
  2, 4, 1, 6, 4, 4, 5 (styles, pages, skip, notes, hdrftr, title, pagenum) and
  correct footers: `hdrftr` and `title` have a clean page 1 and then "Page 2"
  to "Page 4"; `pagenum` printed 1, 2, 10, 1, 2 because the page number was
  set after printing, not before.
- wdc confirmed by hand that Pagebreak > Set Page Number shows "Next page
  number: 20" in the break's bar. So the `bpv` menu card and drawing work live.

## 24. Permission refusal and how it was resolved

At the last step a single compound shell command (it deleted
`revival/tests/print-tests/__pycache__`, appended sections 19 to 24 to this
report, and wrote `print-phase3b-session.diff`) was refused by the permission
system. I stopped and did not retry it another way. wdc then approved finishing
the step without any deletion: `__pycache__` was left in place, untracked, and
this report and the session diff were written with the file-editing tool and a
plain `fossil diff`. `__pycache__` is excluded from the diff.

## 25. Open items and surprises

- Opening a document with a numbered break and re-saving writes the body; an
  `n` body (flag read but never written) is normalised away on save.
- A header object at the top of a page leaves its (empty) line above the first
  line of text on the printed page, since the inset takes a line of its own.
- `print_NewPage` now receives the real page number; `print.c` ignores it.
- `figure.help` and `fnote.help` use a looser text oracle because note bodies
  and marks print (section 16).
- Printing from `ez` closes and reopens open footnotes; sections 19 and 23 show
  the document and its modified state come back unchanged (headless test).
