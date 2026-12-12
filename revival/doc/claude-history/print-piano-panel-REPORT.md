# print-piano-panel: REPORT

Status: done, stopped. Nothing committed or blessed. Waiting on wdc for the
runapp relink (scroll.c is static in runapp): `(cd src/atk/apps && make dependInstall)`.
The tests use the installed scroll.do, so they do not need it.

## 1. The panel above the page (first task)

Cause: the piano's lset sits in an arbiter cel 150 points tall. `AdewPrintChild`
drew each child at the height it asked for. Because of the stacked-percentage
rule, the lset asked for 3409 points, so the box clipped away everything below
the top of the keyboard.
Fix (`adewprt.h`): a container child (`AdewFillsBox`) taller than its box lays
out in the box.

## 2. Follow-up: containers fill their box; scroll bars in containers

- `adewprt.h`: a container (box, layout, cel, lset, and now scroll) gets the
  whole box `AdewPrintChild` gives it, both ways, as on the screen. Middle- or
  bottom-aligned cells keep their own height when it fits. The arbiter cel now
  fills its leaf (224 points, not 150).
- Squished slider: with the fill, the Speed cell is about 70 points tall and the
  track is about 43 points. Earlier the cell was 14 points and the track a stub.
  sliderV takes the track as the cell height less two lines of `andytype10b`
  and 11 points of fudge (`getsizes`). The print font is Courier-Bold 10, about
  11 points a line, close to the screen's, so I found no second cause. The
  lpair split arithmetic is what sizes the cell, as on screen.
- `scroll.c`: `PrintDevRect`/`DesiredPrintSize` print the bars when scroll is
  printed in a box. Only cels and lset cells that show their child in an
  application layer put a scroll there. The document's own scroll goes through
  `PrintDevDoc` and prints the scrollee alone. The bars come from the screen's
  own code (`compute_inner` + `draw_bar`) through a printgraphic: border, bar,
  end buttons (from 80 points tall, as on screen), and the elevator for the
  visible part from position 0. There is no dot. Width and side come from the
  screen prefs (20 wide, left). The scrollee gets the rest on white. Screen
  state and prefs are saved and put back.
- `celv.c`: prints `self->child` when it is the child's scroll layer.
  `lsetv.c`: `PrintLeaf` makes the leaf's scroll application layer when
  `application` is set, as the screen does.
- Note list: the child gets only the width left of the bar. Each note fits on
  one line at that width, so none wraps.

## Tests

- Fixtures: `cont-lset-stack-cel.ez` and `cont-lset-scroll.ez` (16-line text
  in a 100-point scroll cell beside a plain cell).
- Checks: `stack_check` and `scroll_check` in `containers.py`, and the run
  `piano-panel` (stack checks plus scroll checks on the note list).
  - Scroll checks: the text is right of the bar and inside the cell; there is a
    grey bar about 20 points wide down most of the cell; no bar ink leaves the
    cell; the first six lines show and later ones do not; the plain cell has no
    bar.
  - The piano bar check fails on the old output (0 x 0) and passes now
    (20 x 81).
- `run-printtexttest --compare` (fresh `scratchpad/full3`): ALL PASSED. Driver
  stderr is unchanged.
  - NEW: `cont-lset-stack-cel`, `cont-lset-scroll`.
  - DIFFERS `piano_isolated`: the panel shows, the cel fills its leaf, and the
    note list has its bar.
  - DIFFERS `happybday`: one container now gets its whole box (159 x 54 in
    place of 56 x 42). Its ink is the same: the 100-dpi PNGs of both pages are
    byte-identical to the golden's.

PNGs: `scratchpad/png/pp3-*.png` (piano_isolated, cont-lset-scroll,
cont-lset-stack-cel, happybday and happybday-golden).

## Files

`src/atk/adew/adewprt.h`, `celv.c`, `lsetv.c`; `src/atk/supportviews/scroll.c`
(adew, layout and supportviews `make install`; all compile clean);
`printcheck/containers.py`, `run-printtexttest`; the two new fixtures (not
fossil-added).

## Screen captures wanted

`revival/piano_isolated.ez` (Speed slider, note list scroll bar) and
`cont-lset-scroll.ez`, in ez after the relink.
