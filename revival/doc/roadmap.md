# AUIS Revival Roadmap

Last updated: 2026-12-13

This document is intended primarily for AUIS revival participants,
with a summary of what's running, what's active, what's next, and the
high level rationale for the various tradeoffs made.

You can make a deep dive into the details in the documents below:

| Doc | Description |
|---|---|
| `revival.md` | What's been accomplished, told as a narrative, for readers who already know AUIS or are meeting it for the first time |
| `porting-assessment.md` | Bug-class root-cause analysis and the full ANSI C conversion plan |
| `porting-changelog.md` | Dated log of every fix |
| `claude-history/README.md` | Index of retired working docs — task prompts, investigation write-ups, rollout runbooks, and this document's full pre-2026-08-07 history (`roadmap-old.md`) |
| `quickstart.md` | Build and run instructions |
| `mail-quickstart.md` | IMAP/SMTP mail setup |

---

## Status

`ez`, `help`, and `messages` all run. The codebase has been through a
multi-month modernization effort — what that involved and why is in
Key tradeoffs, below — which is now done for its original scope. Most
applications and insets work well; the table below tracks what's
solid versus still rough. Active work is listed under Projects.

---

## Applications and insets

| Component | Status | Notes |
|---|---|---|
| `ez`, `help` | Fully working | |
| `bush`, `org`, `chart`, `layout` | Fully working | |
| `messages` | Mostly working | Runs against a local mailbox and against a live IMAP mirror, but the IMAP side still needs a manual `imapsync` step — see Projects → AMS over IMAP/SMTP |
| `typescript` | Out of scope | Crashes on launch (PTY allocation fails, and a missing NULL check turns that into a crash); not to be fixed, since other approaches are in place — see Key tradeoffs |
| `ness` (scripting) | Fully working | Built since 2026-12-17 (`MK_NESS`; parsers through `bison-split`). The `happybday.d`, `xmas.d` and `calc.d` demos run, and Ness scripts can call `play_notes`/`play_tone`; the AtkTour Dict chapter runs. The `calc.d` warning buttons draw correctly since 2026-12-23 (a `textview` scrolling fix). |
| `prefed` (preferences editor), `datacat` | Fully working | Built since 2026-12-17 (`MK_PREFS`). Yes/no, slider and text values edit and save; the help catalogue `lib/prefs.def` is built by `datacat`. On its first save `prefed` rewrites the whole file in its own form (`#~PrefEdVersion 1`, catalogue spellings such as `Messages.`, `*.` for unqualified names, a space after the colon); lookups are unaffected. An unset text value's editor is an invisible empty line under its "Set … to" line: click there to type |
| `toez` (troff/Scribe to ez) | Mostly working | Built since 2026-12-18 (`MK_TOEZ`). Scribe converts well; plain troff keeps fonts and indents; `.ce N` centres N lines. Man pages convert (2026-12-23): AUIS has its own man(7) macro package (`atk/rofftext/tmac.an`, installed to `lib/tmac`; `.SH`/`.SS` become ez section headings, `.TP`/`.IP` hanging paragraphs), every macro file is looked for under `$ANDREWDIR/lib/tmac` first, and mdoc pages (most of macOS's) go through `mandoc -T man` first. The same path serves `mantext` and `help` (which finds man pages only in directories named `man`; `help -s /usr/share/man yes`). Options may follow the input file. Left: an mdoc page piped in on stdin is not converted; `.nf` blocks show a blank line between lines; `ez` has no file-type mapping to `mantext`, so it does not open man pages by name; a line beginning with an escape is mishandled (`rofftext.c` `Scan`, worked around with `\&` in `tmac.an`). Test: `revival/tests/rofftext-tests` |
| `launch` and the AtkTour | Mostly working | Built since 2026-12-18 (`MK_LAUNCHAPP`, without console). The tour's Dict chapter (Ness) works, and so does Exit. The console button says a window will appear, but console is not built, so none does; the failed launch no longer leaves a second launcher |
| `2rtf`, `rtf2` (ez ↔ RTF) | Mostly working | Built since 2026-12-19 (`RTF_ENV`). Written in 1994 by MIT interns reporting to wdc, for basic interchange with Microsoft Word, whose own format was then proprietary and undocumented: RTF was the only common language, lossy by nature. `2rtf` keeps text, bold, italic, underline, headings, sizes, indents and centring; it writes ez's three headings as Word's Title/heading 1/heading 2 (they show in Word's and LibreOffice's navigators), and stores what RTF cannot say (template, ez style names) as ignorable `{\*\atk…}` notes, which no reader shows. Embedded insets become an italic sentence, e.g. `[An ATK inset of type eq (equation) has no RTF representation.]`. `rtf2` reads TextEdit and Word RTF: named paragraph styles become ez styles (Word's Title and headings become `majorheading`/`heading`/`subheading`), size-only text stays stacked `\bigger` (no guessing headings from sizes), plus bold, italic, indents, lists and accents; colours, tables and pictures are dropped. RTF groups save and restore formatting as the spec says (nested groups, `\plain`, toggles). Round trips keep 98% of `FAQ.ez` (mostly the deliberately dropped `\formatnote` text), 99% of `table.doc` (only datastream ids) and 99% of `ez.help`. The paragraph-level template styles (`chapter`, `section`, `subsection`, `paragraph` with outline levels 0–3; `quotation`, `example`, `display`, `description`, `verbatim`, `caption`) are named RTF styles under their ez names, so they survive a trip through Word even though Word drops the `atk` notes. Test: `revival/tests/rtf-tests` (330 checks). Help: `2rtf`, `rtf2`, `2rtf.trans`, `rtf2.trans`. **Left:** (1) Real inset conversion (rasters to RTF pictures, tables to RTF tables) instead of the placeholder sentence; `rtf2` likewise drops colours, tables and pictures. (2) Page margins and tab stops are ignored by `rtf2` (no ez equivalent for margins; custom tab stops could become an ez style's tab attributes, a separate job; the 1994 tab code was disabled). (3) Sizes without styles nest as stacked `\bigger`/`\smaller` (correct, ugly). (4) A `\define` late in an ez file makes `2rtf` write its RTF stylesheet late. (5) `2rtf` on a file truncated inside a style command (`\section{Secti`) writes `\'ff` garbage with unbalanced braces (exit 1; old). Inherent: Word drops the `atk` notes when it saves, so ez-only style names do not survive a trip through Word |
| Core embedded insets — `eq`, `table`, `fad`, `fnote`, `bp`, `srctext`, `figure`, `value`/slider/button, `pushbutton`/`link`, `lset`, `org`, `apt`/`cel`/`arbiter` | Fully working | `figure` has one open cosmetic bug: italic-text sizing is non-monotonic (10pt renders bigger than 12pt). `eq` has one open bug: deleting a multi-line equation's lines only reduces each to a single "zilch" placeholder rather than merging down to one line — a long-standing bug, not new to this port (see `porting-assessment.md` §23). `arbiter`: a complex arb demo (an embedded piano keyboard) had a 35-year `short`-overflow (fixed 2026-08-21) plus an empty-spacer sizing bug and an architectural mismatch between old 1988 layout data and the corrected 2026-08-18 stacked-split summing behavior, both fixed 2026-09-01/03 — renders correctly now, no known open issues (see `revival.md` → "Old bugs never found till now") |
| `calc`, `zip` (contrib) | Fully working | |
| `clock` | Fully working | |
| `play` and the piano controller (`pcontrol`) | Fully working | Sound through CoreAudio (2026-12-17); see Projects → Sound. Ness scripts that call `play_notes` wait on Ness |
| `raster` (as an embedded inset) | Fully working | |
| `contentv` (Table of Contents) | Fully working | An earlier report of it ignoring enumerated headings was a false alarm — root cause was input focus being inside an embedded inset rather than the document itself when the ToC view was opened |
| `convertraster` (standalone CLI) | Fully working | Fully tested 2026-08-08; three bugs found and fixed (see `porting-changelog.md`) |
| `image` (GIF/JPEG/TIFF/PNG import) | Fully working | Fixed 2026-08-08: TIFF import was totally broken (four LP64 struct/stride bugs in vendored `libtiff`); JPEG/TIFF solid-color render was an unrelated `xgraphic.c` variable mixup — see `porting-changelog.md`. GIF import shares the same render path so is likely also fixed, but wasn't retested. **PNG support added 2026-08-19** (`src/atk/basics/common/png.c`/`png.ch`, decode-only, hand-rolled chunk/filter parsing over system zlib — no vendored libpng) — a genuinely new format for this codebase, not a bugfix; wired into the image inset's Import menu and into HTML-mail image dispatch (see "HTML mail rendering" below). Verified against synthetic and real-world mail images, live in both `ez` and `messages` |
| `htmlview` | N/A — superseded | The standalone viewer itself hasn't changed; real-world HTML mail rendering now goes through a separate, purpose-built parser+renderer wired into `messages`/`cui` instead — see Projects → HTML mail rendering. Retargeting `htmlview` onto that same parser is an optional later step, not yet done |

---

## Projects

Active work. Each entry starts with a short description and next step;
details will fill in as each project actually unfolds, rather than
being front-loaded here.

### AMS over IMAP/SMTP

- **Description:** Local-mailbox AMS talking to a real IMAP/SMTP
  server through a one-way mirror. Read, browse, send, and writeback
  all work.
- **Next step:** The mirror integration is still manual and clunky
  (a separate `imapsync` step) — thread it into the normal workflow.
  After that, XOAUTH2 auth.

### PDF printing

- **Description:** Replace troff-based printing with direct PDF output
  (PostScript as a second backend), reusing Andrew 8.0's text layout
  engine. Branch `postscript`, checkout `~/src/AUIS/postscript/`.
- **Status (2026-12-13):** printing in `ez` (phases 0-4, `c69a306418`)
  and mail printing (phase 5, `2e2e65dc14`) are merged into trunk.
  Phase 6 (retiring troff) is out of scope. Screen-side inline inset
  placement needs no change: screen and print already share the rule
  (2026-12-13, see below).
- **Print tests:** see `quickstart.md`, "Print tests". The suite uses
  the `null` example inset, built since 2026-12-11 (`MK_CREATEINSET`).
- **Design doc:** `pdf-printing-design.md`; baselines in
  `troff-printing-model.md` (6.3.1) and `postscript-printing-model.md`
  (8.0).
- **Done:** phase 0 (2026-12-03): `print.c` job-control fixes, PDF
  print/preview procedures, `ezprint` built (see
  `claude-history/print-phase0-REPORT.md`).
- **Done:** phase 1 (2026-12-03): `src/atk/printdev/` (`printfont`,
  `printdev`, `pdfdev`, `psdev`, `printdevtest`), Adobe Core 14 AFMs
  (see `claude-history/print-phase1-REPORT.md`).
- **Done:** phase 2 (2026-12-03): `view` print API (`PrintDevDoc` and
  friends), print jobs and PDF mode in `print.c`, File > Print/Preview
  (`PrintMethod` preference), `matte`/`scroll` delegation, `rasterview`
  printing (see `claude-history/print-phase2-REPORT.md`).
- **Done:** phase 3a (2026-12-03): 8.0's text layout ported to C
  (`src/atk/text/txtvps.c`): paragraphs, styles incl. colour,
  pagination, `bp` page breaks, default page number at bottom centre,
  placeholder boxes for insets that can't print yet (see
  `claude-history/print-phase3a-REPORT.md`).
- **Done:** phase 3b (2026-12-03): footnotes and endnotes ("Notes"
  heading), footnotes reopened after printing, running headers and
  footers through `headrtv` (title page stays clean), `bp` page-number
  resets with a Pagebreak menu (see
  `claude-history/print-phase3b-REPORT.md`).
- **Done:** phase 3c (2026-12-04): embedded insets that can print
  themselves (raster, embedded text) drawn in place, tall insets sliced
  across pages; table of contents (after a title page, unnumbered,
  right-aligned page numbers) and index (letter heads, page ranges),
  enabled by `PrintContents`/`PrintIndex`; `$chapter`/`$section` in
  headers (dictionary convention) (see
  `claude-history/print-phase3c-REPORT.md`).
