# PDF printing, phase 4: sbutton, compress, chomp

Status: done, stopped at the end. Nothing committed. wdc relinked runapp; build/bin/runapp (12:21:13) is newer
than libsupviews.a (12:00:00) and libutilviews.a (12:05:33), and `nm -g` shows sbuttonv__PrintDevRect etc. defined.
Diff: `print-phase4-sbutton-session.diff` (tree root). New files need `fossil add`: `revival/tests/print-tests/`
`gen-inset-sbutton-all.py`, `gen-inset-compress-all.py`, `text/inset-sbutton{,-styles,-layout,-colors,-fonts,-doc}.ez`,
`text/inset-compress{,-doc}.ez`.

## Inventory
- sbutton (sbutton.c/.ch, sbuttonv.c): datastream `count rows cols policy nprefs`, button groups (\newprefs: style,
  font, 7 color slots background/topshadow/top/bottomshadow/foreground/labelforeground/labelbackground, name), then per
  button label (empty = "Push Me"), litp, prefs index, trigger. Styles 0 plain, 1 boxed, 2 3-D, 3 simple box, 4 Motif;
  unset/unknown draw as Motif. Policies Rows/Columns/Fixed. Lit drawing: plain/simple box inverted (plane-masked XOR),
  boxed frame inverted, Motif shadows swapped, 3-D label re-drawn swapped. Prefs: SButton{V,H}Border, {V,H}Spacing,
  SButtonStyle/Font/each color (defaults under the data), (SButton)UseNewShadows (global.prf: yes), Shadows* %,
  SbuttonAlwaysInherit/<name>Inherit. bdepth and matte prefs are code-only (messages folders/sendmsg), not in data.
- compressv: a box "n compressed line(s)" in CompressBoxFont (andysans8), width CompressBoxWidth or label+8, outline,
  or CompressBoxBackgroundColor fill without outline; CompressBoxForegroundColor. Box sits on the baseline. A
  document that is only a compress opens (and prints) as its text in textview, no box.
- No document in build/help, build/lib, build/doc, revival/ or src/ holds an sbutton or compress (only dialog.c reads an
  embedded sbutton); none was counted as not printed. mailobjv (messages attachment button) inherits the new print.
- chomp (contrib/champ, not built, not enabled): chomp is an empty data object; chompv draws a 1 px outline around an
  lpair: two monthviews (this and next month: title, weekday row, day numbers, event days boxed black or gray)
  over a scrolled textview of the events from the user's ChampPath file; troff Print prints only that text.
  Building it: `#define MK_CHAMP` in site.h (contrib/Imakefile, CONTRIB_ENV already on), make Makefiles, build
  contrib/champ: champ.do (+match.o read.o, UTILLIB), chump program into bin, butter, chimp/chimpv, enode/enodev,
  month/monthv, chomp/chompv, help files. Never built here: all K&R, untouched by the M1-M4 sweeps; read.c has
  `sscanf %d` into ints (fine); month.c `long clock` for localtime (fine on Darwin). Printing it would need monthv
  print code and child printing of the lpair/scroll/textview; its output depends on today's date and ~/events.

## Changes
- `sbuttonv.ch`: overrides GetDevPrintInterface, DesiredPrintSize, GetPrintOrigin, PrintDevRect, PrintDevDoc.
- `sbuttonv.c`: the layout loop moved out of FullUpdate into `LayoutButtons` (screen and print share it);
  `NewComputeColor(mono, ...)` split from MyNewComputeColor so print shares the shadow colors; MyOldComputeColor,
  DEFAULTSTYLE, graphic_ComputeShadow shared. Print code: InitFGBG/MySetShade/DrawLabel/DrawButton/HighlightButton
  twins in points, DesiredSize's sizes from AFM metrics, scale down to the column, never up. Not shared with
  pshbttnv.c: the drawing differs in every style (shadowed Motif label, TEXTPAD offsets, per-slot colors, lit states)
  and the common part is a 5-line quad/shade helper in a different .do; ButtonStyle's idea is DEFAULTSTYLE here
  (unknown = Motif, as the screen); the bad-colour rule is the same (unknown = black, white as a background).
- Old bug fixed (shared with the screen): a short last row computed its leftover pixels from the whole box width,
  so its last button could wrap off the bottom (5 buttons in 2x3 showed 4). One line in LayoutButtons.
- `compressv.ch/.c`: GetDevPrintInterface, DesiredPrintSize, GetPrintOrigin (y = height, as GetOrigin),
  PrintDevRect; `SetBoxLines` shared with LinkTree (print sets the count the same way). Box height: size plus a
  sixth (the text layout's line), standing in for the screen font's max height; AFM ascent+descent was too tight.
- Deviation: a one-letter label is centred on the capital height (the screen centres the glyph's own ink; printfont
  has no glyph boxes), so "g" sits low.
- Tests: generators (tables read by the checker); check-text.py `sb_model`/`sb_layout` (independent model of layout,
  every mark, color, XOR invert, shadows, baseline), `cp_model`/`cp_layout`, `sb_repeat`, `sb_prefs_run`;
  run-printtexttest: fixtures, repeat run, a second run with a preferences file (prefs/); gui test entries.

## Build
supportviews (make clean, dependInstall; later install), srctext (clean, dependInstall, install), value, utils
(libutilviews.a, static), image, apt/suite, atkams/messages/lib (clean, dependInstall). prefed has no Makefile (not
built). messages/lib `make clean` also removed htmlatktest.test (rebuild when needed). rdemo not built.

## Results
- run-printtexttest (ptt-sb1): ALL PASSED, 0 failures (525+ new checks incl. prefs run and repeat).
- --compare (ptt-sb2): NEW the 8 fixtures; no DIFFERS, no MISSING. Not blessed.
- PNGs (100 dpi, all pages looked at): scratchpad/png/inset-sbutton-1, -styles-1, -layout-1..2, -colors-1, -fonts-1,
  -doc-1, inset-compress-1, inset-compress-doc-1; prefs-inset-sbutton-{styles,colors,doc}-1, prefs-inset-compress-1.

## Old bugs found (drafts for revival.md / porting-changelog.md)
- sbuttonv LayoutButtons (was FullUpdate): short last row's `hleftovers = W % maxwidth` should be
  `(W - 2*hborder + hspacing) % maxwidth`; buttons of a short row could fall below the view. FIXED, portable to trunk.
- sbutton WritePrefs writes `\style` only when > 0, so a plain (0) group is saved as unset and reloads as Motif
  (or SButtonStyle). Not fixed (one character: `>= 0`), portable.
- sbuttonv DesiredSize/GetOrigin: `my_FontSummary` is uninitialised when a label is one letter. Not fixed.
- compress: a box inside a box adds its own count less one, and that count is only set when the inner box is
  shown; after a read the outer box under-counts (6 for 10 hidden lines). Not fixed; print matches the screen.

## Rule deviations
None: one plain command per Bash call (make -C for directories), edits only with the editing tool.

## Addendum (orchestrator, 2026-12-11)
- xwd captures: inset-sbutton-styles drew wrongly on screen in both
  builds (captions lost, lines spread): bug 3 above (uninitialised
  font summary for one-letter labels) is visible, not latent. Fixed on
  trunk with bug 2 (style 0 saved), the short-row leftovers (as
  `% count`, the row's button count, not `% maxwidth`) and an unknown
  background colour now white on screen, as pushbutton (84f8f7410a);
  merged at e3f2a96fde.
- A document that is only a compress: the screen shows a box ("0
  compressed lines", a wrong count); the print shows the text. wdc
  chose to keep printing the text.
