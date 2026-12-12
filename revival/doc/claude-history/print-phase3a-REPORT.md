# print-phase3a REPORT

## 1. Status

Stopped at **Gate 3** (step 3 checks done, GUI script prepared, session diff written). Gate 2 summary follows: (steps 1 and 2: paragraphs and styles; pagination, the
`bp` page break and the bottom-centre page number also landed here because a
document cannot print without pages). Sections 1 to 12 are the Gate 1 design,
kept as written; wdc's answers and the Gate 2 work are sections 13 to 17, and
where they differ the later section wins. The `runapp` install was refused for me; wdc did the relink himself
(section 15).

## 2. What I read

`sonnet-playbook.md`, `print-phase3a-prompt.md`, `pdf-printing-design.md`
(whole), `postscript-printing-model.md` (sections 2, 4, 6, 7), both earlier
phase reports, `printdev.ch`, `printfont.ch/.c`, `pdfdev.c` (BeginPage, Save,
Restore, SetFont, ShowText), 6.3.1's `textv.ch`, `textv.c` (Print,
CreateMatte), `drawtxtv.c` (includes, `AUXMODULE`), `bpv.ch/.c`, `bp.ch`,
`style.ch`, `style.c` (unit conversion), `envrment.ch`, `matte.c` (Create),
`print.ch`, `text/Imakefile`, and **all** of 8.0's `txtvps.C` (3800 lines),
`txtvps.h` and `txtvpse.h`.

## 3. Map of `txtvps.C`

Lines are 8.0 line numbers. "3a" means this task; "later" names the design
section 8 step that takes it.

| Piece | Lines | Size | Step |
|---|---|---|---|
| option atoms, `textview_InitializePS` | 112-124 | 13 | later (7; `twocolumns`/`docontents`/`doindex`/`endnotes`/`swapheaders`) |
| `ComputeCharWidth`, `DumpStyle` | 126-140 | 15 | width macro rewritten on `printfont` (1); `DumpStyle` dropped |
| `ParseUnit` | 142-160 | 19 | 2 |
| `AllocStyle`, `FreeStyle`, `PurgeStyleStack` | 162-217 | 56 | 1 |
| `DefaultStyle` | 219-276 | 58 | 1 (font from `printfont`, no AFM/encoding) |
| `tabsortsplot`, `copy_textps_style` | 278-318 | 41 | 1 / 2 |
| `PushStyle` | 320-614 | 295 | 1 skeleton, 2 attributes (I will port it whole at Gate 2) |
| `PopStyle`, `SetStyleRun` | 616-662 | 47 | 1 |
| locatags: `AllocLocatag`, `DestroyLocatags`, `ResolveLocatags`, `AddContentLabel` | 664-759 | 96 | later (6 for the Layout hook, 7 for TOC/index); **omitted in 3a** |
| `AddNewLexer`, `InitLexer`, `LexerGetNext/GetChar/CopySubString` | 761-883 | 123 | 1 (content-label calls dropped) |
| `MagicFootnoteStyle` | 885-925 | 41 | later (4) |
| `InitWordSlurper` | 927-977 | 51 | 1 |
| `SlurpWord` | 979-1293 | 315 | 1 text/tab/hidden; 3 the `NewPage` case only; footnote/stitch/header/layout/generic cases later (4, 5, 6) |
| `SplitSlurped`, `PurgeSlurpedWords`, `FinalizeWordSlurper` | 1295-1398 | 104 | 1 |
| `DeleteTextviewProc`, `DeleteLayoutPlanProc` | 1400-1412 | 13 | later (4); 3a frees directly |
| `LayoutOneLine` | 1414-1868 | 455 | 1 measure/break/tabs, 2 justification and margins; the Footnote branch (1801-1838) and View words later (4, 6) |
| `DestroyLine`, `copy_textps_srunlist` | 1869-1898 | 30 | 1 / 4 |
| `SimpleLayoutText*` (footnote layout) | 1900-2060 | 160 | later (4) |
| `InitLayoutState`, `FinalizeLayoutState` | 2062-2076 | 15 | trimmed in 3a (locatags later) |
| `LayoutText` | 2078-2522 | 445 | 1 and 3 (parts, columns, `breakable` 3/4/5); about 150 lines of footnote logic later (4) |
| `textps_layout` ctor/dtor, `DumpLayout` | 2504-2546 | 43 | 1 |
| `textps_layout_history` ctor/dtor/`PushNewPlan`/`NextColumn` | 2548-2631 | 84 | 3 |
| `SumColumnSizes`, `textps_layout_plan` ctor/dtor | 2633-2668 | 36 | 3 |
| `textview_DestroyPrintingLayout{,Plan}` | 2670-2687 | 18 | dropped (no per-textview cache, see 5) |
| `DeleteLinesFromLayout` | 2689-2714 | 26 | 1 |
| foot-thing helpers, `AddSpecialLineToLayout`, `CopyLinesToLayout` | 2716-2886 | 170 | later (4) |
| `PrintColumn` | 2904-3197 | 294 | 1 words, 2 underline/overbar/strike/box/tab leaders, 3 `NewPage` words; Header/Footnote/View words later (4, 5, 6) |
| `register_text_defs` | 3199-3210 | 12 | dropped (PostScript prolog) |
| `insert_header_line`, `rebuild_header`, `SetIBMClassFooter` | 3212-3296 | 85 | later (5); the `RCH_ENV` hack will not be ported |
| `PrintPSDoc`, `PrintPSText` | 3299-3718 | 420 | 1-3: plan, history, layout, page loop. Later: headers (5), TOC and index (7), two-column plan (7) |
| `CreateRectLayoutPlan`, `PrintPSRect`, `GetPSPrintInterface` | 3720-3800 | 80 | 1 (rect), 3a returns "generic" |
| `txtvps.h` (237), `txtvpse.h` (16) | | | structs trimmed to what 3a uses, rest added with its step |

