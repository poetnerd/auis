# print-phase3c REPORT

## 1. Status

**Gate 3 complete** (step 7, contents and index; the nullview fix from the
Gate 2 review is in section 15). Sections 2 to 8 are the Gate 1 design, 9 to 14
are Gate 2, and 15 to 21 are Gate 3. Where a later section differs, it wins. The
session diff is `print-phase3c-session.diff` in the tree root. At Gate 1 no
tracked file was edited; the only thing built was a throwaway probe in the
session scratchpad (section 3).

## 2. What I read

`sonnet-playbook.md`, `print-phase3c-prompt.md`, `pdf-printing-design.md`
(whole), `postscript-printing-model.md` (2.1, 2.4, 4.8, 4.9, 7),
`print-phase3b-REPORT.md` (whole). Our tree: `txtvps.c` (slurper, line breaker,
`LayoutText`, `PrintColumn`, `PrintDevDoc`/`Rect`/`DesiredPrintSize`), `txtvps.h`,
`txtvpse.h`, `matte.c` (`Create`, `LinkTree`, print delegation), `view.c`
(print defaults), `rastvaux.c` (`DesiredPrintSize`, `PrintDevRect`),
`nullv.c`, `drawtxtv.c`/`textv.c` (view cache), `content.c/.ch`,
`tindex.c/.ch`, `headrtv.c`, `print.c` (`RegisterCleanup`), the test driver
and runner. 8.0 `txtvps.C` (1060-1215, 1340-1362, 1540-1565, 1670-1695,
2980-3012, 3304-3720), `tindex.C` (`BuildIndexText`), `content.C`,
`tpls/contenttab.tpl`, `tpls/index.tpl`, `textview.C` (`GetPrintOption`).

## 3. Findings that shape the design

1. **Headless inset views work.** Probe
   (`scratchpad/probe/probe.c`, built like `printtexttest.test`, run with no
   display): read a text holding an inline `rasterview` and an embedded
   `textview`; `matte_Create(vref, parentTextview)` for each; then
   `GetDevPrintInterface("generic")`, `DesiredPrintSize`, `GetPrintOrigin`,
   `PrintDevRect` inside a job, `view_Destroy`. Result: no crash, valid PDF
   (`gs` nullpage 0), the raster drew (viewed the PNG) and the inner text
   printed. `view_GetIM()` was NULL at every level, as expected headless.
   `DesiredPrintSize(72,72)` gave raster 269 x 216 (it ignores the request) and
   the inner textview **72 x 70** (it lays out at the width asked, so a
   72-point request is useless for text, see 4.2).
2. **`matte_Create` already does the `LinkTree`.** It calls
   `matte_LinkTree(self, parent)` and `view_LinkTree(child, matte)`, so the
   matte hangs below the parent textview. Nothing further needs linking.
3. **The screen and the printer share one cache.** `drawtxtv.c` and
   `CreateMatte` in `textv.c` use the same `dictionary_LookUp(textview,
   viewref)` + `matte_Create` + `viewref_AddObserver` as 3b's
   `InsetTextInterface`. `textview__FinalizeObject` destroys every view in that
   dictionary. So an inset view needs no cleanup of its own while its parent
   textview lives.
4. **The temporary note textviews are the one ownership problem.**
   `SimpleLayoutTextFinal` destroys them at the end of `LayoutText`, taking their
   dictionaries (and any inset views in a footnote body) with them, but the note
   *lines* were copied into the layout and are drawn later by `PrintColumn`. A
   word that points at a view would dangle (3b noted this for step 6).
5. **Most of the "tall inset" rule is already there.** `LayoutText` moves a line
   that does not fit to the next column, and keeps a first-in-column line that
   is too tall, clipped to the column (`clipline`). That is 8.0's behaviour.
6. **8.0 does not lay out twice.** Its `PrintPSText` lays out once, then "mashes
   the potato": walks the layout assigning page numbers to the contents/index
   tags (honouring `bp` page-number resets), builds the contents and index texts
   from them, and prints each as a separate document *after* the body, each
   restarting at page 1. (The prompt says "twice"; I found only one layout
   pass of the body.)
