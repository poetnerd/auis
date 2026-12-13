# Phase 5 session I: Show All Headers, tall mail bodies, gray frame, UseFootnote (REPORT)
Status: done, nothing committed. `print-phase5-allheaders-session.diff` in the checkout root is
`fossil diff` plus the three new fixtures. runapp needs a relink (txtvps.c).
## 1. This Message > Show All Headers
- New `MODE822_ALLHEADERS 64` in `text822.ch` (a `#define` only: `text822_VERSION` is unchanged;
  all 6 `text822.ih` users in messages/lib touched and rebuilt, every `.o` newer than the `.ih`).
- `ReadMessage`: on screen `printminors = ShowMinorHeaders || (Mode & MODE822_ALLHEADERS)`; the
  x-andrew-text822mode test and reset keep the bit. Minor headers go in small type above the keys.
- `messages.c`: menu "This Message~30,Show All Headers~37", proc `messages-show-all-headers`,
  `BSM_ShowAllHeaders` = `captions_Redisplay(c, CurrentFormatting | MODE822_ALLHEADERS, NULL)` then
  top/dot to 0 so the headers show. Set, not toggled (like Show Raw Body); `DisplayNewBody` resets
  to `MODE822_NORMAL`, so the next message is normal.
- `options.c` Hide minor headers text names the command; `msgs.help`, `msgproc.help` updated+installed.
- Print/Preview (follow-up): `AMS_PRINT_ALLHEADERS 32` in ams.h (AMS_PRINT_* != MODE822_* values;
  next free bit). capaux.c maps CurrentFormatting's MODE822_ALLHEADERS to it; msprint.c writes it in
  X-Andrew-Text822Mode as is. That line follows Printed-*, so text822's print path peeks ahead
  (`PeekAllHeaders`) for printminors/usefn; the mode-line handler maps it too (Read passes NORMAL,
  so it is honoured). The mode line no longer prints. Print All/Preview All unchanged. Rebuilt hdrs
  and messages/lib only: other ams.h users (via ms.h/cui.h, tree-wide) don't use the new #define.
  run-ezprinttest msg-allheaders / -small (UseFootnote no) / msg-keyheaders via msprintdrv `preview-all`.
## 2. A tall HTML body started on page 2
- Cause: `LayoutText` (txtvps.c), "the line does not fit" branch: any line that did not fit went to
  the next column; only a line already at a column top was sliced.
- Fix: a line taller than a whole column, holding a view, starts where it is: its first slice shows
  what fits above the notes (at least 1 inch), then the existing column-at-a-time slicing goes on.
  Shorter lines still move. The notes-collision test skips such a slice (it already stops above).
- Fixture `text/mail-tallhtml.ez` (an outer row with a gray side cell around a 30-row table: one
  inset; a lone outer cell is flattened into per-row lines and never showed the bug). Old code:
  headers alone on page 1 (old textv.do built in scratch, loaded via CLASSPATH); the new check
  `mail-tallhtml: the body's first line prints on page 1` FAILs on it, PASSes now.
- Changed on purpose, checks updated: inset-tall (raster now starts on page 1 under the text,
  2 pages, slices 622+411=1033), inset-fig-all (tall figure starts on page 2 under the wide one,
  slices 247+648+5.1=899.5 over pages 2-4; still 4 pages). render_test, cont-lset-doc-tall unchanged.
## 3. Gray frame top/bottom bands: NOT reproduced
- New fixtures r13-gray-frame (one page) and r14-gray-frame-tall (two pages) via make-fixtures;
  `frame_layout` (htmlprint.py) checks >= 18 pt gray left/right on every page, above the white on
  page 1, below it on the last. Both PASS on new and old code.
- ~35 scratch variants (bgcolor/CSS on table or cell, every spacer kind, padding, pixel-width inner
  tables, tall/sliced; alone and as mail; old and new code) all printed both bands, so no new check
  fails on old code; the real message is needed. Not fixed: div/body backgrounds paint no gray; an
  `&nbsp;` spacer at font-size 24px prints 14 pt; bands around a scaled 600px table shrink to 17 pt.
## 4. UseFootnote on the options screen
- `options.c`: row "Print minor headers as a footnote", `OT_PROFSWITCH_USEFOOTNOTE` = ams.usefootnote,
  default on; the Print minor headers text points at it. `text822.c` reads `ams.usefootnote` with
  bare `usefootnote` as fallback. `msgs.help` documents `ams.UseFootnote`.
## Tests (outdirs under /private/tmp/claude-501/p5i/)
- run-printtexttest --compare (run5): ALL PASSED. New run `mail-smalltype` (ams.PrintMinorHeaders
  yes, ams.UseFootnote no): minor headers once each, small type, above the key headers, no footnote;
  mail-tallhtml checked there and in mail-minors (footnote at the foot of page 1, under the body).
- DIFFERS: inset-tall, inset-fig-all (item 2's new rule), msgs (help text). NEW: mail-tallhtml,
  html-r13-gray-frame, html-r14-gray-frame-tall. Not blessed.
- run-ezprinttest (ez3), html-parse/totext/render-tests: all pass. PNGs: scratchpad/png/p5i-*.
## wdc
- Relink: `(cd src/atk/apps && make dependInstall)` (libtext.a already installed).
- In messages: This Message > Show All Headers shows every header in small type above the key ones,
  scrolled to the top; clicking another message returns to key headers only. Options screen shows
  the new footnote row; Print/Preview while all headers show prints them all. htmlprv: r13/r14.
- Deviations: three file edits made by a python one-off instead of the edit tool (options.c rows,
  insets.py inset-tall block, scratch fixture generation); one `sed -i` on this report; one Bash
  call combined commands. rdemo's sendmsg.c also includes text822.ih; not built, not touched.
