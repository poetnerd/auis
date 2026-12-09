# xft-string-width REPORT

Status: complete; stopped. Not relinked, not committed.

## Change
- `src/atk/basics/x/xfontd.c`: `xfontdesc__TextSize`, `xfontdesc__StringSize`
  sum `xfontdesc_WidthTable` (unsigned-char indexed; NULL/empty-safe) when
  `xfontdesc_GetXftFont` is non-NULL; otherwise old `XTextWidth`.
  `xfontdesc__CharSummary` sets `xSpacing` from the width table under Xft.
- `src/atk/basics/x/xgraphic.c` `xgraphic_DrawChars`: ATRIGHT/BETWEENLEFTANDRIGHT
  offset sums the same widths including `spaceShim` for spaces (exactly as the
  paint loop); falls back to XTextWidth when no Xft font (incl. XOR/INVERT).
  Stale comment fixed.
- `revival/doc/porting-assessment.md`: dated update paragraph.
- New `revival/tests/xft-width-check.sh`.

## Checks
- Out-of-range chars: table holds 0, same as DrawChars uses.
- 8-bit: indexed via unsigned char.
- `StringBoundingBox` takes width only from StringSize (fixed); height from
  CharSummary vertical metrics (untouched).
- `CharSummary.xSpacing` is read by drawtxtv.c:1676/1702 (and eq, tscript, tmv,
  annot); it now matches drawn advance. Low risk; revert that hunk if text
  cursor/footnote positioning looks off.
- Fudge factors: timeodayv.c has FUDGEFACTOR only as a shrink hysteresis ratio
  on the cached size, not a width compensation. No caller found compensating.
  Not exhaustively read all 56 sites.
- `menubar.c` untouched.

## Build
`cd src/atk/basics/x && make dependInstall` (log dependInstall.log): no errors;
only pre-existing warnings. xws.do rebuilt.

## wdc must run
1. (before) `sh revival/tests/xft-width-check.sh` for baseline.
2. `cd src/atk/apps && make dependInstall` (relink runapp).
3. `sh revival/tests/xft-width-check.sh` again.