7. **`content` and `tindex` are dynamic (`.do`); `txtvps.c` is static.**
   `nm -g build/bin/runapp` has no `content__`/`tindex_` symbols. 6.3.1 has no
   public `StyleNameContentLevel`/`StyleNameIndexLevel`/`BuildIndexText`
   (8.0's three), and `index.tpl`/`contenttab.tpl` are not in our tree
   (8.0's `index.tpl` also embeds a `phlumph`, out of scope). Calling into
   `content.do`/`tindex.do` from static code would link fine and fail at run
   time (the `-undefined dynamic_lookup` trap). So the contents and index logic
   lives in `txtvps.c`, with no `.ch` change.
8. **`raster.help` has no raster insets in this tree.** The help files that do:
   `ezscan`, `headertxt`, `note`, `psinset`, `stroffet` (33 `rasterview`s in
   all). I will use those. There is no help file with an embedded text inset
   (`textview` inset); that needs a hand-made fixture (the probe's `mixed.ez`
   is a start).
9. **6.3.1 invisible index (`indexi`) text never prints** in the troff path
   (`NOPRINT`); the PDF printer must hide it too (4.7).

## 4. The design

### 4.1 Getting an inset's view, and freeing it

In `SlurpWord`'s inset branch, `InsetTextInterface` (3b) is generalised to
`InsetView(slurp, vref)`:

1. Look in the lexer's textview dictionary (`dictionary_LookUp(parview, vref)`).
2. If absent: `class_Load(viewType)`, require `class_IsTypeByName(viewType,
   "view")` (8.0's guard; **it also stops `matte_Create` from reaching
   `matte_PromptForViewName`, which would put up a prompt**), then
   `matte_Create(vref, parview)`, `dictionary_Insert`, `viewref_AddObserver`;
   on failure insert `textview_UNKNOWNVIEW`. Same code as the screen.
3. Ask `GetDevPrintInterface("text")` first (3b: bp, footnotes, headers and so
   on stay as they are). Else ask `"generic"`. Non-NULL: a **view word**. NULL:
   phase 3a's placeholder box and count, unchanged.

Created for every view type that loads (as 8.0 does), not only the three that
answer "generic" today: otherwise each phase 4 port would also have to edit a
list in `txtvps.c`. Cost: creating a view we then drop. Mitigation: Gate 2
prints every help file in the runner (zip, table, figure, eq, calc... all
present) headless; any view type that crashes on creation gets a documented
skip. See question 6.

**Freeing.** No new cleanup call. Views in a textview's dictionary die with that
textview, as on screen. The one exception (finding 4): `SimpleLayoutTextFinal`
stops destroying the temporary note textviews and instead moves them to a new
`owned` list on the *layout* (`struct textps_layout` gets `struct textview
**owned; int numowned`). `Layout_Free`, which every entry point already calls
after the last `PrintColumn`, destroys them. No `print_RegisterCleanup`
needed; "directly" in the prompt's terms. (If you prefer the registered
cleanup, it is a 6-line difference.)

### 4.2 Sizing

- **Never** `DesiredSize`; only `DesiredPrintSize` on a view that answered
  "generic".
- 8.0 asks `(72, 72, view_NoSet)`. That is right for a raster (fixed size)
  but wrong for our `textview` (probe: 72 x 70). So the ask is
  `DesiredPrintSize(linewidth_pt, columnheight_pt, view_NoSet, &w, &h)`: the
  width of the line the word would sit on and the column height. Raster
  ignores both; embedded text gives that width and its laid-out height. This
  differs from the prompt's literal `(72, 72)`; question 2. The result is cached
  on the word with the width it was asked for and recomputed only if the line
  width changes (a narrower retry across bands).
- A reply with `w <= 0` or `h <= 0` makes the word empty (nothing printed, no
  placeholder, not counted): headless `nullview` replies its preset 145 x 91, so
  that case is only theoretical.
- Embedded text sizes and draws by laying itself out again, so nesting costs
  two layouts per level (size, draw). Fine at the depth people use; noted.

### 4.3 Placement

New word kind `wordflag_View` (-2, free between Tab -1 and Spec -3). Word
fields: `struct view *v`, `deswidth`, `desheight`, `vheight`, `voff` (tmp-word
and line-word both). In `LayoutOneLine`:

- Measure: width = `deswidth`. Breakable after (1).
- If it is the first unbreakable string and wider than the line: **cut the
  word's width to what the line has left; do not scale**, as in 8.0
  (the placeholder / tab branch gets a third case). The *logical* width handed
  to the view stays `deswidth`; only the clip and the `visrect` are cut. (8.0
  passes the cut width as the logical width, which squeezes a raster. We do
  not.)
- Vertical: `GetPrintOrigin(deswidth_pt, desheight_pt, &x, &yoff)`, `voff =
  yoff * RESOLUTION` (8.0 passes RESOLUTION-scaled numbers where the method
  takes points; mine passes points). As in 8.0 and on screen (`drawtxtv.c`:
  `lineAbove = yoffset`, `lineBelow = height - yoffset`): `yoff` is the part of
  the inset *above* the baseline. The default origin is (0, 0), so an inline
  raster **hangs below the baseline**, with the text baseline at its top edge.
  A line holding only the inset is just the inset. Question 10.
- Line height: the per-word `tmpabove`/`tmpbelow` of 8.0 for view words.

### 4.4 Drawing

In `PrintColumn`, a view word: `printdev_Save`; `Translate(x, baseline -
(vheight - voff))`; `ClipRect(0, 0, cutwidth, vheight)`; `visrect = {left 0,
top vheight, width cutwidth, height vheight}`; `view_PrintDevRect(v, d,
deswidth, vheight, &visrect)`; `printdev_Restore`. Then `curfont = NULL` (the
view may have set a font) and the colour is reset the way the placeholder path
does. `miscflags = 0` (no underline across an inset). `PrintDevRect` for a
nested text sizes lines in points, so no unit conversion.

### 4.5 Tall inset (taller than a whole page)

Proposal: **continue it on the following pages**, losing nothing.

- Taller than the *remaining* page: moves to the next page (existing logic,
  finding 5).
- Taller than a *full column*: today's rule clips it at the page bottom and the
  rest is lost silently. Instead `LayoutText` keeps a "slice" state: it emits
  the first slice (the existing clipped line), then synthesises continuation
  lines, one per column, each a single view word with a `viewskip` offset
  (`k * columnheight`) and height `min(remaining, columnheight)`. Drawing a slice
  is the same Save/Translate/Clip/PrintDevRect with the translate shifted up
  by `viewskip` and the `visrect` set to the slice. A view that honours `visrect`
  (the raster does, see its `PrintDevRect`) draws only that part; one that does
  not (text) draws all of it and the clip trims it. About 60 lines in
  `LayoutText` and `PrintColumn`, using the column-advance code that exists.
- Fallbacks if you do not want it: (a) 8.0's clip, which is what the code does
  today, free; (b) shrink-to-fit for rasters only (not general: a text inset
  cannot be scaled). Question 1.

### 4.6 Safety argument for headless printing

1. Only these calls are made on an inset view: `GetDevPrintInterface`, then (if
   "generic") `DesiredPrintSize`, `GetPrintOrigin`, `PrintDevRect`. Never
   `DesiredSize`, `FullUpdate`, `InsertView`, `GetDrawable` or font-summary
   calls from the printer itself. The only path to `DesiredSize` is
   `view__DesiredPrintSize`'s default, which is reached only for a view that
   said "generic" and did not override `DesiredPrintSize`; today none does
   (`rasterview`, `textview` override it; `nullview` falls to the default,
   and its `ComputeArea` already returns early when there is no drawable).
2. The three classes were exercised by the probe with no display and
   `view_GetIM() == NULL` at the parent, matte and child: no crash.
3. No extra `LinkTree`: `matte_Create` has linked matte -> parent and child ->
   matte. Calling `view_LinkTree` or `InitChildren` ourselves would be the risk,
   not the cure (the ATK lazy-linking hazard is a view with no IM being *drawn
   or sized for the screen*, which this path never does).
4. In `ez`, the parent textview has an IM and the children inherit it. The same
   cached view the screen already uses is asked the same read-only questions.
5. `class_IsTypeByName(viewType, "view")` before `matte_Create` blocks the one
   interactive path in `matte_Create`.
6. Gate 2 repeats the probe's guarantee at scale: the runner prints every help
   file with insets headless, and a crash there stops the gate.

### 4.7 Contents and index

**Tags.** Always collected for a top-level text (cheap string copies), whether
or not contents print, because `$chapter`/`$section` need them. In the slurper,
where a style environment is pushed (initial chain in `InitLexer` and in
`SlurpWord`), if the style's name is on the contents list (`ContentsList`
environment/preference, else `chapter,section,subsection,paragraph,function`:
the same lists `content__InitializeObject` and `txttroff.c` use) or is `index`
or `indexi`, add a `textps_locatag {type, level, name, numstr, linenum,
pagenum, next}` and attach it to the new style run (`textps_stylerun` gets a
`locatag` pointer, reset in `SetStyleRun`). Name = the covered text up to the
first newline, trimmed, as `AddContentLabel`. Levels are *ranks among the
levels that occur in the document* (content.c `Enumerate` does the same), so a
document using only `section` and `subsection` numbers them 1 and 1.1. To know
which levels occur before numbering, one `text_EnumerateEnvironments` pre-scan
runs over the text. After each accepted line, any run on it with a tag
whose `linenum` is unset gets the line's index (8.0's `ResolveLocatags`).
Tags live on the layout and are freed with it.