I expect `txtvps.c` to land at about 2000 lines for 3a.

## 4. C++ constructs and their C replacements

| 8.0 construct | C replacement |
|---|---|
| structs with constructor/destructor/methods: `textps_layout`, `textps_layout_plan`, `textps_layout_history` (with inline `getcurplan`) | plain structs with `xxx_New`/`xxx_Free` functions and `history_PushNewPlan`, `history_NextColumn`, `history_CurPlan` (all static in `txtvps.c`) |
| `new`/`delete` | `malloc`/`free` |
| `class textview *`, `class environment *`, `class view *`... | `struct ... *` |
| `obj->Method(...)`, `Class::Proc(...)` | typed macros: `environment_Eval(env)`, `text_CopySubString(...)`, `dictionary_LookUp`, `matte_Create`, `viewref_AddObserver`, `environ_GetProfile`... |
| `ATK::LoadClass`, `ATK::IsTypeByName` | `class_Load`, `class_IsTypeByName` |
| `print::LookUpPSFont`, `GetPSFontAFM`, `PSRegisterFont`, `ComputePSCharWidth`, `GeneratePSWord` | `printfont_Lookup`, `printfont->widths[]`, `printdev_SetFont`, `printdev_ShowText`; no encoding tables, no composites (WinAnsi covers Latin-1) |
| `print::PSNewPage`, `PSRegisterCleanup` | `print_NewPage`, `print_RegisterCleanup` |
| `textview_insetdata` union with `class bpv *` etc., in `textview.H` | plain header `txtvpse.h` (installed), with `struct bpv *` and other forward declarations |
| `textview` data members `cachedlayout`, `cachedlayoutplan`, `cachedplanwid/hgt` | none: layout is owned by the print call and freed at its end (see 5) |
| `this->GetPrintOption(A_...)` | not needed in 3a; later steps call `textview_GetPrintOption` (already in `view`) |
| `//` comments, `inline`, default `NULL` args | `/* */`, none |
| `QSORTFUNC(tabsortsplot)` | a plain cast; `qsort` with an `int` comparator |
| `static class style *sty = new style` (footnote styles) | later (4) |
| `textps_header` with scratch `text`/`textview` | later (5) |

No templates, exceptions, references or multiple inheritance in these parts.

Defects in the 8.0 code that I will not copy (all found while reading, each
needs a fix in the port):

1. `SlurpWord` recurses once per skipped inset or hidden word
   (`SlurpWord(slurp); return;`). A long hidden section would overflow the
   stack. The port loops.
2. A hidden **last** word is kept (the code returns at the EOF marker before
   the hidden test, and says so in a comment). The port turns it into a
   zero-length word so the EOF marker survives and nothing prints.
3. `LexerGetChar` for char-array lexers indexes with a signed `char`.
   Latin-1 bytes give a negative index into the width table. (Needed by
   later steps; I use `unsigned char` throughout.)
4. Word widths are truncated to 1/10 point per character
   (`(long)(width*10.0)`), so a 10-letter word is on average 0.5 pt shorter
   than the PDF text really is. The port sums AFM units for the whole word
   and converts once, with rounding.
