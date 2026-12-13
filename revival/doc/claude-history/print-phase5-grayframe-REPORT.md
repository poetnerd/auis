# Phase 5 session J: bookrack's gray frame above and below (REPORT)
Status: done, nothing committed. `print-phase5-grayframe-session.diff` (root): `fossil diff` + new fixture. No relink.
## What the screen paints
- bookrack has no spacer rows. Its 7-column `[1|10|4|content|4|10|1]` row has a pixel width, so
  htmlatk.c embeds it as an `lsetscrollview` (a tableau). `lsetscrollview__DesiredSize` asks for
  the row's height plus `LSETSCROLLVIEW_BORDER_PAD` (8) + `LSETSCROLLVIEW_BAR_HEIGHT` (24) = 32px,
  kept for a border and scrollbar. When the table fits, `FullUpdate` turns both off, and
  `lsetscrollcontent`'s `place_inner` gives the row the whole box (`ownBounds.height`). The row's
  cells stretch into the 32px: the side columns run its full height, and the content cell
  (`valign` middle, `#C9CBCB` from the outer table) centers its 640px table: 16px of gray above and
  16px below. Plus 2px each side from the cell text's embedded border (`eby`, see below).
- Print asked for the row's height only (`DesiredPrintSize`): no room above or below the table.
  Body/div backgrounds are not involved (same code on screen and paper), so I left them alone.
## Fix
- `lsetscrlv.c`: new `PrintReserve()` adds the same 32px (in table pixels, before scaling) to
  `DesiredPrintSize`, except for a row that widens with the window and fits (`FillsWidth`), which
  the screen also skips. `PrintDevRect` already gives the inner lset the whole box, and `DrawNode`
  stretches and centers the cells as the screen does. On bookrack (scaled 468/670) the band is 11pt.
- Tried and backed out: adding the text view's `eby` (2px above and below every embedded text, on
  screen) to lset text leaves in `lsetv.c`. It broke ~95 cont-lset/cont-layout baseline checks,
  whose model has no text border. It is a separate, tree-wide 2px difference: if wanted, change
  textview's own print size and the checker model together. `lsetv.c` is unchanged and reinstalled.
## Tests (outdirs /private/tmp/claude-501/p5j/)
- `run-printtexttest` now prints `revival/tests/bookrack.html` (stem html-bookrack, repeat too). New html-synth `r15-side-column-frame.html` (make-fixtures + README): a gray page table, a
  centered row `[12 gray|2 dark|440px cream table|2 dark|12 gray]`, no spacer rows.
- New `side_frame_layout` in printcheck/htmlprint.py for r15 and bookrack: the dark column and then
  the gray at both sides of the content, on the first and last page; gray above the content (page 1)
  and below it (last page) at every 4th column across its width, 16px x scale within 1pt.
- Old code (checked-in lsetscrlv.c built in scratch `olddo/`, loaded via CLASSPATH, `old1/`):
  r15 above/below FAIL at 0.0pt and bookrack at 0.5/0.0pt; the side checks pass. New code: 16.0pt, 11.0/11.5pt.
- run3 `--compare`: ALL PASSED. NEW: html-bookrack, html-r15-side-column-frame. DIFFERS: html-r11,
  html-s02, html-s10, html-s12, all tableau rows that are now 32px (scaled) taller, as on screen:
  r11's colored cells are taller, the others just get white space. Page counts unchanged. Not blessed.
- PNGs (100 dpi): scratchpad/png/p5j-bookrack-p1/p2/p5, p5j-r15-side-column-frame, p5j-r11-..., -s02-...-p1/p2, -s10-..., -s12-....
## wdc
- htmlprv `revival/tests/html-synth/r15-side-column-frame.html`: gray on all four sides of the cream, like bookrack.
- Deviations: several changing Bash calls were combined (`make install ...; echo rc=$?`,
  `mkdir -p ... && htmlatktest print`, chained `gs` PNG renders, a scratch scan script written by heredoc
  and run in the same call). The old .do for the before/after check was built in scratch with cc/makedo/doindex.
