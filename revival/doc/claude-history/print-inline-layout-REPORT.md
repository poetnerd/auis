# print-inline-layout: REPORT

## Status

Done (wdc's decision: option A plus a probe; the leading-space rule applies everywhere).
`run-printtexttest` ALL PASSED. Nothing committed and nothing blessed. Session diff:
`print-inline-layout-session.diff` in the tree root. The new files are untracked:
`gen-inline-layout.py`, `text/inline-layout.ez` and `printcheck/inline.py`.

## What the screen does

- Width: `drawtxtv.c:331` offers the view the rest of the line once, and caps
  the answer only at the full width (`:333`). An exact fit fits (`:731`). If the view does not fit,
  the line breaks at the last blank (`:799-820`). The next line asks again with the full width.
  Screen DesiredSize does not shrink to what it is offered (`pshbttnv.c:839`). Print
  insets do, so they are probed.
- Blanks: `drawtxtv.c:1148-1161`. After a soft wrap, the line takes up every blank
  after its break point, so a wrapped line never starts with blanks.

## Changed

- `txtvps.c:1427-1490` (AskView, MeasureView). Each view is first asked at the line width W.
  - If the answer is narrower than W, the size is fixed: the view sits beside the caption if it fits, otherwise it wraps.
  - If the answer fills W, the view is probed at min(2W, 1500 pt) (`VIEW_PROBE_MAX`).
    - If it fills the probe too, it is flexible and is offered the rest of the line.
    - Otherwise it is too wide: it goes on a line of its own and is scaled to the column.
  - New fields `classw` and `flexible` in `txtvps.h`.
- `txtvps.c:1627`: an inset that takes exactly the rest of the line fits.
- `txtvps.c:1520-1538, 1632, 1893`: on a line that is not a paragraph's first, blank-only
  words at the start take no width. Their width is saved in the new field `blank` and restored once the
  line is built, because footnotes are laid out again at another width.
- `txtvps.c:2746`: fixed a latent bug that the exact-fit rule exposed. A tall inset
  that ends the text and is sliced across columns kept breakable 5, so layout stopped after the
  first slice: render_test printed 1 page, with the rest drawn off the page. It now
  continues (7 pages). No check caught this: render_test is a sweep stem.
- Probe at 2W: no inset misbehaved. Lsets, text, tables, cels and boxes answered sanely,
  stderr is unchanged (56 lines) and no new warnings appeared.

## Tests

The new fixture `inline-layout.ez` comes from `gen-inline-layout.py`, and
`printcheck/inline.py` checks it with 17 layout checks, all passing. It is wired into
`run-printtexttest` and `ez-print-text-gui-test`.

Check expectations changed (each encoded "offered the whole column"):
- `containers.py`: lset "takes the whole 468 pt column" now reads "takes the rest of the line".
  Cel text-child size and box/filler `c2_size` now use the width offered (`offered()`).
- `fad.py`: the box width is now the rest of the line. Ink past a narrowed, widthless frame is
  allowed if it lies within 468 pt, because the box clips it as on the screen.
- `clock.py`: in inset-clock-all, each face is centred in the rest of its caption's line, not the column.

## --compare: 23 DIFFERS plus NEW inline-layout

The cause of each was isolated by a temporary build with only the blank rule.
- Width offered (11): README, cont-box, cont-cel, cont-filler, cont-layout-nested,
  cont-lset-kinds, cont-lset-leaf, cont-lset-nested, cont-lset-split, cont-page, xmas.
  - In xmas, a cel after a paragraph's leading blank now sits beside the blank instead of on the next line.
- Leading space (5): ezstyle (p8), inset-chart (p4), inset-pushbutton-all (p2),
  inset-sbutton-layout, skip. A line after an inset or style change now starts at 72, not 75.
- Both (7): inset-text, inset-clock-all, inset-clock, inset-fad-all, inset-fad, inset-mixed, render_test
  (8 -> 7 pages: blank lines gone, "In this issue" box beside its image).
- No other page count changed.

Sample PNGs are in `scratchpad/png/` (`375ea01f.../scratchpad/png/`): inline-layout-p1,
inset-text-p1 (plus -golden), render_test-p1 (plus -golden), inset-fad-p1, cont-lset-kinds-p1,
xmas-p1 (plus -golden), cont-page-p1, inset-clock-all-p1, skip-p1.

## Screen captures wanted

inline-layout.ez, inset-text.ez, cont-lset-kinds.ez, inset-fad.ez, skip.ez.

## Rule deviations

None. Two `make install` builds of a temporary variant were made to sort the
DIFFERS by cause; the real code was then rebuilt and installed.