5. `MagicFootnoteStyle` dereferences `tmpsty->env` without a NULL check
   (step 4's problem; noted so it is not forgotten).
6. Control bytes (below 32, and 127) reach the output. The port drops them
   from words; the AFM width is 0 for them anyway.
7. `PushStyle` ignores `style_Ems`/`style_Lines` units (`ParseUnit` returns
   0); 6.3.1's own `CVDots` does the same. Kept as is.
8. Styles are never purged during layout (the call is commented out as "not
   worth the effort"), so memory grows with the number of style runs, about
   200 bytes per run. Acceptable; noted.

## 5. `textv.ch` and `bpv.ch` changes, and the rebuild question

### 5.1 Design

`textv.ch` gets **overrides only**, no new methods, no classprocedures, no
data fields:

```
    PrintDevDoc(struct printdev *d, long pagew, long pageh);
    PrintDevRect(struct printdev *d, long logw, long logh, struct rectangle *visrect);
    GetDevPrintInterface(char *type) returns void *;
    DesiredPrintSize(long w, long h, enum view_DSpass pass, long *dw, long *dh);
```

(The first three are the prompt's; `DesiredPrintSize` is question 4.) The
8.0 per-textview cache fields are not needed: each print call builds its
layout locally, prints it and frees it. That also removes 8.0's
"destroy the old layout first" step. The "text" interface structs go in a
new installed header, `txtvpse.h`, not in `textv.ch`.

`bpv.ch` gets one override, `GetDevPrintInterface(char *type) returns void *;`.
`bpv.c` returns, for `"text"`, a pointer to a function-static
`struct textview_insetdata` with `type = textview_NewPage` and `u.NewPage =
self` (as 8.0's `bpv.C:256-267`), else NULL. `bp.ch` is **not** touched: 6.3.1's
`bp` has no page number, and the page-number reset is deferred (question 6).

### 5.2 Verified, not assumed

I copied both `.ch` files to the scratchpad, added exactly those lines, ran
`build/bin/class -s -pe -I build/include/atk` on them, and diffed against the
output for the unmodified files:

- `textv.ih`: **identical**. `textv.eh` differs only by three added
  prototypes and the three filled method-table slots (and `VERSION` does not
  change).
- `bpv.ih`: **identical**. `bpv.eh` differs by one prototype and one slot.

The installed `.ih` files do not change, so no subclass (about 25 textview
subclasses, `messages` among them) needs recompiling, and the playbook's
"`.ch` install propagation" hazard does not apply. **No full `make Clean;
make World` is needed.**

What Gate 2 does need (all mine to run, none is a full rebuild):

1. `src/atk/text/Imakefile` changes (OBJS, the `textv.do` multi-object line,
   one `InstallFile`), so `cd src/atk/text && make Makefile && make depend`
   (or the tree's normal depend step for that directory) to regenerate the
   Makefile and dependencies.
2. `cd src/atk/text && make install`: rebuilds `textv.do`, `bpv.do`,
   `libtext.a`, installs `libtext.a` into `build/lib/atk/` and `txtvpse.h`
   into `build/include/atk/`.
3. Relink `runapp` (text is in `ATKLIBS`): `cd src/atk/apps && make runapp &&
   install -m 755 runapp ../../../build/bin/runapp`. I will check first with
   `nm -g build/bin/runapp | grep textview__Print` that textview really is
   static there.
4. `cd src/atk/printdev && make printtexttest.test`.

I will ask at Gate 2 only if one of these fails.

Also checked: `class_NewObject("textview")` works headless (scratchpad probe:
`text` read from `ez.help`, 36967 characters, textview created and given the
data object, no window, no X). The driver can therefore build a textview the
same way `printjobtest` builds a raster view. `matte_Create` (used to find
the view behind an inset) needs a class named `"view"`-derived; it prompts
interactively otherwise (`matte_PromptForViewName`), so the port tests
`class_IsTypeByName(viewType, "view")` first, as 8.0 and `drawtxtv.c` do.

## 6. How emission maps onto `printdev`

All coordinates stay in points, y up; `txtvps.c` keeps 1/10-point integers
internally and converts with `ToPS`.

| 8.0 PostScript | `printdev` call |
|---|---|
| `%g tL` (set baseline) | no state; the baseline `y = ToPS(pageposy - (line.baseline + run.baselineoffset))` is computed per word |
| `tF<n> <size> scalefont setfont` | `printdev_SetFont(d, run->font, run->fontsize)`; I call it whenever font or size changes and reset the tracking at every page and after a line `Restore`. `pdfdev`'s font state is not part of Save/Restore (checked) |
| `GeneratePSWord` | `printdev_ShowText(d, x, y, bytes, len)` per word, with control bytes dropped. One call per word keeps justified spacing exact |
| `tU` underline, overbar, strikethrough (`x0 x1 yoff width tU`) | `printdev_Rect(x0, y+yoff-w/2, x1-x0, w)` then `printdev_Fill()`: no state change. The offsets use `printfont` metrics as 8.0 used AFM fields: underline at `underlinepos`, overbar at `ascender + underlinethick` (or 1000 - thick if the ascender is 0), strikethrough at `xheight/2` (500 if 0) |
| `tBox` dotted box | `Save`, `SetLineWidth`, `SetDash(1, 2)`, `MoveTo`/`LineTo` x3, `ClosePath`, `Stroke`, `Restore` |
| per-line `clip` (when `clipline >= 0`) | `Save`, `ClipRect(0, top - clipline, colw, clipline)`, ... `Restore` |
| `print::PSNewPage(n)` | `print_NewPage(n)` at the start of every page |
| colour (8.0 has none) | `printdev_SetRGB(r, g, b)` when a run's colour changes; `Restore` resets it, so tracking is reset after a clipped line |
| header, footer, background view, view words, footnote rule | later steps |

Tab leaders (the `tabfill` string repeated across a tab gap) become repeated
`ShowText` calls, as 8.0's loop.

## 7. How styles map onto `printfont`

`textps_style` keeps its fields but `afm`, `encoding` and `fontindex` become
one `struct printfont *font`. Resolution at push time:

- family: the style's `GetFontFamily`, else inherited; faces:
  `(parent | added) & removed` as 8.0, then masked to `fontdesc_Bold |
  fontdesc_Italic` (1 and 2, the same values as `printfont_BOLD` and
  `printfont_ITALIC`; shadow, fixed and the rest are ignored);
  `font = printfont_Lookup(family, faces & 3)`.
- **AFM guard.** `printfont_Lookup` always returns a font with metrics
  (Courier fallback) except when `calloc` fails. A small `FontFor()` helper
  turns a NULL into a static Courier-metric font struct, so no layout code
  ever dereferences NULL.
- size: integer points, as 8.0 (relative sizes via `style_PreviousFontSize`);
  clamped to at least 1.
- width: `font->widths[byte]` in 1/1000 em; a word's width is the sum of its
  units times `size * RESOLUTION / 1000`, rounded once.
- `DefaultStyle`: `print.bodyfont` else `bodyfont` preference through
  `fontdesc_ExplodeFontName`, else Andy 12 (as 8.0). Andy maps to Times,
  AndySans to Helvetica, AndyType to Courier (`printfont` family table).
  Unknown families map to Courier, as in 8.0.
- margins, indent, justification, script, spacing, tab stops, `tabfill`:
  as 8.0's `PushStyle`. Unit conversion: 8.0's `ParseUnit` constants agree
  with 6.3.1's `style.c` (`CVDots`): inches operand is 1/65536 in., cm
  likewise, and 8.0's cm factor is the more accurate one. I will confirm with
  a fixture that has a measured one-inch left indent.
- miscflags: Underline, OverBar, StrikeThrough, DottedBox drawn; Hidden
  suppresses the word.
- colour: 6.3.1 stores it as the style attribute `"color"` (name or `#hex`;
  `text.c:1926`, and the troff path calls `print_LookUpColor`). 8.0's printing
  ignores it. Question 3.

## 8. Line-height proposal

**Keep 8.0's heuristic** (ascent = size, descent = size/6, empty line =
1.1667 size) for 3a. Reasons:

| Font, 12 pt | 8.0 heuristic | AFM ascender + descender |
|---|---|---|
| Times | 14.0 pt (46 lines on a 648 pt column) | (683 + 217)/1000 x 12 = 10.8 pt (60 lines) |
| Helvetica | 14.0 pt | (718 + 207)/1000 x 12 = 11.1 pt |
| Courier | 14.0 pt | (629 + 157)/1000 x 12 = 9.4 pt |

Ascender plus descender is the glyph extent, not leading: used directly it
gives solid, cramped text about 23 percent tighter than 8.0, and it differs
by font family so a line mixing Times and Courier would change height. The
heuristic gives 1.17 x size, which is ordinary single-spaced leading and what
8.0 users saw. Design section 11 asks to "use AFM ascender and descender but
compare against 8.0 so pagination does not change"; those two goals
conflict, and I resolve them in favour of unchanged pagination. AFM metrics
are used where they were in 8.0: underline, overbar, strikethrough and box
positions. If wdc prefers AFM-based heights, it is a two-line change
(`tmpabove`/`tmpbelow` in `LayoutOneLine`) plus a leading term. Question 1.

## 9. Page geometry (step 3)

Default plan, unchanged from 8.0: one column per page, left and right margin
90 pt (`textps_DefaultMargin`), top and bottom 72 pt, so Letter gives a 432
by 648 pt text block. The column plan, parts, layout history and `NextColumn`
are ported as in 8.0 (they carry the page-break logic: `breakable` 3 = next
column, 4 = next page, 5 = end), but only the single-column plan is built in
3a (the two-column plan and layout insets come later).

`bp` insets: `SlurpWord` finds the inset's view through the `dictionary`
(`matte_Create` only for a type that is a `view`), asks
`view_GetDevPrintInterface(v, "text")`, and for `textview_NewPage` makes a
`wordflag_Spec` word with `breakable = 4`. To avoid instantiating views we do
not need yet, the 3a port creates a view only when it is already in the
dictionary (the on-screen case) or when `vref->viewType` is `"bpv"`; every
other inset is counted and skipped without being created.

**Skipped insets.** Any other inset reserves no space and contributes no
word. They are counted per job; if the count is above zero `PrintDevDoc`
writes one line to stderr at the end:
`print: N inset(s) not printed` (the driver checks for it). Also skipped:
footnote text (the main-text superscript number is not drawn either).

`PrintDevRect` uses `CreateRectLayoutPlan` (one column, no repeat), lays the
text out and prints that column; page breaks have no effect. It is used by
tests directly in 3a.

`PrintDevDoc` on an empty text prints one blank page (as 8.0). A NULL data
object prints nothing, so the job reports "no pages".

## 10. Tests

**Driver:** new `src/atk/printdev/printtexttest.c` (built on demand like
`printjobtest`, Imakefile rule `printtexttest.test`):
`printtexttest.test <outdir> <file.ez|file.help>...`. For each file: read a
`text` object (`class_NewObject("text")` + `dataobject_Read`, as
`printjobtest` does for rasters), make a `textview`, then run the **real print
path**: `print_BeginJob` (PDF), `view_PrintDevDoc`, `print_EndJob`, and the
same for the PostScript backend. It writes `<name>.pdf`, `<name>.ps`, and
`<name>.expected` (the text's characters with inset placeholders removed,
whitespace squeezed, for the oracle). Subcommand `rect`: prints one fixture
through `PrintDevRect` into a 300 x 200 box at a margin. It prints PASS/FAIL
lines for what it can check itself (page counts, the stderr skipped-inset
note, no job left open, cleanups run).

**Fixtures** (written by me, `revival/tests/print-tests/text/`):

| File | Exercises |
|---|---|
| `plain.ez` | paragraphs, blank lines, tabs, one over-long word (character split), Latin-1 letters, no trailing newline |
| `styles.ez` | bold, italic, bold italic, three families, relative sizes, left indent, hanging indent, right margin, the four justifications, underline, overbar, strikethrough, superscript, subscript, a hidden run with known absent text, a colour attribute |
| `pages.ez` | about 150 lines and three `bp` insets at known places: expected page count known in advance |
| `skip.ez` | a non-bp inset (an `eq`) inline: layout must be unchanged and the skip note printed |
| `empty.ez` | empty text: one blank page |

plus six `build/help/*.help` files (`ez.help`, `help.help`, `fnote.help` for
footnote insets, a table help, a figure help, `text.help`).

**Checks** (a Python 3 script run with `-I`, `run-printtexttest` wrapper like
phase 2):

1. **Text oracle**: `gs -sDEVICE=txtwrite` output, whitespace removed, must
   equal `<name>.expected` whitespace-removed, in order. (Comparing without
   whitespace is deliberate: an over-long word is split across lines.) Where
   the fixture has no split word, also compare word by word.
2. Ghostscript `nullpage`: exit 0, empty stderr, on every PDF and PS.
3. `xrefcheck.py` on the PDFs (phase 1's script).
4. **Layout checks from `txtwrite -dTextFormat=0` (XML with boxes)**: no text
   outside the 90/72 margins; right edges of full-justified lines equal the
   right margin within 0.5 pt except last lines; baseline spacing 14.0 pt for
   12 pt text; left indent of the indented paragraph is exactly the style's
   value; page count of `pages.ez` and the help files equals the page count of
   the driver's own line count (computed from the layout, so a mismatch means
   a lost page).
5. PDF text content equal to PS text content per page (both devices run the
   same layout).
6. `SOURCE_DATE_EPOCH` reruns are byte-identical.
7. PNG renders in the scratchpad (`gs -sDEVICE=png16m -r100`) of
   `styles.ez`, `pages.ez` and two help files, for wdc to look at.

**GUI script for wdc**: `revival/tests/print-tests/ez-print-text-gui-test`
(prepared at Gate 3), modelled on `ez-print-gui-test`: scratch `HOME` with a
`preferences` that redirects `PDFPrintCommand` and `PDFPreviewCommand` to
`cp` into a scratch directory (never `~/preferences`), copies the styled
multi-page fixtures, runs `ez` on them from Terminal.app, then a `check`
mode counts pages and runs `gs` on the results.

## 11. Files I expect to touch

Tracked, edited:

| File | Change |
|---|---|
| `src/atk/text/textv.ch` | four `overrides:` lines (no other change) |
| `src/atk/text/bpv.ch`, `bpv.c` | `GetDevPrintInterface` override and body; include `txtvpse.h` |
| `src/atk/text/Imakefile` | add `txtvps.o` to `OBJS` and to the `textv.do` multi-object line; `InstallFile(txtvpse.h, ...)` |
| `src/atk/printdev/Imakefile` | `printtexttest.test` rule |

New:

| File | Content |
|---|---|
| `src/atk/text/txtvps.c` | the port (about 2000 lines), `AUXMODULE` of textview like `drawtxtv.c` |
| `src/atk/text/txtvps.h` | internal structs and constants |
| `src/atk/text/txtvpse.h` | installed: `textview_insettype`, `textview_insetdata`, getstring/getlayout structs, layout-plan structs, `textps_locatag` |
| `src/atk/printdev/printtexttest.c` | driver |
| `revival/tests/print-tests/run-printtexttest`, `check-text.py`, `ez-print-text-gui-test`, `text/*.ez` | tests and fixtures |
| this report; `print-phase3a-session.diff` at Gate 3 | |

`textv.c`, `bp.ch/.c`, `text.c`, `print.c`, `view.ch` are not touched.

## 12. Questions for wdc

1. **Line height.** Keep 8.0's heuristic (14 pt lines at 12 pt, my
   recommendation), or switch to AFM ascender/descender (10.8 pt, much
   denser)? See section 8.
2. **Page numbers.** 8.0 prints a default centred "- N -" header on every
   page but the first, through the header machinery that belongs to step 5.
   Multi-page output with no page numbers is awkward to inspect. Should 3a
   draw that one default line directly with `ShowText` (about 25 lines,
   replaced in step 5), or leave pages unnumbered until step 5?
3. **Colour.** 6.3.1 styles carry a `color` attribute and the old troff path
   printed it; 8.0's PostScript does not. Add it in step 2 (about 30 lines,
   `print_LookUpColor` plus `SetRGB`), or skip?
4. **Embedded text.** The prompt lists `GetDevPrintInterface("generic")`. If
   textview answers "generic" with no `DesiredPrintSize` of its own, a
   container that sizes it would reach `view_DesiredSize` with pixel
   arguments (the lazy-linking hazard). I propose also overriding
   `DesiredPrintSize` in 3a (lay out at the given width, return the height;
   about 25 lines). Alternative: return NULL for "generic" until step 6.
5. **Margins.** Keep 8.0's 90 pt side and 72 pt top/bottom margins (a 6 inch
   measure on Letter), or 72 pt all round?
6. **`bp` page numbers.** I propose deferring them to step 5: in 3a nothing
   shows a page number, so a stored number would have no effect, and it needs
   data fields in `bp.ch` (which, unlike the overrides above, is a real
   change to a class). Agreed?
7. **Skipped-inset note.** One stderr line per job
   (`print: N inset(s) not printed`). Acceptable, or should it also go to the
   message line from `ez`?
8. **Unknown font families** fall back to Courier, as in 8.0 and
   `printfont`. Times might be friendlier for text; it is a `printfont`
   decision, not 3a's. Leave?

Nothing was refused by the permission system. No build was run. At Gate 2 I
expect to build with `make install` in `src/atk/text` plus the `runapp`
relink (section 5.2), not a full rebuild.

## 13. Decisions after Gate 1 (from wdc) and how they landed

1. Line height: 8.0's heuristic kept, with 8.0's interline and
   interparagraph spacing (`GetNewInterlineSpacing`, `GetNewInterparagraphSpacing`
   in `PushStyle`; the maximum spacing is added in `LayoutOneLine`). Checked by
   the fixture: 14 pt lines at 12 pt, 22 pt with 8 pt interline spacing, and
   18 pt extra after a paragraph.
2. Page number: "- N -" at the **bottom** centre, baseline 36 pt from the
   bottom, 10 pt Times, on every page. It is one function,
   `DrawDefaultFooter`, called once per page, so step 5 can replace it.
3. Colour: the style attribute `color` (name or `#hex`) through
   `print_LookUpColor` and `printdev_SetRGB`. **Found on the way:**
   `print_LookUpColor` read named colours only from
   `$XBASEDIR/lib/X11/rgb.txt`, which does not exist with XQuartz, so every
   name came back black (hex worked). `print.c` now also tries
   `/opt/X11/share/X11/rgb.txt`, `/usr/share/X11/rgb.txt` and
   `/usr/X11R6/lib/X11/rgb.txt`. This helps the old troff path too.
4. `DesiredPrintSize` override: done (lays out at the given width with a tall
   rectangle plan and returns the summed line heights). `"generic"` answers
   `this`.
5. Margins: 72 pt on all four sides (468 pt line, 648 pt column on Letter).
6. `bp` page-number resets: deferred to step 5. `bp.ch` is untouched.
7. Unprintable insets: a placeholder line, no view created and no size asked.
   Dashed gray rectangle, full text width, about one line tall, containing the
   italic gray text "A <class> inset could not be printed", where the class
   is the dataobject's class (`class_GetTypeName(vref->dataObject)`, else the
   view type). The count: `PrintDevDoc` stores it on the text's data object as
   the property `printinsetsskipped`; any caller reads it with
   `view_GetPrintOption(v, atom_Intern("printinsetsskipped"))`, which reaches
   the textview through `scroll` and `matte` (phase 2's delegation). **No
   `print.ch` change and no `.ih` change anywhere**, so no rebuild.
   `frame_PrintCmd`/`frame_PreviewCmd` now say, for example, "Print request
   submitted (2 insets could not be printed)." The stderr line stays:
   `print: 2 insets could not be printed`.
8. `printfont` fallback: unknown family names containing "type", "mono",
   "fixed" or "courier" get Courier; "sans", "helvetica" or "arial" get
   Helvetica; everything else Times (case-insensitive). The fixture driver
   checks ten names, including the empty string.

## 14. What was built (Gate 2)

Tracked files edited:

| File | Change |
|---|---|
| `src/atk/text/textv.ch` | four overrides: `PrintDevDoc`, `PrintDevRect`, `GetDevPrintInterface`, `DesiredPrintSize` |
| `src/atk/text/bpv.ch`, `bpv.c` | `GetDevPrintInterface` returning the "text" page-break data |
| `src/atk/text/Imakefile` | `txtvps.o` in `OBJS` and in the `textv.do` list; installs `txtvpse.h` |
| `src/atk/frame/framecmd.c` | message with the unprintable-inset count; includes `atom.ih` |
| `src/atk/support/print.c` | `rgb.txt` search paths |
| `src/atk/printdev/printfont.c` | family fallback (`GuessFamily`), unknown default Times |
| `src/atk/printdev/Imakefile` | `printtexttest.test` rule |

New files: `src/atk/text/txtvps.c` (about 1500 lines, ANSI, full prototypes, no
scanf), `txtvps.h`, `txtvpse.h` (installed); `src/atk/printdev/printtexttest.c`;
`revival/tests/print-tests/run-printtexttest`, `check-text.py`,
`text/{plain,styles,script,pages,skip,empty}.ez`.

Compile status: `txtvps.c`, `bpv.c`, `framecmd.c`, `print.c`, `printfont.c`,
`printtexttest.c` all compile with the tree's flags and `-Werror` set; only the
tree-wide pre-existing warnings (`/*` in `allsys.h`, K&R `NewString`/class
macro notes). `txtvps.c` also uses 8.0's `ParseUnit`, tab merging and
justification code as ported.

Differences from the Gate 1 plan:
- Page breaks and the page loop are in (they are needed to print at all).
  The history and plan structs have no locatag or footnote members yet.
- `bpv` is also recognised without creating a view: if the viewref type is
  `"bpv"` and no view is cached, it is a page break. A cached view is asked
  through `GetDevPrintInterface("text")`.
- The 8.0 defects in section 4 are fixed: `SlurpWord` loops (no recursion), a
  hidden last word becomes an empty EOF word, unsigned chars throughout,
  per-word width rounding, control bytes dropped. A case the Gate 1 list missed:
  8.0 popped the root style when an inset or hidden word ended the text,
  reading `stylestack[-1]`; the default style now has `endpos = -1` and an
  inset or hidden run at the very end becomes an EOF word.
- A placeholder always starts its own line (`LayoutOneLine` looks one word
  ahead), and a line cut short by one is not stretched to full width.

Build commands used (none was a full rebuild):

```
cd src/atk/text && make Makefile && rm -f textv.o bpv.o && make install
cd src/atk/printdev && make install && make printtexttest.test
cd src/atk/support && make install
cd src/atk/frame && make install
```

**Build lesson.** `textv.o` is not rebuilt when only `textv.eh` changes (the
dependency is missing), so after the `.ch` edit the installed `textv.do` had
no `PrintDevDoc` in its method table and the driver printed 0 pages. `rm -f
textv.o` before `make install` fixed it. Anyone changing overrides in a `.ch`
should do the same (and `bpv.o`).

## 15. `runapp` relink (done by wdc after the refusal)

`textview` is static in `runapp` (`nm -g build/bin/runapp | grep
textview__Print` showed the old `Print`). The sandbox refused

```
cd .../src/atk/apps && install -m 755 runapp ../../../build/bin/runapp
```

so I stopped that line and did not retry it another way. Nothing in the
headless tests needs it (they load `textv.do`), but `ez` needs it for File >
Print to use the new code. Because `libtext.a` and `libframe.a` were rebuilt
after my relink, please run:

```
cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make runapp && install -m 755 runapp ../../../build/bin/runapp
```

## 16. Gate 2 results

`revival/tests/print-tests/run-printtexttest <outdir>` (scratch `HOME`,
`SOURCE_DATE_EPOCH=1700000000`): driver **ALL PASSED**, checker **ALL PASSED**,
207 PASS lines, 0 FAIL. Run on `plain`, `styles`, `script`, `pages`, `skip`,
`empty` and the help files `ez` (18 pages), `text`, `ezstyle` (9), `fnote`
(4 pages, 3 placeholders), `figure` (19 pages, 1 placeholder), `eq` (9).

| Check | Result |
|---|---|
| `gs` `nullpage`, exit 0 and empty stderr, every PDF and PS | pass |
| text oracle: `txtwrite` text of the PDF equals the document text, ignoring whitespace, page footers, placeholder lines and dot leaders | pass on all 12 documents; the over-long word (split by characters), Latin-1 letters and a file without a final newline are in `plain` |
| PostScript text equals PDF text | pass (not asked for `script`: `txtwrite` orders sub/superscripts differently for the two formats; layout checked by position instead) |
| hidden text absent | pass (`zzhidden` words) |
| margins | all text inside 72 pt; justified lines end at 540 pt (+-1.6 for `txtwrite` rounding); first baseline 84 pt |
| line spacing | 14 pt; 22 pt with interline spacing 8; 32 pt after a paragraph with 18 pt spacing |
| styles | left, right, centred, both; 1 in indent starts at 144 pt; hanging indent 72 then 108; both margins 1 in; right-aligned tab (all tabs cleared first) reaches its stop; sizes 20, 12 and relative; all six faces used; red and blue set; underline, overbar, strikethrough rules and a dotted box drawn; dot leaders |
| sub/superscript | 10 pt spans 2 pt below and 6 pt above the baseline |
| pages (`pages.ez`) | 4 pages; page 2 starts at "Line 41", page 4 at "Line 101" (both `bp` insets), at most 46 lines per page, footers "- 1 -" to "- 4 -" at the bottom centre |
| placeholder (`skip.ez`) | one dashed box at the left margin naming `fnote`, count 1, stderr line |
| empty text | one blank page |
| `-rect` | text in a 300 x 200 box prints; `DesiredPrintSize(300)` = 300 x 588 |
| `printfont` fallback | 10 names correct |
| reruns | `styles.pdf` byte-identical across runs |
| regression | `run-printjobtest` still ALL PASSED |

PNG renders for wdc, in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png3/`:
`styles-1.png`, `styles-2.png` (the styled fixture), `skip-1.png` (placeholder),
`ez-1.png` (first page of `ez.help`), `fnote-2.png`. I looked at `styles-1`,
`styles-2`, `skip-1` and `ez-1`. Output PDFs and PostScript are in
`.../scratchpad/p3/`.

## 17. Open items and surprises

- The `runapp` install (section 15).
- Not exercised: `ez` GUI printing (Gate 3 script), the real `lpr`, Preview.
- Memory grows with style runs (styles are freed only at the end of a print
  call); noted in section 4, not a problem for the help files.
- Step 3 remaining work for Gate 3: the multi-page help files are already
  printed here; Gate 3 adds the `ez-print-text-gui-test` script and the session
  diff.

Update: after the refusal wdc ran the relink himself (`make dependInstall` in
`src/atk/apps`); its log shows `runapp` relinked against the current
`build/lib/atk/libtext.a` and installed. I did not inspect `runapp` (those
commands were refused too); the GUI test is the confirmation.

## 18. Gate 3: step 3 (pagination and page breaks)

`run-printtexttest` now also prints six long help files: `prefs` (42 pages),
`zip` (29), `raster` (26), `table` (23), `setup` (21), `msgs` (16), besides `ez`
(18), `ezstyle` (9), `figure` (19), `eq` (9), `fnote` (4), `text` (2). The
`prefs`, `zip`, `raster`, `table` and `setup` help files contain `bp` page
breaks. Result: driver ALL PASSED, checker ALL PASSED, 287 PASS lines, 0 FAIL
(text oracle, `gs` validity, PDF/PS text equality on every one; PDF and
PostScript page counts agree). Page breaks and the bottom-centre "- N -" are
covered by `pages.ez` (4 pages: breaks land at "Line 41" and "Line 101", at most
46 lines a page, footers "- 1 -" to "- 4 -" at y = 756 from the top) and by the
checks on `plain`. Page-number resets on `bp`: deferred to step 5, as decided.
Placeholders: `fnote.help` (3) and `figure.help` (1) print with their counts.

**GUI script for wdc:** `revival/tests/print-tests/ez-print-text-gui-test`
(`setup`, `run`, `check`), from Terminal.app with XQuartz up. It uses a scratch
`HOME` whose `preferences` has `PDFPrintCommand: cp %s <scratch>/out/printed-$$.pdf`,
`PDFPreviewCommand: cp %s <scratch>/out/previewed-$$.pdf` and `PrintMethod: pdf`;
it sets `DISPLAY=:0`, keeps `XAUTHORITY`, and removes any stale copied fixture
before copying. `run` opens `styles.ez`, `pages.ez` and `skip.ez` in turn and
files each document's PDFs under its own name. Message lines to expect, after
File > Print and File > Preview in each:

| Document | Print | Preview |
|---|---|---|
| `styles.ez` (2 pages) | "Print request submitted." | "Preview window should appear soon." |
| `pages.ez` (4 pages) | same | same |
| `skip.ez` (one footnote inset) | "Print request submitted (1 inset could not be printed)." | "Preview window should appear soon (1 inset could not be printed)." |

`check` lists the six PDFs, page counts (2, 4, 1), `gs` stderr (should be
empty), the footer and placeholder text of each printed PDF, and any leftover
temporary PDFs (preview mode leaves its own by design). I did not run `ez`.

## 19. Lessons and fixes to remember

- **Stale `.o` after an `overrides:` change.** `textv.o` (and `bpv.o`) are not
  rebuilt when only the generated `.eh` changes, so the installed `textv.do`
  had no `PrintDevDoc` in its method table and jobs printed 0 pages. `rm -f
  textv.o bpv.o` before `make install` fixes it. Needed whenever overrides are
  added to a `.ch` whose class file defines the method table.
- **`print_LookUpColor` and `rgb.txt`.** Named colours only came from
  `$XBASEDIR/lib/X11/rgb.txt`; with XQuartz that file does not exist, so every
  name was black. `print.c` now also tries `/opt/X11/share/X11/rgb.txt`,
  `/usr/share/X11/rgb.txt` and `/usr/X11R6/lib/X11/rgb.txt`.
- **`.ez` files and newlines.** In a datastream a single newline in the file is
  a space; a real newline is two. Fixture writers must double them.
- **`dataobject_Put` of `printinsetsskipped`** does not mark the document
  modified (confirmed in review).

## 20. Files and diff

`print-phase3a-session.diff` (tree root): `fossil diff` of the eight tracked
files in section 14, then the new files (`txtvps.c`, `txtvps.h`, `txtvpse.h`,
`printtexttest.c`, `run-printtexttest`, `check-text.py`,
`ez-print-text-gui-test`, the six `text/*.ez` fixtures). Nothing was committed.
To add for a commit: those new files and this report. `.o`, `.do`, `.ih`,
`.test` and `Makefile` outputs are build products and not part of it.