**Invisible index.** A run in style `indexi` gets `style_Hidden` while
printing, so invisible index entries never print (as in the troff path).

**Page numbers: one pass, no second layout.** After the body is laid out once,
`AssignPageNumbers` walks the lines column by column using the same rule as the
page loop (a page ends at a `NewPage` column; a numbered `bp` sets the next
page's number) and stamps each tag with the page number *as printed*. Nothing in
the body layout depends on the contents or index, so there is nothing to
re-lay-out. The contents text and the index text are each laid out once, each
with a fresh column history. 8.0 does the same pass and prints these two texts
after the body, restarting at 1.

**Order and numbering of pages.** Proposal (question 3): **contents first,
body, index last.**
- Contents pages carry **no running header, footer or page number** and are not
  counted: the body still starts at page 1. (We have integer page numbers only,
  so no roman front matter.) The numbers in the contents are the body's printed
  page numbers.
- Index pages come after the body and continue its numbering and whatever
  header/footer is in force. They do not affect the numbers in the index.
- 8.0 prints both after the body and restarts each at 1; I think that makes
  a contents page numbered "1" after the last body page, hence the change.

To print the three pieces, the page loop in `PrintDevDoc` is factored into
`PrintPages(d, ly, history, ps)` and called three times (contents with an empty
pagestate and no default footer, the body as now, the index with the body's
pagestate).

**Options.** `docontents` / `doindex` / `enumcontents` read as `endnotes` is
today (`dataobject_Get` of the print option, else the preference): `PrintContents`
(environment `n`/`N` = off, else the profile switch, default off), `PrintIndex`
(same), enumerate = `AutoEnumerate` or `InitialChapNumber` set (environment or
preference), as 8.0's `textview::GetPrintOption`. No menu. Only for
`PrintDevDoc`, never for `PrintDevRect`. Not ported: 8.0's `IndexOnly`
(suppress the body), which is a troff-era switch.

**Contents page.** Built as a `text` in code (no template file): heading
"Contents" (14 pt Times-Bold), then one line per tag: indent `12 pt x
(level-1)`, the entry text (with its number if enumerating), a tab, the page
number; the tab is centred at 432 pt with the `. ` leader, as in
`contenttab.tpl` (centre-on-tab at 360 pt there). Laid out with the existing
engine (tab fields and leaders already exist).

**Index page.** Built as a `text` in code: heading "Index" (14 pt bold), a
letter head `- A -` (bold) when the initial changes, terms sorted
case-insensitively, `term++subterm` (8.0's convention) printed as an indented
subterm line, then `, 3, 5-7` with consecutive pages merged into a range and a
page repeated on one term printed once, exactly as `BuildIndexText`'s loop.
Single column, 10 pt. 8.0's `index.tpl` phlumph title is out of scope.

**Enumeration in the body.** With enumerate on, the numbers are computed by the
pre-scan (so the document is never edited, unlike the troff path, which inserts
the numbers and removes them again). Contents entries show them. The body
heading shows its number when the slurper pushes a character-array lexer
holding `"1.2  "` in the heading's own style (the footnote-mark mechanism).
Question 4.

**`$chapter` and `$section`.** `headrtv.c`'s expander currently drops them.
New in `txtvpse.h`: `textview_CHAPTERCHAR '\002'` and `textview_SECTIONCHAR
'\003'`, which the expander emits for `$chapter`/`$section` exactly as it emits
`PAGENUMCHAR`; `DrawHeaderFooter` substitutes the heading text in force (like
the page number). `$chapter` is the rank-1 heading, `$section` the rank-2
heading, text only (no number); a new rank-1 heading clears the section. A
header shows the headings in force at the **top** of its page and a footer those
at the **bottom** (a heading that begins on the page counts for its footer,
not its header), matching the existing "header from next page" rule. Question 5.

### 4.8 `.ch` changes and rebuild consequences

**None.** `content.ch`, `tindex.ch`, `textv.ch`, `view.ch`, `print.ch`,
`headrtv.ch`, `matte.ch` are not touched, so no `.ih`/`.eh` changes and **no full
`make Clean; make World`**. The changed headers are plain: `txtvps.h` (included
only by `txtvps.c`; internal) and `txtvpse.h` (installed; two new `#define`s;
includers `textrefv.c`, `texttagv.c`, `bpv.c`, `fnotev.c`, `headrtv.c`,
`txtvps.c`, none depends on the new names but the install refreshes them).
Steps (all mine except the relink):

```
cd src/atk/text && rm -f txtvps.o textv.o && make install
cd src/contrib/mit/util && rm -f headrtv.o && make install
cd src/atk/printdev && make printtexttest.test
```

For wdc, for `ez` File > Print only (headless tests load `textv.do`):
`cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`.
`nm -g build/bin/runapp` confirms `textview__PrintDevDoc` is static (T).
`headrtv` is dynamic. `rasterview` is dynamic (no relink needed for it).

## 5. Fixtures and checks

New in `revival/tests/print-tests/text/` (all hand-written ATK datastreams;
rasters from `build/lib/rasters/cube.raster`):

| File | Exercises |
|---|---|
| `inset-raster.ez` | text, an inline raster mid-paragraph, text after it |
| `inset-text.ez` | an embedded `textview` inset in a paragraph, wider than nothing (wraps at the line width) |
| `inset-tall.ez` | a raster scaled up to about 1.6 pages tall, between text paragraphs (slices), and a smaller raster near a page foot (moves whole) |
| `inset-wide.ez` | a raster wider than the line (clipped, not scaled) |
| `inset-mixed.ez` | raster, embedded text, `eq` (stays a placeholder), a footnote containing a raster, and a `nullview` |
| `contents.ez` | numbered headings (`chapter`, `section`, `subsection`) and `index`/`indexi` entries across about 6 pages, a `bp` that resets the page number, header/footer using `$chapter`/`$section` |

Help files added to the runner's list: `ezscan`, `headertxt`, `note`,
`psinset`, `stroffet` (rasters) and a headless sweep over every other help file
that has insets, for the creation risk. `printtexttest.c`: a stem suffix
`-contents` sets `docontents`/`doindex` (and `-enum` sets `enumcontents`) as
`-endnotes` sets `endnotes`.

Checks (`check-text.py`, `run-printtexttest`), all earlier checks kept:

1. **Raster inside its line, clipped:** inflate the PDF content streams (the
   checker already does) and find the image `Do` with its `cm`; its box lies
   inside the text column; for `inset-wide` the image's clip rectangle is the line
   width and the `cm` width is the unscaled width.
2. **Text inset:** its words are present once (text oracle) and their boxes are
   inside the inset's clip.
3. **Page break before a tall inset:** a raster that does not fit the remaining
   page starts at the top of the next page (`cm` y), with the text before it on
   the earlier page.
4. **Tall inset:** `inset-tall`: slices on consecutive pages, together exactly
   the raster's height, and the slice offsets run 0, H, 2H.
5. **Mixed:** printed insets present, `eq` placeholder counted
   (`printinsetsskipped` is 1), `nullview` drawn.
6. **Contents:** every entry's text and page number equals the page of the
   heading in the body (txtwrite per page), numbers like `1`, `1.1` when
   enumerating; contents pages have no footer text; the body's first page is "- 1 -".
7. **Index:** terms sorted, letter heads present, the page list of each term is
   the pages where its words are (txtwrite oracle), ranges merged, `indexi`
   text not on any page.
8. **`$chapter`/`$section`:** header shows the chapter at the top of the page
   and the footer the one at the bottom, on a page where a chapter starts.
9. **Headless:** driver ALL PASSED, `gs` nullpage clean for every document, PDF
   equals PostScript text, byte-identical rerun with `SOURCE_DATE_EPOCH`.
10. **Open footnotes** (`-openclose`), `run-printjobtest` and all 442 earlier
    PASS lines stay green.
11. PNG renders for wdc (`gs -sDEVICE=png16m -r100`): each new fixture, plus
    `ezscan` and `headertxt` page 1.

`ez-print-text-gui-test`: DOCS gains `inset-raster inset-text contents`; keeps
`-d` and the scratch `HOME`/preference redirects; checks the page counts and
(for `contents`) the contents page text. Printing from `ez` also exercises the
live (IM-linked) views; that is a step for wdc.

## 6. Files I expect to touch

Tracked, edited:

| File | Change |
|---|---|
| `src/atk/text/txtvps.c`, `txtvps.h` | view words (create, size, place, draw), slices, tags, page-number pass, contents and index builders, factored page loop, options, `$chapter`/`$section` substitution, owned-view transfer (about +700 lines) |
| `src/atk/text/txtvpse.h` | `textview_CHAPTERCHAR`, `textview_SECTIONCHAR` |
| `src/contrib/mit/util/headrtv.c` | expander emits the two characters for `$chapter` and `$section` |
| `src/atk/printdev/printtexttest.c` | `-contents` / `-enum` stem options |
| `revival/tests/print-tests/run-printtexttest`, `check-text.py`, `ez-print-text-gui-test` | fixtures and checks |

New: `revival/tests/print-tests/text/{inset-raster,inset-text,inset-tall,inset-wide,inset-mixed,contents}.ez`;
this report; `print-phase3c-session.diff` at Gate 3.

Not touched: any `.ch`, `content.c`, `tindex.c`, `matte.c`, `view.c`,
`rastvaux.c`, `Imakefile`s.

## 7. Questions for wdc

1. **Tall inset** (taller than a whole page): continue it across pages in
   slices (my proposal, nothing lost, about 60 lines more), keep 8.0's clip (free
   and loses the rest), or shrink-to-fit for rasters only?
2. **Sizing ask:** pass the line width and column height instead of the
   prompt's literal `(72, 72)`, because 72 makes an embedded text inset 72 pt
   wide? Rasters are unaffected.
3. **Contents/index placement:** contents before the body on unnumbered pages
   (body stays page 1), index after the body continuing the numbering. Or 8.0's
   order (both after the body, each restarting at 1)? Or contents *after the
   first page break* so a title page stays first?
4. **Number the body headings** when enumerating (a pushed lexer, no document
   edit), or number only the contents entries?
5. **`$chapter`/`$section`:** rank-1 and rank-2 headings, text without the
   number; header = headings in force at the top of the page, footer = at the
   bottom. OK?
6. **View creation:** create a view for every inset type that loads (as 8.0 and
   the screen do), validated by the headless sweep over all help files, or an
   explicit allow-list of view types?
7. **Hiding `indexi`** (invisible index entries) always, as the troff path does,
   and not porting `IndexOnly`?
8. **Index format:** single column, 10 pt, `- A -` heads, `term, 3, 5-7`, no
   phlumph title. OK?
9. **Fixtures:** `raster.help` has no raster insets here, so I use `ezscan`,
   `headertxt`, `note`, `psinset`, `stroffet`. OK?
10. **Inline raster alignment:** by the screen/8.0 rule an inset with no
    `GetPrintOrigin` hangs below the baseline (text baseline at its top edge).
    Keep that, or sit the inset on the baseline for views that report (0, 0)?

## 8. Surprises

- The 8.0 inset path passes the *cut* width as the logical width (squeezes a
  too-wide raster) and `GetPrintOrigin` receives `RESOLUTION`-scaled numbers
  where points are expected. Neither is copied.
- `GetPrintOrigin` is inherited as (0, 0) by every inset class in our tree
  (only `matte` and `scroll` forward it), so every inline inset hangs below the
  baseline.
- 8.0's own contents are printed after the body, restarting at page 1.
- I created and removed an empty stray file in `src/atk/printdev` while
  working out the build command; `fossil status` is unchanged.

## 9. wdc's answers to the Gate 1 questions

1 slice tall insets (clip only if slicing proves unworkable: it did not);
2 ask with line width and column height; 3 contents after a title page if the
document opens with one, else first; unnumbered; "Contents" heading; index last,
continuing the numbering; 4 number both the body headings and the contents
entries (print time only); 5 `$chapter`/`$section` as proposed; 6 create views
for every inset type that loads, with a headless sweep and a deny-list;
7 always hide `indexi`, no `IndexOnly`; 8 index as proposed with a plain
"Index" heading; 9 help files `ezscan`, `headertxt`, `note`, `psinset`,
`stroffet`; 10 inline insets hang below the baseline. (3 to 5, 7 and 8 are
Gate 3.)

## 10. What was built (Gate 2: embedded insets)

| File | Change |
|---|---|
| `src/atk/text/txtvps.h` | `wordflag_View` (-2); view fields on the word and tmp-word structs (`v`, `deswidth`, `desheight`, `askw`, `vheight`, `voff`, `viewskip`, `visheight`); `owned` list on `textps_layout` |
| `src/atk/text/txtvps.c` | `InsetView` (replaces `InsetTextInterface`; finds the "text" interface, else creates a matte view for any viewtype that loads and is a view and keeps it if it answers "generic"); `NoPrintViews` deny-list (empty); `MeasureView`; view words in `LayoutOneLine` (measure, cut at the margin without scaling, line height from `GetPrintOrigin`); `SliceLine` and the slice state in `LayoutText`; `DrawViewWord` in `PrintColumn`; note-body textviews now pass to the layout (`SimpleLayoutTextFinal(stat, keep)`, freed by `Layout_Free`); `textview__PrintDevRect` plans a column one point taller than the rectangle |
| `revival/tests/print-tests/run-printtexttest`, `check-text.py` | six new fixtures, five raster help files, a 17-document headless sweep, new checks |

New: `revival/tests/print-tests/text/inset-raster.ez`, `inset-wide.ez`,
`inset-text.ez`, `inset-move.ez`, `inset-tall.ez`, `inset-mixed.ez`.

No `.ch` changed, so no `.ih`/`.eh` changed and no full rebuild. Compile
status: `txtvps.c` compiles with the tree's flags; the only warnings are the
tree-wide "without a prototype" ones. Build commands used:

```
cd src/atk/text && rm -f txtvps.o textv.o && make install
cd src/atk/printdev && make printtexttest.test
```

Differences from the Gate 1 plan:
- `textview__PrintDevRect` needed a fix found by the new fixture: a line that
  exactly fills the rectangle did not "fit" by the column rule (`>=`), so an
  embedded text inset sized by `DesiredPrintSize` lost its last line. The column
  now reaches one point below the rectangle.
- A tall inset that does not fit the rest of its page starts on the next page,
  then runs in slices (so the page it leaves is not left half-filled by a slice).
- The raster's `PrintDevRect` draws only the columns and rows in the `visrect`,
  so a clipped or sliced raster is a *cropped* image at one pixel per point
  (what the checks assert), not a scaled one.

## 11. Gate 2 results

`run-printtexttest <outdir>` (`SOURCE_DATE_EPOCH=1700000000`, `TZ=UTC`): driver
ALL PASSED, checker ALL PASSED, 782 PASS lines, 0 FAIL (442 before). `run-printjobtest`
passes. Every earlier check is unchanged.

| Check | Result |
|---|---|
| `inset-raster` | 269 x 216 pt, inside the margins, its top on the baseline of its line, text continues after it |
| `inset-wide` | clipped to the 468 pt line; image is 468 x 449 px at 1 px per pt (cut, not scaled) |
| `inset-text` | the inner text prints once, wrapped at the line width, both lines, inside the margins |
| `inset-move` | page 1 holds the text and no image; the image is at the top of page 2 with the text after it |
| `inset-tall` | page 1 text only; the 1033 pt raster runs over pages 2 and 3 as slices of 636 and 397 pt, 449 raster rows in all, the second slice at the top of page 3, the text after it follows |
| `inset-mixed` | two rasters (body and footnote), embedded text once, the `eq` is the only placeholder, the note body prints once with its raster, a `nullview` goes through the path without error (its drawing, one thin diagonal, was not checked) |
| `ezscan`, `headertxt`, `note`, `psinset`, `stroffet` | every raster of the help file is drawn (count from the source) |
| headless sweep | one document per inset view type in the tree (calc, cel, clock, ctext, eq, fad, imagev, lset, link, ness, note, spread, time-of-day, write-stamp, zip and so on): no crash, valid PDF and PostScript. **The deny-list stays empty.** |
| ownership | the footnote with a raster prints, no dangling view |

The sweep documents: `revival/testing.ez`, `render_test.ez`, `piano_isolated.ez`;
`build/doc/atk/basics/keymap.doc`; `src/atk/ness/demos/happybday.d`, `xmas.d`;
`src/contrib/gestures/gtext/README.ez`; help files `linkins`, `circpi`, `clock`,
`gemacsdf`, `layout`, `mkbrowse`, `pshbttn`, `timeday`, `wrtstmp`. Stems must be
unique ignoring case (macOS): a first version used `Title.doc` and `Prefs.d`,
which overwrote `title.pdf`/`prefs.pdf`; swapped for `README.ez`.

PNG renders for wdc, in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png-p3c-g2/`:
`inset-raster-1`, `inset-wide-1`, `inset-text-1`, `inset-move-1/2`,
`inset-tall-1/2/3`, `inset-mixed-1`, and `help-<name>-N` for the five help
files (first pages). I looked at `inset-raster`, `inset-text`, `inset-move`,
`inset-tall-2`, `inset-mixed-1` and `help-headertxt-2`. PDFs and PostScript are
in `.../scratchpad/g2e/`.

## 12. Steps for wdc

`cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`
(relinks `runapp`, needed only for `ez` File > Print; the headless tests load
`textv.do`). The GUI script is updated at Gate 3.

## 13. Notes and surprises

- A line holding text before an inset that no longer fits is justified like any
  broken line, so "A paragraph with an inset" is spread across the line. That is
  the ordinary rule, as in 8.0.
- A paragraph's trailing newline is a word on the inset's line, so the inset
  hangs from a baseline 12 pt below the line top (a lone raster starts 12 pt
  below the margin).
- txtwrite sometimes inserts a stray character at a line end ("off8screen" in
  `gemacsdf`): a Ghostscript text-extraction artefact of the PDF, not in the
  content stream, so the sweep documents are checked for valid output only.
- Raster rendering of `cube.raster` is black-backed: that is the data.

## 14. Open items for Gate 3

Step 7 as agreed (section 9). The `ez` GUI script update and the session diff
come then.

## 15. nullview drew nothing (Gate 2 review item)

`inset-mixed`'s `nullview` left a gap and no drawing. Cause: headless, the
default `DesiredPrintSize` reaches `nullview__DesiredSize`, whose `ComputeArea`
trusted `nullview_GetDrawable` and `nullview_GetFont` although the view has no
interaction manager, and computed garbage (`43693687880 x 0`, from a tiny
standalone driver: `class_NewObject("nullview")` then `view_DesiredPrintSize`).
Fix, in `src/atk/createinset/null/nullv.c`: `ComputeArea` returns early when
`view_GetIM(self)` is NULL, keeping the preset 145 x 91. The inset now draws its
diagonal, and `check-text.py` checks for the `145 0 m / 0 91 l / S` stroke on the
`inset-mixed` page. (`nullview` is a template; this is the lazy-linking hazard
again, in the one inset that asked a drawable for its size without checking.)

## 16. wdc's answers applied (Gate 3)

Contents after a title page when the text has a page break before its first
heading, else first; contents pages unnumbered (no footer, no header, no default
"- N -") under a "Contents" heading; body from page 1; index last under an
"Index" heading, continuing the numbering and the running header/footer;
numbers on both the body headings and the contents entries when enumerating
(print time only, the document is never edited); `$chapter`/`$section` by the
dictionary rule; `indexi` always hidden; no `IndexOnly`.

## 17. What was built (Gate 3)

| File | Change |
|---|---|
| `src/atk/text/txtvps.h` | `textps_locatag` (type, level, rank, name, number, line, page, waiting chain); `tag` on the word structs; slurper fields (`contents`, `enumerate`, `tags`, `pend`, `rankof`, `counters`, `pendingnum`, `lastline`); `tags` on the layout |
| `src/atk/text/txtvps.c` | contents list from `ContentsList` (default `chapter,section,subsection,paragraph,function`); `ContentLevel`/`IndexLevel`; `NoteTag`; `HeadingText`; `ChapNote` (content.c's numbering); a pre-scan for the heading ranks; `PushHeadingNumber` (the number as a lexer of its own, in the heading's style); `indexi` hidden in `PushStyle`; headings tied to the next word and index terms to the word before them, resolved to a line when the line is accepted; `AssignPageNumbers`, `AdvanceHeadings`, `$chapter`/`$section` substitution in `DrawHeaderFooter`; `BuildContentsText`, `BuildIndexText`, `PrintBuiltText`, `PrintPages` (the page loop, factored out), `DocHistory`; options `docontents`/`doindex`/`enumcontents` read like `endnotes` (property on the data object, else `PrintContents`, `PrintIndex`, `AutoEnumerate`/`InitialChapNumber`) |
| `src/atk/text/txtvpse.h` | `textview_CHAPTERCHAR`, `textview_SECTIONCHAR` |
| `src/contrib/mit/util/headrtv.c` | the expander emits those two characters for `$chapter` and `$section` |
| `src/atk/createinset/null/nullv.c` | section 15 |
| `src/atk/printdev/printtexttest.c` | a stem containing `contents` sets `docontents` and `doindex`; one containing `numbered` sets `enumcontents` |
| `revival/tests/print-tests/run-printtexttest`, `check-text.py`, `ez-print-text-gui-test` | fixtures, checks, GUI script |

New: `revival/tests/print-tests/text/contents.ez` (title page, a header object
with `$chapter` and `$section`, 4 chapters, sections, a subsection, index terms
including an invisible one; prints 8 pages) and `contents-numbered.ez` (no title
page, same body).

No `.ch` changed: no full rebuild. `txtvps.c`, `headrtv.c`, `nullv.c` and
`printtexttest.c` compile with the tree's flags; only the tree-wide "without a
prototype" warnings. Build commands used:

```
cd src/atk/text && rm -f txtvps.o textv.o && make install
cd src/contrib/mit/util && rm -f headrtv.o && make install
cd src/atk/createinset/null && make install
cd src/atk/printdev && make printtexttest.test
```

Design notes:
- **Tags and lines.** The Gate 1 plan tied a tag to a style run. That failed for
  an invisible index term (its run has no words) and because a style that ends
  hands back the *older* run number. Final rule: a heading belongs to the next
  word; an index term (visible or not) to the word before it, so one between two
  lines belongs to the first. A tag gets the line index when that line is accepted.
- **One layout of the body.** `AssignPageNumbers` walks the finished layout as
  the page loop does (page ends, numbered breaks) and stamps each tag with the
  printed page number; the contents and the index are then built, laid out once
  each and printed. The page loop is `PrintPages`, called for the body in two
  pieces when a title page splits it.
- **Title page.** A page break before the first heading ends the title page
  (found in the same walk). The body prints up to and including the page holding
  that break, then the contents, then the rest.
- **Contents entries** are `number  name<TAB>page` in a style with a centred tab
  at 440 pt and the `. ` leader (8.0's `contenttab.tpl` tab, 360 pt there),
  indented 14 pt per rank. Built in code: no template file.
- **Index** entries: `term, 3, 5-7`, consecutive pages merged and a page once;
  `term++subterm` printed as an indented subterm line (a term with only subterms
  gets a line of its own); letter heads `- A -`; sorted without regard to case; a
  lower-case initial is capitalised, as in 8.0.

## 18. Gate 3 results

`run-printtexttest <outdir>` (`SOURCE_DATE_EPOCH=1700000000`, `TZ=UTC`): driver
ALL PASSED, checker ALL PASSED, 855 PASS lines, 0 FAIL (783 at Gate 2).
`run-printjobtest` has no FAIL. Every earlier check is unchanged.

| Check | Result |
|---|---|
| `contents.ez` order | page 1 is the title page, the contents follow, the index is last |
| contents pages | no header, footer or page number |
| body numbering | 1 to 6 (the title page being 1); the index page continues with 7 |
| body text | all 1400 words once, in order, none on the contents or index pages |
| contents entries | all 10 match the real page of their heading (found in the body) |
| index | sorted: `Apple, 2, 5` with its subterm `seed, 4`, `Banana, 3, 5`, `Cherry, 4, 6`, `Hidden term, 2`, `Zebra, 6`; ranges merge where pages are consecutive (`3-4` in the numbered one); the invisible term is in the index and not in the body |
| `$chapter` / `$section` | the header on each body page from page 3 shows the chapter and section in force at its top; none on pages 1 and 2 |
| `contents-numbered.ez` | no title page, so the contents come first; headings print as `1  Introduction`, `1.1  Background`, `2.2.1  Details`, and the contents show the same numbers |
| `nullview` | draws its diagonal (section 15) |

PNG renders for wdc, in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png-p3c-g3/`:
`contents-1..8.png` (title, contents, body, index) and `contents-numbered-1..7.png`.
I looked at `contents-numbered-1` (contents) and `contents-numbered-7` (index).
PDFs are in `.../scratchpad/g3f/`.

## 19. GUI script

`revival/tests/print-tests/ez-print-text-gui-test` opens ten documents (adds
`inset-raster`, `inset-text`, `contents`), keeps `ez -d`, the scratch `HOME` and
the preference redirects, and adds `PrintContents`, `PrintIndex` and
`AutoEnumerate` to the scratch preferences. `check` expects twenty PDFs with page
counts 2, 4, 1, 6, 4, 4, 5, 1, 1, 8 and prints the contents and index lines. I did
not run it (it needs a display).

## 20. Steps for wdc

1. Relink `runapp` (textview is static; needed only for `ez` File > Print):
   `cd /Users/wdc/src/AUIS/postscript/src/atk/apps && make dependInstall`.
2. Run `revival/tests/print-tests/ez-print-text-gui-test run` from Terminal.app,
   then `check`.
3. Optional: look at the PNGs.

## 21. Open items and surprises

- Contents and index print only when `PrintContents` / `PrintIndex` (or the
  `docontents` / `doindex` property) is on. There is no menu.
- (Superseded by section 22: the contents page numbers are now flush right.)
- The index pages carry the document's running header and footer, so a document
  with a footer object drops the default "- N -" there too.
- 8.0's `index.tpl` (a phlumph title) and `IndexOnly` are not ported.
- The `$chapter`/`$section` text is the heading's text without its number.

## 22. Review fixes: flush-right page numbers, "Index" chapter

1. **Contents page numbers** are on a right tab at the right margin (the style's
   `style_RightAligned` tab; the entry style's tab is `linewidth - indent`
   because tabs count from the indent, and `linewidth` is the column width of the
   page, so other paper sizes work). The leader runs from the end of the entry
   text up to the number, ending with a space (about 3 pt) before it. This
   replaces the centred tab of 8.0's template (sections 17 and 21). Check: for every
   contents line the last glyph ends at 540 pt (within 1 pt) and nothing on a
   contents page passes 540.6 pt, at all three depths (`contents.ez`,
   `contents-numbered.ez`).
2. **Index running header:** before the index pages print, the running chapter is
   set to "Index" and the section to empty, so a header or footer using
   `$chapter` / `$section` reads "Index" and nothing on those pages. Check:
   `contents.ez`'s index page header is "Index Running".

`run-printtexttest`: ALL PASSED, 860 PASS lines, 0 FAIL; `run-printjobtest` no
FAIL. Rebuilt with `rm -f txtvps.o textv.o; make install` in `src/atk/text` and
`make printtexttest.test`. Only `txtvps.c` changed in the sources. PNGs re-rendered
into the same `png-p3c-g3/` directory; PDFs in `.../scratchpad/g3h/`.

## 23. Review fix: the title page is not counted

wdc's GUI run showed `contents.ez` printing "- 1 -" on the title page and
starting the body at "- 2 -". Now, when contents print and the text opens with a
title page (the case that places the contents after it), that page prints no
default page number and is not counted: the first page after the contents is
page 1, and the index continues from the last body page. `AssignPageNumbers`
takes the number of leading pages to leave out and is run a second time with it
(the contents text is built again from the new numbers); `PrintPages` does not
advance the page number for those pages and skips the default footer on them (a
footer object of the document still governs, as before; a numbered break on the
title page still sets the next number). Headers are unchanged (they start on the
page after their object, which is now page 1, so the first header is on page 2).
Documents without contents, and `title.ez`, are unaffected.

New checks (`contents.ez`): the title page has no page number text; the pages
after the contents are 1 to 5 and the index page is 6; contents entries, the
index and `$chapter`/`$section` still match the numbers printed on their pages.
`run-printtexttest`: ALL PASSED, 861 PASS lines, 0 FAIL; `run-printjobtest`
no FAIL. Only `txtvps.c` changed in the sources; PNGs re-rendered into
`png-p3c-g3/`.

## 24. Header start after the title-page fix: no regression, one fixture added

The review said the header had moved from the first body page to the page after
it. It had not: comparing the PDFs from before and after the section 23 change,
the physical placement is identical (header text first appears on physical page
4 in both). In `contents.ez` the header object comes after the break, so it sits
on the first page after the title page, and by the rule (a header starts on the
page after the page holding its object) it first shows on the page after that.
Only the printed numbers moved by one (that page was "2" and is now "1"), which is
why the check changed from "no header up to page 2" to "up to page 1". That is a
change of numbering, not of behaviour, and I should have said so when I edited it.
The code needed no change: the rule is applied by the page loop in the document's
own page sequence, and the contents pages (which use their own page state) do not
take part.

To pin the case the reviewer meant, with the header object on the title page,
there is a new fixture `contents-titlehdr.ez` (the same document with the header
object first). Its checks: no header on the title page; the header **is** on the
first body page (page 1, physical page 3, after the unnumbered contents page);
later pages carry the chapter and section in force at their top; the index page
header says "Index". `title.ez` and `hdrftr.ez` header placement checks are
unchanged and pass. `run-printtexttest`: ALL PASSED, 904 PASS lines, 0 FAIL;
`run-printjobtest`: no FAIL. `contents-*` PNGs re-rendered into `png-p3c-g3/`.