- **Done:** phase 4, eq (2026-12-06): equations print inline and as
  documents of their own (`src/atk/eq/eqprint.c`, its own layout on AFM
  metrics, following the screen's rules); `zip` is now the test
  placeholder inset (see `claude-history/print-phase4-eq-REPORT.md`).
- **Done:** phase 4, image (2026-12-07): `imagev` prints through one
  `printdev_Image` call, 1 px = 1 pt, scaled down to fit (see
  `claude-history/print-phase4-image-REPORT.md`).
- **Done:** phase 4, table (2026-12-07): `spread` prints cell text,
  formatted numbers, formulas, rules and joined cells, scaled down to fit
  (see `claude-history/print-phase4-table-REPORT.md`). Follow-ups done
  the same day: a line cut short by an inset is no longer justified;
  skipped insets inside a child view (e.g. table cells) count toward the
  document's total; insets in cells tested.
- **Done:** phase 4, fig (2026-12-07): a new `figobj` method
  `PrintDevObject` in every figure object class draws shapes, splines,
  shades, colour, line widths, text and inner insets (see
  `claude-history/print-phase4-fig-REPORT.md`). The figure format has no
  arrow or dash attributes (zip-imported arrowheads become polylines).
- **Done:** phase 4, zip (2026-12-07): `zipprint` gained a `printdev`
  mode, so all 14 zip object classes print unchanged; symbols and nested
  insets tested (see `claude-history/print-phase4-zip-REPORT.md`). The
  symbol fixture exposed an old crash on screen, fixed on trunk
  (`e98a6d4f4a`).
- **Done:** coverage pass for figure and table (2026-12-07): every
  feature in the sources has a fixture (`inset-fig-all.ez`,
  `inset-table-all.ez`, generated by `gen-inset-*-all.py`); five bugs
  fixed (see the Coverage pass sections of the fig and table REPORTs).
- **Open:** a table taller than the page is cut mid-row (needs a way for
  an inset to offer break points: a `view`/`txtvps.c` change); an
  unprintable inset inside a text inset inside a figure or table cell
  isn't counted (needs a `text` change).
- **Done:** phase 4, calc (2026-12-08): the aptv print stream gained a
  `printdev` mode (`aptv_PrintDevFit` and every `Print*` primitive), and
  `calcv` prints through it; two old calc crashes fixed (a stored value
  overflowing `operand_1`, and `Operator()`'s overlapping `sprintf`),
  also on trunk. `fad` was briefly the test placeholder inset; the dedicated
  `noprint` inset (`src/atk/printdev/`, never printable) replaces it (see
  `claude-history/print-phase4-calc-REPORT.md`). tree, org and chart can
  use the aptv layer; each still needs its view methods, and titles and
  legends need sizes from font metrics rather than a drawable.
- **Done:** phase 4, tree, org and chart (2026-12-08): through the aptv
  printdev layer; tree and org print the open part as the window shows
  it, folding sibling groups into the space the page offers by the
  window's own rule; charts histogram, pie, dot, line, cartesian and
  stack, bars grey (6.3.1's own print choice). Bugs fixed in chartobj,
  chartpie, chartdot/chartlin and treev (see
  `claude-history/print-phase4-aptv-trio-REPORT.md`).
- **Separate project:** `chartmap` (map chart). A 1990 prototype at
  version 0.0, never in the Imakefile: it loads zip's `states.zip`
  (from the Great American History Machine) and draws it in the chart
  body, and clicking announces a state's name, but nothing ties the
  chart's values to the map and its print routine is empty. Likely
  meant as a successor to the History Machine's live maps; needs design
  before it can be built or printed.
- **Done:** phase 4, note (2026-12-08): an annotation prints as a
  footnote (or endnote), numbered with fnotes: bold title, then its
  text; a non-text note prints a stand-in line and counts as not
  printed. Touching marks get a raised comma ("3,4"). Found on the way:
  two note crashes (fixed on trunk) and a line that justified or not
  depending on uninitialised heap (see
  `claude-history/print-phase4-note-REPORT.md`,
  `print-justify-flake-REPORT.md`).
- **Done:** phase 4, clock (2026-12-08): the analog face as on screen
  (border, ticks, labels, hands; time from `SOURCE_DATE_EPOCH` when set),
  sized by the screen's rule (all the width offered, face centred).
  Fixed on the way: a font set by an inset in a table cell leaked into
  the cell text after it (`table/print.c`), and `check-cover.py`'s gray
  reader failed on Ghostscript's PGM comment, so its edge-ink checks had
  measured nothing (see `claude-history/print-phase4-clock-REPORT.md`).
- **Done:** phase 4, timeoday and writestamp (2026-12-08): the formatted
  time in the inset's own font on the text baseline, sized as on screen;
  timeoday shows the print time (`SOURCE_DATE_EPOCH` when set),
  writestamp its stored time; printing leaves the data untouched. Found
  on the way: a heap overflow and a read past the end in timeoday's
  formatter, and screen text clipped at its right end because string
  widths were measured with core-font metrics under Xft (both fixed on
  trunk; see `claude-history/print-phase4-timeoday-REPORT.md`).
- **Done:** phase 4, pushbutton and link (2026-12-08): every button
  style (plain, boxed, 3-D, rounded, simple box, Motif; unknown styles as
  plain) with its label in the button's font and colors, sized and
  placed on the baseline as on screen. A link prints as its button; a
  clickable PDF link (target file, position, `!command`) is a later
  feature (see `claude-history/print-phase4-pushbutton-REPORT.md`).
- **Done:** phase 4, fad (2026-12-09): the first frame, as the screen
  shows it when opened: lines, boxes, labels in mapped fonts, and icons
  as bitmap images read headless from the installed PCF icon fonts.
  Clipped to the picture frame like the screen (a measurement of all 21
  fads in the tree found only invisible animation anchor points and
  abandoned draft labels outside frames); a frame wider than the column
  is scaled whole. Two array overruns in `fad.c` bounded (also on trunk;
  see `claude-history/print-phase4-fad-REPORT.md`).
- **Done:** phase 4, containers I (2026-12-10): lset (every split,
  nested, leaf colours/padding/alignment, seams and bars), cel and page
  print their children in the rectangles the screen gives them, each
  clipped to its rectangle; a page stack prints every page (as troff
  did); a whole-document lset prints at its content height (wdc), sliced
  over pages when taller. Checked against xwd captures of the screen.
  In-memory lset options set by the HTML renderer (radius, border,
  shrinkwidth, toporigin) are not yet printed: phase 5. ness is not
  built (`MK_NESS`). See `claude-history/print-phase4-containers1-REPORT.md`.
- **Done:** phase 4, containers II (2026-12-11): layout (every
  component in its recorded rectangle, back to front, a part in front
  hiding what lies behind it, an empty component a black block, scaled
  down whole when wider than the column), box (a frame around its
  child; an empty box shows its filler) and filler (the inset list the
  screen shows, or the inset it holds). Checked against xwd captures.
  Found on the way, fixed on trunk: two unnamed cels in one document
  crashed ez (arbiterview), layout could not read its own empty
  components, and Xft text drew through overlapping layout parts (clip
  was the region's bounding box). See
  `claude-history/print-phase4-containers2-REPORT.md`.
- **Done:** phase 4, sbutton and compress (2026-12-11): sbutton prints
  every style lit and unlit, every colour slot, font, grid and pref,
  through a layout shared with the screen; compress prints its
  "n compressed lines" box, never the hidden text, except that a
  document that is only a compress prints its text (wdc's choice; the
  screen shows a box). Checked against xwd captures. Fixed on trunk on
  the way: one-letter buttons sized from an uninitialised font summary
  (lost captions, huge lines), plain style not saved, short-row
  leftovers, unknown background colour drawn black. chomp is not built
  (`MK_CHAMP`; K&R, untouched by M1-M4; depends on the date and an
  events file). See `claude-history/print-phase4-sbutton-REPORT.md`.
- **Done:** phase 4, stroffet (2026-12-11): troff requests print
  nothing (no text, no placeholder, not counted as skipped), by wdc's
  choice; the troff path still passes them through.
- **Done:** print checker split (2026-12-11): `check-text.py` is a thin
  driver over `printcheck/`, a core plus one module per inset family;
  output byte-identical before and after.
- **Done:** phase 4, psview (2026-12-11): PostScript output passes the
  code through as EPS at its print size (checked first with gs when
  present); PDF runs Ghostscript (`-dSAFER`, `pdfwrite`) and copies the
  page in as a vector form XObject (`printdev/pdfimp.c`). Failure says
  why: placeholder "PostScript figure not printed: Ghostscript is not
  installed" or "...: could not render this PostScript", and ez's
  message line after a print names the count and how to install
  Ghostscript. Documented in `psinset.help` and `quickstart.md`
  (optional dependency). See `claude-history/print-phase4-psview-REPORT.md`.
- **Seen on screen, not print (2026-12-10):** a stacked lset inline in
  text loses its bottom child on screen; zip labels print smaller
  relative to the drawing than on screen (zip font scaling at print
  size; to check). (2026-12-11:) a document that is only a compress
  shows "0 compressed lines" (it holds 5); a compress inside another
  under-counts the outer one after a read, on screen and in print;
  italic Xft text loses the overhang of its last glyph to the
  per-glyph clip; sbutton threedee shadows on coloured buttons differ
  slightly in shade between screen and print.
- **Done:** inline inset layout (2026-12-11): an inline inset is
  offered the rest of the line as on screen (`drawtxtv.c:331`); a size
  answer that fills the column is probed at min(2W, 1500 pt) to tell a
  flexible inset (placed beside its caption) from a fixed one too wide
  for the column (own line, scaled down); a soft-wrapped line takes no
  width for its leading blanks (`drawtxtv.c:1148`). Also fixed: a tall
  inset ending the text stopped after its first page when split
  (render_test). 23 goldens changed. Checked against xwd captures. Left:
  the placeholder for an unprintable inset still takes a full-width line
  where the screen shows the inset inline. See
  `claude-history/print-inline-layout-REPORT.md`.
- **Done:** phase 4, value family (2026-12-11): one common routine.
  `printgraphic` (`src/atk/support/printgr.c`) is a `graphic` that
  draws into a printdev; `valueview` installs it and runs the view's
  own `DrawFromScratch`; `fontdesc` metric calls from a print drawable
  are answered from the AFM print fonts (hook in `fontdesc.ch`,
  `xfontd.c`). 14 views print; entrstrV, mentstrV and clicklistV opt
  out (text drawn by child text views). piano_isolated 15 → 0 not
  printed, xmas 2 → 1 (ness). Could later cover label, strtbl, lookz,
  suite. Old bugs seen, not fixed: pianoV never bolds stored notes or
  draws label 0; GetRecV writes a heap pointer into its value on first
  draw; lset value leaves ignore their parameter text. See
  `claude-history/print-phase4-value-REPORT.md`.
- **Done 2026-12-11 (2ae0c42a59): the piano panel.**
  `revival/piano_isolated.ez` printed only its keyboard: its lset asked
  for 3409 pt inside a cel fixed at 150, and was clipped. Containers
  (box, layout, cel, lset, scroll) now fill the box they are placed
  in, as on the screen (`adewprt.h`). A scroll view in a cel or lset
  cell prints its bar through the screen's own drawing code
  (`scroll.c`, static in runapp); the document's own scroll view prints
  no bar. Scroll positions print at the start (design doc, decision
  6). Small leftover: text in a panel scroll view prints flush against
  the bar, where the screen leaves a margin. See
  `claude-history/print-piano-panel-REPORT.md`.
- **Done 2026-12-12 (e0f242a688): horizontal polish.** An unprintable
  inset's placeholder is an inline box at the screen's size; text in a
  panel scroll view keeps the screen's 20 pt margin; contents leader
  dots sit on a common grid. Left: the screen's 5 pt top border in a
  scroll view, and the 2 pt border of texts with no scroll view. See
  `claude-history/print-polish-horizontal-REPORT.md`.
- **Phase 5 decisions (2026-12-12):** design doc, section 8, "Phase 5".
- **Done 2026-12-12 (bc0f11e82f): phase 5 session A.** `ezprint` prints
  and previews as PDF, following `PrintMethod`; `-t` stays troff.
  text822 names its temp files itself instead of starting the message
  server. Mail fixtures `mail-plain`, `mail-mime`, `mail-headers`
  (synthetic). Headers already print as decided: key headers in the
  body, minor ones in a footnote (at body size). The HTML part of a
  mixed message prints only as an attachment line. Found: `gethome()`
  cut a HOME of 100+ characters, losing all preferences (a test job
  reached `lpr`); fixed on trunk. See
  `claude-history/print-phase5-ezprint-REPORT.md`.
- **Done 2026-12-12 (3161cad305): phase 5 session B.** One ezprint run
  prints all its files as one PDF job, each from a new page, numbering
  its own pages; failures renamed `PrintErr.N`, the rest still print.
  msprint.c sorts the print queue (readdir order on APFS is scrambled).
  `run-ezprinttest` covers ezprint headlessly. Header trimming (survey
  session 3) needed nothing: headers already print as decided.
- **Done 2026-12-13 (da3996dee1): phase 5 session C.** sendmessage
  Preview gains "Show as it will look": the draft wrapped as text822
  and previewed as a received message prints (no Printed-* lines).
  Menu item "Preview Non-Andrew" renamed "Preview". Left: an empty
  `CC:` shows as a bare header.
- **Done 2026-12-13 (075628be7f): phase 5 session D.** HTML lset
  rounded corners and borders print (rounded background, child clipped
  to the shape, border ring inside the edge, as the screen's
  `DrawRoundedBox`); new `printdev_Clip`. HTML render-then-print test
  mode `htmlatktest.test print`; every html-synth fixture is a golden.
- **Done 2026-12-13 (6057a48494): phase 5 session E.** Wide HTML tables
  (`lsetscrollview`) print at their pixel width, scaled down to the
  column when wider, with no scroller border or bar.
- **Done 2026-12-13 (20075dad67): phase 5 session F.** Shrink-to-fit
  lset cells print at their measured width; lsetview and
  lsetscrollview answer `GetPrintOrigin`; a newline after an inset
  that fills its line no longer starts a blank line (40 goldens moved,
  checked against screen captures).
- **Done 2026-12-13, phase 5 sessions G-J.** messages gains Preview and
  Preview All (99aa933a84) and This Message > Show All Headers, which
  printing follows (2708f3bf45); mail shows and prints key headers only
  by default, with "Hide minor headers", "Print minor headers" and
  "Print minor headers as a footnote" on the options screen
  (fccfec6b45, 2708f3bf45); an inset taller than a page starts where it
  is instead of on the next page; a fitting pixel-width HTML table
  keeps the scroller's reserved 32 px, as on screen, which gives
  bookrack's gray bands (8c84f8f3cd). Known: tree-wide `.ih`
  dependencies are not tracked (trunk roadmap, Open issues).
- **Phase 5 done.** Its small known differences are accepted as they
  are, not open work (design doc, decision 7). Phase 6 (retire troff)
  is out of scope: troff stays (decision 1, 2026-12-13).
- **Done:** lset fit (2026-12-13). Screen-side inline placement needs
  no change; the remaining `cont-lset-split` differences were two bugs.
  Print: an lset with a minwidth wider than the rest of the line was
  squeezed beside its caption; its print size now reports the minimum,
  so it wraps to its own line and is scaled to the column (`lsetv.c`,
  `txtvps.c` MeasureView). Screen: a stacked percentage split cut off
  its bottom child; its DesiredSize now asks both children (`lsetv.c`).
  1 golden changed. HTML mail unchanged (htmlprv captures, wdc review).
  See `claude-history/print-lset-fit-REPORT.md`.
- **Next step:** none planned. Lset fit merged to trunk 2026-12-13.
- **Added to phase 4 (2026-12-11, wdc):** the value family
  (`src/atk/value/`, 22 view classes on `valuev`: piano keys, sliders,
  buttons, bar graphs, on/off, check, four-way, click list, entry and
  string fields, ...). Missed by the original plan; still placeholders
  in `piano_isolated` (15) and `xmas` (1). A full inventory of view
  classes without print support is in
  `claude-history/print-inventory-REPORT.md`.
- **Follow-up:** PDF previews leave their temp file in `/tmp` (`open`
  returns before Preview reads it). Keep them in one private directory
  and clear old ones at the next preview.

### HTML mail rendering

- **Design doc:** `html-mail-rendering-design.md` — sanitization
  allowlist, table strategy (see below — pivoted mid-project), image
  strategy (`image__ReadOtherFormat` capability check + fallback,
  including PNG — see below), and the explicit renderer-level fallback
  contract. Developed on the `html` branch, merged into `trunk`
  2026-12-01 (`925ac8161d`) and the branch closed; further work
  happens in trunk, or on a new project branch for a larger
  initiative.
- **Status: core rendering done, verified live against real mail.**
  MIME body decoding was already solid (see `porting-changelog.md`'s
  2026-08-09/2026-08-10 entries); the actual rendering pipeline is now
  built and wired in, in three stages, mirroring how `mimepart.c`
  already sits outside ATK so both `cui` and `messages` can share it:
  1. **Parser** (`htmlpart.c`, 2026-08-15) — ATK-independent
     tokenizer + sanitization-allowlist tree builder. 20/20 tests.
  2. **Plain-text renderer** (`htmltext.c`, 2026-08-15) — walks the
     parse tree to text; what `cui` always uses. 13/13 tests.
  3. **ATK-styled renderer** (`htmlatk.c`, 2026-08-16) — real clickable
     links, inline images, styled text; wired into `text822.c`/`cui`
     the same day, retiring the old `mimepart_HtmlToText` shim.
  Midway through Stage 3, the originally planned table strategy
  (Andrew's `table`/`spread` grid object) turned out not to fit real
  mail: it's a fixed-pixel grid that doesn't reflow with window width,
  the way marketing HTML's near-universal wrapper-table boilerplate
  needs. Pivoted to `lset`/`lpair` instead (percentage-based, does
  reflow), plus a "peeling" heuristic that collapses that wrapper
  boilerplate down to real content — see the design doc's "Table
  strategy" section for the full reasoning and known imperfections.
  That pivot surfaced (and fixed) a real core-ATK bug along the way —
  `BackSpace`'s end-of-file line padding could infinite-loop `^V`
  scrolling against a disproportionately tall embedded view — plus,
  today, two more real-mail rendering bugs (isolated blank spacer rows
  never coalescing, hidden `display:none` preheader text rendering as
  visible body text), both found live against a real National Grid
  message (now saved at `revival/tests/national-grid.html`) and fixed.
  **PNG images now render inline, 2026-08-19** — the `image` inset
  itself gained a real PNG decoder (see the `image` row above), and
  `htmlatk.c`/`text822.c`'s image dispatch was updated to route
  `image/png` to it (previously fell through to `raster`, which
  can't decode PNG, so real mail's PNG logos/graphics — the single
  most common inline-image format — always showed as a text
  placeholder). Confirmed live against real-world mail images.
  **Link clicks now work, 2026-09-16** — a `Hit()` override
  (`htmlatk_HandleLinkHit`, `htmlatk.c`) shared by `t822view`
  (message body) and the new `htmllinkview` class (table-cell
  leaves, `htmllinkv.ch`/`.c`) makes left-click launch a link's URL
  and right-click copy it to the X cut buffer. Covers plain text
  links (top-level and nested in tables) and `<a href><img></a>`
  image links alike; the image case needed its own fix — core ATK's
  `imagev` requests input focus on click, which swallows the
  matching button-release, so that path acts on mouse-down instead
  of mouse-up (see `porting-assessment.md` for the full mechanism).
  Confirmed live against all five National Grid links (three footer
  links, one body link, one header wordmark) and all nine of its
  image-wrapped links.
  **`cid:` embedded-image resolution now works, 2026-09-17** —
  `mimepart.c` now parses each MIME part's `Content-ID` header
  (`struct mimepart`'s new `contentid` field, stripped of `<>` and
  whitespace) and exposes `mimepart_FindByContentID()` to look one up;
  `text822.c`'s `RenderHtmlPart()` passes its sibling-part scope
  through a new combined resolver (`ResolveImage()`) that tries `cid:`
  first (always, no opt-in — the bytes are already in the message, no
  network involved) and falls back to the existing `http(s)://`
  resolver only when remote loading is on. Confirmed against a real
  inbox message (Microsoft Teams sender-avatar notification: a 32×32
  circular `cid:`-referenced image renders correctly instead of a
  placeholder) — found via `grep -rlia '^Content-ID:' ~/.IMAP | xargs
  grep -lia 'src="cid:'` against the local IMAP mirror, rather than
  a synthetic test message. A synthetic fixture also exists,
  `revival/tests/cid-image-test.eml` (`multipart/related`, one
  embedded 4×4 PNG), for offline/regression use.
- **Open items** (this is the canonical list — add here when found,
  remove when fixed; detailed root-cause writeups live elsewhere and
  are linked below, but status itself lives only here):
  1. Superseded by a correct diagnosis (2026-09-22, `revival/doc/
     html-scroll-plan.md`): a `<table>`'s own `width=` already declares
     intent — `100%`/unset means "flow" (unchanged, still reflows), a
     literal pixel value means the author wants that real width even
     if it doesn't fit, matching Thunderbird. Implemented as two new
     classes, `lsetscrollview`/`lsetscrollcontent`
     (`src/atkams/messages/lib/lsetscrlv.c`/`lsetscrlc.c`), that wrap
     just a pixel-width table's own outermost row in a self-contained
     horizontally-scrollable inset — `lpair.c`/`textv.c`/`drawtxtv.c`
     untouched. `lset.minwidth` (`lset.ch`) carries the bottom-up
     natural width computation `htmlatk.c` needs to decide which
     tables get wrapped. Border/scrollbar chrome show only when a
     table doesn't fit, decided per-`FullUpdate` from real placed
     geometry — this needed two small, generic additions to core
     `scroll.ch`/`.c` (`SetDrawBorder`/`GetDrawBorder`, and a
     `drawborderoverridden` flag so `scroll`'s own lazily-initialized
     `InitPrefs` doesn't clobber an explicit per-instance override on
     an object's first paint), both pure additions that only affect
     instances that call them. bookrack.html's crash-during-page-
     forward (recursing `DesiredSize` into an unlinked nested table,
     landing in real color-allocation code) and a "two frames, one or
     neither clears on navigation" chrome-flicker bug (view_Remove
     teardown passes and the `InitPrefs` clobber above, respectively)
     are both fixed and live-verified. The national-grid.html "large
     block of blank vertical space" bug (2026-09-23) was also fixed:
     root cause was `htmlatk.c`'s `CellMinwidth` folding a purely local
     icon-cell sizing hint (`fixedpx`) into the same signal
     `BuildLsetGrid`'s tableau-floor detection uses, so any row with so
     much as one icon `<td>` got wrongly treated as declaring a
     table-wide pixel design width — crushing unrelated paragraph
     content down to the icon's own width. Fixed by excluding `fixedpx`
     from that composition; `fixedpx` still flows to `BuildLsetChain`'s
     own split-sizing, unchanged, via its own independent field.

     **Fully fixed 2026-09-25, wdc-confirmed working end to end**
     (found immediately after the whitespace bug above, via the same
     live-testing): the document-wide vertical scrollbar's **elevator
     drag** didn't track correctly once a table this large was on-screen
     — root cause was `textv.c`'s `getinfo()`/`position()` treating
     scrollbar position as proportional to **character count**, which
     stops correlating with real pixel position once a single
     "character" (one embedded HTML table) is several thousand pixels
     tall — confirmed generalizable, not HTML-specific: an ordinary
     `.ez` file with a large embedded raster shows the same class of
     symptom via drag. Fixed by giving oversized `containsView` lines a
     proportional weight in the scrollbar's position encoding, derived
     from their real rendered height and the view's current width/font
     metrics — not a document-wide pixel-height rewrite, which stayed
     out of scope as infeasible without defeating `textview`'s lazy
     rendering. Live-verified: dragging reaches genuine top and bottom
     content in national-grid.html, lands correctly in both endzones,
     and legacy `.ez` scrolling (`revival/testing.ez`) is unaffected.
     Plain left/right *click* scrolling was already fixed earlier and
     remains confirmed working throughout this change.

     Five real bugs were found and fixed live during this work: a
     `dictionary_*` string-literal key silently never matching across
     call sites; an early version's flat weight-addition creating a huge
     unreachable "dead zone" in the track; an LP64 `int`/`long`
     truncation in `scroll.c`'s `set_frame()` (positions now routinely
     exceed `INT_MAX`); an out-of-bounds `self->lines[-1]` read in
     `textv.c`'s `DoUpdate` scroll-shortcut when the viewport is filled
     by a single oversized line; and the actual root cause of the
     endzone mis-landing — `setframe()`'s `off`-revalidation was
     unreachable when a drag decoded exactly to the document's end
     (`off` already `0`, so its own correction never ran). See
     `html-scroll-plan.md`'s **Step 3** for the full design and all five
     bugs. `porting-assessment.md` item q.'s trailing note.

     **A further chain of five bugs found and fixed 2026-09-25**,
     live-testing the `lsetscrollview`/`lsetscrollcontent` tableau
     feature against `bookrack.html` (a genuinely nested multi-table
     message, more demanding than `national-grid.html`'s single floor
     table): (a) a crash on first click — `textview__LinkTree`/
     `FinalizeObject` iterated a textview's viewref dictionary and
     dispatched `view_LinkTree`/`Destroy` on every entry, including the
     elevator-drag weight blob the fix above stashed there under its own
     sentinel key, which isn't a viewref at all; fixed by skipping that
     key in both loops (`textv.c`). (b) Nested tables each independently
     decided to wrap themselves in `lsetscrollview`, producing two
     scrollbars, one nested inside the other; fixed by threading a
     `nested` flag through `htmlatk.c`'s recursive renderer so only the
     outermost tableau row gets wrapped. (c) A drag-scroll crash in core
     `matte.c`'s `DesiredSize`, recursing into a child view before it was
     linked (`view_GetIM` still NULL) and reaching real color-allocation
     code; guarded the same way `lsetscrollcontent__DesiredSize` already
     guarded its own equivalent recursion. (d) The tableau's horizontal
     scrollbar drew but didn't respond to click/drag, and endzone-left
     misdrew stale content: `lsetview__FullUpdate` forwarded a
     `view_FullRedraw` caller's possibly-0×0 rectangle straight through
     to real content (`lpair.c` already had an identical guard for this
     exact case; `lsetview` never got one), and separately
     `lsetscrollcontent`'s own repaint idiom never cleared its background
     before redrawing at a new pan offset, the way `lpair__Update`'s own
     `WantUpdate`-driven path does; both fixed. (e) The **messages
     captions list's** own vertical scrollbar — unrelated to any
     embedded HTML view, but only ever noticed once bookrack-scale
     testing prompted scrolling further through captions than usual —
     started collapsing to a whole-document, non-functional elevator
     after one "scroll back" command in some mailboxes. Root cause: the
     elevator-drag fix above widened `textv.c`'s internal `FINESCROLL`
     scrollbar-position-encoding shift from 7 to 14 bits, but
     `textv.ch`'s `EncodePosition`/`DecodePosition` **macromethods**
     still hardcoded the old literal 7 independently — a sibling site
     the original change's own grep missed because it's a macro body,
     not a read of the `FINESCROLL` symbol. Every `textview` subclass
     inherits those macros; `messages`' `captions` class is the one that
     actually calls them, to decode a `getinfo()`-returned
     (now-14-bit-shifted) position back to a raw character offset —
     silently decoding with the stale 7-bit shift left the result about
     128× too large, which `captions.c`'s own `GetInfo` treated as "off
     the end of the document." Fixed by promoting the shift to one
     shared `textview_FINESCROLL` constant read by both the `#define`
     and the macromethods. Chasing this also surfaced a build-process
     gap worth recording here since it cost real time: classpp inlines
     an inherited macromethod's body from the ancestor class's
     **installed** `build/include/atk/*.ch` copy, not the source tree,
     and that copy is only resynced by `make install`/`dependInstall` in
     the ancestor's own directory — a narrower `make foo.o` leaves it
     stale, so a subclass elsewhere can regenerate its own header and
     silently bake in the *old* macro body even after the source fix is
     correct and compiled. All five: bookrack now renders as one
     correctly-nested tableau, doesn't crash on click or on drag-scroll,
     and both its own horizontal scrollbar and the unrelated captions
     vertical scrollbar are confirmed fully functional.

     **Two more bugs, found the same evening in regression-testing the
     five above:** (f) `lsetview__DesiredSize`'s leaf case had the same
     unlinked-child recursion hazard as (c)'s `matte.c` fix and
     `lsetscrollcontent__DesiredSize`'s own pre-existing guard, just
     reached via a click/page landing on a not-yet-rendered part of the
     tableau rather than drag-scroll; fixed the same way (`lsetv.c`).
     (g) A real crash, unrelated to any of this session's own changes:
     `observable`'s `nObservers`/`maxObservers` (`observe.ch`) were
     `short` since 1988, and `xcolormap`'s observer list — a single
     process-wide cache of every distinct color ever allocated for the
     life of the display connection, never released per-message since
     nothing currently calls `xgraphic__ClearColors` on message-switch —
     overflowed it after enough distinct colors accumulated (a single
     rich photo can exceed 32767 on its own). Root-caused live via
     `lldb` attached to the running process (not a printf trace) after
     several rounds of the crash not being reproducible in any of the
     functions already being traced. Widened to `int` plus added
     missing `malloc`/`realloc` failure checks in `AddObserver`
     (`observe.c`); `observable` is embedded almost everywhere, so this
     needed a full `make Clean; make World` rather than a targeted
     rebuild. Releasing a message's colors when it's replaced (instead
     of only ever accumulating) is a real, separate follow-up, not done
     here — the widened counter just moves the ceiling far out of
     practical reach.

     **One more, found regression-testing left/right-click scroll
     after (g) above was fixed:** (h) clicking (not dragging) inside a
     tall embedded view — e.g. a tableau table — landed at that view's
     very top regardless of where you actually clicked, and right-click
     from there jumped further than expected; both looked like "warps
     to top of document." Root cause: `setframe()`'s `DecodeWeight()`
     helper does double duty for two different callers that share its
     one `long` position encoding — elevator-**drag** (`from_bar_to_range`
     linearly interpolates across the *whole document's* weighted
     track, so a drag landing inside an oversized entry's inflated
     span needs proportional rescaling back down to a real pixel
     offset) and a plain **click** (`position()`, called via
     `whatisat`, already encodes a genuine, correctly-bounded pixel
     offset directly — no interpolation, no rescaling needed).
     `DecodeWeight` had no way to tell which kind of value it was
     given, so it rescaled click values too; since a click's offset is
     tiny next to an oversized entry's multi-million-unit span, the
     rescale collapsed it to ~0 and handed that back as "weight,"
     which then got subtracted straight out in `setframe`, zeroing the
     click's own real sub-line offset. Fixed by recognizing that a
     real click's offset can never exceed the line's own recorded
     `realOffMax` (its actual pixel height), so any decoded value at
     or below that bound is already-real and skips the rescale
     entirely (`textv.c`'s `DecodeWeight`); values above that bound
     (only reachable via drag interpolation) are unaffected. Found and
     confirmed live via file-based tracing (register/lldb weren't
     needed this time) across `scroll.c`'s `CheckBars`/`DoRepeatScroll`
     and `textv.c`'s `whatisat`/`position`/`setframe`/`DecodeWeight`.
  2. **RESOLVED 2026-09-25.** `<td bgcolor="...">`/`style="background-
     color:..."` (`porting-assessment.md` item q.'s trailing note) now
     paints — found while investigating a live report of "missing
     content" in a Book Rack newsletter that turned out to be white
     section-header text rendered on top of this same never-painted
     background, so genuinely invisible rather than absent (the text
     itself was always in the parse tree, confirmed via
     `htmlatktest.test dump`). A cell's own color, cascaded `td` ->
     `tr` -> `table` when the cell/row don't declare one, resolves to
     an X11 color string on the cell's own `lset` leaf (`lset.ch`'s new
     `bgcolor` field, `\V6`); `lsetv.c`'s `makeview()` sets it once on
     the leaf's real content view via `view_SetBackgroundColor` (after
     `view_LinkTree`, not before — doing it earlier crashed live in
     `xgraphic_ApproximateColor` on a not-yet-linked view's null
     colormap, same lazy-linking invariant as
     `project_lazy_linking_invariant.md`). That one call recolors every
     ordinary `WhitePattern`-based erase `drawtxtv.c`/`textv.c` already
     do, since a `WhitePattern` fill actually paints using the view's
     *current background pixel*, not literally hardcoded white —
     confirmed in `xgraphic.c` — so no shared text-rendering code
     needed touching. A color found on a cell whose own content is
     itself spliced/peeled/ambient-embedded (BuildLsetGrid's nested-
     table splice, BuildLsetCell's sole-nested-table peel, or a cell's
     ambient text embedding a further nested view) is pushed down
     recursively into every real leaf inside it, however many levels
     deep (`ApplyBgColorRecursive`/`ApplyBgColorToTextEmbeds`,
     htmlatk.c) — a split node's own color is never enough on its own,
     since nothing ever reads it (only a leaf has a real view to
     paint). Fixing this also exposed a second, unrelated bug in the
     same live test: a floated-table-pair's own composed `minwidth`
     (`BuildLsetChain`) was never consulted by `lsetview__DesiredSize`'s
     split-node case, so a book-review card pair asking for 580px of
     real width silently got crushed to whatever narrow width its
     enclosing ambient cell happened to offer — fixed by having a split
     report `max(super's own result, its own composed minwidth)`.
     **Both follow-ups found live, RESOLVED 2026-09-26** (same
     investigation, wdc's own live screenshots pinpointed each one):
     - A blank spacer `<tr>` between two sections was being dropped
       unconditionally by `BuildLsetGrid`'s blank-row coalescing (an
       optimization to avoid doubling row count for repeating spacer
       patterns) — not miscolored, just gone, fusing an olive banner
       directly against its own light-blue content section with no
       gap where Thunderbird shows one. Fixed by keeping exactly one
       row per blank run whenever dropping it would fuse two rows that
       resolve to different colors (or colored/colorless), *or* when
       either neighbor declares its own `border-bottom` even if both
       sides share the same color (Book Rack's book-review cards are
       each an independently bordered box, not one continuous wash) —
       `RowEffectiveBgColor`/`RowHasVisibleBorder`, `htmlatk.c`. The
       `border-bottom` check needed `border-bottom` added to
       `htmlpart.c`'s CSS style-property allowlist first (silently
       stripped before `htmlatk.c` ever saw it, same failure shape as
       the earlier `font-size`/`font-family`/`text-align` additions).
     - Individual leaf rectangles inside a colored multi-cell card
       didn't tile perfectly edge-to-edge, leaving a visible seam
       between cells that should touch exactly. Root cause was NOT
       pixel-rounding as first suspected — traced live (temporary
       `DesiredSize`/`ResetDimensions` instrumentation) to two separate,
       always-on reservations in shared core classes: `lpair`'s
       `lpair_ComputeSizesFromTotal`/`lpair_ResetDimensions` always
       reserve 1px between a split's two children, even with `nobar`
       set (`nobar` only suppresses the *drawn* divider line per its
       own comment, not the reserved space — fine for lpair's original
       resizable-window-pane job, visible as a stray line/seam once
       HTML rendering expects cells to touch exactly); and `matte`
       (which wraps every view embedded in text, `drawtxtv.c`) always
       reserves a 2px picture-frame margin and draws an outline around
       its child, appropriate for its original job of a manually
       resizable embedded object, not a table that should have no
       frame at all. Both are widely-shared classes (`lpair` under
       every window split via `frame`; `matte` under every embedded
       view in any text), so neither got its default behavior changed
       — each gained a narrow, opt-in escape hatch instead:
       `lpair_NOSEAM` (a new bit packed into the existing `movable`
       parameter, same technique as `lpair_NOBAR`/`lpair_VCENTER`/
       `lpair_AUTOHEIGHT`) and `matte`'s new `noborder` field (set once
       in `matte__Create` by checking the embedded dataobject's own
       class name against `"lset"`, zero signature change). `lset.ch`
       gained a matching `noseam` field (`\V7`) that `htmlatk.c` sets
       alongside `nobar` at both of its split-building sites.
  3. **Known limitation, living with it** (2026-11-30; see the list
     after item 20). Paging isn't pixel-accurate — landing positions are approximate,
     not exact. Distinct from the forward-paging double-count bug
     fixed 2026-09-13 (`porting-assessment.md` item r.) — this is the
     underlying character-count-based positioning model's residual
     imprecision, present even with that fixed, only mitigated by the
     table strategy's "peeling" heuristic, not fixed at the root.
     A second double count, in `MoveForward`'s branch for a tall
     line that is *not* the last, made `<space>` skip whole blocks
     (the Economist's "Vote in the poll") on every press after the
     first inside a tall table row. **FIXED 2026-11-15**,
     wdc-confirmed: `pixelsComingOffTop = units - i`, as in the
     last-line branch. Original 1994 code.
  4. **RESOLVED** (wdc-confirmed against Thunderbird 2026-11-30; fixed
     along the way by later layout work). Three National Grid
     header-row cosmetic issues: a link sits too high above its divider bar, that
     link uses the wrong font/weight, and the divider bar is top-
     rather than vertically-centered against its icon row.
  5. **Known limitation, living with it** for the remaining imprecision
     below (2026-11-30; see the list after item 20). Hovering a link
     posts a distinctive cursor (`Cursor_Gunsight`,
     the same one hyplink's pushbutton view uses) for table-cell links
     — both image-wrapped and plain-text — fixed 2026-09-16 using
     `im_PostCursor`/`RetractCursor` (`im.c`/`xim.c`), the same idiom
     `imagev.c` and `pshbttnv.c` already use for their own cursors:
     `xim__PostCursor` creates a small invisible child X window over
     the given rectangle with that cursor shape assigned via X11's
     native per-window cursor property, so the X server shows it
     automatically as the pointer enters/exits, no motion-event
     polling needed. `htmllinkview` (`htmllinkv.c`) now owns a
     `struct cursor *` and re-posts it over its own bounds from
     `FullUpdate`, gated by the new `htmlatk_TextHasLink()`
     (`htmlatk.c`) so a cell with no link in it at all gets no cursor
     change (initial version applied the cursor to every table cell
     unconditionally — reported live, fixed same day).

     Known remaining imprecision, deliberately deferred (not a
     fundamental limitation — see below): `htmlatk_TextHasLink()` is a
     *view-level* gate, not per-run. A table cell that mixes an href
     run with plain text (e.g. the "schedule an appointment" paragraph
     — only the underlined phrase is a link) shows the cursor over the
     *whole* cell, not just the link run. A whole-paragraph link (e.g.
     "National Grid") is unaffected since the view's bounds and the
     link's bounds coincide. The exact fix is scoped, not just
     theorized: `DrawBar()` in `src/atk/text/drawtxtv.c` (~line 922)
     already computes the precise per-run on-screen rectangle used to
     draw that same underline (`bx, by, width` plus font ascent/
     descent) — hooking that to also post a cursor when the run's
     style carries our "href" attribute would give pixel-exact
     coverage. Deferred because it means editing core text-rendering
     code (drawtxtv.c, shared by every ATK app) rather than this
     project's own `htmlatk.c`/`htmllinkv.c`, and a link that wraps
     across multiple visual lines would need one `struct cursor` per
     line-segment (each `PostCursor` call only tracks one rectangle) —
     meaningfully bigger scope than anything else in this item.

     Separately, inline text links in the *main message body*
     (`t822view`, not a table cell) still have no hover cursor at all
     — they're a character range inside one large view, not their own
     view, so even the coarse whole-view gate doesn't apply; that case
     needs the same `DrawBar()` hook described above to be fixed at
     all, not just made precise.
  6. **CLOSED 2026-11-30**, moved to the known limitations after item 21
     (two HTML readers, by design). Original item: *optional, low
     priority:* retarget `htmlview`'s own standalone
     viewer onto this same shared parser, so there's one HTML engine
     in the tree rather than two. `htmlview`'s composition/authoring
     side (hand-building a document, not parsing untrusted wire HTML)
     is a separate concern and doesn't need to change.
  7. **CLOSED 2026-11-30, not a bug**: `html-render-tests` case 2
     (`r02`) shows an empty colored cell beside text kept in its
     color, a 1px column with no width (as a browser sizes it) and its
     declared width otherwise; colored band and spacer rows are kept
     too (cases 1, 3). Original concern, *noticed while closing out
     item 2:* `NodeIsVisuallyEmpty`/`CellIsEmpty` (`htmlatk.c`) decide
     "empty" purely from text/img/table content, unaware bgcolor now
     exists — their own reasoning ("this renderer has no border/
     background rendering at all, so a visually-empty cell genuinely
     has nothing to show") predates item 2's fix and is now inaccurate
     for a colored-but-textless decorative cell, which would
     legitimately show a visible colored bar. Could mean such a cell's
     row gets dropped (`RowIsEntirelyBlank`) or its content silently
     discarded (the trivial-wrapper/sole-nested-table peels), losing a
     real decorative color band. No fixture has shown this live yet —
     confirm it's real before investing in a fix. Item 8's
     zero-width-column rule (2026-09-27) uses the same `CellIsEmpty`
     test, so a colored empty column with no `width=` now also
     collapses to 1px.
  8. **RESOLVED 2026-09-27** (`9e9ff1ce73`, `5d9b7447e7`), wdc-confirmed
     against bookrack.html. Three table-layout bugs in `htmlatk.c`'s
     grid builder, previously misdiagnosed as a textview width-cascade
     problem (see `revival.md`, "Old bugs never found till now"):
     - `rowspan` was ignored when counting columns, so a row under a
       spanning cell looked one cell short and got a proportional
       filler. The Book Reviews text column lost half its width to a
       filler standing in for a 15px `rowspan="5"` spacer. Fixed with
       a whole-table grid pre-pass (`ComputeTableGrid`) that reserves
       spanned columns with placeholders.
     - An empty `<td>` with no `width=` took an equal share of its
       row; a browser gives such a column no width. It clipped the
       starred Book Reviews cover to half its cell. Columns whose cells
       are all empty and width-less are now 1px.
     - A run of fixed-width cells at the right end of a row got 0px,
       because a fixed cell could only be a split's left child. The
       newsletter's outer `[1|10|4|content|4|10|1]` frame lost its
       right 15px, putting text flush against the right edge. Fixed
       with a new right-fixed split type, `lsetview_MakeHorzFixedRight`
       (`lsetv.ch`, backed by `lpair`'s existing `lpair_BOTTOMFIXED`).
  9. **RESOLVED 2026-09-27** (`99fd1423e0`), wdc-confirmed against bookrack.html.
     `lsetscrollview` reported its width as the table's `minwidth` + 8
     and decided whether to scroll against bare `minwidth`, but
     `lsetscrollcontent` laid its content out at `minwidth` + 12, so a
     table that fit lost its right 4px with no scrollbar to reach them
     (measured: box 648px, content 652px). Both classes now use one
     constant, `lsetscrollcontent_MINWIDTH_SAFETY_PAD` (`lsetscrlc.ch`),
     for the reported width and the scroll decision; the border pad now
     applies to height only, since the border is drawn only when the
     table scrolls.
  10. **RESOLVED 2026-09-28** (`a232e8403c`, `ee0de0a0af`,
      `36b73f69ce`), wdc-confirmed against bookrack.html, with
      national-grid and the piano document regression-tested. The
      remaining bookrack.html differences from Thunderbird, and several
      found while fixing them:
      - Cells now get the full row height, so backgrounds line up, and
        each leaf places its content by the cell's `valign` (default
        middle) and paints the rest in its color. `lpair_VCENTER`,
        which shrank the whole cell, is no longer used for tables.
      - Cell and table `height="N"` is a minimum height; a table's
        `cellpadding` insets every cell.
      - Cell text was fully justified because a `text` object with no
        global style defaults to `style_LeftAndRightJustified`
        (`text.c`); cells now get a left-justified global style, as
        the message body already did (`text822.c`).
      - `<div>` breaks lines, not paragraphs, and a one-`<br>` spacer
        `div` with a line-height under 8px is dropped.
      - Cells at a table's edge whose `rowspan` covers every row
        become a side column beside the other rows, stacked (title and
        author beside the Featured Titles star).
      - A row that overlaps a span-only row's `rowspan` cell is placed
        above it; `lset` can't overlap cells (the starred cover).
      - Consecutive floated tables form one run: left floats from the
        left, right floats from the right, pixel `width=` as a fixed
        column, a gap filler between when all are fixed. A floated
        cover or icon with no `width=` is measured from the loaded
        image, on either side.
      - `<table align="center">` of pixel width is centered; a table
        with no `width=` whose content has a fixed width shrinks to
        it, placed by the outer cell's alignment.
      - A paragraph opening with a floated `<img>` becomes a row: the
        image in a fixed column, the text beside it.
      The new `lset` fields (`valign`, `minheight`, `halign`,
      `contentwidth`, `padding`) are persisted as `\V 8`.
  11. **RESOLVED** (wdc-confirmed against Thunderbird 2026-11-30; fixed
      along the way by later layout work). bookrack.html differences
      from Thunderbird still visible after item 10:
      - Featured Titles titles render smaller than Thunderbird's 20px
        Georgia.
      - `border-bottom` rules (the 4px line under each Featured card)
        aren't drawn.
      - The starred cover's star sits above the cover instead of
        overlapping its corner (item 10), so that card is a little
        taller than its partner.
      - A floated-image paragraph whose text is taller than the image
        stays in its narrower column; a browser wraps the rest under
        the image.
  12. **RESOLVED 2026-11-30**: a `<div>` margin of 8px (6pt, half an
      em) or more on either side now gives a blank line there, as a
      `<p>`'s does (`DivMarginsBlank`); zero, `auto` and small margins
      don't. Amazon's footer gained the one blank line its
      `margin-top:20px` asks for; the other real fixtures are
      unchanged. Locked in by `html-render-tests` case 4 (`r04`).
      Original item: validate the `<div>` change (item 10) beyond Gmail. A `div` no
      longer gets paragraph spacing, which is browser-correct, but a
      template that spaces paragraph `div`s with CSS `margin` (not
      honored) now shows none. It removed the most newlines from the
      Amazon fixture (43 of 112); compare that fixture and an Apple
      Mail message against a browser. If spacing is lost, honor a
      `div`'s vertical margin as a blank line. One real Gmail message
      ("Re: Apartment for Holly Folly") already matches Thunderbird.
  13. Two gaps seen in that Gmail message, both older than item 10:
      - `<blockquote>` gets a paragraph break but no indent, so
        quoted replies are flush left; Thunderbird indents each level
        and draws a bar.
        **Indent RESOLVED 2026-11-15**, wdc-confirmed ("Re: Apartment
        for Holly Folly", and a nested test page): `<blockquote>`
        carries `htmlatk-quote`, a quarter inch of relative left margin
        (`style_LeftMargin`, as ez's Quotation style), so each nested
        level steps in. **Bar RESOLVED 2026-11-30**, wdc-confirmed
        (messages and htmlprv): a new core style flag,
        `style_QuoteBar`, set by `htmlatk-quote`, draws a 2px gray bar
        per nesting level (`DrawQuoteBars`, `drawtxtv.c`), each at the
        margin where its level begins; a quote's bar stops at its last
        line, as Thunderbird's does. Locked in by `html-render-tests`
        case 9. See the design doc's Quoted text section.
      - **RESOLVED 2026-10-25** (item 14): Gmail's narrow no-break
        space (U+202F, as in "12:25 PM") rendered as "?". The Unicode
        space characters now map to a plain space.
  14. **RESOLVED 2026-10-25**, wdc-confirmed against The Economist
      "Insider" in `htmlprv`, plus National Grid paging in `messages`.
      Fixed: preheader `?` rows (zero-width and narrow-space
      characters, `max-height:0` hiding); flattened wrapper tables and
      `<div>`s now pass their background and `max-width` down, so the
      bands are colored and the 600px column is centered; text and
      link colors are checked for contrast against the background
      actually painted; zero-margin paragraphs get no blank line;
      empty spacer cells take their column's width; `!important` is
      stripped. A first try at the stripe between row views made each
      view sit on its baseline, which broke `<space>` paging. That was
      reverted, and a 1pt row line now shrinks the stripe instead.
  15. Economist gaps left after item 14:
      - **RESOLVED 2026-11-14**, wdc-confirmed: links styled as
        buttons rendered as plain text, since ATK can't paint a
        background behind inline text. A link with its own background
        or a top or left border now becomes a small `lset` box on its
        own line (`RenderLinkButton`), with the link's background,
        padding and borders. The box width is estimated from the
        label length and font size (text isn't measurable at render
        time), so it runs wider than Thunderbird's; corners are
        square. Border longhands (`border-width`/`-style`/`-color`)
        are now read too.
      - Transparent PNGs drew their see-through pixels as whatever
        color they held, often black (the "Try it now" play icon was
        a black square). **RESOLVED 2026-11-14**, wdc-confirmed,
        improving National Grid too: `png.c` blends alpha and `tRNS`
        transparency onto a background color
        (`png_SetAlphaBackground`, default white), and the HTML
        renderer sets it to the color painted behind each image.
      - **RESOLVED 2026-11-14**, wdc-confirmed in `htmlprv` and
        `messages` (Economist, National Grid paging, bookrack, the
        "Mail for your ears" demo): the 1–2px white seam between row
        views. Each embedded row now sets `lset`'s in-memory
        `toporigin`, and `lsetview`/`lsetscrollview` report a y origin
        of up to 8px. That covers the row line's font ascent, so the
        row's top meets the top of its line. The offset stays small
        so textview still sees a tall view when paging.
      - Text sitting directly in a colored `<div>` (not in a table
        cell) stays on white, for the same reason as button links.
        **RESOLVED** (wdc-confirmed 2026-11-30): the `<div>` block now
        renders on its color.
      - The Insider's sponsor image ("SUPPORTED BY cisco", alt text
        "desktop") showed as `[image: desktop]`. **RESOLVED
        2026-11-16**, wdc-confirmed: its URL has literal spaces in the
        query string, and curl refused it as malformed (exit 3).
        `httpimg.c` now percent-encodes what a URL can't hold before
        calling curl, and passes `-g` so `[ ]`/`{ }` stay literal.
        Security and privacy notes on remote fetching are in the
        design doc's Images section.
      - Remote image fetches could reach the reader's own network
        (localhost, routers, cloud metadata). **IMPLEMENTED 2026-11-16**,
        wdc-confirmed: `httpimg.c` refuses loopback, private,
        link-local, CGNAT, multicast and reserved addresses (IPv4 and
        IPv6) after resolving each host, pins curl to the checked
        address, follows redirects itself so each hop is checked, and
        refuses `user:pass@` URLs. The remaining security items are
        listed in the design doc.
      - **RESOLVED 2026-11-14**, wdc-confirmed: the circular editor's
        photo was missing because the vendored IJG v4 libjpeg (1992)
        can't decode progressive JPEGs. `jpeg.c` now uses Homebrew's
        libjpeg-turbo, linked statically, a new build prerequisite;
        see `porting-changelog.md`. Drawn round since 2026-11-15 (see
        round images below).
      - Encoded Subject lines (RFC 2047) aren't decoded; no decoder
        exists anywhere in the tree.
        **Header block FIXED 2026-11-15**, wdc-confirmed:
        `mimepart_DecodeHeader` (`mimepart.c`, tested by
        `mimeparttest header`), used by text822 for the displayed
        header lines. **Captions FIXED 2026-11-15** for newly filed
        mail: `bldcapt.c` decodes the subject before its 30-character
        cut (wdc-confirmed, Bed Bath & Beyond), and
        `FindPrettiestFromString` (`prettyn.c`) decodes the sender's
        name after parsing, before it shortens it (tested directly on
        a Kohl's header). Stored captions are rebuilt by `imapsync
        -recaption -folders <list>` (wdc-confirmed 2026-11-15, Kohl's
        caption now decoded): local only, no login, journal
        suppressed; it rebuilds only captions containing `=?` or
        ending `@???` and rewrites just the caption. Reconstruct won't
        do, since `SalvageOldSnapshot` restores any ASCII caption.
      - Captions showed `name@???` when the From header was folded onto
        a second line with CRLF endings (common in IMAP mail).
        **FIXED 2026-11-15**, wdc-confirmed via `-recaption`: the
        address lexer (`parsel.flex`, and `parsel.lex` to match) had no
        rule for CR, so the grammar's error recovery returned the
        display name alone as the address, with no host, and reported
        success. CR is now whitespace. Affects every address parse of
        IMAP mail (`cui`, `imapsync`, `nns`, `eatmail`, `amsn.do`),
        not just captions. Original 1994 code.
      - A sender in the old `addr (Name)` form got an empty caption
        name. **FIXED 2026-11-15**, wdc-confirmed via `-recaption`:
        the address lexer's helpers copy comments and quoted strings
        into `yytext`, an array in lex but a pointer into the input
        buffer in flex; a trailing comment ran input() to the end of
        the buffer, which moved, and came back as `(`. `parsel.flex`
        now declares `%array`. `prettyn.c`'s `if (*RealFrom = '(')`
        is now `==`. `-recaption` also rebuilds captions whose sender
        starts with `@`.
      - Reply and forward subjects, and forwarding itself, need a
        project of their own: forwarding in a modern MIME world.
        Explored 2026-11-15 and set aside at wdc's call; the work is
        saved, with notes on each piece, in
        `patches/forwarding-mime-wip.patch` (applies with `patch -p0`
        from the checkout root). Current state:
        - **Forwarding is broken.** `reply.c` builds a forward draft as
          `multipart/mixed` with the original as `message/rfc822`, and
          the revival's `multipart/mixed` handling in `text822.c` lists
          that part as `[attachment: unnamed (message/rfc822, N
          bytes)]`, which sendmessage then sends instead of the
          message. The patch renders it inline with key headers only.
        - Reply/forward subjects show raw `=?...?=`. Decoding only when
          lossless (the patch) still leaves emoji and non-Latin
          subjects raw, which is confusing; the real choice of what to
          forward, and how, is the project's question.
        - An outgoing Subject typed with accents goes out as raw 8-bit.
          The patch's `EncodeSubject` (`submsg.c`) fixes that on its
          own and could land separately.
        - Resend keeps the whole original, headers and MIME intact,
          adding only `ReSent-*` headers (`submsg.c`,
          `AMS_SEND_ISRESEND`).
      - **RESOLVED 2026-11-14**, wdc-confirmed: serif `font-family`
        requests fell back to fontconfig's default face (Verdana).
        `htmlatk.c` kept only the first CSS family, usually a web font
        that isn't installed, and `xfontd.c` passed fontconfig an
        unescaped name, where the `-` in `ui-serif` or `sans-serif`
        starts a point size. The whole list now goes through,
        blank-free and escaped, and fontconfig picks the first
        installed family (Georgia, Helvetica), as Thunderbird does.
        `font-family: inherit` no longer names a family.
      - The column holds 600px only because the HTML says so inline;
        the stylesheet isn't parsed. wdc chose to leave this as is.
      - Content the stylesheet hides showed anyway (the phone-only
        "Prefer to listen? / Try it now" block, which Thunderbird
        hides). The parser now reads one kind of `<style>` rule:
        top-level `.class { display:none }`, optionally tag-qualified.
        `@media` blocks are skipped (that's where templates re-show
        phone-only content), as are `<style>` blocks in Outlook-only
        comments. Elements with such a class are dropped like
        `<script>`. **2026-11-14**, wdc-confirmed: simple top-level
        rules (`a`, `.x`, `a.x`, with `a:link`/`a:visited` as `a`) are
        merged into matching elements' inline style, tag rules before
        class rules before the element's own `style=` (filter_style's
        last-wins keeps that precedence). Descendant selectors, ids,
        other pseudo-classes and `@media` are ignored.
      - **RESOLVED 2026-11-14**, wdc-confirmed: bold headings were
        regular, because `font-weight` only recognized the word `bold`.
        A numeric weight of 600 or more (the Economist uses 700), or
        `bolder`, is now bold.
      - **RESOLVED 2026-11-14**, wdc-confirmed (Economist, National
        Grid paging, bookrack, LinkedIn): no section dividers and no
        space between sections. A table's or cell's CSS `border-top`
        and `border-bottom` now draw as rules: an exactly-sized leaf
        stacked in the cell's `lset` tree (`StackRule`), or, for a table
        that sits directly in the text, a rule row of its own (at least
        2px, the row line's minimum). CSS `padding` is kept and honored:
        per side on table cells (new `lset` fields, `.ez` format `\V 9`,
        alongside `fixedheight` for the rule leaves), and as spacer rows
        for a flattened wrapper cell, which has no leaf to pad. Both
        also survive the two shortcuts that let a nested table stand in
        for its cell, which had dropped them. A cell's column includes
        its horizontal padding, as in CSS. `<hr>` is a 2px gray rule,
        not a line of dashes. `toporigin`'s offset is now half the
        view's height, up to 8px, so a short row fills its line.
      - **RESOLVED 2026-11-14**, wdc-confirmed: a 1px white box around
        inline images on dark bands (the footer icons, the red quote
        mark). Traced with temporary file-based tracing: each image
        view painted exactly its own rectangle, but text wraps every
        embedded view in a `matte`, whose 1px border is cleared in the
        matte's own (white) background. `matte` now drops that border
        for an image marked borderless (`image_SetNoBorder`, set on
        inline mail images), as it already did for `lset` content.
      - The quote mark draws at 32x24 from its `width="32"`; Thunderbird
        follows its inline style, 28x20. Closed 2026-11-30 at wdc's call
        with the rest of item 15.
      - **RESOLVED 2026-11-14**, wdc-confirmed (Economist, bookrack): the
        "Vote in the poll" button's outline, a four-sided CSS `border`
        on a 258px `max-width` table. Left and right borders are now
        fixed 1px columns (`StackSideRule`), the `border` shorthand is
        read, a table with no `width=` is centered at its CSS
        `max-width`, and a real table's borders are stacked into its
        row lsets, exact to the pixel. A wrapper table with side
        borders is no longer flattened. Its corners have been
        rounded since 2026-11-16 (see rounded tables below).

        four-sided CSS `border` on its table; only top and bottom
        borders are drawn so far.
  16. Found during the item 15 work (all fixed as of 2026-11-15):
      - `gif.c`'s loader closes the `FILE*` its caller passed in, and
        the callers (`image.c`, `image__ReadOtherFormat`,
        `htmlatk.c`) close it again. If another `fopen` reuses the
        slot in between, the second close shuts the wrong file.
        `jpeg.c` had the same bug and is fixed.
        **FIXED 2026-11-15**, wdc-confirmed (Economist, bookrack,
        National Grid, LinkedIn): `gif__Load` closes only a file it
        opened, as `LoadJFIF` does. htmlatk's
        `fmemopen` path made this a real double free for every
        mislabeled JPEG tried as a GIF first.
      - Exif orientation is ignored, so a phone photo stored sideways
        displays sideways.
        **FIXED 2026-11-15**, wdc-confirmed (ez Import of a test file
        tagged 6; no change in Economist, LinkedIn, bookrack):
        `LoadJFIF` saves APP1, reads tag 0x0112 from IFD0 (either byte
        order), and turns the pixels into place; 5-8 swap width and
        height. Saved copies are upright with no Exif.
      - `imgtest`'s header suggests the class `imagev` for format
        auto-detection, but `imagev` is a view, not an image class,
        and it crashes (bus error). Nothing auto-detects image formats;
        Import makes the user pick the type.
        **FIXED 2026-11-15:** `imgtest` refuses a class that isn't an
        `image` subclass (`class_IsTypeByName`), and its header no
        longer suggests `imagev`.
      - bookrack's Book Reviews covers were clipped on the right.
        **RESOLVED 2026-11-15**, wdc-confirmed (bookrack, Economist,
        National Grid, LinkedIn). Each card is a `width=150` cover cell
        beside a `width=140` text cell. Row cells were weighted only by
        colspan, so the split was even and the cover's 150px of content
        got 145px. A row whose proportional cells all declare pixel
        widths is now split by those widths (`htmlatk.c`,
        `CellDeclaredPixelWidth`). The covers were still a few pixels
        short until the margin fix in the next entry.
      - bookrack's 600px Artemis Fowl banner and header icons, and its
        covers, lost pixels on the right; the Economist's masthead text
        sat against its column's edges. **RESOLVED 2026-11-15**,
        wdc-confirmed (bookrack, Economist, National Grid, LinkedIn).
        It predated the declared-width split (checked live against the
        build before it). Four causes, all in `htmlatk.c` unless noted:
        - The frame's fixed side columns (`[1|10|4|content|4|10|1]`)
          weren't in its minwidth, so the scroller gave the 640px body
          30px less than it needed. A row's fixed cells now count once
          the row has a minwidth of its own; a row without one still
          gets none, so an icon can't make a table scroll.
        - Every cell is a text view, which kept a 2px side margin (`EBX`)
          around embedded views, costing 4px a nesting level where a
          browser spends nothing. `htmllinkview` now sets it to 0
          (`htmllinkv.c`). The fixed image-cell allowance
          (`ICONCELL_WIDTH_PAD`) drops from 6px to 2px, the part of the
          original measurement that was never traced.
        - A fixed cell's width left out its table's `cellpadding`, and
          a floated table's width measured from its images left out its
          cells' padding: the header icons (`cellpadding=2`) got 22px for
          24px images.
        - A flattened wrapper cell's left and right padding were dropped
          (top and bottom already became bands). The ambient now carries
          them, so the Economist's padded cells keep their 12px sides;
          the old 2px margin had been the only gap.
      - National Grid rendered squished (rows too short, photos and
        paragraphs cut off) with a giant navy box at the end, first
        intermittently, then every time. **RESOLVED 2026-11-14**,
        wdc-confirmed (Economist, National Grid, bookrack, LinkedIn,
        "Mail for your ears"): an `AUTOHEIGHT` stacked pair whose
        content wanted more height than it had fell back to a 50/50
        split. National Grid's outer 1px navy bottom border rule got
        half the 2448px message, and every nested pair halved again.
        Overflowing content now gets the whole pair and only the
        bottom is clipped (`lpair.c`).
      - The cause of that overflow: **RESOLVED 2026-11-15**,
        wdc-confirmed. The horizontal scroller (`lsetscrlv.c`) reserves
        its scrollbar and border as constants, and
        `LSETSCROLLVIEW_BAR_HEIGHT` was 20 where its own comment works
        out 24, so every scrolled table got 4px less height than it
        asked for: National Grid's navy bottom border was clipped, and a
        bordered floated table lost its only line of text. Found with a
        float test page (`LPAIR_TRACE`, temporary).

  17. LinkedIn (fixtures `revival/tests/linkedin-post.html`, from the
      Nov 14 "Sam Brauer … posted" digest, and
      `revival/tests/linkedin-debug.html`; recipient name, address and
      tracking links scrubbed, as in `revival/tests/economist.html` and
      the raw message `revival/tests/LinkedIn`):
      - **RESOLVED 2026-11-14**, wdc-confirmed (LinkedIn, Economist,
        National Grid, bookrack): outlined buttons ("See post") drew
        as solid black. Their background is `rgba(0,0,0,0)`, and
        `CssColorToX11` dropped the alpha. An alpha of 0 is now no
        color, and a partial alpha is blended onto white.
      - **RESOLVED 2026-11-14**, same confirmation: the gray page
        around LinkedIn's white card. `<body>`'s `background-color`
        now reaches the tables as an ambient, the way a colored
        `<div>`'s does, and its top and bottom padding become bands of
        that color. A top-level `<table width="512" align="center">` is
        centered at that width, and the horizontal scroller lets such
        a centered row fill the window (`lsetscrollcontent_FillsWidth`).
        Nested cells now inherit the nearest painted color, and a
        spliced sole nested table renders against its outer cell's
        color, so the card's icons blend onto white, not the gray. A
        centered row narrower than its column gets a column-colored
        leaf inside the centering one; without it, the Economist's
        footer showed light bands. The Economist now also shows its own
        `#f2f2f2` body color beside its dark column, as Thunderbird
        does.
      - **RESOLVED 2026-11-14**, wdc-confirmed (LinkedIn, Economist,
        National Grid, bookrack): button labels and body text were
        serif, and links were underlined against their own
        `text-decoration: none`. Each table cell renders in its own
        walk, which didn't inherit the `font-family` from outside it;
        the family open where a cell sits is now its outermost style.
        `font-family` lists drop emoji and symbol families and
        duplicates, so LinkedIn's long list reaches `Helvetica, Arial,
        sans-serif`. A link with `text-decoration: none` gets no
        underline, and the parser's stylesheet cascade (item 15)
        delivers bookrack's `a { text-decoration: none }`. Bookrack's
        cells take its Arial `<body>` font and the Economist's button
        label its sans list, as in Thunderbird. Other properties (color,
        size, alignment) still don't reach a cell from outside its own
        table; see the context review below.
      - LinkedIn's logo sat 18px too low: **mostly RESOLVED
        2026-11-16**, wdc-confirmed, by the image line fix below. Card
        top to logo was 50px against Thunderbird's 32; now 36. The
        icon column, the first suspect, wasn't it. The last 4px:
        dropped 2026-11-30 at wdc's call, too minor to pursue.
      - Table CSS padding: **RESOLVED 2026-11-16**, wdc-confirmed
        (LinkedIn, National Grid; Economist and bookrack unchanged). A
        table's own `padding` was ignored, on every build path: real
        tables, the sole-table splices, floated tables and flattened
        one-cell wrappers. LinkedIn's `py-2` tables lost 16px above and
        below its headlines and dividers. It now goes inside the
        table's borders (`TablePadRow`, wrapper spacer rows and side
        padding), and not at all with `border-collapse: collapse`, as
        CSS has it (`TableCssPadding`). The same measurement found the
        old "extra space" was really an 18px-low logo with everything
        below it 17px too tight, 13px short overall.
      - `<hr>` spacing: **RESOLVED 2026-11-16**, wdc-confirmed
        (LinkedIn). A paragraph break each side, a blank line of about
        21px, against a browser's 8px margins: about 13px too much
        above and below every `<hr>`. Now 8px spacers, the top one
        dropped after a paragraph break, as margins collapse.
      - Shrink-to-fit buttons in flattened cells: **RESOLVED
        2026-11-16**, wdc-confirmed (LinkedIn). A button table inside a
        flattened `align="middle"` cell was placed by the outer cell,
        so LinkedIn's blue buttons sat left. A flattened cell's
        explicit `align`/`text-align` now places them (`ContentSide`).
      - Label widths measured at layout: **RESOLVED 2026-11-16**,
        wdc-confirmed (both LinkedIns "even and snug", the Economist's
        buttons, first draw clean; the piano inset in "Mail for your
        ears" unaffected). Button and label boxes whose width
        `htmlatk.c` can only estimate are flagged `shrinkwidth`
        (`lset.ch`); once linked, lsetview measures their content's
        natural one-line width with textview's own `LineRedraw` at
        unlimited width, plus padding and border, and uses that. A
        declared width (LinkedIn's 390px button) is kept. The build-time
        estimate (`LabelTextWidth`: 55% a character or Helvetica's AFM
        widths at the drawn point size, plus slack) is now only the
        fallback before linking and in the dump tool, and can be
        simplified. Each step of tuning it had wrapped some other label.
      - CSS `height` and spacer rows: **RESOLVED 2026-11-16**,
        wdc-confirmed (LinkedIn, bookrack; Economist and National Grid
        unchanged). The parser keeps CSS `height`; a cell's, row's or
        table's pixel CSS height is its minimum height, over its
        `height=` (`NodeMinHeight`). A blank row with a pixel height is
        kept as a spacer of exactly that height (`RowSpacerHeight`);
        blank rows without one are still dropped. Every blank row had
        been dropped, since a row couldn't be made shorter than a text
        line: bookrack's ~99 `<td height="15" style="font-size:0" />`
        spacers now show, and linkedin-debug's 16px ones. The 252px
        video box already took its `height="252"`; its cover is a CSS
        `background-image`, unsupported (Thunderbird shows the gray
        fallback too).
      - Images a font ascent low: **RESOLVED 2026-11-16**,
        wdc-confirmed (bookrack, LinkedIn: "prettier than Thunderbird").
        A view in text hangs below the baseline, so its line reserves
        the font's ascent above it; a browser sits an image on the
        baseline. Rows had long had a 1pt font on their line for this,
        images never: an image alone in a cell sat ~19px low.
        Bookrack's covers did, and its buy buttons stood in 44px rows
        for a 25px image, bottom-aligned. Every line of views alone now
        gets the 1pt font (`SettleViewLines`), applied after all other
        spans so it's innermost: over exactly the same text the earlier
        span goes inside, and the buy buttons' table `font-size: 16px`
        had won. This replaces a wrong diagnosis logged the same day
        (sole tables "stretching" to the outer cell's height); a
        temporary lsetview height trace found the 44px row in one run.
      - Rounded cells and buttons (`border-radius`): **RESOLVED
        2026-11-15**, wdc-confirmed (LinkedIn, Economist; no regression
        in National Grid or bookrack). A rounded cell or button link
        gets a radius and, when its border is the same on all four
        sides, a border drawn along the curve (`lset.ch`). `lsetv.c`
        paints the corners after the cell's content, on the first draw
        as well as redraws, in the color of the nearest enclosing
        cell (else white), antialiased by 4x4 supersampling, since the
        X rounded-rectangle calls aren't. A border that differs by side
        keeps square strips.
        - Round images: **RESOLVED 2026-11-15**, wdc-confirmed
          (LinkedIn's avatars, the Economist's editor photo). An
          `<img>` with `border-radius` has its corners masked once it
          is decoded and scaled (`RoundImageCorners`): pixels outside
          the curve are blended, 4x4 supersampled, into the background
          known at load time, the one PNG transparency uses. A palette
          or bitmap image is first expanded to true color. A
          percentage radius is taken as a full circle or pill.
        - A leaf's first draw placed its child in its *visual* bounds,
          so a button first drawn partly clipped got a box too short
          for its label: LinkedIn's white buttons showed their border
          but no text until a redraw. **RESOLVED 2026-11-15**,
          wdc-confirmed: `lsetview__Update` uses logical bounds, as
          `FullUpdate` already did.
        - Rounded tables: **RESOLVED 2026-11-16**, wdc-confirmed
          (Economist poll button, first draw included; no change in
          LinkedIn, bookrack or National Grid). A table's border had
          been four square strips stacked around its rows, leaving no
          one view owning the corners. A round table's body is now
          wrapped in one leaf carrying its radius and border
          (`RoundTable`), its rows joined first (`JoinTableRows`).
          Tables of more than one row take that path untested: no
          fixture has one.
        - Corners after a partial redraw: **NOT NEEDED 2026-11-16**,
          wdc-checked (LinkedIn). textview draws a selection by
          inverting pixels in place, so the corner pixels flip with
          everything else and the curves survive. Nothing else
          repaints a rounded cell's text in read-only mail. The fix,
          should a case appear, is in the design doc.
      - Shrink-to-fit buttons: **RESOLVED 2026-11-15**, wdc-confirmed
        (LinkedIn). A table with no width (or `width="auto"`) that is
        one cell holding a short line of text takes the cell's declared
        width, else its label's estimated width plus padding and
        borders, placed by the enclosing cell's alignment. LinkedIn's
        outlined buttons fit their labels, and its blue button takes its
        CSS `width: 390px` (CSS `width` is now parsed).
      - Context review, agreed 2026-11-14: several bugs came from
        shortcut paths (wrapper flattening, the two sole-nested-table
        splices, nested cell walks, `CenterFixedTable`,
        `RenderLinkButton`, `ApplyAmbient`) each rebuilding the
        surrounding context by hand and dropping a part of it: borders,
        background, font. Audit done 2026-11-14: see
        `html-mail-rendering-design.md`, "Context across the build
        paths". Next, in order, each visually checked before commit:
        (1) an inherited-context record, with Firefox's quirks-mode
        table reset, plus `<tr>` styles and `<th>` defaults; (2) one
        helper for both sole-table splices; (3) floated tables stack
        their own borders.
        **Step 1 RESOLVED 2026-11-14**, wdc-confirmed (Economist,
        National Grid, bookrack, both LinkedIns, a test page): a nested
        walk reopens the inheritable styles open where it starts
        (`SetNextRenderContext`/`InheritsIntoCell`); with no doctype
        (`htmlpart_LastParseHadDoctype`), only color and family cross
        into a table. `<tr>` styles apply between the table's and the
        cell's; `<th>` is bold and centered. Same round: an uncolored
        wrapper of inline content inside a colored block is built as a
        table, not flattened, so it takes the surrounding color (the
        Economist's second ad sat on a white band).
        **Step 2 RESOLVED 2026-11-15**, wdc-confirmed (same messages):
        both splices go through `SpliceSoleTable`, from the inside out
        (table borders, centering, the cell's four-sided padding, its
        borders, its background); BuildLsetCell's no-split guard looks
        through wrapper leaves (`LsetHoldsSplit`). Found on the way:
        `lsetview` centered before padding, so padding ate centered
        content (the Economist's TikTok icon); it now pads first. Cell
        minimum widths now include the cell's padding and the 2px
        margins an embedded text keeps (bookrack's banner).
        **Step 3 RESOLVED 2026-11-15**, wdc-confirmed (same messages, a
        float test page): a floated table draws its own borders and is
        its own height, at the top, above a 1px empty filler that takes
        the pair's slack (bookrack's review cards and spacing now closer
        to Thunderbird). The test page also exposed the cause of item
        16's scroller shortfall, fixed in the same round.
        Still dropped (2026-11-16): bookrack's "BOOK REVIEWS" heading
        table sets `font-size: 20px` and `cellpadding="10"`, and its
        box comes out 27px tall against Thunderbird's 47 (10 + 28 +
        10); neither the table's size nor its cell padding reaches the
        heading's cell.

  18. Kohl's (a promotional message in `Revival/WritebackTest`):
      - The hero picture is a mosaic: a row of three image-only cells
        with no declared widths, each `<img width="100%">`, the slices
        at double resolution (`_2x`). It came out as mismatched 100px
        strips. **RESOLVED 2026-11-15**, wdc-confirmed (Kohl's; no
        change in Economist, bookrack, LinkedIn, National Grid):
        - `ScaleImageToDeclaredSize` read `width="100%"` with `strtol`
          as 100 pixels, shrinking every full-width image to 100px;
          it now uses `ParseFixedPixelWidth`.
        - A percentage-width image becomes an `htmlimage` (`htmlimg.ch`),
          drawn by `htmlimgview` (`htmlimgv.ch`, an `imagev` subclass)
          at that percentage of the width layout gives it, resampled
          by area averaging to the exact size. See the design doc's
          Images section.
        - An image-only cell with no declared width weighs its images'
          natural width when the row is split, as a browser sizes it.
      - A column of dashed lines filled the top-left of the message.
        **RESOLVED 2026-11-15**, wdc-confirmed (no change in Economist,
        bookrack, LinkedIn, National Grid): the preview text sits in a
        `<td style="display: none;">`, which the table builder drew,
        padded with hundreds of `&shy;`, which Latin-1 fonts draw as
        hyphens. `NodeIsCell` now rejects a style-hidden cell, and
        every table pass asks it; soft hyphens are dropped in
        `EmitTextRun` and `mimepart_Utf8ToLatin1`.

  19. Amazon (shipment notices, compared against Thunderbird 2026-11-16):
      - Black bands beside the header and at section breaks.
        **RESOLVED 2026-11-16**, wdc-confirmed: colors given as CSS
        custom properties, `var(--body-bg)`, reached X as color names,
        which it couldn't parse ("xcmap: couldn't parse color name"),
        leaving the cells black. `CssColorToX11` now uses a `var()`'s
        fallback if it names one, else no color; other CSS functions
        (`hsl()`, `color-mix()`) give no color.
      - `?` around inserted values ("?1? DVD item", "Order # ?112-…").
        **RESOLVED 2026-11-16**, wdc-confirmed: Unicode direction
        controls (U+202A–U+202E, U+2066–U+2069, U+061C) are now
        dropped as invisible in `mimepart_Utf8ToLatin1`.
      - `<sup>` wasn't supported, so `$15<sup>99</sup>` read as
        `$1599`, misleadingly. **RESOLVED 2026-11-16**, wdc-confirmed:
        `<sup>`/`<sub>` are allowlisted and get the standard template's
        superscript/subscript (raised 6pt / lowered 2pt, 2pt smaller).
      - The rest of the layout. **RESOLVED 2026-11-16**, wdc-confirmed
        against Thunderbird ("100% correct"; regression pass clean).
        Fixture `revival/tests/amazon.html` (name, town, order number
        and tracking links scrubbed).
        - Progress tracker missing. Its lines are little tables of 7,
          4 and 7px rows, the 4px row styled `background:#0064F9`.
          The CSS `background` shorthand was dropped by the style
          filter; it now counts as `background-color` when it gives a
          plain color (gradients and `url()` skipped, so a separate
          fallback color stands). A cell holding a colored fixed-height
          band no longer counts as empty (`RowIsColoredBand`). The
          circles are an 18px image in a `<div>` with a background and
          `border-radius`: an image alone in such an element is now
          decoded onto its color and rounded by its radius
          (`ImageBackdrop`), and one that can't be shown (the pending
          steps' `pixel.gif` is a blocked beacon; `htmlprv` fetches
          nothing) is drawn as that colored disk (`BackdropBox`). GIF
          transparency is now honored (`gif_SetAlphaBackground`), and
          palette images are rounded at all (the `image_Expand` bug,
          below).
        - Track package button: yellow now (the shorthand), and no
          longer full width: a shrink-to-fit table whose one cell
          holds a button link is measured from the link
          (`SoleButtonLinkWidth`), and an aligned `lsetview` answers a
          natural-width probe with its content width, not the probe's.
        - Product row stacked: MJML's side-by-side columns are sibling
          `display:inline-block` `<div>`s with percentage widths (the
          equivalent table is Outlook-only, in conditional comments);
          such a run now renders as one row (`TryRenderInlineBlockColumns`).
        - Too much whitespace: MJML's spacer `<div style="height:12px">
          &nbsp;</div>`s were full text lines; a `<div>` with a pixel
          height and no visible content is now a gap of that height.
          The tracker also stood 86px too tall: `lsetscrollview`
          measured a full-width row with a minimum width at that
          minimum width (labels wrapping in 24px columns) and reserved
          scrollbar space under it; a `FillsWidth` row that fits is now
          measured at the offered width, with no reserve.
        - Divider above "Arriving Monday" missing: an empty
          `<p style="border-top:…">` alone in a cell; a blank row whose
          cell holds a bordered `<p>`/`<div>` is now a rule of that
          color and thickness (`RowRuleBorder`).
        - Banner and footer logo at the window's left edge: a
          `display:block` image inside a flattened block with a column
          is now embedded as a one-cell row, so it sits in the column
          (`TryInsertBlockImageRow`).
      - The product image's light gray box was missing (a
        `linear-gradient` background, skipped). **RESOLVED
        2026-11-30**, wdc-confirmed: a gradient whose stops are all
        one color now paints that color (`solid_gradient_color`).
      - Header links serif: not a bug. Amazon misspells the property
        (`font-familiy`), so the links have no font family and use
        the default body font; Thunderbird shows the user's own
        default there.
      Item 12's `<div>` question looks settled by this message and
      "Re: Apartment for Holly Folly": no paragraph spacing lost.

  20. Animated GIF images.
      - Kohl's holiday hero didn't load. **RESOLVED 2026-11-30**,
        wdc-confirmed: not the animation. An animated GIF carries all
        its frames, and the 1280x1120 hero is 6MB for 24; `httpimg.c`
        refused anything over 4MB. The cap is now 16MB
        (`HTTPIMG_MAX_BYTES`). Kohl's other two animated GIFs (1.4 and
        1.5MB) already showed.
      - Real animation: deferred. `gif.c` decodes only the first
        frame, which is what Outlook for Windows shows too, so senders
        make first frames stand alone. Animating would need every
        frame kept, GIF disposal (how each frame replaces the last)
        handled, and a timer in the image view to cycle them.

  21. `<space>` at the end of an HTML message. **RESOLVED 2026-12-01**,
      wdc-confirmed on every RenderSamples message. Space shows more,
      or goes to the next message once the whole body has been seen;
      on HTML mail it went on only if the last page had scrolled past
      the end, and a page landing exactly at the bottom took one more,
      blank, press. Two causes, both in the end test
      (`textview_Visible(len)`): an HTML body ends in a newline, so its
      end sits on an empty line laid out only if there is room; and a
      body that is one tall table, paged to its end, stops with its
      bottom at the window's full height, below the border margin that
      test allows. `captions_ShowMore` now measures how far the line
      holding the body's last non-newline character extends below the
      window (`BodyPixelsBelow`): 0 goes on, less than a window scrolls
      exactly that far so the end lands at the bottom (the Economist's
      last page no longer stops halfway up), more pages as before.
      Messages only; ez keeps ATK's paging.

  Known limitations we're living with (not todo items; the reasoning
  is in the design doc's "Open questions"):
  - Non-Latin scripts render as `?`: the text model is 8-bit Latin-1;
    a fix needs a real Unicode text model.
  - SVG images aren't supported.
  - No embedded image is truly transparent: PNG/GIF transparency is
    flattened onto one background color at decode time, not
    composited.
  - The image cache isn't persistent across reopens.
  - Paging lands approximately, not pixel-exactly (item 3): positions
    are character-count based, mitigated by the table peeling.
  - The link-hover cursor covers a whole table cell, not just the link
    within it, and main-body text links get none (item 5): exact
    coverage needs a hook in core `drawtxtv.c`.
  - Undecided, not a limitation as such: whether `font`-element
    support is worth its own code path.
  - Two HTML readers in the tree, by design (item 6, closed
    2026-11-30): `htmlview` (the 1994 HTMLTEXT contrib) is an HTML
    editor that round-trips HTML through its own template styles; the
    mail renderer is one-way and display-only. Retargeting the editor
    onto the mail parser would buy little.
  Merged into `trunk` 2026-12-01 (`925ac8161d`), the `andrew-6.4`
  precedent: core rendering done and verified, the rest picked up in
  trunk.

### Coverage inventory

- **Description:** Most apps and insets are confirmed either working
  or broken (see the table above), but a handful have simply never
  been exercised, and aren't distinguished from either group yet.
- **Next step:** Inventory untested apps and insets.

### Application work

- **Description:** Track and fix applications known broken.
- **Next step:** No broken in-scope application is left
  (`typescript` is out of scope). Programs that have never been built
  are listed under "Programs not yet built", below.

### Inset work

- **Description:** Track and fix insets known broken or buggy.
- **Next step:** `figure` italic-text sizing, `eq`'s multi-line cleanup
  bug (see table above); `convertraster` CLI bugs and `image` JPEG/TIFF
  import fixed 2026-08-08.

### Sound: `play` and the piano

- **Description:** Make the `play` class (`atk/music`) and the piano
  keyboard controller (`pcontrol`, `atk/controllers`) make sound again.
  Both drove only the IBM RT's `/dev/speaker` (and, for `play`, the
  RS/6000 HFT), and both refuse to load on any other platform. The
  piano demo renders (see the arbiter row above) but its controller
  class fails to load. The design makes `play` render notes into a PCM
  buffer behind a small backend seam, with CoreAudio first (ALSA, OSS
  and Windows recorded as later fits), and rewires `pcontrol` to call
  `play` so chords sound together and saved scores still replay.
- **Status (2026-12-17): complete.** `play` plays through CoreAudio
  with `piano` and `organ` voices; the piano plays, records and
  replays, in `ez` and in the AMS demo's piano message in `messages`.
  Regression suite: `revival/tests/play-tests`. Ness's `play_notes`
  callers wait on Ness itself (see the `ness` row above); other
  platforms' backends (ALSA, OSS, Windows) are designed but not
  written.
- **Design doc:** `play-sound-design.md`.

### Binary distribution

- **Description:** A customer has asked for a binary distribution: an
  installable ANDREWDIR they can unpack and run without building from
  source. The Andrew Consortium shipped these for 6.3 (1994–95) and 7.5
  (1996), so there is precedent, but no tooling for it survives.
- **Next step:** Decide the open questions under "Proposed design"
  below, then write the manifests and the `mkdist` script.

**What the old releases did.** The archive (`bin-dist/` and
`dist-6.3.1/` beside this checkout, not in the repository) records how
to *install* the binary packages, but nothing records how they were
*made*. No script, Imakefile target or document builds them, and
`dist-6.3.1/` holds only the six source tarballs. The 6.3 and 7.5
packages themselves show the method:

1. Build normally into `DESTDIR`. The 95Spring newsletter calls the 6.3
   "full" package "the full ~40MB /usr/andrew tree that results when
   building Andrew." Its binaries are dated Sep 1994.
2. Add files written by hand, dated Mar–Apr 1995, that no build makes:
   - `etc/complete-setup`, a csh script run after unpacking. It runs
     `doindex` over `dlib/atk`, rebuilds `lib/help.index` with
     `mkindex`, merges the per-package `lib/help.{overviews,programs}.<pkg>`
     lists, and sets the mail domain in `AndrewSetup`.
   - `bin/runapp.faker`, which refuses to run until `complete-setup`
     has been run.
   - `sample.preferences`, `README.install`, `bin/auishelp` (one line:
     `$ANDREWDIR/bin/help $*`), and the `lib/global.*init` files for
     bush, help, messages and typescript.
3. Tar subsets of the tree from hand-kept lists. The 6.3 packages
   (`wp`, `src`, `mail`, `doc`, `full`) each repeat the `wp` core. The
   7.5 packages (`w`, `h`, `i`, `m`, `d`, `a`) don't overlap, are rooted
   at ANDREWDIR itself, and assume `/usr/local/andrew` as the default
   install location.

The hand-kept lists drifted. The 6.3 SunOS package left out
`lib/arbiters`, which had to be shipped separately afterwards, and the
packages shipped help files for programs they didn't include (`champ`,
`chimp`, `alink`, `play`).

`config/loginstall` was meant for exactly this kind of record: it wraps
`install` and logs each file's source and destination to
`$DESTDIR/doc/InstallLog`. It gets installed, but no rule in 6.3.1, 6.4,
8.0 or trunk ever calls it.

**trunk/build compared with the 6.3 "full" package** (SunOS,
`auis63S3-full.tgz`, compared 2026-12-13):

| | 6.3 full | trunk/build |
|---|---|---|
| Files | 1,137 | 3,152 |
| Size | 34 MB | 63 MB |

- **What trunk has that 6.3 didn't ship.** About 2,000 build and
  developer files:
  - `include/` (856 files), 16 static `lib/lib*.a` libraries, and
    `config/` (20 files).
  - `build/` (1,113 `.lls`/`.ols`/`.ref` class-registration records
    that `register.csh` writes for `genstatl`). 6.3.1 wrote the same
    files and left them out of the packages.
  - 165 more `.do` files. In 6.3, core classes such as `text`, `view`,
    `im` and `lpair` lived only inside `runapp`; trunk also installs
    them as `.do` files. The rest are new insets: zip, `calc`, `sched`,
    `png`, the print devices, and the HTML viewer classes.
  - 32 more programs, among them `ez2pdf`, `imapsync`, ADEW and the
    inset-building tools.
  - Fonts are compiled `.pcf` (47) rather than `.bdf` source (43).
- **What 6.3 had that trunk lacks.**
  - The programs that CMU's build turned on beyond the default
    `allsys.h` settings. See "Programs not yet built" below.
  - The hand-written files from step 2 above.
  - A pre-generated `.MESSAGES/demo` folder (24 messages, from
    `gendemo`).

**Proposed design.**

1. **Platform and dependencies.** Start with macOS on arm64 only.
   Runtime needs:
   - XQuartz: `libX11` and `libXft` from `/opt/X11`.
   - OpenSSL 3 from Homebrew, for `cuin`, `imapsync` and `amsn.do`.
     Copy the two OpenSSL libraries into `$ANDREWDIR/lib`, point the
     binaries at them with `install_name_tool` (`@loader_path`), and
     re-sign ad hoc, so the customer doesn't need Homebrew. JPEG is
     already linked in statically.
   - Optional: Ghostscript (PostScript figures in printing) and ispell.
2. **Install location.** Build with `DEFAULT_ANDREWDIR_ENV` set to
   `/usr/local/andrew`, the 7.5 default, so `PATH` is the only setting a
   user must change; `ANDREWDIR` still overrides it. Today's builds have
   the checkout path compiled into them (`strings runapp` shows
   `/Users/…/trunk/build`), so a distribution build needs its own
   `site.h` value and a clean rebuild.
3. **Staging.** `make World` into a staging `DESTDIR` while the compiled
   default stays `/usr/local/andrew`. Anything that records absolute
   paths at install time — the `doindex` class index and
   `lib/help.index` — will contain staging paths, so it is rebuilt after
   installation (step 6). That is the reason `complete-setup` existed.
   Before release, scan every staged binary for leftover `/Users/` or
   staging paths.
4. **Manifest-driven packaging, not hand-kept lists.** A new script,
   `revival/dist/mkdist`, reads one manifest per package (path
   patterns) and tars from the staged tree. It fails if any staged file
   belongs to no package and is not on an explicit exclude list. That
   check prevents both 1990s failures: a forgotten directory, and help
   shipped for programs that aren't in the package. Calling
   `loginstall` from the install rules would show which source
   directory produces each installed file, which helps when writing the
   manifests.
5. **Packages.** Start with two:
   - `runtime`: everything a user needs.
   - `dev`: `include/`, the static libraries, `config/` and `build/`,
     for customers who build their own insets with `genmake` or
     `genstatl`.

   At 63 MB, disk space no longer justifies the 7.5 six-way split; it
   can come back if a customer asks for a smaller install.
6. **Post-install script.** A POSIX `sh` successor to `complete-setup`:
   - check XQuartz is present;
   - run `doindex` over `dlib/atk` (from inside the directory, with bare
     file names — `doindex` fails on absolute paths);
   - rebuild `lib/help.index`;
   - write `etc/AndrewSetup` with `write-andrewsetup` (without it, mail
     defaults to `AMS_OnlyMail: Yes`).

   Keep the `runapp.faker` idea: until the script has run, `runapp`
   should print what to do rather than fail obscurely.
7. **Hand-written files to recreate.** A customer `README`/`INSTALL`,
   `sample.preferences`, and any `lib/global.*init` files still needed:
   `bushinit`, `helpinit` and `messagesinit` probably; `typescriptinit`
   not, since typescript is out of scope. `bin/auishelp` is built
   (2026-12-20, `atk/help/src/auishelp`): it runs `help` under a name
   bash's builtin `help` cannot shadow. Also consider a pre-generated
   demo mail folder.
8. **Fonts.** The package must include `con10`/`con12`; the build
   installs them since 2026-12-19 (`atk/console` visits only `fonts`
   when console is off).
   Check whether a user still needs `xset fp+`: `xim.c` adds
   `$ANDREWDIR/X11fonts` to the server's font path at startup, but
   `quickstart.md` still says to run `xset` by hand.
9. **Format and signing.** A `.tar.gz` plus the post-install script
   first; a macOS `.pkg` (`pkgbuild`, running the script as a
   `postinstall` step) later if needed. The binaries are signed ad hoc.
   A browser download marks them as quarantined, and Gatekeeper will
   block them unless the user clears that mark
   (`xattr -dr com.apple.quarantine`) or the release is signed with a
   Developer ID and notarized, which needs an Apple developer account.
   **Open question:** which of these to offer.
10. **Verification.** Install into `/usr/local/andrew` on a machine or
    account with no checkout and no Homebrew development tools. Run
    `ez`, `help`, `messages` (local mailbox and IMAP) and `ez2pdf`
    against the golden PDFs.

### Programs not yet built

- **Description:** The programs the 6.3 binary release included that
  trunk doesn't build, and what each needs. CMU's binary build turned on
  more than the default `allsys.h` build levels (`MK_AUTHORING`,
  `MK_AUX_UTILS`, `MK_BASIC_UTILS` and `MK_EXAMPLES` are all off by
  default, in 6.3.1 and in trunk). trunk's `site.h` and
  `darwin/system.h` add only AMS, CUI, contrib, zip, calc, ezprint and
  createinset. None of the directories below has ever been built in
  trunk: no Makefile, no object files, and no ANSI conversion. Each one
  is a fresh K&R-to-ANSI conversion on the M2/M3 pattern, done one
  directory at a time.
- **Next step:** every program in the original "Bring back" list is
  built (`helpcon`, `play`, `ness`, `prefed`, `datacat`, `toez`,
  `launch`, `2rtf`, `rtf2` and the `con10`/`con12` fonts, 2026-12-17/19);
  `auishelp` is in the build too (2026-12-20). Follow-ups on the new programs
  live in their rows under Applications and insets: `2rtf`/`rtf2`
  (inset conversion, tab stops), `ness` (none open).

**Bring back:** nothing left; every program on this list is built
(2026-12-17/20).

**Leave out:**

| Program | Reason |
|---|---|
| `console`, `typescript` | Out of scope; other approaches are in place (see Key tradeoffs) |
| `vui`/`vuin`, and the 101-file `doc/inprogram` (which is `vui`'s in-program help) | Already excluded (see Key tradeoffs) |
| `bdffont` | Already excluded (see Key tradeoffs) |
| `preview` (ditroff previewer) | Superseded by PDF printing; 7.5 had already dropped it in favour of Ghostscript |
| `alink` | SunOS-only audio. 6.3 shipped help only |
| `champ`/`chimp`/`chump` calendar (`contrib/champ`, `MK_CHAMP`) | The 6.3 SunOS 4 package shipped help only, though the Solaris and AIX "full" packages include `champ.do`/`chimp.do`/`chimpv.do`; 7.5 listed it as no longer supported. Optional if a customer asks |
| `gestures` (`contrib/gestures`, `MK_GESTURES`) | Maybe later, not left out: Dean Rubine's 1991 gesture recognizer and a `gtext` inset that takes drawn gestures. Not in CMU's 6.3 packages. A project to choose (it sits near Pie menus), not a gap |
| `scribetext` (`contrib/mit/scribetext`, `SCRIBETEXT_ENV`) | MIT's Scribe-to-ez converter; `toez -scribe` already does this |
| `thesis` (`contrib/mit/thesis`) | MIT ez thesis templates with a user makefile and no install rule; could be installed as sample documents if wanted |
| `eos` (`contrib/mit/neos`, `NEOS_ENV`), with `fxlib` and `com_err` | Athena's homework-exchange editor; needs Athena's FX file-exchange server (RPC), a service that no longer exists |
| `pobbconf`, `snap2`, `wpedit` (`AMS_DELIVERY_ENV`, `WHITEPAGES_ENV`) | AMS post-office and bboard configuration, the SNAP client–server protocol, and the white-pages editor: AMS delivery infrastructure, outside the revival (see Key tradeoffs) |
| `parsec` (`contrib/parsec`, `MK_PARSEC`) | A library for parsing C source; nothing in the tree uses it |
| `atkbook` (`contrib/atkbook`) | Example programs from the ATK book, with hand-written Makefiles; reference source, never installed |

---

## Open issues

Smaller items that don't fit the tables above.

**Little annoyances**
- Arrow keys and a "Meta" key aren't bound yet
- An unparseable colour name is resolved to the colour nearest the RGB the caller passed (`xcmap.c`), so an inset that passes 0,0,0 with a name gets black for a bad name; pushbutton now passes white for backgrounds (2026-12-08), but table cells, figure and HTML `bgcolor` are unchecked. A general fix would have the colour lookup report failure and keep the previous colour
- A zip drawing that holds an inset of a class trunk cannot load (e.g. the `postscript` branch's `noprint` test inset) shows no objects at all instead of skipping the one it cannot load; the branch's `zipoimbd.c` handles this, trunk's does not (seen 2026-12-08)
- A tree/org node label such as "Node Connector" overflows its box (seen 2026-12-08, before and after the Xft width fix); not investigated
- ~~`make Clean` transiently deletes `src/atk/adew/Arb`~~ **RESOLVED 2026-08-12**: this undersold it — a build had actually clobbered the tracked `.ez` arbiter document with the generated `arb` launcher (same directory entry on case-insensitive filesystems) back in June, and the corruption had been committed, not transient. Restored from the original import on both branches; `Imakefile` now builds the launcher under a collision-proof name and renames it only at install time. See `revival.md` → "Old bugs never found till now."
- `textview`: scrolling within a paragraph longer than 200 display lines goes wrong. `BackSpace` (`textv.c`) records line starts in fixed `MAXPARA` (200) arrays; a target past the 200th line of its paragraph is never found, so it is treated as being in the previous paragraph and the view lands short, with blank space below. Finding each line also reflows from the paragraph start, so `ez` stalls for a long time on such a paragraph. Seen 2026-12-23 in a test with one 25 KB paragraph (a Ness script stored with single newlines); long scripts with ordinary lines scroll correctly. Fix: grow the arrays instead of stopping at 200
- `messages`: intermittent, non-fatal `X_OpenFont BadValue` X errors during normal folder browsing — not root-caused
- **Header dependencies are not tracked (found 2026-12-13, later task).** Every Imakefile calls `DependTarget()`, but almost no generated Makefile records its `.ih`/`.eh` dependencies: the dependency section and `.depends` are empty (`adew`, `text`, `value`, `atkams/messages/lib`; only `supportviews` has them, from an old manual `make depend`), and `messages/lib`'s `depend::` has no commands. So a struct or method change in a `.ch` (which changes `<class>_VERSION`) does not rebuild the other files that include the class's `.ih`; the stale modules fail at run time with "Could not find the class methods for <class> version 0x…" and a segfault (hit with `captions` on the `postscript` branch). Workaround until fixed: `grep -rl "<class>.ih" --include=*.c src`, `touch` those sources, `make install`, and check every installed `.do` is newer than the `.ih`. Task: find why `DependTarget()` produces nothing here (imake config, Makefile regeneration dropping the output, or `makedepend` failing on these headers), make a regenerated Makefile list its `.ih` dependencies, and confirm a `.ch` change rebuilds its users.
- `filetype.c DeleteEntry`: a bogus-free risk and an apparently-inverted condition, flagged by the compiler, never observed to actually fire
- `runapp -d` with no app-class argument segfaults instead of printing usage — pre-existing since the 1988 source, not a regression
- **RESOLVED 2026-08-12 (docs):** a fresh checkout has two separate hardcoded-path spots, not one — `site.h`'s `DEFAULT_ANDREWDIR_ENV` was documented, but `config/Makefile`'s `BASEDIR` (baked in from `site.h` by imake at Step 2, and not reliably self-regenerated afterward — see the fossil-mtime caveat elsewhere in this file) wasn't, and silently stays stale if `site.h` gets fixed after Step 2 has already run once. Reported independently by an outside builder hitting exactly this. `quickstart.md`'s "Site configuration" section now covers both.
- **RESOLVED 2026-08-19:** clicking a scrollbar endzone to jump to the end of a document blanked the whole window on a held click, past the endzone button's ~100ms auto-repeat — `BackSpace`'s `MoveByPixels` "stay within the current line" fast-path was applied regardless of whether `pos` was actually the current top position, and the endzone's repeat re-issued an identical jump request while stale state from the first click was still around, tripping the shortcut against an unrelated value and landing on a position with no line of its own. Fixed by gating the shortcut on `pos == textview_GetTopPosition(self)` (`492e9b6e24`). Found chasing an HTML-mail-rendering report but was a general ATK scrollbar bug, not HTML-specific. See `revival.md` → "Old bugs never found till now" for the full writeup.

**Heisenbugs** (intermittent, low reproducibility)
- **RESOLVED 2026-11-14** (`bb191f6ea9`), wdc-confirmed with a before/after `xmodmap` repro. Xlib display-lock self-deadlock: on a modifier-map change, libX11 1.8's `XRefreshKeyboardMapping` holds the display lock while it recomputes `XRebindKeysym` bindings, and `XkbKeysymToModifiers` takes the same lock again. AUIS's caps_lock/num_lock rebindings are exactly those bindings, so every such event hung every ATK app at once. `xim.c` now skips the call for `MappingModifier` when XKB is active; Xlib tracks the new map itself. Repro: `xmodmap -e "clear Lock" -e "add Lock = Caps_Lock"`. This was the older "`^V` scroll hang". Current best explanation for the older, harder-to-pin-down "`^V` scroll hang."
- A rare report of text drawing into the menu area — not reproduced since first observed
- Menu-bar posting sometimes takes a fixed ~510ms quantum to draw (perceived multi-second delays are two or more of these back-to-back, not one longer stall): **root cause confirmed 2026-08-11, not an AUIS defect, no fix available or needed.** Live process sampling of XQuartz's own `X11.bin`, correlated directly against `mdbg`-logged stall timestamps, showed real dispatch time (~1278ms) closely matching independently measured stall time (1533ms across 3 stalls in the same window) inside one specific chain: `ProcClearToBackground` (servicing `DrawMenuItems`'s `XClearWindow`) → `RootlessStartDrawing` → `xp_lock_window` → `SLSConnectionSynchronizeSLSCATransaction` → `_SLSTransactionWaitSource` — XQuartz blocked waiting for macOS's own SkyLight/Core Animation window compositor to synchronize a transaction before it's allowed to lock the popup window's backing store and paint. This is genuine, external, server-side latency in XQuartz's rootless-drawing pipeline, confirmed unrelated to AUIS's `XGrabPointer` usage (already ruled out) and to App Nap or frontmost/background app status (both tested and ruled out as the *why* behind the ~510ms specifically). The *why* the wait is sometimes instant and sometimes ~510ms remains unresolved (some undocumented SkyLight/WindowServer-internal cadence, not app-focus-dependent) but the *where* is proven and outside AUIS's or XQuartz's control — treated as an accepted characteristic of XQuartz on modern macOS, not pursued further absent a second X server or SkyLight documentation. See `porting-assessment.md` → "Intermittent ~500ms menu-bar posting delay" for the full inventory. Diagnostic tracing left in the tree, off by default (`MenuDebugTrace` profile switch; `MENUDBGTRACE` env var for the popup-menu path), now timestamped for future correlation work.

---

## Key tradeoffs

**Modernization strategy** — how the code itself was brought forward:

- **Compiler leniency, not mass modernization, as the base strategy.**
  Leave 1990s K&R source as-is; suppress the resulting compiler noise
  with flags (`-Wno-implicit-int` etc.) instead of rewriting the tree.
  *Why:* one automated mass-conversion attempt was tried first and
  reverted — it introduced bugs faster than it fixed real ones.
  `porting-assessment.md` → "Getting K&R-era source to build under a
  modern compiler."
- **The later ANSI C conversion (see Major milestones) went
  directory-by-directory with the compiler as auditor, not via a
  rewrite tool.** *Why:* `.ch` class-interface files already carried
  full ANSI signatures that the class preprocessor was silently
  discarding; emitting them let the compiler type-check every call
  site tree-wide before any file was hand-edited, catching decades of
  signature drift as compile errors instead of grep hits.
  `porting-assessment.md` §14.
- **`gnu89`, not `gnu99`/`c99`.** *Why:* verified empirically — the
  actual blocker isn't classpp's untyped-dispatch idiom (compiles
  identically under either standard), it's reserved-keyword collisions
  from 35 years of K&R-era identifiers (e.g. a parameter literally
  named `restrict`). A `c99` migration is possible later but needs a
  tree-wide reserved-word audit first. `porting-assessment.md` →
  "Why gnu89."
- **`dlopen()`/`dlsym()` instead of reviving the original
  platform-specific loaders.** *Why:* ~70 lines replacing ~500;
  POSIX-standard, no per-platform loader code to maintain.
- **System `bison`, not the vendored Andrew bison fork.** *Why:* the
  vendored fork hangs on arm64. `mkparser` was patched to match modern
  bison's output format instead.

**Scope decisions** — what's deliberately not part of this build:

- **Console (terminal-emulator) subsystem excluded.** *Why:* its
  interprocess-communication layer would need its own rewrite; set
  aside rather than taken on alongside everything else, and other
  approaches are in place. Its two icon fonts (`con10`, `con12`) are
  still needed by `fad` diagrams; since 2026-12-19 the build installs
  them without building console (`atk/console/Imakefile`).
- **`typescript` excluded.** *Why:* other approaches are in place; its
  launch crash (see the table above) is not worth fixing.
- **`vui`/`tm` (curses terminal clients on the removed BSD `sgtty`
  API) and `bdffont` left out rather than fixed.** *Why:* not needed
  for the GUI `messages` path; `bdffont` additionally has no working
  build machinery left in this checkout at all.

**Mail architecture** — how AMS talks to the outside world:

- **Local mbox store plus a one-way IMAP mirror (Thunderbird-style
  cache), not a revived AMDS delivery daemon.** *Why:* AMDS's
  shared-filesystem delivery model is a dead end on a modern
  single-user Mac — there's no shared AFS cell to deliver into. The
  local store stays authoritative; an IMAP sync agent mirrors a real
  mailbox into it. Full design: `ams-IMAP-project.md`.
- **Hand-rolled IMAP client, not an existing library.** Decision and
  reasoning recorded in `ams-IMAP-project.md` §8.

---

## Major milestones

- **2026-12-17** — The piano plays again. `play`, IBM RT-only since
  1988, renders notes through a CoreAudio backend with FM piano and
  organ voices, and the piano controller plays chords and notes that
  keep ringing, in `ez` and in a `messages` demo message.
- **2026-12-13** — Mail prints again, as PDF. `messages` Print and
  Print All make one job in order; new Preview and Preview All open it
  on screen instead; sendmessage previews a draft "as it will look".
  HTML mail prints with its colors, rounded boxes, borders and wide
  tables scaled to fit. Mail now shows and prints only the key headers
  by default, with Show All Headers and options to bring the rest back.
  Merged from the `postscript` branch (`2e2e65dc14`); troff printing is
  kept as it is (retiring it is out of scope).
- **2026-12-11** — Printing in `ez` works again, now straight to PDF
  and PostScript with no troff. Every built document inset prints as
  the screen draws it: text with notes, contents and index, equations,
  tables, drawings, charts, clocks, buttons, panels and value insets,
  and PostScript figures through Ghostscript. 155 golden PDFs test it.
  Merged from the `postscript` branch (`c69a306418`); the branch stays
  open for mail printing (phase 5).
- **2026-08-16** — HTML mail rendering's ATK-styled renderer (Stage 3)
  wired into `messages`/`cui`, retiring the old plain-text-only shim —
  real-world mail now gets clickable links, inline images, and styled
  text instead of stripped tags. Table strategy pivoted mid-stage from
  Andrew's `table`/`spread` object to `lset`/`lpair` (the former
  doesn't reflow with window width); a real core-ATK scrolling bug and
  two more real-mail rendering bugs found and fixed the same day,
  verified live against an actual message.
- **2026-08-07** — The ANSI C modernization effort (see Key tradeoffs)
  reached its conclusion: the entire active codebase now compiles
  clean under full strict-C compiler settings, closing out a
  systematic, decades-overdue type-safety pass across the whole tree.
  Dozens of long-latent bugs found and fixed along the way are
  cataloged in `revival.md`.
- **2026-07-23** — AMS-over-IMAP writeback complete: local edits to a
  mirrored mailbox replay back to the real IMAP server. Feature-complete
  except OAuth2.
- **2026-07-17** — First SMTP mail sent by AMS: a scripted client
  composes and submits over TLS to a real mail provider, authenticated,
  end-to-end — roughly 35 years after AMDS last moved a message by
  copying files through a shared filesystem.
- **2026-07-10** — Every method call site in the active tree became
  compiler-checked for the first time, via typed class dispatch — the
  first step of the ANSI C modernization effort above.
- **2026-07-05** — `messages` runs against a local mail store for the
  first time.

---

## Stretch goals

- **Xft menus** — menus still draw with core X fonts because Xft menus
  looked wrong when tried early in the port. The likely cause, string
  widths measured with core-font metrics while Xft glyphs were drawn,
  was fixed 2026-12-08 (`xfontd.c`/`xgraphic.c`); `menubar.c` measures
  with `XTextWidth` on its own fonts, so an experiment would switch its
  measuring and drawing together.
- **Pie menus** — AUIS's menu architecture suits Don Hopkins' pie-menu
  design well; a collaborative implementation project once other work
  settles down.
- **`ez2md` improvements** — table/eq/figure/fad/image/link objects
  still render as placeholder comments in the `.ez`-to-Markdown
  converter; batch-converting the archive's FAQ/newsletters/papers to
  Markdown is unstarted.
- **`c99`/`c11` migration** — not planned for the foreseeable future.
  `gnu89` is load-bearing today only because of ~35 years of K&R-era
  identifiers that collide with later reserved words (`restrict` is the
  one confirmed hit); a migration needs a tree-wide reserved-word audit
  first. `porting-assessment.md` → "Why `gnu89`."

---

## Further reading

Testing procedure material that used to live in this file (the
subsystem dependency lattice, the per-inset test-document table, the
regression checklists) is preserved in `claude-history/README.md` →
"Retired top-level docs" → `roadmap-old.md`. It may get a dedicated
home of its own in a later documentation pass rather than staying only
in the retired file.
