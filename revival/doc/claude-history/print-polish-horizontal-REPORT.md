# print-polish-horizontal: report

Status: stopped at the end (all three items done). No commits; no relink done.

## Fixes (all in src/atk/text/txtvps.c, txtvps.h)

1. Placeholder inline. An unprintable inset is now a fixed-size inline
   word (new `phoff` field in `textps_tmp_word`): `noprint` gets
   noprintview's screen size, 120 x 40 with the baseline 8 above the
   bottom (its GetOrigin); any other gets a box as wide as its message
   + 8 pt and one line tall (the old box height). It breaks like a view
   word (beside the text if it fits, wrapped otherwise, cut at the
   margin if wider than the line); the "placeholder starts a line" rule
   is gone. Its height counts in the line height. `DrawPlaceholder`
   draws the dashed box at that size and shrinks the message to fit
   (down to 6 pt), clipped inside the box. Skipped count unchanged.
   DesiredSize is never called. Viewref desw/desh not used (the screen
   textview does not use them either).
2. Scroll margin. The screen gap is the textview's own `bx` (BX = 20,
   used when `hasApplicationLayer`, i.e. the text is in a scroll view);
   the scroll's child rect has no visible gap (its grey reaches the
   child rect). `textview__PrintDevRect` and `DesiredPrintSize` now
   lay out at width - 2*bx with the column at x = bx. scroll.c is
   unchanged. Not done: the screen's top border (BY = 5), and the
   embedded border (EBX/EBY = 2) of texts without a scroll view; both
   would move many container fixtures.
3. Leaders. The tabfill repeats start at the first multiple of the
   fill's width from the line's left edge (column x = 0), so dots align
   across entries; the last dot still ends before the right tab.

## Tests

- New fixture text/skip-inline.ez (fossil add'ed): a placeholder between
  words on a line, and one mid-paragraph after a full line.
- basic.py: skip/skip-inline check box count, 120 x 40 size, inside the
  column, message inside the box, words on its baseline before and
  after it, skipped count from driver.log. contents.py: leader dots of
  all entries on one grid (fails on the old PDFs). containers.py:
  scroll text starts 20 pt right of the bar's grey (old PDFs: 0).
- core.py: new `inflate()` used by streams()/page_streams(): a
  compressed stream ending in CR lost its last byte to the
  `\r?\nendstream` regex and silently vanished (skip.pdf hit this).
- run-printtexttest --compare: ALL PASSED (7 runs, 0 FAIL). DIFFERS:
  cont-lset-scroll, piano_isolated (text 20 pt right of bar, narrower;
  piano's note list fits fewer lines); contents, contents-numbered,
  contents-titlehdr, styles (leader dots on the grid; styles has one dot
  fewer on a line); skip, inset-mixed, inset-value, xmas (placeholders
  inline); NEW skip-inline. Not blessed.
- PNGs: scratchpad/png/hp-*.png (100 dpi).

## Relink

txtvps.c is static in runapp (`nm -g build/bin/runapp` has
`T _textview__PrintDevRect`); tests use the .do. For ez:
`(cd src/atk/apps && make dependInstall)`.

## Deviations

Several edits (basic.py, contents.py, core.py, run-printtexttest, one
txtvps.c block) were made with small python3 replace scripts instead of
the file-editing tool. One-off test runs used `mkdir -p` + driver in one
Bash call.
