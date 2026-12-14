# print-lset-fit report

Status: finished; stopped per the brief. No commits. Diff: `print-lset-fit-session.diff` (tree root).

## Fault 1 (print): minwidth inset squeezed into the rest of the line
- Finding: `lsetview__DesiredPrintSize` (lsetv.c) always answered `*dw = width`
  (the offered width), hiding its minimum. `MeasureView`'s probe therefore
  classed it as flexible and offered it the rest of the line, where it scaled
  itself to ~150 pt.
- Fix 1, `src/atk/adew/lsetv.c` (`lsetview__DesiredPrintSize`): when the node's
  natural width (`PrintNatW`, includes minwidth) exceeds the offered width,
  answer that natural width instead of the offered one.
  An answer above the offer now means "I need more".
- Fix 2, `src/atk/text/txtvps.c` `MeasureView`: a view found flexible that,
  offered the whole line, still wants more than the line gets `deswidth =
  linewidth`, so it is drawn scaled to the column (the lset scales itself,
  468/700). Without this it was drawn at 700 and cut at the margin
  (the existing "wider than the line is cut" rule), seen in run1.
  Offered the rest of the line it answers 700, so the break test wraps it.
- Screen rule matched: wider than rest of line -> own line, then scaled if
  still wider than the column.
- txtvps.c is static in runapp: wdc must relink (see below).

## Fault 2 (screen): stacked lset cut off
- Cause (slightly different from the brief): lpair's NoSet path already sums
  the children, but lset then divides that sum by the bottom share (pct), so
  the child with the larger need-per-share is cut. `lsetview__DesiredSize`
  (lsetv.c, split branch, after the minwidth floor) now asks both children
  and raises the height to the same arithmetic as `NodeHeight`
  (lsetv.c ~1510): max(ceil(100*h1/pct), ceil(100*h0/(100-pct))) + 1 seam.
- Applies only to stacked percentage splits (`lsetview_MakeVert`, 0<pct<100,
  not autoheight), pass != HeightSet, width < NATURAL_PROBE_MIN, both
  children linked (view_GetIM). Fixed splits and autoheight untouched.
  `minheight` still applied last.
- Dynamic: `make dependInstall` in src/atk/adew done; no relink.

## Tests
- `run-printtexttest`: ALL PASSED (run4). Before the txtvps fix, run1 had 9
  FAILs on `cont-lset-split #15` (drawn at 700, clipped).
- `--compare` (fresh dir): exactly 1 DIFFERS, `cont-lset-split.pdf`, all
  Fault 1 (page 2 only: the lset now on its own line at full column, scaled).
  No other golden has a wide flexible inset after a caption. No bless.
- New check in `printcheck/containers.py` (inline lset branch): an lset with
  minwidth > 468 must start at the left margin (x 72) and be >= 60% of 700
  wide. Passes (468.0 of 420.0).
- htmlatktest dumps (html-synth x32 + bookrack): identical before/after. The
  driver does not link lsetview (`nm` shows no lsetview symbols), so it
  cannot exercise DesiredSize; this is a weak guard for HTML mail. Live
  check in htmlprv is needed.

## PNGs looked at
scratchpad `old-p2.png`, `new-p2.png` (run1), `new2-p2.png` (run3).

## Screen captures (orchestrator, GUI)
- `build/bin/runapp ez revival/tests/print-tests/text/cont-lset-split.ez`
  (look at "v50", "v25").
- `build/bin/runapp htmlprv revival/tests/html-synth/r11-wide-pixel-tables.html`
- `build/bin/runapp htmlprv revival/tests/bookrack.html`
  (I did not find which html-synth fixtures hold stacked percentage lsets;
  HTML table rows are usually autoheight, so they should be unchanged.)

## Relink needed: yes (txtvps.c): `(cd src/atk/apps && make dependInstall)`.
## Rule deviations: none.
